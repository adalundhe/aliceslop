#include <metal_stdlib>
#ifndef ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_HYPERELASTIC_FEM_AND_DYNAMIC_SLICING_H
#include "HyperelasticFemAndDynamicSlicing.h"
#endif

using namespace metal;
using namespace engine::physics::frontier;
using namespace engine::physics::frontier::fem_detail;

// ============================================================================
// HyperelasticFemAndDynamicSlicing.metal — Metal 3.1 Compute Kernels
//
// Compiles cleanly under:
//   -std=metal3.1 -Wall -Werror
//
// Kernels:
//   1. femEvalTetStressAndForces : Per-tetrahedron Inversion-Safe Stable
//      Neo-Hookean + HGO Anisotropic Fiber + Multiplicative von Mises /
//      Drucker-Prager Elastoplasticity + Pull-back First Piola-Kirchhoff
//      nodal force evaluation.
//   2. femIntegrateNodes : Lock-free deterministic CSR nodal force gather +
//      symplectic Euler time integration & floor contact.
// ============================================================================

kernel void femEvalTetStressAndForces( device const FemNodeGpu* nodes [[buffer( 0 )]],
									   device const FemTetTopologyGpu* tets [[buffer( 1 )]],
									   device const FemMaterialGpu* materials [[buffer( 2 )]],
									   device FemTetPlasticStateGpu* plasticStates [[buffer( 3 )]],
									   device FemTetForceOutputGpu* outForces [[buffer( 4 )]],
									   constant FemSimParamsGpu& params [[buffer( 5 )]],
									   uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid >= params.tetCount ) {
		return;
	}

	const FemTetTopologyGpu tet = tets[tid];
	const uint32_t matIdx = ( tet.materialId < params.materialCount ) ? tet.materialId : 0u;
	const FemMaterialGpu mat = materials[matIdx];

	const FemVec4 p0 = nodes[tet.verts.x].posInvMass;
	const FemVec4 p1 = nodes[tet.verts.y].posInvMass;
	const FemVec4 p2 = nodes[tet.verts.z].posInvMass;
	const FemVec4 p3 = nodes[tet.verts.w].posInvMass;

	FemTetPlasticStateGpu pState = plasticStates[tid];
	FemTetForceOutputGpu fOut;
	evaluateTetStressAndForces( tet, mat, makeF3( p0.x, p0.y, p0.z ), makeF3( p1.x, p1.y, p1.z ),
								makeF3( p2.x, p2.y, p2.z ), makeF3( p3.x, p3.y, p3.z ),
								params.enablePlasticity, pState, fOut );

	plasticStates[tid] = pState;
	outForces[tid] = fOut;
}

kernel void femIntegrateNodes( device FemNodeGpu* nodes [[buffer( 0 )]],
							   device const uint32_t* incidentOffsets [[buffer( 1 )]],
							   device const FemNodeIncidentEntryGpu* incidentEntries [[buffer( 2 )]],
							   device const FemTetForceOutputGpu* tetForces [[buffer( 3 )]],
							   constant FemSimParamsGpu& params [[buffer( 4 )]],
							   uint nid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( nid >= params.nodeCount ) {
		return;
	}
	integrateFemNode( nid, params, nodes, incidentOffsets, incidentEntries, tetForces );
}
