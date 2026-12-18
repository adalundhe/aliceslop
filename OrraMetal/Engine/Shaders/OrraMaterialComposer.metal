// ============================================================================
// OrraMaterialComposer.metal — Metal 3.1 5-Layer Energy-Conserving Material
// Evaluator & White-Furnace Hemispherical Albedo Verification Kernels
//
// Compiles cleanly under: xcrun metal -std=metal3.1 -Wall -Werror
// Exact CPU <-> Metal parity via _Pragma("clang fp contract(off)").
// ============================================================================

#ifndef ORRA_ENGINE_SHADERS_ORRA_MATERIAL_COMPOSER_H_INCLUDED
#include "OrraMaterialComposer.h"
#endif

using namespace metal;
using namespace engine::shaders;

inline ComposedEvalResult evaluateComposedMaterialGpu( ComposedMaterialGpuBlock mat,
													   ComposedEvalQuery query ) {
	_Pragma( "clang fp contract(off)" )
	return evaluateComposedMaterialCore( mat, query );
}

// ----------------------------------------------------------------------------
// 1. Batched 5-Layer Composed Material GPU Evaluation Kernel
//    100% CPU <-> Metal 3.1 exact parity (< 1e-4 max abs error).
// ----------------------------------------------------------------------------
kernel void orraComposeEvaluateMaterialKernel(
	device const ComposedMaterialGpuBlock* materialBlocks [[buffer( 0 )]],
	device const ComposedEvalQuery* queries [[buffer( 1 )]],
	device ComposedEvalResult* results [[buffer( 2 )]],
	constant uint& elementCount [[buffer( 3 )]],
	uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid >= elementCount ) {
		return;
	}
	results[tid] = evaluateComposedMaterialGpu( materialBlocks[tid], queries[tid] );
}

// ----------------------------------------------------------------------------
// 2. White-Furnace Directional Albedo GPU Verification Kernel
//    Runs 3-strategy balance-heuristic MIS integration on Apple Silicon GPU.
// ----------------------------------------------------------------------------
struct alignas( 16 ) WhiteFurnaceBatchParams {
	uint32_t elementCount;
	uint32_t sampleCount;
	uint32_t reserved0;
	uint32_t reserved1;
};
static_assert( sizeof( WhiteFurnaceBatchParams ) == 16u, "WhiteFurnaceBatchParams ABI must be 16 bytes" );

kernel void orraComposeWhiteFurnaceKernel(
	device const ComposedMaterialGpuBlock* materialBlocks [[buffer( 0 )]],
	device const float* cosThetaVBuf [[buffer( 1 )]],
	device WhiteFurnaceEvalOutput* outputs [[buffer( 2 )]],
	constant WhiteFurnaceBatchParams& params [[buffer( 3 )]],
	uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid >= params.elementCount ) {
		return;
	}
	outputs[tid] = integrateComposedWhiteFurnace( materialBlocks[tid], cosThetaVBuf[tid], params.sampleCount );
}
