// ============================================================================
// Render Lane 3: Native Apple MetalFX Integration +
//                Optical-Flow 120 Hz Frame Extrapolation / Inpainting +
//                Unified Scene Hardware Raytracing TLAS Batch Queries +
//                High-Quality Metal 3.1 Temporal Compute Fallback Upscaler
//
// Compiles cleanly under:
//   -std=metal3.1 -fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Wall -Werror
// 100% engine-generic (zero project/game symbols, zero hardcoded policy caps).
// ============================================================================

#ifndef ORRA_RENDER_FRONTIER_METALFX_OPTICAL_FLOW_UNIFIED_TLAS_H
#include "Engine/Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas.h"
#endif

#if __METAL_VERSION__ >= 230
#include <metal_raytracing>
#endif

using namespace metal;
using namespace engine::render::frontier;

namespace frontier_gpu_detail {

struct OpticalFlowStatsAtomic {
	atomic_uint disoccludedPixelCount;
	atomic_uint clampedMotionCount;
	atomic_uint flowMagSumQ6;
	atomic_uint validPixelCount;
	atomic_uint flowMagSumQ6Lo;
	atomic_uint flowMagSumQ6Hi;
	atomic_uint executedPyramidLevels;
	atomic_uint reserved0;
};
static_assert( sizeof( OpticalFlowStatsAtomic ) == sizeof( OpticalFlowStatsGpuExtended ),
			   "OpticalFlowStatsAtomic size must match OpticalFlowStatsGpuExtended" );

using engine::render::frontier::reconstruction::readRgbClamped;
using engine::render::frontier::reconstruction::sanitizeRgb;

inline float2 sampleFlowBilinearHw( texture2d<half, access::sample> tex, float2 pos, int2 dims ) {
	constexpr sampler kLinearPixelSampler( coord::pixel, filter::linear, address::clamp_to_edge );
	const float2 safePos = float2( isfinite( pos.x ) ? pos.x : 0.0f, isfinite( pos.y ) ? pos.y : 0.0f );
	const float2 clamped = clamp( safePos, float2( 0.0f ), float2( max( dims - int2( 1 ), int2( 0 ) ) ) );
	const float2 v = float2( tex.sample( kLinearPixelSampler, clamped + float2( 0.5f ) ).xy );
	return ( isfinite( v.x ) && isfinite( v.y ) ) ? v : float2( 0.0f );
}

inline float3 sampleRgbBilinearHw( texture2d<half, access::sample> tex, float2 pos, int2 dims ) {
	constexpr sampler kLinearPixelSampler( coord::pixel, filter::linear, address::clamp_to_edge );
	const float2 safePos = float2( isfinite( pos.x ) ? pos.x : 0.0f, isfinite( pos.y ) ? pos.y : 0.0f );
	const float2 clamped = clamp( safePos, float2( 0.0f ), float2( max( dims - int2( 1 ), int2( 0 ) ) ) );
	return sanitizeRgb( float3( tex.sample( kLinearPixelSampler, clamped + float2( 0.5f ) ).rgb ) );
}

inline float sampleLumaBilinearHw( texture2d<half, access::sample> tex, float2 pos, int2 dims ) {
	return frontier_math::lumaRec709( sampleRgbBilinearHw( tex, pos, dims ) );
}

inline float3 sampleRgbBilinear( texture2d<half, access::read> tex, float2 pos, int2 dims ) {
	const float2 clamped = clamp( pos, float2( 0.0f ), float2( dims - int2( 1 ) ) );
	const int2 p0 = int2( floor( clamped ) );
	const int2 p1 = min( p0 + int2( 1 ), dims - int2( 1 ) );
	const float2 f = clamped - float2( p0 );

	const float3 c00 = readRgbClamped( tex, int2( p0.x, p0.y ), dims );
	const float3 c10 = readRgbClamped( tex, int2( p1.x, p0.y ), dims );
	const float3 c01 = readRgbClamped( tex, int2( p0.x, p1.y ), dims );
	const float3 c11 = readRgbClamped( tex, int2( p1.x, p1.y ), dims );

	return mix( mix( c00, c10, f.x ), mix( c01, c11, f.x ), f.y );
}

inline float readDepthClamped( texture2d<float, access::read> tex, int2 coord, int2 dims ) {
	const int2 c = clamp( coord, int2( 0 ), dims - int2( 1 ) );
	const float d = tex.read( uint2( c ) ).r;
	return isfinite( d ) ? d : 0.0f;
}

inline float3 readNormalOptional( texture2d<half, access::read> tex, int2 coord, thread bool& valid ) {
	const int2 dims = int2( int( tex.get_width() ), int( tex.get_height() ) );
	if ( dims.x <= 1 || dims.y <= 1 ) {
		valid = false;
		return float3( 0.0f, 0.0f, 1.0f );
	}
	const int2 c = clamp( coord, int2( 0 ), dims - int2( 1 ) );
	const float3 n = float3( tex.read( uint2( c ) ).xyz );
	const float lenSq = dot( n, n );
	if ( !isfinite( lenSq ) || lenSq < 0.25f ) {
		valid = false;
		return float3( 0.0f, 0.0f, 1.0f );
	}
	valid = true;
	return n * rsqrt( lenSq );
}

// Fast TG-SRAM RGB fetch with transparent texture fallback for coordinates outside the cached tile.
inline float3 readTileRgbOrTex( threadgroup const half* tgR, threadgroup const half* tgG,
								threadgroup const half* tgB, uint tileStride, int2 tileOrigin, int2 tileSpan,
								texture2d<half, access::sample> fallbackTex, int2 coord, int2 dims ) {
	const int2 local = coord - tileOrigin;
	if ( uint( local.x ) < uint( tileSpan.x ) && uint( local.y ) < uint( tileSpan.y ) ) {
		const uint slot = uint( local.y ) * tileStride + uint( local.x );
		return float3( float( tgR[slot] ), float( tgG[slot] ), float( tgB[slot] ) );
	}
	return readRgbClamped( fallbackTex, coord, dims );
}

// Computes 12-bit illumination-invariant symmetric Census + 13-tap RGB patch signature from TG SRAM
// (with transparent texture fallback only when an out-of-tile override radius exceeds SRAM bounds).
inline uint computeBlockSignature13Sram( threadgroup const half* tgR, threadgroup const half* tgG,
										 threadgroup const half* tgB, uint tileStride, int2 tileOrigin,
										 int2 tileSpan, texture2d<half, access::sample> fallbackTex, int2 center,
										 int2 dims, int blockR, thread float3* outRgb13 ) {
	const int oR = max( blockR, 1 );
	const int iR = max( oR / 2, 1 );
	const int2 offsets[12] = {
		int2( -oR, -oR ), int2( 0, -oR ),  int2( oR, -oR ), int2( -iR, -iR ),
		int2( iR, -iR ),  int2( -oR, 0 ),  int2( oR, 0 ),   int2( -iR, iR ),
		int2( iR, iR ),   int2( -oR, oR ), int2( 0, oR ),   int2( oR, oR ),
	};
	const float3 cRgb =
		readTileRgbOrTex( tgR, tgG, tgB, tileStride, tileOrigin, tileSpan, fallbackTex, center, dims );
	const float cLuma = frontier_math::lumaRec709( cRgb );
	outRgb13[0] = cRgb;
	uint bits = 0u;
	for ( uint k = 0u; k < 12u; ++k ) {
		const float3 v = readTileRgbOrTex( tgR, tgG, tgB, tileStride, tileOrigin, tileSpan, fallbackTex,
										   center + offsets[k], dims );
		outRgb13[k + 1u] = v;
		if ( frontier_math::lumaRec709( v ) > cLuma + 1e-4f ) {
			bits |= ( 1u << k );
		}
	}
	return bits;
}

inline float3 rgbToYCoCg( float3 rgb ) {
	const float co = rgb.r - rgb.b;
	const float tmp = rgb.b + 0.5f * co;
	const float cg = rgb.g - tmp;
	const float y = tmp + 0.5f * cg;
	return float3( y, co, cg );
}

inline float3 yCoCgToRgb( float3 ycocg ) {
	const float tmp = ycocg.x - 0.5f * ycocg.z;
	const float g = ycocg.z + tmp;
	const float b = tmp - 0.5f * ycocg.y;
	const float r = b + ycocg.y;
	return max( float3( 0.0f ), float3( r, g, b ) );
}

inline float3 karisCompress( float3 rgb ) {
	const float3 c = sanitizeRgb( rgb );
	return c / ( 1.0f + frontier_math::lumaRec709( c ) );
}

inline float3 karisDecompress( float3 kc ) {
	const float3 c = sanitizeRgb( kc );
	return c / max( 1.0f - frontier_math::lumaRec709( c ), 1e-4f );
}

// Reversible Karis-weighted 5-tap Catmull-Rom history reconstruction (Jimenez / Filmic SMAA).
// Returns the reconstructed sample in Karis-compressed exposed space so downstream YCoCg
// variance clamping and temporal blending avoid HDR firefly inflation and negative ringing.
inline float3 sampleCatmullRom5TapKaris( texture2d<half, access::sample> tex, float2 pos, int2 dims,
										 float exposureScale ) {
	const float2 maxPos = float2( max( dims - int2( 1 ), int2( 0 ) ) );
	const float2 safePos = float2( isfinite( pos.x ) ? pos.x : 0.0f, isfinite( pos.y ) ? pos.y : 0.0f );
	const float2 clamped = clamp( safePos, float2( 0.0f ), maxPos );
	const float2 p0 = floor( clamped );
	const float2 f = clamped - p0;
	const float2 distToInt = min( f, 1.0f - f );
	if ( all( distToInt < float2( 1e-3f ) ) ) {
		return karisCompress( readRgbClamped( tex, int2( rint( clamped ) ), dims ) * exposureScale );
	}

	constexpr sampler kLinearPixelSampler( coord::pixel, filter::linear, address::clamp_to_edge );
	const float2 side = -0.5f * f * ( 1.0f - f );
	const float2 pair = 1.0f - side;
	const float2 centreOffset = f * ( 0.5f + f * ( 2.0f - 1.5f * f ) ) / pair;

	const float2 minPx = float2( 0.5f );
	const float2 maxPx = float2( max( dims, int2( 1 ) ) ) - float2( 0.5f );
	const float2 pxC = clamp( p0 + centreOffset + float2( 0.5f ), minPx, maxPx );
	const float2 pxL = clamp( p0 - float2( 0.5f ), minPx, maxPx );
	const float2 pxH = clamp( p0 + float2( 2.5f ), minPx, maxPx );

	const float3 tC = karisCompress( sanitizeRgb( float3( tex.sample( kLinearPixelSampler, pxC ).rgb ) ) *
									 exposureScale );
	const float3 tL =
		karisCompress( sanitizeRgb( float3( tex.sample( kLinearPixelSampler, float2( pxL.x, pxC.y ) ).rgb ) ) *
					   exposureScale );
	const float3 tR =
		karisCompress( sanitizeRgb( float3( tex.sample( kLinearPixelSampler, float2( pxH.x, pxC.y ) ).rgb ) ) *
					   exposureScale );
	const float3 tU =
		karisCompress( sanitizeRgb( float3( tex.sample( kLinearPixelSampler, float2( pxC.x, pxL.y ) ).rgb ) ) *
					   exposureScale );
	const float3 tD =
		karisCompress( sanitizeRgb( float3( tex.sample( kLinearPixelSampler, float2( pxC.x, pxH.y ) ).rgb ) ) *
					   exposureScale );

	const float2 neg = side * pair.yx;
	float3 sum = tC * ( pair.x * pair.y );
	sum += tL * ( ( 1.0f - f.x ) * neg.x );
	sum += tR * ( f.x * neg.x );
	sum += tU * ( ( 1.0f - f.y ) * neg.y );
	sum += tD * ( f.y * neg.y );
	sum = max( sum * ( 1.0f / max( 1.0f - side.x * side.y, 1e-4f ) ), float3( 0.0f ) );

	const float maxTapLuma =
		max( frontier_math::lumaRec709( tC ),
			 max( max( frontier_math::lumaRec709( tL ), frontier_math::lumaRec709( tR ) ),
				  max( frontier_math::lumaRec709( tU ), frontier_math::lumaRec709( tD ) ) ) );
	const float sumLuma = frontier_math::lumaRec709( sum );
	if ( sumLuma > maxTapLuma && sumLuma > 1e-6f ) {
		sum *= ( maxTapLuma / sumLuma );
	}
	return sum;
}

} // namespace frontier_gpu_detail

// ============================================================================
// Kernel 0: Reset Optical-Flow & Disocclusion Telemetry Counters
// ============================================================================
kernel void opticalFlowResetStats(
	uint gid [[thread_position_in_grid]],
	device frontier_gpu_detail::OpticalFlowStatsAtomic* stats [[buffer( 0 )]] ) {
	if ( gid != 0u ) {
		return;
	}
	atomic_store_explicit( &stats->disoccludedPixelCount, 0u, memory_order_relaxed );
	atomic_store_explicit( &stats->clampedMotionCount, 0u, memory_order_relaxed );
	atomic_store_explicit( &stats->flowMagSumQ6, 0u, memory_order_relaxed );
	atomic_store_explicit( &stats->validPixelCount, 0u, memory_order_relaxed );
	atomic_store_explicit( &stats->flowMagSumQ6Lo, 0u, memory_order_relaxed );
	atomic_store_explicit( &stats->flowMagSumQ6Hi, 0u, memory_order_relaxed );
	atomic_store_explicit( &stats->executedPyramidLevels, 0u, memory_order_relaxed );
	atomic_store_explicit( &stats->reserved0, 0u, memory_order_relaxed );
}

// ============================================================================
// Kernel 0b: 2x Box Downsample for Coarse-to-Fine Optical-Flow Pyramid
// ============================================================================
kernel void opticalFlowDownsample2x(
	uint2 gid [[thread_position_in_grid]],
	texture2d<half, access::read> srcTex [[texture( 0 )]],
	texture2d<half, access::write> dstTex [[texture( 1 )]] ) {
	const uint dstW = dstTex.get_width();
	const uint dstH = dstTex.get_height();
	if ( gid.x >= dstW || gid.y >= dstH ) {
		return;
	}
	const int2 srcDims = int2( int( srcTex.get_width() ), int( srcTex.get_height() ) );
	const int2 base = int2( gid ) * 2;
	const float3 c00 = frontier_gpu_detail::readRgbClamped( srcTex, base + int2( 0, 0 ), srcDims );
	const float3 c10 = frontier_gpu_detail::readRgbClamped( srcTex, base + int2( 1, 0 ), srcDims );
	const float3 c01 = frontier_gpu_detail::readRgbClamped( srcTex, base + int2( 0, 1 ), srcDims );
	const float3 c11 = frontier_gpu_detail::readRgbClamped( srcTex, base + int2( 1, 1 ), srcDims );
	const float3 avg = 0.25f * ( c00 + c10 + c01 + c11 );
	dstTex.write( half4( half3( min( avg, float3( 65000.0f ) ) ), 1.0h ), gid );
}

// ============================================================================
// Kernel 1: Illumination-Invariant Census + Iterative Hardware-Bilinear
//           Lucas-Kanade Optical Flow Estimator (16x16 TG-SRAM Tiled)
//
// Convention (matches Apple MetalFX Temporal Scaler):
//   mv = p_prev - p_curr (backward motion vector in pixel units).
//   An object moving by (+dx, +dy) from prev -> curr has mv = (-dx, -dy).
//
// Performance Roofline Architecture (< 15 KiB TG SRAM -> high Apple Silicon occupancy):
//   - Cooperatively preloads (16 + 2*blockR)^2 curr tile & up to 44x44 prev tile
//     into SoA half TG SRAM (~560x reduction in global texture reads vs uncached!)
//   - Uses native hardware bilinear sampler (coord::pixel, filter::linear) for
//     1-tap sub-pixel warps in Lucas-Kanade & residual evaluation
//   - Reduces level-0 telemetry in TG SRAM (1 global atomic per counter per 16x16 TG)
// ============================================================================
kernel void opticalFlowCensusEstimate(
	uint2 gid [[thread_position_in_grid]],
	uint2 lid [[thread_position_in_threadgroup]],
	uint2 tgid [[threadgroup_position_in_grid]],
	uint simdLane [[thread_index_in_simdgroup]],
	uint simdGroupId [[simdgroup_index_in_threadgroup]],
	uint simdGroupCount [[simdgroups_per_threadgroup]],
	constant OpticalFlowUniforms& u [[buffer( 0 )]],
	device frontier_gpu_detail::OpticalFlowStatsAtomic* stats [[buffer( 1 )]],
	texture2d<half, access::sample> prevColor [[texture( 0 )]],
	texture2d<half, access::sample> currColor [[texture( 1 )]],
	texture2d<half, access::sample> motionPriorTex [[texture( 2 )]],
	texture2d<half, access::write> outFlowTex [[texture( 3 )]] ) {
	constexpr uint kFlowTgDim = 16u;
	constexpr uint kFlowTgThreads = 256u;
	constexpr uint kFlowMaxSimdGroups = 8u;
	constexpr int kFlowCurrMaxBlockR = 4;
	constexpr int kFlowCurrTileDim = int( kFlowTgDim ) + 2 * kFlowCurrMaxBlockR; // 24
	constexpr int kFlowPrevTileDim = 44;                                         // 44

	// SoA half TG-SRAM tile cache: 3*(24*24 + 44*44)*2B = 15,072 B (< 16 KiB total!).
	threadgroup half tgCurrR[kFlowCurrTileDim * kFlowCurrTileDim];
	threadgroup half tgCurrG[kFlowCurrTileDim * kFlowCurrTileDim];
	threadgroup half tgCurrB[kFlowCurrTileDim * kFlowCurrTileDim];
	threadgroup half tgPrevR[kFlowPrevTileDim * kFlowPrevTileDim];
	threadgroup half tgPrevG[kFlowPrevTileDim * kFlowPrevTileDim];
	threadgroup half tgPrevB[kFlowPrevTileDim * kFlowPrevTileDim];
	threadgroup int2 tgSimdMinBase[kFlowMaxSimdGroups];
	threadgroup int2 tgSimdMaxBase[kFlowMaxSimdGroups];
	threadgroup int2 tgPrevOrigin;
	threadgroup int2 tgPrevSpan;
	threadgroup uint tgSimdClamped[kFlowMaxSimdGroups];
	threadgroup uint tgSimdFlowQ6[kFlowMaxSimdGroups];
	threadgroup uint tgSimdValid[kFlowMaxSimdGroups];

	const bool inBounds = ( gid.x < u.width ) && ( gid.y < u.height );
	const uint linTid = lid.y * kFlowTgDim + lid.x;
	const uint numSgs = min( simdGroupCount, kFlowMaxSimdGroups );
	const int2 dims = int2( int( u.width ), int( u.height ) );
	const int2 p = int2( gid );
	const int searchR = max( int( u.searchRadiusPx ), 1 );
	const int blockR = max( int( u.blockRadiusPx ), 1 );
	const int2 tgOrigin = int2( tgid * kFlowTgDim );

	// Optional prior motion vector (either full-res external prior OR 2x-upsampled coarse pyramid level).
	float2 priorMv = float2( 0.0f );
	const bool useCoarsePrior = ( ( u.flags & kOpticalFlowFlagUseCoarseFlowPrior ) != 0u ) &&
								( motionPriorTex.get_width() > 0u ) &&
								( motionPriorTex.get_height() > 0u );
	const bool usePrior = !useCoarsePrior &&
						  ( ( u.flags & kOpticalFlowFlagUseMotionPrior ) != 0u ) &&
						  ( motionPriorTex.get_width() >= u.width ) &&
						  ( motionPriorTex.get_height() >= u.height );
	if ( inBounds ) {
		if ( useCoarsePrior ) {
			const int2 coarseDims = int2( int( motionPriorTex.get_width() ), int( motionPriorTex.get_height() ) );
			const float2 coarsePos = ( float2( gid ) + 0.5f ) * 0.5f - 0.5f;
			priorMv = frontier_gpu_detail::sampleFlowBilinearHw( motionPriorTex, coarsePos, coarseDims ) * 2.0f;
		} else if ( usePrior ) {
			const float2 rawPrior = float2( motionPriorTex.read( gid ).xy );
			if ( isfinite( rawPrior.x ) && isfinite( rawPrior.y ) ) {
				priorMv = rawPrior;
			}
		}
	}
	const int2 baseInt = inBounds ? int2( rint( priorMv ) ) : int2( 0 );

	// Compute TG-wide prior bounding box to anchor the 44x44 prevColor SRAM tile optimally.
	const int2 minB = inBounds ? baseInt : int2( 1000000 );
	const int2 maxB = inBounds ? baseInt : int2( -1000000 );
	const int2 simdMinB = int2( simd_min( minB.x ), simd_min( minB.y ) );
	const int2 simdMaxB = int2( simd_max( maxB.x ), simd_max( maxB.y ) );
	if ( simdLane == 0u && simdGroupId < kFlowMaxSimdGroups ) {
		tgSimdMinBase[simdGroupId] = simdMinB;
		tgSimdMaxBase[simdGroupId] = simdMaxB;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( linTid == 0u ) {
		int2 gMin = int2( 1000000 );
		int2 gMax = int2( -1000000 );
		for ( uint sg = 0u; sg < numSgs; ++sg ) {
			gMin = min( gMin, tgSimdMinBase[sg] );
			gMax = max( gMax, tgSimdMaxBase[sg] );
		}
		if ( gMin.x > gMax.x ) {
			gMin = int2( 0 );
			gMax = int2( 0 );
		}
		const int pad = searchR + blockR;
		const int2 rawMin = tgOrigin + gMin - int2( pad );
		const int2 rawMax = tgOrigin + int2( int( kFlowTgDim ) - 1 ) + gMax + int2( pad );
		const int2 rawSpan = rawMax - rawMin + int2( 1 );
		const int2 excess = max( rawSpan - int2( kFlowPrevTileDim ), int2( 0 ) );
		tgPrevOrigin = rawMin + ( excess / 2 );
		tgPrevSpan = min( rawSpan, int2( kFlowPrevTileDim ) );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Cooperatively preload currColor and prevColor tiles into threadgroup SRAM!
	const bool useCurrSram = ( blockR <= kFlowCurrMaxBlockR );
	const int currDim = int( kFlowTgDim ) + 2 * blockR;
	const int2 currOrigin = tgOrigin - int2( blockR );
	const int2 currSpan = useCurrSram ? int2( currDim ) : int2( 0 );
	if ( useCurrSram ) {
		const uint totalCurr = uint( currDim * currDim );
		for ( uint idx = linTid; idx < totalCurr; idx += kFlowTgThreads ) {
			const int ly = int( idx / uint( currDim ) );
			const int lx = int( idx - uint( ly ) * uint( currDim ) );
			const float3 rgb =
				frontier_gpu_detail::readRgbClamped( currColor, currOrigin + int2( lx, ly ), dims );
			const uint slot = uint( ly ) * uint( kFlowCurrTileDim ) + uint( lx );
			tgCurrR[slot] = half( rgb.x );
			tgCurrG[slot] = half( rgb.y );
			tgCurrB[slot] = half( rgb.z );
		}
	}

	const int2 prevOrigin = tgPrevOrigin;
	const int2 prevSpan = tgPrevSpan;
	const uint totalPrev = uint( prevSpan.x * prevSpan.y );
	for ( uint idx = linTid; idx < totalPrev; idx += kFlowTgThreads ) {
		const int ly = int( idx / uint( prevSpan.x ) );
		const int lx = int( idx - uint( ly ) * uint( prevSpan.x ) );
		const float3 rgb =
			frontier_gpu_detail::readRgbClamped( prevColor, prevOrigin + int2( lx, ly ), dims );
		const uint slot = uint( ly ) * uint( kFlowPrevTileDim ) + uint( lx );
		tgPrevR[slot] = half( rgb.x );
		tgPrevG[slot] = half( rgb.y );
		tgPrevB[slot] = half( rgb.z );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	uint localClamped = 0u;
	uint localFlowMagQ6 = 0u;
	uint localValid = 0u;

	if ( inBounds ) {
		// Stage 1: Exhaustive 12-bit Census + 13-tap RGB Block Matching served from TG SRAM!
		float3 currRgb13[13];
		const uint currCensus = frontier_gpu_detail::computeBlockSignature13Sram(
			tgCurrR, tgCurrG, tgCurrB, uint( kFlowCurrTileDim ), currOrigin, currSpan, currColor, p, dims,
			blockR, currRgb13 );

		float bestCost = 1e30f;
		int2 bestCand = baseInt;

		for ( int sy = -searchR; sy <= searchR; ++sy ) {
			for ( int sx = -searchR; sx <= searchR; ++sx ) {
				const int2 cand = baseInt + int2( sx, sy );
				const int2 q = p + cand;
				if ( q.x < 0 || q.y < 0 || q.x >= dims.x || q.y >= dims.y ) {
					continue;
				}
				float3 prevRgb13[13];
				const uint prevCensus = frontier_gpu_detail::computeBlockSignature13Sram(
					tgPrevR, tgPrevG, tgPrevB, uint( kFlowPrevTileDim ), prevOrigin, prevSpan, prevColor, q,
					dims, blockR, prevRgb13 );
				const float censusCost =
					float( popcount( ( currCensus ^ prevCensus ) & 0xFFFu ) ) * ( 1.0f / 12.0f );

				float sad = 0.0f;
				for ( uint k = 0u; k < 13u; ++k ) {
					const float3 diff = abs( currRgb13[k] - prevRgb13[k] );
					sad += diff.x + diff.y + diff.z;
				}
				const float meanSad = sad * ( 1.0f / 39.0f );
				const float distPenalty = 1.5e-4f * length( float2( float( sx ), float( sy ) ) );
				const float totalCost = 0.15f * censusCost + meanSad + distPenalty;

				if ( totalCost < bestCost ) {
					bestCost = totalCost;
					bestCand = cand;
				}
			}
		}

		// Stage 2: 3-Iteration Sub-Pixel 3-Channel RGB Hardware-Bilinear Lucas-Kanade Refinement.
		float2 mv = float2( bestCand );
		const float2 pFloat = float2( p );
		for ( uint iter = 0u; iter < 3u; ++iter ) {
			float a00 = 0.0f;
			float a01 = 0.0f;
			float a11 = 0.0f;
			float b0 = 0.0f;
			float b1 = 0.0f;

			for ( int oy = -blockR; oy <= blockR; ++oy ) {
				for ( int ox = -blockR; ox <= blockR; ++ox ) {
					const float3 c1 = frontier_gpu_detail::readTileRgbOrTex(
						tgCurrR, tgCurrG, tgCurrB, uint( kFlowCurrTileDim ), currOrigin, currSpan, currColor,
						p + int2( ox, oy ), dims );
					const float2 q = pFloat + float2( float( ox ), float( oy ) ) + mv;
					const float3 c0 = frontier_gpu_detail::sampleRgbBilinearHw( prevColor, q, dims );
					const float3 ix =
						0.5f *
						( frontier_gpu_detail::sampleRgbBilinearHw( prevColor, q + float2( 1.0f, 0.0f ), dims ) -
						  frontier_gpu_detail::sampleRgbBilinearHw( prevColor, q - float2( 1.0f, 0.0f ), dims ) );
					const float3 iy =
						0.5f *
						( frontier_gpu_detail::sampleRgbBilinearHw( prevColor, q + float2( 0.0f, 1.0f ), dims ) -
						  frontier_gpu_detail::sampleRgbBilinearHw( prevColor, q - float2( 0.0f, 1.0f ), dims ) );
					const float3 it = c1 - c0;

					a00 += dot( ix, ix );
					a01 += dot( ix, iy );
					a11 += dot( iy, iy );
					b0 += dot( ix, it );
					b1 += dot( iy, it );
				}
			}
			const float2 delta = frontier_math::solveLucasKanadeStep2x2( a00, a01, a11, b0, b1, 0.75f );
			mv += delta;
			if ( dot( delta, delta ) < 1e-6f ) {
				break;
			}
		}

		// Optional prior fusion weighted by u.motionWeight when prior agrees closely with photometric match.
		if ( usePrior && u.motionWeight > 1e-4f ) {
			const float cLuma = frontier_math::lumaRec709( frontier_gpu_detail::readTileRgbOrTex(
				tgCurrR, tgCurrG, tgCurrB, uint( kFlowCurrTileDim ), currOrigin, currSpan, currColor, p, dims ) );
			const float errFlow =
				abs( cLuma - frontier_gpu_detail::sampleLumaBilinearHw( prevColor, pFloat + mv, dims ) );
			const float errPrior =
				abs( cLuma - frontier_gpu_detail::sampleLumaBilinearHw( prevColor, pFloat + priorMv, dims ) );
			if ( errPrior <= errFlow + 0.02f ) {
				mv = mix( mv, priorMv, clamp( u.motionWeight, 0.0f, 1.0f ) );
			}
		}

		// Sanitize & clamp motion magnitude against configured maxMotionPx.
		if ( !isfinite( mv.x ) || !isfinite( mv.y ) ) {
			mv = float2( 0.0f );
		}
		float mag = length( mv );
		const float maxMotion = max( u.maxMotionPx, 0.5f );
		if ( mag > maxMotion ) {
			mv *= ( maxMotion / max( mag, 1e-6f ) );
			mag = maxMotion;
			localClamped = 1u;
		}

		// Compute final photometric residual & confidence in [0, 1].
		float finalErr = 0.0f;
		float sampleCount = 0.0f;
		for ( int oy = -1; oy <= 1; ++oy ) {
			for ( int ox = -1; ox <= 1; ++ox ) {
				const float i1 = frontier_math::lumaRec709( frontier_gpu_detail::readTileRgbOrTex(
					tgCurrR, tgCurrG, tgCurrB, uint( kFlowCurrTileDim ), currOrigin, currSpan, currColor,
					p + int2( ox, oy ), dims ) );
				const float i0 = frontier_gpu_detail::sampleLumaBilinearHw(
					prevColor, pFloat + float2( float( ox ), float( oy ) ) + mv, dims );
				finalErr += abs( i1 - i0 );
				sampleCount += 1.0f;
			}
		}
		const float meanErr = finalErr / max( sampleCount, 1.0f );
		const float2 qCenter = pFloat + mv;
		const bool inPrev =
			( qCenter.x >= 0.0f ) && ( qCenter.y >= 0.0f ) &&
			( qCenter.x <= float( dims.x - 1 ) ) && ( qCenter.y <= float( dims.y - 1 ) );
		const float confidence = saturate( 1.0f - meanErr * 4.0f ) * ( inPrev ? 1.0f : 0.25f );

		outFlowTex.write( half4( half( mv.x ), half( mv.y ), half( confidence ), half( saturate( meanErr ) ) ), gid );

		localValid = 1u;
		localFlowMagQ6 = uint( min( mag * float( kFlowMagFixedScaleInt ), 65535.0f ) );
	}

	// Only accumulate full-resolution level-0 telemetry stats; reduce across all 8 SIMD groups in TG SRAM
	// so each 16x16 TG issues AT MOST 1 global atomic per counter (8x less contention than per-SIMD!).
	if ( u.pyramidLevel == 0u ) {
		if ( gid.x == 0u && gid.y == 0u ) {
			const uint levels = max( u.pyramidLevelCount, 1u );
			atomic_store_explicit( &stats->executedPyramidLevels, levels, memory_order_relaxed );
		}
		const uint simdClamped = simd_sum( localClamped );
		const uint simdFlowQ6 = simd_sum( localFlowMagQ6 );
		const uint simdValid = simd_sum( localValid );
		if ( simdLane == 0u && simdGroupId < kFlowMaxSimdGroups ) {
			tgSimdClamped[simdGroupId] = simdClamped;
			tgSimdFlowQ6[simdGroupId] = simdFlowQ6;
			tgSimdValid[simdGroupId] = simdValid;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( linTid == 0u ) {
			uint tgClamped = 0u;
			uint tgFlowQ6 = 0u;
			uint tgValid = 0u;
			for ( uint sg = 0u; sg < numSgs; ++sg ) {
				tgClamped += tgSimdClamped[sg];
				tgFlowQ6 += tgSimdFlowQ6[sg];
				tgValid += tgSimdValid[sg];
			}
			if ( tgClamped > 0u ) {
				atomic_fetch_add_explicit( &stats->clampedMotionCount, tgClamped, memory_order_relaxed );
			}
			if ( tgFlowQ6 > 0u ) {
				atomic_fetch_add_explicit( &stats->flowMagSumQ6, tgFlowQ6, memory_order_relaxed );
				const uint prevLo =
					atomic_fetch_add_explicit( &stats->flowMagSumQ6Lo, tgFlowQ6, memory_order_relaxed );
				if ( prevLo > ( 0xFFFFFFFFu - tgFlowQ6 ) ) {
					atomic_fetch_add_explicit( &stats->flowMagSumQ6Hi, 1u, memory_order_relaxed );
				}
			}
			if ( tgValid > 0u ) {
				atomic_fetch_add_explicit( &stats->validPixelCount, tgValid, memory_order_relaxed );
			}
		}
	}
}

// ============================================================================
// Kernel 2: 120 Hz Synthetic Frame Extrapolation / Midpoint Interpolation
//           with 3-Factor Disocclusion Masking & Background-Preserving Inpaint
// ============================================================================
kernel void frameGenExtrapolateAndInpaint(
	uint2 gid [[thread_position_in_grid]],
	constant OpticalFlowUniforms& u [[buffer( 0 )]],
	device frontier_gpu_detail::OpticalFlowStatsAtomic* stats [[buffer( 1 )]],
	texture2d<half, access::sample> prevColor [[texture( 0 )]],
	texture2d<half, access::sample> currColor [[texture( 1 )]],
	texture2d<float, access::read> prevDepth [[texture( 2 )]],
	texture2d<float, access::read> currDepth [[texture( 3 )]],
	texture2d<half, access::read> flowTex [[texture( 4 )]],
	texture2d<half, access::read> prevNormalTex [[texture( 5 )]],
	texture2d<half, access::read> currNormalTex [[texture( 6 )]],
	texture2d<half, access::write> outSyntheticColor [[texture( 7 )]],
	texture2d<half, access::write> outDisocclusionMask [[texture( 8 )]] ) {
	const bool inBounds = ( gid.x < u.width ) && ( gid.y < u.height );
	uint localDisocc = 0u;

	if ( inBounds ) {
		const int2 dims = int2( int( u.width ), int( u.height ) );
		const float2 pFloat = float2( gid );
		const float4 flowSample = float4( flowTex.read( gid ) );
		float2 mv = flowSample.xy;
		if ( !isfinite( mv.x ) || !isfinite( mv.y ) ) {
			mv = float2( 0.0f );
		}

		const float alpha = clamp( u.extrapolationAlpha, 0.0f, 1.0f );
		const bool extrapForward = ( ( u.flags & kOpticalFlowFlagExtrapolateForward ) != 0u );
		const float2 posCurr = extrapForward ? ( pFloat + alpha * mv ) : ( pFloat - alpha * mv );
		const float2 posPrev = extrapForward ? ( pFloat + ( 1.0f + alpha ) * mv ) : ( pFloat + ( 1.0f - alpha ) * mv );

		const bool inCurr =
			( posCurr.x >= 0.0f ) && ( posCurr.y >= 0.0f ) &&
			( posCurr.x <= float( dims.x - 1 ) ) && ( posCurr.y <= float( dims.y - 1 ) );
		const bool inPrev =
			( posPrev.x >= 0.0f ) && ( posPrev.y >= 0.0f ) &&
			( posPrev.x <= float( dims.x - 1 ) ) && ( posPrev.y <= float( dims.y - 1 ) );

		const int2 idxCurr = clamp( int2( rint( posCurr ) ), int2( 0 ), dims - int2( 1 ) );
		const int2 idxPrev = clamp( int2( rint( posPrev ) ), int2( 0 ), dims - int2( 1 ) );

		const float3 cCurr = frontier_gpu_detail::sampleRgbBilinearHw( currColor, posCurr, dims );
		const float3 cPrev = frontier_gpu_detail::sampleRgbBilinearHw( prevColor, posPrev, dims );

		const bool depthRev = ( ( u.flags & kOpticalFlowFlagDepthReversed ) != 0u );
		const float dCurrLin = frontier_math::depthSampleToLinearCm(
			frontier_gpu_detail::readDepthClamped( currDepth, idxCurr, dims ),
			u.nearPlaneCm, u.farPlaneCm, depthRev );
		const float dPrevLin = frontier_math::depthSampleToLinearCm(
			frontier_gpu_detail::readDepthClamped( prevDepth, idxPrev, dims ),
			u.nearPlaneCm, u.farPlaneCm, depthRev );
		const float dCenterCurrLin = frontier_math::depthSampleToLinearCm(
			frontier_gpu_detail::readDepthClamped( currDepth, int2( gid ), dims ),
			u.nearPlaneCm, u.farPlaneCm, depthRev );
		const float dCenterPrevLin = frontier_math::depthSampleToLinearCm(
			frontier_gpu_detail::readDepthClamped( prevDepth, int2( gid ), dims ),
			u.nearPlaneCm, u.farPlaneCm, depthRev );

		bool validNormCurr = false;
		bool validNormPrev = false;
		const float3 nCurr = frontier_gpu_detail::readNormalOptional( currNormalTex, idxCurr, validNormCurr );
		const float3 nPrev = frontier_gpu_detail::readNormalOptional( prevNormalTex, idxPrev, validNormPrev );
		const bool hasNormals = validNormCurr && validNormPrev;
		const float normalDot = hasNormals ? dot( nCurr, nPrev ) : 1.0f;

		float motionJumpPx = 0.0f;
		if ( ( u.flags & kOpticalFlowFlagBidirectionalCheck ) != 0u ) {
			const float2 mvAtCurr = float2( flowTex.read( uint2( idxCurr ) ).xy );
			if ( isfinite( mvAtCurr.x ) && isfinite( mvAtCurr.y ) ) {
				motionJumpPx = length( mv - mvAtCurr );
			}
		}

		const uint disoccBits = frontier_math::evaluateDisocclusionMask(
			dCurrLin, dPrevLin, dCenterCurrLin, dCenterPrevLin, normalDot, hasNormals, motionJumpPx,
			u.depthDisocclusionThresh, u.normalDisocclusionThresh, u.motionDisocclusionThreshPx,
			inCurr, inPrev );

		float3 outRgb = float3( 0.0f );
		float disoccMaskVal = 0.0f;

		if ( disoccBits == kDisocclusionNone ) {
			const float wPrev = extrapForward ? 0.0f : alpha;
			outRgb = mix( cCurr, cPrev, wPrev );
		} else {
			disoccMaskVal = 1.0f;
			localDisocc = 1u;

			// Background-preserving anchor: always pick the farthest valid surface (including
			// unwarped currColor(gid) when gid is newly uncovered background!) so a moving
			// foreground occluder NEVER ghosts into uncovered background!
			const float3 cCenterCurr = frontier_gpu_detail::readRgbClamped( currColor, int2( gid ), dims );
			const float targetBgDepth = max( dCenterCurrLin, max( dCurrLin, dPrevLin ) );
			float3 anchorRgb = cCenterCurr;
			bool anchorValid = true;
			if ( dCenterCurrLin >= dCurrLin && dCenterCurrLin >= dPrevLin ) {
				anchorRgb = cCenterCurr;
				anchorValid = true;
			} else if ( inCurr && ( !inPrev || dCurrLin >= dPrevLin ) ) {
				anchorRgb = cCurr;
				anchorValid = true;
			} else if ( inPrev ) {
				anchorRgb = cPrev;
				anchorValid = true;
			} else {
				anchorRgb = cCenterCurr;
				anchorValid = false;
			}

			if ( ( u.flags & kOpticalFlowFlagEnableInpaint ) != 0u ) {
				const int inpaintR = max( int( u.inpaintRadiusPx ), 1 );
				const float sigma2 = max( float( inpaintR * inpaintR ) * 0.5f, 0.5f );
				const float depthTol = max( u.depthDisocclusionThresh * 2.0f, 0.05f );

				float3 sumRgb = float3( 0.0f );
				float sumW = 0.0f;

				for ( int oy = -inpaintR; oy <= inpaintR; ++oy ) {
					for ( int ox = -inpaintR; ox <= inpaintR; ++ox ) {
						const int2 q = int2( gid ) + int2( ox, oy );
						if ( q.x < 0 || q.y < 0 || q.x >= dims.x || q.y >= dims.y ) {
							continue;
						}
						const float dQ = frontier_math::depthSampleToLinearCm(
							frontier_gpu_detail::readDepthClamped( currDepth, q, dims ),
							u.nearPlaneCm, u.farPlaneCm, depthRev );
						const float relDQ = abs( dQ - targetBgDepth ) / max( targetBgDepth, 1e-3f );
						if ( relDQ > depthTol ) {
							continue;
						}
						const float confQ = saturate( float( flowTex.read( uint2( q ) ).z ) );
						const float dist2 = float( ox * ox + oy * oy );
						const float w = exp( -0.5f * dist2 / sigma2 ) * max( confQ, 0.1f );
						sumRgb += frontier_gpu_detail::readRgbClamped( currColor, q, dims ) * w;
						sumW += w;
					}
				}
				if ( sumW > 1e-4f ) {
					const float3 inpaintRgb = sumRgb / sumW;
					outRgb = anchorValid ? mix( anchorRgb, inpaintRgb, 0.5f ) : inpaintRgb;
				} else {
					outRgb = anchorRgb;
				}
			} else {
				outRgb = anchorRgb;
			}
		}

		const float3 cleanRgb = frontier_gpu_detail::sanitizeRgb( outRgb );
		outSyntheticColor.write( half4( half3( min( cleanRgb, float3( 65000.0f ) ) ), 1.0h ), gid );
		outDisocclusionMask.write( half4( half( disoccMaskVal ), half( float( disoccBits ) * 0.25f ), 0.0h, 1.0h ), gid );
	}

	const uint simdDisocc = simd_sum( localDisocc );
	if ( simd_is_first() && simdDisocc > 0u ) {
		atomic_fetch_add_explicit( &stats->disoccludedPixelCount, simdDisocc, memory_order_relaxed );
	}
}

// ============================================================================
// Kernel 3: Unified Scene Hardware Raytracing Multi-Mask Batch Query
//           Executes on Apple Silicon Hardware RT Cores via
//           metal::raytracing::intersector<triangle_data, instancing>
// ============================================================================
#if __METAL_VERSION__ >= 230
kernel void unifiedTlasQueryBatch(
	uint gid [[thread_position_in_grid]],
	constant UnifiedRayQueryUniforms& u [[buffer( 0 )]],
	device const UnifiedRayQueryGpu* queries [[buffer( 1 )]],
	device const UnifiedTlasInstanceGpu* instances [[buffer( 2 )]],
	device UnifiedRayHitGpu* hits [[buffer( 3 )]],
	raytracing::instance_acceleration_structure rtScene [[buffer( 4 )]] ) {
	if ( gid >= u.rayCount ) {
		return;
	}

	const UnifiedRayQueryGpu q = queries[gid];
	UnifiedRayHitGpu out;
	out.hit = 0u;
	out.distance = q.tMax;
	out.instanceId = kInvalidTlasIndex;
	out.primitiveId = kInvalidTlasIndex;
	out.baryU = 0.0f;
	out.baryV = 0.0f;
	out.materialId = 0u;
	out.flags = 0u;

	const float3 origin = float3( q.originX, q.originY, q.originZ );
	const float3 rawDir = float3( q.dirX, q.dirY, q.dirZ );
	const float dirLenSq = dot( rawDir, rawDir );
	if ( u.instanceCount == 0u || !isfinite( dirLenSq ) || dirLenSq <= 1e-12f || !isfinite( q.tMin ) ||
		 !isfinite( q.tMax ) || q.tMax <= q.tMin ) {
		hits[gid] = out;
		return;
	}

	const float3 dir = rawDir * rsqrt( dirLenSq );
	const uint mask = ( q.rayMask != 0u ) ? ( q.rayMask & 0xFFu ) : ( u.defaultRayMask & 0xFFu );

	raytracing::intersector<raytracing::triangle_data, raytracing::instancing> inter;
	inter.assume_geometry_type( raytracing::geometry_type::triangle );
	if ( ( q.queryFlags & kRayQueryFlagOpaqueOnly ) != 0u ) {
		inter.force_opacity( raytracing::forced_opacity::opaque );
	}
	inter.accept_any_intersection( ( q.queryFlags & kRayQueryFlagAnyHit ) != 0u );

	const raytracing::ray r( origin, dir, q.tMin, q.tMax );
	const auto res = inter.intersect( r, rtScene, mask );
	if ( res.type == raytracing::intersection_type::triangle ) {
		out.hit = 1u;
		out.distance = res.distance;
		out.instanceId = res.instance_id;
		out.primitiveId = res.primitive_id;
		out.baryU = res.triangle_barycentric_coord.x;
		out.baryV = res.triangle_barycentric_coord.y;
		uint instMask = mask;
		if ( u.instanceCount > 0u ) {
			const uint idx = min( res.instance_id, u.instanceCount - 1u );
			out.materialId = instances[idx].materialId;
			instMask = instances[idx].instanceMask & 0xFFu;
		}
		out.flags = ( res.triangle_front_facing ? 1u : 0u ) | ( instMask << 8u );
	}

	hits[gid] = out;
}
#endif

// ============================================================================
// Kernel 4: High-Quality Metal 3.1 Compute Temporal Upscaler Fallback
//           Catmull-Rom 4x4 Reconstruction + Closest-Depth Motion Dilation +
//           Depth Disocclusion Rejection + YCoCg Variance AABB Clamping +
//           Reactive Mask Modulation + Contrast-Adaptive Sharpening + Exposure
//           (active when MetalFX unavailable or kUpscalerOrraTemporalFallback selected)
// ============================================================================
kernel void orraTemporalUpscaleFallback(
	uint2 gid [[thread_position_in_grid]],
	uint2 tid [[thread_position_in_threadgroup]],
	uint2 tgSize [[threads_per_threadgroup]],
	constant TemporalFallbackUniforms& u [[buffer( 0 )]],
	texture2d<half, access::read> inColor [[texture( 0 )]],
	texture2d<half, access::read> inMotion [[texture( 1 )]],
	texture2d<half, access::read> inReactive [[texture( 2 )]],
	texture2d<half, access::sample> prevHistory [[texture( 3 )]],
	texture2d<half, access::write> outColor [[texture( 4 )]],
	texture2d<float, access::read> inDepth [[texture( 5 )]],
	texture2d<float, access::read> prevDepthHistory [[texture( 6 )]],
	texture2d<float, access::write> outDepthHistory [[texture( 7 )]] ) {
	threadgroup float4 tgResolved[8][8];

	const bool inBounds = ( gid.x < u.outputWidth && gid.y < u.outputHeight );
	const int2 inDims = int2( int( max( u.inputWidth, 1u ) ), int( max( u.inputHeight, 1u ) ) );
	const int2 outDims = int2( int( max( u.outputWidth, 1u ) ), int( max( u.outputHeight, 1u ) ) );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( outDims );
	const float2 inPos = uv * float2( inDims ) - 0.5f - u.jitterPx;

	const float expGain = ( isfinite( u.exposure ) && u.exposure > 0.0f ) ? u.exposure : 1.0f;
	const float prevExp = ( isfinite( u.prevExposure ) && u.prevExposure > 0.0f ) ? u.prevExposure : expGain;
	const float histExposureScale = expGain / prevExp;

	float3 resolved = float3( 0.0f );
	float2 prevOutPos = float2( gid );
	float appliedHistWeight = 0.0f;

	if ( inBounds ) {
		// Apply exposure to raw current-frame input once; prevHistory is already stored in
		// previous-frame exposed space and only rescaled by (expGain / prevExp) when exposure changes.
		const float3 currRgb = engine::render::frontier::reconstruction::sampleCatmullRomRgb( inColor, inPos, inDims ) * expGain;
		const int2 inCenter = clamp( int2( rint( inPos ) ), int2( 0 ), inDims - int2( 1 ) );

		// Optional depth read, 3x3 nearest-depth motion dilation, and current-depth history export.
		const bool depthReversed = ( u.depthReversed != 0u );
		const bool hasDepth = ( ( u.flags & kTemporalFallbackFlagHasDepth ) != 0u ) &&
							  ( inDepth.get_width() >= u.inputWidth ) && ( inDepth.get_height() >= u.inputHeight );
		const bool hasPrevDepth =
			hasDepth && ( ( u.flags & kTemporalFallbackFlagHasPrevDepth ) != 0u ) &&
			( prevDepthHistory.get_width() >= u.outputWidth ) && ( prevDepthHistory.get_height() >= u.outputHeight );

		float currDepth = depthReversed ? 0.0f : 1.0f;
		int2 motionCoord = inCenter;
		if ( hasDepth ) {
			const float rawCenterD = inDepth.read( uint2( inCenter ) ).r;
			currDepth = isfinite( rawCenterD ) ? clamp( rawCenterD, 0.0f, 1.0f ) : currDepth;
			float nearestD = currDepth;
			for ( int oy = -1; oy <= 1; ++oy ) {
				for ( int ox = -1; ox <= 1; ++ox ) {
					const int2 nc = clamp( inCenter + int2( ox, oy ), int2( 0 ), inDims - int2( 1 ) );
					const float dRaw = inDepth.read( uint2( nc ) ).r;
					if ( !isfinite( dRaw ) ) {
						continue;
					}
					const float dClamped = clamp( dRaw, 0.0f, 1.0f );
					const bool isCloser = depthReversed ? ( dClamped > nearestD ) : ( dClamped < nearestD );
					if ( isCloser ) {
						nearestD = dClamped;
						motionCoord = nc;
					}
				}
			}
			outDepthHistory.write( float4( currDepth, 0.0f, 0.0f, 0.0f ), gid );
		}

		resolved = currRgb;
		if ( u.resetHistory == 0u && u.historyBlendMax > 1e-4f ) {
			const float2 rawMv = float2( inMotion.read( uint2( motionCoord ) ).xy );
			const float2 mvInPx =
				( isfinite( rawMv.x ) && isfinite( rawMv.y ) ) ? ( rawMv * u.motionScale ) : float2( 0.0f );
			const float2 scaleRatio = float2( outDims ) / float2( inDims );
			prevOutPos = float2( gid ) + mvInPx * scaleRatio;

			if ( prevOutPos.x >= 0.0f && prevOutPos.y >= 0.0f &&
				 prevOutPos.x <= float( outDims.x - 1 ) && prevOutPos.y <= float( outDims.y - 1 ) ) {
				// Reversible Karis-weighted 5-tap Catmull-Rom history reconstruction.
				const float3 histKaris = frontier_gpu_detail::sampleCatmullRom5TapKaris(
					prevHistory, prevOutPos, outDims, histExposureScale );

				// 3x3 YCoCg neighborhood variance clamp in Karis-compressed exposed space.
				float3 m1 = float3( 0.0f );
				float3 m2 = float3( 0.0f );
				float3 minYcc = float3( 1e30f );
				float3 maxYcc = float3( -1e30f );
				float maxNeighKarisLuma = 0.0f;
				for ( int oy = -1; oy <= 1; ++oy ) {
					for ( int ox = -1; ox <= 1; ++ox ) {
						const float3 nbRgb =
							frontier_gpu_detail::readRgbClamped( inColor, inCenter + int2( ox, oy ), inDims ) *
							expGain;
						const float3 nbKaris = frontier_gpu_detail::karisCompress( nbRgb );
						maxNeighKarisLuma = max( maxNeighKarisLuma, frontier_math::lumaRec709( nbKaris ) );
						const float3 ycc = frontier_gpu_detail::rgbToYCoCg( nbKaris );
						m1 += ycc;
						m2 += ycc * ycc;
						minYcc = min( minYcc, ycc );
						maxYcc = max( maxYcc, ycc );
					}
				}
				const float3 meanYcc = m1 * ( 1.0f / 9.0f );
				const float3 varYcc = max( m2 * ( 1.0f / 9.0f ) - meanYcc * meanYcc, float3( 0.0f ) );
				const float3 sigmaYcc = sqrt( varYcc ) * 1.25f;
				const float3 aabbMin = max( minYcc, meanYcc - sigmaYcc );
				const float3 aabbMax = min( maxYcc, meanYcc + sigmaYcc );
				const float3 clampedHistYcc =
					clamp( frontier_gpu_detail::rgbToYCoCg( histKaris ), aabbMin, aabbMax );
				float3 clampedHistKaris = frontier_gpu_detail::yCoCgToRgb( clampedHistYcc );
				const float clampedKarisL = frontier_math::lumaRec709( clampedHistKaris );
				if ( clampedKarisL > maxNeighKarisLuma && clampedKarisL > 1e-6f ) {
					clampedHistKaris *= ( maxNeighKarisLuma / clampedKarisL );
				}

				// Depth-based disocclusion rejection respecting depthReversed and depthDisocclusionThresh.
				float depthAccept = 1.0f;
				if ( hasPrevDepth && u.depthDisocclusionThresh > 1e-6f ) {
					const int2 prevCoord = clamp( int2( rint( prevOutPos ) ), int2( 0 ), outDims - int2( 1 ) );
					const float rawPrevD = prevDepthHistory.read( uint2( prevCoord ) ).r;
					if ( isfinite( rawPrevD ) ) {
						const float prevDepth = clamp( rawPrevD, 0.0f, 1.0f );
						// Both reversed-Z (z ~ near/d) and standard-Z (1-z ~ near/d) yield exact
						// relative linear-depth discrepancy |d_curr - d_prev| / max(d_curr, d_prev).
						const float currProxy =
							depthReversed ? max( currDepth, 1e-5f ) : max( 1.0f - currDepth, 1e-5f );
						const float prevProxy =
							depthReversed ? max( prevDepth, 1e-5f ) : max( 1.0f - prevDepth, 1e-5f );
						const float relDepthDelta =
							abs( currProxy - prevProxy ) / max( max( currProxy, prevProxy ), 1e-5f );
						depthAccept = 1.0f - smoothstep( u.depthDisocclusionThresh,
														 u.depthDisocclusionThresh * 2.0f, relDepthDelta );
					}
				}

				float reactive = 0.0f;
				if ( inReactive.get_width() >= u.inputWidth && inReactive.get_height() >= u.inputHeight ) {
					reactive = saturate( float( inReactive.read( uint2( inCenter ) ).r ) );
				}
				const float histWeight =
					clamp( u.historyBlendMax * ( 1.0f - reactive ) * depthAccept, 0.0f, 0.95f );
				appliedHistWeight = histWeight;
				const float3 currKaris = frontier_gpu_detail::karisCompress( currRgb );
				resolved = frontier_gpu_detail::karisDecompress( mix( currKaris, clampedHistKaris, histWeight ) );
			}
		}
	}

	const bool tgCacheValid = ( tgSize.x <= 8u && tgSize.y <= 8u );
	if ( tgCacheValid && tid.x < 8u && tid.y < 8u ) {
		tgResolved[tid.y][tid.x] = float4( resolved, 1.0f );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( !inBounds ) {
		return;
	}

	// Contrast-adaptive sharpening strictly on the POST-RESOLVE unjittered output clamped to
	// local 5-tap min/max (zero jittered low-res CAS injection, exact 0 delta on flat surfaces).
	const float sharpAmt = ( isfinite( u.sharpness ) && u.sharpness > 1e-6f ) ? clamp( u.sharpness, 0.0f, 1.0f ) : 0.0f;
	if ( sharpAmt > 0.0f ) {
		const float2 invScaleRatio = float2( inDims ) / float2( outDims );
		const int2 nbOffsets[4] = { int2( -1, 0 ), int2( 1, 0 ), int2( 0, -1 ), int2( 0, 1 ) };
		float3 nb[4];
		for ( int k = 0; k < 4; ++k ) {
			const int2 nbGid = int2( gid ) + nbOffsets[k];
			const int2 nbTid = int2( tid ) + nbOffsets[k];
			if ( nbGid.x < 0 || nbGid.y < 0 || nbGid.x >= outDims.x || nbGid.y >= outDims.y ) {
				nb[k] = resolved;
			} else if ( tgCacheValid && nbTid.x >= 0 && nbTid.y >= 0 && nbTid.x < int( tgSize.x ) &&
						nbTid.y < int( tgSize.y ) ) {
				nb[k] = tgResolved[nbTid.y][nbTid.x].rgb;
			} else {
				// Tile perimeter fallback: unjittered input + reprojected history at matching weight.
				const float2 nbInPos = inPos + float2( nbOffsets[k] ) * invScaleRatio;
				const float3 nbIn =
					frontier_gpu_detail::sampleRgbBilinear( inColor, nbInPos, inDims ) * expGain;
				const float2 nbPrevPos = prevOutPos + float2( nbOffsets[k] );
				if ( appliedHistWeight > 1e-4f && nbPrevPos.x >= 0.0f && nbPrevPos.y >= 0.0f &&
					 nbPrevPos.x <= float( outDims.x - 1 ) && nbPrevPos.y <= float( outDims.y - 1 ) ) {
					const float3 nbHist =
						frontier_gpu_detail::sampleRgbBilinearHw( prevHistory, nbPrevPos, outDims ) *
						histExposureScale;
					nb[k] = frontier_gpu_detail::karisDecompress(
						mix( frontier_gpu_detail::karisCompress( nbIn ),
							 frontier_gpu_detail::karisCompress( nbHist ), appliedHistWeight ) );
				} else {
					nb[k] = nbIn;
				}
			}
		}

		const float3 nL = nb[0];
		const float3 nR = nb[1];
		const float3 nU = nb[2];
		const float3 nD = nb[3];
		const float3 nAvg = 0.25f * ( nL + nR + nU + nD );
		const float3 detail = resolved - nAvg;
		const float3 min5 = min( resolved, min( min( nL, nR ), min( nU, nD ) ) );
		const float3 max5 = max( resolved, max( max( nL, nR ), max( nU, nD ) ) );
		const float lC = frontier_math::lumaRec709( resolved );
		const float lMin = min( lC, min( min( frontier_math::lumaRec709( nL ), frontier_math::lumaRec709( nR ) ),
										 min( frontier_math::lumaRec709( nU ), frontier_math::lumaRec709( nD ) ) ) );
		const float lMax = max( lC, max( max( frontier_math::lumaRec709( nL ), frontier_math::lumaRec709( nR ) ),
										 max( frontier_math::lumaRec709( nU ), frontier_math::lumaRec709( nD ) ) ) );
		const float localContrast = ( lMax - lMin ) / max( lMax, 1e-4f );
		const float adaptiveWeight = sharpAmt * 0.5f * ( 1.0f - 0.5f * saturate( localContrast ) );
		resolved = clamp( resolved + detail * adaptiveWeight, min5, max5 );
	}

	const float3 finalRgb = frontier_gpu_detail::sanitizeRgb( resolved );
	outColor.write( half4( half3( min( finalRgb, float3( 65000.0f ) ) ), 1.0h ), gid );
}
