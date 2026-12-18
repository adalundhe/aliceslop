// ============================================================================
// OrraMetal Cutting-Edge Pillar 4 — Metal 3.1 Compute Kernels
//   1. evalDynamic4DGaussiansTo2D:
//      Evaluates 4D spacetime kinematics mu(t), quaternion rotation q(t),
//      temporal Gaussian opacity envelope alpha(t), optional 4D Hex-Plane
//      deformation field, world-to-screen EWA 2D Jacobian covariance,
//      normal-hint relighting, and bins visible splats into 16x16 screen tiles.
//   2. composite4DGSTilesWithDepth:
//      Uses dynamic [[threadgroup(0..1)]] SRAM (zero hard-coded per-tile
//      policy limit!) to perform data-race-free strided Bitonic front-to-back
//      Reversed-Z sorting and composites 4DGS splats against polygonal scene
//      depth & color with crisp Reversed-Z occlusion.
//
// 100% engine-generic. Compiled strictly with -std=metal3.1 -Wall -Werror.
// ============================================================================

#ifndef ORRA_RENDER_NEURAL_DYNAMIC_4DGS_AND_NEURAL_ENGINE_RUNTIME_H
#include "Engine/Render/Neural/Dynamic4DGSAndNeuralEngineRuntime.h"
#endif

using namespace metal;
using namespace engine::render::neural;

namespace d4gs_detail {

inline float3 sanitizeFinite3( float3 v ) {
	return float3( isfinite( v.x ) ? v.x : 0.0f, isfinite( v.y ) ? v.y : 0.0f, isfinite( v.z ) ? v.z : 0.0f );
}

inline float sanitizeFinite1( float v ) {
	return isfinite( v ) ? v : 0.0f;
}

} // namespace d4gs_detail

// ============================================================================
// Kernel 0: Compute Per-Tile Minimum Reversed-Z Scene Depth (Conservative Occluder)
// Any splat with depthZ < tileMinSceneDepth[tileId] - depthEps is strictly behind
// every opaque pixel in the tile and is culled BEFORE tile binning.
// ============================================================================
kernel void computeTileMinSceneDepth( constant Dynamic4DGSUniforms& u [[buffer( 0 )]],
									  constant Dynamic4DGSTileMeta& tileMeta [[buffer( 1 )]],
									  device const float* sceneDepth [[buffer( 2 )]],
									  device float* outTileMinDepth [[buffer( 3 )]],
									  uint2 gid [[thread_position_in_grid]],
									  uint2 localId [[thread_position_in_threadgroup]],
									  uint2 tgId [[threadgroup_position_in_grid]] ) {
	if ( tileMeta.tilesX == 0u || tileMeta.tilesY == 0u || tgId.x >= tileMeta.tilesX || tgId.y >= tileMeta.tilesY ) {
		return;
	}
	const uint width = ( isfinite( u.viewportAndDepthEps.x ) && u.viewportAndDepthEps.x > 0.0f )
						   ? uint( u.viewportAndDepthEps.x )
						   : 0u;
	const uint height = ( isfinite( u.viewportAndDepthEps.y ) && u.viewportAndDepthEps.y > 0.0f )
							? uint( u.viewportAndDepthEps.y )
							: 0u;

	const uint tid = localId.y * kD4gsTileSize + localId.x;
	threadgroup float tgMin[256];
	float d = 1e30f;
	if ( gid.x < width && gid.y < height ) {
		const float rawD = sceneDepth[gid.y * width + gid.x];
		d = ( isfinite( rawD ) && rawD >= 0.0f ) ? rawD : 0.0f;
	}
	tgMin[tid] = d;
	threadgroup_barrier( mem_flags::mem_threadgroup );

	for ( uint stride = 128u; stride > 0u; stride >>= 1u ) {
		if ( tid < stride ) {
			tgMin[tid] = min( tgMin[tid], tgMin[tid + stride] );
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}
	if ( tid == 0u ) {
		const uint tileId = tgId.y * tileMeta.tilesX + tgId.x;
		outTileMinDepth[tileId] = ( tgMin[0] < 1e20f ) ? tgMin[0] : 0.0f;
	}
}

// ============================================================================
// Kernel 1: Evaluate 4D Spacetime Gaussians -> 2D EWA Conic Splats & Tile Bin
// ============================================================================
kernel void evalDynamic4DGaussiansTo2D( constant Dynamic4DGSUniforms& u [[buffer( 0 )]],
										constant Dynamic4DGSTileMeta& tileMeta [[buffer( 1 )]],
										device const DynamicGaussian4DGpu* gaussians [[buffer( 2 )]],
										device const float* hexPlanes [[buffer( 3 )]],
										device EvaluatedSplat2DGpu* outSplats [[buffer( 4 )]],
										device atomic_uint* tileCounts [[buffer( 5 )]],
										device uint* tileSplatIndices [[buffer( 6 )]],
										device atomic_uint* visibleCounter [[buffer( 7 )]],
										device const float* tileMinSceneDepth [[buffer( 8 )]],
										uint gid [[thread_position_in_grid]],
										uint simdLane [[thread_index_in_simdgroup]],
										uint simdGroup [[simdgroup_index_in_threadgroup]],
										uint simdSize [[threads_per_simdgroup]],
										uint numSimdGroups [[simdgroups_per_threadgroup]] ) {
	EvaluatedSplat2DGpu sp;
	sp.screenPosX = 0.0f;
	sp.screenPosY = 0.0f;
	sp.depthZ = -1.0f;
	sp.conicCovInvX = 0.0f;
	sp.conicCovInvY = 0.0f;
	sp.conicCovInvZ = 0.0f;
	sp.radiusPx = 0.0f;
	sp.colorR = 0.0f;
	sp.colorG = 0.0f;
	sp.colorB = 0.0f;
	sp.alpha = 0.0f;
	sp.gaussianIdx = gid;

	bool isVisible = false;
	if ( gid < u.gaussianCount ) {
		sp = d4gsEvaluateGaussian4D( gaussians[gid], gid, u, tileMeta, hexPlanes );
		outSplats[gid] = sp;
		isVisible = ( sp.radiusPx > 0.0f && sp.alpha > u.lightDirAndMinAlpha.w );
	}

	// TG-SRAM Ballot+Prefix reduction for visibleCounter[0]: 1 global atomic per 256-thread TG!
	const uint simdVis = simd_sum( isVisible ? 1u : 0u );
	threadgroup uint tgSimdVis[32];
	if ( simdLane == 0u && simdGroup < 32u ) {
		tgSimdVis[simdGroup] = simdVis;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( simdGroup == 0u ) {
		const uint sgCount = min( numSimdGroups, 32u );
		uint grpSum = 0u;
		for ( uint g = simdLane; g < sgCount; g += simdSize ) {
			grpSum += tgSimdVis[g];
		}
		const uint tgVisTotal = simd_sum( grpSum );
		if ( simdLane == 0u && tgVisTotal > 0u ) {
			atomic_fetch_add_explicit( &visibleCounter[0], tgVisTotal, memory_order_relaxed );
		}
	}

	if ( !isVisible || ( u.flags & kD4gsUniformFlagTileBinning ) == 0u ) {
		return;
	}

	const uint tilesXU = tileMeta.tilesX;
	const uint tilesYU = tileMeta.tilesY;
	const uint maxPerTile = min( tileMeta.maxSplatsPerTile, kD4gsHwMaxTileSplats );
	if ( tilesXU == 0u || tilesYU == 0u || maxPerTile == 0u ) {
		return;
	}

	const int tilesX = int( tilesXU );
	const int tilesY = int( tilesYU );
	const float invTile = 1.0f / float( kD4gsTileSize );
	const float depthEps = max( u.viewportAndDepthEps.z, 0.0f );
	const int minTX = clamp( int( floor( ( sp.screenPosX - sp.radiusPx ) * invTile ) ), 0, tilesX - 1 );
	const int maxTX = clamp( int( floor( ( sp.screenPosX + sp.radiusPx ) * invTile ) ), 0, tilesX - 1 );
	const int minTY = clamp( int( floor( ( sp.screenPosY - sp.radiusPx ) * invTile ) ), 0, tilesY - 1 );
	const int maxTY = clamp( int( floor( ( sp.screenPosY + sp.radiusPx ) * invTile ) ), 0, tilesY - 1 );

	const uint totalTiles = tilesXU * tilesYU;
	for ( int ty = minTY; ty <= maxTY; ++ty ) {
		for ( int tx = minTX; tx <= maxTX; ++tx ) {
			const uint tileId = uint( ty ) * tilesXU + uint( tx );
			if ( tileId >= totalTiles ) {
				continue;
			}
			// Cull splats strictly occluded behind every opaque pixel in this tile BEFORE
			// inserting into the tile bin so hidden background splats never evict foreground splats!
			if ( u.depthCompositeEnable != 0u && sp.depthZ < ( tileMinSceneDepth[tileId] - depthEps ) ) {
				continue;
			}
			// Skip global atomic once tile has already exceeded maxPerTile (overflow flag already set).
			if ( atomic_load_explicit( &tileCounts[tileId], memory_order_relaxed ) <= maxPerTile ) {
				const uint slot = atomic_fetch_add_explicit( &tileCounts[tileId], 1u, memory_order_relaxed );
				if ( slot < maxPerTile ) {
					tileSplatIndices[tileId * maxPerTile + slot] = gid;
				}
			}
		}
	}
}

// ============================================================================
// Kernel 2: Dynamic-SRAM Bitonic Front-to-Back Sort & Reversed-Z Depth Composite
// ============================================================================
kernel void composite4DGSTilesWithDepth( constant Dynamic4DGSUniforms& u [[buffer( 0 )]],
										 constant Dynamic4DGSTileMeta& tileMeta [[buffer( 1 )]],
										 device const EvaluatedSplat2DGpu* splats [[buffer( 2 )]],
										 device const uint* tileCounts [[buffer( 3 )]],
										 device const uint* tileSplatIndices [[buffer( 4 )]],
										 device const float4* sceneColor [[buffer( 5 )]],
										 device const float* sceneDepth [[buffer( 6 )]],
										 device float4* outPixels [[buffer( 7 )]],
										 device const float* tileMinSceneDepth [[buffer( 8 )]],
										 texture2d<float, access::write> outTex [[texture( 0 )]],
										 threadgroup float* tgDepths [[threadgroup( 0 )]],
										 threadgroup uint* tgIndices [[threadgroup( 1 )]],
										 uint2 gid [[thread_position_in_grid]],
										 uint2 localId [[thread_position_in_threadgroup]],
										 uint2 tgId [[threadgroup_position_in_grid]],
										 uint simdLane [[thread_index_in_simdgroup]],
										 uint simdGroup [[simdgroup_index_in_threadgroup]],
										 uint numSimdGroups [[simdgroups_per_threadgroup]] ) {
	const uint tilesX = tileMeta.tilesX;
	const uint tilesY = tileMeta.tilesY;
	if ( tilesX == 0u || tilesY == 0u || tgId.x >= tilesX || tgId.y >= tilesY ) {
		return;
	}

	const uint maxPerTile = min( tileMeta.maxSplatsPerTile, kD4gsHwMaxTileSplats );
	if ( maxPerTile < 16u ) {
		return;
	}

	// Largest power of two <= maxPerTile (config enforces exact power-of-two).
	uint sortN = 16u;
	while ( ( sortN << 1u ) <= maxPerTile ) {
		sortN <<= 1u;
	}

	const uint tid = localId.y * kD4gsTileSize + localId.x;
	const uint tgThreads = kD4gsTileSize * kD4gsTileSize;
	const uint tileId = tgId.y * tilesX + tgId.x;
	const uint rawTileCount = tileCounts[tileId];
	const uint count = min( rawTileCount, sortN );
	const float depthEps = max( u.viewportAndDepthEps.z, 0.0f );
	const float minAlpha = u.lightDirAndMinAlpha.w;

	threadgroup uint tgSgCounts[16];
	threadgroup uint tgTotalCands;
	threadgroup float tgCandDepth[256];
	threadgroup uint tgCandIdx[256];

	if ( rawTileCount <= sortN ) {
		if ( count == 1u ) {
			if ( tid == 0u ) {
				const uint sIdx = tileSplatIndices[tileId * maxPerTile];
				if ( sIdx < u.gaussianCount ) {
					tgIndices[0] = sIdx;
					tgDepths[0] = splats[sIdx].depthZ;
				} else {
					tgIndices[0] = 0xFFFFFFFFu;
					tgDepths[0] = -1e30f;
				}
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
		} else if ( count >= 2u ) {
			// Tight power-of-two sort size nextPow2(count) <= sortN (avoids sorting empty padding!).
			const uint activeSortN = 1u << ( 32u - clz( count - 1u ) );
			for ( uint idx = tid; idx < activeSortN; idx += tgThreads ) {
				if ( idx < count ) {
					const uint sIdx = tileSplatIndices[tileId * maxPerTile + idx];
					if ( sIdx < u.gaussianCount ) {
						tgIndices[idx] = sIdx;
						tgDepths[idx] = splats[sIdx].depthZ;
					} else {
						tgIndices[idx] = 0xFFFFFFFFu;
						tgDepths[idx] = -1e30f;
					}
				} else {
					tgIndices[idx] = 0xFFFFFFFFu;
					tgDepths[idx] = -1e30f;
				}
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );

			// Data-race-free strided parallel Bitonic Sort in descending Reversed-Z depth order
			// (larger depthZ = closer to camera = front first; tie-break by smaller gaussianIdx).
			for ( uint k = 2u; k <= activeSortN; k <<= 1u ) {
				for ( uint j = k >> 1u; j > 0u; j >>= 1u ) {
					for ( uint idx = tid; idx < activeSortN; idx += tgThreads ) {
						const uint ixj = idx ^ j;
						if ( ixj > idx ) {
							const bool ascending = ( ( idx & k ) == 0u );
							const float dA = tgDepths[idx];
							const float dB = tgDepths[ixj];
							const uint iA = tgIndices[idx];
							const uint iB = tgIndices[ixj];
							const bool doSwap = ascending ? ( dA < dB || ( dA == dB && iA > iB ) )
														  : ( dA > dB || ( dA == dB && iA < iB ) );
							if ( doSwap ) {
								tgDepths[idx] = dB;
								tgDepths[ixj] = dA;
								tgIndices[idx] = iB;
								tgIndices[ixj] = iA;
							}
						}
					}
					threadgroup_barrier( mem_flags::mem_threadgroup );
				}
			}
		}
	} else {
		// Append-order-independent parallel TG top-K selection across all 256 threads in TG SRAM:
		// deterministically retains the exact top-sortN nearest unoccluded splats overlapping this
		// tile via lock-free SIMD-prefix compaction + parallel bitonic reduction (zero serial tid==0 sort!).
		for ( uint idx = tid; idx < sortN; idx += tgThreads ) {
			tgIndices[idx] = 0xFFFFFFFFu;
			tgDepths[idx] = -1e30f;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		const int txi = int( tgId.x );
		const int tyi = int( tgId.y );
		const int tilesXi = int( tilesX );
		const int tilesYi = int( tilesY );
		const float invTile = 1.0f / float( kD4gsTileSize );
		const float tileMinD = tileMinSceneDepth[tileId];
		const uint sgCount = min( numSimdGroups, 16u );

		for ( uint base = 0u; base < u.gaussianCount; base += tgThreads ) {
			const float worstD = tgDepths[sortN - 1u];
			const uint worstI = tgIndices[sortN - 1u];

			bool isCand = false;
			float candD = -1e30f;
			uint candI = 0xFFFFFFFFu;

			const uint sIdx = base + tid;
			if ( sIdx < u.gaussianCount ) {
				const EvaluatedSplat2DGpu sp = splats[sIdx];
				if ( sp.radiusPx > 0.0f && sp.alpha > minAlpha &&
					 ( u.depthCompositeEnable == 0u || sp.depthZ >= ( tileMinD - depthEps ) ) ) {
					const int minTX = clamp( int( floor( ( sp.screenPosX - sp.radiusPx ) * invTile ) ), 0, tilesXi - 1 );
					const int maxTX = clamp( int( floor( ( sp.screenPosX + sp.radiusPx ) * invTile ) ), 0, tilesXi - 1 );
					const int minTY = clamp( int( floor( ( sp.screenPosY - sp.radiusPx ) * invTile ) ), 0, tilesYi - 1 );
					const int maxTY = clamp( int( floor( ( sp.screenPosY + sp.radiusPx ) * invTile ) ), 0, tilesYi - 1 );
					if ( txi >= minTX && txi <= maxTX && tyi >= minTY && tyi <= maxTY ) {
						if ( sp.depthZ > worstD || ( sp.depthZ == worstD && sIdx < worstI ) ) {
							isCand = true;
							candD = sp.depthZ;
							candI = sIdx;
						}
					}
				}
			}

			// Lock-free SIMD+TG prefix compaction of qualifying candidates into tgCandDepth/tgCandIdx.
			const uint flag = isCand ? 1u : 0u;
			const uint lanePrefix = simd_prefix_exclusive_sum( flag );
			const uint sgSum = simd_sum( flag );
			if ( simdLane == 0u && simdGroup < 16u ) {
				tgSgCounts[simdGroup] = sgSum;
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );

			if ( simdGroup == 0u ) {
				const uint val = ( simdLane < sgCount ) ? tgSgCounts[simdLane] : 0u;
				const uint sgPref = simd_prefix_exclusive_sum( val );
				const uint total = simd_sum( val );
				if ( simdLane < sgCount ) {
					tgSgCounts[simdLane] = sgPref;
				}
				if ( simdLane == 0u ) {
					tgTotalCands = total;
				}
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );

			const uint candN = min( tgTotalCands, 256u );
			if ( candN == 0u ) {
				continue;
			}

			if ( isCand && simdGroup < 16u ) {
				const uint slot = tgSgCounts[simdGroup] + lanePrefix;
				if ( slot < 256u ) {
					tgCandDepth[slot] = candD;
					tgCandIdx[slot] = candI;
				}
			}

			if ( candN > 1u ) {
				const uint candPow2 = 1u << ( 32u - clz( candN - 1u ) );
				if ( tid >= candN && tid < candPow2 ) {
					tgCandDepth[tid] = -1e30f;
					tgCandIdx[tid] = 0xFFFFFFFFu;
				}
				threadgroup_barrier( mem_flags::mem_threadgroup );

				// Parallel bitonic sort of compacted candidates [0..candPow2-1] in descending depth order.
				for ( uint k = 2u; k <= candPow2; k <<= 1u ) {
					for ( uint j = k >> 1u; j > 0u; j >>= 1u ) {
						const uint ixj = tid ^ j;
						if ( tid < candPow2 && ixj > tid ) {
							const bool desc = ( ( tid & k ) == 0u );
							const float dA = tgCandDepth[tid];
							const float dB = tgCandDepth[ixj];
							const uint iA = tgCandIdx[tid];
							const uint iB = tgCandIdx[ixj];
							const bool doSwap = desc ? ( dA < dB || ( dA == dB && iA > iB ) )
													 : ( dA > dB || ( dA == dB && iA < iB ) );
							if ( doSwap ) {
								tgCandDepth[tid] = dB;
								tgCandDepth[ixj] = dA;
								tgCandIdx[tid] = iB;
								tgCandIdx[ixj] = iA;
							}
						}
						threadgroup_barrier( mem_flags::mem_threadgroup );
					}
				}
			} else {
				threadgroup_barrier( mem_flags::mem_threadgroup );
			}

			// Parallel Batcher bitonic top-K split: merge best mergeM sorted candidates against the
			// tail of tgDepths[sortN - mergeM .. sortN - 1], forming an exact top-sortN bitonic sequence!
			const uint mergeM = min( candN, sortN );
			if ( tid < mergeM ) {
				const uint dstIdx = ( sortN - mergeM ) + tid;
				const uint srcIdx = ( mergeM - 1u ) - tid;
				const float curD = tgDepths[dstIdx];
				const uint curI = tgIndices[dstIdx];
				const float newD = tgCandDepth[srcIdx];
				const uint newI = tgCandIdx[srcIdx];
				if ( newD > curD || ( newD == curD && newI < curI ) ) {
					tgDepths[dstIdx] = newD;
					tgIndices[dstIdx] = newI;
				}
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );

			// Single parallel bitonic merge pass (log2(sortN) stages) restores exact descending order!
			for ( uint j = sortN >> 1u; j > 0u; j >>= 1u ) {
				for ( uint idx = tid; idx < sortN; idx += tgThreads ) {
					const uint ixj = idx ^ j;
					if ( ixj > idx ) {
						const float dA = tgDepths[idx];
						const float dB = tgDepths[ixj];
						const uint iA = tgIndices[idx];
						const uint iB = tgIndices[ixj];
						if ( dA < dB || ( dA == dB && iA > iB ) ) {
							tgDepths[idx] = dB;
							tgDepths[ixj] = dA;
							tgIndices[idx] = iB;
							tgIndices[ixj] = iA;
						}
					}
				}
				threadgroup_barrier( mem_flags::mem_threadgroup );
			}
		}
	}

	const uint texW = outTex.get_width();
	const uint texH = outTex.get_height();
	const uint width = ( isfinite( u.viewportAndDepthEps.x ) && u.viewportAndDepthEps.x > 0.0f )
						   ? min( uint( min( u.viewportAndDepthEps.x, float( texW ) ) ), texW )
						   : 0u;
	const uint height = ( isfinite( u.viewportAndDepthEps.y ) && u.viewportAndDepthEps.y > 0.0f )
							? min( uint( min( u.viewportAndDepthEps.y, float( texH ) ) ), texH )
							: 0u;
	if ( width == 0u || height == 0u || gid.x >= width || gid.y >= height ) {
		return;
	}

	const uint pixIdx = gid.y * width + gid.x;
	const float4 bg = sceneColor[pixIdx];
	const float bgDepth = sceneDepth[pixIdx];
	const float pxX = float( gid.x ) + 0.5f;
	const float pxY = float( gid.y ) + 0.5f;
	const float earlyOutT = u.lightColorAndEarlyOut.w;
	const float maxAlpha = u.ambientColorAndMaxAlpha.w;

	float3 accumRgb = float3( 0.0f );
	float transmittance = 1.0f;

	for ( uint i = 0u; i < count; ++i ) {
		const uint sIdx = tgIndices[i];
		if ( sIdx == 0xFFFFFFFFu ) {
			break;
		}
		const float sDepth = tgDepths[i];
		// Reversed-Z depth test: larger depthZ is nearer; once splat falls behind scene occluder,
		// all subsequent sorted splats are also behind it.
		if ( u.depthCompositeEnable != 0u && sDepth < ( bgDepth - depthEps ) ) {
			break;
		}
		const EvaluatedSplat2DGpu sp = splats[sIdx];
		const float a = d4gsEvaluateSplatAlphaAtPixel( sp, pxX, pxY, maxAlpha );
		if ( a < minAlpha ) {
			continue;
		}
		accumRgb += transmittance * a * float3( sp.colorR, sp.colorG, sp.colorB );
		transmittance *= ( 1.0f - a );
		if ( transmittance < earlyOutT ) {
			break;
		}
	}

	const float3 safeBg = max( d4gs_detail::sanitizeFinite3( bg.xyz ), float3( 0.0f ) );
	const float3 compRgb = d4gs_detail::sanitizeFinite3( accumRgb + transmittance * safeBg );
	const float coverage = clamp( d4gs_detail::sanitizeFinite1( 1.0f - transmittance ), 0.0f, 1.0f );
	const float4 outColor = float4( max( compRgb, float3( 0.0f ) ), coverage );

	outPixels[pixIdx] = outColor;
	outTex.write( outColor, gid );
}
