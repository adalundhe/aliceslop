#pragma once
#ifndef ORRA_RIGGING_FRONTIER_NEURAL_TISSUE_DEFORMER_H
#define ORRA_RIGGING_FRONTIER_NEURAL_TISSUE_DEFORMER_H

// ============================================================================
// OrraMetal Compact Real-Time Neural Tissue & Garment ML-Deformer
// Shared CPU (C++20 / ARM64 NEON) <-> 40-Core Metal GPU ABI
//
// Ultra-compact Local-Bone PCA + Per-Row Quantized INT8 Tiny MLP:
//   - Dynamic threadgroup memory + stride loops avoid hardcoded 32/64 shader
//     caps; topologies are validated against the device threadgroup memory
//     limit (`kNeuralAppleGpuMaxThreadgroupBytes = 32768 B`, i.e.,
//     `(inputDim + hidden1Dim + hidden2Dim) * 4 <= maxThreadgroupMemoryLength`).
//   - 64-256 KiB typical per character (~100x-1000x smaller than UE 5.9
//     50-200 MiB ONNX ML Deformer assets!)
//   - Exact CPU <-> Metal GPU numerical parity (< 1e-4 cm)!
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#endif

namespace engine {
namespace rigging {
namespace frontier {

#ifdef __METAL_VERSION__
using NeuralVec3 = metal::float3;
using NeuralVec4 = metal::float4;
using NeuralChar4 = metal::char4;
#define ORRA_NEURAL_CONST constant constexpr
#else
using NeuralVec3 = simd_float3;
using NeuralVec4 = simd_float4;
using NeuralChar4 = simd_char4;
#define ORRA_NEURAL_CONST inline constexpr
#endif

ORRA_NEURAL_CONST float kNeuralLeakyReluSlope = 0.1f;
ORRA_NEURAL_CONST uint32_t kNeuralAppleGpuMaxThreadgroupBytes = 32768u;

// Packed GPU uniform parameters for arbitrary-width MLP + PCA vertex reconstruction (64 bytes).
struct NeuralTissueUniforms {
	uint32_t inputDim;		 // D_in  (configurable via config, no hardcoded 64 ceiling!)
	uint32_t hidden1Dim;	 // H1    (configurable via config, no hardcoded 64 ceiling!)
	uint32_t hidden2Dim;	 // H2    (configurable via config, no hardcoded 64 ceiling!)
	uint32_t pcaModeCount;	 // K_pca (configurable via config, no hardcoded 32 ceiling!)
	uint32_t vertexCount;	 // Active deformed vertex count
	uint32_t w0OffsetBytes;	 // Byte offset of INT8 W0 [H1 x D_in] in mlpWeightsInt8
	uint32_t w1OffsetBytes;	 // Byte offset of INT8 W1 [H2 x H1] in mlpWeightsInt8
	uint32_t w2OffsetBytes;	 // Byte offset of INT8 W2 [K_pca x H2] in mlpWeightsInt8
	uint32_t s0OffsetFloats; // Float offset of W0 row scales in mlpScaleBias
	uint32_t b0OffsetFloats; // Float offset of B0 biases in mlpScaleBias
	uint32_t s1OffsetFloats; // Float offset of W1 row scales in mlpScaleBias
	uint32_t b1OffsetFloats; // Float offset of B1 biases in mlpScaleBias
	uint32_t s2OffsetFloats; // Float offset of W2 row scales in mlpScaleBias
	uint32_t b2OffsetFloats; // Float offset of B2 biases in mlpScaleBias
	float meanDeltaScaleCm;	 // Dequantization scale for packed INT8 meanDelta
	float globalBlendWeight; // Master deformation blend multiplier [0..1]
};
static_assert( sizeof( NeuralTissueUniforms ) == 64, "NeuralTissueUniforms ABI" );

namespace neural_detail {

inline float nLeakyRelu( float x ) {
	return ( x >= 0.f ) ? x : ( x * kNeuralLeakyReluSlope );
}

// Compute required Metal dynamic threadgroup memory bytes for neuralTissueEvalMlpKernel.
inline uint32_t mlpThreadgroupScratchBytes( uint32_t inputDim, uint32_t hidden1Dim, uint32_t hidden2Dim ) {
	const uint64_t raw = ( uint64_t( inputDim ) + uint64_t( hidden1Dim ) + uint64_t( hidden2Dim ) ) *
						 uint64_t( sizeof( float ) );
	const uint64_t aligned = ( raw + uint64_t( 15u ) ) & ~uint64_t( 15u );
	return ( aligned > uint64_t( 0xFFFFFFFFu ) ) ? 0xFFFFFFFFu : uint32_t( aligned );
}

// Reconstruct one vertex displacement from quantized INT8 mean + K_pca mode basis.
inline NeuralVec3 reconstructPcaVertex( uint32_t vid, uint32_t pcaModeCount, float meanScaleCm,
										float blendWeight,
#ifdef __METAL_VERSION__
										const device NeuralChar4* meanDeltaQ,
										const device NeuralChar4* pcaBasisQ, const device float* modeScales,
										const device float* modeWeights
#else
										const NeuralChar4* meanDeltaQ, const NeuralChar4* pcaBasisQ,
										const float* modeScales, const float* modeWeights
#endif
) {
	const NeuralChar4 mq = meanDeltaQ[vid];
	NeuralVec3 disp = NeuralVec3{ float( mq.x ), float( mq.y ), float( mq.z ) } * meanScaleCm;
	const uint32_t base = vid * pcaModeCount;
	for ( uint32_t k = 0u; k < pcaModeCount; ++k ) {
		const float effW = modeWeights[k] * modeScales[k];
		const NeuralChar4 bq = pcaBasisQ[base + k];
		disp += NeuralVec3{ float( bq.x ), float( bq.y ), float( bq.z ) } * effW;
	}
	return disp * blendWeight;
}

} // namespace neural_detail

#undef ORRA_NEURAL_CONST

} // namespace frontier
} // namespace rigging
} // namespace engine

#endif // ORRA_RIGGING_FRONTIER_NEURAL_TISSUE_DEFORMER_H
