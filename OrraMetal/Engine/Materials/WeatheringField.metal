// ============================================================================
// OrraMetal Default Generic Spatial Weathering Engine GPU Compute Kernels (Metal)
//
// Compiles cleanly under:
//   -fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror
//
// Executes 100% engine-generic LocationContext continuous weathering evolution
// directly into compact 64-byte GpuMaterialRecord buffers across all 40 M5 Max GPU cores!
// ============================================================================

#ifndef ORRA_ENGINE_MATERIALS_WEATHERING_FIELD_H_INCLUDED
#include "WeatheringField.h"
#endif

using namespace metal;
using namespace engine::materials;

// ---------------------------------------------------------------------------
// Kernel: Continuous Location- & Exposure-Aware Weathering -> 64 B GpuMaterialRecord
// ---------------------------------------------------------------------------
kernel void weatheringEvolveBatchKernel( constant WeatheringBatchUniforms& u [[buffer( 0 )]],
										 device const LocationContext* contexts [[buffer( 1 )]],
										 device const SubstrateStack* inStacks [[buffer( 2 )]],
										 device GpuMaterialRecord* outRecords [[buffer( 3 )]],
										 device SubstrateStack* outEvolvedStacks [[buffer( 4 )]],
										 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.count ) {
		return;
	}
	const LocationContext ctx = contexts[gid];
	const SubstrateStack baseStack =
		( u.useInputStacks != 0u ) ? inStacks[gid] : makePresetStack( ctx.basePresetId );
	const WeatheringEnvironment env = u.env;
	const SubstratePhysicsParams phys = u.phys;

	const SubstrateStack evolved = evolveWeatheringStack( ctx, baseStack, env );
	if ( u.writeEvolvedStacks != 0u ) {
		outEvolvedStacks[gid] = evolved;
	}
	outRecords[gid] = evaluateSubstrateToGpuRecord( evolved, phys );
}

// ---------------------------------------------------------------------------
// Kernel 2: Live SurfaceLiquidOpticalState + DecayDeformationEval Weathering Resolve
// Safe next buffer slots: buffer(5) = liveInputs, buffer(6) = outLiquidStainRecords.
// ---------------------------------------------------------------------------
kernel void weatheringEvolveWithLiquidDecayKernel(
	constant WeatheringLiquidDecayUniforms& u [[buffer( 0 )]],
	device const LocationContext* contexts [[buffer( 1 )]],
	device const SubstrateStack* inStacks [[buffer( 2 )]], device GpuMaterialRecord* outRecords [[buffer( 3 )]],
	device SubstrateStack* outEvolvedStacks [[buffer( 4 )]],
	device const WeatheringLiveLiquidDecayInput* liveInputs [[buffer( 5 )]],
	device GpuLiquidStainRecord* outLiquidStainRecords [[buffer( 6 )]], uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.base.count ) {
		return;
	}
	const LocationContext ctx = contexts[gid];
	const SubstrateStack baseStack =
		( u.base.useInputStacks != 0u ) ? inStacks[gid] : makePresetStack( ctx.basePresetId );
	const WeatheringEnvironment env = u.base.env;
	const SubstratePhysicsParams phys = u.base.phys;
	const WeatheringLiveLiquidDecayInput liveIn = liveInputs[gid];

	SubstrateStack evolved{};
	const WeatheringResolvedMaterialPair resolved = evolveWeatheringWithLiquidAndDecay(
		ctx, baseStack, env, phys, liveIn, u.enableLiveLiquid != 0u, u.enableLiveDecay != 0u,
		u.maxOilTranslucency > 0.0f ? u.maxOilTranslucency : 0.65f, evolved );

	if ( u.base.writeEvolvedStacks != 0u ) {
		outEvolvedStacks[gid] = evolved;
	}
	outRecords[gid] = resolved.material;
	outLiquidStainRecords[gid] = resolved.liquidStain;
}
