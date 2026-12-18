#include <metal_stdlib>
#ifndef ORRA_RIGGING_FRONTIER_NEURAL_TISSUE_DEFORMER_H
#include "NeuralTissueDeformer.h"
#endif

using namespace metal;
using namespace engine::rigging::frontier;
using namespace engine::rigging::frontier::neural_detail;

// ============================================================================
// 40-Core Metal Compute Kernels for Compact INT8 Neural Tissue ML-Deformer
//
// Kernel 1 (neuralTissueEvalMlpKernel):
//   Uses dynamic Metal threadgroup memory + stride loops up to the device
//   maxThreadgroupMemoryLength (`(inputDim + hidden1Dim + hidden2Dim) * 4`,
//   validated against 32 KiB Apple GPU limit at fit/load time).
//
// Kernel 2 (neuralTissueReconstructKernel):
//   40-core vertex-parallel PCA mode reconstruction from compact INT8 char4
//   basis directly into output displacement buffer!
// ============================================================================

kernel void neuralTissueEvalMlpKernel(
	const device float* poseFeatures [[buffer( 0 )]], const device int8_t* mlpWeightsInt8 [[buffer( 1 )]],
	const device float* mlpScaleBias [[buffer( 2 )]], device float* outModeWeights [[buffer( 3 )]],
	constant NeuralTissueUniforms& u [[buffer( 4 )]], threadgroup float* tgScratch [[threadgroup( 0 )]],
	uint tid [[thread_index_in_threadgroup]], uint tgSize [[threads_per_threadgroup]] ) {
	threadgroup float* tgIn = tgScratch;
	threadgroup float* tgH1 = tgIn + u.inputDim;
	threadgroup float* tgH2 = tgH1 + u.hidden1Dim;

	for ( uint i = tid; i < u.inputDim; i += tgSize )
		tgIn[i] = poseFeatures[i];
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Layer 0: D_in -> H1 (LeakyReLU)
	for ( uint o = tid; o < u.hidden1Dim; o += tgSize ) {
		const device int8_t* wRow = mlpWeightsInt8 + u.w0OffsetBytes + o * u.inputDim;
		float acc = 0.f;
		for ( uint i = 0u; i < u.inputDim; ++i )
			acc += float( wRow[i] ) * tgIn[i];
		const float z = mlpScaleBias[u.b0OffsetFloats + o] + acc * mlpScaleBias[u.s0OffsetFloats + o];
		tgH1[o] = nLeakyRelu( z );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Layer 1: H1 -> H2 (LeakyReLU)
	for ( uint o = tid; o < u.hidden2Dim; o += tgSize ) {
		const device int8_t* wRow = mlpWeightsInt8 + u.w1OffsetBytes + o * u.hidden1Dim;
		float acc = 0.f;
		for ( uint i = 0u; i < u.hidden1Dim; ++i )
			acc += float( wRow[i] ) * tgH1[i];
		const float z = mlpScaleBias[u.b1OffsetFloats + o] + acc * mlpScaleBias[u.s1OffsetFloats + o];
		tgH2[o] = nLeakyRelu( z );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Layer 2: H2 -> K_pca (Linear PCA mode weights)
	for ( uint o = tid; o < u.pcaModeCount; o += tgSize ) {
		const device int8_t* wRow = mlpWeightsInt8 + u.w2OffsetBytes + o * u.hidden2Dim;
		float acc = 0.f;
		for ( uint i = 0u; i < u.hidden2Dim; ++i )
			acc += float( wRow[i] ) * tgH2[i];
		outModeWeights[o] = mlpScaleBias[u.b2OffsetFloats + o] + acc * mlpScaleBias[u.s2OffsetFloats + o];
	}
}

kernel void neuralTissueReconstructKernel( const device NeuralChar4* meanDeltaQ [[buffer( 0 )]],
										   const device NeuralChar4* pcaBasisQ [[buffer( 1 )]],
										   const device float* modeScales [[buffer( 2 )]],
										   const device float* modeWeights [[buffer( 3 )]],
										   device float4* outDisplacements [[buffer( 4 )]],
										   constant NeuralTissueUniforms& u [[buffer( 5 )]],
										   uint vid [[thread_position_in_grid]] ) {
	if ( vid >= u.vertexCount )
		return;

	const float3 disp = reconstructPcaVertex( vid, u.pcaModeCount, u.meanDeltaScaleCm, u.globalBlendWeight,
											  meanDeltaQ, pcaBasisQ, modeScales, modeWeights );
	outDisplacements[vid] = float4( disp, 0.f );
}
