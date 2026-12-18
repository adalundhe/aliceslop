// ============================================================================
// CinemaSensorAndPrint.metal
// 4K Apple Silicon camera kernels. Record timing on the deployed profile.
//   1. frontierSensorHalationExtract     (1/8-res) - Isotropic Dual-Layer Red + Green Halation
//   2. frontierSensorAndPrintStandalone  (4K)      - Opt-in Standalone Dual-Gain Sensor + Textures +
//                                                    HNCS + Negative->DIR->BleachBypass->Print +
//                                                    Format-Accurate Silver Grain + DP Assist
//   3. frontierCinemaCombinedComposite   (4K)      - Function-Constant Specialized Fused 4K Pass:
//                                                    FP16 negative and print, dual gain readout
//                                                    & Selwyn Grain, 1-Calc 3-Band Distortion!
//
// Binding Hygiene: Compute buffers [0..1], textures [0..6] (zero collision with
// reserved fragment 15/24, vertex 17/18, or textures 48-51).
// ============================================================================

#ifndef ORRA_CINEMA_FRONTIER_MULTI_ELEMENT_LENS_OPTICS_H_INCLUDED
#include "MultiElementLensOptics.h"
#endif

#ifndef ORRA_CINEMA_FRONTIER_SENSOR_AND_PRINT_H_INCLUDED
#include "CinemaSensorAndPrint.h"
#endif

using namespace metal;
using namespace engine::camera::cinema_frontier;

constant bool kFrontierEnableDpOverlays [[function_constant( kCinemaSensorDp )]];
constant bool kFrontierFilmOnlyFastPath [[function_constant( kCinemaFilmOnly )]];
constant uint kFrontierLensFlags [[function_constant( kCinemaLensFlags )]];
constant uint kFrontierSensorFlags [[function_constant( kCinemaSensorFlags )]];

namespace sensor_frontier_detail {

using objective::sanitizeHdrH;

inline half lumaRec709H( half3 c ) {
	return dot( c, half3( 0.2126h, 0.7152h, 0.0722h ) );
}

inline float lumaRec709( float3 c ) {
	return dot( c, float3( 0.2126f, 0.7152f, 0.0722f ) );
}

inline uint3 fastHash3( uint3 v ) {
	v = v * 747796405u + 2891336453u;
	v ^= ( v >> 15u );
	v.x += v.y ^ v.z;
	v.y += v.z ^ v.x;
	v.z += v.x ^ v.y;
	v = v * 277803737u;
	return v ^ ( v >> 16u );
}

inline half3 unitNoise3FastH( uint2 coord, uint frameIdx, uint salt ) {
	const uint3 v = fastHash3( uint3( coord, frameIdx * 2u + salt ) );
	const half3 lo = half3( ushort3( v & 0x03ffu ) );
	const half3 hi = half3( ushort3( ( v >> 10u ) & 0x03ffu ) );
	return ( lo - hi ) * half( 2.44948974f / 1024.0f );
}

inline half3 staticPrnuFastH( uint2 gid ) {
	uint h = gid.x * 747796405u + gid.y * 2891336453u + 277803737u;
	h = ( ( h >> ( ( h >> 28u ) + 4u ) ) ^ h ) * 277803737u;
	h ^= ( h >> 22u );
	const half3 u = half3( ushort3( h & 0x03ffu, ( h >> 10u ) & 0x03ffu, ( h >> 20u ) & 0x03ffu ) );
	return fma( u, half3( 1.7320508f / 512.0f ), half3( -1.7320508f ) );
}

inline half3 sampleClumpedSilverGrainFastH( uint2 gid, uint frameIdx, float invClump, half chromaRatio ) {
	const uint2 cell = uint2( float2( gid ) * invClump );
	const half3 raw = unitNoise3FastH( cell, frameIdx, 101u );
	const half mono = ( raw.x + raw.y + raw.z ) * half( 1.0f / 3.0f );
	return mix( half3( mono ), raw, saturate( chromaRatio ) );
}

// Exact midpoint slope = gamma (d/dx [0.5 + 0.5*x/sqrt(x^2+4)] at x=0 == 0.25) with smooth asymmetric
// toe/shoulder!
inline half3 evalHurterDriffieldRelDensityH( half3 relLog10E, half3 slopeRgb, half3 dSpanRgb, half toeSoft,
											 half shoulderSoft, half midOff ) {
	const half3 kAsym = select( half3( toeSoft ), half3( shoulderSoft ), relLog10E >= half3( 0.0h ) );
	const half3 x = fma( slopeRgb, relLog10E, half3( midOff ) );
	const half3 c2 = fma( kAsym, abs( relLog10E ), half3( 4.0h ) );
	const half3 sig = fma( half3( 0.5h ), x * rsqrt( fma( x, x, c2 ) ), half3( 0.5h ) );
	return dSpanRgb * sig;
}

// Hasselblad Natural Color Solution (HNCS): Chromaticity-Locked 16-Bit Highlight Rolloff
inline float3 evalHncsColor( float3 linRgb, constant CinemaSensorAndPrintUniforms& u ) {
	const float3 c = max( linRgb, float3( 0.0f ) );
	const float3 cal = max(
		float3( dot( u.hncsMatRow0.xyz, c ), dot( u.hncsMatRow1.xyz, c ), dot( u.hncsMatRow2.xyz, c ) ),
		float3( 0.0f ) );
	const float yIn = max( lumaRec709( cal ), 1e-6f );
	const float p = u.hncsParams0.y;
	const float wp = max( u.hncsParams0.x, 2.0f );
	const float yPow = powr( yIn, p );
	const float k = 0.62f * ( 1.0f + 4.0f / wp );
	const float yOut = saturate( yPow / ( yPow + k ) );

	// Constant-hue scaling of (cal - yIn * 1) guarantees mathematically zero hue-angle skew across 8+ stops!
	const float3 chromaDir = cal - float3( yIn );
	const float desat = 1.0f / ( 1.0f + u.hncsParams0.z * max( yIn - 0.35f, 0.0f ) );
	float s = ( yOut / yIn ) * desat;

	// Gamut-preserving uniform radial clamp along constant-hue line so NO channel clips independently
	if ( chromaDir.x > 1e-6f )
		s = min( s, ( 1.0f - yOut ) / chromaDir.x );
	else if ( chromaDir.x < -1e-6f )
		s = min( s, yOut / ( -chromaDir.x ) );
	if ( chromaDir.y > 1e-6f )
		s = min( s, ( 1.0f - yOut ) / chromaDir.y );
	else if ( chromaDir.y < -1e-6f )
		s = min( s, yOut / ( -chromaDir.y ) );
	if ( chromaDir.z > 1e-6f )
		s = min( s, ( 1.0f - yOut ) / chromaDir.z );
	else if ( chromaDir.z < -1e-6f )
		s = min( s, yOut / ( -chromaDir.z ) );

	s = max( s, 0.0f );
	const float3 hncsRgb = fma( chromaDir, float3( s ), float3( yOut ) );
	return mix( c, hncsRgb, saturate( u.hncsMatRow0.w ) );
}

// ARRI ALEXA 35 LogC4 -> Reveal Display Shoulder (FP32 so EDR excess + headroom never overflows binary16!)
inline half3 evalArriRevealColorH( float3 linRgb, float headroom ) {
	const float3 c = max( linRgb, float3( 0.0f ) );
	constexpr float a = 2231.8263090676883f;
	constexpr float b = 0.9071358748778103f;
	constexpr float cOff = 0.09286412512218964f;
	const float3 logC4 = ( ( fast::log2( a * c + 64.0f ) - 6.0f ) / 14.0f ) * b + cOff;
	const float3 t = saturate( ( logC4 - 0.09286f ) * 1.10236f );
	const float3 s = t * t * ( 3.0f - 2.0f * t );
	float3 out = mix( t, s, 0.55f );
	if ( headroom > 1.001f ) {
		const float excess = max( lumaRec709( c ) - 1.0f, 0.0f );
		out *= 1.0f + ( headroom - 1.0f ) * ( excess / ( excess + headroom ) );
	}
	return half3( min( out, float3( 60000.0f ) ) );
}

// Native FP16 True Two-Stage Photochemical Pipeline (zero powr/log10/exp -> 2x Apple Silicon throughput!):
//   Scene Exposure (+ Halation) -> Negative H&D -> 3x3 DIR Matrix -> Contact Print H&D ->
//   ENR Metallic-Silver Bleach Bypass -> Positive Projected Transmittance 10^(-D) = exp2(-D * log2(10))
inline half3 evalNegativeToPrintH( float3 linRgb, constant CinemaSensorAndPrintUniforms& u, uint flags ) {
	float3 exposed = max( linRgb * u.negCurve2.z, float3( 1e-4f ) );
	const bool isMono = ( ( flags & kSensorFlagMonochromeStock ) != 0u );
	if ( isMono ) {
		const float m = max( dot( exposed, u.monoWeightsAndGrain.xyz ), 1e-4f );
		exposed = float3( m );
	}

	// Stage 1: Camera Negative Emulsion H&D Density (log2 -> log10 in native FP16)
	const half3 relNegLog10 = half3( fma( log2( exposed ), float3( 0.30103f ), float3( -u.negCurve1.w ) ) );
	const half3 negSpan = half3( u.negCurve1.xyz );
	const half3 dNegRel = evalHurterDriffieldRelDensityH( relNegLog10, half3( u.negCurve0.xyz ), negSpan,
														  half( u.negCurve2.x ), half( u.negCurve2.y ), 0.0h );

	// 3x3 DIR (Developer Inhibitor Releasing) Dye-Coupler Inter-Image Matrix
	half3 dDir = dNegRel;
	if ( !isMono ) {
		dDir = max( half3( dot( half3( u.dirMatRow0.xyz ), dNegRel ), dot( half3( u.dirMatRow1.xyz ), dNegRel ),
						   dot( half3( u.dirMatRow2.xyz ), dNegRel ) ),
					half3( 0.0h ) );
	}

	// Stage 2: Optical Contact Print Exposure using algebraic midpoint offset (u.halationParams1.y)
	const half3 relPrintLog10 = ( 0.5h * negSpan - dDir ) + half3( u.dirMatRow2.w );
	const half3 prSpan = max( half3( u.printCurve1.xyz ), half3( 0.5h ) );
	const half toeH = half( u.printTintAndToe.w );
	half3 dPrintRel = evalHurterDriffieldRelDensityH( relPrintLog10, half3( u.printCurve0.xyz ), prSpan, toeH,
													  toeH * 1.25h, half( u.halationParams1.y ) );

	// Bleach Bypass (ENR / Silver Retention): metallic silver adds monochrome contrast while thinning dye chroma!
	const half bleachMix = half( u.negCurve2.w );
	if ( bleachMix > 1e-3h ) {
		const half dSilver = lumaRec709H( dPrintRel );
		const half dPivot = half( u.printCurve1.w );
		const half silverContrast = fma( dSilver - dPivot, bleachMix * half( u.dirMatRow0.w ), dSilver );
		const half chromaScale = max( 1.0h - bleachMix * half( u.dirMatRow1.w ), 0.0h );
		dPrintRel = max( fma( dPrintRel - half3( dSilver ), half3( chromaScale ), half3( silverContrast ) ),
						 half3( 0.0h ) );
	}

	// Positive projected transmittance T = 10^(-D_printRel) = exp2(-D_printRel * 3.321928h)
	half3 posRgb = exp2( -dPrintRel * half( 3.32192809h ) ) * half3( u.printTintAndToe.xyz );
	if ( isMono ) {
		posRgb = half3( posRgb.g );
	}
	return saturate( posRgb );
}

inline float samplePeakingToneLuma( texture2d<half, access::sample> texHdr, sampler linSampler, float2 sampleUv,
									float exposureGain ) {
	const float3 c = float3( sanitizeHdrH( texHdr.sample( linSampler, sampleUv ).rgb ) ) * exposureGain;
	const float l = max( lumaRec709( c ), 0.f );
	return l / ( 1.0f + l );
}

inline half evalImageFocusPeakingMaskH( texture2d<half, access::sample> texHdr, sampler linSampler, float2 uv,
										float2 invSize, float exposureGain ) {
	const float lC = samplePeakingToneLuma( texHdr, linSampler, uv, exposureGain );
	const float lL = samplePeakingToneLuma( texHdr, linSampler, uv - float2( invSize.x, 0.0f ), exposureGain );
	const float lR = samplePeakingToneLuma( texHdr, linSampler, uv + float2( invSize.x, 0.0f ), exposureGain );
	const float lU = samplePeakingToneLuma( texHdr, linSampler, uv - float2( 0.0f, invSize.y ), exposureGain );
	const float lD = samplePeakingToneLuma( texHdr, linSampler, uv + float2( 0.0f, invSize.y ), exposureGain );
	const float laplacian = abs( lC - 0.25f * ( lL + lR + lU + lD ) );
	return half( smoothstep( 0.025f, 0.12f, laplacian ) );
}

// Live ARRI / SmallHD 11-zone False-Color IRE scale + Zebra 70/95 + Aspect Matte
inline half3 applyDpAssistAndMatteH( half3 col, float2 uv, uint2 gid, half focusSharpMask, uint flags,
									 constant CinemaSensorAndPrintUniforms& u ) {
	half3 out = col;
	if ( ( flags & kSensorFlagDpAssistOverlay ) != 0u ) {
		const float ire = saturate( float( lumaRec709H( col ) ) ) * 100.0f;
		if ( u.dpOverlayMode == kDpOverlayFalseColorIre ) {
			if ( ire < 2.5f )
				out = half3( 0.36h, 0.05h, 0.55h );
			else if ( ire < 10.0f )
				out = half3( 0.05h, 0.16h, 0.72h );
			else if ( ire < 20.0f )
				out = half3( 0.05h, 0.62h, 0.78h );
			else if ( ire >= 38.0f && ire <= 42.5f )
				out = half3( 0.14h, 0.72h, 0.18h );
			else if ( ire >= 52.0f && ire <= 58.0f )
				out = half3( 0.96h, 0.58h, 0.68h );
			else if ( ire >= 85.0f && ire < 96.0f )
				out = half3( 0.96h, 0.88h, 0.12h );
			else if ( ire >= 96.0f )
				out = half3( 0.94h, 0.08h, 0.08h );
			else
				out = half3( half( ire * 0.01f ) );
		} else if ( u.dpOverlayMode == kDpOverlayZebra70 || u.dpOverlayMode == kDpOverlayZebra95 ) {
			const bool hit = ( u.dpOverlayMode == kDpOverlayZebra70 )
								 ? ( ire >= u.dpAssistParams.y && ire <= u.dpAssistParams.y + 5.0f )
								 : ( ire >= u.dpAssistParams.z );
			if ( hit && ( ( ( gid.x + gid.y + u.frameIndex * 2u ) / 4u ) & 1u ) == 0u ) {
				out = half3( 1.0h, 0.92h, 0.12h );
			}
		} else if ( u.dpOverlayMode == kDpOverlayFocusPeaking ) {
			const half peakWeight = saturate( focusSharpMask * half( 0.45f * u.dpAssistParams.w ) );
			out = mix( out, half3( 0.12h, 1.0h, 0.25h ), peakWeight );
		}
	}

	if ( ( flags & kSensorFlagAspectMatte ) != 0u ) {
		const bool outside = ( uv.x < u.aspectMatteRect.x ) || ( uv.x > u.aspectMatteRect.z ) ||
							 ( uv.y < u.aspectMatteRect.y ) || ( uv.y > u.aspectMatteRect.w );
		if ( outside ) {
			out *= half( 1.0f - saturate( u.dpAssistParams.x ) );
		}
	}
	return out;
}

// Complete Dual-Gain Sensor + Texture + Halation + Color Science + Selwyn Grain Core
inline half3 runSensorAndPhotochemicalCoreH( float3 rawHdr, half3 localAvgRefH, float microContrastWeight,
											 half3 halationRgbH, uint2 gid,
											 constant CinemaSensorAndPrintUniforms& u, bool filmOnlySpecialized,
											 uint flags ) {
	float3 c = max( rawHdr * u.sensorNoise1.z, float3( 0.0f ) );

	// 1. Static PRNU (Photo-Response Non-Uniformity) - 4-op fixed-pattern hash
	if ( ( flags & kSensorFlagPrnu ) != 0u ) {
		c = max( fma( c, float3( staticPrnuFastH( gid ) ) * u.sensorNoise1.x, c ), float3( 0.0f ) );
	}

	// 2. ARRI ALEXA 35 Dual-Gain (HCG/LCG) + Physical Poisson Photon Shot Noise + Read Noise (0 GPU divs!)
	if ( ( flags & kSensorFlagShotAndReadNoise ) != 0u ) {
		const float3 invEpu1e6 = u.sensorQeAndTex.xyz;
		float readNoiseE = u.sensorNoise0.z;
		if ( ( flags & kSensorFlagDualGain ) != 0u ) {
			const float luma = lumaRec709( c );
			const float cross = max( u.sensorNoise0.w, 1e-4f );
			const float lcgBlend = smoothstep( cross * 0.5f, cross * 1.5f, luma );
			readNoiseE = mix( u.sensorNoise0.y, u.sensorNoise0.z, lcgBlend );
		}

		float texNoiseMult = 1.0f;
		if ( ( flags & kSensorFlagSensorTexture ) != 0u ) {
			const float hiWeight = smoothstep( 0.08f, 0.75f, lumaRec709( c ) );
			texNoiseMult = mix( u.textureGrainParams.x, u.textureGrainParams.y, hiWeight );
		}

		// Preserve the full range of the sensor packet. A 1000 e- well at
		// high ISO can exceed half precision before the square root.
		const float3 rn1000 = invEpu1e6 * ( readNoiseE * .001f );
		const float3 sigmaNorm = sqrt( fma( c, invEpu1e6, rn1000 * rn1000 ) ) * ( texNoiseMult * .001f );
		const uint salt = uint( u.hncsMatRow2.w );
		const float3 nUnit = float3( unitNoise3FastH( gid, u.frameIndex, 19u + salt ) );
		c = max( fma( nUnit, sigmaNorm, c ), float3( 0.0f ) );
	}

	// 3. ARRI-Style Sensor Texture Micro-Contrast & Tone Character (K445 / P429 / G522 / F568)
	// Gain and the neighbourhood integral can exceed half range even when
	// their difference and the final stored highlight are representable.
	if ( ( flags & kSensorFlagSensorTexture ) != 0u ) {
		if ( ( flags & kSensorFlagMicroContrast ) != 0u && microContrastWeight > 1e-4f ) {
			const float3 detail = c - float3( localAvgRefH ) * u.sensorNoise1.z;
			c = max( fma( detail, float3( u.sensorQeAndTex.w * microContrastWeight ), c ), float3( 0.f ) );
		}
		c = max( c + u.textureGrainParams.z, float3( 0.f ) );
		const float warmth = u.textureGrainParams.w;
		if ( warmth != 0.f ) {
			c *= float3( 1.f + warmth, 1.f, 1.f - warmth );
		}
	}
	if ( ( flags & kSensorFlagDualLayerHalation ) != 0u ) {
		c += float3( halationRgbH );
	}
	half3 outH = half3( min( c, float3( 60000.0f ) ) );
	if ( filmOnlySpecialized ) {
		outH = evalNegativeToPrintH( c, u, flags );
	} else if ( u.colorPipelineMode == kColorPipelineNegativeToPrint ) {
		outH = evalNegativeToPrintH( c, u, flags );
	} else if ( u.colorPipelineMode == kColorPipelineHncs ) {
		outH = half3( evalHncsColor( c, u ) );
	} else if ( u.colorPipelineMode == kColorPipelineArriRevealDualGain ) {
		outH = evalArriRevealColorH( c, u.hncsMatRow1.w );
	}

	// 6. Format-Accurate Silver-Halide Dye-Cloud Grain (1-hash Selwyn granularity: IMAX 65mm < S35 < Super16)
	if ( ( flags & kSensorFlagSilverHalideGrain ) != 0u ) {
		const half grainAmp = half( u.monoWeightsAndGrain.w );
		const half luma = saturate( lumaRec709H( outH ) );
		const half bell = fma( 4.0h * luma * ( 1.0h - luma ), 0.75h, 0.25h );
		half3 g = sampleClumpedSilverGrainFastH( gid, u.frameIndex, u.grainAndHalation0.x, half( u.halationParams1.w ) );
		if ( ( flags & kSensorFlagMonochromeStock ) != 0u ) {
			g = half3( g.g );
		}
		outH = max( fma( g, half3( grainAmp * bell ), outH ), half3( 0.0h ) );
	}

	return outH;
}


inline float3 extractHalationFlux( texture2d<half, access::sample> texSrc, sampler linSampler, float2 uv,
								  float exposureGain, float thresh ) {
	const float3 c = float3( sanitizeHdrH( texSrc.sample( linSampler, saturate( uv ) ).rgb ) ) * exposureGain;
	const float peak = max( c.r, max( c.g, c.b ) );
	const float knee = max( thresh * 0.35f, 1e-4f );
	float soft = clamp( peak - thresh + knee, 0.0f, 2.0f * knee );
	soft = ( soft * soft ) / ( 4.0f * knee );
	const float gain = max( soft, peak - thresh ) / max( peak, 1e-4f );
	return c * max( gain, 0.0f );
}

} // namespace sensor_frontier_detail

// ============================================================================
// Wave 2c (Concurrent): 1/8-Res Isotropic Dual-Layer Spectral Halation (Red + Green)
// ============================================================================
kernel void frontierSensorHalationExtract( uint2 gid [[thread_position_in_grid]],
										   constant CinemaHalationExtractUniforms& h [[buffer( 0 )]],
										   texture2d<half, access::sample> texSrc [[texture( 0 )]],
										   texture2d<half, access::write> texHalationOut [[texture( 1 )]] ) {
	if ( gid.x >= h.dstWidth || gid.y >= h.dstHeight ) {
		return;
	}
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 invDst = 1.0f / float2( h.dstWidth, h.dstHeight );
	const float2 uv = ( float2( gid ) + 0.5f ) * invDst;
	const float expGain = h.exposureGain;
	const float thresh = h.halationThreshold;

	// Resolution-invariant inner tight scatter (middle green-sensitive + inner red-sensitive emulsion layer)
	const float2 rInner = invDst * 0.65f;
	const float3 cMid = sensor_frontier_detail::extractHalationFlux( texSrc, linSampler, uv, expGain, thresh );
	const float3 inner =
		( cMid * 2.0f +
		  sensor_frontier_detail::extractHalationFlux( texSrc, linSampler, uv + float2( -rInner.x, 0.0f ), expGain,
													   thresh ) +
		  sensor_frontier_detail::extractHalationFlux( texSrc, linSampler, uv + float2( +rInner.x, 0.0f ), expGain,
													   thresh ) +
		  sensor_frontier_detail::extractHalationFlux( texSrc, linSampler, uv + float2( 0.0f, -rInner.y ), expGain,
													   thresh ) +
		  sensor_frontier_detail::extractHalationFlux( texSrc, linSampler, uv + float2( 0.0f, +rInner.y ), expGain,
													   thresh ) ) *
		float( 1.0f / 6.0f );

	// Isotropic 8-tap wide scatter (polyester/triacetate film-base reflection back into bottom red layer!)
	const float2 rOuter = invDst * 1.55f;
	const float2 rDiag = rOuter * 0.70710678f;
	const float3 outer =
		( sensor_frontier_detail::extractHalationFlux( texSrc, linSampler, uv + float2( -rOuter.x, 0.0f ), expGain,
													   thresh ) +
		  sensor_frontier_detail::extractHalationFlux( texSrc, linSampler, uv + float2( +rOuter.x, 0.0f ), expGain,
													   thresh ) +
		  sensor_frontier_detail::extractHalationFlux( texSrc, linSampler, uv + float2( 0.0f, -rOuter.y ), expGain,
													   thresh ) +
		  sensor_frontier_detail::extractHalationFlux( texSrc, linSampler, uv + float2( 0.0f, +rOuter.y ), expGain,
													   thresh ) +
		  sensor_frontier_detail::extractHalationFlux( texSrc, linSampler, uv + float2( -rDiag.x, -rDiag.y ), expGain,
													   thresh ) +
		  sensor_frontier_detail::extractHalationFlux( texSrc, linSampler, uv + float2( +rDiag.x, -rDiag.y ), expGain,
													   thresh ) +
		  sensor_frontier_detail::extractHalationFlux( texSrc, linSampler, uv + float2( -rDiag.x, +rDiag.y ), expGain,
													   thresh ) +
		  sensor_frontier_detail::extractHalationFlux( texSrc, linSampler, uv + float2( +rDiag.x, +rDiag.y ), expGain,
													   thresh ) ) *
		0.125f;

	const float innerFlux = dot( inner, float3( 0.50f, 0.38f, 0.12f ) );
	const float outerFlux = dot( outer, float3( 0.55f, 0.35f, 0.10f ) );
	const float redHalo = ( innerFlux * 0.42f + outerFlux * 0.58f ) * h.redStrength;
	const float greenHalo = innerFlux * h.greenStrength;
	const float blueHalo = innerFlux * float( h.greenStrength * 0.12f );

	texHalationOut.write( half4( objective::packedRadiance( float3( redHalo, greenHalo, blueHalo ) ), 1.0h ), gid );
}

// ============================================================================
// Standalone 4K CinemaSensorAndPrint Pass (Zero MultiElementLens dependency!)
// ============================================================================
kernel void frontierSensorAndPrintStandalone( uint2 gid [[thread_position_in_grid]],
											  constant CinemaSensorAndPrintUniforms& u [[buffer( 0 )]],
											  texture2d<half, access::sample> texHdr [[texture( 0 )]],
											  texture2d<half, access::sample> texEighthHalation [[texture( 1 )]],
											  texture2d<half, access::write> texOut [[texture( 2 )]] ) {
	if ( gid.x >= u.width || gid.y >= u.height ) {
		return;
	}
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 invSize = 1.0f / float2( float( u.width ), float( u.height ) );
	float2 uv = ( float2( gid ) + 0.5f ) * invSize;

	if ( ( u.activeFlags & kSensorFlagRollingShutterSkew ) != 0u ) {
		uv = saturate( uv + ( uv.y - 0.5f ) * u.sensorNoise1.wy );
	}

	const half3 rawHdr = sensor_frontier_detail::sanitizeHdrH( texHdr.sample( linSampler, uv ).rgb );
	half3 localAvg = rawHdr;
	if ( ( u.activeFlags & kSensorFlagMicroContrast ) != 0u ) {
		const float2 sx = float2( invSize.x * 1.5f, 0.0f );
		const float2 sy = float2( 0.0f, invSize.y * 1.5f );
		const half3 n0 = sensor_frontier_detail::sanitizeHdrH( texHdr.sample( linSampler, uv - sx - sy ).rgb );
		const half3 n1 = sensor_frontier_detail::sanitizeHdrH( texHdr.sample( linSampler, uv + sx - sy ).rgb );
		const half3 n2 = sensor_frontier_detail::sanitizeHdrH( texHdr.sample( linSampler, uv - sx + sy ).rgb );
		const half3 n3 = sensor_frontier_detail::sanitizeHdrH( texHdr.sample( linSampler, uv + sx + sy ).rgb );
		localAvg = half3( ( ( float3( n0 ) + float3( n1 ) ) + ( float3( n2 ) + float3( n3 ) ) ) * 0.25f );
	}
	half3 halation = half3( 0.0h );
	if ( ( u.activeFlags & kSensorFlagDualLayerHalation ) != 0u ) {
		halation = texEighthHalation.sample( linSampler, uv ).rgb;
	}

	half3 finalCol = sensor_frontier_detail::runSensorAndPhotochemicalCoreH(
		float3( rawHdr ), localAvg, 1.0f, halation, gid, u, false, u.activeFlags );
	if ( ( u.activeFlags & ( kSensorFlagAspectMatte | kSensorFlagDpAssistOverlay ) ) != 0u ) {
		half mask = 0.h;
		if ( ( u.activeFlags & kSensorFlagDpAssistOverlay ) && u.dpOverlayMode == kDpOverlayFocusPeaking )
			mask = sensor_frontier_detail::evalImageFocusPeakingMaskH( texHdr, linSampler, uv, invSize, u.sensorNoise1.z );
		finalCol = sensor_frontier_detail::applyDpAssistAndMatteH( finalCol, uv, gid, mask, u.activeFlags, u );
	}
	texOut.write( half4( min( finalCol, half3( 60000.0h ) ), 1.0h ), gid );
}

// ============================================================================
// Wave 3 (Fused 4K Combined Pass): MultiElementLens + Dual-Gain Sensor + HNCS +
// Negative->DIR->BleachBypass->Print + Dual-Layer Halation + Selwyn Grain!
// ============================================================================
kernel void frontierCinemaCombinedComposite( uint2 gid [[thread_position_in_grid]],
											 constant MultiElementLensUniforms& lu [[buffer( 0 )]],
											 constant CinemaSensorAndPrintUniforms& su [[buffer( 1 )]],
											 texture2d<half, access::sample> texHdr [[texture( 0 )]],
											 texture2d<float, access::sample> texDepth [[texture( 1 )]],
											 texture2d<half, access::sample> texQuarterBokeh [[texture( 2 )]],
											 texture2d<half, access::sample> texEighthGhosts [[texture( 3 )]],
											 texture2d<half, access::sample> texEighthHalation [[texture( 4 )]],
											 texture2d<half, access::sample> texQuarterColor [[texture( 5 )]],
											 texture2d<half, access::write> texOut [[texture( 6 )]],
											 texture2d<half, access::sample> texDepthEdgeMask [[texture( 7 )]] ) {
	// Both forms read the same calibrated packet. A moving shutter may have
	// a different enabled set even with the same lens and exposure.
	const uint sensorFlags = is_function_constant_defined( kFrontierSensorFlags ) ? kFrontierSensorFlags : su.activeFlags;
	const uint lensFlags = is_function_constant_defined( kFrontierLensFlags ) ? kFrontierLensFlags : lu.activeFlags;
	if ( gid.x >= su.width || gid.y >= su.height ) {
		return;
	}
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 uvBase = ( float2( gid ) + 0.5f ) / float2( float( su.width ), float( su.height ) );
	float2 uv = uvBase;

	if ( !kFrontierFilmOnlyFastPath && ( ( sensorFlags & kSensorFlagRollingShutterSkew ) != 0u ) ) {
		uv = saturate( uv + ( uv.y - 0.5f ) * su.sensorNoise1.wy );
	}

	const auto objectiveSample =
		objective::project( uv, lu, lensFlags, texHdr, texDepth, texQuarterBokeh, texEighthGhosts, texDepthEdgeMask, texQuarterColor );
	const auto opticalCol = objectiveSample.light;
	const auto uvG = objectiveSample.field;


	// 5. Dual-Gain Sensor + ARRI Texture + Dual-Layer Halation + Negative->Print/HNCS + Selwyn Grain
	half3 localAvg = half3( 0.h );
	float microContrastWeight = 0.0f;
	if ( ( sensorFlags & kSensorFlagMicroContrast ) != 0u ) {
		microContrastWeight = 1.0f - smoothstep( 0.5f, 2.5f, abs( objectiveSample.signedCocPx ) );
		if ( microContrastWeight > 1e-4f ) {
			localAvg = sensor_frontier_detail::sanitizeHdrH( texQuarterColor.sample( linSampler, uvG ).rgb ) *
					   objectiveSample.naturalVignette;
		}
	}
	half3 halation = half3( 0.0h );
	if ( ( sensorFlags & kSensorFlagDualLayerHalation ) != 0u ) {
		halation = texEighthHalation.sample( linSampler, uvG ).rgb;
	}

	half3 finalCol = sensor_frontier_detail::runSensorAndPhotochemicalCoreH(
		opticalCol, localAvg, microContrastWeight, halation, gid, su, kFrontierFilmOnlyFastPath, sensorFlags );

	if ( kFrontierEnableDpOverlays ) {
		half mask = 0.h;
		if ( ( sensorFlags & kSensorFlagDpAssistOverlay ) && su.dpOverlayMode == kDpOverlayFocusPeaking ) {
			if ( abs( lu.depthDof0.w ) > 1.e-4f ) {
				float cocPx = objectiveSample.signedCocPx;
				if ( ( lensFlags & kLensFlagBokehPsf ) == 0u ) {
					constexpr sampler point( coord::normalized, address::clamp_to_edge, filter::nearest );
					const float invDepth = objective::reconstructInvDepthCm( texDepth.sample( point, uvG ), lu, lensFlags );
					cocPx = objective::computeScheimpflugSignedCocPx( invDepth, uvG, lu, lensFlags );
				}
				mask = half( 1.f - smoothstep( .15f, 1.25f, abs( cocPx ) ) );
			} else {
				const float2 invSize = 1.f / float2( su.width, su.height );
				mask = sensor_frontier_detail::evalImageFocusPeakingMaskH( texHdr, linSampler, uvG, invSize, su.sensorNoise1.z );
			}
		}
		finalCol = sensor_frontier_detail::applyDpAssistAndMatteH( finalCol, uvBase, gid, mask, sensorFlags, su );
	}

	texOut.write( half4( min( finalCol, half3( 60000.0h ) ), 1.0h ), gid );
}
