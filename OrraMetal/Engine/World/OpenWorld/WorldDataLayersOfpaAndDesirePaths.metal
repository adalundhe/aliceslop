#include <metal_stdlib>
#include "WorldDataLayersOfpaAndDesirePaths.h"

using namespace metal;
using namespace engine::world::openworld;
using namespace engine::world::openworld::desire_detail;

// ============================================================================
// OrraMetal Decima Open-World Crafting — Lane 2
// Persistent Multi-Resolution Desire-Path Traversal Wear & Regrowth Field
// Metal 3.1 Compute Kernels (Exact Parity with C++20 Host Evaluation)
// ============================================================================

// Pass 0: Apply batched footsteps / wheels / hooves / carts to desire-path cells.
kernel void desirePathApplyTraversals( device DesirePathCellGpu* cells [[buffer( 0 )]],
									   const device TraversalStampGpu* stamps [[buffer( 1 )]],
									   constant DesirePathUniforms& u [[buffer( 2 )]],
									   constant DesirePathPhysicsParams& p [[buffer( 3 )]],
									   uint2 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= u.gridDim || tid.y >= u.gridDim ) {
		return;
	}
	if ( ( u.flags & kDesirePathFlagEnabled ) == 0u ) {
		return;
	}
	const uint32_t idx = desirePathCellIndex( tid.x, tid.y, u.gridDim );
	const float cx = desirePathCellCenterX( tid.x, u );
	const float cy = desirePathCellCenterY( tid.y, u );
	cells[idx] = desirePathApplyTraversalBatch( cells[idx], cx, cy, stamps, u, p );
}

// Pass 1: Step multi-day rain/drying moisture, organic grass regrowth,
// compacted trail preservation, rut weathering, and traction/surface classification.
kernel void desirePathStepRegrowthAndTraction( device DesirePathCellGpu* cells [[buffer( 0 )]],
											   constant DesirePathUniforms& u [[buffer( 1 )]],
											   constant DesirePathPhysicsParams& p [[buffer( 2 )]],
											   uint2 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= u.gridDim || tid.y >= u.gridDim ) {
		return;
	}
	if ( ( u.flags & kDesirePathFlagEnabled ) == 0u ) {
		return;
	}
	const uint32_t idx = desirePathCellIndex( tid.x, tid.y, u.gridDim );
	cells[idx] = desirePathStepCellRegrowth( cells[idx], u, p );
}
