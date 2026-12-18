// ============================================================================
// Metal 3.1 Compute Kernels for World PCG & Spline Graph:
//   - pcgCarveTerrainSplines    : C1 Hermite road/rail/river terrain carving
//                                 (including waterSurfaceOffsetM freeboard datum),
//                                 superelevation banking, cut/fill repose-slope
//                                 ramps, and bridge/tunnel terrain preservation
//   - pcgComputeSlopeAndFlowMask: Finite-difference terrain slope magnitude
//                                 normalized by flowSlopeRef, steepest-descent
//                                 downhill unit flow vector, and corridor mask
//
// Shares exact POD layouts and math inline kernels with C++20 CPU via
// WorldPcgAndSplineGraph.h (guaranteed CPU <-> Metal GPU parity).
// ============================================================================

#ifndef ORRA_ENGINE_WORLD_PCG_WORLD_PCG_AND_SPLINE_GRAPH_H_INCLUDED
#include "WorldPcgAndSplineGraph.h"
#endif

using namespace metal;
using namespace engine::world::pcg;

kernel void pcgCarveTerrainSplines( constant TerrainCarveUniforms& u [[buffer( 0 )]],
									const device SplineSegmentGpu* segments [[buffer( 1 )]],
									const device float* naturalHeights [[buffer( 2 )]],
									device float* outCarvedHeights [[buffer( 3 )]],
									device float* outCorridorMask [[buffer( 4 )]],
									uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= u.gridDim[0] || gid.y >= u.gridDim[1] ) {
		return;
	}
	const uint32_t idx = gid.y * u.gridDim[0] + gid.x;
	float worldX = 0.0f;
	float worldY = 0.0f;
	pcgGridCellCenterXY( gid.x, gid.y, u, worldX, worldY );

	float corridorMask01 = 0.0f;
	const float carvedZ = pcgEvaluateTerrainCarveAtXY( worldX, worldY, naturalHeights[idx], segments, u,
													   corridorMask01 );
	outCarvedHeights[idx] = carvedZ;
	outCorridorMask[idx] = corridorMask01;
}

kernel void pcgComputeSlopeAndFlowMask( constant TerrainCarveUniforms& u [[buffer( 0 )]],
										const device float* carvedHeights [[buffer( 1 )]],
										const device float* corridorMask [[buffer( 2 )]],
										device TerrainSlopeFlowSample* outSamples [[buffer( 3 )]],
										uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= u.gridDim[0] || gid.y >= u.gridDim[1] ) {
		return;
	}
	const uint32_t idx = gid.y * u.gridDim[0] + gid.x;
	outSamples[idx] = pcgEvaluateSlopeAndFlowCell( gid.x, gid.y, carvedHeights, corridorMask, u );
}
