// ============================================================================
// OrraShader Wave 4A: SpectralPolarizedMultiBounceTransport.metal
//
// Apple Silicon Metal 3.1 Compute Kernels:
//   1. spmtGenerateMicrofacetLutKernel   : 32x32 Kulla-Conty / Zeltner GGX
//      directional-albedo LUT E(mu_o, alpha) via stratified Heitz VNDF.
//   2. spmtFinalizeMicrofacetLutAvgKernel: 32-entry hemispherical average
//      E_avg(alpha) via 8-point Gauss-Legendre quadrature.
//   3. spmtPolarizedTransportKernel      : Full 4-band Hero-Wavelength Spectral
//      + 4x4 Mueller-Stokes Polarization Transport + Cloude Coherency Validator.
//   4. spmtAddingDoublingStackKernel     : Belcour/Jakob N-Slab (<=6) Adding-
//      Doubling + Multi-Bounce Microfacet + MIS White-Furnace Integrator.
//   5. spmtDonaldsonEmissionKernel       : Bispectral 4x4 Donaldson Fluorescence
//      + Time-Integrating Phosphorescence + CODATA-2018 Planck Blackbody.
//
// Compiles cleanly under: -std=metal3.1 -Wall -Werror
// ============================================================================

#include <metal_stdlib>
#ifndef ORRA_ENGINE_SHADERS_FRONTIER_SPECTRAL_POLARIZED_MULTI_BOUNCE_TRANSPORT_H
#include "SpectralPolarizedMultiBounceTransport.h"
#endif

using namespace metal;
using namespace engine::shaders::frontier;

// ----------------------------------------------------------------------------
// Kernel 1: Generate 32x32 Directional-Albedo LUT E(mu_o, alpha)
// ----------------------------------------------------------------------------
kernel void spmtGenerateMicrofacetLutKernel( constant SpmtBatchUniforms& u [[buffer( 0 )]],
											 device MicrofacetAlbedoLut* lut [[buffer( 1 )]],
											 uint2 gid [[thread_position_in_grid]] ) {
	ORRA_SPMT_NO_FP_CONTRACT
	if ( gid.x >= kSpmtLutMuDim || gid.y >= kSpmtLutAlphaDim ) {
		return;
	}
	const float mu = lutIndexToMu( gid.x );
	const float alpha = lutIndexToAlpha( gid.y );
	const uint32_t samplesPerDim = ( u.lutSamplesPerDim >= 4u ) ? u.lutSamplesPerDim : 16u;
	lut->eDirectional[gid.y * kSpmtLutMuDim + gid.x] = evalGgxSingleScatterAlbedo( mu, alpha, samplesPerDim );
}

// ----------------------------------------------------------------------------
// Kernel 2: Finalize 32-Entry Hemispherical Average E_avg(alpha)
// ----------------------------------------------------------------------------
kernel void spmtFinalizeMicrofacetLutAvgKernel( device MicrofacetAlbedoLut* lut [[buffer( 0 )]],
												uint gid [[thread_position_in_grid]] ) {
	ORRA_SPMT_NO_FP_CONTRACT
	if ( gid >= kSpmtLutAlphaDim ) {
		return;
	}
	lut->eAvg[gid] = computeLutRowHemisphericalAvg( lut, gid );
}

// ----------------------------------------------------------------------------
// Kernel 3: Full 4-Band Hero-Wavelength Spectral + 4x4 Mueller-Stokes Transport
// ----------------------------------------------------------------------------
kernel void spmtPolarizedTransportKernel( constant SpmtBatchUniforms& u [[buffer( 0 )]],
										  device const SpmtPolarizedQuery* queries [[buffer( 1 )]],
										  device SpmtPolarizedResult* results [[buffer( 2 )]],
										  uint gid [[thread_position_in_grid]] ) {
	ORRA_SPMT_NO_FP_CONTRACT
	if ( gid >= u.count ) {
		return;
	}
	const SpmtPolarizedQuery q = queries[gid];
	results[gid] = evaluatePolarizedTransportSample( q, u.cloudeEigenTol );
}

// ----------------------------------------------------------------------------
// Kernel 4: Belcour/Jakob N-Slab Adding-Doubling + Multi-Bounce White-Furnace
// ----------------------------------------------------------------------------
kernel void spmtAddingDoublingStackKernel( constant SpmtBatchUniforms& u [[buffer( 0 )]],
										   device const SpmtAddingDoublingQuery* queries [[buffer( 1 )]],
										   device const MicrofacetAlbedoLut* lut [[buffer( 2 )]],
										   device SpmtAddingDoublingResult* results [[buffer( 3 )]],
										   uint gid [[thread_position_in_grid]] ) {
	ORRA_SPMT_NO_FP_CONTRACT
	if ( gid >= u.count ) {
		return;
	}
	results[gid] = evaluateAddingDoublingQuerySample( &queries[gid], lut, u.whiteFurnaceCeiling );
}

// ----------------------------------------------------------------------------
// Kernel 5: Bispectral 4x4 Donaldson Fluorescence, Phosphorescence & Blackbody
// ----------------------------------------------------------------------------
kernel void spmtDonaldsonEmissionKernel( constant SpmtBatchUniforms& u [[buffer( 0 )]],
										 device const SpmtDonaldsonQuery* queries [[buffer( 1 )]],
										 device SpmtDonaldsonResult* results [[buffer( 2 )]],
										 uint gid [[thread_position_in_grid]] ) {
	ORRA_SPMT_NO_FP_CONTRACT
	if ( gid >= u.count ) {
		return;
	}
	const SpmtDonaldsonQuery q = queries[gid];
	results[gid] = evaluateDonaldsonEmissionSample( q );
}
