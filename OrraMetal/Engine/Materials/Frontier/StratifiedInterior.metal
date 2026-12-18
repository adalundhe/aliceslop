#include <metal_stdlib>
#ifndef ORRA_ENGINE_MATERIALS_FRONTIER_STRATIFIED_INTERIOR_H
#include "StratifiedInterior.h"
#endif

using namespace metal;
using namespace engine::materials::frontier;

// ============================================================================
// 40-Core Metal GPU 3D Volumetric Interior Stratigraphy Kernel
// Evaluates exact layered Washburn inward moisture diffusion + internal optical
// and mechanical strata properties for fractures, cuts, and sword scratches.
// ============================================================================
kernel void evaluateStratifiedBatchGpu( const device StratifiedMaterialProfile* profiles [[buffer( 0 )]],
										const device StratifiedSampleInput* inputs [[buffer( 1 )]],
										device StratifiedInteriorEval* outputs [[buffer( 2 )]],
										constant StratifiedBatchParams& params [[buffer( 3 )]],
										uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.sampleCount )
		return;

	const StratifiedSampleInput in = inputs[gid];
	uint32_t profIdx = 0u;
	if ( !resolveStratifiedProfileIndex( in.exposureRainProf.z, params.profileCount, profIdx ) ) {
		outputs[gid] = makeInvalidStratifiedInteriorEval();
		return;
	}
	const StratifiedMaterialProfile prof = profiles[profIdx];
	const float totalDepth = max( 0.f, in.posAndDepthMm.w ) + max( 0.f, in.exposureRainProf.w );

	outputs[gid] =
		evaluateStratifiedInterior( prof, in.posAndDepthMm.xyz, totalDepth, in.exposureRainProf.x,
									in.exposureRainProf.y, params.rainHalfSaturation, params.wetRoughnessFloor,
									params.wetRoughnessScale, params.moistureImpedanceGain );
}

// ============================================================================
// Multi-Species Anisotropic Washburn Seepage, Drying Retreat, Salt Efflorescence
// & Decay-Exposed Stratum Batch Kernel (buffers 0..5, zero conflict).
// ============================================================================
kernel void evaluateStratifiedSeepageDecayBatchGpu(
	const device StratifiedMaterialProfile* profiles [[buffer( 0 )]],
	const device engine::physics::thermo::LiquidSpeciesGpu* speciesTable [[buffer( 1 )]],
	const device StratifiedSeepageDecayQuery* queries [[buffer( 2 )]],
	const device engine::physics::deformation::multiscale::DecayDeformationEval* decayEvals [[buffer( 3 )]],
	device StratifiedSeepageDecayEval* outputs [[buffer( 4 )]],
	constant StratifiedSeepageBatchParams& params [[buffer( 5 )]], uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.sampleCount ) {
		return;
	}
	const StratifiedSeepageDecayQuery q = queries[gid];
	if ( q.profileIndex >= params.profileCount || params.profileCount == 0u ) {
		outputs[gid] = makeInvalidStratifiedSeepageDecayEval();
		return;
	}
	const StratifiedMaterialProfile prof = profiles[q.profileIndex];
	const engine::physics::thermo::LiquidSpeciesGpu sp =
		( q.speciesId < params.speciesCount && params.speciesCount > 0u )
			? speciesTable[q.speciesId]
			: engine::physics::thermo::makeBuiltinLiquidSpecies( q.speciesId );

	engine::physics::deformation::multiscale::DecayDeformationEval decayEv{};
	const bool applyDecay = ( params.hasDecayEvals != 0u );
	if ( applyDecay ) {
		decayEv = decayEvals[gid];
	}

	outputs[gid] = evaluateStratifiedSeepageWithDecay( prof, sp, q, decayEv, applyDecay,
													   params.rainHalfSaturation, params.wetRoughnessFloor,
													   params.wetRoughnessScale, params.moistureImpedanceGain );
}
