// ============================================================================
// OrraShader Wave 4D: TbdrWaveCompactionSerAndCrossPhysicsOptics.metal
//
// Apple Silicon Metal 3.1 Compute Shaders:
//   - 6 [[visible]] Material Shaders for MTLVisibleFunctionTable dispatch:
//       * shadeMaterialDielectric
//       * shadeMaterialAnisotropicMetal
//       * shadeMaterialThinFilmIridescent
//       * shadeMaterialSubsurfaceOrganic
//       * shadeMaterialWetDecayedStone
//       * shadeMaterialEmissiveCorona
//   - Pass 0: tbdrClearWaveStateKernel
//   - Pass 1: tbdrClassifyTilesKernel (8x8 SIMD-ballot tile classification, 0 atomics)
//   - Pass 2A-1: tbdrWaveBlockScanKernel (parallel 256-thread TG-SRAM + SIMD block scan across all tiles)
//   - Pass 2A-2: computeWaveClassOffsetsKernel (256-thread 8-SIMD block prefix-sum & summary; 0 half-SIMD launches)
//   - Pass 2B: compactMaterialWavesKernel (O(1) 4-bit radix simd_ballot + popcount deterministic pixel bijection)
//   - Pass 3: shadeCompactedWavesVftKernel (register-direct coherent wave shading +
//             visible_function_table<float4(WaveShadeInput)> + inline Metal 3.1
//             raytracing::intersector<triangle_data> with simd_sum->TG rayStats reduction +
//             live CrossPhysicsOpticCoupler integration)
//   - Reference: shadeUnsortedReferenceKernel (unsorted scanline oracle for < 1e-5 parity proof)
//   - Cross-Physics Batch: evaluateCrossPhysicsOpticsKernel (CPU <-> Metal 3.1 parity < 1e-4)
//
// Compiles cleanly under: xcrun metal -std=metal3.1 -Wall -Werror
// 100% Engine-generic. Zero game-domain includes, symbols, or identifiers.
// ============================================================================

#ifndef ORRA_ENGINE_SHADERS_FRONTIER_TBDR_WAVE_COMPACTION_SER_AND_CROSS_PHYSICS_OPTICS_H_INCLUDED
#include "TbdrWaveCompactionSerAndCrossPhysicsOptics.h"
#endif

using namespace metal;
using namespace engine::shaders::frontier;

namespace ser_metal {

static_assert( kTileImageblockBytes <= kSerMaxTileImageblockBudgetBytes,
			   "TBDR 8x8 tile imageblock payload must stay <= 32768 bytes" );
static_assert( kSerTilePixelCount * sizeof( TileImageblockPixel ) + kSerTilePixelCount * sizeof( float4 ) <=
				   kSerMaxTileImageblockBudgetBytes,
			   "On-chip wave shading SRAM staging must stay strictly <= 32 KiB" );

inline CrossPhysicsOpticalOutputGpu makeZeroCrossPhysicsOutput() {
	CrossPhysicsOpticalOutputGpu z;
	z.temperReflectanceAndOxideNm = float4( 1.0f, 1.0f, 1.0f, 0.0f );
	z.stressFringeRgbAndRetardance = float4( 0.0f );
	z.perturbedNormalAndShimmer = float4( 0.0f, 0.0f, 1.0f, 0.0f );
	z.coronaEmissionAndFluorescence = float4( 0.0f );
	z.combinedTintAndRoughness = float4( 1.0f, 1.0f, 1.0f, 0.5f );
	z.diagnostics = float4( 0.0f );
	return z;
}

inline uint32_t simdBallotMask( bool cond ) {
	return static_cast<uint32_t>( static_cast<simd_vote::vote_t>( simd_ballot( cond ) ) );
}

inline void traceInlineShadowAndReflect( float3 worldPos,
										 float3 N,
										 float3 V,
										 float3 L,
										 constant WaveCompactionUniformsGpu& u,
										 uint32_t sampleFlags,
										 raytracing::primitive_acceleration_structure sceneAccel,
										 thread uint4& outRayCounts,
										 thread float& outShadowVis,
										 thread float& outReflectVis ) {
	ORRA_SER_NO_FP_CONTRACT
	outRayCounts = uint4( 0u );
	outShadowVis = 1.0f;
	outReflectVis = 1.0f;
#if defined( __HAVE_RAYTRACING__ )
	if ( raytracing::is_null_primitive_acceleration_structure( sceneAccel ) ) {
		return;
	}
	const float bias = max( u.skyColorAndRayBias.w, 1.0e-4f );
	const float3 rayOrigin = worldPos + N * bias;

	if ( ( u.flags & kSerFlagEnableRtShadow ) != 0u &&
		 ( sampleFlags & kVisSampleFlagReceiveShadow ) != 0u ) {
		raytracing::intersector<raytracing::triangle_data> shadowInter;
		shadowInter.assume_geometry_type( raytracing::geometry_type::triangle );
		shadowInter.force_opacity( raytracing::forced_opacity::opaque );
		shadowInter.accept_any_intersection( true );

		const raytracing::ray shadowRay( rayOrigin, L, bias, 1.0e4f );
		const auto sHit = shadowInter.intersect( shadowRay, sceneAccel );
		if ( sHit.type == raytracing::intersection_type::triangle ) {
			outShadowVis = 0.0f;
			outRayCounts.x = 1u;
		} else {
			outRayCounts.y = 1u;
		}
	}

	if ( ( u.flags & kSerFlagEnableRtMicroReflect ) != 0u &&
		 ( sampleFlags & kVisSampleFlagMicroReflect ) != 0u ) {
		raytracing::intersector<raytracing::triangle_data> reflInter;
		reflInter.assume_geometry_type( raytracing::geometry_type::triangle );
		reflInter.force_opacity( raytracing::forced_opacity::opaque );
		reflInter.accept_any_intersection( false );

		const float3 reflDir = ser_detail::sSafeNormalize3( reflect( -V, N ) );
		const raytracing::ray reflRay( rayOrigin, reflDir, bias, 1.0e4f );
		const auto rHit = reflInter.intersect( reflRay, sceneAccel );
		if ( rHit.type == raytracing::intersection_type::triangle ) {
			outReflectVis = clamp( rHit.distance * 0.1f, 0.15f, 0.85f );
			outRayCounts.z = 1u;
		} else {
			outRayCounts.w = 1u;
		}
	}
#else
	(void)worldPos;
	(void)N;
	(void)V;
	(void)L;
	(void)u;
	(void)sampleFlags;
	(void)sceneAccel;
#endif
}

inline float4 invokeMaterialVft( visible_function_table<float4( WaveShadeInput )> materialVft,
								 uint32_t rawVftIndex,
								 bool enableVft,
								 WaveShadeInput shadeIn ) {
	if ( enableVft && !is_null_visible_function_table( materialVft ) && !materialVft.empty() ) {
		const uint32_t tableSize = materialVft.size();
		const uint32_t safeIdx = rawVftIndex < tableSize ? rawVftIndex : ( rawVftIndex % tableSize );
		return materialVft[safeIdx]( shadeIn );
	}
	return serDispatchMaterialShaderByIndex( rawVftIndex, shadeIn );
}

} // namespace ser_metal

// ============================================================================
// Metal 3.1 [[visible]] Material Shaders (MTLVisibleFunctionTable Targets)
// Exact signature: float4(WaveShadeInput)
// ============================================================================

[[visible]] float4 shadeMaterialDielectric( WaveShadeInput input ) {
	ORRA_SER_NO_FP_CONTRACT
	return serShadeMaterialDielectric( input );
}

[[visible]] float4 shadeMaterialAnisotropicMetal( WaveShadeInput input ) {
	ORRA_SER_NO_FP_CONTRACT
	return serShadeMaterialAnisotropicMetal( input );
}

[[visible]] float4 shadeMaterialThinFilmIridescent( WaveShadeInput input ) {
	ORRA_SER_NO_FP_CONTRACT
	return serShadeMaterialThinFilmIridescent( input );
}

[[visible]] float4 shadeMaterialSubsurfaceOrganic( WaveShadeInput input ) {
	ORRA_SER_NO_FP_CONTRACT
	return serShadeMaterialSubsurfaceOrganic( input );
}

[[visible]] float4 shadeMaterialWetDecayedStone( WaveShadeInput input ) {
	ORRA_SER_NO_FP_CONTRACT
	return serShadeMaterialWetDecayedStone( input );
}

[[visible]] float4 shadeMaterialEmissiveCorona( WaveShadeInput input ) {
	ORRA_SER_NO_FP_CONTRACT
	return serShadeMaterialEmissiveCorona( input );
}

// ============================================================================
// Pass 0: Clear Per-Frame Visit Counters, Ray Telemetry & Output Buffer
// ============================================================================

kernel void tbdrClearWaveStateKernel( constant WaveCompactionUniformsGpu& u [[buffer( 0 )]],
									  device uint32_t* visitCounts [[buffer( 1 )]],
									  device uint32_t* rayStatsRaw [[buffer( 2 )]],
									  device float4* outShaded [[buffer( 3 )]],
									  uint gid [[thread_position_in_grid]] ) {
	if ( gid == 0u ) {
		rayStatsRaw[0] = 0u;
		rayStatsRaw[1] = 0u;
		rayStatsRaw[2] = 0u;
		rayStatsRaw[3] = 0u;
	}
	const uint32_t totalPixels = u.width * u.height;
	if ( gid < totalPixels ) {
		visitCounts[gid] = 0u;
		outShaded[gid] = float4( 0.0f );
	}
}

// ============================================================================
// Pass 1: Apple Silicon TBDR 8x8 Tile Material Classification
//         Uses O(1) 4-bit radix simd_ballot + popcount in a 1D 64-thread TG
//         (2 full 32-lane SIMD groups) with ZERO global or TG atomics!
// ============================================================================

kernel void tbdrClassifyTilesKernel( constant WaveCompactionUniformsGpu& u [[buffer( 0 )]],
									 device const VisBufferSampleGpu* visBuffer [[buffer( 1 )]],
									 device TileClassificationRecordGpu* tileRecords [[buffer( 2 )]],
									 uint2 tgid [[threadgroup_position_in_grid]],
									 uint lid [[thread_index_in_threadgroup]],
									 uint simdLane [[thread_index_in_simdgroup]],
									 uint simdId [[simdgroup_index_in_threadgroup]] ) {
	threadgroup uint32_t tgSimdCounts[2u * kSerMaxMaterialClasses];

	if ( lid < 2u * kSerMaxMaterialClasses ) {
		tgSimdCounts[lid] = 0u;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t lx = lid & ( kSerTileDimPx - 1u );
	const uint32_t ly = lid >> 3u;
	const uint32_t px = tgid.x * kSerTileDimPx + lx;
	const uint32_t py = tgid.y * kSerTileDimPx + ly;
	const bool inBounds = ( px < u.width ) && ( py < u.height );
	const uint32_t classLimit = clamp( u.activeClassCount, 1u, kSerMaxMaterialClasses );

	uint32_t cls = 0u;
	if ( inBounds ) {
		const VisBufferSampleGpu s = visBuffer[py * u.width + px];
		cls = min( s.materialClassId, classLimit - 1u );
	}

	// O(1) 4-bit radix SIMD ballot matches all lanes in this SIMD group sharing `cls` (0 atomics).
	const uint32_t validMask = ser_metal::simdBallotMask( inBounds );
	const uint32_t b0 = ser_metal::simdBallotMask( inBounds && ( ( cls & 1u ) != 0u ) );
	const uint32_t b1 = ser_metal::simdBallotMask( inBounds && ( ( cls & 2u ) != 0u ) );
	const uint32_t b2 = ser_metal::simdBallotMask( inBounds && ( ( cls & 4u ) != 0u ) );
	const uint32_t b3 = ser_metal::simdBallotMask( inBounds && ( ( cls & 8u ) != 0u ) );

	uint32_t sameMask = validMask;
	sameMask &= ( ( cls & 1u ) != 0u ) ? b0 : ~b0;
	sameMask &= ( ( cls & 2u ) != 0u ) ? b1 : ~b1;
	sameMask &= ( ( cls & 4u ) != 0u ) ? b2 : ~b2;
	sameMask &= ( ( cls & 8u ) != 0u ) ? b3 : ~b3;

	const uint32_t laneMask = ( 1u << simdLane ) - 1u;
	const uint32_t simdRank = popcount( sameMask & laneMask );
	if ( inBounds && simdRank == 0u ) {
		tgSimdCounts[simdId * kSerMaxMaterialClasses + cls] = popcount( sameMask );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lid == 0u && tgid.x < u.tilesX && tgid.y < u.tilesY ) {
		const uint32_t tileIdx = tgid.y * u.tilesX + tgid.x;
		TileClassificationRecordGpu rec;
		uint32_t mask = 0u;
		uint32_t uniqueCount = 0u;
		uint32_t totalPx = 0u;
		uint32_t domClass = 0u;
		uint32_t domCount = 0u;
		for ( uint32_t c = 0u; c < kSerMaxMaterialClasses; ++c ) {
			const uint32_t cnt = tgSimdCounts[c] + tgSimdCounts[kSerMaxMaterialClasses + c];
			rec.classCounts[c] = cnt;
			totalPx += cnt;
			if ( cnt > 0u ) {
				mask |= ( 1u << c );
				++uniqueCount;
				if ( cnt > domCount ) {
					domCount = cnt;
					domClass = c;
				}
			}
		}
		rec.tileX = tgid.x;
		rec.tileY = tgid.y;
		rec.materialBitmask = mask;
		rec.uniqueClassCount = uniqueCount;
		rec.totalTilePixels = totalPx;
		rec.dominantClassId = domClass;
		rec.tileIndex = tileIdx;
		rec.reserved = 0u;
		tileRecords[tileIdx] = rec;
	}
}

// ============================================================================
// Pass 2A-1: Parallel 256-Thread TG-SRAM + SIMD Tile-Block Exclusive Scan
//            Dispatched across ALL GPU cores (ceil(totalTiles / 256) TGs x 256
//            threads = 8 full SIMD groups per TG; zero half-SIMD launches).
// ============================================================================

kernel void tbdrWaveBlockScanKernel( constant WaveCompactionUniformsGpu& u [[buffer( 0 )]],
									 device const TileClassificationRecordGpu* tileRecords [[buffer( 1 )]],
									 device uint32_t* tileClassLocalOffsets [[buffer( 2 )]],
									 device uint32_t* blockClassTotals [[buffer( 3 )]],
									 uint tgId [[threadgroup_position_in_grid]],
									 uint lid [[thread_index_in_threadgroup]],
									 uint simdLane [[thread_index_in_simdgroup]],
									 uint simdId [[simdgroup_index_in_threadgroup]] ) {
	threadgroup uint32_t tgSimdSums[kSerMaxMaterialClasses * kSerPrefixSimdGroups];

	const uint32_t totalTiles = u.tilesX * u.tilesY;
	const uint32_t numBlocks = ( totalTiles + kSerPrefixBlockTiles - 1u ) / kSerPrefixBlockTiles;
	if ( tgId >= numBlocks ) {
		return;
	}

	const uint32_t tileIdx = tgId * kSerPrefixBlockTiles + lid;
	const bool inBounds = ( tileIdx < totalTiles );
	uint32_t localExcl[kSerMaxMaterialClasses];

	for ( uint32_t c = 0u; c < kSerMaxMaterialClasses; ++c ) {
		const uint32_t val = inBounds ? tileRecords[tileIdx].classCounts[c] : 0u;
		const uint32_t excl = simd_prefix_exclusive_sum( val );
		localExcl[c] = excl;
		if ( simdLane == ( kSerSimdWidth - 1u ) ) {
			tgSimdSums[c * kSerPrefixSimdGroups + simdId] = excl + val;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lid < kSerMaxMaterialClasses ) {
		const uint32_t base = lid * kSerPrefixSimdGroups;
		uint32_t run = 0u;
		for ( uint32_t s = 0u; s < kSerPrefixSimdGroups; ++s ) {
			const uint32_t v = tgSimdSums[base + s];
			tgSimdSums[base + s] = run;
			run += v;
		}
		blockClassTotals[tgId * kSerMaxMaterialClasses + lid] = run;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( inBounds ) {
		const uint32_t dstBase = tileIdx * kSerMaxMaterialClasses;
		for ( uint32_t c = 0u; c < kSerMaxMaterialClasses; ++c ) {
			tileClassLocalOffsets[dstBase + c] = localExcl[c] + tgSimdSums[c * kSerPrefixSimdGroups + simdId];
		}
	}
}

// ============================================================================
// Pass 2A-2: Parallel 256-Thread Block-Level Exclusive Prefix-Sum & Summary
//            8 full 32-lane SIMD groups scan block totals in parallel chunks
//            of 256 blocks (2 iterations at 4K vs 259,200 serial iterations!)
//            and write exact deterministic global + block offsets & summary.
// ============================================================================

kernel void computeWaveClassOffsetsKernel( constant WaveCompactionUniformsGpu& u [[buffer( 0 )]],
										   device uint32_t* blockClassOffsets [[buffer( 1 )]],
										   device WaveCompactionSummaryGpu* summary [[buffer( 2 )]],
										   uint lid [[thread_index_in_threadgroup]],
										   uint simdLane [[thread_index_in_simdgroup]],
										   uint simdId [[simdgroup_index_in_threadgroup]] ) {
	threadgroup uint32_t tgSimdSums[kSerMaxMaterialClasses * kSerPrefixSimdGroups];
	threadgroup uint32_t tgClassCarry[kSerMaxMaterialClasses];
	threadgroup uint32_t tgGlobalOffsets[kSerMaxMaterialClasses];

	const uint32_t totalTiles = u.tilesX * u.tilesY;
	const uint32_t numBlocks = ( totalTiles + kSerPrefixBlockTiles - 1u ) / kSerPrefixBlockTiles;

	if ( lid < kSerMaxMaterialClasses ) {
		tgClassCarry[lid] = 0u;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	for ( uint32_t chunkBase = 0u; chunkBase < numBlocks; chunkBase += kSerPrefixBlockTiles ) {
		const uint32_t b = chunkBase + lid;
		const bool inBlk = ( b < numBlocks );
		uint32_t localExcl[kSerMaxMaterialClasses];

		for ( uint32_t c = 0u; c < kSerMaxMaterialClasses; ++c ) {
			const uint32_t val = inBlk ? blockClassOffsets[b * kSerMaxMaterialClasses + c] : 0u;
			const uint32_t excl = simd_prefix_exclusive_sum( val );
			localExcl[c] = excl;
			if ( simdLane == ( kSerSimdWidth - 1u ) ) {
				tgSimdSums[c * kSerPrefixSimdGroups + simdId] = excl + val;
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( lid < kSerMaxMaterialClasses ) {
			const uint32_t base = lid * kSerPrefixSimdGroups;
			uint32_t run = tgClassCarry[lid];
			for ( uint32_t s = 0u; s < kSerPrefixSimdGroups; ++s ) {
				const uint32_t v = tgSimdSums[base + s];
				tgSimdSums[base + s] = run;
				run += v;
			}
			tgClassCarry[lid] = run;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( inBlk ) {
			const uint32_t dstBase = b * kSerMaxMaterialClasses;
			for ( uint32_t c = 0u; c < kSerMaxMaterialClasses; ++c ) {
				blockClassOffsets[dstBase + c] = localExcl[c] + tgSimdSums[c * kSerPrefixSimdGroups + simdId];
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( simdId == 0u ) {
		const uint32_t cnt = ( simdLane < kSerMaxMaterialClasses ) ? tgClassCarry[simdLane] : 0u;
		const uint32_t gOff = simd_prefix_exclusive_sum( cnt );
		const uint32_t totalPx = simd_sum( cnt );
		const uint32_t activeCls = simd_sum( ( simdLane < kSerMaxMaterialClasses && cnt > 0u ) ? 1u : 0u );
		const uint32_t clsWaves = ( simdLane < kSerMaxMaterialClasses && cnt > 0u )
									  ? ( ( cnt + kSerSimdWidth - 1u ) / kSerSimdWidth )
									  : 0u;
		const uint32_t maxClsWaves = simd_max( clsWaves );

		if ( simdLane < kSerMaxMaterialClasses ) {
			tgGlobalOffsets[simdLane] = gOff;
			summary[0].globalClassCounts[simdLane] = cnt;
			summary[0].globalClassOffsets[simdLane] = gOff;
		}
		if ( simdLane == 0u ) {
			summary[0].totalPixels = totalPx;
			summary[0].totalTiles = totalTiles;
			summary[0].totalSimdWaves = ( totalPx + kSerSimdWidth - 1u ) / kSerSimdWidth;
			summary[0].activeClassesUsed = activeCls;
			summary[0].tileImageblockBytes = kTileImageblockBytes;
			summary[0].maxClassWaveCount = maxClsWaves;
			summary[0].reserved0 = 0u;
			summary[0].reserved1 = 0u;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	for ( uint32_t chunkBase = 0u; chunkBase < numBlocks; chunkBase += kSerPrefixBlockTiles ) {
		const uint32_t b = chunkBase + lid;
		if ( b < numBlocks ) {
			const uint32_t dstBase = b * kSerMaxMaterialClasses;
			for ( uint32_t c = 0u; c < kSerMaxMaterialClasses; ++c ) {
				blockClassOffsets[dstBase + c] += tgGlobalOffsets[c];
			}
		}
	}
}

// ============================================================================
// Pass 2B: Deterministic 8x8 Tile Wave Compaction (100% Pixel Bijection)
//          O(1) 4-bit radix simd_ballot + popcount rank computation (eliminates
//          the O(lid) 2,016 TG-read serial loop; 0 global atomics).
// ============================================================================

kernel void compactMaterialWavesKernel( constant WaveCompactionUniformsGpu& u [[buffer( 0 )]],
										device const VisBufferSampleGpu* visBuffer [[buffer( 1 )]],
										device const uint32_t* tileClassLocalOffsets [[buffer( 2 )]],
										device const uint32_t* blockClassOffsets [[buffer( 3 )]],
										device WaveCompactionPixelRecord* compactedQueue [[buffer( 4 )]],
										uint2 tgid [[threadgroup_position_in_grid]],
										uint lid [[thread_index_in_threadgroup]],
										uint simdLane [[thread_index_in_simdgroup]],
										uint simdId [[simdgroup_index_in_threadgroup]] ) {
	threadgroup uint32_t tgTileClassBase[kSerMaxMaterialClasses];
	threadgroup uint32_t tgSimd0Counts[kSerMaxMaterialClasses];

	const uint32_t tileIdx = tgid.y * u.tilesX + tgid.x;
	const uint32_t blkIdx = tileIdx / kSerPrefixBlockTiles;
	if ( lid < kSerMaxMaterialClasses ) {
		tgTileClassBase[lid] = blockClassOffsets[blkIdx * kSerMaxMaterialClasses + lid] +
							   tileClassLocalOffsets[tileIdx * kSerMaxMaterialClasses + lid];
		tgSimd0Counts[lid] = 0u;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t lx = lid & ( kSerTileDimPx - 1u );
	const uint32_t ly = lid >> 3u;
	const uint32_t px = tgid.x * kSerTileDimPx + lx;
	const uint32_t py = tgid.y * kSerTileDimPx + ly;
	const bool inBounds = ( px < u.width ) && ( py < u.height );
	const uint32_t classLimit = clamp( u.activeClassCount, 1u, kSerMaxMaterialClasses );

	uint32_t cls = 0u;
	if ( inBounds ) {
		const VisBufferSampleGpu s = visBuffer[py * u.width + px];
		cls = min( s.materialClassId, classLimit - 1u );
	}

	const uint32_t validMask = ser_metal::simdBallotMask( inBounds );
	const uint32_t b0 = ser_metal::simdBallotMask( inBounds && ( ( cls & 1u ) != 0u ) );
	const uint32_t b1 = ser_metal::simdBallotMask( inBounds && ( ( cls & 2u ) != 0u ) );
	const uint32_t b2 = ser_metal::simdBallotMask( inBounds && ( ( cls & 4u ) != 0u ) );
	const uint32_t b3 = ser_metal::simdBallotMask( inBounds && ( ( cls & 8u ) != 0u ) );

	uint32_t sameMask = validMask;
	sameMask &= ( ( cls & 1u ) != 0u ) ? b0 : ~b0;
	sameMask &= ( ( cls & 2u ) != 0u ) ? b1 : ~b1;
	sameMask &= ( ( cls & 4u ) != 0u ) ? b2 : ~b2;
	sameMask &= ( ( cls & 8u ) != 0u ) ? b3 : ~b3;

	const uint32_t laneMask = ( 1u << simdLane ) - 1u;
	const uint32_t simdRank = popcount( sameMask & laneMask );
	if ( inBounds && simdId == 0u && simdRank == 0u ) {
		tgSimd0Counts[cls] = popcount( sameMask );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( inBounds ) {
		const uint32_t localRank = simdRank + ( ( simdId == 1u ) ? tgSimd0Counts[cls] : 0u );
		const uint32_t dstIdx = tgTileClassBase[cls] + localRank;

		WaveCompactionPixelRecord rec;
		rec.pixelX = px;
		rec.pixelY = py;
		rec.materialClassId = cls;
		rec.tileIndexAndRank = ( tileIdx << 8u ) | ( localRank & 0xFFu );
		compactedQueue[dstIdx] = rec;
	}
}

// ============================================================================
// Pass 3: Coherent Wave VisBuffer Shading via Register-Direct Execution +
//         MTLVisibleFunctionTable + Inline Metal 3.1 raytracing::intersector +
//         Live CrossPhysicsOpticCoupler + simd_sum->TG Ray Telemetry Reduction
// ============================================================================

kernel void shadeCompactedWavesVftKernel(
	constant WaveCompactionUniformsGpu& u [[buffer( 0 )]],
	device const VisBufferSampleGpu* visBuffer [[buffer( 1 )]],
	device const WaveMaterialDescriptorGpu* materials [[buffer( 2 )]],
	device const WaveCompactionPixelRecord* compactedQueue [[buffer( 3 )]],
	device const CrossPhysicsOpticalInputGpu* crossPhysicsInputs [[buffer( 4 )]],
	constant CrossPhysicsBatchUniformsGpu& crossUniforms [[buffer( 5 )]],
	device float4* outShaded [[buffer( 6 )]],
	device uint32_t* visitCounts [[buffer( 7 )]],
	visible_function_table<float4( WaveShadeInput )> materialVft [[buffer( 8 )]],
	raytracing::primitive_acceleration_structure sceneAccel [[buffer( 9 )]],
	device atomic_uint* rayStats [[buffer( 10 )]],
	uint gid [[thread_position_in_grid]],
	uint lid [[thread_index_in_threadgroup]],
	uint simdLane [[thread_index_in_simdgroup]],
	uint simdId [[simdgroup_index_in_threadgroup]],
	uint tgSize [[threads_per_threadgroup]] ) {
	ORRA_SER_NO_FP_CONTRACT
	// Compact per-SIMD-group ray stats reduction buffer (128 B <= 32,768 B TBDR cap).
	threadgroup uint4 tgRayStats[kSerPrefixSimdGroups];

	const uint32_t totalPixels = u.width * u.height;
	const bool active = ( gid < totalPixels );
	uint4 localRayCounts = uint4( 0u );

	if ( active ) {
		const WaveCompactionPixelRecord rec = compactedQueue[gid];
		const uint32_t px = rec.pixelX;
		const uint32_t py = rec.pixelY;
		const uint32_t pixelIdx = py * u.width + px;
		const VisBufferSampleGpu vis = visBuffer[pixelIdx];
		const bool validSurface = ( ( vis.flags & kVisSampleFlagValid ) != 0u ) && ( u.materialCount > 0u );

		float4 outRadiance;
		if ( !validSurface ) {
			outRadiance = float4( u.skyColorAndRayBias.xyz, 1.0f );
		} else {
			const uint32_t matSlot = min( vis.materialSlotId, u.materialCount - 1u );
			const WaveMaterialDescriptorGpu mat = materials[matSlot];

			CrossPhysicsOpticalOutputGpu crossOut = ser_metal::makeZeroCrossPhysicsOutput();
			bool hasCrossPhysics = false;
			if ( ( u.flags & kSerFlagEnableCrossPhysics ) != 0u &&
				 ( vis.flags & kVisSampleFlagCrossPhysics ) != 0u &&
				 vis.crossPhysicsIdx != kSerInvalidCrossPhysicsIdx &&
				 vis.crossPhysicsIdx < u.crossPhysicsCount ) {
				crossOut = evaluateCrossPhysicsOpticalCoupling( crossPhysicsInputs[vis.crossPhysicsIdx],
																crossUniforms );
				hasCrossPhysics = true;
			}

			const float3 worldPos = vis.worldPosAndDepth.xyz;
			const float3 N = ser_detail::sSafeNormalize3(
				hasCrossPhysics ? crossOut.perturbedNormalAndShimmer.xyz : vis.normalAndRoughness.xyz );
			const float3 V = ser_detail::sSafeNormalize3( u.cameraPosAndTime.xyz - worldPos );
			const float3 L = ser_detail::sSafeNormalize3( u.lightDirAndIntensity.xyz );

			float shadowVis = 1.0f;
			float reflectVis = 1.0f;
			ser_metal::traceInlineShadowAndReflect( worldPos, N, V, L, u, vis.flags, sceneAccel,
													localRayCounts, shadowVis, reflectVis );

			const WaveShadeInput shadeIn =
				serBuildWaveShadeInput( vis, mat, u, shadowVis, reflectVis, hasCrossPhysics, crossOut );
			const bool enableVft = ( u.flags & kSerFlagEnableVftDispatch ) != 0u;
			outRadiance = ser_metal::invokeMaterialVft( materialVft, mat.vftFunctionIndex, enableVft, shadeIn );
		}

		outShaded[pixelIdx] = outRadiance;
		// Pass 2B guarantees a 100% pixel bijection: every active lane owns a unique pixelIdx.
		visitCounts[pixelIdx] = 1u;
	}

	// Uniform simd_sum -> TG SRAM reduction: at most 1 global atomic per counter per TG (256x reduction).
	const uint32_t sg0 = simd_sum( localRayCounts.x );
	const uint32_t sg1 = simd_sum( localRayCounts.y );
	const uint32_t sg2 = simd_sum( localRayCounts.z );
	const uint32_t sg3 = simd_sum( localRayCounts.w );
	if ( simdLane == 0u ) {
		tgRayStats[simdId] = uint4( sg0, sg1, sg2, sg3 );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lid == 0u && rayStats != nullptr ) {
		const uint32_t simdGroups = ( tgSize + kSerSimdWidth - 1u ) / kSerSimdWidth;
		uint4 tgSum = uint4( 0u );
		for ( uint32_t s = 0u; s < simdGroups; ++s ) {
			tgSum += tgRayStats[s];
		}
		if ( tgSum.x != 0u ) {
			atomic_fetch_add_explicit( &rayStats[0], tgSum.x, memory_order_relaxed );
		}
		if ( tgSum.y != 0u ) {
			atomic_fetch_add_explicit( &rayStats[1], tgSum.y, memory_order_relaxed );
		}
		if ( tgSum.z != 0u ) {
			atomic_fetch_add_explicit( &rayStats[2], tgSum.z, memory_order_relaxed );
		}
		if ( tgSum.w != 0u ) {
			atomic_fetch_add_explicit( &rayStats[3], tgSum.w, memory_order_relaxed );
		}
	}
}

// ============================================================================
// Reference Kernel: Unsorted Scanline Shading Oracle (Exact < 1e-5 Comparison)
// ============================================================================

kernel void shadeUnsortedReferenceKernel(
	constant WaveCompactionUniformsGpu& u [[buffer( 0 )]],
	device const VisBufferSampleGpu* visBuffer [[buffer( 1 )]],
	device const WaveMaterialDescriptorGpu* materials [[buffer( 2 )]],
	device const CrossPhysicsOpticalInputGpu* crossPhysicsInputs [[buffer( 3 )]],
	constant CrossPhysicsBatchUniformsGpu& crossUniforms [[buffer( 4 )]],
	device float4* outShaded [[buffer( 5 )]],
	visible_function_table<float4( WaveShadeInput )> materialVft [[buffer( 6 )]],
	raytracing::primitive_acceleration_structure sceneAccel [[buffer( 7 )]],
	uint2 gid [[thread_position_in_grid]] ) {
	ORRA_SER_NO_FP_CONTRACT
	if ( gid.x >= u.width || gid.y >= u.height ) {
		return;
	}
	const uint32_t pixelIdx = gid.y * u.width + gid.x;
	const VisBufferSampleGpu vis = visBuffer[pixelIdx];
	if ( ( vis.flags & kVisSampleFlagValid ) == 0u ) {
		outShaded[pixelIdx] = float4( u.skyColorAndRayBias.xyz, 1.0f );
		return;
	}
	const uint32_t matSlot = ( u.materialCount > 0u ) ? min( vis.materialSlotId, u.materialCount - 1u ) : 0u;
	const WaveMaterialDescriptorGpu mat = materials[matSlot];

	CrossPhysicsOpticalOutputGpu crossOut = ser_metal::makeZeroCrossPhysicsOutput();
	bool hasCrossPhysics = false;
	if ( ( u.flags & kSerFlagEnableCrossPhysics ) != 0u &&
		 ( vis.flags & kVisSampleFlagCrossPhysics ) != 0u &&
		 vis.crossPhysicsIdx != kSerInvalidCrossPhysicsIdx &&
		 vis.crossPhysicsIdx < u.crossPhysicsCount ) {
		crossOut =
			evaluateCrossPhysicsOpticalCoupling( crossPhysicsInputs[vis.crossPhysicsIdx], crossUniforms );
		hasCrossPhysics = true;
	}

	const float3 worldPos = vis.worldPosAndDepth.xyz;
	const float3 N = ser_detail::sSafeNormalize3(
		hasCrossPhysics ? crossOut.perturbedNormalAndShimmer.xyz : vis.normalAndRoughness.xyz );
	const float3 V = ser_detail::sSafeNormalize3( u.cameraPosAndTime.xyz - worldPos );
	const float3 L = ser_detail::sSafeNormalize3( u.lightDirAndIntensity.xyz );

	float shadowVis = 1.0f;
	float reflectVis = 1.0f;
	uint4 ignoredRayCounts = uint4( 0u );
	ser_metal::traceInlineShadowAndReflect( worldPos, N, V, L, u, vis.flags, sceneAccel, ignoredRayCounts,
											shadowVis, reflectVis );
	(void)ignoredRayCounts;

	const WaveShadeInput shadeIn =
		serBuildWaveShadeInput( vis, mat, u, shadowVis, reflectVis, hasCrossPhysics, crossOut );
	const bool enableVft = ( u.flags & kSerFlagEnableVftDispatch ) != 0u;
	outShaded[pixelIdx] = ser_metal::invokeMaterialVft( materialVft, mat.vftFunctionIndex, enableVft, shadeIn );
}

// ============================================================================
// Live Cross-Physics Optical Coupler Batch Evaluation Kernel (CPU <-> GPU Parity)
// ============================================================================

kernel void evaluateCrossPhysicsOpticsKernel( constant CrossPhysicsBatchUniformsGpu& u [[buffer( 0 )]],
											  device const CrossPhysicsOpticalInputGpu* inputs [[buffer( 1 )]],
											  device CrossPhysicsOpticalOutputGpu* outputs [[buffer( 2 )]],
											  uint gid [[thread_position_in_grid]] ) {
	ORRA_SER_NO_FP_CONTRACT
	if ( gid >= u.count ) {
		return;
	}
	outputs[gid] = evaluateCrossPhysicsOpticalCoupling( inputs[gid], u );
}
