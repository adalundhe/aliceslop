// ============================================================================
// MultiElementLensOptics.metal
// Roofline-Optimized Apple Silicon Metal Compute Stack for Multi-Element Optics:
//   Wave 1:  frontierLensPrefilter         (1/4-res) - 16/16 HDR downsample + 16-pixel gather
//                                                      Scheimpflug Signed CoC in RGBA16F
//   Wave 1b: frontierLensBokehMip0 +       (1/4->1/16) Smooth 3-level anti-aliased RG11B10F
//            frontierLensBokehDownsample               bokeh pyramid (zero boxcar sidelobes!)
//   Wave 2a: frontierLensQuarterBokeh      (1/4-res) - Concentric 37-tap 3-ring Nyquist mip-biased
//                                                      LoCA + True Bokeh PSF + Dual-Baffle Cat's-Eye
//   Wave 2b: frontierLensGhostsAndGlare    (1/8-res) - Physically Traced Pairwise (i,j) Thin-Film AR
//                                                      Iris Ghosts + Continuous Veiling Glare + Streaks
//   Wave 3:  frontierLensStandaloneComposite (4K)    - 4D Polynomial Distortion + Lateral CA + Full-Res
//                                                      Small/Medium Bokeh + Bilateral Deep Bokeh +
//                                                      Ghosts + Natural cos^4 Vignette
//
// Binding Hygiene: Compute buffers [0..2], textures [0..4] (zero collision with
// reserved fragment 15/24, vertex 17/18, or textures 48-51).
// ============================================================================

#ifndef ORRA_CINEMA_FRONTIER_MULTI_ELEMENT_LENS_OPTICS_H_INCLUDED
#include "MultiElementLensOptics.h"
#endif

using namespace metal;
using namespace engine::camera::cinema_frontier;

namespace lens_frontier_detail {

using objective::sanitizeHdrH;
using objective::computeScheimpflugSignedCocPx;
using objective::reconstructInvDepthCm;
using objective::evalRadialBokehPsfH;
using objective::evalBokehOcclusionH;

// The quarter pass has already sanitized the incoming scene and bounded
// its linear RGB. Ghost and bokeh taps share that immutable texture.
// Soft highlight knee extraction for pairwise (i,j) ghosts and veiling glare
inline float highlightKnee( float threshold ) { return max( threshold * 0.35f, 1e-4f ); }

inline float3 highlightFlux( float3 c, float threshold ) {
	const float peak = max( c.r, max( c.g, c.b ) );
	const float knee = highlightKnee( threshold );
	float soft = clamp( peak - threshold + knee, 0.0f, 2.0f * knee );
	soft = ( soft * soft ) / ( 4.0f * knee );
	const float gain = max( soft, peak - threshold ) / max( peak, 1e-4f );
	return c * max( gain, 0.0f );
}

inline float3 irisSample( texture2d<half, access::sample> src, sampler linear, float2 uv, float gain ) {
	return all( uv >= 0.f ) && all( uv <= 1.f ) ? float3( src.sample( linear, uv ).rgb ) * gain : float3( 0.f );
}

inline float3 extractBrightFlux( texture2d<half, access::sample> texSrc, sampler linSampler, float2 uv,
								float exposureGain, float threshold ) {
	return highlightFlux( irisSample( texSrc, linSampler, uv, exposureGain ), threshold );
}

inline void accumCocQuad( float4 g, bool signedAlpha, float invInvFocus, constant MultiElementLensUniforms& u,
						  thread float& fgSum, thread float& bgSum, thread float& fgMin, thread float& bgMax,
						  thread uint& fgCnt, thread uint& bgCnt ) {
	float4 invD;
	if ( signedAlpha ) {
		const float4 dist = abs( g );
		invD = select( float4( u.depthDof0.y ), float4( u.depthDof0.x ) / max( dist, float4( 1e-30f ) ),
					   dist > float4( 0.0f ) );
	} else {
		invD = fma( saturate( g ), float4( u.depthDof0.x ), float4( u.depthDof0.y ) );
	}
	const float cocScale = u.depthDof0.w;
	const float maxCoc = u.scheimpflug0.z;
	const float4 c4 = clamp( cocScale * ( float4( 1.0f ) - invD * invInvFocus ), float4( -maxCoc ), float4( maxCoc ) );
	const float vals[4] = { c4.x, c4.y, c4.z, c4.w };
	for ( uint k = 0u; k < 4u; ++k ) {
		const float c = vals[k];
		if ( c < 0.0f ) {
			fgSum += c;
			fgMin = min( fgMin, c );
			++fgCnt;
		} else {
			bgSum += c;
			bgMax = max( bgMax, c );
			++bgCnt;
		}
	}
}

inline float frontierBokehLod( float radiusPx ) {
	// Radial ring spacing (0.48 * R) reaches 1 quarter-pixel (4 full-res px) at R = 8.33 px;
	// transition smoothly 1/4-res -> 1/8-res mip 0 over [4.5, 8.5] px so deep bokeh (R >= 8.5 px)
	// uses a single 32-bit L2-resident mip fetch, then 1/8-res -> 1/16-res above R = 22.2 px.
	if ( radiusPx <= 4.5f ) {
		return 0.0f;
	}
	if ( radiusPx < 8.5f ) {
		return ( radiusPx - 4.5f ) * 0.25f;
	}
	return 1.0f + clamp( log2( max( radiusPx * ( 1.0f / 22.222222f ), 1.0f ) ), 0.0f, 1.0f );
}

inline half3 sampleFrontierPyramid( texture2d<half, access::sample> texQuarterColorCoc,
									texture2d<half, access::sample> texHalfPyr, sampler linSampler,
									sampler mipLinSampler, float2 tapUv, float lod, float tapCoc,
									bool forceSmooth ) {
	if ( forceSmooth || lod >= 1.0f ) {
		const float halfLod = forceSmooth ? max( lod - 1.0f, 0.0f ) : ( lod - 1.0f );
		return sanitizeHdrH( texHalfPyr.sample( mipLinSampler, tapUv, level( halfLod ) ).rgb );
	}
	// Single RGBA16F linear fetch yields both bilinear RGB and bilinear CoC: if the 2x2 bilinear
	// footprint straddles a depth silhouette, discard mixed color and read the isolated 1/8-res mip!
	const half4 linTap = texQuarterColorCoc.sample( linSampler, tapUv );
	if ( abs( float( linTap.a ) - tapCoc ) > max( 0.25f, 0.04f * abs( tapCoc ) ) ) {
		return sanitizeHdrH( texHalfPyr.sample( mipLinSampler, tapUv, level( 0.0f ) ).rgb );
	}
	const half3 c0 = sanitizeHdrH( linTap.rgb );
	if ( lod <= 0.01f ) {
		return c0;
	}
	const half3 c1 = sanitizeHdrH( texHalfPyr.sample( mipLinSampler, tapUv, level( 0.0f ) ).rgb );
	return mix( c0, c1, half( lod ) );
}

inline void accumBokehRingTap( float2 pDisk, half ringW, float tapDistPx, float2 uv, float2 invFull, float invAnam,
							   float centerSignedCoc, float baseRadiusPx, float invBaseRad, float baseLod,
							   bool centerAtEdge, bool locaActive, float radRB, float radG, float lodRB, float lodG,
							   bool catsEyeActive, float2 halfShift, float baffleRadius, float swirlStr,
							   float2 tangDir, texture2d<half, access::sample> texQuarterColorCoc,
							   texture2d<half, access::sample> texBokehHalfPyramid, sampler linSampler,
							   sampler nearSampler, sampler mipLinSampler, thread float3& accum,
							   thread float& wAccum ) {
	half catsW = 1.0h;
	if ( catsEyeActive ) {
		const float dBaf = max( length( pDisk - halfShift ), length( pDisk + halfShift ) );
		catsW = half( 1.0f - smoothstep( baffleRadius - 0.10f, baffleRadius + 0.04f, dBaf ) );
	}
	if ( swirlStr > 1e-4f ) {
		pDisk += tangDir * ( dot( pDisk, tangDir ) * swirlStr );
	}
	const half baseW = ringW * catsW;
	if ( baseW <= 1e-3h ) {
		return;
	}
	const float2 anamDisk = float2( pDisk.x * invAnam, pDisk.y );
	if ( locaActive ) {
		const float2 uvRB = saturate( fma( anamDisk * radRB, invFull, uv ) );
		const float2 uvG = saturate( fma( anamDisk * radG, invFull, uv ) );
		const float tapCocG = float( texQuarterColorCoc.sample( nearSampler, uvG ).a );
		const float tapDistG = tapDistPx * ( radG * invBaseRad );
		const half occG = evalBokehOcclusionH( centerSignedCoc, tapCocG, tapDistG, invBaseRad );
		const half w = baseW * occG;
		if ( w <= 1e-4h ) {
			return;
		}
		const bool silhouetteTap = centerAtEdge || ( centerSignedCoc > 0.0f && tapCocG < centerSignedCoc * 0.92f );
		const half3 sGFull = sampleFrontierPyramid( texQuarterColorCoc, texBokehHalfPyramid, linSampler, mipLinSampler,
													uvG, lodG, tapCocG, silhouetteTap );
		half3 sOut = sGFull;
		if ( silhouetteTap ) {
			// Near a depth silhouette: verify R/B tap occlusion too so sharp foreground cannot bleed magenta fringe.
			const float tapCocRB = float( texQuarterColorCoc.sample( nearSampler, uvRB ).a );
			const float tapDistRB = tapDistPx * ( radRB * invBaseRad );
			const half occRB = evalBokehOcclusionH( centerSignedCoc, tapCocRB, tapDistRB, invBaseRad );
			if ( occRB > 1e-4h ) {
				const half3 sRB = sampleFrontierPyramid( texQuarterColorCoc, texBokehHalfPyramid, linSampler,
														 mipLinSampler, uvRB, lodRB, tapCocRB, true );
				const half rbBlend = saturate( occRB / max( occG, 1e-4h ) );
				sOut.r = mix( sGFull.r, sRB.r, rbBlend );
				sOut.b = mix( sGFull.b, sRB.b, rbBlend );
			}
		} else {
			const half3 sRB = sampleFrontierPyramid( texQuarterColorCoc, texBokehHalfPyramid, linSampler, mipLinSampler,
													 uvRB, lodRB, tapCocG, false );
			sOut.r = sRB.r;
			sOut.b = sRB.b;
		}
		accum += float3( sOut ) * float( w );
		wAccum += float( w );
	} else {
		const float2 tapUv = saturate( fma( anamDisk * baseRadiusPx, invFull, uv ) );
		const float tapCoc = float( texQuarterColorCoc.sample( nearSampler, tapUv ).a );
		const half occ = evalBokehOcclusionH( centerSignedCoc, tapCoc, tapDistPx, invBaseRad );
		const half w = baseW * occ;
		if ( w <= 1e-4h ) {
			return;
		}
		const bool forceSmooth = centerAtEdge || ( centerSignedCoc > 0.0f && tapCoc < centerSignedCoc * 0.92f );
		const half3 sRgb = sampleFrontierPyramid( texQuarterColorCoc, texBokehHalfPyramid, linSampler, mipLinSampler,
												  tapUv, baseLod, tapCoc, forceSmooth );
		accum += float3( sRgb ) * float( w );
		wAccum += float( w );
	}
}

// 21-tap 2-ring concentric Nyquist unit directions (1 + 4 + 16, exact 8-fold iris symmetry, zero GPU trig!)
constant float2 kBokehRing4[4] = {
	float2( +0.70710678f, +0.70710678f ), float2( -0.70710678f, +0.70710678f ),
	float2( -0.70710678f, -0.70710678f ), float2( +0.70710678f, -0.70710678f ),
};

constant float2 kBokehRing16[16] = {
	float2( +1.00000000f, +0.00000000f ), float2( +0.92387953f, +0.38268343f ),
	float2( +0.70710678f, +0.70710678f ), float2( +0.38268343f, +0.92387953f ),
	float2( +0.00000000f, +1.00000000f ), float2( -0.38268343f, +0.92387953f ),
	float2( -0.70710678f, +0.70710678f ), float2( -0.92387953f, +0.38268343f ),
	float2( -1.00000000f, +0.00000000f ), float2( -0.92387953f, -0.38268343f ),
	float2( -0.70710678f, -0.70710678f ), float2( -0.38268343f, -0.92387953f ),
	float2( +0.00000000f, -1.00000000f ), float2( +0.38268343f, -0.92387953f ),
	float2( +0.70710678f, -0.70710678f ), float2( +0.92387953f, -0.38268343f ),
};

// Compact 3-tap equilateral iris ghost footprint (40% fewer ghost fetches on 4K!)
constant float2 kGhostIris3[3] = {
	float2( +0.0000000f, +0.6200000f ),
	float2( -0.5369358f, -0.3100000f ),
	float2( +0.5369358f, -0.3100000f ),
};

} // namespace lens_frontier_detail

// ============================================================================
// Wave 1: 4K HDR + Depth -> 1/4-Res Packed RGBA16F (rgb = HDR Color, a = SignedCoC)
//   Exact 16/16 color coverage AND 16/16 hardware depth gather (zero 4-px snapping!)
// ============================================================================
kernel void frontierLensPrefilter( uint2 gid [[thread_position_in_grid]],
								   constant MultiElementLensPrefilterUniforms& p [[buffer( 0 )]],
								   constant MultiElementLensUniforms& u [[buffer( 1 )]],
								   texture2d<half, access::sample> texHdr [[texture( 0 )]],
								   texture2d<float, access::sample> texDepth [[texture( 1 )]],
								   texture2d<half, access::write> texQuarterColorCocOut [[texture( 2 )]] ) {
	const uint dstW = min( p.dstWidth, texQuarterColorCocOut.get_width() );
	const uint dstH = min( p.dstHeight, texQuarterColorCocOut.get_height() );
	if ( gid.x >= dstW || gid.y >= dstH ) {
		return;
	}
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	constexpr sampler nearSampler( coord::normalized, address::clamp_to_edge, filter::nearest );
	const float2 invDst = 1.0f / float2( float( max( dstW, 1u ) ), float( max( dstH, 1u ) ) );
	const float2 invSrc = 1.0f / float2( float( max( p.srcWidth, 1u ) ), float( max( p.srcHeight, 1u ) ) );
	const float2 uv = ( float2( gid ) + 0.5f ) * invDst;

	// At 4:1 each bilinear tap covers one 2x2 quadrant. Sum in float
	// so bright, representable HDR values stay finite.
	const float2 crossStep = float2( invSrc.x, -invSrc.y );
	const float2 uv0 = uv - invSrc;
	const float2 uv1 = uv + invSrc;
	const float2 uv2 = uv - crossStep;
	const float2 uv3 = uv + crossStep;
	const half3 c0 = lens_frontier_detail::sanitizeHdrH( texHdr.sample( linSampler, uv0 ).rgb );
	const half3 c1 = lens_frontier_detail::sanitizeHdrH( texHdr.sample( linSampler, uv1 ).rgb );
	const half3 c2 = lens_frontier_detail::sanitizeHdrH( texHdr.sample( linSampler, uv2 ).rgb );
	const half3 c3 = lens_frontier_detail::sanitizeHdrH( texHdr.sample( linSampler, uv3 ).rgb );
	const float3 sum = ( float3( c0 ) + float3( c1 ) ) + ( float3( c2 ) + float3( c3 ) );
	const half3 avgRgb = half3( min( sum * 0.25f, float3( 60000.0f ) ) );

	half signedCoc = 0.0h;
	if ( ( p.activeFlags & kLensFlagBokehPsf ) != 0u ) {
		const bool signedAlpha = ( u.activeFlags & kLensFlagSignedDepthAlpha ) != 0u;
		float4 g0, g1, g2, g3;
		if ( signedAlpha ) {
			g0 = texDepth.gather( nearSampler, uv0, int2( 0 ), component::w );
			g1 = texDepth.gather( nearSampler, uv1, int2( 0 ), component::w );
			g2 = texDepth.gather( nearSampler, uv2, int2( 0 ), component::w );
			g3 = texDepth.gather( nearSampler, uv3, int2( 0 ), component::w );
		} else {
			g0 = texDepth.gather( nearSampler, uv0, int2( 0 ), component::x );
			g1 = texDepth.gather( nearSampler, uv1, int2( 0 ), component::x );
			g2 = texDepth.gather( nearSampler, uv2, int2( 0 ), component::x );
			g3 = texDepth.gather( nearSampler, uv3, int2( 0 ), component::x );
		}

		float invFocusCm = u.depthDof0.z;
		if ( ( u.activeFlags & kLensFlagScheimpflugTilt ) != 0u ) {
			const float2 rel = uv - float2( 0.5f, 0.5f );
			invFocusCm = max( fma( rel.x, u.scheimpflug0.x, fma( rel.y, u.scheimpflug0.y, invFocusCm ) ), 1e-6f );
		}
		const float invInvFocus = 1.0f / invFocusCm;

		float fgSum = 0.0f;
		float bgSum = 0.0f;
		float fgMin = 0.0f;
		float bgMax = 0.0f;
		uint fgCnt = 0u;
		uint bgCnt = 0u;
		lens_frontier_detail::accumCocQuad( g0, signedAlpha, invInvFocus, u, fgSum, bgSum, fgMin, bgMax, fgCnt, bgCnt );
		lens_frontier_detail::accumCocQuad( g1, signedAlpha, invInvFocus, u, fgSum, bgSum, fgMin, bgMax, fgCnt, bgCnt );
		lens_frontier_detail::accumCocQuad( g2, signedAlpha, invInvFocus, u, fgSum, bgSum, fgMin, bgMax, fgCnt, bgCnt );
		lens_frontier_detail::accumCocQuad( g3, signedAlpha, invInvFocus, u, fgSum, bgSum, fgMin, bgMax, fgCnt, bgCnt );

		float cocOut = 0.0f;
		if ( fgCnt > 0u && bgCnt > 0u && abs( fgMin ) > 0.75f && bgMax > 0.75f ) {
			const float fgMean = fgSum / float( fgCnt );
			const float bgMean = bgSum / float( bgCnt );
			const float fgFrac = float( fgCnt ) * ( 1.0f / 16.0f );
			cocOut = ( fgFrac >= 0.25f || abs( fgMean ) >= bgMean ) ? fgMean : bgMean;
		} else {
			cocOut = ( fgSum + bgSum ) * ( 1.0f / 16.0f );
		}
		signedCoc = half( cocOut );
	}
	texQuarterColorCocOut.write( half4( avgRgb, signedCoc ), gid );
}

// ============================================================================
// Wave 2a-prep: Smooth Depth-Aware Half-Res Bokeh Pyramid (1/8-res + 1/16-res)
//               + 1/8-res L1-Hot Depth-Edge Mask (126 KiB at 4K!)
//   dstInfo.z == 0: 4x4 [1,3,3,1]/8 depth-aware Gaussian downsample (1/4 -> 1/8) + edge mask
//   dstInfo.z != 0: 4-tap [1,3,3,1]/8 smooth bilinear downsample (1/8 -> 1/16)
// ============================================================================
kernel void frontierLensBuildHalfPyramid( uint2 gid [[thread_position_in_grid]],
										  constant uint4& dstInfo [[buffer( 0 )]],
										  constant MultiElementLensUniforms& u [[buffer( 1 )]],
										  texture2d<half, access::sample> texSrc [[texture( 0 )]],
										  texture2d<half, access::write> texDst [[texture( 1 )]],
										  texture2d<half, access::write> texDepthEdgeMaskOut [[texture( 2 )]],
										  texture2d<half, access::sample> texHdr [[texture( 3 )]],
										  texture2d<float, access::sample> texDepth [[texture( 4 )]] ) {
	if ( gid.x >= dstInfo.x || gid.y >= dstInfo.y ) {
		return;
	}
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 invDst = 1.0f / float2( float( dstInfo.x ), float( dstInfo.y ) );
	const float2 srcSize = max( float2( float( texSrc.get_width() ), float( texSrc.get_height() ) ), float2( 1.0f ) );
	const float2 invSrc = 1.0f / srcSize;
	const float2 uv = ( float2( gid ) + 0.5f ) * invDst;

	if ( dstInfo.z != 0u ) {
		const float2 step = 0.75f * invSrc;
		const float2 crossStep = float2( step.x, -step.y );
		const float3 s0 = float3( lens_frontier_detail::sanitizeHdrH( texSrc.sample( linSampler, uv - step ).rgb ) );
		const float3 s1 = float3( lens_frontier_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + step ).rgb ) );
		const float3 s2 = float3( lens_frontier_detail::sanitizeHdrH( texSrc.sample( linSampler, uv - crossStep ).rgb ) );
		const float3 s3 = float3( lens_frontier_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + crossStep ).rgb ) );
		const float3 avg = ( ( s0 + s1 ) + ( s2 + s3 ) ) * 0.25f;
		texDst.write( half4( objective::packedRadiance( avg ), 1.0h ), gid );
		return;
	}

	constexpr sampler nearSampler( coord::normalized, address::clamp_to_edge, filter::nearest );
	const float2 gCross = float2( invSrc.x, -invSrc.y );
	const float4 gc0 = float4( texSrc.gather( nearSampler, uv - invSrc, int2( 0 ), component::w ) );
	const float4 gc1 = float4( texSrc.gather( nearSampler, uv + invSrc, int2( 0 ), component::w ) );
	const float4 gc2 = float4( texSrc.gather( nearSampler, uv - gCross, int2( 0 ), component::w ) );
	const float4 gc3 = float4( texSrc.gather( nearSampler, uv + gCross, int2( 0 ), component::w ) );
	const float4 vMin = min( min( gc0, gc1 ), min( gc2, gc3 ) );
	const float4 vMax = max( max( gc0, gc1 ), max( gc2, gc3 ) );
	const float minC = min( min( vMin.x, vMin.y ), min( vMin.z, vMin.w ) );
	const float maxC = max( max( vMax.x, vMax.y ), max( vMax.z, vMax.w ) );
	const float maxAbs = max( abs( minC ), abs( maxC ) );
	const bool isDepthSilhouette = ( ( maxC - minC ) > max( 0.75f, 0.22f * maxAbs ) ) || ( minC * maxC < -0.25f );
	// Distinguish genuine discontinuous depth silhouettes (window mullions, foreground/background crossings)
	// from gentle continuous depth ramps so 4K Composite uses bilateral upsampling ONLY at real edges!
	// Encode 0.5h = bg/step silhouette, 1.0h = foreground-occluder silhouette (minC < -1.0 px).
	const bool isCompositeEdge =
		( ( maxC - minC ) > max( 1.10f, 0.235f * maxAbs ) ) || ( minC * maxC < -0.25f );
	const half edgeMaskVal = isCompositeEdge ? ( ( minC < -1.0f ) ? 1.0h : 0.5h ) : 0.0h;
	texDepthEdgeMaskOut.write( half4( edgeMaskVal, 0.0h, 0.0h, 1.0h ), gid );

	if ( !isDepthSilhouette ) {
		const float2 step = 0.75f * invSrc;
		const float2 crossStep = float2( step.x, -step.y );
		const float3 s0 = float3( lens_frontier_detail::sanitizeHdrH( texSrc.sample( linSampler, uv - step ).rgb ) );
		const float3 s1 = float3( lens_frontier_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + step ).rgb ) );
		const float3 s2 = float3( lens_frontier_detail::sanitizeHdrH( texSrc.sample( linSampler, uv - crossStep ).rgb ) );
		const float3 s3 = float3( lens_frontier_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + crossStep ).rgb ) );
		const float3 avg = ( ( s0 + s1 ) + ( s2 + s3 ) ) * 0.25f;
		texDst.write( half4( objective::packedRadiance( avg ), 1.0h ), gid );
		return;
	}

	// Depth-discontinuity cell (< 2% of screen): inspect the 6x6 quarter-cell neighborhood
	// so a lone mixed border cell (e.g. 25%-75% wall / 75%-25% sharp window) is NEVER mistaken
	// for pure defocused radiance!
	const int2 qBase = int2( floor( uv * srcSize - 0.5f ) );
	const int2 qMax = int2( int( texSrc.get_width() ) - 1, int( texSrc.get_height() ) - 1 );
	float maxAbs6 = maxAbs;
	float domCoc = ( abs( maxC ) >= abs( minC ) ) ? maxC : minC;
	for ( int dy = -2; dy <= 3; ++dy ) {
		for ( int dx = -2; dx <= 3; ++dx ) {
			if ( dy >= -1 && dy <= 2 && dx >= -1 && dx <= 2 ) {
				continue;
			}
			const uint2 qc = uint2( clamp( qBase + int2( dx, dy ), int2( 0 ), qMax ) );
			const float qcVal = float( texSrc.read( qc ).a );
			if ( abs( qcVal ) > maxAbs6 ) {
				maxAbs6 = abs( qcVal );
				domCoc = qcVal;
			}
		}
	}

	const float pureThresh = max( 0.88f * maxAbs6, 0.75f );
	float3 accum = float3( 0.0f );
	float wSum = 0.0f;
	for ( int dy = -1; dy <= 2; ++dy ) {
		const float wy = ( dy == 0 || dy == 1 ) ? 3.0f : 1.0f;
		for ( int dx = -1; dx <= 2; ++dx ) {
			const float wx = ( dx == 0 || dx == 1 ) ? 3.0f : 1.0f;
			const uint2 qc = uint2( clamp( qBase + int2( dx, dy ), int2( 0 ), qMax ) );
			const half4 qs = texSrc.read( qc );
			const float qcVal = float( qs.a );
			if ( abs( qcVal ) >= pureThresh && ( qcVal * domCoc >= 0.0f ) ) {
				const float w = wx * wy;
				accum += float3( lens_frontier_detail::sanitizeHdrH( qs.rgb ) ) * w;
				wSum += w;
			}
		}
	}

	if ( wSum <= 1e-4f ) {
		// Only mixed border cells fell inside the 4x4 support: borrow pure same-side
		// defocused radiance from the immediate 6x6 ring before full-res fallback.
		for ( int dy = -2; dy <= 3; ++dy ) {
			for ( int dx = -2; dx <= 3; ++dx ) {
				if ( dy >= -1 && dy <= 2 && dx >= -1 && dx <= 2 ) {
					continue;
				}
				const uint2 qc = uint2( clamp( qBase + int2( dx, dy ), int2( 0 ), qMax ) );
				const half4 qs = texSrc.read( qc );
				const float qcVal = float( qs.a );
				if ( abs( qcVal ) >= pureThresh && ( qcVal * domCoc >= 0.0f ) ) {
					accum += float3( lens_frontier_detail::sanitizeHdrH( qs.rgb ) );
					wSum += 1.0f;
				}
			}
		}
	}

	if ( wSum <= 1e-4f ) {
		const float2 invFull = 1.0f / float2( float( u.width ), float( u.height ) );
		for ( int sy = 0; sy < 4; ++sy ) {
			for ( int sx = 0; sx < 4; ++sx ) {
				const float2 sUv = saturate( uv + ( float2( float( sx ) - 1.5f, float( sy ) - 1.5f ) * 2.0f ) * invFull );
				const float invD = lens_frontier_detail::reconstructInvDepthCm(
					texDepth.sample( nearSampler, sUv ), u, u.activeFlags );
				const float pCoc =
					lens_frontier_detail::computeScheimpflugSignedCocPx( invD, sUv, u, u.activeFlags );
				if ( abs( pCoc ) >= 0.75f && ( pCoc * domCoc >= 0.0f ) ) {
					accum += float3( lens_frontier_detail::sanitizeHdrH( texHdr.sample( nearSampler, sUv ).rgb ) );
					wSum += 1.0f;
				}
			}
		}
	}

	const float3 outRgb =
		( wSum > 1e-4f ) ? ( accum / wSum ) : float3( lens_frontier_detail::sanitizeHdrH( texSrc.sample( linSampler, uv ).rgb ) );
	texDst.write( half4( objective::packedRadiance( outRgb ), 1.0h ), gid );
}

// ============================================================================
// Wave 2a: 1/4-Res Concentric 21-Tap 2-Ring Nyquist Mip-Biased Bokeh Character +
//          2-Band Achromatic LoCA + Dual-Baffle Cat's-Eye + Exact 8-Fold Iris!
// ============================================================================
kernel void frontierLensQuarterBokeh( uint2 gid [[thread_position_in_grid]],
									  constant MultiElementLensPrefilterUniforms& p [[buffer( 0 )]],
									  constant MultiElementLensUniforms& u [[buffer( 1 )]],
									  texture2d<half, access::sample> texQuarterColorCoc [[texture( 0 )]],
									  texture2d<half, access::write> texBokehOut [[texture( 1 )]],
									  texture2d<half, access::sample> texBokehHalfPyramid [[texture( 2 )]],
									  texture2d<half, access::sample> texDepthEdgeMask [[texture( 3 )]] ) {
	if ( gid.x >= p.dstWidth || gid.y >= p.dstHeight ) {
		return;
	}
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	constexpr sampler mipLinSampler( coord::normalized, address::clamp_to_edge, filter::linear, mip_filter::linear );
	constexpr sampler nearSampler( coord::normalized, address::clamp_to_edge, filter::nearest );
	const float2 invDst = 1.0f / float2( float( p.dstWidth ), float( p.dstHeight ) );
	const float2 invFull = 1.0f / float2( float( p.srcWidth ), float( p.srcHeight ) );
	const float2 uv = ( float2( gid ) + 0.5f ) * invDst;

	// Sample CoC strictly with filter::nearest so foreground (< 0) and background (> 0) NEVER cancel!
	const half4 centerRaw = texQuarterColorCoc.sample( nearSampler, uv );
	const float centerSignedCoc = float( centerRaw.a );
	const float baseRadiusPx = abs( centerSignedCoc );
	const bool centerAtEdge = ( texDepthEdgeMask.sample( nearSampler, uv ).r > 0.0h );
	if ( baseRadiusPx < 1.85f && !centerAtEdge ) {
		texBokehOut.write( half4( objective::packedRadiance( float3( centerRaw.rgb ) ), 1.0h ), gid );
		return;
	}
	if ( baseRadiusPx < 0.25f ) {
		texBokehOut.write( half4( objective::packedRadiance( float3( centerRaw.rgb ) ), 1.0h ), gid );
		return;
	}

	const float baseLod = lens_frontier_detail::frontierBokehLod( baseRadiusPx );
	const half3 centerCol = lens_frontier_detail::sampleFrontierPyramid(
		texQuarterColorCoc, texBokehHalfPyramid, linSampler, mipLinSampler, uv, baseLod, centerSignedCoc,
		centerAtEdge );

	// 2-band achromatic Longitudinal Chromatic Aberration (LoCA):
	//   - Behind focus (signedCoc > 0): |cocG| > |cocRB| => green bokeh halo/rim!
	//   - In front of focus (signedCoc < 0): |cocRB| > |cocG| => magenta bokeh halo/rim!
	float radRB = baseRadiusPx;
	float radG = baseRadiusPx;
	float lodRB = baseLod;
	float lodG = baseLod;
	const bool locaActive = ( ( u.activeFlags & kLensFlagLongitudinalCa ) != 0u ) && ( u.irisParams.w > 1e-4f );
	if ( locaActive ) {
		const float dfRB = 0.5f * ( u.fit4d.locaFocusShift.x + u.fit4d.locaFocusShift.z );
		const float dfG = u.fit4d.locaFocusShift.y;
		const float midDf = 0.5f * ( dfRB + dfG );
		const float scale = u.fit4d.locaFocusShift.w;
		const float maxShift = baseRadiusPx * 0.36f;
		const float sRB = clamp( ( dfRB - midDf ) * scale, -maxShift, maxShift );
		const float sG = clamp( ( dfG - midDf ) * scale, -maxShift, maxShift );
		radRB = max( abs( centerSignedCoc - sRB ), 0.35f );
		radG = max( abs( centerSignedCoc - sG ), 0.35f );
		lodRB = lens_frontier_detail::frontierBokehLod( radRB );
		lodG = lens_frontier_detail::frontierBokehLod( radG );
	}

	const float invAnam = 1.0f / max( u.scheimpflug0.w, 1.0f );
	const float2 relField = float2( ( uv.x - 0.5f ) * 2.0f, ( uv.y - 0.5f ) * 2.0f );
	const float fieldH = length( relField );
	const float2 radDir = ( fieldH > 1e-4f ) ? ( relField / fieldH ) : float2( 1.0f, 0.0f );
	const float2 tangDir = float2( -radDir.y, radDir.x );

	const bool catsEyeActive = ( ( u.activeFlags & kLensFlagCatsEyeVignette ) != 0u ) && ( fieldH > 0.02f );
	const float shiftMag =
		catsEyeActive ? min( ( u.fit4d.catsEyeCurve0.x * fieldH + u.fit4d.catsEyeCurve0.y * fieldH * fieldH ) * 0.5f,
							 0.34f )
					  : 0.0f;
	const float2 halfShift = radDir * shiftMag;
	const float baffleRadius = u.fit4d.catsEyeCurve0.z;
	const float swirlStr = ( u.bokehMode == kBokehSwirlyPetzval ) ? ( u.fit4d.comaAstigPoly.x * fieldH * fieldH ) : 0.0f;

	const half wCenter =
		max( lens_frontier_detail::evalRadialBokehPsfH( 0.00f, u.fit4d.bokehRadialWeights0, u.fit4d.bokehRadialWeights1 ),
			 0.04h );
	const half wRing1Base =
		max( lens_frontier_detail::evalRadialBokehPsfH( 0.48f, u.fit4d.bokehRadialWeights0, u.fit4d.bokehRadialWeights1 ),
			 0.02h );
	const half wRing2Base =
		max( lens_frontier_detail::evalRadialBokehPsfH( 0.94f, u.fit4d.bokehRadialWeights0, u.fit4d.bokehRadialWeights1 ),
			 0.02h );

	const float irisOuter[8] = {
		u.irisRingWeights0.x, u.irisRingWeights0.y, u.irisRingWeights0.z, u.irisRingWeights0.w,
		u.irisRingWeights1.x, u.irisRingWeights1.y, u.irisRingWeights1.z, u.irisRingWeights1.w,
	};

	const float invBaseRad = 1.0f / max( baseRadiusPx, 1e-3f );
	float3 accum = float3( centerCol ) * float( wCenter );
	float wAccum = float( wCenter );

	// Ring 1: 4 diagonal concentric taps at r = 0.48 (zero inner LoCA split -> 21-tap Nyquist bokeh!)
	const float dist1 = 0.48f * baseRadiusPx;
	for ( uint i = 0u; i < 4u; ++i ) {
		const float r1Scale = 0.48f * mix( 1.0f, irisOuter[i * 2u + 1u], 0.45f );
		lens_frontier_detail::accumBokehRingTap(
			lens_frontier_detail::kBokehRing4[i] * r1Scale, wRing1Base, dist1, uv, invFull, invAnam, centerSignedCoc,
			baseRadiusPx, invBaseRad, baseLod, centerAtEdge, false, radRB, radG, lodRB, lodG, catsEyeActive, halfShift,
			baffleRadius, swirlStr, tangDir, texQuarterColorCoc, texBokehHalfPyramid, linSampler, nearSampler,
			mipLinSampler, accum, wAccum );
	}

	// Ring 2: 16 outer polygonal iris taps at r = 0.94 * irisR (exact 2x8 = 8-fold iris Nyquist!)
	const float dist2 = 0.94f * baseRadiusPx;
	for ( uint i = 0u; i < 16u; ++i ) {
		const uint idx0 = i >> 1u;
		const float irisR = ( ( i & 1u ) == 0u ) ? irisOuter[idx0] : ( 0.5f * ( irisOuter[idx0] + irisOuter[( idx0 + 1u ) & 7u] ) );
		lens_frontier_detail::accumBokehRingTap(
			lens_frontier_detail::kBokehRing16[i] * ( 0.94f * irisR ), wRing2Base, dist2, uv, invFull, invAnam,
			centerSignedCoc, baseRadiusPx, invBaseRad, baseLod, centerAtEdge, locaActive, radRB, radG, lodRB, lodG,
			catsEyeActive, halfShift, baffleRadius, swirlStr, tangDir, texQuarterColorCoc, texBokehHalfPyramid,
			linSampler, nearSampler, mipLinSampler, accum, wAccum );
	}

	texBokehOut.write( half4( objective::packedRadiance( accum / max( wAccum, 1e-4f ) ), 1.0h ), gid );
}

// ============================================================================
// A volume scatter term has no second image of its own. Integrate the
// exposure-selected light onto a coarser film plane. Adjacent lattice
// vertices share each quarter-resolution sample with complementary tent
// weights, including sources that straddle a tile edge. The extra vertex
// on each axis accounts for partial tiles on odd-sized sensors.
kernel void frontierLensVeilMeasure( uint2 node [[threadgroup_position_in_grid]],
                                      uint2 t [[thread_position_in_threadgroup]],
                                      uint lane [[thread_index_in_simdgroup]],
                                      uint group [[simdgroup_index_in_threadgroup]],
                                      uint count [[simdgroups_per_threadgroup]],
                                      constant MultiElementLensUniforms& u [[buffer( 0 )]],
                                      texture2d<half,access::read> quarter [[texture( 0 )]],
                                      texture2d<half,access::write> flux [[texture( 1 )]] ) {
	const uint pitch = uint( u.sampling.z );
	const int2 span = int2( quarter.get_width(), quarter.get_height() );
	const float gain = u.streakGeom.w;
	const float invPitch = 1.f / float( pitch );
	float3 total = 0.f;
	if ( all( t < pitch ) ) {
		const float2 f = ( float2( t ) + .5f ) * invPitch;
		const int2 base = int2( node * pitch + t );
		for ( int y = 0; y <= 1; ++y ) {
			for ( int x = 0; x <= 1; ++x ) {
				const int2 p = base - int2( x, y ) * int( pitch );
				if ( all( p >= 0 ) && all( p < span ) ) {
					const float w = ( x ? f.x : 1.f-f.x ) * ( y ? f.y : 1.f-f.y );
					const float3 c = float3( quarter.read( uint2( p ) ).rgb ) * gain;
					total += lens_frontier_detail::highlightFlux( c, u.glareAndGhost0.w ) * w;
				}
			}
		}
	}
	threadgroup float3 blocks[64];
	const float3 energy = simd_sum( total );
	if ( lane == 0u ) blocks[group] = energy;
	threadgroup_barrier( mem_flags::mem_threadgroup );
	if ( group == 0u && lane == 0u ) {
		float3 sum = 0.f;
		for ( uint i = 0; i < count; ++i ) sum += blocks[i];
		const float3 source = sum * ( invPitch * invPitch / gain );
		flux.write( half4( half3( min( source, 60000.f ) ), 0.h ), node );
	}
}

// Separable Gaussian scattering in film coordinates. Normalize over the
// full response; no light is extrapolated from outside the recorded gate.
// Spatial support follows the configured spread at every render size.
kernel void frontierLensVeilIntegrate( uint2 gid [[thread_position_in_grid]],
                                        constant float& sigma [[buffer( 0 )]],
                                        constant uint& vertical [[buffer( 1 )]],
                                        texture2d<half,access::read> inputField [[texture( 0 )]],
                                        texture2d<half,access::write> outputField [[texture( 1 )]] ) {
	const int2 span = int2( inputField.get_width(), inputField.get_height() );
	const int2 at = int2( gid );
	if ( any( at >= span ) ) return;
	const int2 stepAxis = vertical ? int2( 0, 1 ) : int2( 1, 0 );
	const int left = at[vertical], right = span[vertical] - 1 - left;
	if ( sigma <= 0.f ) {
		outputField.write( inputField.read( gid ), gid );
		return;
	}
	const int radius = int( ceil( 4.f * sigma ) );
	const float decay = -.5f / ( sigma * sigma );
	float sum = 1.f;
	float3 weighted = float3( inputField.read( gid ).rgb );
	for ( int k = 1; k <= radius; ++k ) {
		const float w = exp( decay * float( k * k ) );
		float3 pair = 0.f;
		if ( k <= left ) pair = float3( inputField.read( uint2( at - k * stepAxis ) ).rgb );
		if ( k <= right ) pair += float3( inputField.read( uint2( at + k * stepAxis ) ).rgb );
		weighted += w * pair;
		sum += 2.f * w;
	}
	outputField.write( half4( half3( weighted / sum ), 0.h ), gid );
}

// Wave 2b (Concurrent): 1/8-Res Pairwise (i,j) Thin-Film AR Spectral Ghosts +
//                       Continuous Off-Axis Veiling Glare + Anamorphic Streaks
// ============================================================================
kernel void frontierLensGhostsAndGlare( uint2 gid [[thread_position_in_grid]],
										constant MultiElementLensPrefilterUniforms& p [[buffer( 0 )]],
										constant MultiElementLensUniforms& u [[buffer( 1 )]],
										device const GhostPairGpu* ghostPairs [[buffer( 2 )]],
										texture2d<half, access::sample> texQuarterColorCoc [[texture( 0 )]],
										texture2d<half, access::write> texEighthGhostsOut [[texture( 1 )]],
                                        texture2d<half, access::sample> veil [[texture( 2 )]] ) {
	if ( gid.x >= p.dstWidth || gid.y >= p.dstHeight ) {
		return;
	}
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 invDst = 1.0f / float2( float( p.dstWidth ), float( p.dstHeight ) );
	const float2 uv = ( float2( gid ) + 0.5f ) * invDst;
	const float2 q = uv - float2( 0.5f, 0.5f );

	const float expGain = u.streakGeom.w;
	float3 accum = float3( 0.0f );

	// 1. Physically traced pairwise (i,j) internal coating reflections through iris stop (3-tap iris footprint)
	if ( ( u.activeFlags & kLensFlagPairwiseGhosts ) != 0u && u.ghostPairCount > 0u ) {
		const float gIntensity = float( u.glareAndGhost0.x );
		const float gThresh = float( u.glareAndGhost0.y );
		const float aspect = max( u.irisParams.z, 0.25f );

		const float fieldDistance = length( q );
		for ( uint k = 0u; k < u.ghostPairCount; ++k ) {
			const GhostPairGpu gp = ghostPairs[k];
			const float mag = gp.geom0.x;
			if ( abs( mag ) < 0.05f || fieldDistance > abs( mag ) * gp.geom0.w ) {
				continue;
			}
			const float invMag = 1.f / mag;
			const float2 srcCenter = fma( q, float2(invMag), float2(.5f) );
			const float srcDist = fieldDistance * abs( invMag );
			const float vigMax = max( gp.geom0.w, 1e-4f );
			const float vig = float( 1.0f - smoothstep( vigMax * 0.65f, vigMax, srcDist ) );
			const float radUv = gp.geom0.y / max( abs( mag ), 0.25f );
			const float invAnam = 1.0f / max( gp.geom0.z, 1.0f );
			const float2 stepScale = float2( ( radUv * invAnam ) / aspect, radUv );

			// No tap can contribute if the largest channel in the whole footprint
			// lies below the start of the soft knee.
			const float3 a = lens_frontier_detail::irisSample( texQuarterColorCoc, linSampler,
				srcCenter + lens_frontier_detail::kGhostIris3[0] * stepScale, expGain );
			const float3 b = lens_frontier_detail::irisSample( texQuarterColorCoc, linSampler,
				srcCenter + lens_frontier_detail::kGhostIris3[1] * stepScale, expGain );
			const float3 c = lens_frontier_detail::irisSample( texQuarterColorCoc, linSampler,
				srcCenter + lens_frontier_detail::kGhostIris3[2] * stepScale, expGain );
			const float3 peak = max( max( a, b ), c );
			if ( all( peak - gThresh + lens_frontier_detail::highlightKnee( gThresh ) <= 0.f ) )
				continue;
			const float3 irisFlux = ( lens_frontier_detail::highlightFlux( a, gThresh ) +
				lens_frontier_detail::highlightFlux( b, gThresh ) + lens_frontier_detail::highlightFlux( c, gThresh ) ) *
				( ( 1.f / 3.f ) * ( 1.f + gp.meta.z ) );
			accum = fma( irisFlux, float3( gp.spectralTint.xyz ) * ( gIntensity * vig ), accum );
		}
	}

	// 2. The veiling field was integrated once across the film. Only the
	// coating pairs above can form an additional resolved source image.
	if ( ( u.activeFlags & kLensFlagVeilingGlare ) != 0u ) {
		const float2 plane = float2( p.srcWidth, p.srcHeight ) / u.sampling.z;
		const float2 size = float2( veil.get_width(), veil.get_height() );
		const float2 at = ( uv * plane + .5f ) / size;
		accum += float3( veil.sample( linSampler, at ).rgb ) * ( u.glareAndGhost0.z * expGain );
	}

	// 3. Cylindrical anamorphic horizontal barrel flare streaks (4-tap Panavision C-Series streaks)
	if ( ( u.activeFlags & kLensFlagAnamorphicStreaks ) != 0u ) {
		const float2 dir = float2( u.streakGeom.x, u.streakGeom.y ) * u.streakGeom.z;
		const float sThresh = float( u.glareAndGhost0.y );
		const float3 streak =
			( lens_frontier_detail::extractBrightFlux( texQuarterColorCoc, linSampler, uv - dir * 0.30f, expGain,
													   sThresh ) +
			  lens_frontier_detail::extractBrightFlux( texQuarterColorCoc, linSampler, uv + dir * 0.30f, expGain,
													   sThresh ) ) *
				0.32f +
			( lens_frontier_detail::extractBrightFlux( texQuarterColorCoc, linSampler, uv - dir * 0.85f, expGain,
													   sThresh ) +
			  lens_frontier_detail::extractBrightFlux( texQuarterColorCoc, linSampler, uv + dir * 0.85f, expGain,
													   sThresh ) ) *
				0.18f;
		accum = fma( streak, float3( u.streakParams.xyz ) * u.streakParams.w, accum );
	}

	texEighthGhostsOut.write( half4( objective::packedRadiance( accum ), 1.0h ), gid );
}

// ============================================================================
// Wave 3 (Standalone): 4K Multi-Element Optical Composite (1-Calc 3-Band Distortion +
//                      Lateral CA + Bokeh Blend + Spectral Ghosts + cos^4 Vignette)
// ============================================================================
kernel void frontierLensStandaloneComposite( uint2 gid [[thread_position_in_grid]],
											 constant MultiElementLensUniforms& u [[buffer( 0 )]],
											 texture2d<half, access::sample> texHdr [[texture( 0 )]],
											 texture2d<float, access::sample> texDepth [[texture( 1 )]],
											 texture2d<half, access::sample> texQuarterBokeh [[texture( 2 )]],
											 texture2d<half, access::sample> texEighthGhosts [[texture( 3 )]],
											 texture2d<half, access::write> texOut [[texture( 4 )]],
											 texture2d<half, access::sample> texQuarterColor [[texture( 5 )]],
											 texture2d<half, access::sample> texDepthEdgeMask [[texture( 6 )]] ) {
	if ( gid.x >= u.width || gid.y >= u.height ) {
		return;
	}
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( u.width ), float( u.height ) );
	const auto optical = objective::project( uv, u, u.activeFlags, texHdr, texDepth, texQuarterBokeh, texEighthGhosts,
											 texDepthEdgeMask, texQuarterColor );
	const float3 color = optical.light;
	texOut.write( half4( half3( min( color, float3( 60000.f ) ) ), 1.0h ), gid );
}
