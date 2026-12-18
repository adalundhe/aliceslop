// ============================================================================
// Physically Based HDR / EDR Post-Processing & Froxel Volumetric Fog (Metal)
//
// Kernels:
//  1. froxelInjectKernel          : 3D Henyey-Greenstein + height fog + local lights
//  2. froxelScatterIntegrateKernel: Analytical Beer-Lambert front-to-back scatter
//  3. histogramBuildKernel        : 256-bin log2 luminance histogram in 1 KiB SRAM
//  4. histogramAdaptKernel        : Percentile-trimmed temporal eye adaptation EV100
//  5. bloomDownsampleKernel       : 13-tap Karis-average firefly-free downsample
//  6. bloomUpsampleKernel         : Progressive 9-tap tent upsample accumulation
//  7. postCompositeKernel         : Fog + Physical Circular Bokeh DoF + Per-Pixel
//                                   Motion Blur + Bloom + AgX/ACES2 + P3/EDR + 3D LUT
// ============================================================================

#ifndef ORRA_RENDER_POST_PROCESS_H_INCLUDED
#include "PostProcess.h"
#endif

using namespace metal;
using namespace engine::render::post;

namespace pp_detail {

inline float luminanceRec709( float3 c ) {
	return dot( c, float3( 0.2126f, 0.7152f, 0.0722f ) );
}

inline float3 sanitizeHdr( float3 c ) {
	const float3 finiteC = select( float3( 0.0f ), c, isfinite( c ) );
	return max( finiteC, float3( 0.0f ) );
}

inline float henyeyGreenstein( float cosTheta, float g ) {
	const float gc = clamp( g, -0.95f, 0.95f );
	const float g2 = gc * gc;
	const float denom = max( 1.0f + g2 - 2.0f * gc * cosTheta, 1e-4f );
	return ( 1.0f - g2 ) * ( rsqrt( denom ) / ( 4.0f * kPostPi * denom ) );
}

inline half luminanceRec709H( half3 c ) {
	return dot( c, half3( 0.2126h, 0.7152h, 0.0722h ) );
}

inline half3 sanitizeHdrH( half3 c ) {
	const half3 finiteC = select( half3( 0.0h ), c, isfinite( c ) );
	return max( finiteC, half3( 0.0h ) );
}

inline float karisWeight( float3 rgb ) {
	return 1.0f / ( 1.0f + luminanceRec709( rgb ) );
}

inline float3 softThreshold( float3 c, float threshold, float softKnee ) {
	const float br = max( c.r, max( c.g, c.b ) );
	const float knee = max( threshold * softKnee, 1e-4f );
	float soft = clamp( br - threshold + knee, 0.0f, 2.0f * knee );
	soft = ( soft * soft ) / ( 4.0f * knee );
	const float contrib = max( soft, br - threshold ) / max( br, 1e-4f );
	return c * max( contrib, 0.0f );
}

// Precomputed concentric Nyquist bokeh rings (9-tap / 19-tap / 37-tap, zero GPU trig!)
constant float2 kPostRing8[8] = {
	float2( +1.00000000f, +0.00000000f ), float2( +0.70710678f, +0.70710678f ),
	float2( +0.00000000f, +1.00000000f ), float2( -0.70710678f, +0.70710678f ),
	float2( -1.00000000f, +0.00000000f ), float2( -0.70710678f, -0.70710678f ),
	float2( +0.00000000f, -1.00000000f ), float2( +0.70710678f, -0.70710678f ),
};

constant float2 kPostRing6[6] = {
	float2( +1.00000000f, +0.00000000f ), float2( +0.50000000f, +0.86602540f ),
	float2( -0.50000000f, +0.86602540f ), float2( -1.00000000f, +0.00000000f ),
	float2( -0.50000000f, -0.86602540f ), float2( +0.50000000f, -0.86602540f ),
};

constant float2 kPostRing12[12] = {
	float2( +0.96592583f, +0.25881905f ), float2( +0.70710678f, +0.70710678f ),
	float2( +0.25881905f, +0.96592583f ), float2( -0.25881905f, +0.96592583f ),
	float2( -0.70710678f, +0.70710678f ), float2( -0.96592583f, +0.25881905f ),
	float2( -0.96592583f, -0.25881905f ), float2( -0.70710678f, -0.70710678f ),
	float2( -0.25881905f, -0.96592583f ), float2( +0.25881905f, -0.96592583f ),
	float2( +0.70710678f, -0.70710678f ), float2( +0.96592583f, -0.25881905f ),
};

constant float2 kPostRing18[18] = {
	float2( +1.00000000f, +0.00000000f ), float2( +0.93969262f, +0.34202014f ),
	float2( +0.76604444f, +0.64278761f ), float2( +0.50000000f, +0.86602540f ),
	float2( +0.17364818f, +0.98480775f ), float2( -0.17364818f, +0.98480775f ),
	float2( -0.50000000f, +0.86602540f ), float2( -0.76604444f, +0.64278761f ),
	float2( -0.93969262f, +0.34202014f ), float2( -1.00000000f, +0.00000000f ),
	float2( -0.93969262f, -0.34202014f ), float2( -0.76604444f, -0.64278761f ),
	float2( -0.50000000f, -0.86602540f ), float2( -0.17364818f, -0.98480775f ),
	float2( +0.17364818f, -0.98480775f ), float2( +0.50000000f, -0.86602540f ),
	float2( +0.76604444f, -0.64278761f ), float2( +0.93969262f, -0.34202014f ),
};

// Physically accurate signed-CoC overlap occlusion (prevents sharp foreground leaking into blurred background!)
inline float evalPostDofOcclusion( float centerSignedCoc, float tapSignedCoc, float tapDistPx, float invRadius ) {
	if ( centerSignedCoc < 0.0f ) {
		return 1.0f;
	}
	if ( tapSignedCoc >= 0.0f ) {
		return saturate( tapSignedCoc * invRadius );
	}
	const float fgR = abs( tapSignedCoc );
	return smoothstep( 0.0f, 0.5f, fgR ) * saturate( ( fgR - tapDistPx + 0.5f ) * 0.5f );
}

inline bool testSphereAabbFog( float3 center, float radius, float3 boxMin, float3 boxMax ) {
	const float3 closest = clamp( center, boxMin, boxMax );
	const float3 d = center - closest;
	return dot( d, d ) <= ( radius * radius );
}

inline float froxelSliceDepthCm( float sliceF, float totalSlices, float nearCm, float ratio ) {
	return nearCm * pow( max( ratio, 1.0001f ), sliceF / max( totalSlices, 1.0f ) );
}

// Troy Sobotka AgX 6th-order default sigmoid contrast polynomial on x in [0..1] (exact fp32 monotonicity).
inline float3 agxDefaultContrastApprox( float3 x ) {
	const float3 x2 = x * x;
	const float3 x4 = x2 * x2;
	return fma(
		float3( 15.5f ), x4 * x2,
		fma( float3( -40.14f ), x4 * x,
			 fma( float3( 31.96f ), x4,
				  fma( float3( -6.868f ), x2 * x,
					   fma( float3( 0.4298f ), x2, fma( float3( 0.1191f ), x, float3( -0.00232f ) ) ) ) ) ) );
}

// Filmic AgX Tone Mapping (Sobotka inset/outset matrix, C1 highlight shoulder to [0..1000+],
// zero neon-clipping hue shifts, optional smooth Apple XDR EDR headroom expansion).
inline float3 toneMapAgX( float3 linearRec709, float edrHeadroom ) {
	const float3 c = sanitizeHdr( linearRec709 );

	const float3x3 agxInset =
		float3x3( float3( 0.842479062253094f, 0.0423282422610123f, 0.0423756549057051f ),
				  float3( 0.0784335999999992f, 0.878468636469772f, 0.0784336f ),
				  float3( 0.0792237451477643f, 0.0791661274605434f, 0.879142973793104f ) );

	const float3x3 agxOutset =
		float3x3( float3( 1.19687900512017f, -0.0528968517574562f, -0.0529716355144438f ),
				  float3( -0.0980208811401368f, 1.15190312990417f, -0.0980434501171241f ),
				  float3( -0.0990297440797205f, -0.0989611768448433f, 1.15107367264116f ) );

	const float3 insetC = max( agxInset * c, float3( 1e-6f ) );

	// Log2 range [-12.47393 .. +4.026069] with C1 smooth upper rolloff so [0..1000+]
	// stays strictly monotonic without hard clipping.
	constexpr float kInvEvRange = 1.0f / ( 4.026069f - ( -12.47393f ) );
	constexpr float kEvBias = 12.47393f * kInvEvRange;
	const float3 x =
		max( fma( fast::log2( insetC ), float3( kInvEvRange ), float3( kEvBias ) ), float3( 0.0f ) );
	const float3 t = max( x - 0.92f, float3( 0.0f ) );
	const float3 xSoft =
		saturate( select( x, fma( float3( 0.08f ), t / ( t + 0.08f ), float3( 0.92f ) ), x > 0.92f ) );

	const float3 poly = saturate( agxDefaultContrastApprox( xSoft ) );
	const float3 vSdr = saturate( agxOutset * poly );
	const float3 sdrLinear =
		select( float3( 0.0f ), fast::exp2( float3( 2.2f ) * fast::log2( max( vSdr, float3( 1e-6f ) ) ) ),
				vSdr > 1e-6f );

	if ( edrHeadroom > 1.001f ) {
		const float luma = luminanceRec709( c );
		const float excess = max( luma - 1.0f, 0.0f );
		const float boost = 1.0f + ( edrHeadroom - 1.0f ) * ( excess / ( excess + edrHeadroom ) );
		return sdrLinear * boost;
	}
	return sdrLinear;
}

// ACES 2.0 / Stephen Hill RRT+ODT analytical fit with EDR headroom extension.
inline float3 toneMapAces2( float3 linearRec709, float edrHeadroom ) {
	const float3 c = sanitizeHdr( linearRec709 );
	const float3x3 acesInput =
		float3x3( float3( 0.59719f, 0.07600f, 0.02840f ), float3( 0.35458f, 0.90834f, 0.13383f ),
				  float3( 0.04823f, 0.01566f, 0.83777f ) );
	const float3x3 acesOutput =
		float3x3( float3( 1.60475f, -0.10208f, -0.00327f ), float3( -0.53108f, 1.10813f, -0.07276f ),
				  float3( -0.07367f, -0.00605f, 1.07602f ) );

	const float3 v = acesInput * c;
	const float3 a = v * ( v + 0.0245786f ) - 0.000090537f;
	const float3 b = v * ( 0.983729f * v + 0.4329510f ) + 0.238081f;
	float3 sdrLinear = saturate( acesOutput * ( a / max( b, float3( 1e-5f ) ) ) );

	if ( edrHeadroom > 1.001f ) {
		const float luma = luminanceRec709( c );
		const float excess = max( luma - 1.0f, 0.0f );
		const float boost = 1.0f + ( edrHeadroom - 1.0f ) * ( excess / ( excess + edrHeadroom ) );
		return sdrLinear * boost;
	}
	return sdrLinear;
}

inline float3 linearRec709ToDisplayP3( float3 c ) {
	const float3x3 m =
		float3x3( float3( 0.8224621f, 0.0331941f, 0.0170827f ), float3( 0.1775380f, 0.9668058f, 0.0723974f ),
				  float3( 0.0000000f, 0.0000000f, 0.9105199f ) );
	return max( m * c, float3( 0.0f ) );
}

inline float3 linearToSrgb( float3 c ) {
	const float3 lo = c * 12.92f;
	const float3 hi =
		fma( float3( 1.055f ), fast::exp2( float3( 1.0f / 2.4f ) * fast::log2( max( c, float3( 1e-6f ) ) ) ),
			 float3( -0.055f ) );
	return select( hi, lo, c <= 0.0031308f );
}

inline float3 srgbToLinear( float3 s ) {
	const float3 c = saturate( s );
	const float3 lo = c * ( 1.0f / 12.92f );
	const float3 hi =
		fast::exp2( float3( 2.4f ) * fast::log2( max( ( c + 0.055f ) * ( 1.0f / 1.055f ), float3( 1e-6f ) ) ) );
	return select( hi, lo, c <= 0.04045f );
}

inline half3 sampleHdrWithCa( texture2d<half, access::sample> texHdr, sampler linSampler, float2 uv,
							  float2 caDelta ) {
	const float2 uvR = clamp( uv + caDelta, float2( 0.0f ), float2( 1.0f ) );
	const float2 uvB = clamp( uv - caDelta, float2( 0.0f ), float2( 1.0f ) );
	const half r = sanitizeHdrH( texHdr.sample( linSampler, uvR ).rgb ).r;
	const half g = sanitizeHdrH( texHdr.sample( linSampler, uv ).rgb ).g;
	const half b = sanitizeHdrH( texHdr.sample( linSampler, uvB ).rgb ).b;
	return half3( r, g, b );
}

inline half3 resolvePostDofAndCa( uint2 gid, float2 uv, float2 sizeF, float2 invSize, float2 maxCoordF, float depthCm,
								  bool dofEnabled, float focusCm, float dofCoeff, float nearCm, float nearFar,
								  float farMinusNear, constant PostCompositeUniforms& u,
								  texture2d<half, access::sample> texHdr, texture2d<float, access::read> texDepth ) {
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float caStrength =
		( isfinite( u.froxelDimsCa.w ) && u.froxelDimsCa.w > 1e-6f ) ? u.froxelDimsCa.w : 0.0f;
	const bool caEnabled = ( caStrength > 1e-6f );
	const float2 caDelta = caEnabled ? ( ( uv - float2( 0.5f ) ) * ( caStrength * 0.015f ) ) : float2( 0.0f );

	half3 colorH = sanitizeHdrH( texHdr.read( gid ).rgb );
	if ( caEnabled ) {
		const float2 uvR = clamp( uv + caDelta, float2( 0.0f ), float2( 1.0f ) );
		const float2 uvB = clamp( uv - caDelta, float2( 0.0f ), float2( 1.0f ) );
		const half rCa = sanitizeHdrH( texHdr.sample( linSampler, uvR ).rgb ).r;
		const half bCa = sanitizeHdrH( texHdr.sample( linSampler, uvB ).rgb ).b;
		colorH = half3( rCa, colorH.g, bCa );
	}

	if ( !dofEnabled ) {
		return colorH;
	}

	const float safeDepthCm = max( depthCm, 1.0f );
	const float centerSignedCoc = clamp( dofCoeff * ( 1.0f - focusCm / safeDepthCm ), -u.dofMaxCoCPx, u.dofMaxCoCPx );
	const float centerAbsCoc = abs( centerSignedCoc );
	if ( centerAbsCoc < 0.25f ) {
		return colorH;
	}

	const float radiusPx = centerAbsCoc;
	const float invRadius = 1.0f / max( radiusPx, 1e-3f );
	float3 dofAccum = float3( colorH );
	float wAccum = 1.0f;

	if ( radiusPx <= 2.75f ) {
		const float onset = smoothstep( 0.25f, 0.75f, radiusPx );
		const float dRing = 0.65f * radiusPx;
		for ( uint i = 0u; i < 8u; ++i ) {
			const float2 tapUv =
				clamp( fma( kPostRing8[i] * dRing, invSize, uv ), float2( 0.0f ), float2( 1.0f ) );
			const uint2 tapCoord = uint2( clamp( tapUv * sizeF, float2( 0.0f ), maxCoordF ) );
			const float rz = clamp( texDepth.read( tapCoord ).r, 0.0f, 1.0f );
			const float tapDepth = nearFar / max( fma( rz, farMinusNear, nearCm ), 1e-4f );
			const float tapSignedCoc =
				clamp( dofCoeff * ( 1.0f - focusCm / max( tapDepth, 1.0f ) ), -u.dofMaxCoCPx, u.dofMaxCoCPx );
			const float w = onset * evalPostDofOcclusion( centerSignedCoc, tapSignedCoc, dRing, invRadius );
			if ( w > 1e-4f ) {
				const half3 tapCol = caEnabled ? sampleHdrWithCa( texHdr, linSampler, tapUv, caDelta )
											   : sanitizeHdrH( texHdr.sample( linSampler, tapUv ).rgb );
				dofAccum += float3( tapCol ) * w;
				wAccum += w;
			}
		}
	} else if ( radiusPx <= 4.25f ) {
		const float dIn = 0.45f * radiusPx;
		const float dOut = 0.88f * radiusPx;
		for ( uint i = 0u; i < 6u; ++i ) {
			const float2 tapUv =
				clamp( fma( kPostRing6[i] * dIn, invSize, uv ), float2( 0.0f ), float2( 1.0f ) );
			const uint2 tapCoord = uint2( clamp( tapUv * sizeF, float2( 0.0f ), maxCoordF ) );
			const float rz = clamp( texDepth.read( tapCoord ).r, 0.0f, 1.0f );
			const float tapDepth = nearFar / max( fma( rz, farMinusNear, nearCm ), 1e-4f );
			const float tapSignedCoc =
				clamp( dofCoeff * ( 1.0f - focusCm / max( tapDepth, 1.0f ) ), -u.dofMaxCoCPx, u.dofMaxCoCPx );
			const float w = evalPostDofOcclusion( centerSignedCoc, tapSignedCoc, dIn, invRadius );
			if ( w > 1e-4f ) {
				const half3 tapCol = caEnabled ? sampleHdrWithCa( texHdr, linSampler, tapUv, caDelta )
											   : sanitizeHdrH( texHdr.sample( linSampler, tapUv ).rgb );
				dofAccum += float3( tapCol ) * w;
				wAccum += w;
			}
		}
		for ( uint i = 0u; i < 12u; ++i ) {
			const float2 tapUv =
				clamp( fma( kPostRing12[i] * dOut, invSize, uv ), float2( 0.0f ), float2( 1.0f ) );
			const uint2 tapCoord = uint2( clamp( tapUv * sizeF, float2( 0.0f ), maxCoordF ) );
			const float rz = clamp( texDepth.read( tapCoord ).r, 0.0f, 1.0f );
			const float tapDepth = nearFar / max( fma( rz, farMinusNear, nearCm ), 1e-4f );
			const float tapSignedCoc =
				clamp( dofCoeff * ( 1.0f - focusCm / max( tapDepth, 1.0f ) ), -u.dofMaxCoCPx, u.dofMaxCoCPx );
			const float w = evalPostDofOcclusion( centerSignedCoc, tapSignedCoc, dOut, invRadius );
			if ( w > 1e-4f ) {
				const half3 tapCol = caEnabled ? sampleHdrWithCa( texHdr, linSampler, tapUv, caDelta )
											   : sanitizeHdrH( texHdr.sample( linSampler, tapUv ).rgb );
				dofAccum += float3( tapCol ) * w;
				wAccum += w;
			}
		}
	} else {
		const float d1 = 0.34f * radiusPx;
		const float d2 = 0.66f * radiusPx;
		const float d3 = 0.96f * radiusPx;
		for ( uint i = 0u; i < 6u; ++i ) {
			const float2 tapUv =
				clamp( fma( kPostRing6[i] * d1, invSize, uv ), float2( 0.0f ), float2( 1.0f ) );
			const uint2 tapCoord = uint2( clamp( tapUv * sizeF, float2( 0.0f ), maxCoordF ) );
			const float rz = clamp( texDepth.read( tapCoord ).r, 0.0f, 1.0f );
			const float tapDepth = nearFar / max( fma( rz, farMinusNear, nearCm ), 1e-4f );
			const float tapSignedCoc =
				clamp( dofCoeff * ( 1.0f - focusCm / max( tapDepth, 1.0f ) ), -u.dofMaxCoCPx, u.dofMaxCoCPx );
			const float w = evalPostDofOcclusion( centerSignedCoc, tapSignedCoc, d1, invRadius );
			if ( w > 1e-4f ) {
				const half3 tapCol = caEnabled ? sampleHdrWithCa( texHdr, linSampler, tapUv, caDelta )
											   : sanitizeHdrH( texHdr.sample( linSampler, tapUv ).rgb );
				dofAccum += float3( tapCol ) * w;
				wAccum += w;
			}
		}
		for ( uint i = 0u; i < 12u; ++i ) {
			const float2 tapUv =
				clamp( fma( kPostRing12[i] * d2, invSize, uv ), float2( 0.0f ), float2( 1.0f ) );
			const uint2 tapCoord = uint2( clamp( tapUv * sizeF, float2( 0.0f ), maxCoordF ) );
			const float rz = clamp( texDepth.read( tapCoord ).r, 0.0f, 1.0f );
			const float tapDepth = nearFar / max( fma( rz, farMinusNear, nearCm ), 1e-4f );
			const float tapSignedCoc =
				clamp( dofCoeff * ( 1.0f - focusCm / max( tapDepth, 1.0f ) ), -u.dofMaxCoCPx, u.dofMaxCoCPx );
			const float w = evalPostDofOcclusion( centerSignedCoc, tapSignedCoc, d2, invRadius );
			if ( w > 1e-4f ) {
				const half3 tapCol = caEnabled ? sampleHdrWithCa( texHdr, linSampler, tapUv, caDelta )
											   : sanitizeHdrH( texHdr.sample( linSampler, tapUv ).rgb );
				dofAccum += float3( tapCol ) * w;
				wAccum += w;
			}
		}
		for ( uint i = 0u; i < 18u; ++i ) {
			const float2 tapUv =
				clamp( fma( kPostRing18[i] * d3, invSize, uv ), float2( 0.0f ), float2( 1.0f ) );
			const uint2 tapCoord = uint2( clamp( tapUv * sizeF, float2( 0.0f ), maxCoordF ) );
			const float rz = clamp( texDepth.read( tapCoord ).r, 0.0f, 1.0f );
			const float tapDepth = nearFar / max( fma( rz, farMinusNear, nearCm ), 1e-4f );
			const float tapSignedCoc =
				clamp( dofCoeff * ( 1.0f - focusCm / max( tapDepth, 1.0f ) ), -u.dofMaxCoCPx, u.dofMaxCoCPx );
			const float w = evalPostDofOcclusion( centerSignedCoc, tapSignedCoc, d3, invRadius );
			if ( w > 1e-4f ) {
				const half3 tapCol = caEnabled ? sampleHdrWithCa( texHdr, linSampler, tapUv, caDelta )
											   : sanitizeHdrH( texHdr.sample( linSampler, tapUv ).rgb );
				dofAccum += float3( tapCol ) * w;
				wAccum += w;
			}
		}
	}
	return half3( min( dofAccum / max( wAccum, 1e-4f ), float3( 60000.0f ) ) );
}

} // namespace pp_detail

// ============================================================================
// Kernel 1: Froxel Volumetric Fog Injection (Directional + Local Lights + HG)
// ============================================================================
kernel void froxelInjectKernel( uint3 gid [[thread_position_in_grid]],
								constant FroxelFogUniforms& u [[buffer( 0 )]],
								device const FogLocalLight* localLights [[buffer( 1 )]],
								texture3d<half, access::write> outDensityScatter [[texture( 0 )]] ) {
	const uint dimX = u.froxelDimsLightCount.x;
	const uint dimY = u.froxelDimsLightCount.y;
	const uint dimZ = u.froxelDimsLightCount.z;
	if ( gid.x >= dimX || gid.y >= dimY || gid.z >= dimZ ) {
		return;
	}

	const float2 uv = ( float2( gid.xy ) + 0.5f ) / float2( float( dimX ), float( dimY ) );
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );

	// Reconstruct world-space ray from camera through froxel center
	const float4 farW = u.invViewProj * float4( ndc, 0.0f, 1.0f );
	const float3 farPos = farW.xyz / max( abs( farW.w ), 1e-6f );
	const float3 rayVec = farPos - u.cameraPosNearCm.xyz;
	const float3 rayDir = normalize( rayVec );

	// Exponential slice center distance along view-Z
	const float viewZ =
		pp_detail::froxelSliceDepthCm( float( gid.z ) + 0.5f, float( dimZ ), u.sliceParams.x, u.sliceParams.y );
	const float viewCos = max( ( u.viewMat * float4( rayDir, 0.0f ) ).z, 0.1f );
	const float worldPosDistCm = viewZ / viewCos;
	const float3 worldPos = u.cameraPosNearCm.xyz + rayDir * worldPosDistCm;

	// Height-exponential fog extinction sigma_t (m^-1)
	const float heightAboveBaseM = max( ( worldPos.z - u.fogAlbedoHeightBase.w ) * 0.01f, 0.0f );
	const float sigmaT = max( u.fogParams.y * exp( -heightAboveBaseM * max( u.fogParams.z, 0.0f ) ), 0.0f );
	const float3 sigmaS = u.fogAlbedoHeightBase.rgb * sigmaT;

	// 1. Directional Sun / Moon in-scattering with Henyey-Greenstein phase
	const float3 sunDir = normalize( u.sunDirIntensity.xyz );
	const float cosSun = dot( rayDir, sunDir );
	const float phaseSun = pp_detail::henyeyGreenstein( cosSun, u.fogParams.w );
	float3 inScatter =
		sigmaS * ( u.sunColorAmbient.rgb * ( u.sunDirIntensity.w * phaseSun ) + u.sunColorAmbient.w );

	// 2. Local dynamic lights volumetric scattering
	const uint lightCount = min( u.froxelDimsLightCount.w, kFogMaxLocalLights );
	for ( uint i = 0u; i < lightCount; ++i ) {
		const FogLocalLight l = localLights[i];
		const float3 toLight = l.posRadiusCm.xyz - worldPos;
		const float distSq = dot( toLight, toLight );
		const float radCm = l.posRadiusCm.w;
		if ( distSq >= radCm * radCm || distSq <= 1e-4f ) {
			continue;
		}
		const float distCm = sqrt( distSq );
		const float distM = distCm * 0.01f;
		const float radM = max( radCm * 0.01f, 0.01f );
		const float r = distM / radM;
		const float r2 = r * r;
		const float win = saturate( 1.0f - r2 * r2 );
		const float att = ( win * win ) / max( distM * distM, 0.01f );
		const float3 L = toLight / distCm;
		const float phaseL = pp_detail::henyeyGreenstein( dot( rayDir, L ), u.fogParams.w );
		inScatter += sigmaS * l.colorIntensity.rgb * ( l.colorIntensity.w * att * phaseL );
	}

	const float3 clampedScatter = clamp( inScatter, float3( 0.0f ), float3( 60000.0f ) );
	outDensityScatter.write( half4( half3( clampedScatter ), half( clamp( sigmaT, 0.0f, 100.0f ) ) ), gid );
}

// ============================================================================
// Kernel 2: Froxel Volumetric Fog Analytical Front-to-Back Beer-Lambert March
// ============================================================================
kernel void froxelScatterIntegrateKernel( uint2 gid [[thread_position_in_grid]],
										  constant FroxelFogUniforms& u [[buffer( 0 )]],
										  texture3d<half, access::read> inDensityScatter [[texture( 0 )]],
										  texture3d<half, access::write> outIntegrated [[texture( 1 )]] ) {
	const uint dimX = u.froxelDimsLightCount.x;
	const uint dimY = u.froxelDimsLightCount.y;
	const uint dimZ = u.froxelDimsLightCount.z;
	if ( gid.x >= dimX || gid.y >= dimY ) {
		return;
	}

	float3 accumScatter = float3( 0.0f );
	float accumTrans = 1.0f;
	float prevDepthCm = u.sliceParams.x;

	for ( uint z = 0u; z < dimZ; ++z ) {
		const float nextDepthCm =
			pp_detail::froxelSliceDepthCm( float( z + 1u ), float( dimZ ), u.sliceParams.x, u.sliceParams.y );
		const float dzMeters = max( ( nextDepthCm - prevDepthCm ) * 0.01f, 1e-4f );
		prevDepthCm = nextDepthCm;

		const float4 voxel = float4( inDensityScatter.read( uint3( gid, z ) ) );
		const float3 S = max( voxel.rgb, float3( 0.0f ) );
		const float sigmaT = max( voxel.a, 0.0f );

		const float sliceTrans = exp( -sigmaT * dzMeters );
		const float3 sliceScatter =
			( sigmaT > 1e-4f ) ? ( S * ( ( 1.0f - sliceTrans ) / sigmaT ) ) : ( S * dzMeters );

		accumScatter += accumTrans * sliceScatter;
		accumTrans *= sliceTrans;

		outIntegrated.write( half4( half3( min( accumScatter, float3( 60000.0f ) ) ), half( accumTrans ) ),
							 uint3( gid, z ) );
	}
}

// ============================================================================
// Kernel 1b: Fused Single-Pass Froxel Fog (Inject + Analytical Beer-Lambert)
//   - 1 thread per (x,y) column marches z = 0..dimZ-1 directly to outIntegrated
//   - Eliminates intermediate 3D fogDensityTex_ (14.7 MiB R/W + texture barrier)
//   - Hoists rayDir/viewCos/sunPhase ONCE per column (64x less ray work!)
//   - Multiplicative exponential slice progression (0 pow() calls in z loop!)
//   - 8x8 TG frustum-AABB cooperative light pre-filter into TG SRAM!
// ============================================================================
kernel void froxelInjectAndIntegrateKernel(
	uint2 gid [[thread_position_in_grid]], uint lid [[thread_index_in_threadgroup]],
	uint2 tgId [[threadgroup_position_in_grid]], uint2 tpg [[threads_per_threadgroup]],
	uint simdLane [[thread_index_in_simdgroup]], uint simdGroup [[simdgroup_index_in_threadgroup]],
	uint numSimdGroups [[simdgroups_per_threadgroup]], constant FroxelFogUniforms& u [[buffer( 0 )]],
	device const FogLocalLight* localLights [[buffer( 1 )]],
	texture3d<half, access::write> outIntegrated [[texture( 0 )]] ) {
	const uint dimX = u.froxelDimsLightCount.x;
	const uint dimY = u.froxelDimsLightCount.y;
	const uint dimZ = u.froxelDimsLightCount.z;

	threadgroup float3 tgTileBounds[2];
	threadgroup uint tgSimdCnt[8];
	threadgroup FogLocalLight tgLights[kFogMaxLocalLights];
	threadgroup uint tgLightCount[1];

	const float nearCm = u.sliceParams.x;
	const float ratio = max( u.sliceParams.y, 1.0001f );
	const float farCm = nearCm * ratio;
	const float3 camPos = u.cameraPosNearCm.xyz;

	// Build exact conservative world-space AABB for this 8x8 froxel tile's frustum.
	if ( lid == 0u ) {
		const float2 invDims = 1.0f / float2( float( dimX ), float( dimY ) );
		const uint2 base = tgId * 8u;
		const uint2 endC = min( base + uint2( 8u ), uint2( dimX, dimY ) );
		const float2 uvs[4] = { float2( float( base.x ) * invDims.x, float( base.y ) * invDims.y ),
								float2( float( endC.x ) * invDims.x, float( base.y ) * invDims.y ),
								float2( float( base.x ) * invDims.x, float( endC.y ) * invDims.y ),
								float2( float( endC.x ) * invDims.x, float( endC.y ) * invDims.y ) };
		float3 bMin = camPos;
		float3 bMax = camPos;
		for ( uint c = 0u; c < 4u; ++c ) {
			const float2 ndc = float2( uvs[c].x * 2.0f - 1.0f, 1.0f - uvs[c].y * 2.0f );
			const float4 farW = u.invViewProj * float4( ndc, 0.0f, 1.0f );
			const float3 farPos = farW.xyz / max( abs( farW.w ), 1e-6f );
			const float3 rDir = normalize( farPos - camPos );
			const float vCos =
				max( rDir.x * u.viewMat[0].z + rDir.y * u.viewMat[1].z + rDir.z * u.viewMat[2].z, 0.1f );
			const float3 pNear = camPos + rDir * ( nearCm / vCos );
			const float3 pFar = camPos + rDir * ( farCm / vCos );
			if ( c == 0u ) {
				bMin = min( pNear, pFar );
				bMax = max( pNear, pFar );
			} else {
				bMin = min( bMin, min( pNear, pFar ) );
				bMax = max( bMax, max( pNear, pFar ) );
			}
		}
		tgTileBounds[0] = bMin;
		tgTileBounds[1] = bMax;
		tgLightCount[0] = 0u;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// All threads in the 8x8 TG cooperatively cull all <= kFogMaxLocalLights (128) local lights
	// in threadgroup-sized strides against this tile's frustum AABB.
	const uint tgSize = max( tpg.x * tpg.y, 1u );
	const uint sgCount = min( numSimdGroups, 8u );
	const uint lightCount = min( u.froxelDimsLightCount.w, kFogMaxLocalLights );
	for ( uint baseIdx = 0u; baseIdx < lightCount; baseIdx += tgSize ) {
		const uint i = baseIdx + lid;
		bool lHit = false;
		FogLocalLight lCand{};
		if ( i < lightCount ) {
			lCand = localLights[i];
			if ( lCand.posRadiusCm.w > 0.0f ) {
				lHit = pp_detail::testSphereAabbFog( lCand.posRadiusCm.xyz, lCand.posRadiusCm.w,
													 tgTileBounds[0], tgTileBounds[1] );
			}
		}
		const simd_vote::vote_t mask = static_cast<simd_vote::vote_t>( simd_ballot( lHit ) );
		const simd_vote::vote_t lowerMask =
			( simd_vote::vote_t( 1u ) << simd_vote::vote_t( simdLane ) ) - simd_vote::vote_t( 1u );
		const uint laneOff = uint( popcount( mask & lowerMask ) );
		const uint simdCnt = uint( popcount( mask ) );
		const uint batchBase = tgLightCount[0];
		if ( simdLane == 0u && simdGroup < 8u ) {
			tgSimdCnt[simdGroup] = simdCnt;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		uint grpOff = 0u;
		for ( uint g = 0u; g < simdGroup && g < sgCount; ++g ) {
			grpOff += tgSimdCnt[g];
		}
		const uint dstIdx = batchBase + grpOff + laneOff;
		if ( lHit && dstIdx < kFogMaxLocalLights ) {
			tgLights[dstIdx] = lCand;
		}
		if ( lid == 0u ) {
			uint batchTotal = 0u;
			for ( uint g = 0u; g < sgCount; ++g ) {
				batchTotal += tgSimdCnt[g];
			}
			tgLightCount[0] = min( batchBase + batchTotal, kFogMaxLocalLights );
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( gid.x >= dimX || gid.y >= dimY ) {
		return;
	}

	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( dimX ), float( dimY ) );
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	const float4 farW = u.invViewProj * float4( ndc, 0.0f, 1.0f );
	const float3 farPos = farW.xyz / max( abs( farW.w ), 1e-6f );
	const float3 rayDir = normalize( farPos - camPos );

	const float viewCos =
		max( rayDir.x * u.viewMat[0].z + rayDir.y * u.viewMat[1].z + rayDir.z * u.viewMat[2].z, 0.1f );
	const float invViewCos = 1.0f / viewCos;
	const float3 rayStepUnit = rayDir * invViewCos;

	const float3 sunDir = normalize( u.sunDirIntensity.xyz );
	const float phaseSun = pp_detail::henyeyGreenstein( dot( rayDir, sunDir ), u.fogParams.w );
	const float3 baseLighting =
		u.sunColorAmbient.rgb * ( u.sunDirIntensity.w * phaseSun ) + float3( u.sunColorAmbient.w );
	const float3 fogAlbedo = u.fogAlbedoHeightBase.rgb;
	const float heightBaseCm = u.fogAlbedoHeightBase.w;
	const float fogDensity = u.fogParams.y;
	const float negHeightFalloff = -max( u.fogParams.z, 0.0f );
	const float fogG = u.fogParams.w;
	const uint tileLights = tgLightCount[0];

	// Exact multiplicative exponential depth slices: zero pow() calls across z = 0..dimZ-1!
	const float invDimZ = 1.0f / float( max( dimZ, 1u ) );
	const float sliceMul = powr( ratio, invDimZ );
	const float halfSliceMul = sqrt( sliceMul );

	float3 accumScatter = float3( 0.0f );
	float accumTrans = 1.0f;
	float prevDepthCm = nearCm;

	for ( uint z = 0u; z < dimZ; ++z ) {
		const float nextDepthCm = prevDepthCm * sliceMul;
		const float midViewZ = prevDepthCm * halfSliceMul;
		const float dzMeters = max( ( nextDepthCm - prevDepthCm ) * 0.01f, 1e-4f );
		prevDepthCm = nextDepthCm;

		const float3 worldPos = fma( rayStepUnit, float3( midViewZ ), camPos );
		const float heightAboveBaseM = max( ( worldPos.z - heightBaseCm ) * 0.01f, 0.0f );
		const float sigmaT =
			clamp( fogDensity * fast::exp( heightAboveBaseM * negHeightFalloff ), 0.0f, 100.0f );
		const float3 sigmaS = fogAlbedo * sigmaT;

		float3 inScatter = sigmaS * baseLighting;
		for ( uint i = 0u; i < tileLights; ++i ) {
			const FogLocalLight l = tgLights[i];
			const float3 toLight = l.posRadiusCm.xyz - worldPos;
			const float distSq = dot( toLight, toLight );
			const float radCm = l.posRadiusCm.w;
			if ( distSq >= radCm * radCm || distSq <= 1e-4f ) {
				continue;
			}
			const float invDistCm = rsqrt( distSq );
			const float distSqM = distSq * 1e-4f;
			const float radM = max( radCm * 0.01f, 0.01f );
			const float r2 = distSqM / ( radM * radM );
			const float win = saturate( 1.0f - r2 * r2 );
			const float att = ( win * win ) / max( distSqM, 0.01f );
			const float3 L = toLight * invDistCm;
			const float phaseL = pp_detail::henyeyGreenstein( dot( rayDir, L ), fogG );
			inScatter += sigmaS * l.colorIntensity.rgb * ( l.colorIntensity.w * att * phaseL );
		}

		const float3 S = clamp( inScatter, float3( 0.0f ), float3( 60000.0f ) );
		const float sliceTrans = fast::exp( -sigmaT * dzMeters );
		const float3 sliceScatter =
			( sigmaT > 1e-4f ) ? ( S * ( ( 1.0f - sliceTrans ) / sigmaT ) ) : ( S * dzMeters );

		accumScatter += accumTrans * sliceScatter;
		accumTrans *= sliceTrans;

		outIntegrated.write( half4( half3( min( accumScatter, float3( 60000.0f ) ) ), half( accumTrans ) ),
							 uint3( gid, z ) );
	}
}

// ============================================================================
// Kernel 3: 256-Bin Log2 Luminance Histogram in Threadgroup SRAM (1 KiB)
// 4x4 pixels per thread -> 16x fewer threadgroups & 16x fewer global atomics!
// ============================================================================
kernel void histogramBuildKernel( uint2 gid [[thread_position_in_grid]],
								  uint tid [[thread_index_in_threadgroup]],
								  constant ExposureUniforms& u [[buffer( 0 )]],
								  texture2d<half, access::read> texHdr [[texture( 1 )]],
								  device atomic_uint* globalHist [[buffer( 1 )]] ) {
	threadgroup atomic_uint tgHist[kHistogramBins];
	atomic_store_explicit( &tgHist[tid], 0u, memory_order_relaxed );
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint2 basePx = gid * 4u;
	for ( uint dy = 0u; dy < 4u; ++dy ) {
		const uint py = basePx.y + dy;
		if ( py >= u.height ) {
			break;
		}
		for ( uint dx = 0u; dx < 4u; ++dx ) {
			const uint px = basePx.x + dx;
			if ( px >= u.width ) {
				break;
			}
			const half3 rgb = pp_detail::sanitizeHdrH( texHdr.read( uint2( px, py ) ).rgb );
			const float luma = float( pp_detail::luminanceRec709H( rgb ) );
			uint bin = 0u;
			if ( luma > 1e-5f ) {
				const float logLum =
					clamp( ( fast::log2( luma ) - u.minLog2Lum ) * u.invLog2Range, 0.0f, 1.0f );
				bin = clamp( uint( logLum * 254.0f + 1.0f ), 1u, kHistogramBins - 1u );
			}
			atomic_fetch_add_explicit( &tgHist[bin], 1u, memory_order_relaxed );
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint localCount = atomic_load_explicit( &tgHist[tid], memory_order_relaxed );
	if ( localCount > 0u ) {
		atomic_fetch_add_explicit( &globalHist[tid], localCount, memory_order_relaxed );
	}
}

// ============================================================================
// Kernel 4: Percentile-Trimmed Temporal Eye Adaptation (EV100)
// Single 256-thread threadgroup -> zero CPU readback stalls!
// ============================================================================
kernel void histogramAdaptKernel( uint tid [[thread_index_in_threadgroup]],
								  constant ExposureUniforms& u [[buffer( 0 )]],
								  device const uint32_t* globalHist [[buffer( 1 )]],
								  device ExposureState* state [[buffer( 2 )]] ) {
	threadgroup uint tgCounts[kHistogramBins];
	tgCounts[tid] = globalHist[tid];
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( tid != 0u ) {
		return;
	}

	uint totalPixels = 0u;
	for ( uint i = 0u; i < kHistogramBins; ++i ) {
		totalPixels += tgCounts[i];
	}
	const uint nonZero = totalPixels - tgCounts[0];
	const uint lowCut = uint( float( nonZero ) * clamp( u.lowPercentile, 0.0f, 0.5f ) );
	const uint highCut = uint( float( nonZero ) * clamp( u.highPercentile, 0.5f, 1.0f ) );

	uint accum = 0u;
	float weightedLogSum = 0.0f;
	float weightSum = 0.0f;

	for ( uint i = 1u; i < kHistogramBins; ++i ) {
		const uint c = tgCounts[i];
		if ( c == 0u ) {
			continue;
		}
		const uint nextAccum = accum + c;
		const uint lo = max( accum, lowCut );
		const uint hi = min( nextAccum, max( highCut, lowCut + 1u ) );
		if ( hi > lo ) {
			const float keep = float( hi - lo );
			const float binT = ( float( i ) - 0.5f ) / 254.0f;
			const float binLog2 = u.minLog2Lum + binT * ( u.maxLog2Lum - u.minLog2Lum );
			weightedLogSum += binLog2 * keep;
			weightSum += keep;
		}
		accum = nextAccum;
	}

	const float avgLog2 = ( weightSum > 0.0f ) ? ( weightedLogSum / weightSum ) : 0.0f;
	const float targetLum = max( exp2( avgLog2 ), 1e-4f );
	const float prevLum =
		( u.resetHistory != 0u || state->adaptedLum <= 1e-5f || !isfinite( state->adaptedLum ) )
			? targetLum
			: state->adaptedLum;
	const float speed = ( targetLum > prevLum ) ? u.adaptSpeedUp : u.adaptSpeedDown;
	const float alpha = 1.0f - exp( -max( u.deltaTimeSec, 0.0f ) * max( speed, 0.01f ) );
	const float adaptedLum = mix( prevLum, targetLum, ( u.resetHistory != 0u ) ? 1.0f : alpha );

	// Standard physical EV100 = log2( L_avg * 100 / 12.5 ) = log2( L_avg * 8 )
	const float ev100 =
		clamp( log2( max( adaptedLum, 1e-4f ) * 8.0f ) - u.exposureBiasEV, u.minEV100, u.maxEV100 );
	const float exposureScale = clamp( u.keyValue / max( exp2( ev100 ) * 0.15f, 1e-4f ), 1e-9f, 64.0f );

	state->adaptedLum = adaptedLum;
	state->ev100 = ev100;
	state->exposureScale = exposureScale;
	state->avgLog2Lum = avgLog2;
	state->totalPixels = totalPixels;
	state->nonZeroPixels = nonZero;
}

// ============================================================================
// Kernel 5: Energy-Conserving 13-Tap Downsample with Karis Firefly Suppression
// Native fp16 ALU for 2x throughput on Apple Silicon!
// ============================================================================
kernel void bloomDownsampleKernel( uint2 gid [[thread_position_in_grid]],
								   constant BloomUniforms& u [[buffer( 0 )]],
								   texture2d<half, access::sample> texSrc [[texture( 0 )]],
								   texture2d<half, access::write> texDst [[texture( 1 )]] ) {
	if ( gid.x >= u.dstWidth || gid.y >= u.dstHeight ) {
		return;
	}
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( u.dstWidth ), float( u.dstHeight ) );
	const float2 d = u.invSrcSize;

	const float3 a = float3( pp_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + float2( -2.0f, -2.0f ) * d ).rgb ) );
	const float3 b = float3( pp_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + float2( 0.0f, -2.0f ) * d ).rgb ) );
	const float3 c = float3( pp_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + float2( 2.0f, -2.0f ) * d ).rgb ) );
	const float3 d0 = float3( pp_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + float2( -2.0f, 0.0f ) * d ).rgb ) );
	const float3 e = float3( pp_detail::sanitizeHdrH( texSrc.sample( linSampler, uv ).rgb ) );
	const float3 f = float3( pp_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + float2( 2.0f, 0.0f ) * d ).rgb ) );
	const float3 g = float3( pp_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + float2( -2.0f, 2.0f ) * d ).rgb ) );
	const float3 h = float3( pp_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + float2( 0.0f, 2.0f ) * d ).rgb ) );
	const float3 i = float3( pp_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + float2( 2.0f, 2.0f ) * d ).rgb ) );

	const float3 j = float3( pp_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + float2( -1.0f, -1.0f ) * d ).rgb ) );
	const float3 k = float3( pp_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + float2( 1.0f, -1.0f ) * d ).rgb ) );
	const float3 l = float3( pp_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + float2( -1.0f, 1.0f ) * d ).rgb ) );
	const float3 m = float3( pp_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + float2( 1.0f, 1.0f ) * d ).rgb ) );

	float3 outRgb;
	if ( u.threshold > 0.0f ) {
		const float3 g0 = ( j + k + l + m ) * 0.25f;
		const float3 g1 = ( a + b + d0 + e ) * 0.25f;
		const float3 g2 = ( b + c + e + f ) * 0.25f;
		const float3 g3 = ( d0 + e + g + h ) * 0.25f;
		const float3 g4 = ( e + f + h + i ) * 0.25f;

		const float w0 = pp_detail::karisWeight( g0 ) * 0.5f;
		const float w1 = pp_detail::karisWeight( g1 ) * 0.125f;
		const float w2 = pp_detail::karisWeight( g2 ) * 0.125f;
		const float w3 = pp_detail::karisWeight( g3 ) * 0.125f;
		const float w4 = pp_detail::karisWeight( g4 ) * 0.125f;
		const float wSum = max( w0 + w1 + w2 + w3 + w4, 1e-4f );
		outRgb = ( g0 * w0 + g1 * w1 + g2 * w2 + g3 * w3 + g4 * w4 ) / wSum;
		outRgb = pp_detail::softThreshold( outRgb, u.threshold, u.softKnee );
	} else {
		outRgb = e * 0.125f + ( a + c + g + i ) * 0.03125f + ( b + d0 + f + h ) * 0.0625f +
				 ( j + k + l + m ) * 0.125f;
	}

	texDst.write( half4( half3( min( pp_detail::sanitizeHdr( outRgb ), float3( 60000.0f ) ) ), 1.0h ), gid );
}

// ============================================================================
// Kernel 6: Progressive 9-Tap Dual-Kawase / Tent In-Place Upsample Accumulation
// Eliminates the redundant 6-mip bloomUpMips_ pyramid (saves 11.0 MiB at 4K!).
// ============================================================================
kernel void bloomUpsampleKernel( uint2 gid [[thread_position_in_grid]],
								 constant BloomUniforms& u [[buffer( 0 )]],
								 texture2d<half, access::sample> texCoarse [[texture( 0 )]],
								 texture2d<half, access::read_write> texFineDst [[texture( 1 )]] ) {
	if ( gid.x >= u.dstWidth || gid.y >= u.dstHeight ) {
		return;
	}
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( u.dstWidth ), float( u.dstHeight ) );
	const float2 r = u.invSrcSize * max( u.filterRadius, 0.5f );

	float3 up = float3( pp_detail::sanitizeHdrH( texCoarse.sample( linSampler, uv ).rgb ) ) * 4.0f;
	up += float3( pp_detail::sanitizeHdrH( texCoarse.sample( linSampler, uv + float2( -r.x, -r.y ) ).rgb ) ) +
		  float3( pp_detail::sanitizeHdrH( texCoarse.sample( linSampler, uv + float2( +r.x, -r.y ) ).rgb ) ) +
		  float3( pp_detail::sanitizeHdrH( texCoarse.sample( linSampler, uv + float2( -r.x, +r.y ) ).rgb ) ) +
		  float3( pp_detail::sanitizeHdrH( texCoarse.sample( linSampler, uv + float2( +r.x, +r.y ) ).rgb ) );
	up += ( float3( pp_detail::sanitizeHdrH( texCoarse.sample( linSampler, uv + float2( 0.0f, -r.y ) ).rgb ) ) +
			float3( pp_detail::sanitizeHdrH( texCoarse.sample( linSampler, uv + float2( -r.x, 0.0f ) ).rgb ) ) +
			float3( pp_detail::sanitizeHdrH( texCoarse.sample( linSampler, uv + float2( +r.x, 0.0f ) ).rgb ) ) +
			float3( pp_detail::sanitizeHdrH( texCoarse.sample( linSampler, uv + float2( 0.0f, +r.y ) ).rgb ) ) ) *
		  2.0f;
	up *= ( 1.0f / 16.0f );

	const float3 fine = float3( pp_detail::sanitizeHdrH( texFineDst.read( gid ).rgb ) );
	const float3 combined = min( fine + pp_detail::sanitizeHdr( up ) * u.intensity, float3( 60000.0f ) );
	texFineDst.write( half4( half3( combined ), 1.0h ), gid );
}

// ============================================================================
// Kernel 6b: Dedicated DoF + CA Resolve Pass (dispatched only when BOTH DoF and
//            Motion Blur are enabled so Motion Blur blurs the DoF-resolved HDR!)
// ============================================================================
kernel void postDofResolveKernel( uint2 gid [[thread_position_in_grid]],
								  constant PostCompositeUniforms& u [[buffer( 0 )]],
								  texture2d<half, access::sample> texHdr [[texture( 0 )]],
								  texture2d<float, access::read> texDepth [[texture( 1 )]],
								  texture2d<half, access::write> texDofOut [[texture( 2 )]] ) {
	if ( gid.x >= u.width || gid.y >= u.height ) {
		return;
	}
	const float nearCm = u.nearPlaneCm;
	const float farCm = u.farPlaneCm;
	const float nearFar = nearCm * farCm;
	const float farMinusNear = farCm - nearCm;
	const float revZ = clamp( texDepth.read( gid ).r, 0.0f, 1.0f );
	const float depthCm = nearFar / max( fma( revZ, farMinusNear, nearCm ), 1e-4f );

	const bool dofEnabled =
		( u.dofMaxCoCPx >= 0.75f ) && ( u.dofApertureFStop > 0.1f ) && ( u.dofFocalLengthMm > 0.1f );
	const float focusMm = max( u.dofFocusDistCm * 10.0f, u.dofFocalLengthMm + 10.0f );
	const float focusCm = focusMm * 0.1f;
	const float dofCoeff = dofEnabled ? ( ( u.dofFocalLengthMm / u.dofApertureFStop ) *
										  ( u.dofFocalLengthMm / ( focusMm - u.dofFocalLengthMm ) ) *
										  ( float( u.width ) / max( u.dofSensorWidthMm, 1.0f ) ) * 0.5f )
									  : 0.0f;

	const float2 sizeF = float2( float( u.width ), float( u.height ) );
	const float2 invSize = 1.0f / sizeF;
	const float2 uv = ( float2( gid ) + 0.5f ) * invSize;
	const float2 maxCoordF = float2( float( u.width - 1u ), float( u.height - 1u ) );

	const half3 resolved = pp_detail::resolvePostDofAndCa( gid, uv, sizeF, invSize, maxCoordF, depthCm, dofEnabled,
														   focusCm, dofCoeff, nearCm, nearFar, farMinusNear, u,
														   texHdr, texDepth );
	texDofOut.write( half4( resolved, 1.0h ), gid );
}

// ============================================================================
// Kernel 7: Full Post-Processing Composite (Fog + Bokeh DoF + Velocity Blur +
//           Bloom + Auto-Exposure + AgX/ACES2 + Display P3/EDR + 3D LUT)
// ============================================================================
kernel void postCompositeKernel( uint2 gid [[thread_position_in_grid]],
								 constant PostCompositeUniforms& u [[buffer( 0 )]],
								 device const ExposureState* exposureState [[buffer( 1 )]],
								 texture2d<half, access::sample> texHdr [[texture( 0 )]],
								 texture2d<float, access::read> texDepth [[texture( 1 )]],
								 texture2d<half, access::sample> texVelocity [[texture( 2 )]],
								 texture2d<half, access::sample> texBloom [[texture( 3 )]],
								 texture3d<half, access::sample> texFroxelFog [[texture( 4 )]],
								 texture3d<half, access::sample> texLut3D [[texture( 5 )]],
								 texture2d<half, access::write> texDisplayOut [[texture( 6 )]] ) {
	if ( gid.x >= u.width || gid.y >= u.height ) {
		return;
	}

	const float nearCm = u.nearPlaneCm;
	const float farCm = u.farPlaneCm;
	const float nearFar = nearCm * farCm;
	const float farMinusNear = farCm - nearCm;
	const float revZ = clamp( texDepth.read( gid ).r, 0.0f, 1.0f );
	const float depthCm = nearFar / max( fma( revZ, farMinusNear, nearCm ), 1e-4f );

	// Hoist all thin-lens CoC terms ONCE!
	const bool dofEnabled =
		( u.dofMaxCoCPx >= 0.75f ) && ( u.dofApertureFStop > 0.1f ) && ( u.dofFocalLengthMm > 0.1f );
	const float focusMm = max( u.dofFocusDistCm * 10.0f, u.dofFocalLengthMm + 10.0f );
	const float focusCm = focusMm * 0.1f;
	const float dofCoeff = dofEnabled ? ( ( u.dofFocalLengthMm / u.dofApertureFStop ) *
										  ( u.dofFocalLengthMm / ( focusMm - u.dofFocalLengthMm ) ) *
										  ( float( u.width ) / max( u.dofSensorWidthMm, 1.0f ) ) * 0.5f )
									  : 0.0f;

	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	constexpr sampler nearSampler( coord::normalized, address::clamp_to_edge, filter::nearest );
	const float2 sizeF = float2( float( u.width ), float( u.height ) );
	const float2 invSize = 1.0f / sizeF;
	const float2 uv = ( float2( gid ) + 0.5f ) * invSize;
	const float2 maxCoordF = float2( float( u.width - 1u ), float( u.height - 1u ) );

	// 1. Lateral CA + Physically Based Adaptive Concentric Bokeh DoF (9-tap / 19-tap / 37-tap Nyquist Disk!)
	const half3 colorH = pp_detail::resolvePostDofAndCa( gid, uv, sizeF, invSize, maxCoordF, depthCm, dofEnabled,
														 focusCm, dofCoeff, nearCm, nearFar, farMinusNear, u,
														 texHdr, texDepth );
	float3 color = float3( colorH );

	// 2. Symmetric Depth-Aware Per-Pixel Velocity Motion Blur (nearest velocity, zero asymmetry, zero 0.0 double-count!)
	if ( u.motionBlurScale > 1e-4f ) {
		const float caStrength =
			( isfinite( u.froxelDimsCa.w ) && u.froxelDimsCa.w > 1e-6f ) ? u.froxelDimsCa.w : 0.0f;
		const bool caEnabled = ( caStrength > 1e-6f );
		const float2 caDelta = caEnabled ? ( ( uv - float2( 0.5f ) ) * ( caStrength * 0.015f ) ) : float2( 0.0f );
		const float2 velUv = float2( texVelocity.sample( nearSampler, uv ).xy ) * u.motionBlurScale;
		const float velPx = length( velUv * sizeF );
		if ( velPx > 0.5f ) {
			const float clampScale = min( 1.0f, 24.0f / max( velPx, 1e-4f ) );
			const float2 clampedVel = velUv * clampScale;
			float3 mbAccum = float3( 0.0f );
			float mbWAccum = 0.0f;
			constexpr uint kMbTaps = 8u;
			for ( uint i = 0u; i < kMbTaps; ++i ) {
				const float t = ( ( float( i ) + 0.5f ) / float( kMbTaps ) ) - 0.5f;
				const float2 sampleUv =
					clamp( fma( clampedVel, float2( t ), uv ), float2( 0.0f ), float2( 1.0f ) );
				const uint2 mbCoord = uint2( clamp( sampleUv * sizeF, float2( 0.0f ), maxCoordF ) );
				const float mbRz = clamp( texDepth.read( mbCoord ).r, 0.0f, 1.0f );
				const float tapDepth = nearFar / max( fma( mbRz, farMinusNear, nearCm ), 1e-4f );
				const float2 tapVelUv = float2( texVelocity.sample( nearSampler, sampleUv ).xy ) * u.motionBlurScale;
				const float tapVelPx = length( tapVelUv * sizeF );
				if ( tapDepth >= depthCm - 20.0f || tapVelPx > velPx * 0.5f ) {
					const half3 mbTap =
						caEnabled ? pp_detail::sampleHdrWithCa( texHdr, linSampler, sampleUv, caDelta )
								  : pp_detail::sanitizeHdrH( texHdr.sample( linSampler, sampleUv ).rgb );
					mbAccum += float3( mbTap );
					mbWAccum += 1.0f;
				}
			}
			if ( mbWAccum > 0.5f ) {
				color = mbAccum / mbWAccum;
			}
		}
	}

	// 3. Apply Froxel Volumetric Fog (Exponential Depth Slice Trilinear Lookup via fast log2)
	if ( u.fogEnable > 0.5f && u.fogFarCm > u.fogNearCm ) {
		const float safeNear = max( u.fogNearCm, 0.1f );
		const float invLog2Ratio = 1.0f / max( fast::log2( u.fogFarCm / safeNear ), 1e-4f );
		const float zNorm = saturate( fast::log2( max( depthCm, safeNear ) / safeNear ) * invLog2Ratio );
		const half4 fog = texFroxelFog.sample( linSampler, float3( uv, zNorm ) );
		color = color * float( saturate( fog.a ) ) + float3( max( fog.rgb, half3( 0.0h ) ) );
	}

	// 4. Energy-Conserving Bloom + Exposure
	if ( u.bloomIntensity > 0.0f ) {
		const half3 bloom = pp_detail::sanitizeHdrH( texBloom.sample( linSampler, uv ).rgb );
		color += float3( bloom ) * u.bloomIntensity;
	}

	const float expGain = ( u.exposureOverride > 0.0f ) ? u.exposureOverride : exposureState->exposureScale;
	color *= max( expGain, 1e-9f );

	// 5. Filmic Tone Mapping (AgX inset/outset or ACES 2.0) with Apple EDR headroom
	const float headroom = ( u.colorSpaceMode == kColorSpaceDisplayP3Edr ) ? max( u.edrHeadroom, 1.0f ) : 1.0f;
	float3 mapped = ( u.toneMapperMode == kToneMapperACES2 ) ? pp_detail::toneMapAces2( color, headroom )
															 : pp_detail::toneMapAgX( color, headroom );

	// 6. Subtle Physical Lens Vignette
	if ( u.vignetteStrength > 0.0f ) {
		const float2 centered = uv * 2.0f - 1.0f;
		const float r2 = dot( centered, centered );
		mapped *= saturate( 1.0f - u.vignetteStrength * r2 * 0.25f );
	}

	// 7. 3D LUT Color Grading (in display-encoded [0..1] domain, preserving EDR highlights)
	if ( u.lutStrength > 0.0f ) {
		const float peak = max( max( mapped.r, max( mapped.g, mapped.b ) ), 1.0f );
		const float3 baseNorm = saturate( mapped / peak );
		const float3 srgbIn = pp_detail::linearToSrgb( baseNorm );
		const float lutDim = max( float( texLut3D.get_width() ), 2.0f );
		const float lutScale = ( lutDim - 1.0f ) / lutDim;
		const float lutOffset = 0.5f / lutDim;
		const float3 lutCoord = fma( srgbIn, float3( lutScale ), float3( lutOffset ) );
		const float3 gradedSrgb = saturate( float3( texLut3D.sample( linSampler, lutCoord ).rgb ) );
		const float3 gradedLin = pp_detail::srgbToLinear( gradedSrgb ) * peak;
		mapped = mix( mapped, gradedLin, saturate( u.lutStrength ) );
	}

	// 8. Native Display P3 Gamut Transform (when targeting Display P3 / Apple XDR)
	if ( u.colorSpaceMode == kColorSpaceDisplayP3Sdr || u.colorSpaceMode == kColorSpaceDisplayP3Edr ) {
		mapped = pp_detail::linearRec709ToDisplayP3( mapped );
	}

	const float3 safeOut =
		select( float3( 0.0f ), clamp( mapped, float3( 0.0f ), float3( headroom ) ), isfinite( mapped ) );
	texDisplayOut.write( half4( half3( safeOut ), 1.0h ), gid );
}
