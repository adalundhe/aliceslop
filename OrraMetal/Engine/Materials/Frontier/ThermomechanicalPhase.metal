#include <metal_stdlib>
#ifndef ORRA_ENGINE_MATERIALS_FRONTIER_THERMOMECHANICAL_PHASE_H
#include "ThermomechanicalPhase.h"
#endif

using namespace metal;
using namespace engine::materials::frontier;

// ============================================================================
// 40-Core Metal GPU Live Coupled Thermomechanical & Chemical Phase-State Kernel
// Advances 16-byte ThermoPhaseState elements in-place and emits coupled optical,
// mechanical, fluid/gas, and destruction outputs with exact CPU <-> GPU parity.
// ============================================================================
kernel void stepThermoPhaseBatchGpu( device ThermoPhaseState* states [[buffer( 0 )]],
									 const device ThermoMaterialDesc* materials [[buffer( 1 )]],
									 const device ThermoEnvForcing* forcings [[buffer( 2 )]],
									 device ThermoCoupledOutput* outputs [[buffer( 3 )]],
									 constant ThermoBatchParams& params [[buffer( 4 )]],
									 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.elementCount || params.materialCount == 0u )
		return;

	ThermoPhaseState st = states[gid];
	const ThermoEnvForcing env = forcings[gid];
	const uint32_t rawIdx = uint32_t( max( 0.f, env.convViewMatDt.z ) );
	const uint32_t matIdx = rawIdx < params.materialCount ? rawIdx : 0u;
	const ThermoMaterialDesc mat = materials[matIdx];

	const ThermoCoupledOutput out =
		stepThermoPhaseElement( st, mat, env, params.globalDtScale, params.blackbodyRadianceScale );
	states[gid] = st;
	outputs[gid] = out;
}

// ============================================================================
// Species-Coupled Sub-Boiling Penman Evaporation & Chemical Phase Kernel
// (Coagulation / Salt Efflorescence / Corrosive Acid Etch / Desiccation)
// ============================================================================
kernel void stepThermoSpeciesPhaseBatchGpu( device ThermoPhaseState* states [[buffer( 0 )]],
											device ThermoChemicalPhaseState* chemStates [[buffer( 1 )]],
											const device ThermoMaterialDesc* materials [[buffer( 2 )]],
											const device engine::physics::thermo::LiquidSpeciesGpu* speciesTable
											[[buffer( 3 )]],
											const device ThermoSpeciesEnvForcing* forcings [[buffer( 4 )]],
											device ThermoSpeciesCoupledOutput* outputs [[buffer( 5 )]],
											constant ThermoSpeciesBatchParams& params [[buffer( 6 )]],
											uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.elementCount || params.materialCount == 0u ) {
		return;
	}
	ThermoPhaseState st = states[gid];
	ThermoChemicalPhaseState chem = chemStates[gid];
	const ThermoSpeciesEnvForcing env = forcings[gid];
	const uint32_t rawIdx = uint32_t( max( 0.f, env.baseEnv.convViewMatDt.z ) );
	const uint32_t matIdx = rawIdx < params.materialCount ? rawIdx : 0u;
	const ThermoMaterialDesc mat = materials[matIdx];
	const engine::physics::thermo::LiquidSpeciesGpu sp =
		( chem.speciesId < params.speciesCount && params.speciesCount > 0u )
			? speciesTable[chem.speciesId]
			: engine::physics::thermo::makeBuiltinLiquidSpecies( chem.speciesId );

	const ThermoSpeciesCoupledOutput out = stepThermoSpeciesPhaseElement(
		st, chem, mat, sp, env, params.globalDtScale, params.blackbodyRadianceScale );
	states[gid] = st;
	chemStates[gid] = chem;
	outputs[gid] = out;
}
