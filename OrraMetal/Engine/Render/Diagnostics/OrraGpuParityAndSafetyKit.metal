// ============================================================================
// OrraGpuParityAndSafetyKit.metal — Live Metal 3.1 Verification Kernels
//
// Compiles cleanly under:
//   -std=metal3.1 -fmetal-math-mode=safe -Wall -Werror
//
// Kernels:
//   1. orraSharedMathParityKernel : Verifies canonical FMA-safe 2D edge
//      anti-symmetry, precise math wrappers, Duff 2017 ONB, and lock-free
//      64-bit carry-propagating atomic add across > 2^32 sums.
//   2. orraGpuDiagTrapKernel      : Deliberately triggers ORRA_GPU_CHECK_FINITE
//      on a planted NaN at (nanThreadX, nanThreadY, 0) and ORRA_GPU_ASSERT on
//      an out-of-bounds index at (assertThreadX, assertThreadY, 0).
//   3. orraStagingArenaReadKernel : Reads stamped staging payload at the bound
//      256-byte-aligned buffer offset to prove back-to-back pre-commit encodes
//      preserve distinct inputs with zero clobbering.
//   4. orraDualQueueOpKernel      : Deterministic affine compute kernel for
//      live dual-queue MTLEvent synchronization & retry-epoch verification.
// ============================================================================

#ifndef ORRA_SHARED_MATH_H_INCLUDED
#include "Engine/Render/Diagnostics/OrraSharedMath.h"
#endif

using namespace metal;
using namespace engine::render::diag;

kernel void orraSharedMathParityKernel( device const SharedMathParityInput* inputs [[buffer( 0 )]],
										device SharedMathParityOutput* outputs [[buffer( 1 )]],
										device GpuAtomicU64ResultGpu* accumU64 [[buffer( 2 )]],
										constant uint32_t& count [[buffer( 3 )]],
										uint gid [[thread_position_in_grid]] ) {
	if ( gid >= count ) {
		return;
	}
	const SharedMathParityInput inVal = inputs[gid];
	outputs[gid] = orraEvalSharedMathParity( inVal );
	orraAtomicAddU64( &accumU64->lo, &accumU64->hi, static_cast<uint64_t>( inVal.atomicDelta ) );
}

kernel void orraGpuDiagTrapKernel( constant GpuDiagTrapUniforms& u [[buffer( 0 )]],
								   device GpuDiagRingHeaderGpu* diagHdr [[buffer( 1 )]],
								   device GpuDiagEvent* diagEvents [[buffer( 2 )]],
								   device float* outValues [[buffer( 3 )]],
								   uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= u.width || tid.y >= u.height ) {
		return;
	}
	const uint32_t flatIdx = tid.y * u.width + tid.x;
	float val = static_cast<float>( flatIdx ) * 0.25f + 1.0f;

	if ( tid.x == u.nanThreadX && tid.y == u.nanThreadY && tid.z == 0u ) {
		val = as_type<float>( 0x7FC00000u );
	}
	const bool isFin = ORRA_GPU_CHECK_FINITE( diagHdr, diagEvents, val, u.fileId, tid );

	uint32_t probeIdx = flatIdx;
	if ( tid.x == u.assertThreadX && tid.y == u.assertThreadY && tid.z == 0u ) {
		probeIdx = u.bufferLimit + 17u;
	}
	const float probeF = static_cast<float>( probeIdx );
	const float limitF = static_cast<float>( u.bufferLimit );
	const bool inRange = ORRA_GPU_ASSERT( diagHdr, diagEvents, probeIdx < u.bufferLimit, u.fileId, 1001u, tid, probeF, limitF );

	outValues[flatIdx] = ( isFin && inRange ) ? val : -1.0f;
}

kernel void orraStagingArenaReadKernel( device const StagingArenaSamplePayload* payload [[buffer( 0 )]],
										device float* outStamped [[buffer( 1 )]],
										uint gid [[thread_position_in_grid]] ) {
	if ( gid >= payload->elementCount ) {
		return;
	}
	outStamped[gid] = payload->stampedValue;
}

kernel void orraDualQueueOpKernel( constant DualQueueOpUniforms& u [[buffer( 0 )]],
								   device const float* inputBuf [[buffer( 1 )]],
								   device float* outputBuf [[buffer( 2 )]],
								   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.count ) {
		return;
	}
	outputBuf[gid] = metal::precise::fma( inputBuf[gid], u.scale, u.bias );
}
