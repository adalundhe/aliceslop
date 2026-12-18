// ============================================================================
// Metal 3.1 Compute Kernels: Spatiotemporal Ray-Tracing Denoiser & Compact
// Neural Ray-Reconstruction (NRD / ReBLUR / SVGF-Class Pipeline)
//
// 3-Stage Zero-Hardcoded-Policy Pipeline:
//   1. denoiseTemporalReprojectAndClamp : Hit-distance virtual motion vectors,
//      geometry-aware firefly clamping, disocclusion reset & YCoCg variance clamp
//   2. denoiseAtrousWaveletStep         : Variance-guided 5x5 B3-spline A-Trous
//      edge-stopping filter (w_mesh * w_depth * w_normal * w_luma(sigma))
//   3. denoiseNeuralRayReconstruct      : Compact 8 -> 8 -> 4 neural residual
//      refiner preserving high-frequency detail while suppressing residual variance
//
// Compiles cleanly under -std=metal3.1 -Wall -Werror (safe math mode).
// ============================================================================

#ifndef ORRA_ENGINE_RENDER_DENOISING_SPATIOTEMPORAL_DENOISER_AND_RAY_RECONSTRUCTION_H
#include "SpatiotemporalDenoiserAndRayReconstruction.h"
#endif

using namespace metal;
using namespace engine::render::denoising;

namespace denoising_gpu_detail {

struct DenoiserPassCountersAtomic {
	atomic_uint fireflyRejectedCount;
	atomic_uint disocclusionCount;
	atomic_uint nanInfCount;
	atomic_uint validPixelCount;
};
static_assert( sizeof( DenoiserPassCountersAtomic ) == sizeof( DenoiserPassCounters ),
			   "DenoiserPassCountersAtomic ABI mismatch" );

} // namespace denoising_gpu_detail

kernel void denoiseTemporalReprojectAndClamp(
	constant DenoiserUniforms& u [[buffer( 0 )]],
	device const DenoiserGBufferSample* currGbuf [[buffer( 1 )]],
	device const DenoiserGBufferSample* prevGbuf [[buffer( 2 )]],
	device const DenoiserSignalSample* currSignal [[buffer( 3 )]],
	device const DenoiserHistoryPixel* prevHistory [[buffer( 4 )]],
	device DenoiserHistoryPixel* currHistory [[buffer( 5 )]],
	device DenoiserSignalSample* outAtrousSeed [[buffer( 6 )]],
	device denoising_gpu_detail::DenoiserPassCountersAtomic* counters [[buffer( 7 )]],
	uint2 gid [[thread_position_in_grid]] ) {
	uint32_t fireflyCount = 0u;
	uint32_t disoccCount = 0u;
	uint32_t nanCount = 0u;
	uint32_t validCount = 0u;

	const bool inBounds = ( gid.x < u.width ) && ( gid.y < u.height );
	if ( inBounds ) {
		DenoiserHistoryPixel histOut{};
		DenoiserSignalSample seedOut{};
		denoiserEvalTemporalPixel( gid.x, gid.y, u, currGbuf, prevGbuf, currSignal, prevHistory, histOut, seedOut,
								   fireflyCount, disoccCount, nanCount, validCount );
		const uint32_t idx = gid.y * u.width + gid.x;
		currHistory[idx] = histOut;
		outAtrousSeed[idx] = seedOut;
	}

	const uint32_t simdFirefly = simd_sum( fireflyCount );
	const uint32_t simdDisocc = simd_sum( disoccCount );
	const uint32_t simdNan = simd_sum( nanCount );
	const uint32_t simdValid = simd_sum( validCount );
	if ( simd_is_first() ) {
		if ( simdFirefly != 0u ) {
			atomic_fetch_add_explicit( &counters->fireflyRejectedCount, simdFirefly, memory_order_relaxed );
		}
		if ( simdDisocc != 0u ) {
			atomic_fetch_add_explicit( &counters->disocclusionCount, simdDisocc, memory_order_relaxed );
		}
		if ( simdNan != 0u ) {
			atomic_fetch_add_explicit( &counters->nanInfCount, simdNan, memory_order_relaxed );
		}
		if ( simdValid != 0u ) {
			atomic_fetch_add_explicit( &counters->validPixelCount, simdValid, memory_order_relaxed );
		}
	}
}

kernel void denoiseAtrousWaveletStep( constant DenoiserUniforms& u [[buffer( 0 )]],
									  device const DenoiserGBufferSample* currGbuf [[buffer( 1 )]],
									  device const DenoiserSignalSample* srcSignal [[buffer( 2 )]],
									  device DenoiserSignalSample* dstSignal [[buffer( 3 )]],
									  uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= u.width || gid.y >= u.height ) {
		return;
	}
	const uint32_t idx = gid.y * u.width + gid.x;
	dstSignal[idx] = denoiserEvalAtrousStepPixel( gid.x, gid.y, u, currGbuf, srcSignal );
}

kernel void denoiseNeuralRayReconstruct( constant DenoiserUniforms& u [[buffer( 0 )]],
										 constant DenoiserNeuralWeights& weights [[buffer( 1 )]],
										 device const DenoiserGBufferSample* currGbuf [[buffer( 2 )]],
										 device const DenoiserHistoryPixel* currHistory [[buffer( 3 )]],
										 device const DenoiserSignalSample* atrousIn [[buffer( 4 )]],
										 device const DenoiserSignalSample* rawSignal [[buffer( 5 )]],
										 device DenoiserSignalSample* outSignal [[buffer( 6 )]],
										 uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= u.width || gid.y >= u.height ) {
		return;
	}
	const uint32_t idx = gid.y * u.width + gid.x;
	outSignal[idx] =
		denoiserEvalNeuralReconstructPixel( gid.x, gid.y, u, weights, currGbuf, currHistory, atrousIn, rawSignal );
}
