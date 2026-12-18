// ============================================================================
// OrraShaderIR.metal — Metal 3.1 GPU Execution, Analytical Derivative /
// Toksvig-LEAN Anti-Aliasing, and Reverse-Mode Autodiff Adjoint Kernels
//
// Compiles cleanly under: xcrun metal -std=metal3.1 -Wall -Werror
// Exact CPU <-> Metal parity via _Pragma("clang fp contract(off)").
// ============================================================================

#ifndef ORRA_ENGINE_SHADERS_ORRA_SHADER_IR_H_INCLUDED
#include "OrraShaderIR.h"
#endif

using namespace metal;
using namespace engine::shaders;

// ----------------------------------------------------------------------------
// 1. Flat SSA Bytecode Stream GPU Evaluator (Exact CPU <-> Metal Parity)
// ----------------------------------------------------------------------------
kernel void orraIrEvaluateBytecodeKernel(
	device const IrPackedInstruction* instrs [[buffer( 0 )]],
	device const float4* inputStream [[buffer( 1 )]],
	device float4* outputStream [[buffer( 2 )]],
	constant IrEvalBatchHeader& hdr [[buffer( 3 )]],
	uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid >= hdr.elementCount ) {
		return;
	}
	float4 localInputs[kIrMaxInputs];
	const uint base = tid * kIrMaxInputs;
	for ( uint i = 0u; i < kIrMaxInputs; ++i ) {
		localInputs[i] = inputStream[base + i];
	}
	outputStream[tid] =
		irExecuteBytecodeStream( instrs, hdr.instructionCount, localInputs, kIrMaxInputs, hdr.outputReg );
}

// ----------------------------------------------------------------------------
// 2. Differentiable Multi-Layer BRDF Forward + Reverse-Mode Adjoint Kernel
//    Computes exact dL/d(baseColor, roughness, metallic, coatWeight,
//    sheenWeight, thinFilmNm, ior) + Toksvig roughness anti-aliasing on GPU.
// ----------------------------------------------------------------------------
kernel void orraIrEvaluateBrdfAdjointKernel(
	device const IrEvalVertexInput* geomBuf [[buffer( 0 )]],
	device const IrDifferentiableBrdfParams* paramBuf [[buffer( 1 )]],
	device const IrTargetSample* targetBuf [[buffer( 2 )]],
	device IrBrdfAdjointOutput* outBuf [[buffer( 3 )]],
	constant uint& elementCount [[buffer( 4 )]],
	uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid >= elementCount ) {
		return;
	}
	outBuf[tid] = irEvaluateBrdfForwardAndAdjoint( geomBuf[tid], paramBuf[tid], targetBuf[tid] );
}

// ----------------------------------------------------------------------------
// 3. Analytical Screen-Space Derivative & Toksvig / LEAN Variance Kernel
//    Evaluates exact finite-quad / analytical normal derivatives on compute.
// ----------------------------------------------------------------------------
kernel void orraIrEvaluateToksvigAnalyticKernel(
	device const float4* normalAndAlpha [[buffer( 0 )]], // xyz = normal, w = baseAlpha
	device const float4* dNdxAndScale [[buffer( 1 )]],   // xyz = dN/dx, w = toksvigScale
	device const float4* dNdyBuf [[buffer( 2 )]],        // xyz = dN/dy, w = unused
	device float4* outFiltered [[buffer( 3 )]],          // x = alphaAa, y = normalVarSq, z = baseAlpha, w = 1
	constant uint& elementCount [[buffer( 4 )]],
	uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid >= elementCount ) {
		return;
	}
	const float4 na = normalAndAlpha[tid];
	const float4 dx = dNdxAndScale[tid];
	const float4 dy = dNdyBuf[tid];
	const float varSq = irComputeToksvigVariance( dx.xyz, dy.xyz );
	const float alphaAa = irComputeToksvigAlphaRoughness( na.w, varSq, dx.w );
	outFiltered[tid] = float4( alphaAa, varSq, na.w, 1.0f );
}

// ----------------------------------------------------------------------------
// 4. Hardware Screen-Space Derivative Fragment Stage (dfdx/dfdy -> Toksvig)
// ----------------------------------------------------------------------------
struct OrraIrToksvigFragIn {
	float4 position [[position]];
	float3 worldNormal;
	float basePerceptualRoughness;
	float toksvigScale;
};

fragment float4 orraIrToksvigFragment( OrraIrToksvigFragIn in [[stage_in]] ) {
	_Pragma( "clang fp contract(off)" )
	const float3 n = shNormalize3( in.worldNormal );
	const float3 dNdx = dfdx( n );
	const float3 dNdy = dfdy( n );
	const float baseAlpha = irSquareRoughnessToAlpha( in.basePerceptualRoughness );
	const float varSq = irComputeToksvigVariance( dNdx, dNdy );
	const float alphaAa = irComputeToksvigAlphaRoughness( baseAlpha, varSq, in.toksvigScale );
	return float4( alphaAa, varSq, baseAlpha, 1.0f );
}
