#include <metal_stdlib>
#include "HydrologicalWaterBodiesEngine.h"

using namespace metal;
using namespace engine::world::openworld;
using namespace engine::world::openworld::hw_detail;

// ============================================================================
// OrraMetal Open-World Crafting — Hydrological Water-Body Network Engine
// Metal 3.1 Compute Kernels (Exact Parity with C++20 Host Evaluation)
// ============================================================================

// Pass 1: Connected River/Stream/Canal Manning & Continuity Flowmap, Horizontal
//         Elevation-Consistent Lake Basins, Potential-Flow Obstacle Deflection
//         & von Karman Wake, and Waterfall Plunge-Pool Energy Bake.
kernel void hydrologyBakeFlowmapAndDepth( device WaterFlowCellGpu* outCells [[buffer( 0 )]],
										  const device float* terrainHeights [[buffer( 1 )]],
										  const device RiverNodeGpu* riverNodes [[buffer( 2 )]],
										  const device LakeBasinGpu* lakes [[buffer( 3 )]],
										  const device FlowObstacleGpu* obstacles [[buffer( 4 )]],
										  const device WaterfallSpillwayRecord* waterfalls [[buffer( 5 )]],
										  constant HydrologyUniforms& u [[buffer( 6 )]],
										  uint2 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= u.gridDim || tid.y >= u.gridDim ) {
		return;
	}
	const uint32_t idx = hwCellIndex( tid.x, tid.y, u.gridDim );
	outCells[idx] = evalHydrologyBakeCell( tid.x, tid.y, terrainHeights, riverNodes, lakes, obstacles,
										   waterfalls, u );
}

// Pass 2: Dynamic Semi-Diurnal Ocean Tide, Wave Run-Up Swash, Horizontal Bank
//         Wet-Shoreline Margin, Waterfall Plunge Mist Splash, and Foam Decay.
kernel void hydrologyApplyTideAndShorelineSwash( const device WaterFlowCellGpu* inCells [[buffer( 0 )]],
												 device WaterFlowCellGpu* outCells [[buffer( 1 )]],
												 const device float* terrainHeights [[buffer( 2 )]],
												 const device WaterfallSpillwayRecord* waterfalls [[buffer( 3 )]],
												 constant HydrologyUniforms& u [[buffer( 4 )]],
												 uint2 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= u.gridDim || tid.y >= u.gridDim ) {
		return;
	}
	const uint32_t idx = hwCellIndex( tid.x, tid.y, u.gridDim );
	outCells[idx] = evalHydrologyTideSwashCell( tid.x, tid.y, inCells, terrainHeights, waterfalls, u );
}
