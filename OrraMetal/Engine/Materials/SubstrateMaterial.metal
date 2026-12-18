// ============================================================================
// OrraMetal Default Multi-Layer Physical Substrate GPU Compute Kernels (Metal)
//
// Compiles cleanly under:
//   -fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror
//
// Kernels:
//  1. substrateEvaluateBatchKernel  : 5-slab coupled multi-physics evaluation
//     (Base -> Oxide/Patina -> Deposit -> LiquidFilm -> FrostCrust) -> 64 B GpuMaterialRecord
//  2. substrateWhiteFurnaceKernel   : GPU automated White-Furnace directional albedo
//     integration E(mu) via 3-strategy Balance-Heuristic MIS (Base VNDF + Coat VNDF + Cosine)
//  3. substrateEvalBytecodeKernel   : Executes compiled MaterialGraphCompiler flat GPU
//     bytecode -> SubstrateStack -> 64 B GpuMaterialRecord
// ============================================================================

#ifndef ORRA_ENGINE_MATERIALS_SUBSTRATE_MATERIAL_H_INCLUDED
#include "SubstrateMaterial.h"
#endif

using namespace metal;
using namespace engine::materials;

// ---------------------------------------------------------------------------
// Kernel 1: Batch 5-Layer Physical Substrate Evaluation -> 64 B GpuMaterialRecord
// ---------------------------------------------------------------------------
kernel void substrateEvaluateBatchKernel( constant SubstrateBatchUniforms& u [[buffer( 0 )]],
										  device const SubstrateStack* inStacks [[buffer( 1 )]],
										  device GpuMaterialRecord* outRecords [[buffer( 2 )]],
										  uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.count ) {
		return;
	}
	const SubstrateStack stack = inStacks[gid];
	const SubstratePhysicsParams phys = u.phys;
	outRecords[gid] = evaluateSubstrateToGpuRecord( stack, phys );
}

// ---------------------------------------------------------------------------
// Kernel 2: Automated GPU White-Furnace Directional Albedo Audit
// ---------------------------------------------------------------------------
kernel void substrateWhiteFurnaceKernel( constant SubstrateBatchUniforms& u [[buffer( 0 )]],
										 device const GpuMaterialRecord* inRecords [[buffer( 1 )]],
										 constant float* cosThetaAngles [[buffer( 2 )]],
										 device WhiteFurnaceSampleResult* outResults [[buffer( 3 )]],
										 uint gid [[thread_position_in_grid]] ) {
	const uint totalJobs = u.count * u.whiteFurnaceAngles;
	if ( gid >= totalJobs || u.whiteFurnaceAngles == 0u ) {
		return;
	}
	const uint recIdx = gid / u.whiteFurnaceAngles;
	const uint angIdx = gid - recIdx * u.whiteFurnaceAngles;
	const GpuMaterialRecord rec = inRecords[recIdx];
	const float cosTheta = cosThetaAngles[angIdx];
	outResults[gid] = integrateWhiteFurnaceHemisphere( rec, cosTheta, u.whiteFurnaceSamples );
}

// ---------------------------------------------------------------------------
// Kernel 3: Compiled Native Material NodeGraph GPU Bytecode Evaluator
//           Samples REAL bound textures via MaterialTextureSlotBinding
//           (Foundry ORCK mip clamp) and fails explicitly in outEvalStatuses
//           if any TextureSample slot is unbound/non-resident.
// ---------------------------------------------------------------------------
kernel void substrateEvalBytecodeKernel( constant SubstrateBatchUniforms& u [[buffer( 0 )]],
										 constant MaterialBytecodeOp* ops [[buffer( 1 )]],
										 device const MaterialGraphSampleInput* inputs [[buffer( 2 )]],
										 device GpuMaterialRecord* outRecords [[buffer( 3 )]],
										 constant MaterialTextureSlotBinding* texBindings [[buffer( 4 )]],
										 device uint32_t* outEvalStatuses [[buffer( 5 )]],
										 texture2d_array<float, access::sample> materialTextures [[texture( 0 )]],
										 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.count ) {
		return;
	}
	const MaterialGraphSampleInput sampleIn = inputs[gid];
	const SubstratePhysicsParams phys = u.phys;
	const bool worldPosInCm = ( u.evalFlags & kSubEvalFlagSceneUnitsCm ) != 0u;
	uint32_t evalStatus = kMatEvalOk;
	uint32_t missingSlot = 0xFFFFFFFFu;
	const SubstrateStack stack = evalMaterialBytecodeWithTextures(
		ops, u.bytecodeOpCount, u.bytecodeBasePreset, sampleIn, phys, texBindings, u.texBindingCount,
		materialTextures, worldPosInCm, evalStatus, missingSlot );
	if ( evalStatus != kMatEvalOk ) {
		outEvalStatuses[gid] = evalStatus | ( ( missingSlot & 0xFFFFu ) << 8u );
		GpuMaterialRecord emptyRec{};
		outRecords[gid] = emptyRec;
		return;
	}
	outEvalStatuses[gid] = kMatEvalOk;
	outRecords[gid] = evaluateSubstrateToGpuRecord( stack, phys );
}

// ---------------------------------------------------------------------------
// Kernel 4: Automated GPU White-Furnace Audit for 64 B Sideband Liquid/Stain/Decay
// Safe next buffer slot: buffer(4) = inLiquidStainRecords (zero conflict!).
// ---------------------------------------------------------------------------
kernel void substrateWhiteFurnaceLiquidStainKernel( constant SubstrateBatchUniforms& u [[buffer( 0 )]],
													device const GpuMaterialRecord* inRecords [[buffer( 1 )]],
													constant float* cosThetaAngles [[buffer( 2 )]],
													device WhiteFurnaceSampleResult* outResults [[buffer( 3 )]],
													device const GpuLiquidStainRecord* inLiquidStainRecords
													[[buffer( 4 )]],
													uint gid [[thread_position_in_grid]] ) {
	const uint totalJobs = u.count * u.whiteFurnaceAngles;
	if ( gid >= totalJobs || u.whiteFurnaceAngles == 0u ) {
		return;
	}
	const uint recIdx = gid / u.whiteFurnaceAngles;
	const uint angIdx = gid - recIdx * u.whiteFurnaceAngles;
	const GpuMaterialRecord rec = inRecords[recIdx];
	const GpuLiquidStainRecord sideband = inLiquidStainRecords[recIdx];
	const float cosTheta = cosThetaAngles[angIdx];
	outResults[gid] = integrateWhiteFurnaceWithLiquidStain( rec, sideband, cosTheta, u.whiteFurnaceSamples );
}

// ---------------------------------------------------------------------------
// Kernel 5: Compose Companion 64 B GpuLiquidStainRecord Sideband Batch
// Safe next buffer slots: buffer(4) = speciesTable, buffer(5) = outSidebandRecords.
// ---------------------------------------------------------------------------
kernel void substrateComposeLiquidStainBatchKernel(
	constant SubstrateBatchUniforms& u [[buffer( 0 )]],
	device const GpuMaterialRecord* inBaseRecords [[buffer( 1 )]],
	device const SurfaceLiquidOpticalState* inLiquidStates [[buffer( 2 )]],
	device const engine::physics::deformation::multiscale::DecayDeformationEval* inDecayEvals [[buffer( 3 )]],
	device const engine::physics::thermo::LiquidSpeciesGpu* speciesTable [[buffer( 4 )]],
	device GpuLiquidStainRecord* outSidebandRecords [[buffer( 5 )]], uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.count ) {
		return;
	}
	const EvaluatedSubstrate baseMat = unpackGpuMaterialRecord( inBaseRecords[gid] );
	const bool hasLiquid = ( u.composeFlags & 1u ) != 0u;
	const bool hasDecay = ( u.composeFlags & 2u ) != 0u;
	const SurfaceLiquidOpticalState liq = hasLiquid ? inLiquidStates[gid] : makeDrySurfaceLiquidOpticalState();
	const engine::physics::thermo::LiquidSpeciesGpu sp =
		( liq.primarySpeciesId < u.speciesCount && u.speciesCount > 0u )
			? speciesTable[liq.primarySpeciesId]
			: engine::physics::thermo::makeBuiltinLiquidSpecies( liq.primarySpeciesId );
	engine::physics::deformation::multiscale::DecayDeformationEval decayEv{};
	if ( hasDecay ) {
		decayEv = inDecayEvals[gid];
	}
	const float maxOilTrans = u.maxOilTranslucency > 0.0f ? u.maxOilTranslucency : 0.65f;
	outSidebandRecords[gid] =
		composeLiquidStainRecord( baseMat, liq, sp, decayEv, hasLiquid, hasDecay, maxOilTrans );
}
