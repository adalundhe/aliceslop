// ============================================================================
// OrraMetal 40-Core Metal GPU Spectral Uplifting, Multi-Bounce Transport &
// Stokes-Shift Fluorescence Compute Kernels
// ============================================================================

#ifndef ORRA_ENGINE_COLOR_SPECTRAL_ENGINE_H
#include "SpectralEngine.h"
#endif

using namespace metal;
using namespace engine::color;

// Batch GPU Jakob-Hanika spectral uplifting: 16^3 seed LUT + inline Gauss-Newton polish.
// Writes float4(c0, c1, c2, roundTripErrorNorm) per sample!
kernel void spectralUpliftBatchKernel( constant SpectralUpliftUniforms& u [[buffer( 0 )]],
									   device const SpectrumCoeffs* seedLut [[buffer( 1 )]],
									   device const float4* inRgb [[buffer( 2 )]],
									   device float4* outCoeffsAndErr [[buffer( 3 )]],
									   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.meta.x ) {
		return;
	}
	const float3 rgb = inRgb[gid].xyz;
	const SpectrumCoeffs seed = lookupSeedLutTrilinear( seedLut, u.meta.y, rgb );
	const SpectrumCoeffs c =
		polishSpectrumCoeffs32( rgb, seed, u.d65Weights32, u.meta.z, u.solverParams.x, u.solverParams.y );

	float3 roundTrip = float3( 0.0f );
	for ( uint32_t i = 0u; i < kSpectralBins32; ++i ) {
		const float4 w = u.d65Weights32[i];
		const float r = evalSigmoidReflectanceU( c, w.w );
		roundTrip += w.xyz * r;
	}
	const float3 diff = roundTrip - rgb;
	const float err = sqrt( dot( diff, diff ) );
	outCoeffsAndErr[gid] = float4( c.c0, c.c1, c.c2, err );
}

// Batch GPU physical relighting with multi-bounce R(lambda)^k & Stokes-shift fluorescence.
// Writes float4(relitColorInDstSpace, photometricLuminanceY) per query!
kernel void spectralRelightBatchKernel( constant SpectralUpliftUniforms& u [[buffer( 0 )]],
										constant IlluminantSpdTables& spdTables [[buffer( 1 )]],
										device const SpectralRelightQuery* queries [[buffer( 2 )]],
										device float4* outRelit [[buffer( 3 )]],
										uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.meta.x ) {
		return;
	}
	const SpectralRelightQuery q = queries[gid];
	const float3 xyz = evalSpectralMaterialXyz32( q.mat, q.flags.y, q.flags.x, q.extra.x, q.flags.w != 0u,
												  q.extra.y > 0.5f, q.extra.z, q.extra.w, spdTables, u.cmf32 );

	float3 outRgb = xyz;
	if ( q.flags.z != kColorSpaceCieXyz ) {
		outRgb = colorMulMat3Vec( colorSpaceXyzToRgbMatrix( q.flags.z ), xyz );
	}
	outRelit[gid] = float4( outRgb, xyz.y );
}

// Batch GPU unified spectral optics (Airy thin-film, Beer-Lambert, Kubelka-Munk, Lekner-Dorf),
// delegated directly to SpectralOptics.h with zero duplicate optical math.
kernel void spectralOpticsBatchKernel( constant uint32_t& count [[buffer( 0 )]],
									   device const SpectralOpticsBatchQuery* queries [[buffer( 1 )]],
									   device SpectralOpticsBatchResult* outputs [[buffer( 2 )]],
									   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= count ) {
		return;
	}
	outputs[gid] = evalSpectralOpticsQuery( queries[gid] );
}
