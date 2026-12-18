// ============================================================================
// WaveOpticsLensesAndPhotochemicalSensor.metal
// Metal 3.1 Compute Kernels for Cinema Frontier Lane 1:
//   1. opticsTraceSpectralGhosts            (1D) - Abeles thin-film AR & 2-bounce polychromatic ghosts
//   2. opticsEvalSpecialtyCocAndMumps       (1D) - Scheimpflug, Split-Diopter, Macro, Mumps, Petzval, Malus
//   3. sensorApplyRollingShutterAndPhotochem(2D) - Rolling shutter skew, flash banding, halation, grain, print
// ============================================================================

#include <metal_stdlib>
#ifndef ORRA_CINEMA_FRONTIER_WAVE_OPTICS_LENSES_AND_PHOTOCHEMICAL_SENSOR_H
#include "Engine/Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.h"
#endif

using namespace metal;
using namespace engine::camera::cinema_frontier;

// ----------------------------------------------------------------------------
// Kernel 1: Wave-Optics 2-Bounce Spectral Ghost & Thin-Film AR Coating Tracer
// ----------------------------------------------------------------------------
kernel void opticsTraceSpectralGhosts( const device LensElementCoatingGpu* elements [[buffer( 0 )]],
									   const device SpectralEmitterGpu* emitters [[buffer( 1 )]],
									   device SpectralGhostSpotGpu* outSpots [[buffer( 2 )]],
									   constant SpectralGhostTraceUniforms& uniforms [[buffer( 3 )]],
									   uint gid [[thread_position_in_grid]] ) {
	const SpectralGhostTraceUniforms lU = uniforms;
	const uint pairCount = ghostPairCountForElements( lU.elementCount );
	if ( pairCount == 0u || lU.emitterCount == 0u ) {
		return;
	}
	const uint candidateTotal = lU.emitterCount * pairCount;
	const uint totalSpots = candidateTotal < lU.maxOutputSpots ? candidateTotal : lU.maxOutputSpots;
	if ( gid >= totalSpots ) {
		return;
	}
	const uint emitterIdx = gid / pairCount;
	const uint pairIdx = gid - emitterIdx * pairCount;
	uint surfI = 1u;
	uint surfJ = 0u;
	decodeGhostBouncePair( pairIdx, surfI, surfJ );
	const SpectralEmitterGpu lEmit = emitters[emitterIdx];
	outSpots[gid] = evalSpectralGhostSpot( elements, lU.elementCount, lEmit, surfI, surfJ, lU );
}

// ----------------------------------------------------------------------------
// Kernel 2: Specialty Cinema Lenses (Scheimpflug, Split-Diopter, Macro, Mumps,
//           Petzval Field Curvature, Swirl, Cat's-Eye, Malus Polarizer & Contamination)
// ----------------------------------------------------------------------------
kernel void opticsEvalSpecialtyCocAndMumps( const device SpecialtyOpticsQueryGpu* queries [[buffer( 0 )]],
											device SpecialtyOpticsSampleGpu* outSamples [[buffer( 1 )]],
											constant SpecialtyLensParamsGpu& params [[buffer( 2 )]],
											constant SpecialtyOpticsDispatchUniforms& dispatch [[buffer( 3 )]],
											uint gid [[thread_position_in_grid]] ) {
	const SpecialtyOpticsDispatchUniforms lD = dispatch;
	if ( gid >= lD.sampleCount ) {
		return;
	}
	const SpecialtyOpticsQueryGpu lQ = queries[gid];
	const SpecialtyLensParamsGpu lP = params;
	outSamples[gid] = evalSpecialtyLensSample( lQ, lP, lD );
}

// ----------------------------------------------------------------------------
// Kernel 3: Physical Rolling/Rotary Shutter Skew, Partial-Frame Flash Banding,
//           Analog Darkroom Photochemistry & Digital Sensor Artifacts
// ----------------------------------------------------------------------------
kernel void sensorApplyRollingShutterAndPhotochem( const device float4* hdrIn [[buffer( 0 )]],
												   device float4* rgbaOut [[buffer( 1 )]],
												   const device RollingShutterFlashGpu* flashes [[buffer( 2 )]],
												   constant DarkroomPhotochemUniforms& uniforms [[buffer( 3 )]],
												   uint2 tid [[thread_position_in_grid]] ) {
	const DarkroomPhotochemUniforms lU = uniforms;
	if ( tid.x >= lU.viewportDims.x || tid.y >= lU.viewportDims.y ) {
		return;
	}
	const uint idx = tid.y * lU.viewportDims.x + tid.x;
	rgbaOut[idx] = evalRollingShutterAndPhotochemPixel( tid.x, tid.y, hdrIn, flashes, lU );
}
