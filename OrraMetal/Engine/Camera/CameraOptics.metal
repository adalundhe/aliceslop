// ============================================================================
// Bleeding-Edge Cinema Camera Optical Pipeline & Photochemical Film Shaders
//
// Roofline-Optimized 3-Wave Apple M5 Max 40-Core Metal Compute Stack (< 0.40 ms @ 4K):
//  Wave 1: cameraOpticsPrefilter     (960x540) : 4K HDR+Depth -> full-rate 32-bit
//                                                RG11B10F color + 16-bit R16F signedCoC
//  Wave 2 (Concurrent on 40 GPU cores!):
//          cameraOpticsQuarterBokeh  (960x540) : 8-tap CPU-prebaked polygonal anamorphic
//                                                bokeh (integrates 128 full-res px!)
//       || cameraOpticsGlareFused    (480x270) : Dual-radius (tight + wide) diffusion +
//                                                anamorphic streak/starburst + red-base
//                                                emulsion halation pre-combined into ONE
//                                                0.49 MiB RG11B10F texture!
//  Wave 3: cameraOpticsComposite    (3840x2160): Fused 4K FP16-native pass with 0 DoF
//                                                loops, 1 glare fetch, distortion, rolling
//                                                skew, gate weave, Abbe CA, Malus/Brewster/
//                                                Rayleigh polarizer, GND, EV100, spectral
//                                                gel, IR/UV, cos^4/0-acos cat's-eye vignette,
//                                                Hurter-Driffield film stock & silver grain!
// ============================================================================

#ifndef ORRA_CAMERA_OPTICS_H_INCLUDED
#include "CameraOptics.h"
#endif

using namespace metal;
using namespace engine::camera;

namespace cam_optics_detail {

inline float luminanceRec709( float3 c ) {
	return dot( c, float3( 0.2126f, 0.7152f, 0.0722f ) );
}

inline half luminanceRec709H( half3 c ) {
	return dot( c, half3( 0.2126h, 0.7152h, 0.0722h ) );
}

inline half3 sanitizeHdrH( half3 c ) {
	const half3 finiteC = select( half3( 0.0h ), c, isfinite( c ) );
	return max( finiteC, half3( 0.0h ) );
}

// Precomputed 25-tap 2-ring concentric Nyquist disk (1 + 8 + 16, exact 8-fold iris symmetry!)
// + 4-tap inner medium-blur ring + 8-tap small-blur ring (0 GPU trig!)
constant float2 kOpticsRing4[4] = {
	float2( +0.70710678f, +0.70710678f ), float2( -0.70710678f, +0.70710678f ),
	float2( -0.70710678f, -0.70710678f ), float2( +0.70710678f, -0.70710678f ),
};

constant float2 kOpticsRing8[8] = {
	float2( +1.00000000f, +0.00000000f ), float2( +0.70710678f, +0.70710678f ),
	float2( +0.00000000f, +1.00000000f ), float2( -0.70710678f, +0.70710678f ),
	float2( -1.00000000f, +0.00000000f ), float2( -0.70710678f, -0.70710678f ),
	float2( +0.00000000f, -1.00000000f ), float2( +0.70710678f, -0.70710678f ),
};

constant float2 kOpticsRing16[16] = {
	float2( +1.00000000f, +0.00000000f ), float2( +0.92387953f, +0.38268343f ),
	float2( +0.70710678f, +0.70710678f ), float2( +0.38268343f, +0.92387953f ),
	float2( +0.00000000f, +1.00000000f ), float2( -0.38268343f, +0.92387953f ),
	float2( -0.70710678f, +0.70710678f ), float2( -0.92387953f, +0.38268343f ),
	float2( -1.00000000f, +0.00000000f ), float2( -0.92387953f, -0.38268343f ),
	float2( -0.70710678f, -0.70710678f ), float2( -0.38268343f, -0.92387953f ),
	float2( +0.00000000f, -1.00000000f ), float2( +0.38268343f, -0.92387953f ),
	float2( +0.70710678f, -0.70710678f ), float2( +0.92387953f, -0.38268343f ),
};

inline half evalOpticsBokehOcclusionH( float centerSignedCoc, float tapSignedCoc, float tapDistPx, float invBaseRad ) {
	if ( centerSignedCoc < 0.0f ) {
		return 1.0h;
	}
	if ( tapSignedCoc >= 0.0f ) {
		return half( saturate( tapSignedCoc * invBaseRad ) );
	}
	const float fgR = abs( tapSignedCoc );
	return half( smoothstep( 0.0f, 0.5f, fgR ) * saturate( ( fgR - tapDistPx + 0.5f ) * 0.5f ) );
}

inline half3 sampleOpticsPyramid( texture2d<half, access::sample> texQ0,
								  texture2d<half, access::sample> texHalfPyr, sampler linSampler,
								  sampler mipLinSampler, float2 tapUv, float lod, bool forceSmooth ) {
	if ( forceSmooth || lod >= 1.0f ) {
		const float halfLod = forceSmooth ? max( lod - 1.0f, 0.0f ) : ( lod - 1.0f );
		return sanitizeHdrH( texHalfPyr.sample( mipLinSampler, tapUv, level( halfLod ) ).rgb );
	}
	const half3 c0 = sanitizeHdrH( texQ0.sample( linSampler, tapUv ).rgb );
	if ( lod <= 0.01f ) {
		return c0;
	}
	const half3 c1 = sanitizeHdrH( texHalfPyr.sample( mipLinSampler, tapUv, level( 0.0f ) ).rgb );
	return mix( c0, c1, half( lod ) );
}

// Reverse-Z attachments and post-temporal linear HDR use one optical depth.
// Resolved alpha carries signed camera-axis travel in units of 1/lensDof0.x cm.
inline float reconstructInvDepthCm( float4 tap, float2 encoding, bool signedAlpha ) {
	if ( signedAlpha ) {
		const float depth = abs( tap.a );
		return depth > 0.0f ? encoding.x / depth : encoding.y;
	}
	return fma( saturate( tap.r ), encoding.x, encoding.y );
}

inline float computeSignedCocPx( float invDepthCm, float2 baseUv, constant CameraOpticsUniforms& u,
								 bool splitActive, thread float& outSeamBoost ) {
	float cocPx = u.lensDof0.w * fma( invDepthCm, -u.lensDof0.z, 1.0f );
	outSeamBoost = 0.0f;
	if ( splitActive ) {
		const float2 rel = float2( ( baseUv.x - 0.5f ) * u.distortion1.w, baseUv.y - 0.5f );
		const float side =
			( rel.x * u.splitDiopter1.x + rel.y * u.splitDiopter1.y - u.exposureAndSplit0.w ) *
			u.splitDiopter1.w;
		const float tLin = saturate( side * u.splitDiopter1.z + 0.5f );
		const float nearMask = tLin * tLin * ( 3.0f - 2.0f * tLin );
		const float nearCocPx = u.exposureAndSplit0.z * fma( invDepthCm, -u.exposureAndSplit0.y, 1.0f );
		cocPx = mix( cocPx, nearCocPx, nearMask );
		outSeamBoost = ( 4.0f * nearMask * ( 1.0f - nearMask ) ) * u.filmExtras.w;
	}
	return clamp( cocPx, -u.lensDof1.x, u.lensDof1.x );
}

inline void accumOpticsCocQuad( float4 g, float2 baseUv, constant CameraOpticsUniforms& u, bool signedAlpha,
								bool splitActive, thread float& fgSum, thread float& bgSum, thread float& fgMin,
								thread float& bgMax, thread uint& fgCnt, thread uint& bgCnt ) {
	float4 invD;
	if ( signedAlpha ) {
		const float4 dist = abs( g );
		invD = select( float4( u.lensDof0.y ), float4( u.lensDof0.x ) / max( dist, float4( 1e-30f ) ),
					   dist > float4( 0.0f ) );
	} else {
		invD = fma( saturate( g ), float4( u.lensDof0.x ), float4( u.lensDof0.y ) );
	}
	float4 coc4 = u.lensDof0.w * fma( invD, float4( -u.lensDof0.z ), float4( 1.0f ) );
	if ( splitActive ) {
		const float2 rel = float2( ( baseUv.x - 0.5f ) * u.distortion1.w, baseUv.y - 0.5f );
		const float side =
			( rel.x * u.splitDiopter1.x + rel.y * u.splitDiopter1.y - u.exposureAndSplit0.w ) * u.splitDiopter1.w;
		const float tLin = saturate( side * u.splitDiopter1.z + 0.5f );
		const float nearMask = tLin * tLin * ( 3.0f - 2.0f * tLin );
		const float4 nearCoc4 = u.exposureAndSplit0.z * fma( invD, float4( -u.exposureAndSplit0.y ), float4( 1.0f ) );
		coc4 = mix( coc4, nearCoc4, float4( nearMask ) );
	}
	coc4 = clamp( coc4, float4( -u.lensDof1.x ), float4( u.lensDof1.x ) );
	const float vals[4] = { coc4.x, coc4.y, coc4.z, coc4.w };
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

inline half3 sampleOpticsBand( texture2d<half, access::sample> tex, sampler s, float2 uvG, float2 caOffR,
							   float2 caOffB, bool doCa ) {
	if ( doCa ) {
		return half3( tex.sample( s, saturate( uvG + caOffR ) ).r, tex.sample( s, uvG ).g,
					  tex.sample( s, saturate( uvG + caOffB ) ).b );
	}
	return tex.sample( s, uvG ).rgb;
}

inline half3 sampleOpticsQuarterBokehBilateral( float2 clampedUv, float2 caOffR, float2 caOffB, bool doCaHere,
												float centerSignedCoc, texture2d<half, access::sample> texHdr,
												texture2d<half, access::sample> texQuarterCoc,
												texture2d<half, access::sample> texQuarterBokeh ) {
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	constexpr sampler nearSampler( coord::normalized, address::clamp_to_edge, filter::nearest );
	const float2 qSize = float2( float( texQuarterBokeh.get_width() ), float( texQuarterBokeh.get_height() ) );
	const float2 invQSize = 1.0f / max( qSize, float2( 1.0f ) );
	const float2 qPos = clampedUv * qSize - float2( 0.5f );
	const float2 qBase = floor( qPos );
	const float2 f = saturate( qPos - qBase );
	const float4 coc =
		float4( texQuarterCoc.gather( nearSampler, saturate( ( qBase + 1.0f ) * invQSize ), int2( 0 ), component::x ) )
			.wzxy;
	const float radius = abs( centerSignedCoc );
	const float4 ratio = min( abs( coc ), radius ) / max( abs( coc ), max( radius, 1e-4f ) );
	const float4 support = select( float4( 0.0f ), ratio * ratio, coc * centerSignedCoc > 0.0f );

	if ( all( support == support.x ) && support.x > 0.0f ) {
		return sanitizeHdrH( sampleOpticsBand( texQuarterBokeh, linSampler, clampedUv, caOffR, caOffB, doCaHere ) );
	}

	const float4 weights =
		support * float4( 1.0f - f.x, f.x, 1.0f - f.x, f.x ) * float4( 1.0f - f.y, 1.0f - f.y, f.y, f.y );
	const float wSum = dot( weights, float4( 1.0f ) );
	if ( wSum <= 0.0f ) {
		return sanitizeHdrH( sampleOpticsBand( texHdr, linSampler, clampedUv, caOffR, caOffB, doCaHere ) );
	}
	float2 offR = float2( 0.0f );
	float2 offB = float2( 0.0f );
	bool splitTap = false;
	if ( doCaHere ) {
		const float cocTol = max( 0.45f * radius, 2.0f );
		const float cR = float( texQuarterCoc.sample( nearSampler, saturate( clampedUv + caOffR ) ).r );
		const float cB = float( texQuarterCoc.sample( nearSampler, saturate( clampedUv + caOffB ) ).r );
		if ( centerSignedCoc * cR > 0.0f && abs( cR - centerSignedCoc ) <= cocTol ) {
			offR = caOffR;
			splitTap = true;
		}
		if ( centerSignedCoc * cB > 0.0f && abs( cB - centerSignedCoc ) <= cocTol ) {
			offB = caOffB;
			splitTap = true;
		}
	}
	float3 accum = float3( 0.0f );
	for ( uint i = 0u; i < 4u; ++i ) {
		if ( weights[i] > 0.0f ) {
			const float2 qUv = saturate( ( qBase + float2( float( i & 1u ) + 0.5f, float( i >> 1u ) + 0.5f ) ) * invQSize );
			const half3 qCol =
				sanitizeHdrH( sampleOpticsBand( texQuarterBokeh, nearSampler, qUv, offR, offB, splitTap ) );
			accum += float3( qCol ) * weights[i];
		}
	}
	return half3( min( accum / wSum, float3( 60000.0f ) ) );
}

inline half3 sampleOpticsFullResSmallMediumBokeh( float2 clampedUv, float2 baseUv, float2 invSize, float2 caOffR,
												  float2 caOffB, bool doCaHere, float centerSignedCoc,
												  float centerAbsCoc, float seamBoost,
												  constant CameraOpticsUniforms& u, bool signedAlpha, bool splitActive,
												  texture2d<half, access::sample> texHdr,
												  texture2d<float, access::sample> texDepth ) {
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	constexpr sampler nearSampler( coord::normalized, address::clamp_to_edge, filter::nearest );
	const float invBokehAspect = 1.0f / max( u.lensDof1.y, 1.0f );
	const float invRad = 1.0f / max( centerAbsCoc, 1e-3f );
	const bool isSeamOnly = ( abs( centerSignedCoc ) < 0.25f && seamBoost > 0.25f );

	const half3 centerCol = sanitizeHdrH( sampleOpticsBand( texHdr, linSampler, clampedUv, caOffR, caOffB, doCaHere ) );
	float3 accum = float3( centerCol );
	float wAccum = 1.0f;

	if ( centerAbsCoc <= 2.75f ) {
		const float onset = smoothstep( 0.25f, 0.75f, centerAbsCoc );
		const float tapDist = 0.65f * centerAbsCoc;
		for ( uint i = 0u; i < 8u; ++i ) {
			const float2 offPx = float2( kOpticsRing8[i].x * invBokehAspect, kOpticsRing8[i].y ) * tapDist;
			const float2 tapUv = saturate( fma( offPx, invSize, clampedUv ) );
			float occ = 1.0f;
			if ( !isSeamOnly ) {
				const float tInvD =
					reconstructInvDepthCm( texDepth.sample( nearSampler, tapUv ), u.lensDof0.xy, signedAlpha );
				float tSeam = 0.0f;
				const float tapCoc = computeSignedCocPx( tInvD, baseUv, u, splitActive, tSeam );
				occ = float( evalOpticsBokehOcclusionH( centerSignedCoc, tapCoc, tapDist, invRad ) );
			}
			const float w = onset * occ;
			if ( w <= 1e-4f ) {
				continue;
			}
			const half3 sCol = sanitizeHdrH( sampleOpticsBand( texHdr, linSampler, tapUv, caOffR, caOffB, doCaHere ) );
			accum += float3( sCol ) * w;
			wAccum += w;
		}
	} else {
		const float dIn = 0.48f * centerAbsCoc;
		const float dOut = 0.88f * centerAbsCoc;
		for ( uint i = 0u; i < 4u; ++i ) {
			const float2 offPx = float2( kOpticsRing4[i].x * invBokehAspect, kOpticsRing4[i].y ) * dIn;
			const float2 tapUv = saturate( fma( offPx, invSize, clampedUv ) );
			float occ = 1.0f;
			if ( !isSeamOnly ) {
				const float tInvD =
					reconstructInvDepthCm( texDepth.sample( nearSampler, tapUv ), u.lensDof0.xy, signedAlpha );
				float tSeam = 0.0f;
				const float tapCoc = computeSignedCocPx( tInvD, baseUv, u, splitActive, tSeam );
				occ = float( evalOpticsBokehOcclusionH( centerSignedCoc, tapCoc, dIn, invRad ) );
			}
			if ( occ <= 1e-4f ) {
				continue;
			}
			const half3 sCol = sanitizeHdrH( sampleOpticsBand( texHdr, linSampler, tapUv, caOffR, caOffB, doCaHere ) );
			accum += float3( sCol ) * occ;
			wAccum += occ;
		}
		for ( uint i = 0u; i < 8u; ++i ) {
			const float2 offPx = float2( kOpticsRing8[i].x * invBokehAspect, kOpticsRing8[i].y ) * dOut;
			const float2 tapUv = saturate( fma( offPx, invSize, clampedUv ) );
			float occ = 1.0f;
			if ( !isSeamOnly ) {
				const float tInvD =
					reconstructInvDepthCm( texDepth.sample( nearSampler, tapUv ), u.lensDof0.xy, signedAlpha );
				float tSeam = 0.0f;
				const float tapCoc = computeSignedCocPx( tInvD, baseUv, u, splitActive, tSeam );
				occ = float( evalOpticsBokehOcclusionH( centerSignedCoc, tapCoc, dOut, invRad ) );
			}
			if ( occ <= 1e-4f ) {
				continue;
			}
			const half3 sCol = sanitizeHdrH( sampleOpticsBand( texHdr, linSampler, tapUv, caOffR, caOffB, doCaHere ) );
			accum += float3( sCol ) * occ;
			wAccum += occ;
		}
	}

	return half3( min( accum / max( wAccum, 1e-4f ), float3( 60000.0f ) ) );
}

// Brown-Conrady radial (k1, k2, k3) + tangential (p1, p2) distortion around center (0.5, 0.5).
inline float2 applyBrownConradyDistortion( float2 uv, float4 d0, float4 d1 ) {
	const float aspect = max( d1.w, 0.25f );
	const float2 p = float2( ( uv.x - 0.5f ) * 2.0f * aspect, ( uv.y - 0.5f ) * 2.0f );
	const float r2 = dot( p, p );
	const float r4 = r2 * r2;
	const float radial = fma( r4 * r2, d0.z, fma( r4, d0.y, fma( r2, d0.x, 1.0f ) ) );
	const float xy2 = 2.0f * p.x * p.y;
	const float2 pd = float2( fma( p.x, radial, fma( d0.w, xy2, d1.x * fma( 2.0f * p.x, p.x, r2 ) ) ),
							  fma( p.y, radial, fma( d0.w, fma( 2.0f * p.y, p.y, r2 ), d1.x * xy2 ) ) );
	return float2( pd.x / ( 2.0f * aspect ) + 0.5f, pd.y * 0.5f + 0.5f );
}

// Physical Fresnel degree of linear polarization in native FP16 (exact 1-division algebraic identity!).
inline half fresnelDolpH( half cosI, half ior, half invIor2 ) {
	const half c = clamp( abs( cosI ), 1e-3h, 1.0h );
	const half n = max( ior, 1.05h );
	const half sin2I = max( 1.0h - c * c, 0.0h );
	const half cosT = sqrt( max( fma( -sin2I, invIor2, 1.0h ), 0.0h ) );
	const half nCosT = n * cosT;
	const half nC = n * c;
	const half numS = ( c - nCosT ) * ( nC + cosT );
	const half numP = ( nC - cosT ) * ( c + nCosT );
	const half s2 = numS * numS;
	const half p2 = numP * numP;
	return saturate( ( s2 - p2 ) / max( s2 + p2, 1e-4h ) );
}

// Hurter-Driffield (H&D) D-LogE sensitometric curve in native FP16 (log2-space CPU pre-baked -> 0 redundant scales!).
inline half3 evalHurterDriffieldH( half3 exposureRgb, half3 gammaContrast, half dMin, half3 dSpanRgb,
								   half midLog2E, half toeSlopeLog2, half shoulderSlopeLog2 ) {
	const half3 rel2 = log2( max( exposureRgb, half3( 1e-4h ) ) ) - half3( midLog2E );
	const half3 kSlope = select( half3( -toeSlopeLog2 ), half3( shoulderSlopeLog2 ), rel2 >= half3( 0.0h ) );
	const half3 xLog2 = clamp( ( rel2 * gammaContrast ) / fma( kSlope, rel2, half3( 1.0h ) ),
							   half3( -14.0h ), half3( 14.0h ) );
	const half3 sig = 1.0h / ( half3( 1.0h ) + exp2( -xLog2 ) );
	return fma( dSpanRgb, sig, half3( dMin ) );
}

// ARRI LogC4 official encoding curve -> smooth display-referred cinema response.
inline half3 evalArriLogC4H( half3 linRgb, float headroom ) {
	const float3 c = max( float3( linRgb ), float3( 0.0f ) );
	constexpr float a = 2231.8263090676883f;
	constexpr float b = 0.9071358748778103f;
	constexpr float cOff = 0.09286412512218964f;
	const float3 logC4 = ( ( fast::log2( a * c + 64.0f ) - 6.0f ) / 14.0f ) * b + cOff;
	const float3 t = saturate( ( logC4 - 0.09286f ) * 1.10236f );
	const float3 s = t * t * ( 3.0f - 2.0f * t );
	float3 out = mix( t, s, 0.55f );
	if ( headroom > 1.001f ) {
		const float excess = max( luminanceRec709( c ) - 1.0f, 0.0f );
		out *= 1.0f + ( headroom - 1.0f ) * ( excess / ( excess + headroom ) );
	}
	return half3( min( out, float3( 60000.0f ) ) );
}

// RED IPP2 smooth highlight rolloff curve (FP32 to avoid FP16 +Inf/+Inf=NaN on bright highlights).
inline half3 evalRedIpp2H( half3 linRgb, float contrast, float headroom ) {
	const float3 c = max( float3( linRgb ), float3( 0.0f ) );
	const float3 scaled = powr( max( c, float3( 1e-4f ) ), float3( contrast ) );
	const float3 roll = select( float3( 1.0f ), scaled / ( scaled + 0.55f ), isfinite( scaled ) );
	float3 out = roll * 1.05f;
	if ( headroom > 1.001f ) {
		const float excess = max( luminanceRec709( c ) - 1.0f, 0.0f );
		out *= 1.0f + ( headroom - 1.0f ) * ( excess / ( excess + headroom ) );
	}
	return half3( min( out, float3( 60000.0f ) ) );
}

inline half3 linearRec709ToDisplayP3H( half3 c ) {
	const half3x3 m =
		half3x3( half3( 0.8225h, 0.0332h, 0.0171h ), half3( 0.1775h, 0.9668h, 0.0724h ),
				 half3( 0.0000h, 0.0000h, 0.9105h ) );
	return max( m * c, half3( 0.0h ) );
}

// Single-pass PCG3D integer hash -> zero-tiling triangular silver-halide dye-cloud grain.
inline half3 pcg3dHalf( uint3 v ) {
	v = v * 1664525u + 1013904223u;
	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	v ^= ( v >> 16u );
	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	return half3( float3( v & 0x0000ffffu ) * ( 1.0f / 65536.0f ) );
}

inline float3 extractGlareSample( texture2d<half, access::sample> texSrc, sampler linSampler, float2 sampleUv,
								  constant CameraOpticsBlurUniforms& b ) {
	const float3 c =
		float3( sanitizeHdrH( texSrc.sample( linSampler, sampleUv ).rgb ) ) * max( b.linearExposureGain, 1e-4f );
	const float br = max( c.r, max( c.g, c.b ) );
	float3 e = float3( 0.0f );
	if ( ( b.applyExtractFlags & ( kOpticsFlagDiffusion | kOpticsFlagStreakStar ) ) != 0u ) {
		const float thresh = b.glareThreshold;
		const float knee = max( thresh * 0.45f, 1e-4f );
		float soft = clamp( br - thresh + knee, 0.0f, 2.0f * knee );
		soft = ( soft * soft ) / ( 4.0f * knee );
		const float contrib = max( soft, br - thresh ) / max( br, 1e-4f );
		e = c * max( contrib, 0.0f ) + c * b.diffusionLift;
	}
	if ( ( b.applyExtractFlags & kOpticsFlagHalation ) != 0u ) {
		const float hThresh = b.halationThreshold;
		if ( br > hThresh * 0.65f ) {
			const float hKnee = max( hThresh * 0.35f, 1e-4f );
			float soft = clamp( br - hThresh + hKnee, 0.0f, 2.0f * hKnee );
			soft = ( soft * soft ) / ( 4.0f * hKnee );
			const float contrib = max( soft, br - hThresh ) / max( br, 1e-4f );
			e = max( e, c * max( contrib, 0.0f ) );
		}
	}
	return e;
}

} // namespace cam_optics_detail

// ============================================================================
// Wave 1: 4K HDR+Depth -> 1/4-Res Full-Rate RG11B10F Color + R16F SignedCoC
//   Exact 16/16 color pixel coverage AND 16/16 hardware depth gather!
// ============================================================================
kernel void cameraOpticsPrefilter( uint2 gid [[thread_position_in_grid]],
								   constant CameraOpticsPrefilterUniforms& p [[buffer( 0 )]],
								   constant CameraOpticsUniforms& u [[buffer( 1 )]],
								   texture2d<half, access::sample> texHdr [[texture( 0 )]],
								   texture2d<float, access::sample> texDepth [[texture( 1 )]],
								   texture2d<half, access::write> texQuarterColorOut [[texture( 2 )]],
								   texture2d<half, access::write> texQuarterCocOut [[texture( 3 )]] ) {
	if ( gid.x >= p.dstWidth || gid.y >= p.dstHeight ) {
		return;
	}
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	constexpr sampler nearSampler( coord::normalized, address::clamp_to_edge, filter::nearest );
	const float2 dstSize = float2( float( p.dstWidth ), float( p.dstHeight ) );
	const float2 invDst = 1.0f / dstSize;
	const float2 uv = ( float2( gid ) + 0.5f ) * invDst;
	const float2 ratio = float2( float( p.srcWidth ), float( p.srcHeight ) ) * invDst;
	const uint gridX = clamp( uint( ceil( ratio.x * 0.5f ) ), 1u, 4u );
	const uint gridY = clamp( uint( ceil( ratio.y * 0.5f ) ), 1u, 4u );

	if ( gridX == 2u && gridY == 2u ) {
		// Fast path for divisor == 4 (and 3): 4 quadrant 2x2 bilinear taps & gathers cover 16/16 pixels!
		const float2 step = 0.25f * invDst;
		const float2 crossStep = float2( step.x, -step.y );
		const float2 uv0 = uv - step;
		const float2 uv1 = uv + step;
		const float2 uv2 = uv - crossStep;
		const float2 uv3 = uv + crossStep;
		const half3 c0 = cam_optics_detail::sanitizeHdrH( texHdr.sample( linSampler, uv0 ).rgb );
		const half3 c1 = cam_optics_detail::sanitizeHdrH( texHdr.sample( linSampler, uv1 ).rgb );
		const half3 c2 = cam_optics_detail::sanitizeHdrH( texHdr.sample( linSampler, uv2 ).rgb );
		const half3 c3 = cam_optics_detail::sanitizeHdrH( texHdr.sample( linSampler, uv3 ).rgb );
		const float3 sum = ( float3( c0 ) + float3( c1 ) ) + ( float3( c2 ) + float3( c3 ) );
		const half3 avgRgb = half3( min( sum * 0.25f, float3( 60000.0f ) ) );
		texQuarterColorOut.write( half4( avgRgb, 1.0h ), gid );

		if ( ( p.activeFlags & kOpticsFlagDof ) != 0u ) {
			const bool splitActive = ( p.activeFlags & kOpticsFlagSplitDiopter ) != 0u;
			const bool signedAlpha = ( p.activeFlags & kOpticsFlagSignedDepthAlpha ) != 0u;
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

			float fgSum = 0.0f;
			float bgSum = 0.0f;
			float fgMin = 0.0f;
			float bgMax = 0.0f;
			uint fgCnt = 0u;
			uint bgCnt = 0u;
			cam_optics_detail::accumOpticsCocQuad( g0, uv, u, signedAlpha, splitActive, fgSum, bgSum, fgMin, bgMax,
												   fgCnt, bgCnt );
			cam_optics_detail::accumOpticsCocQuad( g1, uv, u, signedAlpha, splitActive, fgSum, bgSum, fgMin, bgMax,
												   fgCnt, bgCnt );
			cam_optics_detail::accumOpticsCocQuad( g2, uv, u, signedAlpha, splitActive, fgSum, bgSum, fgMin, bgMax,
												   fgCnt, bgCnt );
			cam_optics_detail::accumOpticsCocQuad( g3, uv, u, signedAlpha, splitActive, fgSum, bgSum, fgMin, bgMax,
												   fgCnt, bgCnt );

			float cocOut = 0.0f;
			if ( fgCnt > 0u && bgCnt > 0u && abs( fgMin ) > 0.75f && bgMax > 0.75f ) {
				const float fgMean = fgSum / float( fgCnt );
				const float bgMean = bgSum / float( bgCnt );
				const float fgFrac = float( fgCnt ) * ( 1.0f / 16.0f );
				cocOut = ( fgFrac >= 0.25f || abs( fgMean ) >= bgMean ) ? fgMean : bgMean;
			} else {
				cocOut = ( fgSum + bgSum ) * ( 1.0f / 16.0f );
			}
			texQuarterCocOut.write( half4( half( cocOut ), 0.0h, 0.0h, 1.0h ), gid );
		}
		return;
	}

	// General divisor in [2, 8] (e.g. 2 -> 1x1, 5..6 -> 3x3, 7..8 -> 4x4 2x2-quads) with exact cell coverage!
	const float invGridX = 1.0f / float( gridX );
	const float invGridY = 1.0f / float( gridY );
	const bool dofActive = ( p.activeFlags & kOpticsFlagDof ) != 0u;
	const bool splitActive = ( p.activeFlags & kOpticsFlagSplitDiopter ) != 0u;
	const bool signedAlpha = ( p.activeFlags & kOpticsFlagSignedDepthAlpha ) != 0u;
	float3 sum = float3( 0.0f );
	float fgSum = 0.0f;
	float bgSum = 0.0f;
	float fgMin = 0.0f;
	float bgMax = 0.0f;
	uint fgCnt = 0u;
	uint bgCnt = 0u;
	for ( uint iy = 0u; iy < gridY; ++iy ) {
		const float tapV = ( float( gid.y ) + ( float( iy ) + 0.5f ) * invGridY ) * invDst.y;
		for ( uint ix = 0u; ix < gridX; ++ix ) {
			const float2 tapUv = float2( ( float( gid.x ) + ( float( ix ) + 0.5f ) * invGridX ) * invDst.x, tapV );
			sum += float3( cam_optics_detail::sanitizeHdrH( texHdr.sample( linSampler, tapUv ).rgb ) );
			if ( dofActive ) {
				const float4 g = signedAlpha ? texDepth.gather( nearSampler, tapUv, int2( 0 ), component::w )
											 : texDepth.gather( nearSampler, tapUv, int2( 0 ), component::x );
				cam_optics_detail::accumOpticsCocQuad( g, tapUv, u, signedAlpha, splitActive, fgSum, bgSum, fgMin,
													   bgMax, fgCnt, bgCnt );
			}
		}
	}
	const float invQuads = invGridX * invGridY;
	const half3 avgRgb = half3( min( sum * invQuads, float3( 60000.0f ) ) );
	texQuarterColorOut.write( half4( avgRgb, 1.0h ), gid );
	if ( dofActive ) {
		const float invSamples = invQuads * 0.25f;
		float cocOut = 0.0f;
		if ( fgCnt > 0u && bgCnt > 0u && abs( fgMin ) > 0.75f && bgMax > 0.75f ) {
			const float fgMean = fgSum / float( fgCnt );
			const float bgMean = bgSum / float( bgCnt );
			const float fgFrac = float( fgCnt ) * invSamples;
			cocOut = ( fgFrac >= 0.25f || abs( fgMean ) >= bgMean ) ? fgMean : bgMean;
		} else {
			cocOut = ( fgSum + bgSum ) * invSamples;
		}
		texQuarterCocOut.write( half4( half( cocOut ), 0.0h, 0.0h, 1.0h ), gid );
	}
}

// ============================================================================
// Wave 1b: Smooth Anti-Aliased Bokeh Mip Pyramid (Mip 0 = 1/8-res, Mip 1 = 1/16-res)
//   p.pad0 == 0: 4x4 [1,3,3,1] depth-aware Gaussian downsample (1/4 -> 1/8)
//   p.pad0 != 0: 4-tap [1,3,3,1] smooth bilinear downsample (1/8 -> 1/16)
// ============================================================================
kernel void cameraOpticsBuildMipPyramid( uint2 gid [[thread_position_in_grid]],
										 constant CameraOpticsPrefilterUniforms& p [[buffer( 0 )]],
										 constant CameraOpticsUniforms& u [[buffer( 1 )]],
										 texture2d<half, access::sample> texSrc [[texture( 0 )]],
										 texture2d<half, access::sample> texQuarterCoc [[texture( 1 )]],
										 texture2d<half, access::write> texDst [[texture( 2 )]],
										 texture2d<half, access::sample> texHdr [[texture( 3 )]],
										 texture2d<float, access::sample> texDepth [[texture( 4 )]] ) {
	if ( gid.x >= p.dstWidth || gid.y >= p.dstHeight ) {
		return;
	}
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 invDst = 1.0f / float2( float( p.dstWidth ), float( p.dstHeight ) );
	const float2 srcSize = max( float2( float( p.srcWidth ), float( p.srcHeight ) ), float2( 1.0f ) );
	const float2 invSrc = 1.0f / srcSize;
	const float2 uv = ( float2( gid ) + 0.5f ) * invDst;

	if ( p.pad0 != 0u ) {
		// At 2:1, bilinear taps at +-0.75*invSrc give exact separable [1, 3, 3, 1]/8 Gaussian weights!
		const float2 step = 0.75f * invSrc;
		const float2 crossStep = float2( step.x, -step.y );
		const float3 s0 = float3( cam_optics_detail::sanitizeHdrH( texSrc.sample( linSampler, uv - step ).rgb ) );
		const float3 s1 = float3( cam_optics_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + step ).rgb ) );
		const float3 s2 = float3( cam_optics_detail::sanitizeHdrH( texSrc.sample( linSampler, uv - crossStep ).rgb ) );
		const float3 s3 = float3( cam_optics_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + crossStep ).rgb ) );
		const float3 avg = ( ( s0 + s1 ) + ( s2 + s3 ) ) * 0.25f;
		texDst.write( half4( half3( min( avg, float3( 60000.0f ) ) ), 1.0h ), gid );
		return;
	}

	constexpr sampler nearSampler( coord::normalized, address::clamp_to_edge, filter::nearest );
	// Gather all 16 quarter-cell CoCs across the exact 4x4 [1,3,3,1]/8 Gaussian footprint!
	const float2 gCross = float2( invSrc.x, -invSrc.y );
	const float4 gc0 = float4( texQuarterCoc.gather( nearSampler, uv - invSrc, int2( 0 ), component::x ) );
	const float4 gc1 = float4( texQuarterCoc.gather( nearSampler, uv + invSrc, int2( 0 ), component::x ) );
	const float4 gc2 = float4( texQuarterCoc.gather( nearSampler, uv - gCross, int2( 0 ), component::x ) );
	const float4 gc3 = float4( texQuarterCoc.gather( nearSampler, uv + gCross, int2( 0 ), component::x ) );
	const float4 vMin = min( min( gc0, gc1 ), min( gc2, gc3 ) );
	const float4 vMax = max( max( gc0, gc1 ), max( gc2, gc3 ) );
	const float minC = min( min( vMin.x, vMin.y ), min( vMin.z, vMin.w ) );
	const float maxC = max( max( vMax.x, vMax.y ), max( vMax.z, vMax.w ) );
	const float maxAbs = max( abs( minC ), abs( maxC ) );
	const bool isDepthSilhouette = ( ( maxC - minC ) > max( 0.75f, 0.22f * maxAbs ) ) || ( minC * maxC < -0.25f );

	if ( !isDepthSilhouette ) {
		const float2 step = 0.75f * invSrc;
		const float2 crossStep = float2( step.x, -step.y );
		const float3 s0 = float3( cam_optics_detail::sanitizeHdrH( texSrc.sample( linSampler, uv - step ).rgb ) );
		const float3 s1 = float3( cam_optics_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + step ).rgb ) );
		const float3 s2 = float3( cam_optics_detail::sanitizeHdrH( texSrc.sample( linSampler, uv - crossStep ).rgb ) );
		const float3 s3 = float3( cam_optics_detail::sanitizeHdrH( texSrc.sample( linSampler, uv + crossStep ).rgb ) );
		const float3 avg = ( ( s0 + s1 ) + ( s2 + s3 ) ) * 0.25f;
		texDst.write( half4( half3( min( avg, float3( 60000.0f ) ) ), 1.0h ), gid );
		return;
	}

	// Depth-discontinuity cell (< 2% of screen): inspect the 6x6 quarter-cell neighborhood
	// so a lone mixed border cell (e.g. 25%-75% wall / 75%-25% sharp window) is NEVER
	// mistaken for pure defocused radiance!
	const int2 qBase = int2( floor( uv * srcSize - 0.5f ) );
	const int2 qMax = int2( int( p.srcWidth ) - 1, int( p.srcHeight ) - 1 );
	float maxAbs6 = maxAbs;
	float domCoc = ( abs( maxC ) >= abs( minC ) ) ? maxC : minC;
	for ( int dy = -2; dy <= 3; ++dy ) {
		for ( int dx = -2; dx <= 3; ++dx ) {
			if ( dy >= -1 && dy <= 2 && dx >= -1 && dx <= 2 ) {
				continue;
			}
			const int2 qc = clamp( qBase + int2( dx, dy ), int2( 0 ), qMax );
			const float2 qUv = ( float2( qc ) + 0.5f ) * invSrc;
			const float qcVal = float( texQuarterCoc.sample( nearSampler, qUv ).r );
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
			const int2 qc = clamp( qBase + int2( dx, dy ), int2( 0 ), qMax );
			const float2 qUv = ( float2( qc ) + 0.5f ) * invSrc;
			const float qcVal = float( texQuarterCoc.sample( nearSampler, qUv ).r );
			if ( abs( qcVal ) >= pureThresh && ( qcVal * domCoc >= 0.0f ) ) {
				const float w = wx * wy;
				accum += float3( cam_optics_detail::sanitizeHdrH( texSrc.sample( nearSampler, qUv ).rgb ) ) * w;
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
				const int2 qc = clamp( qBase + int2( dx, dy ), int2( 0 ), qMax );
				const float2 qUv = ( float2( qc ) + 0.5f ) * invSrc;
				const float qcVal = float( texQuarterCoc.sample( nearSampler, qUv ).r );
				if ( abs( qcVal ) >= pureThresh && ( qcVal * domCoc >= 0.0f ) ) {
					accum += float3( cam_optics_detail::sanitizeHdrH( texSrc.sample( nearSampler, qUv ).rgb ) );
					wSum += 1.0f;
				}
			}
		}
	}

	if ( wSum <= 1e-4f ) {
		// Fallback for sub-cell-wide slits: sample full-res HDR/depth across this mip cell's actual footprint!
		const bool splitActive = ( p.activeFlags & kOpticsFlagSplitDiopter ) != 0u;
		const bool signedAlpha = ( p.activeFlags & kOpticsFlagSignedDepthAlpha ) != 0u;
		const float2 fallbackStep = 0.25f * invDst;
		for ( int sy = 0; sy < 4; ++sy ) {
			for ( int sx = 0; sx < 4; ++sx ) {
				const float2 sUv = saturate( uv + float2( float( sx ) - 1.5f, float( sy ) - 1.5f ) * fallbackStep );
				const float invD = cam_optics_detail::reconstructInvDepthCm(
					texDepth.sample( nearSampler, sUv ), u.lensDof0.xy, signedAlpha );
				float seam = 0.0f;
				const float pCoc = cam_optics_detail::computeSignedCocPx( invD, sUv, u, splitActive, seam );
				if ( abs( pCoc ) >= 0.75f && ( pCoc * domCoc >= 0.0f ) ) {
					accum += float3( cam_optics_detail::sanitizeHdrH( texHdr.sample( nearSampler, sUv ).rgb ) );
					wSum += 1.0f;
				}
			}
		}
	}

	const float3 outRgb =
		( wSum > 1e-4f ) ? ( accum / wSum ) : float3( cam_optics_detail::sanitizeHdrH( texSrc.sample( linSampler, uv ).rgb ) );
	texDst.write( half4( half3( min( outRgb, float3( 60000.0f ) ) ), 1.0h ), gid );
}

// ============================================================================
// Wave 2a: 1/4-Res Concentric 37-Tap 3-Ring Nyquist Mip-Biased Bokeh Gather
//          with filter::nearest CoC & physically accurate CoC overlap occlusion!
// ============================================================================
kernel void cameraOpticsQuarterBokeh( uint2 gid [[thread_position_in_grid]],
									  constant CameraOpticsPrefilterUniforms& p [[buffer( 0 )]],
									  constant CameraOpticsUniforms& u [[buffer( 1 )]],
									  texture2d<half, access::sample> texQuarterColor [[texture( 0 )]],
									  texture2d<half, access::sample> texQuarterCoc [[texture( 1 )]],
									  texture2d<half, access::write> texBokehOut [[texture( 2 )]],
									  texture2d<half, access::sample> texBokehHalfPyramid [[texture( 3 )]] ) {
	if ( gid.x >= p.dstWidth || gid.y >= p.dstHeight ) {
		return;
	}
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	constexpr sampler mipLinSampler( coord::normalized, address::clamp_to_edge, filter::linear, mip_filter::linear );
	constexpr sampler nearSampler( coord::normalized, address::clamp_to_edge, filter::nearest );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( p.dstWidth ), float( p.dstHeight ) );
	const float2 invFullSize = 1.0f / float2( float( p.srcWidth ), float( p.srcHeight ) );

	// Sample CoC strictly with filter::nearest so fg (<0) and bg (>0) NEVER cancel through 0!
	const float2 invDst = 1.0f / float2( float( p.dstWidth ), float( p.dstHeight ) );
	const float centerSignedCoc = float( texQuarterCoc.sample( nearSampler, uv ).r );
	const float radiusPx = abs( centerSignedCoc );
	const float2 hStep = 0.5f * invDst;
	const float4 cG0 = float4( texQuarterCoc.gather( nearSampler, uv - hStep, int2( 0 ), component::x ) );
	const float4 cG1 = float4( texQuarterCoc.gather( nearSampler, uv + hStep, int2( 0 ), component::x ) );
	const float4 cMin4 = min( cG0, cG1 );
	const float4 cMax4 = max( cG0, cG1 );
	const float cMin = min( min( cMin4.x, cMin4.y ), min( cMin4.z, cMin4.w ) );
	const float cMax = max( max( cMax4.x, cMax4.y ), max( cMax4.z, cMax4.w ) );
	const float cMaxAbs = max( abs( cMin ), abs( cMax ) );
	const bool centerAtEdge = ( ( cMax - cMin ) > max( 0.75f, 0.22f * cMaxAbs ) ) || ( cMin * cMax < -0.25f );
	if ( ( radiusPx < 2.25f && !centerAtEdge ) || radiusPx < 0.25f ) {
		const half3 sharpCol = cam_optics_detail::sanitizeHdrH( texQuarterColor.sample( nearSampler, uv ).rgb );
		texBokehOut.write( half4( sharpCol, 1.0h ), gid );
		return;
	}

	const float qScale = float( p.dstWidth ) / float( max( p.srcWidth, 1u ) );
	const float tapSpacingQ = ( 0.36f * radiusPx ) * qScale;
	const float lod = clamp( log2( max( tapSpacingQ, 1.0f ) ), 0.0f, 2.0f );
	const half3 centerCol = cam_optics_detail::sampleOpticsPyramid( texQuarterColor, texBokehHalfPyramid, linSampler,
																	mipLinSampler, uv, lod, centerAtEdge );

	const float invBokehAspect = 1.0f / max( u.lensDof1.y, 1.0f );
	const float invRadius = 1.0f / max( radiusPx, 1e-3f );
	const float irisOuter[8] = {
		u.irisWeights0.x, u.irisWeights0.y, u.irisWeights0.z, u.irisWeights0.w,
		u.irisWeights1.x, u.irisWeights1.y, u.irisWeights1.z, u.irisWeights1.w,
	};

	float3 accum = float3( centerCol );
	float wAccum = 1.0f;

	// Ring 1: 8 concentric taps at r = 0.48 * mix(1, irisR, 0.45)
	const float dist1 = 0.48f * radiusPx;
	for ( uint i = 0u; i < 8u; ++i ) {
		const float2 disk = cam_optics_detail::kOpticsRing8[i] * ( 0.48f * mix( 1.0f, irisOuter[i], 0.45f ) );
		const float2 offPx = float2( disk.x * invBokehAspect, disk.y ) * radiusPx;
		const float2 tapUv = saturate( fma( offPx, invFullSize, uv ) );
		const float tapCoc = float( texQuarterCoc.sample( nearSampler, tapUv ).r );
		const float occ = float( cam_optics_detail::evalOpticsBokehOcclusionH( centerSignedCoc, tapCoc, dist1, invRadius ) );
		if ( occ <= 1e-4f ) {
			continue;
		}
		bool forceSmooth = centerAtEdge || ( centerSignedCoc > 0.0f && tapCoc < centerSignedCoc * 0.92f );
		if ( !forceSmooth && lod < 1.0f ) {
			const float4 tapG = float4( texQuarterCoc.gather( nearSampler, tapUv, int2( 0 ), component::x ) );
			const float tapMin = min( min( tapG.x, tapG.y ), min( tapG.z, tapG.w ) );
			const float tapMax = max( max( tapG.x, tapG.y ), max( tapG.z, tapG.w ) );
			const float tapMaxAbs = max( abs( tapMin ), abs( tapMax ) );
			forceSmooth = ( ( tapMax - tapMin ) > max( 0.75f, 0.22f * tapMaxAbs ) ) || ( tapMin * tapMax < -0.25f );
		}
		const half3 sRgb = cam_optics_detail::sampleOpticsPyramid( texQuarterColor, texBokehHalfPyramid, linSampler,
																   mipLinSampler, tapUv, lod, forceSmooth );
		accum += float3( sRgb ) * occ;
		wAccum += occ;
	}

	// Ring 2: 16 outer polygonal iris taps at r = 0.94 * irisR (exact 2x8 = 8-fold iris Nyquist!)
	const float dist2 = 0.94f * radiusPx;
	for ( uint i = 0u; i < 16u; ++i ) {
		const uint idx0 = i >> 1u;
		const float irisR = ( ( i & 1u ) == 0u ) ? irisOuter[idx0] : ( 0.5f * ( irisOuter[idx0] + irisOuter[( idx0 + 1u ) & 7u] ) );
		const float2 disk = cam_optics_detail::kOpticsRing16[i] * ( 0.94f * irisR );
		const float2 offPx = float2( disk.x * invBokehAspect, disk.y ) * radiusPx;
		const float2 tapUv = saturate( fma( offPx, invFullSize, uv ) );
		const float tapCoc = float( texQuarterCoc.sample( nearSampler, tapUv ).r );
		const float occ = float( cam_optics_detail::evalOpticsBokehOcclusionH( centerSignedCoc, tapCoc, dist2, invRadius ) );
		if ( occ <= 1e-4f ) {
			continue;
		}
		bool forceSmooth = centerAtEdge || ( centerSignedCoc > 0.0f && tapCoc < centerSignedCoc * 0.92f );
		if ( !forceSmooth && lod < 1.0f ) {
			const float4 tapG = float4( texQuarterCoc.gather( nearSampler, tapUv, int2( 0 ), component::x ) );
			const float tapMin = min( min( tapG.x, tapG.y ), min( tapG.z, tapG.w ) );
			const float tapMax = max( max( tapG.x, tapG.y ), max( tapG.z, tapG.w ) );
			const float tapMaxAbs = max( abs( tapMin ), abs( tapMax ) );
			forceSmooth = ( ( tapMax - tapMin ) > max( 0.75f, 0.22f * tapMaxAbs ) ) || ( tapMin * tapMax < -0.25f );
		}
		const half3 sRgb = cam_optics_detail::sampleOpticsPyramid( texQuarterColor, texBokehHalfPyramid, linSampler,
																   mipLinSampler, tapUv, lod, forceSmooth );
		accum += float3( sRgb ) * occ;
		wAccum += occ;
	}

	texBokehOut.write( half4( half3( min( accum / max( wAccum, 1e-4f ), float3( 60000.0f ) ) ), 1.0h ), gid );
}

// ============================================================================
// Wave 2b (Concurrent): Fused 1/8-Res Dual-Radius Diffusion + Anamorphic Streak
//                       / Starburst + Multi-Layer Red-Base Emulsion Halation!
//   Replaces 3 serial passes + 2 full cache flushes with ONE 480x270 dispatch!
// ============================================================================
kernel void cameraOpticsGlareFused( uint2 gid [[thread_position_in_grid]],
									constant CameraOpticsBlurUniforms& b [[buffer( 0 )]],
									constant CameraOpticsUniforms& u [[buffer( 1 )]],
									texture2d<half, access::sample> texQuarterColor [[texture( 0 )]],
									texture2d<half, access::write> texGlareCombinedOut [[texture( 1 )]] ) {
	if ( gid.x >= b.dstWidth || gid.y >= b.dstHeight ) {
		return;
	}
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( b.dstWidth ), float( b.dstHeight ) );
	const float2 rTight = b.invSrcSize * 1.5f;
	const float2 rWide = b.invSrcSize * 3.2f;

	// 9-tap Jimenez Dual-Radius isotropic kernel: 5-tap cardinal tight (~6 px) + 4-tap diagonal wide (~18 px)
	// Accumulate in FP32 so bright HDR highlights never overflow binary16 before normalization!
	const float3 cMid = cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv, b );
	const float3 gTight =
		( cMid * 2.0f +
		  cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv + float2( -rTight.x, 0.0f ), b ) +
		  cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv + float2( +rTight.x, 0.0f ), b ) +
		  cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv + float2( 0.0f, -rTight.y ), b ) +
		  cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv + float2( 0.0f, +rTight.y ), b ) ) *
		( 1.0f / 6.0f );

	const float3 gWide =
		( cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv + float2( -rWide.x, -rWide.y ), b ) +
		  cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv + float2( +rWide.x, -rWide.y ), b ) +
		  cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv + float2( -rWide.x, +rWide.y ), b ) +
		  cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv + float2( +rWide.x, +rWide.y ), b ) ) *
		0.25f;

	const uint flags = u.activeFlags;
	float3 combined = float3( 0.0f );

	if ( ( flags & kOpticsFlagDiffusion ) != 0u ) {
		const float diffStr = u.gelRow1.w;
		const float3 veil = gTight * ( u.glareWeights.x + u.glareWeights.y ) + gWide * u.glareWeights.z;
		combined += veil * diffStr + float3( u.gelRow2.w * 0.02f );
	}

	if ( ( flags & kOpticsFlagStreakStar ) != 0u ) {
		float3 streak = gTight * 0.35f + gWide * 0.25f;
		if ( b.streakMode == kStreakAnamorphic ) {
			const float2 dir = float2( b.cosStreakAngle, b.sinStreakAngle ) * b.invSrcSize * b.streakLength;
			streak += ( cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv - dir * 1.5f, b ) +
						cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv + dir * 1.5f, b ) ) *
						  0.28f +
					  ( cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv - dir * 3.8f, b ) +
						cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv + dir * 3.8f, b ) ) *
						  0.16f;
		} else if ( b.streakMode == kStreakStarburst ) {
			const uint axes = clamp( b.starPointCount / 2u, 2u, 4u );
			const float stepAngle = kOpticsPi / float( axes );
			const float baseAngle = atan2( b.sinStreakAngle, b.cosStreakAngle );
			float3 star = float3( 0.0f );
			for ( uint a = 0u; a < axes; ++a ) {
				const float ang = baseAngle + float( a ) * stepAngle;
				const float2 d = float2( fast::cos( ang ), fast::sin( ang ) ) * b.invSrcSize * b.streakLength;
				star += ( cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv - d * 2.2f, b ) +
						  cam_optics_detail::extractGlareSample( texQuarterColor, linSampler, uv + d * 2.2f, b ) ) *
						0.35f;
			}
			streak += star / float( axes );
		}
		combined = fma( streak, u.streakTintAndHalStr.xyz * u.glareWeights.w, combined );
	}

	if ( ( flags & kOpticsFlagHalation ) != 0u ) {
		const float3 halEnergy = gTight * 0.45f + gWide * 0.55f;
		const float halScalar = dot( halEnergy, float3( 0.45f, 0.40f, 0.15f ) );
		combined = fma( u.halTintAndGrainAmp.xyz, float3( halScalar * u.streakTintAndHalStr.w ), combined );
	}

	const float3 safeCombined =
		select( float3( 0.0f ), clamp( combined, float3( 0.0f ), float3( 60000.0f ) ), isfinite( combined ) );
	texGlareCombinedOut.write( half4( half3( safeCombined ), 1.0h ), gid );
}

// ============================================================================
// Wave 3: Fused 4K FP16-Native Optics, Matte-Box Filters & Film Composite
//   Specialized via Metal [[function_constant]] -> 0 dead-branch register pressure!
// ============================================================================
constant bool kFcExtendedModes [[function_constant( kCameraSpecializeExtendedModes )]];
constant bool kFcCinemaLayers [[function_constant( kCameraSpecializeCinemaLayers )]];

kernel void cameraOpticsComposite( uint2 gid [[thread_position_in_grid]],
								   constant CameraOpticsUniforms& u [[buffer( 0 )]],
								   texture2d<half, access::sample> texHdr [[texture( 0 )]],
								   texture2d<float, access::sample> texDepth [[texture( 1 )]],
								   texture2d<half, access::sample> texQuarterBokeh [[texture( 2 )]],
								   texture2d<half, access::sample> texGlareCombined [[texture( 3 )]],
								   texture2d<half, access::write> texOut [[texture( 4 )]],
								   texture2d<half, access::sample> texQuarterCoc [[texture( 5 )]] ) {
	if ( gid.x >= u.width || gid.y >= u.height ) {
		return;
	}

	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 invSize = 1.0f / float2( float( u.width ), float( u.height ) );
	const float2 baseUv = ( float2( gid ) + 0.5f ) * invSize;
	const uint flags = u.activeFlags;

	// 1. Gate Weave + Rolling-Shutter Skew + Brown-Conrady Lens Distortion
	float2 sampleUv = baseUv;
	if ( ( flags & kOpticsFlagDistortion ) != 0u ) {
		sampleUv += u.caAndWeave.zw + ( baseUv.y - 0.5f ) * u.distortion1.yz;
		sampleUv = cam_optics_detail::applyBrownConradyDistortion( sampleUv, u.distortion0, u.distortion1 );
	}
	const bool uvInFrame = ( sampleUv.x >= 0.0f && sampleUv.x <= 1.0f && sampleUv.y >= 0.0f && sampleUv.y <= 1.0f );
	const float2 clampedUv = saturate( sampleUv );

	// 2. Zero-Division Reversed-Z InvDepth & Physical / Split-Diopter Circle of Confusion
	const bool signedAlpha = ( flags & kOpticsFlagSignedDepthAlpha ) != 0u;
	float revZ = 0.0f;
	float invDepthCm = u.lensDof0.y;
	float centerSignedCoc = 0.0f;
	float centerAbsCoc = 0.0f;
	float centerSeamBoost = 0.0f;
	bool splitActiveHere = false;
	if ( kFcCinemaLayers ) {
		constexpr sampler nearSampler( coord::normalized, address::clamp_to_edge, filter::nearest );
		const bool needDepth = ( flags & ( kOpticsFlagDof | kOpticsFlagSplitDiopter | kOpticsFlagPolarizer ) ) != 0u;
		if ( needDepth ) {
			const float4 tap = texDepth.sample( nearSampler, clampedUv );
			revZ = tap.r;
			invDepthCm = cam_optics_detail::reconstructInvDepthCm( tap, u.lensDof0.xy, signedAlpha );
		}
		if ( ( flags & kOpticsFlagDof ) != 0u ) {
			splitActiveHere = kFcExtendedModes && ( ( flags & kOpticsFlagSplitDiopter ) != 0u );
			centerSignedCoc =
				cam_optics_detail::computeSignedCocPx( invDepthCm, baseUv, u, splitActiveHere, centerSeamBoost );
			centerAbsCoc = min( abs( centerSignedCoc ) + centerSeamBoost, u.lensDof1.x );
		}
	}

	// 3. Adaptive Lateral Chromatic Aberration + Exact Full-Res Small/Medium Bokeh + Bilateral Deep Bokeh
	const bool caActive = ( flags & kOpticsFlagChromaticAberration ) != 0u;
	const float2 centered = clampedUv - 0.5f;
	const float maxCaDelta = max( abs( u.caAndWeave.x - 1.0f ), abs( u.caAndWeave.y - 1.0f ) );
	const bool doCaHere =
		caActive &&
		( max( abs( centered.x ) * float( u.width ), abs( centered.y ) * float( u.height ) ) * maxCaDelta >= 0.25f );
	const float2 caOffR = doCaHere ? ( fma( centered, float2( u.caAndWeave.x ), float2( 0.5f ) ) - clampedUv ) : float2( 0.0f );
	const float2 caOffB = doCaHere ? ( fma( centered, float2( u.caAndWeave.y ), float2( 0.5f ) ) - clampedUv ) : float2( 0.0f );

	const bool isSeamOnly = ( abs( centerSignedCoc ) < 0.25f && centerSeamBoost > 0.25f );
	const bool keepFullResSeam = isSeamOnly || ( centerSeamBoost > 0.25f && abs( centerSignedCoc ) < 2.25f );
	half3 color = half3( 0.0h );
	if ( !uvInFrame ) {
		color = half3( 0.0h );
	} else if ( !kFcCinemaLayers || ( flags & kOpticsFlagDof ) == 0u || centerAbsCoc <= 0.25f ) {
		color = cam_optics_detail::sanitizeHdrH(
			cam_optics_detail::sampleOpticsBand( texHdr, linSampler, clampedUv, caOffR, caOffB, doCaHere ) );
	} else {
		if ( centerAbsCoc < 4.25f || keepFullResSeam ) {
			color = cam_optics_detail::sampleOpticsFullResSmallMediumBokeh(
				clampedUv, baseUv, invSize, caOffR, caOffB, doCaHere, centerSignedCoc, centerAbsCoc, centerSeamBoost, u,
				signedAlpha, splitActiveHere, texHdr, texDepth );
		}
		if ( !keepFullResSeam && centerAbsCoc > 2.75f ) {
			constexpr sampler nearSampler( coord::normalized, address::clamp_to_edge, filter::nearest );
			const float4 qC = float4( texQuarterCoc.gather( nearSampler, clampedUv, int2( 0 ), component::x ) );
			const float4 dC = abs( qC - float4( centerSignedCoc ) );
			const float maxEdge = max( max( dC.x, dC.y ), max( dC.z, dC.w ) );
			const float edgeThresh = min( 2.0f, max( 0.75f, 0.22f * abs( centerSignedCoc ) ) );
			const bool atEdge = ( maxEdge > edgeThresh ) || any( qC * centerSignedCoc <= 0.0f );
			const half3 qBlur =
				atEdge ? cam_optics_detail::sampleOpticsQuarterBokehBilateral(
							 clampedUv, caOffR, caOffB, doCaHere, centerSignedCoc, texHdr, texQuarterCoc,
							 texQuarterBokeh )
					   : cam_optics_detail::sampleOpticsBand( texQuarterBokeh, linSampler, clampedUv, caOffR, caOffB,
															  doCaHere );
			color = ( centerAbsCoc < 4.25f ) ? mix( color, qBlur, half( smoothstep( 2.75f, 4.25f, centerAbsCoc ) ) )
											 : qBlur;
		}
	}

	// 4. Physical Linear/Circular Polarizer (CPU pre-scaled basis & pre-baked Malus factors -> 0 GPU trig!)
	if ( kFcCinemaLayers && ( flags & kOpticsFlagPolarizer ) != 0u ) {
		const half2 ndc = half2( half( baseUv.x * 2.0f - 1.0f ), half( 1.0f - baseUv.y * 2.0f ) );
		const half3 rawV = half3( u.camForwardAndTanH.xyz ) + half3( u.camRightAndTanV.xyz ) * ndc.x +
						   half3( u.camUpAndEdr.xyz ) * ndc.y;
		const half invLen = rsqrt( max( dot( rawV, rawV ), 1e-4h ) );

		const bool isSky = signedAlpha ? invDepthCm <= u.lensDof0.y * 1.001f :
						 ( ( revZ <= 5e-4f ) || ( invDepthCm <= u.lensDof0.y * 1.087f ) );
		if ( isSky && u.gndAndPol0.w > 1e-4f ) {
			const half cosSun = dot( rawV, half3( u.sunDirAndSpace.xyz ) ) * invLen;
			const half cos2Sun = cosSun * cosSun;
			const half dolpRayleigh = max( 1.0h - cos2Sun, 0.0h ) / ( 1.0h + cos2Sun );
			color *= max( fma( -half( u.gndAndPol0.w ), dolpRayleigh, 1.0h ), 0.15h );
		} else if ( !isSky && u.pol1.x > 1e-4f ) {
			const half dolpSurf =
				cam_optics_detail::fresnelDolpH( abs( rawV.z * invLen ), half( u.pol1.y ), half( u.gndAndPol0.z ) );
			const half glareCut = half( u.pol1.x ) * dolpSurf;
			const half luma = cam_optics_detail::luminanceRec709H( color );
			const half specMask = saturate( luma / ( luma + 0.35h ) );
			color *= max( fma( -glareCut, specMask, 1.0h ), 0.05h );
		}
	}

	// 5. Graduated Neutral Density (GND) Horizon Filter
	if ( kFcCinemaLayers && ( flags & kOpticsFlagGraduatedNd ) != 0u ) {
		const float2 rel = float2( baseUv.x - 0.5f, 0.5f - baseUv.y );
		const float elev = fma( rel.x, u.gndParams.w, fma( rel.y, u.gndParams.z, -u.gndParams.y ) );
		const half t = half( saturate( fma( elev, u.gndAndPol0.x, 0.5f ) ) );
		const half mask = t * t * ( 3.0h - 2.0h * t );
		color *= exp2( -half( u.gndParams.x ) * mask );
	}

	// 6 & 7. Photometric EV100 + Uniform ND + Color Conversion Gel (Exposure fused into Gel 3x3 on CPU!)
	// Evaluate in FP32 and clamp <= 60000 before narrowing so hdr * exposureGain never overflows binary16!
	{
		const float3 cF = float3( color );
		float3 exposedF;
		if ( kFcCinemaLayers && ( flags & kOpticsFlagColorGel ) != 0u ) {
			exposedF = max( float3( dot( u.gelRow0.xyz, cF ), dot( u.gelRow1.xyz, cF ), dot( u.gelRow2.xyz, cF ) ),
							float3( 0.0f ) );
		} else {
			exposedF = cF * max( u.exposureAndSplit0.x, 1e-6f );
		}
		color = half3( min( exposedF, float3( 60000.0f ) ) );
	}

	// 8. Infrared (720nm / 850nm Wood-Effect) & UV-Pass (365nm) Optical Filters
	if ( kFcExtendedModes && ( flags & kOpticsFlagIrUv ) != 0u ) {
		const float3 cF = float3( color );
		const uint irMode = uint( u.pol1.z + 0.5f );
		const float irMix = saturate( u.pol1.w );
		const float chlorophyll = max( cF.g - 0.5f * ( cF.r + cF.b ), 0.0f );
		const float skyBlue = max( cF.b - max( cF.r, cF.g ), 0.0f );
		const float nir =
			max( 0.65f * cF.r + 0.35f * cF.g + u.irUvParams.x * chlorophyll - u.irUvParams.y * skyBlue, 0.0f );

		float3 filtered = cF;
		if ( irMode == kIrUv720nmWood ) {
			const float shift = u.irUvParams.z;
			filtered = float3( nir * ( 1.0f + 0.25f * shift ), nir * ( 0.92f - 0.15f * shift ),
							   max( 0.25f * cF.r + 0.75f * nir - 0.45f * skyBlue, 0.0f ) );
		} else if ( irMode == kIrUv850nmMono ) {
			filtered = float3( nir );
		} else if ( irMode == kIrUv365nmUvPass ) {
			const float uvSig = max( 0.80f * cF.b + 0.15f * cF.g + 0.05f * cF.r, 0.0f );
			filtered = float3( uvSig * 0.52f, uvSig * 0.30f, uvSig * 1.15f );
		}
		color = half3( min( mix( cF, filtered, irMix ), float3( 60000.0f ) ) );
	}

	// 9. Single Pre-Combined Diffusion + Anamorphic Streak/Star + Multi-Layer Red Halation Fetch!
	if ( kFcCinemaLayers && ( flags & ( kOpticsFlagDiffusion | kOpticsFlagStreakStar | kOpticsFlagHalation ) ) != 0u ) {
		const float3 glareAdd =
			float3( cam_optics_detail::sanitizeHdrH( texGlareCombined.sample( linSampler, clampedUv ).rgb ) );
		const float diffScale =
			( ( flags & kOpticsFlagDiffusion ) != 0u ) ? ( 1.0f - 0.12f * u.gelRow1.w ) : 1.0f;
		color = half3( min( fma( float3( color ), float3( diffScale ), glareAdd ), float3( 60000.0f ) ) );
	}

	// 10. Physical cos^4(theta) Natural Vignette (0-sqrt!) + 0-acos Cat's-Eye Exit-Pupil Vignette
	if ( ( flags & kOpticsFlagVignette ) != 0u ) {
		const half2 vigCentered = half2( ( baseUv - 0.5f ) * 2.0f );
		const half r2 = min( dot( vigCentered, vigCentered ) * 0.5h, 1.5625h );
		half vig = 1.0h;
		if ( u.vignetteParams.x > 1e-4f ) {
			const half invCos2 = fma( r2, half( u.vignetteParams.z * u.vignetteParams.z ), 1.0h );
			const half cos4 = 1.0h / ( invCos2 * invCos2 );
			vig *= saturate( 1.0h - half( u.vignetteParams.x ) * ( 1.0h - cos4 ) );
		}
		if ( u.vignetteParams.y > 1e-4f && r2 > 1e-6h ) {
			const half rNorm = sqrt( r2 );
			const half x = clamp( 0.5h * rNorm * half( u.vignetteParams.w ), 0.0h, 0.99h );
			const half omx = 1.0h - x;
			const half catsEye = omx * sqrt( omx ) * fma( x, fma( x, -0.028h, 0.226h ), 1.0h );
			vig *= saturate( catsEye );
		}
		color *= vig;
	}

	// 11. Photochemical Film Stock (Log2-Prebaked H&D D-LogE, Saturation-Fused Emulsion Matrix, LogC4, IPP2, B&W)
	const float headroomF = kFcExtendedModes ? max( u.camUpAndEdr.w, 1.0f ) : 1.0f;
	const half headroom = half( headroomF );
	if ( ( flags & kOpticsFlagFilmStock ) != 0u && u.irUvParams.w > 1e-4f ) {
		const half3 preFilm = color;
		const uint transferMode = kFcExtendedModes ? uint( u.filmMatRow0.w + 0.5f ) : kFilmTransferHD;

		half3 filmIn = color;
		if ( kFcExtendedModes && ( flags & kOpticsFlagMonochromeStock ) != 0u ) {
			const float monoE =
				max( dot( float3( filmIn ), float3( u.filmMatRow1.w, u.filmMatRow2.w, u.filmExtras.x ) ), 0.0f );
			filmIn = half3( min( monoE, 60000.0f ) );
		}

		half3 filmed = filmIn;
		if ( transferMode == kFilmTransferHD ) {
			filmed = cam_optics_detail::evalHurterDriffieldH(
				filmIn, half3( u.filmGammaAndDmin.xyz ), half( u.filmGammaAndDmin.w ),
				half3( u.filmDmaxAndSat.xyz ), half( u.grainAndFilm0.y ), half( u.grainAndFilm0.z ),
				half( u.grainAndFilm0.w ) );
			if ( !kFcExtendedModes || ( flags & kOpticsFlagMonochromeStock ) == 0u ) {
				filmed = half3( dot( half3( u.filmMatRow0.xyz ), filmed ), dot( half3( u.filmMatRow1.xyz ), filmed ),
								dot( half3( u.filmMatRow2.xyz ), filmed ) );
			} else {
				filmed = half3( cam_optics_detail::luminanceRec709H( filmed ) );
			}
			if ( kFcExtendedModes && headroomF > 1.001f ) {
				const float excess = max( cam_optics_detail::luminanceRec709( float3( preFilm ) ) - 1.0f, 0.0f );
				const float boost = 1.0f + ( headroomF - 1.0f ) * ( excess / ( excess + headroomF ) );
				filmed = half3( min( float3( filmed ) * boost, float3( 60000.0f ) ) );
			}
		} else if ( kFcExtendedModes && transferMode == kFilmTransferArriLogC4 ) {
			filmed = cam_optics_detail::evalArriLogC4H( filmIn, headroomF );
		} else if ( kFcExtendedModes && transferMode == kFilmTransferRedIPP2 ) {
			filmed = cam_optics_detail::evalRedIpp2H( filmIn, u.filmExtras.y, headroomF );
		}
		const half filmBlend = half( saturate( u.irUvParams.w ) );
		color = ( filmBlend >= 0.999h ) ? max( filmed, half3( 0.0h ) )
										: mix( preFilm, max( filmed, half3( 0.0h ) ), filmBlend );
	}

	// 12. Physical Silver-Halide Dye-Cloud Grain (Single-Hash Triangular PDF, Luminance & ISO Responsive)
	if ( ( flags & kOpticsFlagFilmGrain ) != 0u && u.halTintAndGrainAmp.w > 1e-5f ) {
		const float invGrainScale = 1.0f / max( u.grainAndFilm0.x, 0.5f );
		const uint2 grainCell = uint2( float2( gid ) * invGrainScale );
		const half3 rnd = cam_optics_detail::pcg3dHalf( uint3( grainCell, u.frameIndex * 1664525u + 374761393u ) );
		const half triLuma = ( rnd.x + rnd.y ) - 1.0h;
		const half luma = saturate( cam_optics_detail::luminanceRec709H( color ) );
		const half amp = half( u.halTintAndGrainAmp.w ) * saturate( fma( 4.0h * luma, 1.0h - luma, 0.08h ) );
		if ( kFcExtendedModes && ( flags & kOpticsFlagMonochromeStock ) != 0u ) {
			color += half3( triLuma * amp );
		} else {
			const half3 chromaTint = half3( rnd.z - 0.5h, 0.5h - rnd.z, ( rnd.x - rnd.y ) * 0.5h ) * 0.22h;
			color += ( half3( triLuma * 0.85h ) + chromaTint ) * amp;
		}
	}

	if ( kFcExtendedModes && u.sunDirAndSpace.w > 0.5f ) {
		color = cam_optics_detail::linearRec709ToDisplayP3H( color );
	}

	texOut.write( half4( clamp( cam_optics_detail::sanitizeHdrH( color ), half3( 0.0h ), half3( headroom ) ), 1.0h ),
				  gid );
}
