#include <metal_stdlib>
#ifndef ORRA_ENGINE_PHYSICS_FRONTIERNEXT_UNIFIED_MULTIPHYSICS_COUPLER_AND_TRIBOLOGY_H
#include "UnifiedMultiphysicsCouplerAndTribology.h"
#endif

using namespace metal;
using namespace engine::physics::frontier;

// ============================================================================
// OrraMetal Unified Multiphysics Coupler & 6-DOF Contact Tribology
// Apple Silicon Metal 3.1 Compute Kernels
//
// Compiles cleanly under: -std=metal3.1 -Wall -Werror
// Exact CPU <-> Metal 3.1 parity via _Pragma("clang fp contract(off)") and
// single-source-of-truth evaluators in UnifiedMultiphysicsCouplerAndTribology.h.
// ============================================================================

// ----------------------------------------------------------------------------
// Kernel 0: Batch 6-DOF Contact Tribology (Hertz, Stribeck, Capillary, Thermal)
// ----------------------------------------------------------------------------
kernel void tribologyEvaluateBatchKernel( device const TribologyContactInputGpu* inputs [[buffer( 0 )]],
										  device TribologyContactOutputGpu* outputs [[buffer( 1 )]],
										  constant TribologyParamsGpu& params [[buffer( 2 )]],
										  uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid >= params.contactCount ) {
		return;
	}
	outputs[tid] = tribologyEvaluateContact( inputs[tid], params );
}

// ----------------------------------------------------------------------------
// Kernel 1: Batch 3x3 Schur-Complement Effective Compliance & Impulse Solver
// ----------------------------------------------------------------------------
kernel void schurEvaluatePairBatchKernel( device const SchurPairInputGpu* inputs [[buffer( 0 )]],
										  device SchurPairOutputGpu* outputs [[buffer( 1 )]],
										  constant uint32_t& pairCount [[buffer( 2 )]],
										  uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid >= pairCount ) {
		return;
	}
	outputs[tid] = schurEvaluatePair3x3( inputs[tid] );
}
