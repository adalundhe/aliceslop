#include <metal_stdlib>
#ifndef ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_GRANULAR_AND_TERRAMECHANICS_ENGINE_H_INCLUDED
#include "GranularAndTerramechanicsEngine.h"
#endif

using namespace metal;
using namespace engine::physics::frontier;

// ============================================================================
// OrraMetal Frontier Physics — Granular Continuum & Terramechanics Kernels
// Metal 3.1 Compute Shaders (Exact CPU <-> GPU Parity via fp contract off)
// ============================================================================

// Pass 1: Compute 8-neighbor conservative Mohr-Coulomb / Drucker-Prager outflow fluxes.
kernel void granularComputeAvalancheFluxes( const device GranularCellGpu* cells [[buffer( 0 )]],
											device GranularFlux8Gpu* outFluxes [[buffer( 1 )]],
											constant GranularSimUniforms& u [[buffer( 2 )]],
											uint2 tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid.x >= u.dimX || tid.y >= u.dimY ) {
		return;
	}
	const uint32_t idx = granular_detail::grnCellIndex( tid.x, tid.y, u.dimX );
	outFluxes[idx] = evalGranularAvalancheFluxCell( tid.x, tid.y, cells, u );
}

// Pass 2: Apply conservative outflow & neighbor-inflow flux divergence to granular cells.
kernel void granularApplyAvalancheFluxes( const device GranularCellGpu* inCells [[buffer( 0 )]],
										  const device GranularFlux8Gpu* fluxes [[buffer( 1 )]],
										  device GranularCellGpu* outCells [[buffer( 2 )]],
										  constant GranularSimUniforms& u [[buffer( 3 )]],
										  uint2 tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid.x >= u.dimX || tid.y >= u.dimY ) {
		return;
	}
	const uint32_t idx = granular_detail::grnCellIndex( tid.x, tid.y, u.dimX );
	outCells[idx] = evalGranularApplyFluxCell( tid.x, tid.y, inCells, fluxes, u );
}

// Pass 3: Apply persistent Bekker-Wong wheel/boot ruts, bulldozer pile-up, excavation & deposits.
kernel void granularApplyRutAndStampDeposition( const device GranularCellGpu* inCells [[buffer( 0 )]],
												device GranularCellGpu* outCells [[buffer( 1 )]],
												const device GranularToolStampGpu* stamps [[buffer( 2 )]],
												constant GranularSimUniforms& u [[buffer( 3 )]],
												uint2 tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid.x >= u.dimX || tid.y >= u.dimY ) {
		return;
	}
	const uint32_t idx = granular_detail::grnCellIndex( tid.x, tid.y, u.dimX );
	outCells[idx] = evalGranularApplyStampsCell( tid.x, tid.y, inCells, stamps, u );
}
