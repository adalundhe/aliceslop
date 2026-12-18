// ============================================================================
// OrraPixelDebuggerAndPsoGovernance.metal — Live Metal 3.1 GPU Kernels
//
// Compiles cleanly under:
//   -std=metal3.1 -fmetal-math-mode=safe -Wall -Werror
//
// Kernels:
//   1. orraPixelDebugShadeAndCaptureKernel :
//        Evaluates multi-lobe surface shading across imageWidth x imageHeight,
//        writes HDR radiance + per-pixel fault flags, and captures the full
//        176-byte PixelDebugCapture struct at (targetPixelX, targetPixelY).
//   2. orraPixelDebugOverlayKernel :
//        Inspects every pixel for IEEE-754 NaN/Inf and physical energy
//        violations, updates live GPU atomic counters, and highlights any
//        faulty pixel in neon magenta (1.0, 0.0, 1.0, 1.0).
//
// 100% engine-generic. Zero project-specific dependencies.
// ============================================================================

#ifndef ORRA_PIXEL_DEBUGGER_AND_PSO_GOVERNANCE_H_INCLUDED
#include "Engine/Shaders/OrraPixelDebuggerAndPsoGovernance.h"
#endif

using namespace metal;
using namespace engine::shaders;

kernel void orraPixelDebugShadeAndCaptureKernel( device const PixelSurfaceInput* surfaceInputs [[buffer( 0 )]],
												 constant PixelDebugCaptureRequest& req [[buffer( 1 )]],
												 device float4* shadedHdrOut [[buffer( 2 )]],
												 device uint32_t* faultMaskOut [[buffer( 3 )]],
												 device PixelDebugCapture* captureOut [[buffer( 4 )]],
												 device PixelOverlayCountersGpu* counters [[buffer( 5 )]],
												 uint2 gid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( gid.x >= req.imageWidth || gid.y >= req.imageHeight ) {
		return;
	}

	const uint32_t idx = gid.y * req.imageWidth + gid.x;
	const PixelSurfaceInput surf = surfaceInputs[idx];
	const PixelDebugCapture cap = dbgEvaluatePixelLayers( surf, req, gid.x, gid.y );

	shadedHdrOut[idx] = float4( cap.finalRadiance.x, cap.finalRadiance.y, cap.finalRadiance.z, 1.0f );
	faultMaskOut[idx] = cap.faultBits;

	if ( gid.x == req.targetPixelX && gid.y == req.targetPixelY ) {
		captureOut[0] = cap;
		metal::atomic_fetch_add_explicit( &counters->capturedHitCount, 1u, metal::memory_order_relaxed );
	}
}

kernel void orraPixelDebugOverlayKernel( device const float4* shadedHdrIn [[buffer( 0 )]],
										 device const uint32_t* faultMaskIn [[buffer( 1 )]],
										 constant PixelDebugCaptureRequest& req [[buffer( 2 )]],
										 device float4* overlayRgbaOut [[buffer( 3 )]],
										 device PixelOverlayCountersGpu* counters [[buffer( 4 )]],
										 uint2 gid [[thread_position_in_grid]],
										 uint2 tgid [[threadgroup_position_in_grid]],
										 uint lid [[thread_index_in_threadgroup]],
										 uint simdLane [[thread_index_in_simdgroup]],
										 uint simdId [[simdgroup_index_in_threadgroup]],
										 uint2 tgDims [[threads_per_threadgroup]] ) {
	_Pragma( "clang fp contract(off)" )
	// Per-SIMD-group reduction staging (supports any 2D TG up to 1024 threads = 32 SIMD groups = 640 B SRAM).
	threadgroup uint3 tgCounts[32];
	threadgroup uint32_t tgFaultLinearMin[32];

	uint32_t localNan = 0u;
	uint32_t localEnergy = 0u;
	uint32_t localHighlight = 0u;
	uint32_t localFaultLinear = 0xFFFFFFFFu;

	if ( gid.x < req.imageWidth && gid.y < req.imageHeight ) {
		const uint32_t idx = gid.y * req.imageWidth + gid.x;
		const float4 hdr = shadedHdrIn[idx];
		const uint32_t mask = faultMaskIn[idx];

		// Independent bit-level IEEE-754 finiteness check catches NaN/Inf from any upstream shader!
		const bool isNanInf = dbgIsNonFiniteBits( hdr.x ) || dbgIsNonFiniteBits( hdr.y ) ||
							  dbgIsNonFiniteBits( hdr.z ) || ( ( mask & 3u ) != 0u );
		const bool isEnergyViolation = ( !isNanInf ) && ( ( mask & 8u ) != 0u );

		if ( isNanInf ) {
			localNan = 1u;
			localFaultLinear = idx;
		}
		if ( isEnergyViolation ) {
			localEnergy = 1u;
			localFaultLinear = idx;
		}

		const bool highlightNan =
			isNanInf &&
			( ( req.highlightFlags & static_cast<uint32_t>( PixelDebugHighlightBit::NanInfMagenta ) ) != 0u );
		const bool highlightEnergy =
			isEnergyViolation &&
			( ( req.highlightFlags & static_cast<uint32_t>( PixelDebugHighlightBit::EnergyViolationMagenta ) ) != 0u );

		if ( highlightNan || highlightEnergy ) {
			localHighlight = 1u;
			// Always emit pure neon magenta (1, 0, 1, 1) so NaN never poisons the diagnostic overlay!
			overlayRgbaOut[idx] = float4( 1.0f, 0.0f, 1.0f, 1.0f );
		} else {
			// Clean pixel: monotonic Reinhard tonemap for readable diagnostic background.
			const float r = dbgDiv( dbgMax( hdr.x, 0.0f ), 1.0f + dbgMax( hdr.x, 0.0f ) );
			const float g = dbgDiv( dbgMax( hdr.y, 0.0f ), 1.0f + dbgMax( hdr.y, 0.0f ) );
			const float b = dbgDiv( dbgMax( hdr.z, 0.0f ), 1.0f + dbgMax( hdr.z, 0.0f ) );
			overlayRgbaOut[idx] = float4( r, g, b, 1.0f );
		}
	}

	// Uniform SIMD -> TG-SRAM reduction: 0 global atomics on clean frames, 256x fewer on faulty frames!
	const uint32_t sgNan = simd_sum( localNan );
	const uint32_t sgEnergy = simd_sum( localEnergy );
	const uint32_t sgHighlight = simd_sum( localHighlight );
	const uint32_t sgFaultLinear = simd_min( localFaultLinear );

	if ( simdLane == 0u ) {
		tgCounts[simdId] = uint3( sgNan, sgEnergy, sgHighlight );
		tgFaultLinearMin[simdId] = sgFaultLinear;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lid == 0u ) {
		// Exact analytical totalPixelsEvaluated = width * height (1 store/frame vs 8.29M atomics at 4K!).
		if ( tgid.x == 0u && tgid.y == 0u ) {
			metal::atomic_store_explicit( &counters->totalPixelsEvaluated, req.imageWidth * req.imageHeight,
										  metal::memory_order_relaxed );
		}

		const uint32_t simdGroups = ( tgDims.x * tgDims.y + 31u ) / 32u;
		uint3 sumCnt = uint3( 0u );
		uint32_t minFaultLinear = 0xFFFFFFFFu;
		for ( uint32_t s = 0u; s < simdGroups; ++s ) {
			sumCnt += tgCounts[s];
			minFaultLinear = min( minFaultLinear, tgFaultLinearMin[s] );
		}
		if ( sumCnt.x != 0u ) {
			metal::atomic_fetch_add_explicit( &counters->nanInfPixelCount, sumCnt.x, metal::memory_order_relaxed );
		}
		if ( sumCnt.y != 0u ) {
			metal::atomic_fetch_add_explicit( &counters->energyViolationPixelCount, sumCnt.y,
											  metal::memory_order_relaxed );
		}
		if ( sumCnt.z != 0u ) {
			metal::atomic_fetch_add_explicit( &counters->highlightedMagentaPixelCount, sumCnt.z,
											  metal::memory_order_relaxed );
		}
		if ( minFaultLinear != 0xFFFFFFFFu ) {
			// Single atomic min over row-major linear index (y * width + x) guarantees an actual fault pixel!
			metal::atomic_fetch_min_explicit( &counters->firstFaultLinearIdx, minFaultLinear,
											  metal::memory_order_relaxed );
		}
	}
}
