#include <metal_stdlib>
#ifndef ORRA_ENGINE_PROCEDURAL_PROCEDURAL_SURFACE_BAKES_H_INCLUDED
#include "Engine/Procedural/ProceduralSurfaceBakes.h"
#endif

using namespace metal;
using namespace engine::procedural;
using namespace engine::procedural::detail;

// ============================================================================
// OrraMetal Metal 3.1 Compute Kernels for Deterministic Tileable Procedural
// Micro-Surface Bakes, Woven Textile Micro-Weaves, Blue-Noise Scatter/Flow
// Fields, and Planckian Blackbody Thermal LUTs (800 K - 20,000 K).
//
// Compiles cleanly under:
//   xcrun -sdk macosx metal -std=metal3.1 -fmetal-math-mode=safe -Wall -Werror
// Buffer bindings stay strictly in buffer(0..2).
// ============================================================================

kernel void bakeMicroPoreCellularGrainKernel( device float4* outPrimary [[buffer( 0 )]],
											  device float4* outSecondary [[buffer( 1 )]],
											  constant ProceduralBakeParams& params [[buffer( 2 )]],
											  uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= params.width || gid.y >= params.height ) {
		return;
	}
	const ProceduralBakeSample sample = evaluateMicroPoreCellularGrain( gid.x, gid.y, params );
	const uint idx = gid.y * params.width + gid.x;
	outPrimary[idx] = sample.primary;
	outSecondary[idx] = sample.secondary;
}

kernel void bakeAnisotropicLinearStriaeKernel( device float4* outPrimary [[buffer( 0 )]],
											   device float4* outSecondary [[buffer( 1 )]],
											   constant ProceduralBakeParams& params [[buffer( 2 )]],
											   uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= params.width || gid.y >= params.height ) {
		return;
	}
	const ProceduralBakeSample sample = evaluateAnisotropicLinearStriae( gid.x, gid.y, params );
	const uint idx = gid.y * params.width + gid.x;
	outPrimary[idx] = sample.primary;
	outSecondary[idx] = sample.secondary;
}

kernel void bakeWovenTextileMicroWeaveKernel( device float4* outPrimary [[buffer( 0 )]],
											  device float4* outSecondary [[buffer( 1 )]],
											  constant ProceduralBakeParams& params [[buffer( 2 )]],
											  uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= params.width || gid.y >= params.height ) {
		return;
	}
	const ProceduralBakeSample sample = evaluateWovenTextileMicroWeave( gid.x, gid.y, params );
	const uint idx = gid.y * params.width + gid.x;
	outPrimary[idx] = sample.primary;
	outSecondary[idx] = sample.secondary;
}

kernel void bakeBlueNoiseScatterFlowKernel( device float4* outPrimary [[buffer( 0 )]],
											device float4* outSecondary [[buffer( 1 )]],
											constant ProceduralBakeParams& params [[buffer( 2 )]],
											uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= params.width || gid.y >= params.height ) {
		return;
	}
	const ProceduralBakeSample sample = evaluateBlueNoiseScatterFlow( gid.x, gid.y, params );
	const uint idx = gid.y * params.width + gid.x;
	outPrimary[idx] = sample.primary;
	outSecondary[idx] = sample.secondary;
}

kernel void bakePlanckianThermalLutKernel( device float4* outPrimary [[buffer( 0 )]],
										   device float4* outSecondary [[buffer( 1 )]],
										   constant ProceduralBakeParams& params [[buffer( 2 )]],
										   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.width ) {
		return;
	}
	const ProceduralBakeSample sample = evaluatePlanckianThermalLut( gid, params );
	outPrimary[gid] = sample.primary;
	outSecondary[gid] = sample.secondary;
}

kernel void bakeProceduralSurfaceDispatchKernel( device float4* outPrimary [[buffer( 0 )]],
												 device float4* outSecondary [[buffer( 1 )]],
												 constant ProceduralBakeParams& params [[buffer( 2 )]],
												 uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= params.width || gid.y >= params.height ) {
		return;
	}
	const ProceduralBakeSample sample = evaluateProceduralBakeTexel( gid.x, gid.y, params );
	const uint idx = gid.y * params.width + gid.x;
	outPrimary[idx] = sample.primary;
	outSecondary[idx] = sample.secondary;
}
