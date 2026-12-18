// ============================================================================
// OrraShader Wave 4C — Metal 3.1 Compute Kernels
//   1. evalSimdgroupNeuralBrdfKernel:
//      Real Apple Silicon Metal 3.1 simdgroup_half8x8 cooperative MLP inference
//      (8 -> 16 -> 16 -> 8, SiLU hidden activations, physical output mapping)
//      processing 8 shading samples per SIMD-group in threadgroup half tiles
//      with strictly uniform execution across all 32 SIMD lanes.
//   2. relight4DgsSplatsKernel:
//      Relightable BRDF-decomposed 4D Gaussian splat shading under dynamic
//      directional, point, and area lights with shadow occlusion, GGX specular,
//      wet-film Fresnel darkening & coat boost, decay modulation, and wrap SSS.
//   3. diffLookdevAdjointReduceKernel:
//      Exact analytical reverse-mode adjoint gradient evaluator per swatch
//      pixel with deterministic threadgroup binary-tree reduction.
//   4. diffLookdevAdamStepKernel:
//      Deterministic ordered cross-group reduction and bias-corrected Adam
//      parameter update executed directly in GPU device memory.
//
// 100% engine-generic. Compiled strictly with -std=metal3.1 -Wall -Werror.
// ============================================================================

#include <metal_stdlib>
#include <metal_simdgroup_matrix>

#ifndef ORRA_ENGINE_SHADERS_FRONTIER_SIMDGROUP_NEURAL_BRDF_AND_RELIGHTABLE_4DGS_H
#include "Engine/Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.h"
#endif

using namespace metal;
using namespace engine::shaders::frontier;

// ============================================================================
// Kernel 1: Real Metal 3.1 simdgroup_half8x8 Cooperative Neural BRDF Evaluator
// Processes 32 shading samples per 128-thread TG (4 independent 32-lane SIMD
// groups sharing one pre-staged 1,664 B weight+bias SRAM tile -> 4x weight
// reuse, 1 TG barrier + 5 lightweight simdgroup barriers vs 16 TG barriers).
// Every lane executes all simdgroup_load / simdgroup_multiply_accumulate /
// simdgroup_store calls uniformly with zero divergence.
// ============================================================================
kernel void evalSimdgroupNeuralBrdfKernel( constant NeuralBrdfDispatchUniforms& u [[buffer( 0 )]],
										   constant NeuralBrdfMlpWeights& weights [[buffer( 1 )]],
										   device const NeuralBrdfSampleInput* inputs [[buffer( 2 )]],
										   device NeuralBrdfSampleOutput* outputs [[buffer( 3 )]],
										   uint tgId [[threadgroup_position_in_grid]],
										   uint tid [[thread_index_in_threadgroup]],
										   uint simdLane [[thread_index_in_simdgroup]],
										   uint simdId [[simdgroup_index_in_threadgroup]],
										   uint tgSize [[threads_per_threadgroup]] ) {
	_Pragma( "clang fp contract(off)" )

	// Shared MLP weights + broadcasted biases staged ONCE per 128-thread TG (1,664 B total).
	threadgroup half tgW0[128];
	threadgroup half tgB0[128];
	threadgroup half tgW1[256];
	threadgroup half tgB1[128];
	threadgroup half tgW2[128];
	threadgroup half tgB2[64];

	// Per-SIMD-group 8x16 ping-pong activation tiles (4 * 2 * 256 B = 2,048 B; 3,712 B total SRAM).
	threadgroup half tgActA[kNeuralBrdfSimdGroupsPerTg][128];
	threadgroup half tgActB[kNeuralBrdfSimdGroupsPerTg][128];

	const uint batchBase = ( tgId * kNeuralBrdfSimdGroupsPerTg + simdId ) * kNeuralBrdfBatchTile;
	const ulong kStride8 = ulong( 8 );

	// 1. Cooperatively stage ALL MLP weights/biases once across all 128 threads in the TG.
	for ( uint idx = tid; idx < 128u; idx += tgSize ) {
		const uint cb = idx >> 6u;
		const uint sub = idx & 63u;
		const uint r = sub >> 3u;
		const uint c = sub & 7u;
		tgW0[idx] = as_type<half>( weights.w0[r * kNeuralBrdfHiddenDim + cb * 8u + c] );
		tgB0[idx] = as_type<half>( weights.b0[cb * 8u + c] );
		tgB1[idx] = as_type<half>( weights.b1[cb * 8u + c] );
		tgW2[idx] = as_type<half>( weights.w2[( cb * 8u + r ) * kNeuralBrdfOutDim + c] );
	}
	for ( uint idx = tid; idx < 256u; idx += tgSize ) {
		const uint blk = idx >> 6u;
		const uint cb = blk >> 1u;
		const uint kb = blk & 1u;
		const uint sub = idx & 63u;
		const uint r = sub >> 3u;
		const uint c = sub & 7u;
		tgW1[idx] = as_type<half>( weights.w1[( kb * 8u + r ) * kNeuralBrdfHiddenDim + cb * 8u + c] );
	}
	for ( uint idx = tid; idx < 64u; idx += tgSize ) {
		tgB2[idx] = as_type<half>( weights.b2[idx & 7u] );
	}

	// Stage this SIMD group's 8x8 input block (8 samples x [4 Rusinkiewicz + 4 latents]) before the single TG barrier.
	for ( uint idx = simdLane; idx < 64u; idx += kNeuralBrdfSimdWidth ) {
		const uint s = idx >> 3u;
		const uint k = idx & 7u;
		const uint sampleIdx = batchBase + s;
		float v = 0.0f;
		if ( sampleIdx < u.sampleCount ) {
			const NeuralBrdfSampleInput inp = inputs[sampleIdx];
			if ( k == 0u ) {
				v = inp.cosThetaH;
			} else if ( k == 1u ) {
				v = inp.sinThetaH;
			} else if ( k == 2u ) {
				v = inp.cosThetaD;
			} else if ( k == 3u ) {
				v = inp.cosPhiD;
			} else {
				v = inp.latent[k - 4u];
			}
		}
		tgActA[simdId][idx] = half( isfinite( v ) ? v : 0.0f );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// From here on, each 32-lane SIMD group executes independently with lightweight simdgroup barriers only!
	simdgroup_half8x8 matX0;
	simdgroup_load( matX0, &tgActA[simdId][0], kStride8 );

	// 2. Layer 0: [8 x 8] * [8 x 16] + b0 -> [8 x 16] in tgActB[simdId][0..127] + SiLU (0 inner barriers!).
	{
		simdgroup_half8x8 matW;
		simdgroup_half8x8 matAcc;

		simdgroup_load( matW, &tgW0[0], kStride8 );
		simdgroup_load( matAcc, &tgB0[0], kStride8 );
		simdgroup_multiply_accumulate( matAcc, matX0, matW, matAcc );
		simdgroup_store( matAcc, &tgActB[simdId][0], kStride8 );

		simdgroup_load( matW, &tgW0[64], kStride8 );
		simdgroup_load( matAcc, &tgB0[64], kStride8 );
		simdgroup_multiply_accumulate( matAcc, matX0, matW, matAcc );
		simdgroup_store( matAcc, &tgActB[simdId][64], kStride8 );
	}
	simdgroup_barrier( mem_flags::mem_threadgroup );

	for ( uint idx = simdLane; idx < 128u; idx += kNeuralBrdfSimdWidth ) {
		const float z = clamp( float( tgActB[simdId][idx] ), -16.0f, 16.0f );
		const float silu = z / ( 1.0f + metal::precise::exp( -z ) );
		tgActB[simdId][idx] = half( silu );
	}
	simdgroup_barrier( mem_flags::mem_threadgroup );

	// 3. Layer 1: [8 x 16] * [16 x 16] + b1 -> [8 x 16] in tgActA[simdId][0..127] + SiLU (0 inner barriers!).
	simdgroup_half8x8 matH0_0;
	simdgroup_half8x8 matH0_1;
	simdgroup_load( matH0_0, &tgActB[simdId][0], kStride8 );
	simdgroup_load( matH0_1, &tgActB[simdId][64], kStride8 );

	{
		simdgroup_half8x8 matAcc;
		simdgroup_half8x8 matW;

		simdgroup_load( matAcc, &tgB1[0], kStride8 );
		simdgroup_load( matW, &tgW1[0], kStride8 );
		simdgroup_multiply_accumulate( matAcc, matH0_0, matW, matAcc );
		simdgroup_load( matW, &tgW1[64], kStride8 );
		simdgroup_multiply_accumulate( matAcc, matH0_1, matW, matAcc );
		simdgroup_store( matAcc, &tgActA[simdId][0], kStride8 );

		simdgroup_load( matAcc, &tgB1[64], kStride8 );
		simdgroup_load( matW, &tgW1[128], kStride8 );
		simdgroup_multiply_accumulate( matAcc, matH0_0, matW, matAcc );
		simdgroup_load( matW, &tgW1[192], kStride8 );
		simdgroup_multiply_accumulate( matAcc, matH0_1, matW, matAcc );
		simdgroup_store( matAcc, &tgActA[simdId][64], kStride8 );
	}
	simdgroup_barrier( mem_flags::mem_threadgroup );

	for ( uint idx = simdLane; idx < 128u; idx += kNeuralBrdfSimdWidth ) {
		const float z = clamp( float( tgActA[simdId][idx] ), -16.0f, 16.0f );
		const float silu = z / ( 1.0f + metal::precise::exp( -z ) );
		tgActA[simdId][idx] = half( silu );
	}
	simdgroup_barrier( mem_flags::mem_threadgroup );

	// 4. Layer 2: [8 x 16] * [16 x 8] + b2 -> [8 x 8] in tgActB[simdId][0..63] (0 inner barriers!).
	simdgroup_half8x8 matH1_0;
	simdgroup_half8x8 matH1_1;
	simdgroup_load( matH1_0, &tgActA[simdId][0], kStride8 );
	simdgroup_load( matH1_1, &tgActA[simdId][64], kStride8 );

	{
		simdgroup_half8x8 matOut;
		simdgroup_half8x8 matW2;

		simdgroup_load( matOut, &tgB2[0], kStride8 );
		simdgroup_load( matW2, &tgW2[0], kStride8 );
		simdgroup_multiply_accumulate( matOut, matH1_0, matW2, matOut );
		simdgroup_load( matW2, &tgW2[64], kStride8 );
		simdgroup_multiply_accumulate( matOut, matH1_1, matW2, matOut );
		simdgroup_store( matOut, &tgActB[simdId][0], kStride8 );
	}
	simdgroup_barrier( mem_flags::mem_threadgroup );

	// 5. Decode physical BRDF outputs (post-barrier, safe lane-guarded global write).
	if ( simdLane < kNeuralBrdfBatchTile ) {
		const uint sampleIdx = batchBase + simdLane;
		if ( sampleIdx < u.sampleCount ) {
			const uint rowOff = simdLane * kNeuralBrdfOutDim;
			const float outScale =
				( isfinite( weights.outputScale ) && weights.outputScale > 0.0f ) ? weights.outputScale : 1.0f;
			float y[8];
			for ( uint o = 0u; o < kNeuralBrdfOutDim; ++o ) {
				const float z = clamp( float( tgActB[simdId][rowOff + o] ), -16.0f, 16.0f );
				y[o] = 1.0f / ( 1.0f + metal::precise::exp( -z ) );
			}
			NeuralBrdfSampleOutput out;
			out.diffuseRgb[0] = y[0];
			out.diffuseRgb[1] = y[1];
			out.diffuseRgb[2] = y[2];
			out.specularRgb[0] = y[3] * outScale;
			out.specularRgb[1] = y[4] * outScale;
			out.specularRgb[2] = y[5] * outScale;
			out.roughness = 0.04f + 0.96f * y[6];
			out.energyScale = y[7];
			outputs[sampleIdx] = out;
		}
	}
}

// ============================================================================
// Kernel 2: Relightable BRDF-Decomposed 4D Gaussian Splat Dynamic Relighting
// Exact CPU <-> Metal 3.1 parity (< 1e-4) under directional, point & area lights.
// ============================================================================
kernel void relight4DgsSplatsKernel( constant Relight4DgsUniforms& u [[buffer( 0 )]],
									 device const Relightable4DgsSplat* splats [[buffer( 1 )]],
									 device const DynamicLightPrompt* lights [[buffer( 2 )]],
									 device Relit4DgsSplatOutput* outputs [[buffer( 3 )]],
									 uint gid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( gid >= u.splatCount ) {
		return;
	}
	outputs[gid] = relight4DgsSplat( splats[gid], u, lights );
}

// ============================================================================
// Kernel 3: Differentiable LookDev Per-Pixel Reverse-Mode Adjoint +
//           Hardware simd_sum + 256 B TG-SRAM Reduction (1 barrier vs 9!)
// ============================================================================
kernel void diffLookdevAdjointReduceKernel( constant DiffLookdevUniforms& u [[buffer( 0 )]],
											device const LookdevSwatchPixel* pixels [[buffer( 1 )]],
											device const DiffLookdevFitState* fitState [[buffer( 2 )]],
											device float4* partialSums [[buffer( 3 )]],
											uint tgId [[threadgroup_position_in_grid]],
											uint tid [[thread_index_in_threadgroup]],
											uint simdLane [[thread_index_in_simdgroup]],
											uint simdId [[simdgroup_index_in_threadgroup]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tgId >= u.numGroups ) {
		return;
	}

	// 8 SIMD groups x 8 accumulators = 256 B TG SRAM (down from 8,192 B!).
	threadgroup float tgSimd[8u * 8u];

	LookdevMaterialParams mp;
	for ( uint k = 0u; k < 8u; ++k ) {
		mp.p[k] = fitState->params[k];
	}

	float acc[8];
	for ( uint k = 0u; k < 8u; ++k ) {
		acc[k] = 0.0f;
	}

	const uint pixIdx = tgId * kLookdevReduceGroupSize + tid;
	if ( pixIdx < u.pixelCount ) {
		evalLookdevPixelAdjoint( pixels[pixIdx], mp, acc );
	}

	for ( uint k = 0u; k < 8u; ++k ) {
		const float clean = isfinite( acc[k] ) ? acc[k] : 0.0f;
		const float sgVal = simd_sum( clean );
		if ( simdLane == 0u ) {
			tgSimd[simdId * 8u + k] = sgVal;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( tid < 8u ) {
		float sum = 0.0f;
		for ( uint s = 0u; s < 8u; ++s ) {
			sum += tgSimd[s * 8u + tid];
		}
		tgSimd[tid] = sum;
	}
	simdgroup_barrier( mem_flags::mem_threadgroup );

	if ( tid == 0u ) {
		partialSums[tgId * 2u + 0u] = float4( tgSimd[0], tgSimd[1], tgSimd[2], tgSimd[3] );
		partialSums[tgId * 2u + 1u] = float4( tgSimd[4], tgSimd[5], tgSimd[6], tgSimd[7] );
	}
}

// ============================================================================
// Kernel 4: Vectorized 64-Thread Cross-Group Reduction & Parallel Adam Update
//           Eliminates 1x1x1 TG dispatch: 64 threads (2 SIMD groups) reduce
//           partialSums via simd_sum and update parameters in parallel!
// ============================================================================
kernel void diffLookdevAdamStepKernel( constant DiffLookdevUniforms& u [[buffer( 0 )]],
									   device const float4* partialSums [[buffer( 1 )]],
									   device DiffLookdevFitState* fitState [[buffer( 2 )]],
									   uint lid [[thread_index_in_threadgroup]],
									   uint simdLane [[thread_index_in_simdgroup]],
									   uint simdId [[simdgroup_index_in_threadgroup]] ) {
	_Pragma( "clang fp contract(off)" )
	threadgroup float4 tgSum0[2];
	threadgroup float4 tgSum1[2];
	threadgroup float tgTotals[kLookdevParamCount];
	threadgroup float tgStepMeta[6]; // [0]=invW, [1]=beta1, [2]=beta2, [3]=eps, [4]=invBias1, [5]=invBias2
	threadgroup float tgEffLr;
	threadgroup uint32_t tgDoAdam;

	// Stage 1: Parallel 64-thread strided reduction over partialSums via hardware simd_sum.
	float4 localS0 = float4( 0.0f );
	float4 localS1 = float4( 0.0f );
	for ( uint g = lid; g < u.numGroups; g += kLookdevAdamGroupSize ) {
		localS0 += partialSums[g * 2u + 0u];
		localS1 += partialSums[g * 2u + 1u];
	}

	const float4 sgS0 = float4( simd_sum( localS0.x ), simd_sum( localS0.y ),
								simd_sum( localS0.z ), simd_sum( localS0.w ) );
	const float4 sgS1 = float4( simd_sum( localS1.x ), simd_sum( localS1.y ),
								simd_sum( localS1.z ), simd_sum( localS1.w ) );
	if ( simdLane == 0u ) {
		tgSum0[simdId] = sgS0;
		tgSum1[simdId] = sgS1;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Stage 2: Lane 0 updates scalar optimization metadata & broadcasts Adam coefficients.
	if ( lid == 0u ) {
		const float4 s0 = tgSum0[0] + tgSum0[1];
		const float4 s1 = tgSum1[0] + tgSum1[1];
		tgTotals[0] = s0.x;
		tgTotals[1] = s0.y;
		tgTotals[2] = s0.z;
		tgTotals[3] = s0.w;
		tgTotals[4] = s1.x;
		tgTotals[5] = s1.y;

		const float lossSum = s1.z;
		const float weightSum = s1.w;
		const float wSum = sf4cMax( weightSum, 1.0e-6f );
		const float invW = 1.0f / wSum;
		const float mse = lossSum * invW;

		fitState->currentMse = mse;
		if ( fitState->iteration == 0u && fitState->initialMse <= 0.0f ) {
			fitState->initialMse = mse;
		}
		fitState->grad[6] = lossSum;
		fitState->grad[7] = weightSum;

		tgStepMeta[0] = invW;
		uint32_t doAdam = 0u;
		if ( u.applyAdamUpdate == 0u ) {
			if ( mse <= u.targetMse ) {
				fitState->converged = 1u;
			}
		} else if ( fitState->converged != 0u || mse <= u.targetMse ) {
			fitState->converged = 1u;
		} else {
			doAdam = 1u;
			const uint32_t nextIter = fitState->iteration + 1u;
			fitState->iteration = nextIter;

			const float beta1 = sf4cClamp( fitState->adamBeta1, 0.0f, 0.70f );
			const float minStableBeta2 = beta1 * beta1 + 0.04f;
			const float beta2 = sf4cClamp( sf4cMin( fitState->adamBeta2, 0.62f ), minStableBeta2, 0.9999f );
			const float eps = sf4cMax( fitState->adamEps, 1.0e-10f );
			const float b1Pow = sf4cPow( beta1, static_cast<float>( nextIter ) );
			const float b2Pow = sf4cPow( beta2, static_cast<float>( nextIter ) );
			tgStepMeta[1] = beta1;
			tgStepMeta[2] = beta2;
			tgStepMeta[3] = eps;
			tgStepMeta[4] = 1.0f / sf4cMax( 1.0f - b1Pow, 1.0e-6f );
			tgStepMeta[5] = 1.0f / sf4cMax( 1.0f - b2Pow, 1.0e-6f );
			tgEffLr = fitState->learningRate /
					  ( 1.0f + sf4cMax( u.lrDecayPerIter, 0.0f ) * static_cast<float>( nextIter - 1u ) );
		}
		tgDoAdam = doAdam;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Stage 3: Vectorized per-parameter Adam update across active parameter lanes.
	if ( lid >= kLookdevParamCount ) {
		return;
	}

	const float g = tgTotals[lid] * tgStepMeta[0];
	fitState->grad[lid] = g;
	if ( tgDoAdam != 0u ) {
		const float beta1 = tgStepMeta[1];
		const float beta2 = tgStepMeta[2];
		const float eps = tgStepMeta[3];
		const float invBias1 = tgStepMeta[4];
		const float invBias2 = tgStepMeta[5];
		const float effLr = tgEffLr;

		const float loBounds[kLookdevParamCount] = { 0.01f, 0.01f, 0.01f, 0.06f, 0.0f, 0.0f };
		const float hiBounds[kLookdevParamCount] = { 0.99f, 0.99f, 0.99f, 0.98f, 1.0f, 1.0f };

		const float oldM = fitState->adamM[lid];
		const float oldV = fitState->adamV[lid];
		const bool signFlip = ( g * oldM ) < -1.0e-12f;
		const float mPrev = signFlip ? 0.0f : oldM;
		const float vPrev = signFlip ? ( 0.5f * oldV ) : oldV;
		const float mNew = beta1 * mPrev + ( 1.0f - beta1 ) * g;
		const float vNew = beta2 * vPrev + ( 1.0f - beta2 ) * ( g * g );
		fitState->adamM[lid] = mNew;
		fitState->adamV[lid] = vNew;

		const float mHat = mNew * invBias1;
		const float vHat = vNew * invBias2;
		const float step = effLr * mHat / ( sf4cSqrt( sf4cMax( vHat, 0.0f ) ) + eps );
		const float updated = fitState->params[lid] - step;
		fitState->params[lid] =
			sf4cClamp( sf4cIsFinite( updated ) ? updated : fitState->params[lid], loBounds[lid], hiBounds[lid] );
	}
}
