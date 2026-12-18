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

// Frame-Graph Texture-Bound Variance-Guided 5x5 B3-Spline A-Trous Edge-Stopping Filter
// Directly filters live GI radiance attachment on the frame command buffer (zero CPU readback!)
// using canonical GBufferB (worldNormal.xyz, roughness) and Reversed-Z Depth edge-stopping weights.
kernel void denoiseFrameGiAtrousTexture( constant DenoiserUniforms& u [[buffer( 0 )]],
										 texture2d<float, access::read> giIn [[texture( 0 )]],
										 texture2d<float, access::read> depthTex [[texture( 1 )]],
										 texture2d<float, access::read> gbufBTex [[texture( 2 )]],
										 texture2d<float, access::write> giOut [[texture( 3 )]],
										 uint2 gid [[thread_position_in_grid]] ) {
	const uint gw = giOut.get_width();
	const uint gh = giOut.get_height();
	if ( gid.x >= gw || gid.y >= gh ) {
		return;
	}
	const uint dw = max( depthTex.get_width(), 1u );
	const uint dh = max( depthTex.get_height(), 1u );
	const int2 maxG = int2( int( max( giIn.get_width(), 1u ) ) - 1, int( max( giIn.get_height(), 1u ) ) - 1 );
	const float2 uvC = ( float2( gid ) + 0.5f ) / float2( float( gw ), float( gh ) );
	const uint2 fcC = min( uint2( uvC * float2( float( dw ), float( dh ) ) ), uint2( dw - 1u, dh - 1u ) );
	const float dC = depthTex.read( fcC ).x;
	const float3 cC = max( giIn.read( min( gid, uint2( maxG ) ) ).xyz, float3( 0.0f ) );
	if ( dC <= 1e-6f ) {
		giOut.write( float4( cC, 1.0f ), gid );
		return;
	}
	const float3 nC = normalize( gbufBTex.read( fcC ).xyz + float3( 0.0f, 0.0f, 1e-6f ) );
	const float lC = dot( cC, float3( 0.2126f, 0.7152f, 0.0722f ) );
	const float phiDepth = max( u.phiDepth, 1e-3f );
	const float phiNormal = max( u.phiNormal, 1.0f );
	const float phiLuma = max( u.phiLuminance, 0.05f );
	const int step = max( int( u.atrousStepSize ), 1 );

	constexpr float kB3[3] = { 0.375f, 0.25f, 0.0625f };
	float3 sum = float3( 0.0f );
	float wSum = 0.0f;
	for ( int dy = -2; dy <= 2; ++dy ) {
		const float wy = kB3[abs( dy )];
		for ( int dx = -2; dx <= 2; ++dx ) {
			const float wk = kB3[abs( dx )] * wy;
			const uint2 sG = uint2( clamp( int2( gid ) + int2( dx * step, dy * step ), int2( 0 ), maxG ) );
			const float2 uvS = ( float2( sG ) + 0.5f ) / float2( float( gw ), float( gh ) );
			const uint2 fcS = min( uint2( uvS * float2( float( dw ), float( dh ) ) ), uint2( dw - 1u, dh - 1u ) );
			const float dS = depthTex.read( fcS ).x;
			if ( dS <= 1e-6f ) {
				continue;
			}
			const float3 nS = normalize( gbufBTex.read( fcS ).xyz + float3( 0.0f, 0.0f, 1e-6f ) );
			const float3 cS = max( giIn.read( sG ).xyz, float3( 0.0f ) );
			const float lS = dot( cS, float3( 0.2126f, 0.7152f, 0.0722f ) );

			const float wDepth = exp( -abs( dC - dS ) / ( phiDepth * max( dC, 1e-3f ) ) );
			const float wNormal = pow( clamp( dot( nC, nS ), 0.0f, 1.0f ), phiNormal );
			const float wLuma = exp( -abs( lC - lS ) / ( phiLuma + 0.1f * max( lC, 0.05f ) ) );
			const float w = wk * wDepth * wNormal * wLuma;
			sum += cS * w;
			wSum += w;
		}
	}
	const float3 filtered = ( wSum > 1e-6f ) ? ( sum / wSum ) : cC;
	giOut.write( float4( max( filtered, float3( 0.0f ) ), 1.0f ), gid );
}
