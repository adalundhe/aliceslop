// ============================================================================
// OrraMetal Wide-Gamut Color Management, Perceptual Spaces, CIE DeltaE2000,
// and ACES Reference Gamut Compression (RGC v1.3) Metal Compute Kernels
// ============================================================================

#ifndef ORRA_ENGINE_COLOR_MANAGEMENT_H
#include "ColorManagement.h"
#endif

using namespace metal;
using namespace engine::color;

// Batch bidirectional color-space conversion with Bradford or CAT16 adaptation.
kernel void colorSpaceConvertBatchKernel( constant ColorBatchUniforms& u [[buffer( 0 )]],
										  device const float4* inColors [[buffer( 1 )]],
										  device float4* outColors [[buffer( 2 )]],
										  uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.meta.x ) {
		return;
	}
	const float4 src = inColors[gid];
	const float3 dst = convertColorSpace( src.xyz, u.meta.y, u.meta.z, u.meta.w );
	outColors[gid] = float4( dst, src.w );
}

// Perceptual space round-trip verification kernel:
//   mode == 0: Linear sRGB -> Oklab -> Oklch -> Oklab -> Linear sRGB
//   mode == 1: Absolute CIE XYZ D65 (nits) -> JzAzBz -> JzCzhz -> JzAzBz -> CIE XYZ D65 (nits)
kernel void colorPerceptualRoundTripKernel( constant ColorBatchUniforms& u [[buffer( 0 )]],
											device const float4* inColors [[buffer( 1 )]],
											device float4* outColors [[buffer( 2 )]],
											uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.meta.x ) {
		return;
	}
	const float4 src = inColors[gid];
	if ( u.meta.y == 0u ) {
		const float3 lab = linearSrgbToOklab( src.xyz );
		const float3 lch = oklabToOklch( lab );
		const float3 back = oklabToLinearSrgb( oklchToOklab( lch ) );
		outColors[gid] = float4( back, lab.x );
	} else {
		const float refPeakNits = ( u.whitePoint.z > 0.0f ) ? u.whitePoint.z : 10000.0f;
		const float3 jab = xyzD65NitsToJzAzBz( src.xyz, refPeakNits );
		const float3 jch = jzAzBzToJzCzhz( jab );
		const float3 back = jzAzBzToXyzD65Nits( jzCzhzToJzAzBz( jch ), refPeakNits );
		outColors[gid] = float4( back, jab.x );
	}
}

// GPU batch CIE DeltaE2000 (Sharma et al. 2005) color difference evaluator.
kernel void colorDeltaE2000BatchKernel( constant ColorBatchUniforms& u [[buffer( 0 )]],
										device const float4* labA [[buffer( 1 )]],
										device const float4* labB [[buffer( 2 )]],
										device float4* outDeltaE [[buffer( 3 )]],
										uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.meta.x ) {
		return;
	}
	const float dE = cieDeltaE2000( labA[gid].xyz, labB[gid].xyz, u.extra.y, u.extra.z, u.extra.w );
	outDeltaE[gid] = float4( dE, 0.0f, 0.0f, 1.0f );
}

// GPU batch ACES 1.3 Reference Gamut Compression (forward & invertible inverse).
kernel void acesRgcBatchKernel( constant ColorBatchUniforms& u [[buffer( 0 )]],
								device const float4* inColors [[buffer( 1 )]],
								device float4* outColors [[buffer( 2 )]],
								uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.meta.x ) {
		return;
	}
	const float4 src = inColors[gid];
	const float3 dst = ( u.meta.y == 0u ) ? acesRgcForward( src.xyz, u.rgc ) : acesRgcInverse( src.xyz, u.rgc );
	outColors[gid] = float4( dst, src.w );
}
