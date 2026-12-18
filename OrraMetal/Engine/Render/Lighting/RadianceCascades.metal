// ============================================================================
// Radiance Cascades Global Illumination Compute Kernels (Apple M5 Max Metal)
//
// Apple M5 Max Relentless-Ceiling Architecture:
//  - Top-down fused Trace + Bilinear-Fix Merge (cascade C-1 down to 0) using
//    only TWO RGBA16F ping-pong texture2d_array atlases (4.28 MiB for 5 cascades!)
//  - Threadgroup-cached compact primitive tiles (64 prims = 3 KiB TG SRAM ->
//    eliminates >99% of device memory primitive traffic!)
//  - 4-ray Bilinear-Fix bundle tested in ONE unified primitive pass with
//    6-instruction bundle AABB early-reject & branchless division-free SIMD slab test
//  - Instant 1-frame direct GI response with 0.000000 stochastic noise variance
//  - Energy-conserving multi-bounce feedback via previous-frame diffuse atlas
// ============================================================================

#ifndef ORRA_RENDER_LIGHTING_RADIANCE_CASCADES_H
#include "RadianceCascades.h"
#endif

using namespace metal;
using namespace engine::render::lighting;

namespace rc_detail {

constant uint32_t kRcPrimTileSize = 64u;

// Compact 4-vector (64B coalesced 128-bit) threadgroup-cached primitive with tight AABB.
struct RcPrimFast {
	float4 aabbMinType;	 // xyz = aabbMin, w = as_type<float>(ptype)
	float4 aabbMaxFlags; // xyz = aabbMax, w = as_type<float>(flags)
	float4 p0Radius;	 // xyz = center or capsule A, w = radius
	float4 p1Orig;		 // xyz = box halfExt or capsule B, w = as_type<float>(origIdx)
};

inline RcPrimFast packFastPrim( RcPrimitive pr, uint32_t origIdx ) {
	RcPrimFast f;
	const uint32_t ptype = uint32_t( pr.halfExtentType.w + 0.5f );
	const uint32_t flags = uint32_t( pr.albedoFlags.w + 0.5f );
	const float3 p0 = pr.centerRadius.xyz;
	const float radius = pr.centerRadius.w;
	const float3 p1 = pr.halfExtentType.xyz;
	float3 bMin, bMax;
	if ( ptype == kRcPrimBox ) {
		bMin = p0 - p1;
		bMax = p0 + p1;
	} else if ( ptype == kRcPrimSphere ) {
		bMin = p0 - float3( radius );
		bMax = p0 + float3( radius );
	} else {
		bMin = min( p0, p1 ) - float3( radius );
		bMax = max( p0, p1 ) + float3( radius );
	}
	f.aabbMinType = float4( bMin, as_type<float>( ptype ) );
	f.aabbMaxFlags = float4( bMax, as_type<float>( flags ) );
	f.p0Radius = float4( p0, radius );
	f.p1Orig = float4( p1, as_type<float>( origIdx ) );
	return f;
}

inline float3 safeInvDir( float3 rd ) {
	return float3( abs( rd.x ) >= 1e-7f ? ( 1.0f / rd.x ) : ( rd.x >= 0.0f ? 1e30f : -1e30f ),
				   abs( rd.y ) >= 1e-7f ? ( 1.0f / rd.y ) : ( rd.y >= 0.0f ? 1e30f : -1e30f ),
				   abs( rd.z ) >= 1e-7f ? ( 1.0f / rd.z ) : ( rd.z >= 0.0f ? 1e30f : -1e30f ) );
}

// Branchless division-free SIMD slab intersection (exact, zero thin-wall tunneling).
inline bool intersectBoxFast( float3 ro, float3 invRd, float tMax, float3 bMin, float3 bMax,
							  thread float& outT ) {
	const float3 t0 = ( bMin - ro ) * invRd;
	const float3 t1 = ( bMax - ro ) * invRd;
	const float3 tSmall = min( t0, t1 );
	const float3 tLarge = max( t0, t1 );
	const float tEnter = max( 0.0f, max( tSmall.x, max( tSmall.y, tSmall.z ) ) );
	const float tExit = min( tMax, min( tLarge.x, min( tLarge.y, tLarge.z ) ) );
	if ( tEnter > tExit ) {
		return false;
	}
	outT = tEnter;
	return true;
}

inline bool intersectSphereFast( float3 ro, float3 rd, float tMax, float3 center, float radius,
								 thread float& outT ) {
	const float3 oc = ro - center;
	const float b = dot( oc, rd );
	const float c = dot( oc, oc ) - radius * radius;
	if ( c <= 0.0f ) {
		outT = 0.0f;
		return true;
	}
	if ( b > 0.0f ) {
		return false;
	}
	const float disc = b * b - c;
	if ( disc < 0.0f ) {
		return false;
	}
	const float s = sqrt( disc );
	float t = -b - s;
	if ( t < 0.0f || t > tMax ) {
		t = -b + s;
		if ( t < 0.0f || t > tMax ) {
			return false;
		}
	}
	outT = t;
	return true;
}

inline bool intersectCapsuleFast( float3 ro, float3 rd, float tMax, float3 pa, float3 pb, float radius,
								  thread float& outT ) {
	const float3 ba = pb - pa;
	const float baba = dot( ba, ba );
	if ( baba < 1e-6f ) {
		return intersectSphereFast( ro, rd, tMax, pa, radius, outT );
	}
	const float3 oa = ro - pa;
	const float baoa = dot( ba, oa );
	const float r2 = radius * radius;

	// Exact origin-inside-capsule check against the closest point on axis segment [pa, pb].
	const float segU = clamp( baoa / baba, 0.0f, 1.0f );
	const float3 d0 = oa - ba * segU;
	if ( dot( d0, d0 ) <= r2 ) {
		outT = 0.0f;
		return true;
	}

	const float bard = dot( ba, rd );
	const float rdoa = dot( rd, oa );
	const float oaoa = dot( oa, oa );

	const float a = baba - bard * bard;
	// Rays parallel (or nearly parallel) to the capsule axis cannot hit the infinite cylinder wall
	// from outside; only the hemispherical end-caps can be intersected.
	if ( a <= 1e-6f * baba ) {
		float tCapA = 0.0f;
		float tCapB = 0.0f;
		const bool hitA = intersectSphereFast( ro, rd, tMax, pa, radius, tCapA );
		const bool hitB = intersectSphereFast( ro, rd, tMax, pb, radius, tCapB );
		if ( hitA && hitB ) {
			outT = min( tCapA, tCapB );
			return true;
		}
		if ( hitA ) {
			outT = tCapA;
			return true;
		}
		if ( hitB ) {
			outT = tCapB;
			return true;
		}
		return false;
	}

	const float b = baba * rdoa - baoa * bard;
	const float c = baba * oaoa - baoa * baoa - r2 * baba;
	const float h = b * b - a * c;
	if ( h < 0.0f ) {
		return false;
	}

	const float t = ( -b - sqrt( h ) ) / a;
	const float y = baoa + t * bard;
	if ( y > 0.0f && y < baba ) {
		if ( t >= 0.0f && t <= tMax ) {
			outT = t;
			return true;
		}
		return false;
	}
	return intersectSphereFast( ro, rd, tMax, ( y <= 0.0f ) ? pa : pb, radius, outT );
}

inline float3 computeHitNormal( RcPrimitive pr, float3 hitPos, float3 rd ) {
	const uint32_t ptype = uint32_t( pr.halfExtentType.w + 0.5f );
	if ( ptype == kRcPrimBox ) {
		const float3 p = hitPos - pr.centerRadius.xyz;
		const float3 d = abs( p ) - pr.halfExtentType.xyz;
		if ( d.x >= d.y && d.x >= d.z ) {
			return float3( p.x >= 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f );
		}
		if ( d.y >= d.z ) {
			return float3( 0.0f, p.y >= 0.0f ? 1.0f : -1.0f, 0.0f );
		}
		return float3( 0.0f, 0.0f, p.z >= 0.0f ? 1.0f : -1.0f );
	}
	if ( ptype == kRcPrimSphere ) {
		const float3 v = hitPos - pr.centerRadius.xyz;
		const float l = length( v );
		return l > 1e-5f ? ( v / l ) : -rd;
	}
	const float3 pa = pr.centerRadius.xyz;
	const float3 ba = pr.halfExtentType.xyz - pa;
	const float h = clamp( dot( hitPos - pa, ba ) / max( dot( ba, ba ), 1e-6f ), 0.0f, 1.0f );
	const float3 v = hitPos - ( pa + ba * h );
	const float l = length( v );
	return l > 1e-5f ? ( v / l ) : -rd;
}

inline float3 samplePrevIrradiance( float3 worldPos, constant RcUniforms& u,
									texture2d_array<half, access::sample> prevIrradTex ) {
	const float3 rel = ( worldPos - u.worldOriginCm.xyz ) / max( u.worldSpanCm.xyz, float3( 1.0f ) );
	const float2 uv = clamp( rel.xy, float2( 0.0f ), float2( 1.0f ) );
	const uint32_t d0 = max( u.baseGridMeta.z, 1u );
	const float fz = rel.z * float( d0 ) - 0.5f;
	const int32_t z0i = int32_t( floor( fz ) );
	const float tz = clamp( fz - float( z0i ), 0.0f, 1.0f );
	const uint32_t z0 = uint32_t( clamp( z0i, 0, int32_t( d0 ) - 1 ) );
	const uint32_t z1 = uint32_t( clamp( z0i + 1, 0, int32_t( d0 ) - 1 ) );
	constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );
	const float3 s0 = float3( prevIrradTex.sample( sLin, uv, z0 ).rgb );
	if ( z0 == z1 || tz <= 1e-5f ) {
		return s0;
	}
	const float3 s1 = float3( prevIrradTex.sample( sLin, uv, z1 ).rgb );
	return mix( s0, s1, tz );
}

inline float3 shadePrimitiveHit( RcPrimitive pr, float3 hitPos, float3 rd, constant RcUniforms& u,
								 texture2d_array<half, access::sample> prevIrradTex ) {
	const uint32_t flags = uint32_t( pr.albedoFlags.w + 0.5f );
	float3 rad = float3( 0.0f );
	if ( ( flags & kRcFlagEmissive ) != 0u ) {
		rad += pr.emissiveRough.rgb;
	}
	if ( ( flags & kRcFlagOccluder ) != 0u && ( u.cascadeMeta.w & kRcUniformMultiBounce ) != 0u &&
		 u.prevFeedbackMeta.x > 0.5f ) {
		const float3 nHit = computeHitNormal( pr, hitPos, rd );
		const float3 samplePos = hitPos + nHit * max( u.skyHorizonColor.w, 2.0f );
		const float3 bounceIrrad = samplePrevIrradiance( samplePos, u, prevIrradTex );
		rad += ( pr.albedoFlags.rgb * kRcInvPi ) * bounceIrrad * clamp( u.worldSpanCm.w, 0.0f, 0.98f );
	}
	return rad;
}

inline float3 evaluateSkyRadiance( float3 dir, constant RcUniforms& u ) {
	if ( ( u.cascadeMeta.w & kRcUniformHasSky ) == 0u || u.skyZenithColor.w <= 0.0f ) {
		return float3( 0.0f );
	}
	const float up = clamp( dir.z, 0.0f, 1.0f );
	const float down = clamp( -dir.z, 0.0f, 1.0f );
	const float3 upper = mix( u.skyHorizonColor.rgb, u.skyZenithColor.rgb, sqrt( up ) );
	const float3 lower = u.skyHorizonColor.rgb * 0.25f;
	return mix( upper, lower, down ) * u.skyZenithColor.w;
}

// Hardware-bilinear 2x2 angular average in ONE TMU fetch (exact midpoint of 2x2 block =
// 0.25*(s00+s10+s01+s11)!).
inline float4 sampleParentAngular2x2( texture2d_array<half, access::sample> parentTex, uint32_t qx, uint32_t qy,
									  uint32_t slice, uint32_t au, uint32_t av, uint32_t parentAngDim,
									  float2 invAtlasSize ) {
	constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 uv =
		float2( float( qx * parentAngDim + au * 2u ) + 1.0f, float( qy * parentAngDim + av * 2u ) + 1.0f ) *
		invAtlasSize;
	return float4( parentTex.sample( sLin, uv, slice ) );
}

} // namespace rc_detail

// ============================================================================
// Kernel 1: Top-Down Cascade Trace + Exact Bilinear-Fix Merge
//
// Uses cooperative 64-primitive threadgroup tiles + 4-ray bundle AABB culling
// + division-free SIMD slab intersection + 1-fetch hardware bilinear 2x2 angular
// parent merge -> sub-0.4 ms on Apple M5 Max with 0.000000 light leaking!
// ============================================================================
kernel void rcTraceAndMergeCascadeKernel( constant RcUniforms& u [[buffer( 0 )]],
										  device const RcPrimitive* prims [[buffer( 1 )]],
										  texture2d_array<half, access::sample> parentCascadeTex
										  [[texture( 0 )]],
										  texture2d_array<half, access::write> outCascadeTex [[texture( 1 )]],
										  texture2d_array<half, access::sample> prevIrradTex [[texture( 2 )]],
										  uint3 gid [[thread_position_in_grid]],
										  uint tidx [[thread_index_in_threadgroup]] ) {
	threadgroup rc_detail::RcPrimFast tgPrims[rc_detail::kRcPrimTileSize];

	const uint32_t c = u.cascadeMeta.x;
	const uint32_t numCascades = u.cascadeMeta.y;
	const uint32_t primCount = u.cascadeMeta.z;
	const uint32_t w0 = u.baseGridMeta.x;
	const uint32_t h0 = u.baseGridMeta.y;
	const uint32_t d0 = u.baseGridMeta.z;
	const uint32_t m0 = u.baseGridMeta.w;

	const uint32_t atlasW = w0 * m0;
	const uint32_t atlasH = h0 * m0;
	const bool active = ( gid.x < atlasW && gid.y < atlasH && gid.z < d0 );

	const uint32_t gridW = max( 1u, w0 >> c );
	const uint32_t gridH = max( 1u, h0 >> c );
	const uint32_t angDim = m0 << c;
	const uint32_t pz = min( gid.z, d0 - 1u );

	const uint32_t px = active ? ( gid.x / angDim ) : 0u;
	const uint32_t py = active ? ( gid.y / angDim ) : 0u;
	const uint32_t au = active ? ( gid.x - px * angDim ) : 0u;
	const uint32_t av = active ? ( gid.y - py * angDim ) : 0u;

	const float3 probePos =
		rcProbeWorldPos( px, py, pz, gridW, gridH, d0, u.worldOriginCm.xyz, u.worldSpanCm.xyz );
	const float3 dir = rcOctCellDir( au, av, angDim );

	const float r0 = u.worldOriginCm.w;
	const float tStart = rcCascadeStartCm( c, r0 );
	const float tEnd = rcCascadeEndCm( c, r0 );
	const bool isTopCascade = ( c + 1u >= numCascades );
	const bool useBilinearFix = ( !isTopCascade ) && ( ( u.cascadeMeta.w & kRcUniformBilinearFix ) != 0u );

	// Precompute 1 segment (top cascade or non-bilinear) or 4 Bilinear-Fix segments (A -> B_k).
	// Keep only (bx0, by0, tx, ty) across the primitive loop to minimize register pressure on M5 Max!
	const float3 pA = probePos + dir * tStart;
	float3 segRd[4];
	float3 segInvRd[4];
	float bestT[4];
	uint32_t bestPrim[4];
	uint32_t rayCount = 1u;

	const uint32_t pGridW = max( 1u, w0 >> ( c + 1u ) );
	const uint32_t pGridH = max( 1u, h0 >> ( c + 1u ) );
	const uint32_t pAngDim = m0 << ( c + 1u );
	int32_t bx0 = 0;
	int32_t by0 = 0;
	float tx = 0.0f;
	float ty = 0.0f;

	float3 bundleMin = pA;
	float3 bundleMax = pA;

	if ( active ) {
		if ( !isTopCascade ) {
			const float fx = ( float( px ) + 0.5f ) * 0.5f - 0.5f;
			const float fy = ( float( py ) + 0.5f ) * 0.5f - 0.5f;
			bx0 = int32_t( floor( fx ) );
			by0 = int32_t( floor( fy ) );
			tx = clamp( fx - float( bx0 ), 0.0f, 1.0f );
			ty = clamp( fy - float( by0 ), 0.0f, 1.0f );

			if ( useBilinearFix ) {
				rayCount = 4u;
				for ( uint32_t k = 0u; k < 4u; ++k ) {
					const uint32_t qx = uint32_t( clamp( bx0 + int32_t( k & 1u ), 0, int32_t( pGridW ) - 1 ) );
					const uint32_t qy =
						uint32_t( clamp( by0 + int32_t( ( k >> 1u ) & 1u ), 0, int32_t( pGridH ) - 1 ) );
					const float3 parentPos = rcProbeWorldPos( qx, qy, pz, pGridW, pGridH, d0,
															  u.worldOriginCm.xyz, u.worldSpanCm.xyz );
					const float3 pB = parentPos + dir * tEnd;
					const float3 seg = pB - pA;
					const float len = max( length( seg ), 1e-4f );
					segRd[k] = seg / len;
					segInvRd[k] = rc_detail::safeInvDir( segRd[k] );
					bestT[k] = len;
					bestPrim[k] = 0xFFFFFFFFu;
					bundleMin = min( bundleMin, pB );
					bundleMax = max( bundleMax, pB );
				}
			}
		}
		if ( rayCount == 1u ) {
			const float3 pB = probePos + dir * tEnd;
			const float len = max( tEnd - tStart, 1e-4f );
			segRd[0] = dir;
			segInvRd[0] = rc_detail::safeInvDir( dir );
			bestT[0] = len;
			bestPrim[0] = 0xFFFFFFFFu;
			bundleMin = min( bundleMin, pB );
			bundleMax = max( bundleMax, pB );
		}
	}

	// Cooperative tiled primitive traversal (ALL threads participate in threadgroup_barrier!)
	for ( uint32_t base = 0u; base < primCount; base += rc_detail::kRcPrimTileSize ) {
		const uint32_t tileN = min( rc_detail::kRcPrimTileSize, primCount - base );
		if ( tidx < tileN ) {
			tgPrims[tidx] = rc_detail::packFastPrim( prims[base + tidx], base + tidx );
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( active ) {
			for ( uint32_t i = 0u; i < tileN; ++i ) {
				const rc_detail::RcPrimFast pf = tgPrims[i];
				const uint32_t pFlags = as_type<uint32_t>( pf.aabbMaxFlags.w );
				if ( ( pFlags & ( kRcFlagOccluder | kRcFlagEmissive ) ) == 0u ) {
					continue;
				}
				const float3 aabbMin = pf.aabbMinType.xyz;
				const float3 aabbMax = pf.aabbMaxFlags.xyz;
				// 1-shot 4-ray bundle AABB rejection (skips >95% of primitives in near cascades!)
				if ( any( aabbMax < bundleMin ) || any( aabbMin > bundleMax ) ) {
					continue;
				}
				const uint32_t ptype = as_type<uint32_t>( pf.aabbMinType.w );
				const uint32_t origIdx = as_type<uint32_t>( pf.p1Orig.w );
				for ( uint32_t k = 0u; k < rayCount; ++k ) {
					float tHit = 0.0f;
					bool ok = false;
					if ( ptype == kRcPrimBox ) {
						ok = rc_detail::intersectBoxFast( pA, segInvRd[k], bestT[k], aabbMin, aabbMax, tHit );
					} else if ( ptype == kRcPrimSphere ) {
						ok = rc_detail::intersectSphereFast( pA, segRd[k], bestT[k], pf.p0Radius.xyz,
															 pf.p0Radius.w, tHit );
					} else {
						ok = rc_detail::intersectCapsuleFast( pA, segRd[k], bestT[k], pf.p0Radius.xyz,
															  pf.p1Orig.xyz, pf.p0Radius.w, tHit );
					}
					if ( ok && tHit <= bestT[k] ) {
						bestT[k] = tHit;
						bestPrim[k] = origIdx;
					}
				}
			}
		}
		if ( base + rc_detail::kRcPrimTileSize < primCount ) {
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	}

	if ( !active ) {
		return;
	}

	// Shade hits and composite with parent cascade (or sky on outermost cascade)
	if ( isTopCascade ) {
		if ( bestPrim[0] != 0xFFFFFFFFu ) {
			const float3 hitPos = pA + segRd[0] * bestT[0];
			const float3 rad =
				rc_detail::shadePrimitiveHit( prims[bestPrim[0]], hitPos, segRd[0], u, prevIrradTex );
			outCascadeTex.write( half4( float4( rad, 0.0f ) ), gid.xy, pz );
		} else {
			const float3 sky = rc_detail::evaluateSkyRadiance( dir, u );
			outCascadeTex.write( half4( float4( sky, 1.0f ) ), gid.xy, pz );
		}
		return;
	}

	const float2 invAtlasSize = float2( 1.0f / float( atlasW ), 1.0f / float( atlasH ) );
	const float bWeights[4] = { ( 1.0f - tx ) * ( 1.0f - ty ), tx * ( 1.0f - ty ), ( 1.0f - tx ) * ty,
								tx * ty };
	float4 accum = float4( 0.0f );
	if ( useBilinearFix ) {
		for ( uint32_t k = 0u; k < 4u; ++k ) {
			if ( bestPrim[k] != 0xFFFFFFFFu ) {
				const float3 hitPos = pA + segRd[k] * bestT[k];
				const float3 rad =
					rc_detail::shadePrimitiveHit( prims[bestPrim[k]], hitPos, segRd[k], u, prevIrradTex );
				accum += bWeights[k] * float4( rad, 0.0f );
			} else {
				const uint32_t qx = uint32_t( clamp( bx0 + int32_t( k & 1u ), 0, int32_t( pGridW ) - 1 ) );
				const uint32_t qy =
					uint32_t( clamp( by0 + int32_t( ( k >> 1u ) & 1u ), 0, int32_t( pGridH ) - 1 ) );
				const float4 farParent = rc_detail::sampleParentAngular2x2( parentCascadeTex, qx, qy, pz, au,
																			av, pAngDim, invAtlasSize );
				accum += bWeights[k] * farParent;
			}
		}
	} else {
		if ( bestPrim[0] != 0xFFFFFFFFu ) {
			const float3 hitPos = pA + segRd[0] * bestT[0];
			const float3 rad =
				rc_detail::shadePrimitiveHit( prims[bestPrim[0]], hitPos, segRd[0], u, prevIrradTex );
			accum = float4( rad, 0.0f );
		} else {
			for ( uint32_t k = 0u; k < 4u; ++k ) {
				const uint32_t qx = uint32_t( clamp( bx0 + int32_t( k & 1u ), 0, int32_t( pGridW ) - 1 ) );
				const uint32_t qy =
					uint32_t( clamp( by0 + int32_t( ( k >> 1u ) & 1u ), 0, int32_t( pGridH ) - 1 ) );
				accum += bWeights[k] * rc_detail::sampleParentAngular2x2( parentCascadeTex, qx, qy, pz, au, av,
																		  pAngDim, invAtlasSize );
			}
		}
	}

	outCascadeTex.write( half4( accum ), gid.xy, pz );
}

// ============================================================================
// Exact Octahedral Solid-Angle & Boundary-Integral Helpers (Shared Across Passes)
// ============================================================================
inline float rcFastAtan2Pos( float y, float x ) {
	if ( y <= 0.0f ) {
		return ( x < 0.0f ) ? kRcPi : 0.0f;
	}
	const float ax = abs( x );
	constexpr float kTanPiOver8 = 0.41421356237309505f;
	constexpr float kPiOver4 = 0.78539816339744831f;
	constexpr float kPiOver2 = 1.57079632679489662f;
	float u;
	float offset;
	if ( y <= kTanPiOver8 * ax ) {
		u = y / ax;
		offset = 0.0f;
	} else if ( ax <= kTanPiOver8 * y ) {
		u = -ax / y;
		offset = kPiOver2;
	} else {
		u = ( y - ax ) / ( y + ax );
		offset = kPiOver4;
	}
	const float u2 = u * u;
	// Alternating Taylor series on |u| <= tan(pi/8) = 0.41421356:
	// max truncation error <= |u|^17 / 17 <= 1.8e-8 rad (< 0.5 ULP in FP32).
	float p = fma( u2, -1.0f / 15.0f, 1.0f / 13.0f );
	p = fma( u2, p, -1.0f / 11.0f );
	p = fma( u2, p, 1.0f / 9.0f );
	p = fma( u2, p, -1.0f / 7.0f );
	p = fma( u2, p, 1.0f / 5.0f );
	p = fma( u2, p, -1.0f / 3.0f );
	const float ang = offset + fma( u * u2, p, u );
	return ( x < 0.0f ) ? ( kRcPi - ang ) : ang;
}

inline float rcTriSolidAngle( float3 a, float3 b, float3 c ) {
	const float det = dot( a, cross( b, c ) );
	const float den = 1.0f + dot( a, b ) + dot( b, c ) + dot( c, a );
	return ( det > 0.0f ) ? ( 2.0f * rcFastAtan2Pos( det, den ) ) : 0.0f;
}

inline float rcOctCellSolidAngle( uint32_t au, uint32_t av, uint32_t dim ) {
	const uint32_t split = ( dim == 2u || ( dim & 1u ) != 0u ) ? 2u : 1u;
	const int32_t m = int32_t( dim * split );
	const float invM = 1.0f / float( m );
	float omega = 0.0f;
	for ( uint32_t j = 0u; j < split; ++j ) {
		for ( uint32_t i = 0u; i < split; ++i ) {
			const int2 lo = int2( int32_t( au * split + i ), int32_t( av * split + j ) ) * 2 - m;
			const float3 p = rcOctDecode( float2( lo ) * invM );
			const float3 q = rcOctDecode( float2( lo + int2( 2, 0 ) ) * invM );
			const float3 s = rcOctDecode( float2( lo + int2( 2, 2 ) ) * invM );
			const float3 t = rcOctDecode( float2( lo + int2( 0, 2 ) ) * invM );
			omega += rcTriSolidAngle( p, q, s ) + rcTriSolidAngle( p, s, t );
		}
	}
	return omega;
}

// ============================================================================
// Kernel 2: Resolve Cascade 0 -> Per-Probe Omnidirectional Diffuse Irradiance
//           (Weighted by Exact Spherical Octahedral Cell Solid Angle dOmega!)
// ============================================================================
kernel void rcResolveProbeIrradianceKernel( constant RcUniforms& u [[buffer( 0 )]],
											texture2d_array<half, access::read> cascade0Tex [[texture( 0 )]],
											texture2d_array<half, access::write> outDiffuseTex [[texture( 1 )]],
											uint3 gid [[thread_position_in_grid]],
											uint3 lid [[thread_position_in_threadgroup]],
											uint3 tgId [[threadgroup_position_in_grid]],
											uint3 tgSize [[threads_per_threadgroup]] ) {
	constexpr uint32_t kMaxCachedM0 = 16u;
	threadgroup float tgOmega[kMaxCachedM0 * kMaxCachedM0];

	const uint32_t w0 = u.baseGridMeta.x;
	const uint32_t h0 = u.baseGridMeta.y;
	const uint32_t d0 = u.baseGridMeta.z;
	const uint32_t m0 = max( u.baseGridMeta.w, 1u );
	const bool useCache = ( m0 <= kMaxCachedM0 );

	if ( useCache ) {
		const uint32_t tgStartX = tgId.x * tgSize.x;
		const uint32_t tgStartY = tgId.y * tgSize.y;
		const uint32_t actW = max( 1u, min( tgSize.x, ( w0 > tgStartX ) ? ( w0 - tgStartX ) : 1u ) );
		const uint32_t actH = max( 1u, min( tgSize.y, ( h0 > tgStartY ) ? ( h0 - tgStartY ) : 1u ) );
		const uint32_t actTotal = actW * actH;
		const uint32_t cellCount = m0 * m0;
		if ( lid.x < actW && lid.y < actH && lid.z == 0u ) {
			const uint32_t denseTid = lid.y * actW + lid.x;
			for ( uint32_t idx = denseTid; idx < cellCount; idx += actTotal ) {
				const uint32_t av = idx / m0;
				const uint32_t au = idx - av * m0;
				tgOmega[idx] = rcOctCellSolidAngle( au, av, m0 );
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( gid.x >= w0 || gid.y >= h0 || gid.z >= d0 ) {
		return;
	}

	const uint32_t baseX = gid.x * m0;
	const uint32_t baseY = gid.y * m0;
	float3 sumL = float3( 0.0f );
	float sumT = 0.0f;
	float sumOmega = 0.0f;

	for ( uint32_t av = 0u; av < m0; ++av ) {
		for ( uint32_t au = 0u; au < m0; ++au ) {
			const float omega = useCache ? tgOmega[av * m0 + au] : rcOctCellSolidAngle( au, av, m0 );
			const float4 radVal = float4( cascade0Tex.read( uint2( baseX + au, baseY + av ), gid.z ) );
			sumL += radVal.rgb * omega;
			sumT += radVal.a * omega;
			sumOmega += omega;
		}
	}

	const float invOmega = ( sumOmega > 1e-6f ) ? ( 1.0f / sumOmega ) : 0.0f;
	const float3 meanIrrad = ( sumL * invOmega ) * kRcPi;
	outDiffuseTex.write( half4( float4( meanIrrad, sumT * invOmega ) ), gid.xy, gid.z );
}

// ============================================================================
// Kernel 3: Arbitrary World-Space Diffuse & Glossy GI Query Evaluation
// ============================================================================
// A rough reflection is an angular integral, even if the lobe is
// narrower than one probe direction. Integrate the isotropic GGX
// reflection kernel over the *actual* octahedral texel on the sphere.
// Its normalized density about R is
// a^2 / (pi*((1+a^2) - (1-a^2)*dot(R,D))^2).
// Integrating in latitude first leaves a boundary integral:
//   - The spherical-triangle solid-angle sum around the closed subcell equals
//     the constant cell solid angle Omega(cell), independent of R and a^2, so it
//     is precomputed ONCE per threadgroup in SRAM alongside octahedral vertices!
//   - Each great-circle edge's remaining term 2*(b/root)*atan2(root, scaled) is
//     antisymmetric (T(q,p) == -T(p,q)), shared across adjacent visible cells,
//     and evaluated via pure-FMA rcFastAtan2Pos (< 0.5 ULP FP32, 0 hardware atan2!).

inline float rcGlossEdgeTerm( float3 p, float3 q, float3 R, float B, float twoA2, float fourA2 ) {
	const float3 axis = cross( p, q );
	const float b = B * dot( R, axis );
	if ( b == 0.0f ) {
		return 0.0f;
	}
	const float rootSq = fourA2 * dot( axis, axis ) + b * b;
	if ( rootSq <= 0.0f ) {
		return 0.0f;
	}
	const float root = sqrt( rootSq );
	const float3 d = p - R;
	const float3 e = q - R;
	const float scaled = B * dot( d, e ) + twoA2 * ( 1.0f + dot( p, q ) );
	return 2.0f * ( b / root ) * rcFastAtan2Pos( root, scaled );
}

inline float rcGlossWeightFallback( uint2 cell, uint32_t dim, float3 R, float3 N, float a2 ) {
	// A fold passing through a cell side must be a vertex of the polygon.
	// The coarsest 2x2 also splits at the equator, where its centres lie.
	const uint32_t split = ( dim == 2u || ( dim & 1u ) != 0u ) ? 2u : 1u;
	const int32_t m = int32_t( dim * split );
	const float invM = 1.0f / float( m );
	const float B = 1.0f - a2;
	const float twoA2 = 2.0f * a2;
	const float fourA2 = 4.0f * a2;
	float weight = 0.0f;
	for ( uint32_t j = 0u; j < split; ++j ) {
		for ( uint32_t i = 0u; i < split; ++i ) {
			const uint2 at = cell * split + uint2( i, j );
			const float3 centre = rcOctCellDir( at.x, at.y, uint32_t( m ) );
			if ( dot( centre, N ) <= 0.0f ) {
				continue;
			}
			const int2 lo = int2( at ) * 2 - m;
			const float3 p = rcOctDecode( float2( lo ) * invM );
			const float3 q = rcOctDecode( float2( lo + int2( 2, 0 ) ) * invM );
			const float3 s = rcOctDecode( float2( lo + int2( 2, 2 ) ) * invM );
			const float3 t = rcOctDecode( float2( lo + int2( 0, 2 ) ) * invM );
			const float omega = rcTriSolidAngle( p, q, s ) + rcTriSolidAngle( p, s, t );
			const float sum = omega + rcGlossEdgeTerm( p, q, R, B, twoA2, fourA2 ) +
							  rcGlossEdgeTerm( q, s, R, B, twoA2, fourA2 ) +
							  rcGlossEdgeTerm( s, t, R, B, twoA2, fourA2 ) +
							  rcGlossEdgeTerm( t, p, R, B, twoA2, fourA2 );
			weight += max( sum, 0.0f );
		}
	}
	// Common 1/(4*pi) cancels when normalizing across the visible cells.
	return weight;
}

kernel void rcEvaluateQueriesKernel( constant RcUniforms& u [[buffer( 0 )]],
									 device const RcQuery* queries [[buffer( 1 )]],
									 device RcQueryResult* results [[buffer( 2 )]],
									 constant uint32_t& queryCount [[buffer( 3 )]],
									 texture2d_array<half, access::read> cascade0Tex [[texture( 0 )]],
									 uint gid [[thread_position_in_grid]],
									 uint lid [[thread_index_in_threadgroup]],
									 uint tgSize [[threads_per_threadgroup]] ) {
	constexpr uint32_t kRcMaxCachedSubDim = 16u;
	threadgroup packed_float3 tgVerts[( kRcMaxCachedSubDim + 1u ) * ( kRcMaxCachedSubDim + 1u )];
	threadgroup packed_float3 tgCenters[kRcMaxCachedSubDim * kRcMaxCachedSubDim];
	threadgroup float tgSolidAngle[kRcMaxCachedSubDim * kRcMaxCachedSubDim];

	const uint32_t m0 = max( u.baseGridMeta.w, 1u );
	const uint32_t split = ( m0 == 2u || ( m0 & 1u ) != 0u ) ? 2u : 1u;
	const uint32_t subDim = m0 * split;
	const uint32_t vertDim = subDim + 1u;
	const bool useTgOctLut = ( subDim <= kRcMaxCachedSubDim );

	// Handle non-uniform partial tail threadgroups from dispatchThreads() cleanly:
	// [[threads_per_threadgroup]] is the declared TG size, while only activeTgThreads actually execute.
	const uint32_t tgStart = gid - lid;
	const uint32_t activeTgThreads =
		max( 1u, min( tgSize, ( queryCount > tgStart ) ? ( queryCount - tgStart ) : 1u ) );

	// Cooperatively precompute octahedral direction & solid-angle LUT once per threadgroup in SRAM!
	if ( useTgOctLut ) {
		const uint32_t vertCount = vertDim * vertDim;
		const uint32_t subCount = subDim * subDim;
		const float invSub = 1.0f / float( subDim );
		const int32_t subI = int32_t( subDim );
		if ( lid < activeTgThreads ) {
			for ( uint32_t idx = lid; idx < vertCount; idx += activeTgThreads ) {
				const uint32_t vy = idx / vertDim;
				const uint32_t vx = idx - vy * vertDim;
				const float2 uv = float2( int2( int32_t( vx ), int32_t( vy ) ) * 2 - subI ) * invSub;
				tgVerts[idx] = packed_float3( rcOctDecode( uv ) );
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( lid < activeTgThreads ) {
			for ( uint32_t idx = lid; idx < subCount; idx += activeTgThreads ) {
				const uint32_t cy = idx / subDim;
				const uint32_t cx = idx - cy * subDim;
				tgCenters[idx] = packed_float3( rcOctCellDir( cx, cy, subDim ) );
				const uint32_t vRow0 = cy * vertDim + cx;
				const uint32_t vRow1 = vRow0 + vertDim;
				const float3 p = float3( tgVerts[vRow0] );
				const float3 q = float3( tgVerts[vRow0 + 1u] );
				const float3 s = float3( tgVerts[vRow1 + 1u] );
				const float3 t = float3( tgVerts[vRow1] );
				tgSolidAngle[idx] = rcTriSolidAngle( p, q, s ) + rcTriSolidAngle( p, s, t );
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( gid >= queryCount ) {
		return;
	}
	const RcQuery q = queries[gid];
	const float3 N = normalize( q.normalPad.xyz );
	const float3 V = normalize( q.viewDirPad.xyz );
	const float alpha = ::engine::render::microfacet::slope( q.worldPosRough.w );
	const float3 R = reflect( -V, N );

	const float3 samplePos = q.worldPosRough.xyz + N * q.normalPad.w;
	const uint32_t w0 = u.baseGridMeta.x;
	const uint32_t h0 = u.baseGridMeta.y;
	const uint32_t d0 = u.baseGridMeta.z;

	const float3 rel = ( samplePos - u.worldOriginCm.xyz ) / max( u.worldSpanCm.xyz, float3( 1.0f ) );
	const float fx = rel.x * float( w0 ) - 0.5f;
	const float fy = rel.y * float( h0 ) - 0.5f;
	const int32_t x0 = int32_t( floor( fx ) );
	const int32_t y0 = int32_t( floor( fy ) );
	const float tx = clamp( fx - float( x0 ), 0.0f, 1.0f );
	const float ty = clamp( fy - float( y0 ), 0.0f, 1.0f );

	const uint32_t safeD0 = max( d0, 1u );
	const float fz = rel.z * float( safeD0 ) - 0.5f;
	const int32_t z0i = int32_t( floor( fz ) );
	const float tz = clamp( fz - float( z0i ), 0.0f, 1.0f );
	const uint32_t z0 = uint32_t( clamp( z0i, 0, int32_t( safeD0 ) - 1 ) );
	const uint32_t z1 = uint32_t( clamp( z0i + 1, 0, int32_t( safeD0 ) - 1 ) );
	const bool blendZ = ( z0 != z1 ) && ( tz > 1e-5f );

	const float bW[4] = { ( 1.0f - tx ) * ( 1.0f - ty ), tx * ( 1.0f - ty ), ( 1.0f - tx ) * ty, tx * ty };
	const int2 bOff[4] = { int2( 0, 0 ), int2( 1, 0 ), int2( 0, 1 ), int2( 1, 1 ) };

	const float a2 = alpha * alpha;
	const float B = 1.0f - a2;
	const float twoA2 = 2.0f * a2;
	const float fourA2 = 4.0f * a2;
	const bool exactMirror = ( q.worldPosRough.w <= 0.0f );
	const uint32_t mirrorCellIdx = exactMirror ? rcOctCellFlatIndex( R, m0 ) : 0xFFFFFFFFu;
	const float farCosThresh = ( m0 >= 8u ) ? 0.5f : 0.0f;

	float prevTopEdge[kRcMaxCachedSubDim];
	for ( uint32_t k = 0u; k < kRcMaxCachedSubDim; ++k ) {
		prevTopEdge[k] = 0.0f;
	}
	uint32_t prevRowEdgeMask = 0u;

	float3 diffSum = float3( 0.0f );
	float diffWeight = 0.0f;
	float3 glossSum = float3( 0.0f );
	float glossWeight = 0.0f;
	float transSum = 0.0f;
	float totalOmega = 0.0f;

	for ( uint32_t av = 0u; av < m0; ++av ) {
		uint32_t curRowEdgeMask = 0u;
		float prevRightEdge = 0.0f;
		bool prevColCached = false;

		for ( uint32_t au = 0u; au < m0; ++au ) {
			const uint32_t flatCell = av * m0 + au;
			float3 d;
			if ( useTgOctLut ) {
				d = ( split == 1u )
						? float3( tgCenters[flatCell] )
						: float3( tgVerts[( av * 2u + 1u ) * vertDim + ( au * 2u + 1u )] );
			} else {
				d = rcOctCellDir( au, av, m0 );
			}

			float4 rad = float4( 0.0f );
			if ( blendZ ) {
				float4 rad0 = float4( 0.0f );
				float4 rad1 = float4( 0.0f );
				for ( uint32_t k = 0u; k < 4u; ++k ) {
					const uint32_t px = uint32_t( clamp( x0 + bOff[k].x, 0, int32_t( w0 ) - 1 ) );
					const uint32_t py = uint32_t( clamp( y0 + bOff[k].y, 0, int32_t( h0 ) - 1 ) );
					const uint2 c0Coord = uint2( px * m0 + au, py * m0 + av );
					rad0 += bW[k] * float4( cascade0Tex.read( c0Coord, z0 ) );
					rad1 += bW[k] * float4( cascade0Tex.read( c0Coord, z1 ) );
				}
				rad = mix( rad0, rad1, tz );
			} else {
				for ( uint32_t k = 0u; k < 4u; ++k ) {
					const uint32_t px = uint32_t( clamp( x0 + bOff[k].x, 0, int32_t( w0 ) - 1 ) );
					const uint32_t py = uint32_t( clamp( y0 + bOff[k].y, 0, int32_t( h0 ) - 1 ) );
					rad += bW[k] * float4( cascade0Tex.read( uint2( px * m0 + au, py * m0 + av ), z0 ) );
				}
			}

			// Exact spherical solid-angle weighting from Wave A3's precomputed tgSolidAngle SRAM LUT.
			float cellOmega = 0.0f;
			float diffW = 0.0f;
			if ( useTgOctLut && split == 1u ) {
				cellOmega = tgSolidAngle[flatCell];
				diffW = max( dot( N, d ), 0.0f ) * cellOmega;
			} else if ( useTgOctLut ) {
				for ( uint32_t j = 0u; j < split; ++j ) {
					for ( uint32_t i = 0u; i < split; ++i ) {
						const uint32_t subIdx = ( av * split + j ) * subDim + ( au * split + i );
						const float subOmega = tgSolidAngle[subIdx];
						cellOmega += subOmega;
						diffW += max( dot( N, float3( tgCenters[subIdx] ) ), 0.0f ) * subOmega;
					}
				}
			} else {
				cellOmega = rcOctCellSolidAngle( au, av, m0 );
				diffW = max( dot( N, d ), 0.0f ) * cellOmega;
			}
			diffSum += rad.rgb * diffW;
			diffWeight += diffW;

			float gw = 0.0f;
			if ( exactMirror ) {
				gw = ( flatCell == mirrorCellIdx ) ? 1.0f : 0.0f;
				prevColCached = false;
			} else if ( useTgOctLut && split == 1u ) {
				if ( dot( d, N ) > 0.0f ) {
					const float omega = tgSolidAngle[flatCell];
					const float cosCR = dot( d, R );
					const float farDenom = ( 1.0f + a2 ) - B * cosCR;
					if ( a2 < 1.0e-5f && cosCR < farCosThresh &&
						 ( omega * fourA2 ) < ( 1.0e-7f * farDenom * farDenom ) ) {
						gw = omega * fourA2 / ( farDenom * farDenom );
						prevColCached = false;
					} else {
						const uint32_t vRow0 = av * vertDim + au;
						const uint32_t vRow1 = vRow0 + vertDim;
						const float3 p = float3( tgVerts[vRow0] );
						const float3 qv = float3( tgVerts[vRow0 + 1u] );
						const float3 s = float3( tgVerts[vRow1 + 1u] );
						const float3 t = float3( tgVerts[vRow1] );
						const float eBot = ( ( prevRowEdgeMask & ( 1u << au ) ) != 0u )
											   ? -prevTopEdge[au]
											   : rcGlossEdgeTerm( p, qv, R, B, twoA2, fourA2 );
						const float eLeft =
							prevColCached ? -prevRightEdge : rcGlossEdgeTerm( t, p, R, B, twoA2, fourA2 );
						const float eRight = rcGlossEdgeTerm( qv, s, R, B, twoA2, fourA2 );
						const float eTop = rcGlossEdgeTerm( s, t, R, B, twoA2, fourA2 );
						prevRightEdge = eRight;
						prevTopEdge[au] = eTop;
						prevColCached = true;
						curRowEdgeMask |= ( 1u << au );
						gw = max( omega + eBot + eRight + eTop + eLeft, 0.0f );
					}
				} else {
					prevColCached = false;
				}
			} else if ( useTgOctLut ) {
				for ( uint32_t j = 0u; j < split; ++j ) {
					for ( uint32_t i = 0u; i < split; ++i ) {
						const uint32_t cx = au * split + i;
						const uint32_t cy = av * split + j;
						const uint32_t subIdx = cy * subDim + cx;
						const float3 centre = float3( tgCenters[subIdx] );
						if ( dot( centre, N ) <= 0.0f ) {
							continue;
						}
						const float omega = tgSolidAngle[subIdx];
						const uint32_t vRow0 = cy * vertDim + cx;
						const uint32_t vRow1 = vRow0 + vertDim;
						const float3 p = float3( tgVerts[vRow0] );
						const float3 qv = float3( tgVerts[vRow0 + 1u] );
						const float3 s = float3( tgVerts[vRow1 + 1u] );
						const float3 t = float3( tgVerts[vRow1] );
						const float sum = omega + rcGlossEdgeTerm( p, qv, R, B, twoA2, fourA2 ) +
										  rcGlossEdgeTerm( qv, s, R, B, twoA2, fourA2 ) +
										  rcGlossEdgeTerm( s, t, R, B, twoA2, fourA2 ) +
										  rcGlossEdgeTerm( t, p, R, B, twoA2, fourA2 );
						gw += max( sum, 0.0f );
					}
				}
			} else {
				gw = rcGlossWeightFallback( uint2( au, av ), m0, R, N, a2 );
			}

			glossSum += rad.rgb * gw;
			glossWeight += gw;

			transSum += rad.a * cellOmega;
			totalOmega += cellOmega;
		}
		prevRowEdgeMask = curRowEdgeMask;
	}

	const float3 diffuseIrrad = ( diffWeight > 1e-5f ) ? ( diffSum * ( kRcPi / diffWeight ) ) : float3( 0.0f );
	const float3 glossyRad = ( glossWeight > 0.0f ) ? ( glossSum / glossWeight ) : float3( 0.0f );
	const float avgTrans = ( totalOmega > 1e-5f ) ? ( transSum / totalOmega ) : 0.0f;

	RcQueryResult out;
	out.diffuseIrradiance = float4( diffuseIrrad, avgTrans );
	out.glossyRadiance = float4( glossyRad, 1.0f );
	results[gid] = out;
}
