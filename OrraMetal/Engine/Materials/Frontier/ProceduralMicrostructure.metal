#include <metal_stdlib>
#include "ProceduralMicrostructure.h"

using namespace metal;
using namespace engine::materials::frontier;

// ============================================================================
// 40-Core Metal GPU Multi-Scale Analytic Procedural Microstructure Kernel
// Calls the exact shared evaluateMicrostructure() ABI in ProceduralMicrostructure.h
// guaranteeing zero CPU <-> GPU divergence across Close / Mid / Far LOD scales.
// ============================================================================
kernel void evaluateMicrostructureBatchGpu( const device MicrostructureDesc* descs [[buffer( 0 )]],
											const device MicrostructureSampleInput* inputs [[buffer( 1 )]],
											device MicrostructureEval* outputs [[buffer( 2 )]],
											constant MicrostructureBatchParams& params [[buffer( 3 )]],
											uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.sampleCount || params.descCount == 0u )
		return;

	const MicrostructureSampleInput in = inputs[gid];
	const uint32_t rawIdx = uint32_t( max( 0.f, in.uvFootprintDesc.w ) );
	const uint32_t descIdx = rawIdx < params.descCount ? rawIdx : 0u;
	const MicrostructureDesc desc = descs[descIdx];

	outputs[gid] = evaluateMicrostructure( desc, in.uvFootprintDesc.x, in.uvFootprintDesc.y,
										   in.uvFootprintDesc.z, in.halfVecTS.xyz, params.globalLodScale,
										   params.glintGainScale, params.slopeVarianceCap );
}
