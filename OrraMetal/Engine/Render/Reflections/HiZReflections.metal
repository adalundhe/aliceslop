#ifndef ORRA_RENDER_MICROFACET_H_INCLUDED
#include "Engine/Render/PBR/Microfacet.h"
#endif
#ifndef ORRA_RENDER_CHECKERBOARD_TAA_H
#include "Engine/Render/TAA/CheckerboardTAA.h"
#endif
#ifndef ORRA_ENGINE_RENDER_HIZ_GRID_H
#include "Engine/Render/Reflections/HiZGrid.h"
#endif
using engine::render::reflections::HiZGrid;
using engine::render::reflections::hizGrid;
using engine::render::reflections::hizCell;
using engine::render::reflections::hizBoundary;

using namespace metal;
using namespace engine::render::taa;

// ============================================================================
// Shared Hi-Z SSR Math Helpers (Reversed-Z, Orthonormal Basis, GGX VNDF, GI)
// ============================================================================
inline float3 hizSafeNormalize( float3 v ) {
	return v * rsqrt( max( dot( v, v ), 1e-12f ) );
}

inline half3 hizSafeNormalizeHalf( half3 v ) {
	return v * rsqrt( max( dot( v, v ), 1e-4h ) );
}

inline half hizLumaHalf( half3 rgb ) {
	return dot( rgb, half3( 0.2126h, 0.7152h, 0.0722h ) );
}

inline half3 hizRgbToYCoCgHalf( half3 rgb ) {
	const half co = rgb.r - rgb.b;
	const half tmp = rgb.b + 0.5h * co;
	const half cg = rgb.g - tmp;
	const half y = tmp + 0.5h * cg;
	return half3( y, co, cg );
}

inline half3 hizYCoCgToRgbHalf( half3 ycocg ) {
	const half tmp = ycocg.x - 0.5h * ycocg.z;
	const half g = ycocg.z + tmp;
	const half b = tmp - 0.5h * ycocg.y;
	const half r = b + ycocg.y;
	return max( half3( 0.0h ), half3( r, g, b ) );
}

inline half3 hizKarisCompressHalf( half3 rgb ) {
	return rgb / ( 1.0h + max( hizLumaHalf( rgb ), 0.0h ) );
}

inline half3 hizKarisDecompressHalf( half3 c ) {
	return c / max( 1.0h - hizLumaHalf( c ), 1e-4h );
}

inline float hizReversedZToLinearCm( float z, float nearCm, float farCm ) {
	const float denom = max( z * ( farCm - nearCm ) + nearCm, 1e-5f );
	return ( nearCm * farCm ) / denom;
}

// Spatio-temporal R2 low-discrepancy + IGN noise pair in (0, 1)^2 for stochastic GGX.
inline float2 hizBlueNoise2( uint2 px, uint frameIndex ) {
	const float2 fpx = float2( px );
	const float t = float( frameIndex & 63u );
	const float n0 = fract( 52.9829189f * fract( dot( fpx + float2( t * 5.588238f, t * 3.171573f ),
													  float2( 0.06711056f, 0.00583715f ) ) ) );
	const float n1 =
		fract( n0 * 0.75487766f +
			   float( ( px.x * 1973u + px.y * 9277u + frameIndex * 26699u ) & 1023u ) * ( 1.0f / 1024.0f ) );
	return float2( n0, n1 );
}


// 4-Key-Time 3D Voxel GI / Irradiance Volume + Analytic Sky Reflection Fallback.
inline half3 sampleVoxelIrradianceAndSky( float3 worldPos, float3 reflDir, float effRoughness,
										  constant HiZReflectUniforms& u, texture3d<half> irradianceVol0,
										  texture3d<half> irradianceVol1 ) {
	constexpr sampler volSampler( filter::linear, address::clamp_to_edge );

	// 4 key-times across the day-night cycle smoothly interpolated between adjacent baked volumes.
	const half keyBlend = half( fract( saturate( u.cameraPosTime.w ) * 4.0f ) );
	const float3 probeOffsetPos = worldPos + reflDir * mix( 45.0f, 160.0f, effRoughness );
	const float3 uvw =
		saturate( ( probeOffsetPos - u.irradianceOriginInvSpan.xyz ) * u.irradianceOriginInvSpan.w );

	const half3 irr0 = irradianceVol0.sample( volSampler, uvw ).rgb;
	const half3 irr1 = irradianceVol1.sample( volSampler, uvw ).rgb;
	const half3 voxelGi = mix( irr0, irr1, keyBlend ) * half( u.skyHorizon.w );

	// Sky reflection contribution (Z-up world matching OrraMetal City convention).
	// x^0.75 == sqrt(x * sqrt(x)) avoids transcendental pow()!
	const half upFactor = saturate( half( reflDir.z ) * 0.5h + 0.5h );
	const half upCurve = sqrt( upFactor * sqrt( upFactor ) );
	const half3 skyGrad = mix( half3( u.skyHorizon.rgb ), half3( u.skyZenithFilm.rgb ), upCurve );
	const half skyVis = smoothstep( -0.05h, 0.45h, half( reflDir.z ) );
	return max( half3( 0.0h ),
				mix( voxelGi, voxelGi * 0.35h + skyGrad, skyVis * ( 1.0h - 0.5h * half( effRoughness ) ) ) );
}

// ============================================================================
// 2. Half-Resolution Stochastic GGX VNDF Hi-Z Screen-Space Reflections
// Zero divisions & zero exp2 inside the 32-step loop, direct integer .read()
// on Hi-Z/G-buffer, and hit-gated 3D Voxel GI fallback!
// ============================================================================
// Visibility alone. Kept independent of the lit fallback and the BRDF.
// Same depth convention and centimetre camera as hiZReflectKernel.
struct HiZSurfaceHit {
    bool valid;
    float2 uv;
    float distanceCm;
};
inline HiZSurfaceHit hizSurfaceHit(
    constant HiZReflectUniforms& u,texture2d<float> hiZDepth,texture2d<half> gbufNormalRough,
    threadgroup const HiZGrid* levels,float3 worldPos,float3 rayOrigin,
    float3 R,float2 xi,float2 uv,float2 fullSize) {
	const float3 rayEnd = rayOrigin + R * u.maxRayDistCm;

	const float4 clip0 = u.viewProj * float4( rayOrigin, 1.0f );
	float4 clip1 = u.viewProj * float4( rayEnd, 1.0f );
	const float minClipW = max( u.nearPlaneCm * 1.15f, 0.1f );
	if ( clip1.w < minClipW && clip0.w > minClipW ) {
		const float alphaClip = saturate( ( clip0.w - minClipW ) / max( clip0.w - clip1.w, 1e-5f ) );
		clip1 = mix( clip0, clip1, alphaClip );
	}

	const float invW0 = 1.0f / max( clip0.w, 1e-4f );
	const float invW1 = 1.0f / max( clip1.w, 1e-4f );
	const float3 ss0 = float3( 0.5f + 0.5f * clip0.x * invW0, 0.5f - 0.5f * clip0.y * invW0, clip0.z * invW0 );
	const float3 ss1 = float3( 0.5f + 0.5f * clip1.x * invW1, 0.5f - 0.5f * clip1.y * invW1, clip1.z * invW1 );
	const float3 rayDelta = ss1 - ss0;
	const float2 pixelDelta = rayDelta.xy * fullSize;
	const float rayPixelLen = max( length( pixelDelta ), 1e-4f );

	// Precompute loop-invariant reciprocals (zero divisions inside the 32-step loop!).
	const int maxMip = min( max( int( u.hiZMipCount ) - 1, 0 ), 15 );
	const uint maxSteps = max( u.maxSteps, 1u );
	const bool2 activeAxis = abs( rayDelta.xy ) > float2( 1e-7f );
	const float2 invSafeDelta = select( float2( 0.0f ), 1.0f / select( float2( 1.0f ), rayDelta.xy, activeAxis ),
										activeAxis );
	const float2 stepEdgeOffset = select( float2( 0.0f ), float2( 1.0f ), rayDelta.xy >= float2( 0.0f ) );
	const float minStepT = max( 1.0f / rayPixelLen, 1e-5f );

	// Start 1.5 full-res pixels along the ray to prevent self-intersection.
	float t = min( ( 1.5f + xi.x * 1.0f ) / rayPixelLen, 0.99f );
	int mip = 0;
	bool hit = false;
	float2 hitUv = uv;
	float hitDistCm = u.maxRayDistCm;

	for ( uint step = 0u; step < maxSteps; ++step ) {
		if ( t >= 1.0f ) {
			break;
		}
		const float3 curr = ss0 + rayDelta * t;
		if ( any( curr.xy < float2( 0.0f ) ) || any( curr.xy > float2( 1.0f ) ) || curr.z <= 0.0f ) {
			break;
		}

		const uint m = uint( mip );
        const HiZGrid level=levels[m];
        const uint2 cellCoordU=hizCell(level,curr.xy);
		const float hiZ = hiZDepth.read( cellCoordU, m ).r;

		const float2 nextBoundaryUv = hizBoundary(level,cellCoordU,stepEdgeOffset);
		const float2 dt = select( float2( 1.0f ), ( nextBoundaryUv - ss0.xy ) * invSafeDelta, activeAxis );
		const float tNext = min( 1.0f, max( min( dt.x, dt.y ) + 1e-5f, t + minStepT ) );
		const float zAtExit = ss0.z + rayDelta.z * tNext;

		// Reversed-Z: ray stays strictly in front of ALL geometry in this mip cell iff both entry
		// and exit depths exceed hiZ (Uludag 2014 exact cell-crossing test).
		if ( curr.z > hiZ && zAtExit > hiZ ) {
			t = tNext;
			mip = min( mip + 1, maxMip );
		} else if ( mip > 0 ) {
			// Crossing occurs inside this coarse cell: descend mip WITHOUT advancing t so we never overshoot!
			mip -= 1;
		} else {
			if ( hiZ > 1e-6f ) {
				const float zSegMin = min( curr.z, zAtExit );
				const float zSegMax = max( curr.z, zAtExit );
				const float crossedZ = ( zSegMax >= hiZ && zSegMin <= hiZ ) ? hiZ : curr.z;
				const float rayLin = hizReversedZToLinearCm( crossedZ, u.nearPlaneCm, u.farPlaneCm );
				const float surfLin = hizReversedZToLinearCm( hiZ, u.nearPlaneCm, u.farPlaneCm );
				const float thickness = rayLin - surfLin;
				if ( thickness >= -3.5f && thickness <= u.thicknessCm ) {
					const float3 hitN = hizSafeNormalize( float3( gbufNormalRough.read( cellCoordU ).xyz ) );
					// Reject backface hits (ray travelling in same direction as hit surface normal).
					if ( dot( hitN, R ) < 0.25f ) {
						hit = true;
						hitUv = curr.xy;
						const float2 hitNdc = float2( curr.xy.x * 2.0f - 1.0f, 1.0f - curr.xy.y * 2.0f );
						const float4 hitWorldH = u.invViewProj * float4( hitNdc, hiZ, 1.0f );
						const float3 hitWorld = hitWorldH.xyz / max( abs( hitWorldH.w ), 1e-6f );
						hitDistCm = length( hitWorld - worldPos );
						break;
					}
				}
			}
			t = tNext;
		}
	}
    return {hit,hitUv,hitDistCm};
}
inline half hizSurfaceConfidence(float2 hitUv,float effRough,float hitDistCm,constant HiZReflectUniforms& u) {
    half confidence;
		const float2 edgeDist = min( hitUv, 1.0f - hitUv );
		const float screenFade = smoothstep( 0.0f, 0.08f, min( edgeDist.x, edgeDist.y ) );
		// The confidence shoulder can extend to a mirror. At cutoff zero
		// its upper edge must remain strictly above its lower edge.
		const float roughFade =
			1.0f - smoothstep( max( u.roughnessCutoff - 0.15f, 0.0f ), u.roughnessCutoff + 0.05f, effRough );
		const float distFade = 1.0f - smoothstep( 0.75f * u.maxRayDistCm, u.maxRayDistCm, hitDistCm );
		confidence = half( saturate( screenFade * roughFade * distFade ) );
    return confidence;
}

kernel void hiZReflectKernel(
	uint2 gid [[thread_position_in_grid]], uint2 tid [[thread_position_in_threadgroup]],
	constant HiZReflectUniforms& u [[buffer( 0 )]], texture2d<float> hiZDepth [[texture( 0 )]],
	texture2d<half> sceneColor [[texture( 1 )]], texture2d<half> gbufNormalRough [[texture( 2 )]],
	texture2d<half> gbufWetnessMotion [[texture( 3 )]], texture3d<half> irradianceVol0 [[texture( 4 )]],
	texture3d<half> irradianceVol1 [[texture( 5 )]],
	texture2d<half, access::write> outReflectRaw [[texture( 6 )]],
	texture2d<half, access::write> outReflectHitDist [[texture( 7 )]] ) {
	const uint2 fullSizeU = uint2( u.viewportFullHalf.xy );
	const uint halfW = uint( u.viewportFullHalf.z );
	const uint halfH = uint( u.viewportFullHalf.w );

    threadgroup HiZGrid levels[16];
    const uint linTid=tid.y*16u+tid.x;
    if(linTid<16u)levels[linTid]=hizGrid(fullSizeU,linTid);
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( gid.x >= halfW || gid.y >= halfH ) {
		return;
	}

	constexpr sampler linearClamp( filter::linear, address::clamp_to_edge );

	const float2 fullSize = u.viewportFullHalf.xy;
	const uint2 fullMax = fullSizeU - 1u;
	const uint2 fullCoord = min( gid * 2u, fullMax );
	const float2 uv = ( float2( fullCoord ) + 0.5f ) / fullSize;

	const float depth = hiZDepth.read( fullCoord, 0u ).r;
	if ( depth <= 1e-6f ) {
		outReflectRaw.write( half4( 0.0h ), gid );
		outReflectHitDist.write( half4( 0.0h ), gid );
		return;
	}

	const half4 nr = gbufNormalRough.read( fullCoord );
	const half4 wm = gbufWetnessMotion.read( fullCoord );
	const float3 N = hizSafeNormalize( float3( nr.xyz ) );
	const float roughness = saturate( float( nr.w ) );
	const float wetness = saturate( float( wm.x ) );

	// Reconstruct world-space surface position from reversed-Z depth.
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	const float4 worldH = u.invViewProj * float4( ndc, depth, 1.0f );
	const float3 worldPos = worldH.xyz / max( abs( worldH.w ), 1e-6f );
	const float3 V = hizSafeNormalize( u.cameraPosTime.xyz - worldPos );

	// Fractional cover interpolates between exposed stock and the liquid.
	// A fully covered polished substrate must resolve to the same free surface.
	const float effRough = wetness >= 1.f ? u.skyZenithFilm.w : mix( roughness, u.skyZenithFilm.w, wetness );

	// Early-out dry/rough surfaces directly to 4-key-time 3D Voxel GI / Irradiance Volume!
	if ( effRough > u.roughnessCutoff && wetness < u.wetnessFloor ) {
		const float3 mirrorR = reflect( -V, N );
		const half3 fallback =
			sampleVoxelIrradianceAndSky( worldPos, mirrorR, effRough, u, irradianceVol0, irradianceVol1 );
		outReflectRaw.write( half4( fallback, 0.0h ), gid );
		outReflectHitDist.write( half4( 0.0h, half( effRough ), 0.0h, 0.0h ), gid );
		return;
	}

	// Stochastic GGX VNDF importance-sampled reflection ray.
	const float2 xi = hizBlueNoise2( gid, u.frameIndex );
	const float3 R = ::engine::render::microfacet::reflectionDirection(
		V, N, effRough, xi );

	// Project ray start and clip-space-safe ray end into screen-space UVZ.
	const float startLinCm = hizReversedZToLinearCm( depth, u.nearPlaneCm, u.farPlaneCm );
	const float3 rayOrigin = worldPos + N * clamp( startLinCm * 0.004f, 0.75f, 4.0f );
    const auto contact=hizSurfaceHit(u,hiZDepth,gbufNormalRough,levels,
                                     worldPos,rayOrigin,R,xi,uv,fullSize);
    const bool hit=contact.valid;
    const float2 hitUv=contact.uv;
    const float hitDistCm=contact.distanceCm;

	// Hit-gated 3D Voxel GI fallback: skip 2x 3D texture reads on confident wet-street hits!
	half3 reflColor = half3( 0.0h );
	half confidence = 0.0h;

	if ( hit ) {
        confidence=hizSurfaceConfidence(hitUv,effRough,hitDistCm,u);

		const half3 hitRgb = sceneColor.sample( linearClamp, hitUv ).rgb;
		reflColor = max( half3( 0.0h ), hitRgb );
	}

	if ( !hit || confidence < 0.999h ) {
		const half3 fallback =
			sampleVoxelIrradianceAndSky( worldPos, R, effRough, u, irradianceVol0, irradianceVol1 );
		reflColor = hit ? mix( fallback, reflColor, confidence ) : fallback;
	}

	// Contact-hardening filter radius in half-res pixels: tight (0..1 px) near contact points,
	// widening smoothly with hit distance * effective roughness cone angle.
	const half coneRadiusPx = half( clamp( ( hitDistCm * effRough ) / max( startLinCm * 0.18f, 1.0f ), 0.0f, 4.0f ) );
	outReflectRaw.write( half4( max( half3( 0.0h ), reflColor ), confidence ), gid );
	outReflectHitDist.write( half4( coneRadiusPx, half( effRough ), 0.0h, 0.0h ), gid );
}

// ============================================================================
// 3. Contact-Hardening Temporal-Spatial Variance-Guided Bilateral Denoiser
// Stage-1 20x20 SRAM Dry/Rough Tile Early-Out + Stage-2 20x20 SRAM Bilateral
// (9x fewer global texture reads, 4-squaring normal weight, single half exp2!)
// ============================================================================
kernel void hiZReflectFilterKernel(
	uint2 gid [[thread_position_in_grid]], uint2 tid [[thread_position_in_threadgroup]],
	uint2 tgId [[threadgroup_position_in_grid]], constant HiZReflectUniforms& u [[buffer( 0 )]],
	texture2d<half> reflectRaw [[texture( 0 )]], texture2d<half> reflectHitDist [[texture( 1 )]],
	texture2d<half> prevReflectFiltered [[texture( 2 )]], texture2d<float> hiZDepth [[texture( 3 )]],
	texture2d<half> gbufNormalRough [[texture( 4 )]], texture2d<half> gbufWetnessMotion [[texture( 5 )]],
	texture2d<half, access::write> outReflectFiltered [[texture( 6 )]] ) {
	const uint halfW = uint( u.viewportFullHalf.z );
	const uint halfH = uint( u.viewportFullHalf.w );
	const int2 maxHalf = int2( int( halfW ) - 1, int( halfH ) - 1 );
	const int2 tileOrigin = int2( tgId * 16u ) - int2( 2, 2 );
	const uint linTid = tid.y * 16u + tid.x;
	const bool inBounds = ( gid.x < halfW ) && ( gid.y < halfH );

	// Stage 1: Cooperatively cache 20x20 raw reflections & check if ANY pixel in tile has SSR hit!
	threadgroup half4 tgRaw[20][20];
	threadgroup atomic_uint tgHasRefl;
	if ( linTid == 0u ) {
		atomic_store_explicit( &tgHasRefl, 0u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	half localMaxConf = 0.0h;
	for ( uint idx = linTid; idx < 400u; idx += 256u ) {
		const uint ly = idx / 20u;
		const uint lx = idx - ly * 20u;
		const uint2 q = uint2( clamp( tileOrigin + int2( int( lx ), int( ly ) ), int2( 0 ), maxHalf ) );
		const half4 raw = reflectRaw.read( q );
		tgRaw[ly][lx] = raw;
		localMaxConf = max( localMaxConf, raw.a );
	}
	if ( simd_any( localMaxConf > 0.001h ) && simd_is_first() ) {
		atomic_store_explicit( &tgHasRefl, 1u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint cx = tid.x + 2u;
	const uint cy = tid.y + 2u;
	const half4 centerRaw = tgRaw[cy][cx];

	// Dry/rough masonry & sky tiles (max confidence <= 0.001h): skip 100% of G-buffer reads & bilateral math!
	if ( atomic_load_explicit( &tgHasRefl, memory_order_relaxed ) == 0u ) {
		if ( inBounds ) {
			outReflectFiltered.write( max( half4( 0.0h ), centerRaw ), gid );
		}
		return;
	}

	// Stage 2: Active reflective tile — cooperatively cache 20x20 linear depth & normal/roughness in SRAM!
	threadgroup float tgDepthLin[20][20];
	threadgroup half4 tgNormRough[20][20];
	const uint2 fullMax = uint2( u.viewportFullHalf.xy ) - 1u;

	for ( uint idx = linTid; idx < 400u; idx += 256u ) {
		const uint ly = idx / 20u;
		const uint lx = idx - ly * 20u;
		const uint2 q = uint2( clamp( tileOrigin + int2( int( lx ), int( ly ) ), int2( 0 ), maxHalf ) );
		const uint2 fullQ = min( q * 2u, fullMax );
		const float qZ = hiZDepth.read( fullQ, 0u ).r;
		tgDepthLin[ly][lx] = ( qZ > 1e-6f ) ? hizReversedZToLinearCm( qZ, u.nearPlaneCm, u.farPlaneCm ) : 0.0f;
		const half3 qN = hizSafeNormalizeHalf( gbufNormalRough.read( fullQ ).xyz );
		const half qRough = reflectHitDist.read( q ).g;
		tgNormRough[ly][lx] = half4( qN, qRough );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( !inBounds ) {
		return;
	}

	const float centerLin = tgDepthLin[cy][cx];
	if ( centerLin <= 0.0f ) {
		outReflectFiltered.write( half4( 0.0h ), gid );
		return;
	}

	const half4 centerNR = tgNormRough[cy][cx];
	const half3 centerN = centerNR.xyz;
	const half centerRough = centerNR.w;
	const half coneRadius = reflectHitDist.read( gid ).r;

	// Contact-hardening step stride: 1 px on sharp contact reflections, 2 px on broad rough lobes.
	const int stride = ( coneRadius > 1.5h ) ? 2 : 1;

	// Center (0, 0) has exact bilateral weight 1.0h — initialize sums & YCoCg moments directly!
	half3 spatialSum = centerRaw.rgb;
	half confSum = centerRaw.a;
	half weightSum = 1.0h;

	const half3 cYcc = hizRgbToYCoCgHalf( hizKarisCompressHalf( centerRaw.rgb ) );
	half3 m1 = cYcc;
	half3 m2 = cYcc * cYcc;
	half3 minY = cYcc;
	half3 maxY = cYcc;

	const float invCenterLinSigmaLog2 = -1.44269504f / ( max( centerLin, 1.0f ) * max( u.spatialSigmaDepth, 0.005f ) );
	const half roughScaleLog2 = -11.5415603h; // -8.0 * log2(e)
	const half coneFactor = saturate( 0.35h + 0.65h * coneRadius );
	const half axialW = 0.125h * coneFactor;  // 0.50 * 0.25 * coneFactor
	const half cornerW = 0.0625h * coneFactor; // 0.25 * 0.25 * coneFactor

	for ( int dy = -1; dy <= 1; ++dy ) {
		const uint qy = uint( int( cy ) + dy * stride );
		for ( int dx = -1; dx <= 1; ++dx ) {
			if ( dx == 0 && dy == 0 ) {
				continue;
			}
			const uint qx = uint( int( cx ) + dx * stride );
			const half4 sampleRaw = tgRaw[qy][qx];
			const half3 ycc = hizRgbToYCoCgHalf( hizKarisCompressHalf( sampleRaw.rgb ) );
			m1 += ycc;
			m2 += ycc * ycc;
			minY = min( minY, ycc );
			maxY = max( maxY, ycc );

			const float qLin = tgDepthLin[qy][qx];
			if ( qLin <= 0.0f ) {
				continue;
			}
			const half4 qNR = tgNormRough[qy][qx];

			// 4 squarings replace pow(x, 16.0); single half exp2 combines depth + roughness kernels!
			const half ndot = saturate( dot( centerN, qNR.xyz ) );
			const half n2 = ndot * ndot;
			const half n4 = n2 * n2;
			const half n8 = n4 * n4;
			const half wNorm = n8 * n8;

			const half depthArg = half( max( -30.0f, abs( centerLin - qLin ) * invCenterLinSigmaLog2 ) );
			const half roughArg = abs( centerRough - qNR.w ) * roughScaleLog2;
			const half wDepthRough = exp2( depthArg + roughArg );
			const half wSpatial = ( dx == 0 || dy == 0 ) ? axialW : cornerW;
			const half w = wSpatial * wDepthRough * wNorm;

			spatialSum += sampleRaw.rgb * w;
			confSum += sampleRaw.a * w;
			weightSum += w;
		}
	}

	const half invWeight = 1.0h / weightSum;
	const half3 spatialRgb = spatialSum * invWeight;
	const half spatialConf = confSum * invWeight;

	if ( u.historyValid == 0u || u.temporalWeight <= 1e-4f ) {
		outReflectFiltered.write( half4( max( half3( 0.0h ), spatialRgb ), saturate( spatialConf ) ), gid );
		return;
	}

	// Variance-guided temporal accumulation with YCoCg AABB clamping in FP16.
	const half3 mu = m1 * half( 1.0f / 9.0f );
	const half3 sigma = sqrt( max( half3( 0.0h ), m2 * half( 1.0f / 9.0f ) - mu * mu ) );
	const half gamma = mix( 1.25h, 2.0h, saturate( centerRough * 2.0h ) );
	const half3 aabbMin = max( minY, mu - gamma * sigma );
	const half3 aabbMax = min( maxY, mu + gamma * sigma );

	const float2 halfSize = u.viewportFullHalf.zw;
	const float2 uv = ( float2( gid ) + 0.5f ) / halfSize;
	const uint2 fullCenter = min( gid * 2u, fullMax );
	const float2 motionUv = float2( gbufWetnessMotion.read( fullCenter ).yz );
	const float2 prevUv = uv + motionUv;

	half3 finalRgb = spatialRgb;
	half finalConf = spatialConf;

	if ( all( prevUv >= float2( 0.0f ) ) && all( prevUv <= float2( 1.0f ) ) ) {
		constexpr sampler linearClamp( filter::linear, address::clamp_to_edge );
		const half4 prevSample = ( abs( motionUv.x ) + abs( motionUv.y ) < 1e-6f )
									 ? prevReflectFiltered.read( gid )
									 : prevReflectFiltered.sample( linearClamp, prevUv );
		const half3 prevYcc = hizRgbToYCoCgHalf( hizKarisCompressHalf( prevSample.rgb ) );
		const half3 clampedYcc = clamp( prevYcc, aabbMin, aabbMax );
		const half3 clampedPrevRgb = hizKarisDecompressHalf( hizYCoCgToRgbHalf( clampedYcc ) );

		const float speedPx = length( motionUv * halfSize );
		const float motionAtten = 1.0f / ( 1.0f + speedPx * 0.35f );
		const half alpha = half( clamp( u.temporalWeight * motionAtten, 0.0f, 0.94f ) );
		finalRgb = mix( spatialRgb, clampedPrevRgb, alpha );
		finalConf = mix( spatialConf, prevSample.a, alpha * 0.5h );
	}

	outReflectFiltered.write( half4( max( half3( 0.0h ), finalRgb ), saturate( finalConf ) ), gid );
}
