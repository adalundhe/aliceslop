#include <metal_stdlib>
#include "BiomeComposerVistaDirectorAndZoneVolumes.h"

using namespace metal;
using namespace engine::world::openworld;

// ============================================================================
// OrraMetal Open-World Crafting Lane 4 — Metal 3.1 Compute Kernels
// Exact Parity with C++20 Host Solvers (maxErr < 1e-4)
// ============================================================================

// Pass 0: Multi-Factor Whittaker + Terrain Biome & Soft Ecotone Grid Resolver.
kernel void openWorldResolveBiomeGrid( const device BiomeTerrainSampleGpu* samples [[buffer( 0 )]],
									   const device BiomeRuleProfileGpu* rules [[buffer( 1 )]],
									   device BiomeResolveResultGpu* outResults [[buffer( 2 )]],
									   constant BiomeGridDispatchUniforms& u [[buffer( 3 )]],
									   uint tid [[thread_position_in_grid]] ) {
	if ( tid >= u.sampleCount ) {
		return;
	}
	outResults[tid] = evalBiomeAtSample( samples[tid], rules, u );
}

// Pass 1: Vista & Landmark ("Weenie") Sightline Horizon Raymarcher & Golden-Ratio Framer.
kernel void openWorldEvalVistaSightlines( const device VistaObserverQueryGpu* observers [[buffer( 0 )]],
										  const device LandmarkWeenieRecord* landmarks [[buffer( 1 )]],
										  const device float* heights [[buffer( 2 )]],
										  device VistaSightlineResultGpu* outResults [[buffer( 3 )]],
										  constant VistaHeightfieldUniforms& u [[buffer( 4 )]],
										  uint2 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= u.landmarkCount || tid.y >= u.observerCount ) {
		return;
	}
	const uint32_t outIdx = tid.y * u.landmarkCount + tid.x;
	outResults[outIdx] = evalVistaSightline( observers[tid.y], landmarks[tid.x], heights, u );
}

// Pass 2: Spatial Priority-Blended SDF Environment Zone Volume Resolver.
kernel void openWorldResolveEnvironmentZonesBatch( const device EnvironmentZoneQueryGpu* queries [[buffer( 0 )]],
												   const device EnvironmentZoneVolumeGpu* zones [[buffer( 1 )]],
												   device ResolvedEnvironmentZoneState* outStates [[buffer( 2 )]],
												   constant EnvironmentZoneDispatchUniforms& u [[buffer( 3 )]],
												   uint tid [[thread_position_in_grid]] ) {
	if ( tid >= u.queryCount ) {
		return;
	}
	outStates[tid] = evalEnvironmentZonesAtPoint( queries[tid], zones, u );
}
