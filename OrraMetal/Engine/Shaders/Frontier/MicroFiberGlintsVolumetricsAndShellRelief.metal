// ============================================================================
// OrraShader Wave 4B — MicroFiberGlintsVolumetricsAndShellRelief.metal
// Metal 3.1 Compute Kernels (Compiles with -std=metal3.1 -Wall -Werror):
//   1. evalYarnPlyMicroClothKernel             (1D) - Twisted Yarn/Ply + Wet Clumping BCSDF
//   2. evalMicroGlintVmfKernel                 (1D) - Chermain/Deliot Glints + vMF/LEAN AA
//   3. evalCorrelatedVolumeAndSpectralSssKernel(1D) - Davis-Mineev/Bitterli + 4-Band Spectral SSS
//   4. evalPrismaticShellReliefKernel          (1D) - Prismatic Shell Ray-March + Shadow + Silhouette Clip
// ============================================================================

#include <metal_stdlib>
#ifndef ORRA_SHADERS_FRONTIER_MICRO_FIBER_GLINTS_VOLUMETRICS_AND_SHELL_RELIEF_H
#include "MicroFiberGlintsVolumetricsAndShellRelief.h"
#endif

using namespace metal;
using namespace engine::shaders::frontier;

// ----------------------------------------------------------------------------
// Kernel 1: Twisted Yarn / Ply & Flyaway Micro-Fiber Cloth/Fur BCSDF
// ----------------------------------------------------------------------------
kernel void evalYarnPlyMicroClothKernel( const device YarnPlyClothEvalInput* inputs [[buffer( 0 )]],
										 device YarnPlyClothEvalOutput* outputs [[buffer( 1 )]],
										 constant YarnPlyClothUniforms& uniforms [[buffer( 2 )]],
										 uint gid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	const YarnPlyClothUniforms lU = uniforms;
	if ( gid >= lU.sampleCount ) {
		return;
	}
	const YarnPlyClothEvalInput lIn = inputs[gid];
	outputs[gid] = evalYarnPlyMicroCloth( lIn, lU );
}

// ----------------------------------------------------------------------------
// Kernel 2: Multi-Scale Analytic + Stochastic Micro-Glints & vMF/LEAN AA
// ----------------------------------------------------------------------------
kernel void evalMicroGlintVmfKernel( const device MicroGlintVmfEvalInput* inputs [[buffer( 0 )]],
									 device MicroGlintVmfEvalOutput* outputs [[buffer( 1 )]],
									 constant MicroGlintVmfUniforms& uniforms [[buffer( 2 )]],
									 uint gid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	const MicroGlintVmfUniforms lU = uniforms;
	if ( gid >= lU.sampleCount ) {
		return;
	}
	const MicroGlintVmfEvalInput lIn = inputs[gid];
	outputs[gid] = evalMicroGlintVmf( lIn, lU );
}

// ----------------------------------------------------------------------------
// Kernel 3: Correlated Non-Exponential Volumetrics & 4-Band Spectral SSS
// ----------------------------------------------------------------------------
kernel void evalCorrelatedVolumeAndSpectralSssKernel( const device CorrelatedVolSssEvalInput* inputs [[buffer( 0 )]],
													  device CorrelatedVolSssEvalOutput* outputs [[buffer( 1 )]],
													  constant CorrelatedVolSssUniforms& uniforms [[buffer( 2 )]],
													  uint gid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	const CorrelatedVolSssUniforms lU = uniforms;
	if ( gid >= lU.sampleCount ) {
		return;
	}
	const CorrelatedVolSssEvalInput lIn = inputs[gid];
	outputs[gid] = evalCorrelatedVolumeAndSpectralSss( lIn, lU );
}

// ----------------------------------------------------------------------------
// Kernel 4: Prismatic Shell-Space Ray-Marched Micro-Displacement & Silhouette
// ----------------------------------------------------------------------------
kernel void evalPrismaticShellReliefKernel( const device PrismaticShellReliefInput* inputs [[buffer( 0 )]],
											device PrismaticShellReliefOutput* outputs [[buffer( 1 )]],
											constant PrismaticShellReliefUniforms& uniforms [[buffer( 2 )]],
											uint gid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	const PrismaticShellReliefUniforms lU = uniforms;
	if ( gid >= lU.sampleCount ) {
		return;
	}
	const PrismaticShellReliefInput lIn = inputs[gid];
	outputs[gid] = evalPrismaticShellRelief( lIn, lU );
}
