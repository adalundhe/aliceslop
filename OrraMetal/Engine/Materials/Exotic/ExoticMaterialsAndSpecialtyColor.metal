// Metal 3.1 Compute Kernels for Exotic/Structural/Biological Materials,
// White-Furnace Energy Conservation Verification, Historical Film Emulsions,
// and Machado (2009) CVD Simulation / Perceptual Daltonization Accessibility.

#ifndef ORRA_ENGINE_MATERIALS_EXOTIC_AND_SPECIALTY_COLOR_H
#include "ExoticMaterialsAndSpecialtyColor.h"
#endif

using namespace metal;
using namespace engine::materials::exotic;

kernel void exoticMaterialBrdfBatchKernel( constant ExoticBatchUniforms& u [[buffer( 0 )]],
										   device const ExoticMaterialDesc* materials [[buffer( 1 )]],
										   device const ExoticMaterialSampleInput* inputs [[buffer( 2 )]],
										   device ExoticMaterialEval* outputs [[buffer( 3 )]],
										   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.count ) {
		return;
	}
	const ExoticMaterialSampleInput sample = inputs[gid];
	if ( sample.materialIndex >= u.materialCount ) {
		ExoticMaterialEval invalid{};
		invalid.brdfAndEnergyBound = float4( 0.0f );
		invalid.emissiveAndPeakLambda = float4( 0.0f );
		invalid.diagnostics = float4( 0.0f );
		outputs[gid] = invalid;
		return;
	}
	outputs[gid] = evaluateExoticMaterial( materials[sample.materialIndex], sample );
}

kernel void exoticMaterialWhiteFurnaceKernel( constant ExoticBatchUniforms& u [[buffer( 0 )]],
											  device const ExoticMaterialDesc* materials [[buffer( 1 )]],
											  device const ExoticWhiteFurnaceQuery* queries [[buffer( 2 )]],
											  device ExoticWhiteFurnaceResult* outputs [[buffer( 3 )]],
											  uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.count ) {
		return;
	}
	const ExoticWhiteFurnaceQuery q = queries[gid];
	if ( q.materialIndex >= u.materialCount ) {
		ExoticWhiteFurnaceResult invalid{};
		invalid.directionalAlbedoAndMax = float4( 0.0f );
		invalid.stats = float4( 0.0f, q.cosThetaV, 0.0f, 1.0f );
		outputs[gid] = invalid;
		return;
	}
	outputs[gid] = integrateExoticWhiteFurnace( materials[q.materialIndex], q );
}

kernel void historicalFilmEmulsionBatchKernel( constant FilmBatchUniforms& u [[buffer( 0 )]],
											   device const FilmSampleInput* inputs [[buffer( 1 )]],
											   device FilmSampleOutput* outputs [[buffer( 2 )]],
											   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.count ) {
		return;
	}
	outputs[gid] = evaluateHistoricalFilmProcess( u.params, inputs[gid] );
}

kernel void cvdAccessibilityBatchKernel( constant CvdBatchUniforms& u [[buffer( 0 )]],
										 device const float4* inColors [[buffer( 1 )]],
										 device CvdSampleOutput* outputs [[buffer( 2 )]],
										 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.count ) {
		return;
	}
	outputs[gid] = evaluateCvdAccessibility( u.params, inColors[gid].xyz );
}
