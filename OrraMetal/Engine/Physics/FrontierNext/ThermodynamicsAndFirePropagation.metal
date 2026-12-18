#include <metal_stdlib>
#ifndef ORRA_ENGINE_PHYSICS_FRONTIERNEXT_THERMODYNAMICS_AND_FIRE_PROPAGATION_H_INCLUDED
#include "ThermodynamicsAndFirePropagation.h"
#endif

using namespace metal;
using namespace engine::physics::frontier;
using namespace engine::physics::frontier::thermo_detail;

// ============================================================================
// OrraMetal Physics Wave C2 — 3D Thermodynamics & Fire Propagation
// Metal 3.1 Compute Kernels (Exact CPU <-> GPU Parity < 1e-4)
// ============================================================================

kernel void thermoStepGridKernel( const device ThermoVoxelCell* srcCells [[buffer( 0 )]],
								  device ThermoVoxelCell* dstCells [[buffer( 1 )]],
								  constant ThermoGridParams& params [[buffer( 2 )]],
								  uint3 tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid.x >= params.dimX || tid.y >= params.dimY || tid.z >= params.dimZ ) {
		return;
	}
	const uint32_t idx = thermoCellIndex( tid.x, tid.y, tid.z, params.dimX, params.dimY );
	dstCells[idx] = thermoStepVoxel( srcCells, tid.x, tid.y, tid.z, params );
}
