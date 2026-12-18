#include <metal_stdlib>
#include "LandscapeLayersAndTerrainMeshBlend.h"

using namespace metal;
using namespace engine::world::openworld;

// ============================================================================
// Decima Open-World Crafting — Non-Destructive Layered Landscape & Stamp Stack
// + Seamless Mesh-to-Terrain Contact Skirt Blending & Hierarchical SVT Decals
// Metal 3.1 Compute Kernels (Exact Parity with C++20 Host Evaluators)
// ============================================================================

// Pass 0: Regional Dirty-Tile Non-Destructive Landscape Height, Normal & Narrow-Band SDF Bake.
// Grid: (tileRes, tileRes, dirtyTileBatchCount).
kernel void landscapeBakeDirtyTileHeightAndSdf( const device LandscapeLayerGpu* layers [[buffer( 0 )]],
												const device LandscapeStampGpu* stamps [[buffer( 1 )]],
												const device DirtyTileDispatchGpu* dirtyTiles [[buffer( 2 )]],
												device BakedTileTexelGpu* outTexels [[buffer( 3 )]],
												constant LandscapeBakeUniforms& u [[buffer( 4 )]],
												uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= u.tileRes || tid.y >= u.tileRes || tid.z >= u.dirtyTileBatchCount ) {
		return;
	}
	const DirtyTileDispatchGpu tile = dirtyTiles[tid.z];
	const float cellStepM = u.tileSpanM / float( max( u.tileRes, 1u ) );
	float wx = 0.0f;
	float wy = 0.0f;
	computeTileTexelWorldXY( tile.tileX, tile.tileY, tid.x, tid.y, u, wx, wy );

	const uint32_t tileTexels = u.tileRes * u.tileRes;
	const uint32_t outIdx = tid.z * tileTexels + tid.y * u.tileRes + tid.x;
	outTexels[outIdx] = bakeLandscapeTileTexel( wx, wy, cellStepM, u, layers, stamps );
}

// Pass 1: Hierarchical Priority-Sorted SVT World Decal Compositor.
// Grid: (tileRes, tileRes, dirtyTileBatchCount). Zero extra draw calls.
kernel void landscapeCompositeSvtDecals( const device WorldSvtDecalGpu* decals [[buffer( 0 )]],
										 const device DirtyTileDispatchGpu* dirtyTiles [[buffer( 1 )]],
										 const device BakedTileTexelGpu* bakedHeightTexels [[buffer( 2 )]],
										 device SvtDecalTileTexelGpu* outSvtTexels [[buffer( 3 )]],
										 constant LandscapeBakeUniforms& u [[buffer( 4 )]],
										 uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= u.tileRes || tid.y >= u.tileRes || tid.z >= u.dirtyTileBatchCount ) {
		return;
	}
	const DirtyTileDispatchGpu tile = dirtyTiles[tid.z];
	float wx = 0.0f;
	float wy = 0.0f;
	computeTileTexelWorldXY( tile.tileX, tile.tileY, tid.x, tid.y, u, wx, wy );

	const uint32_t tileTexels = u.tileRes * u.tileRes;
	const uint32_t outIdx = tid.z * tileTexels + tid.y * u.tileRes + tid.x;
	outSvtTexels[outIdx] = evalSvtWorldDecalsAtTexel( wx, wy, bakedHeightTexels[outIdx], u, decals );
}

// Pass 2: Decima Seamless Mesh-to-Terrain Contact Skirt Blend Batch Evaluator.
// Grid: (skirtBatchCount, 1, 1).
kernel void terrainEvalMeshSkirtBlendBatch( const device TerrainMeshSkirtInput* inputs [[buffer( 0 )]],
											device TerrainMeshSkirtOutput* outputs [[buffer( 1 )]],
											constant LandscapeBakeUniforms& u [[buffer( 2 )]],
											uint tid [[thread_position_in_grid]] ) {
	if ( tid >= u.skirtBatchCount ) {
		return;
	}
	outputs[tid] = evalTerrainMeshSkirtBlend( inputs[tid], u );
}
