#include <metal_stdlib>
#include "AtmosphericElectricityAndThunder.h"

using namespace metal;
using namespace engine::world::weather;
using namespace engine::world::weather::ae_detail;

// ============================================================================
// OrraMetal Frontier Weather — Atmospheric Electricity, Lightning & Thunder
// Metal 3.1 Compute Kernels (Exact Parity with C++20 Host Evaluation)
// ============================================================================

// Pass 0: 3D Electrostatic Tripole + Ground Image + Conductor-Tip Field Grid.
kernel void electricFieldEvalGrid( device ElectricFieldGridSample* outGrid [[buffer( 0 )]],
								   const device LightningConductorTarget* conductors [[buffer( 1 )]],
								   constant ElectricFieldUniforms& u [[buffer( 2 )]],
								   constant LightningEvalParams& evalP [[buffer( 3 )]],
								   uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= u.gridDimX || tid.y >= u.gridDimY || tid.z >= u.gridDimZ ) {
		return;
	}
	const float fx = ( float( tid.x ) + 0.5f ) / float( u.gridDimX );
	const float fy = ( float( tid.y ) + 0.5f ) / float( u.gridDimY );
	const float fz = ( float( tid.z ) + 0.5f ) / float( u.gridDimZ );

	const float wx = u.worldMinX + ( u.worldMaxX - u.worldMinX ) * fx;
	const float wy = u.worldMinY + ( u.worldMaxY - u.worldMinY ) * fy;
	const float wz = u.worldMinZ + ( u.worldMaxZ - u.worldMinZ ) * fz;

	const uint32_t idx = aeFieldCellIndex( tid.x, tid.y, tid.z, u.gridDimX, u.gridDimY );
	outGrid[idx] = evalElectricFieldWithConductors( u, conductors, evalP.groundPlaneZM,
													evalP.conductorRefHeightM,
													evalP.conductorRefGroundingOhm, wx, wy, wz );
}

// Pass 1: Per-Segment Bruce-Golde Multi-Stroke Optical Plasma Channel Radiance.
kernel void lightningEvalChannelRadiance( const device LightningSegmentGpu* segments [[buffer( 0 )]],
										  const device LightningBoltSummary* bolts [[buffer( 1 )]],
										  device LightningSegmentRadianceGpu* outRadiance [[buffer( 2 )]],
										  constant ElectricFieldUniforms& u [[buffer( 3 )]],
										  constant LightningEvalParams& evalP [[buffer( 4 )]],
										  uint tid [[thread_position_in_grid]] ) {
	if ( tid >= u.activeSegmentCount ) {
		return;
	}
	outRadiance[tid] = evalSegmentRadiance( segments[tid], bolts, u.activeBoltCount, evalP, u.ambientTempK );
}

// Pass 2: Distance-Delayed Nonlinear N-Wave Thunder + ISO 9613-1 Absorption + Terrain Echoes.
kernel void thunderEvalListenerBatch( const device ThunderAcousticWave* waves [[buffer( 0 )]],
									  const device ThunderListenerQueryGpu* queries [[buffer( 1 )]],
									  device ThunderListenerSample* outSamples [[buffer( 2 )]],
									  constant ElectricFieldUniforms& u [[buffer( 3 )]],
									  constant LightningEvalParams& evalP [[buffer( 4 )]],
									  uint tid [[thread_position_in_grid]] ) {
	if ( tid >= evalP.listenerQueryCount ) {
		return;
	}
	outSamples[tid] = evalThunderAtListener( u, waves, u.activeWaveCount, evalP, queries[tid] );
}
