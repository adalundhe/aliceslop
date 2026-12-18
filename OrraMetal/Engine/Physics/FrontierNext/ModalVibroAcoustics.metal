#include <metal_stdlib>
#ifndef ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_MODAL_VIBRO_ACOUSTICS_H
#include "ModalVibroAcoustics.h"
#endif

using namespace metal;
using namespace engine::physics::frontier;
using namespace engine::physics::frontier::modal_detail;

// ============================================================================
// ModalVibroAcoustics.metal — Metal 3.1 Compute Kernels
//
// Compiles cleanly under:
//   -std=metal3.1 -Wall -Werror
//
// Kernels:
//   1. modalAdvanceModesBlockKernel  : 2D dispatch (localMode, bodyIdx)
//      advancing complex-phasor modal oscillators under external acoustic
//      pressure waves (thunder, blast, resonant tone).
//   2. modalReduceBodiesBlockKernel  : 1D dispatch (bodyIdx) performing
//      deterministic ascending-order modal audio mixing, total strain energy
//      tracking, and sympathetic acoustic shatter triggering.
// ============================================================================

kernel void modalAdvanceModesBlockKernel( device const ModalBodyDescGpu* bodies [[buffer( 0 )]],
										  device const ModalModeGpu* modes [[buffer( 1 )]],
										  device ModalOscillatorStateGpu* states [[buffer( 2 )]],
										  device const float* pressureWavePa [[buffer( 3 )]],
										  device float* outModeAudioScratch [[buffer( 4 )]],
										  device float* outModeEnergyScratch [[buffer( 5 )]],
										  constant ModalDispatchParamsGpu& params [[buffer( 6 )]],
										  uint2 tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	modalAdvanceSingleModeBlock( tid.y, tid.x, params, bodies, modes, states, pressureWavePa,
								 outModeAudioScratch, outModeEnergyScratch );
}

kernel void modalReduceBodiesBlockKernel( device const ModalBodyDescGpu* bodies [[buffer( 0 )]],
										  device const ModalOscillatorStateGpu* states [[buffer( 1 )]],
										  device const float* modeAudioScratch [[buffer( 2 )]],
										  device const float* modeEnergyScratch [[buffer( 3 )]],
										  device float* outBodyAudio [[buffer( 4 )]],
										  device float* outBodyEnergy [[buffer( 5 )]],
										  device ModalBodyStatusGpu* statuses [[buffer( 6 )]],
										  constant ModalDispatchParamsGpu& params [[buffer( 7 )]],
										  uint bid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	modalReduceSingleBodyBlock( bid, params, bodies, states, modeAudioScratch, modeEnergyScratch,
								outBodyAudio, outBodyEnergy, statuses );
}
