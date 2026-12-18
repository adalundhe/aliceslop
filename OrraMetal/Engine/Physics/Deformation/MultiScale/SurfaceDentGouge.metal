#include <metal_stdlib>
using namespace metal;

#ifndef ORRA_PHYSICS_DEFORMATION_SURFACE_DENT_GOUGE_H
#include "SurfaceDentGouge.h"
#endif

using namespace engine::physics::deformation::multiscale;

// ============================================================================
// 40-Core Metal GPU Arbitrary 3D Object Surface Dent, Gouge & Strain Kernel
// Evaluates displaced surface vertices/samples, analytical perturbed normals,
// exposed interior stratum depth (-> StratifiedInterior), and Inglis-Neuber
// fracture stress concentration K_t (-> DestructionSystem) with 0 allocations!
// ============================================================================
kernel void evaluateSurfaceDentBatchKernel( const device SurfaceDentStamp* stamps [[buffer( 0 )]],
											const device SurfaceDentQueryInput* inputs [[buffer( 1 )]],
											device SurfaceDentEvalOutput* outputs [[buffer( 2 )]],
											constant SurfaceDentEvalParams& params [[buffer( 3 )]],
											uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.sampleCount )
		return;
	outputs[gid] = evaluateSurfaceDentField( inputs[gid], stamps, params );
}
