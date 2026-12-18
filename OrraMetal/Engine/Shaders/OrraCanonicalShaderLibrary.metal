// ============================================================================
// OrraCanonicalShaderLibrary.metal — Metal 3.1 Compute Kernels for All 64
// Composable Canonical Shader Feature Cartridges
//
// Compiles cleanly under `-std=metal3.1 -Wall -Werror` with
// `_Pragma("clang fp contract(off)")` parity matching C++20 CPU evaluators.
// ============================================================================

#ifndef ORRA_ENGINE_SHADERS_CANONICAL_SHADER_LIBRARY_H
#include "OrraCanonicalShaderLibrary.h"
#endif

using namespace metal;
using namespace engine::shaders;

kernel void orraCanonicalCartridgeEvalKernel( constant CartridgeBatchUniforms& u [[buffer( 0 )]],
											  device const CanonicalCartridgeParams* cartridges [[buffer( 1 )]],
											  device const CartridgeEvalInput* inputs [[buffer( 2 )]],
											  device CartridgeEvalOutput* outputs [[buffer( 3 )]],
											  uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.count ) {
		return;
	}
	const CartridgeEvalInput sample = inputs[gid];
	if ( sample.cartridgeIndex >= u.cartridgeCount ) {
		CartridgeEvalOutput invalid;
		invalid.brdfAndEnergyBound = float4( 0.0f );
		invalid.emissiveAndSensor = float4( 0.0f );
		invalid.normalPerturbAndAo = float4( 0.0f, 0.0f, 1.0f, 1.0f );
		invalid.diagnostics = float4( 0.0f );
		outputs[gid] = invalid;
		return;
	}
	outputs[gid] = evaluateCanonicalCartridgeCore( cartridges[sample.cartridgeIndex], sample );
}

kernel void orraCanonicalCartridgeWhiteFurnaceKernel( constant CartridgeBatchUniforms& u [[buffer( 0 )]],
													  device const CanonicalCartridgeParams* cartridges [[buffer( 1 )]],
													  device const CartridgeWhiteFurnaceQuery* queries [[buffer( 2 )]],
													  device CartridgeWhiteFurnaceResult* outputs [[buffer( 3 )]],
													  uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.count ) {
		return;
	}
	const CartridgeWhiteFurnaceQuery q = queries[gid];
	if ( q.cartridgeIndex >= u.cartridgeCount ) {
		CartridgeWhiteFurnaceResult invalid;
		invalid.directionalAlbedoAndMax = float4( 0.0f );
		invalid.stats = float4( 0.0f, q.cosThetaV, 0.0f, 1.0f );
		outputs[gid] = invalid;
		return;
	}
	outputs[gid] = integrateCartridgeWhiteFurnace( cartridges[q.cartridgeIndex], q );
}

kernel void orraCanonicalCartridgeReciprocityKernel( constant CartridgeBatchUniforms& u [[buffer( 0 )]],
													 device const CanonicalCartridgeParams* cartridges [[buffer( 1 )]],
													 device const CartridgeEvalInput* inputs [[buffer( 2 )]],
													 device CartridgeReciprocityResult* outputs [[buffer( 3 )]],
													 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.count ) {
		return;
	}
	const CartridgeEvalInput sample = inputs[gid];
	if ( sample.cartridgeIndex >= u.cartridgeCount ) {
		CartridgeReciprocityResult invalid;
		invalid.brdfVLAndMaxDiff = float4( 0.0f );
		invalid.brdfLVAndValid = float4( 0.0f );
		outputs[gid] = invalid;
		return;
	}
	outputs[gid] = evaluateCartridgeReciprocity( cartridges[sample.cartridgeIndex], sample );
}
