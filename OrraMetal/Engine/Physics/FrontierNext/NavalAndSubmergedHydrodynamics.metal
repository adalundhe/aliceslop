#include <metal_stdlib>
#ifndef ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_NAVAL_AND_SUBMERGED_HYDRODYNAMICS_H_INCLUDED
#include "NavalAndSubmergedHydrodynamics.h"
#endif

using namespace metal;
using namespace engine::physics::frontier;

// ============================================================================
// OrraMetal Frontier Physics — Naval & Submerged Hydrodynamics Compute Kernels
// Metal 3.1 Shaders (Exact CPU <-> GPU Parity via fp contract off)
// ============================================================================

// Kernel 1: Per-panel submerged Archimedes buoyancy, viscous/form drag & Savitsky planing.
kernel void navalEvaluateHullPanels( const device HullPanelGpu* panels [[buffer( 0 )]],
									 device HullPanelForceOutGpu* outForces [[buffer( 1 )]],
									 constant NavalVesselEvalUniforms& u [[buffer( 2 )]],
									 uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid >= u.panelCount ) {
		return;
	}
	outForces[tid] = evalHullPanelHydrodynamics( panels[tid], u );
}

// Kernel 2: Dispersive stationary-phase Kelvin V-wake wave-injection grid (19.47 deg cusp).
kernel void navalInjectKelvinWake( const device KelvinWakeSourceGpu* sources [[buffer( 0 )]],
								   device KelvinWakeCellGpu* outWakeGrid [[buffer( 1 )]],
								   constant KelvinWakeGridUniforms& u [[buffer( 2 )]],
								   uint2 tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid.x >= u.dimX || tid.y >= u.dimY ) {
		return;
	}
	const uint32_t idx = tid.y * u.dimX + tid.x;
	outWakeGrid[idx] = evalKelvinWakeCell( tid.x, tid.y, sources, u );
}
