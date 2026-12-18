// ============================================================================
// Metal 3.1 Compute Kernels for Render Lane 2:
//   - perceptualEvalFlipAndDeltaE2000 : Per-pixel FLIP (HyAB + Opponent CSF +
//     1st/2nd-order spatial features) + Exact Sharma-Wu-Dalal CIEDE2000 + MSE
//   - perceptualEvalSsimTiles         : Per-tile Windowed SSIM (Wang et al. 2004)
//   - asyncComputeWorkloadKernel      : Deterministic dual-queue overlap &
//     MTLEvent synchronization verification workload
// ============================================================================

#ifndef ORRA_ENGINE_RENDER_GRAPH_ASYNC_TBDR_PROFILING_H
#include "AsyncRenderGraphTbdrAndProfiling.h"
#endif

using namespace metal;
using namespace engine::render::graph;

kernel void perceptualEvalFlipAndDeltaE2000( constant PerceptualDiffUniforms& u [[buffer( 0 )]],
											 device const float4* refPixels [[buffer( 1 )]],
											 device const float4* testPixels [[buffer( 2 )]],
											 device PerceptualPixelEval* outEvals [[buffer( 3 )]],
											 uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= u.width || gid.y >= u.height ) {
		return;
	}
	const uint32_t idx = gid.y * u.width + gid.x;
	outEvals[idx] = evaluatePerceptualPixel( refPixels, testPixels, gid.x, gid.y, u );
}

kernel void perceptualEvalSsimTiles( constant PerceptualDiffUniforms& u [[buffer( 0 )]],
									 device const float4* refPixels [[buffer( 1 )]],
									 device const float4* testPixels [[buffer( 2 )]],
									 device PerceptualSsimTileOutput* outTiles [[buffer( 3 )]],
									 uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t tileSize = u.tileSize > 0u ? u.tileSize : 1u;
	const uint32_t tilesX = ( u.width + tileSize - 1u ) / tileSize;
	const uint32_t tilesY = ( u.height + tileSize - 1u ) / tileSize;
	if ( gid.x >= tilesX || gid.y >= tilesY ) {
		return;
	}
	const uint32_t tileIdx = gid.y * tilesX + gid.x;
	outTiles[tileIdx] = evaluateSsimTile( refPixels, testPixels, gid.x, gid.y, u );
}

kernel void asyncComputeWorkloadKernel( constant AsyncComputeWorkloadUniforms& u [[buffer( 0 )]],
										device const float4* inputBuf [[buffer( 1 )]],
										device float4* outputBuf [[buffer( 2 )]],
										uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.elementCount ) {
		return;
	}
	outputBuf[gid] = evaluateAsyncWorkloadElement( inputBuf[gid], gid, u );
}
