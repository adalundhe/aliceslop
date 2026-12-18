// ============================================================================
// Unified GPU Scene Layer — Metal 3.1 Compute Shaders
//
// Compiles cleanly with:
//   -std=metal3.1 -fmetal-math-mode=safe -Werror
//
// Kernels:
//   1. gpuSceneResetCullStateKernel           : Resets counters, phase ranges,
//                                               indirect args & vis bitset
//   2. gpuSceneUpdateBoundsKernel             : Parallel exact spectral-norm
//                                               world sphere + OBB->AABB update
//   3. gpuSceneCullAndClassifyKernel          : Split 2-Phase Frustum + Reversed-Z
//                                               MIN Hi-Z cull separating
//                                               Simple-Static vs Complex/Skinned/
//                                               Foliage instances into disjoint
//                                               indirect draw buffers via 32-wide
//                                               SIMD-group prefix compaction
//   4. gpuSceneFinalizeDispatchArgsKernel     : Populates Phase-1/Phase-2 draw
//                                               slice ranges & indirect dispatch
//                                               args for Phase 2 & remap passes
//   5. gpuSceneBuildInstanceClusterRemapKernel: Expands visible instances + DAG
//                                               root ranges on GPU into flat
//                                               GpuInstanceClusterRemap[] so
//                                               shared meshes preserve per-entity
//                                               transforms, motion, materials &
//                                               deformers!
// ============================================================================

#ifndef ORRA_RENDER_SCENE_GPU_SCENE_H_INCLUDED
#include "GpuScene.h"
#endif

using namespace metal;
using namespace engine::render::scene;

namespace gs_detail {

struct GpuDrawIndexedIndirectArgsAtomic {
	uint32_t indexCount;
	atomic_uint instanceCount;
	uint32_t indexStart;
	int32_t baseVertex;
	uint32_t baseInstance;
};
static_assert( sizeof( GpuDrawIndexedIndirectArgsAtomic ) == sizeof( GpuDrawIndexedIndirectArgs ),
			   "Atomic draw args must match GpuDrawIndexedIndirectArgs" );

struct GpuSceneCountersAtomic {
	atomic_uint totalTested;
	atomic_uint frustumCulled;
	atomic_uint hiZCulled;
	atomic_uint inactiveSkipped;
	atomic_uint simpleStaticVisible;
	atomic_uint complexDynamicVisible;
	atomic_uint phase1Visible;
	atomic_uint phase2Candidates;
	atomic_uint phase2Visible;
	atomic_uint boundsUpdated;
	atomic_uint simpleOverflow;
	atomic_uint complexOverflow;
	atomic_uint simdCompactionBatches;
	atomic_uint subPixelCulled;
	atomic_uint remapEntryCount;
	atomic_uint remapOverflow;
};
static_assert( sizeof( GpuSceneCountersAtomic ) == sizeof( GpuSceneCounters ),
			   "Atomic counters must match GpuSceneCounters" );

inline uint32_t simdBallotMask( bool cond ) {
	return static_cast<uint32_t>( static_cast<simd_vote::vote_t>( simd_ballot( cond ) ) );
}

inline bool isVisibleBitSet( const device uint32_t* bits, uint32_t wordCount, uint32_t idx ) {
	const uint32_t w = idx >> 5u;
	if ( w >= wordCount ) {
		return false;
	}
	return ( ( bits[w] >> ( idx & 31u ) ) & 1u ) != 0u;
}

// 6-plane inward-facing frustum test against both exact spectral-norm world sphere and tight world AABB.
inline bool testFrustumWorldBounds( constant float4* planes, float4 worldSphere, float3 worldExtent ) {
	const float3 c = worldSphere.xyz;
	const float r = worldSphere.w;
	for ( uint32_t p = 0u; p < 6u; ++p ) {
		const float4 pl = planes[p];
		const float signedDist = dot( c, pl.xyz ) + pl.w;
		if ( signedDist + r < -0.001f ) {
			return false;
		}
		const float aabbReach = dot( worldExtent, abs( pl.xyz ) );
		if ( signedDist + aabbReach < -0.001f ) {
			return false;
		}
	}
	return true;
}

struct ProjectedAabbScreen {
	float2 uvMin;
	float2 uvMax;
	float boxMaxZ;
	bool valid;
};

// 1-Matmul + 7-Add world AABB projection into Metal NDC [0, 1] Reversed-Z screen rectangle.
inline ProjectedAabbScreen projectWorldAabb( float4x4 viewProj, float3 center, float3 extent ) {
	ProjectedAabbScreen out;
	out.uvMin = float2( 0.0f );
	out.uvMax = float2( 1.0f );
	out.boxMaxZ = 1.0f;
	out.valid = false;

	const float3 bMin = center - extent;
	const float3 span = extent * 2.0f;
	const float4 c000 = viewProj * float4( bMin, 1.0f );
	const float4 ex = viewProj[0] * span.x;
	const float4 ey = viewProj[1] * span.y;
	const float4 ez = viewProj[2] * span.z;

	const float4 c100 = c000 + ex;
	const float4 c010 = c000 + ey;
	const float4 c110 = c100 + ey;
	const float4 c001 = c000 + ez;
	const float4 c101 = c100 + ez;
	const float4 c011 = c010 + ez;
	const float4 c111 = c110 + ez;

	const float minW = min( min( min( c000.w, c100.w ), min( c010.w, c110.w ) ),
							min( min( c001.w, c101.w ), min( c011.w, c111.w ) ) );
	const float maxZSubW =
		max( max( max( c000.z - c000.w, c100.z - c100.w ), max( c010.z - c010.w, c110.z - c110.w ) ),
			 max( max( c001.z - c001.w, c101.z - c101.w ), max( c011.z - c011.w, c111.z - c111.w ) ) );
	if ( minW <= 1e-4f || maxZSubW >= 0.0f ) {
		return out; // Straddling near plane: conservatively visible!
	}

	const float inv000 = 1.0f / c000.w;
	const float inv100 = 1.0f / c100.w;
	const float inv010 = 1.0f / c010.w;
	const float inv110 = 1.0f / c110.w;
	const float inv001 = 1.0f / c001.w;
	const float inv101 = 1.0f / c101.w;
	const float inv011 = 1.0f / c011.w;
	const float inv111 = 1.0f / c111.w;

	const float2 ndcMin =
		min( min( min( c000.xy * inv000, c100.xy * inv100 ), min( c010.xy * inv010, c110.xy * inv110 ) ),
			 min( min( c001.xy * inv001, c101.xy * inv101 ), min( c011.xy * inv011, c111.xy * inv111 ) ) );
	const float2 ndcMax =
		max( max( max( c000.xy * inv000, c100.xy * inv100 ), max( c010.xy * inv010, c110.xy * inv110 ) ),
			 max( max( c001.xy * inv001, c101.xy * inv101 ), max( c011.xy * inv011, c111.xy * inv111 ) ) );
	out.boxMaxZ = saturate(
		max( max( max( c000.z * inv000, c100.z * inv100 ), max( c010.z * inv010, c110.z * inv110 ) ),
			 max( max( c001.z * inv001, c101.z * inv101 ), max( c011.z * inv011, c111.z * inv111 ) ) ) );

	out.uvMin = clamp( float2( 0.5f + 0.5f * ndcMin.x, 0.5f - 0.5f * ndcMax.y ), float2( 0.0f ), float2( 1.0f ) );
	out.uvMax = clamp( float2( 0.5f + 0.5f * ndcMax.x, 0.5f - 0.5f * ndcMin.y ), float2( 0.0f ), float2( 1.0f ) );
	out.valid = true;
	return out;
}

// Conservative Reversed-Z MIN Hi-Z occlusion test. Returns true if VISIBLE, false if PROVABLY OCCLUDED.
inline bool testHiZRectVisible( ProjectedAabbScreen proj, float4 viewportAndHiZ,
								texture2d<float, access::sample> hiZTex ) {
	if ( !proj.valid ) {
		return true;
	}
	const uint32_t mipCount = uint32_t( viewportAndHiZ.z );
	if ( mipCount == 0u || viewportAndHiZ.x < 1.0f || viewportAndHiZ.y < 1.0f ) {
		return true;
	}

	const float2 hiZSize = viewportAndHiZ.xy;
	const float2 rectPx = max( ( proj.uvMax - proj.uvMin ) * hiZSize, float2( 1.0f ) );
	const float maxDim = max( rectPx.x, rectPx.y );
	uint32_t mip = min( uint32_t( ceil( log2( maxDim ) ) ), mipCount - 1u );

	uint32_t mipW = max( 1u, hiZTex.get_width( mip ) );
	uint32_t mipH = max( 1u, hiZTex.get_height( mip ) );
	uint2 pxMin = uint2( clamp( floor( proj.uvMin * float2( mipW, mipH ) ), float2( 0.0f ),
								float2( float( mipW - 1u ), float( mipH - 1u ) ) ) );
	uint2 pxMax = uint2( clamp( floor( proj.uvMax * float2( mipW, mipH ) ), float2( 0.0f ),
								float2( float( mipW - 1u ), float( mipH - 1u ) ) ) );

	while ( max( pxMax.x - pxMin.x, pxMax.y - pxMin.y ) > 1u && ( mip + 1u ) < mipCount ) {
		++mip;
		mipW = max( 1u, hiZTex.get_width( mip ) );
		mipH = max( 1u, hiZTex.get_height( mip ) );
		pxMin = uint2( clamp( floor( proj.uvMin * float2( mipW, mipH ) ), float2( 0.0f ),
							  float2( float( mipW - 1u ), float( mipH - 1u ) ) ) );
		pxMax = uint2( clamp( floor( proj.uvMax * float2( mipW, mipH ) ), float2( 0.0f ),
							  float2( float( mipW - 1u ), float( mipH - 1u ) ) ) );
	}

	const float d00 = hiZTex.read( pxMin, mip ).x;
	const float d10 = hiZTex.read( uint2( pxMax.x, pxMin.y ), mip ).x;
	const float d01 = hiZTex.read( uint2( pxMin.x, pxMax.y ), mip ).x;
	const float d11 = hiZTex.read( pxMax, mip ).x;
	const float occMinDepth = min( min( d00, d10 ), min( d01, d11 ) );

	// Reversed-Z: closer objects have LARGER Z; occluded iff nearest box Z < farthest occluder Z.
	return ( proj.boxMaxZ + viewportAndHiZ.w ) >= occMinDepth;
}

} // namespace gs_detail

// ============================================================================
// Kernel 1: Reset Per-Frame Cull Counters, Phase Ranges, Args & Vis Bitset
// ============================================================================
kernel void gpuSceneResetCullStateKernel( constant GpuCameraFrameData& cam [[buffer( 0 )]],
										  device uint32_t* currVisibleBits [[buffer( 1 )]],
										  device GpuDrawIndexedIndirectArgs* simpleSummaryArgs [[buffer( 2 )]],
										  device GpuDrawIndexedIndirectArgs* complexSummaryArgs [[buffer( 3 )]],
										  device GpuDispatchIndirectArgs* simpleDispatchArgs [[buffer( 4 )]],
										  device GpuDispatchIndirectArgs* complexDispatchArgs [[buffer( 5 )]],
										  device GpuDispatchIndirectArgs* phase2DispatchArgs [[buffer( 6 )]],
										  device GpuSceneCounters* counters [[buffer( 7 )]],
										  device GpuPhaseDrawRange* simplePhaseRange [[buffer( 8 )]],
										  device GpuPhaseDrawRange* complexPhaseRange [[buffer( 9 )]],
										  device GpuDispatchIndirectArgs* remapDispatchArgs [[buffer( 10 )]],
										  uint32_t tid [[thread_position_in_grid]] ) {
	if ( tid < cam.visibleBitWordCount ) {
		currVisibleBits[tid] = 0u;
	}
	if ( tid == 0u ) {
		simpleSummaryArgs->indexCount = 0u;
		simpleSummaryArgs->instanceCount = 0u;
		simpleSummaryArgs->indexStart = 0u;
		simpleSummaryArgs->baseVertex = 0;
		simpleSummaryArgs->baseInstance = 0u;

		complexSummaryArgs->indexCount = 0u;
		complexSummaryArgs->instanceCount = 0u;
		complexSummaryArgs->indexStart = 0u;
		complexSummaryArgs->baseVertex = 0;
		complexSummaryArgs->baseInstance = 0u;

		simpleDispatchArgs->threadgroupsPerGridX = 0u;
		simpleDispatchArgs->threadgroupsPerGridY = 1u;
		simpleDispatchArgs->threadgroupsPerGridZ = 1u;

		complexDispatchArgs->threadgroupsPerGridX = 0u;
		complexDispatchArgs->threadgroupsPerGridY = 1u;
		complexDispatchArgs->threadgroupsPerGridZ = 1u;

		phase2DispatchArgs->threadgroupsPerGridX = 0u;
		phase2DispatchArgs->threadgroupsPerGridY = 1u;
		phase2DispatchArgs->threadgroupsPerGridZ = 1u;

		remapDispatchArgs->threadgroupsPerGridX = 0u;
		remapDispatchArgs->threadgroupsPerGridY = 1u;
		remapDispatchArgs->threadgroupsPerGridZ = 1u;

		simplePhaseRange->phase1Count = 0u;
		simplePhaseRange->phase2Offset = 0u;
		simplePhaseRange->phase2Count = 0u;
		simplePhaseRange->totalCount = 0u;

		complexPhaseRange->phase1Count = 0u;
		complexPhaseRange->phase2Offset = 0u;
		complexPhaseRange->phase2Count = 0u;
		complexPhaseRange->totalCount = 0u;

		counters->totalTested = 0u;
		counters->frustumCulled = 0u;
		counters->hiZCulled = 0u;
		counters->inactiveSkipped = 0u;
		counters->simpleStaticVisible = 0u;
		counters->complexDynamicVisible = 0u;
		counters->phase1Visible = 0u;
		counters->phase2Candidates = 0u;
		counters->phase2Visible = 0u;
		counters->boundsUpdated = 0u;
		counters->simpleOverflow = 0u;
		counters->complexOverflow = 0u;
		counters->simdCompactionBatches = 0u;
		counters->subPixelCulled = 0u;
		counters->remapEntryCount = 0u;
		counters->remapOverflow = 0u;
	}
}

// ============================================================================
// Kernel 2: Parallel GPU World Bounds Recomputation (Exact Spectral Norm!)
// ============================================================================
kernel void gpuSceneUpdateBoundsKernel( constant GpuBoundsUpdateUniforms& u [[buffer( 0 )]],
										const device uint32_t* dirtyIndices [[buffer( 1 )]],
										device GpuInstanceRecord* instances [[buffer( 2 )]],
										device gs_detail::GpuSceneCountersAtomic* counters [[buffer( 3 )]],
										uint32_t tid [[thread_position_in_grid]],
										uint32_t simdLane [[thread_index_in_simdgroup]] ) {
	const uint32_t workCount = ( u.updateAllFlag != 0u ) ? u.totalInstanceCount : u.dirtyIndexCount;
	bool didUpdate = false;
	if ( tid < workCount ) {
		const uint32_t idx = ( u.updateAllFlag != 0u ) ? tid : dirtyIndices[tid];
		if ( idx < u.totalInstanceCount ) {
			device GpuInstanceRecord& inst = instances[idx];
			if ( ( inst.flags & kGpuInstActive ) != 0u ) {
				float4 worldSphere = inst.worldBoundSphere;
				float4 worldExtent = inst.worldBoundExtent;
				gpuComputeWorldBounds( inst.worldFromLocal, inst.localBoundSphere, inst.localBoundExtent,
									   worldSphere, worldExtent );
				inst.worldBoundSphere = worldSphere;
				inst.worldBoundExtent = worldExtent;
				didUpdate = true;
			}
		}
	}
	const uint32_t sgUpdated = popcount( gs_detail::simdBallotMask( didUpdate ) );
	if ( simdLane == 0u && sgUpdated > 0u ) {
		atomic_fetch_add_explicit( &counters->boundsUpdated, sgUpdated, memory_order_relaxed );
	}
}

// ============================================================================
// Kernel 3: Split 2-Phase Frustum + Reversed-Z Hi-Z Occlusion Culling &
//           Simple-Static vs Complex/Skinned/Foliage Classification
//           with 32-Wide Apple Silicon SIMD-Group Prefix Compaction
// ============================================================================
kernel void gpuSceneCullAndClassifyKernel(
	constant GpuCameraFrameData& cam [[buffer( 0 )]], const device GpuInstanceRecord* instances [[buffer( 1 )]],
	const device GpuMeshletBatchRecord* meshBatches [[buffer( 2 )]],
	const device GpuMaterialSlotRecord* materials [[buffer( 3 )]],
	const device uint32_t* prevVisibleBits [[buffer( 4 )]], device atomic_uint* currVisibleBits [[buffer( 5 )]],
	device uint32_t* phase2Candidates [[buffer( 6 )]],
	device GpuVisibleInstanceRef* simpleVisibleRefs [[buffer( 7 )]],
	device GpuDrawIndexedIndirectArgs* simpleIndirectDraws [[buffer( 8 )]],
	device GpuVisibleInstanceRef* complexVisibleRefs [[buffer( 9 )]],
	device GpuDrawIndexedIndirectArgs* complexIndirectDraws [[buffer( 10 )]],
	device gs_detail::GpuDrawIndexedIndirectArgsAtomic* simpleSummaryArgs [[buffer( 11 )]],
	device gs_detail::GpuDrawIndexedIndirectArgsAtomic* complexSummaryArgs [[buffer( 12 )]],
	device gs_detail::GpuSceneCountersAtomic* counters [[buffer( 13 )]],
	texture2d<float, access::sample> hiZTex [[texture( 0 )]], uint32_t tid [[thread_position_in_grid]],
	uint32_t simdLane [[thread_index_in_simdgroup]], uint32_t simdGroup [[simdgroup_index_in_threadgroup]],
	uint32_t sgCount [[simdgroups_per_threadgroup]] ) {
	threadgroup uint32_t tgSimdTotals[32];
	threadgroup uint32_t tgSimdBases[32];
	threadgroup uint32_t tgCtrl[3]; // [0]=globalBase, [1]=sharedTotal, [2]=overflow
	threadgroup uint32_t tgStats[10][32];

	const bool isPhase2 = ( cam.phase == kGpuCullPhase2 );
	const bool isCameraCut = ( cam.flags & kGpuCamCameraCut ) != 0u;
	uint32_t workCount = cam.instanceCount;
	if ( isPhase2 ) {
		workCount = min( atomic_load_explicit( &counters->phase2Candidates, memory_order_relaxed ),
						 cam.maxPhase2Candidates );
	}

	bool active = ( tid < workCount );
	bool tested = false;
	bool inactiveSkipped = false;
	bool frustumCulled = false;
	bool subPixelCulled = false;
	bool hiZCulled = false;
	bool deferPhase2 = false;
	bool emitSimple = false;
	bool emitComplex = false;
	bool wasPrevVisible = false;
	bool historyValid = false;

	uint32_t instIdx = 0u;
	uint32_t meshBatchId = kGpuSceneInvalidSlot;
	uint32_t materialSlotId = kGpuSceneInvalidSlot;
	uint32_t instFlags = 0u;
	uint32_t clusterDagRootNode = kGpuSceneInvalidSlot;
	uint32_t clusterDagRootCount = 0u;
	uint32_t customDataOffset = 0u;
	uint32_t entityGeneration = 0u;
	GpuMeshletBatchRecord batch;
	batch.localBoundSphere = float4( 0.0f );
	batch.indexOffset = 0u;
	batch.indexCount = 0u;
	batch.baseVertex = 0;
	batch.meshletOffset = 0u;
	batch.meshletCount = 0u;
	batch.vertexCount = 0u;
	batch.clusterDagRootNode = kGpuSceneInvalidSlot;
	batch.clusterDagRootCount = 0u;
	batch.batchFlags = 0u;
	batch.clusterBaseOffset = 0u;
	batch.pad0 = 0u;
	batch.pad1 = 0u;

	if ( active ) {
		instIdx = isPhase2 ? phase2Candidates[tid] : tid;
		if ( instIdx < cam.instanceCount ) {
			const GpuInstanceRecord inst = instances[instIdx];
			instFlags = inst.flags;
			if ( ( instFlags & kGpuInstActive ) == 0u || ( instFlags & kGpuInstVisible ) == 0u ||
				 inst.meshBatchId >= cam.meshBatchCount || inst.materialSlotId >= cam.materialSlotCount ) {
				inactiveSkipped = true;
			} else {
				tested = true;
				meshBatchId = inst.meshBatchId;
				materialSlotId = inst.materialSlotId;
				clusterDagRootNode = inst.clusterDagRootNode;
				clusterDagRootCount = inst.clusterDagRootCount;
				customDataOffset = inst.customDataOffset;
				entityGeneration = inst.entityGeneration;
				wasPrevVisible =
					!isCameraCut && gs_detail::isVisibleBitSet( prevVisibleBits, cam.visibleBitWordCount, instIdx );
				historyValid = !isCameraCut && ( ( instFlags & kGpuInstHistoryValid ) != 0u );

				bool survived = true;
				if ( !isPhase2 && ( cam.flags & kGpuCamEnableFrustumCull ) != 0u ) {
					if ( !gs_detail::testFrustumWorldBounds( cam.frustumPlanes, inst.worldBoundSphere,
															 inst.worldBoundExtent.xyz ) ) {
						frustumCulled = true;
						survived = false;
					}
				}

				if ( survived && !isPhase2 && ( cam.flags & kGpuCamEnableSubPixelCull ) != 0u &&
					 cam.screenAndLod.w > 0.0f ) {
					const gs_detail::ProjectedAabbScreen currProj =
						gs_detail::projectWorldAabb( cam.viewProj, inst.worldBoundSphere.xyz,
													 inst.worldBoundExtent.xyz );
					if ( currProj.valid ) {
						const float2 pxSpan = ( currProj.uvMax - currProj.uvMin ) * cam.screenAndLod.xy;
						if ( max( pxSpan.x, pxSpan.y ) < cam.screenAndLod.w ) {
							subPixelCulled = true;
							survived = false;
						}
					}
				}

				if ( survived && ( cam.flags & kGpuCamEnableHiZCull ) != 0u ) {
					if ( !isPhase2 ) {
						if ( !isCameraCut && ( cam.flags & kGpuCamPrevHiZValid ) != 0u ) {
							const gs_detail::ProjectedAabbScreen prevProj = gs_detail::projectWorldAabb(
								cam.prevViewProj, inst.worldBoundSphere.xyz, inst.worldBoundExtent.xyz );
							if ( !gs_detail::testHiZRectVisible( prevProj, cam.viewportAndHiZ, hiZTex ) ) {
								hiZCulled = true;
								survived = false;
								if ( ( cam.flags & kGpuCamEnableTwoPhase ) != 0u ) {
									deferPhase2 = true;
								}
							}
						}
					} else {
						const gs_detail::ProjectedAabbScreen currProj = gs_detail::projectWorldAabb(
							cam.viewProj, inst.worldBoundSphere.xyz, inst.worldBoundExtent.xyz );
						if ( !gs_detail::testHiZRectVisible( currProj, cam.viewportAndHiZ, hiZTex ) ) {
							hiZCulled = true;
							survived = false;
						}
					}
				}

				if ( survived ) {
					batch = meshBatches[meshBatchId];
					const uint32_t batchFlags = batch.batchFlags;
					const uint32_t matFlags = materials[materialSlotId].flags;
					if ( clusterDagRootNode == kGpuSceneInvalidSlot &&
						 batch.clusterDagRootNode != kGpuSceneInvalidSlot ) {
						clusterDagRootNode = batch.clusterDagRootNode;
						clusterDagRootCount = max( batch.clusterDagRootCount, 1u );
					}
					const bool isComplex = gpuInstanceIsComplex( instFlags, batchFlags, matFlags );
					emitSimple = !isComplex;
					emitComplex = isComplex;
				}
			}
		}
	}

	const bool emitAny = emitSimple || emitComplex;

	// Update temporal persistent visibility bitmap (coalesced SIMD ballot in Phase 1!).
	if ( !isPhase2 ) {
		const uint32_t visWordMask = gs_detail::simdBallotMask( emitAny );
		if ( simdLane == 0u && visWordMask != 0u ) {
			const uint32_t wordIdx = tid >> 5u;
			if ( wordIdx < cam.visibleBitWordCount ) {
				atomic_fetch_or_explicit( &currVisibleBits[wordIdx], visWordMask, memory_order_relaxed );
			}
		}
	} else if ( emitAny ) {
		const uint32_t wordIdx = instIdx >> 5u;
		if ( wordIdx < cam.visibleBitWordCount ) {
			atomic_fetch_or_explicit( &currVisibleBits[wordIdx], 1u << ( instIdx & 31u ), memory_order_relaxed );
		}
	}

	uint32_t tgAtomicBatches = 0u;
	uint32_t tgSimpleOverflow = 0u;
	uint32_t tgComplexOverflow = 0u;

	// ------------------------------------------------------------------------
	// Stream A: SIMD-Group + TG-SRAM Prefix Compaction for Simple-Static Draws
	// ------------------------------------------------------------------------
	{
		const uint32_t laneVal = emitSimple ? 1u : 0u;
		const uint32_t sgTot = simd_sum( laneVal );
		const uint32_t sgOff = simd_prefix_exclusive_sum( laneVal );
		if ( simdLane == 0u ) {
			tgSimdTotals[simdGroup] = sgTot;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( simdGroup == 0u ) {
			const uint32_t x = ( simdLane < sgCount ) ? tgSimdTotals[simdLane] : 0u;
			const uint32_t ex = simd_prefix_exclusive_sum( x );
			const uint32_t tot = simd_sum( x );
			if ( simdLane < sgCount ) {
				tgSimdBases[simdLane] = ex;
			}
			if ( simdLane == 0u ) {
				tgCtrl[1] = tot;
				if ( tot > 0u ) {
					const uint32_t base = atomic_fetch_add_explicit( &simpleSummaryArgs->instanceCount, tot,
																	 memory_order_relaxed );
					tgCtrl[0] = base;
					if ( base >= cam.maxSimpleDraws ) {
						atomic_fetch_min_explicit( &simpleSummaryArgs->instanceCount, cam.maxSimpleDraws,
												   memory_order_relaxed );
						tgCtrl[2] = tot;
					} else if ( tot > ( cam.maxSimpleDraws - base ) ) {
						atomic_fetch_min_explicit( &simpleSummaryArgs->instanceCount, cam.maxSimpleDraws,
												   memory_order_relaxed );
						tgCtrl[2] = tot - ( cam.maxSimpleDraws - base );
					} else {
						tgCtrl[2] = 0u;
					}
				} else {
					tgCtrl[0] = 0u;
					tgCtrl[2] = 0u;
				}
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( tgCtrl[1] > 0u ) {
			tgAtomicBatches += 1u;
			tgSimpleOverflow = tgCtrl[2];
			if ( emitSimple ) {
				const uint32_t slot = tgCtrl[0] + tgSimdBases[simdGroup] + sgOff;
				if ( slot < cam.maxSimpleDraws ) {
					GpuVisibleInstanceRef ref;
					ref.instanceIndex = instIdx;
					ref.meshBatchId = meshBatchId;
					ref.materialSlotId = materialSlotId;
					ref.packedClassAndPhase = ( isPhase2 ? 2u : 0u ) | ( wasPrevVisible ? 4u : 0u ) |
											  ( historyValid ? 8u : 0u ) | ( ( instFlags & 0xFFFFu ) << 16u );
					ref.clusterDagRootNode = clusterDagRootNode;
					ref.clusterDagRootCount = clusterDagRootCount;
					ref.customDataOffset = customDataOffset;
					ref.entityGeneration = entityGeneration;
					simpleVisibleRefs[slot] = ref;

					GpuDrawIndexedIndirectArgs da;
					da.indexCount = batch.indexCount;
					da.instanceCount = 1u;
					da.indexStart = batch.indexOffset;
					da.baseVertex = batch.baseVertex;
					da.baseInstance = instIdx;
					simpleIndirectDraws[slot] = da;
				}
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	// ------------------------------------------------------------------------
	// Stream B: SIMD-Group + TG-SRAM Prefix Compaction for Complex/Skinned Draws
	// ------------------------------------------------------------------------
	{
		const uint32_t laneVal = emitComplex ? 1u : 0u;
		const uint32_t sgTot = simd_sum( laneVal );
		const uint32_t sgOff = simd_prefix_exclusive_sum( laneVal );
		if ( simdLane == 0u ) {
			tgSimdTotals[simdGroup] = sgTot;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( simdGroup == 0u ) {
			const uint32_t x = ( simdLane < sgCount ) ? tgSimdTotals[simdLane] : 0u;
			const uint32_t ex = simd_prefix_exclusive_sum( x );
			const uint32_t tot = simd_sum( x );
			if ( simdLane < sgCount ) {
				tgSimdBases[simdLane] = ex;
			}
			if ( simdLane == 0u ) {
				tgCtrl[1] = tot;
				if ( tot > 0u ) {
					const uint32_t base = atomic_fetch_add_explicit( &complexSummaryArgs->instanceCount, tot,
																	 memory_order_relaxed );
					tgCtrl[0] = base;
					if ( base >= cam.maxComplexDraws ) {
						atomic_fetch_min_explicit( &complexSummaryArgs->instanceCount, cam.maxComplexDraws,
												   memory_order_relaxed );
						tgCtrl[2] = tot;
					} else if ( tot > ( cam.maxComplexDraws - base ) ) {
						atomic_fetch_min_explicit( &complexSummaryArgs->instanceCount, cam.maxComplexDraws,
												   memory_order_relaxed );
						tgCtrl[2] = tot - ( cam.maxComplexDraws - base );
					} else {
						tgCtrl[2] = 0u;
					}
				} else {
					tgCtrl[0] = 0u;
					tgCtrl[2] = 0u;
				}
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( tgCtrl[1] > 0u ) {
			tgAtomicBatches += 1u;
			tgComplexOverflow = tgCtrl[2];
			if ( emitComplex ) {
				const uint32_t slot = tgCtrl[0] + tgSimdBases[simdGroup] + sgOff;
				if ( slot < cam.maxComplexDraws ) {
					GpuVisibleInstanceRef ref;
					ref.instanceIndex = instIdx;
					ref.meshBatchId = meshBatchId;
					ref.materialSlotId = materialSlotId;
					ref.packedClassAndPhase = 1u | ( isPhase2 ? 2u : 0u ) | ( wasPrevVisible ? 4u : 0u ) |
											  ( historyValid ? 8u : 0u ) | ( ( instFlags & 0xFFFFu ) << 16u );
					ref.clusterDagRootNode = clusterDagRootNode;
					ref.clusterDagRootCount = clusterDagRootCount;
					ref.customDataOffset = customDataOffset;
					ref.entityGeneration = entityGeneration;
					complexVisibleRefs[slot] = ref;

					GpuDrawIndexedIndirectArgs da;
					da.indexCount = batch.indexCount;
					da.instanceCount = 1u;
					da.indexStart = batch.indexOffset;
					da.baseVertex = batch.baseVertex;
					da.baseInstance = instIdx;
					complexIndirectDraws[slot] = da;
				}
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	// ------------------------------------------------------------------------
	// Stream C: Phase-1 Deferred Phase-2 Occlusion Candidate Compaction
	// ------------------------------------------------------------------------
	if ( !isPhase2 ) {
		const uint32_t laneVal = deferPhase2 ? 1u : 0u;
		const uint32_t sgTot = simd_sum( laneVal );
		const uint32_t sgOff = simd_prefix_exclusive_sum( laneVal );
		if ( simdLane == 0u ) {
			tgSimdTotals[simdGroup] = sgTot;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( simdGroup == 0u ) {
			const uint32_t x = ( simdLane < sgCount ) ? tgSimdTotals[simdLane] : 0u;
			const uint32_t ex = simd_prefix_exclusive_sum( x );
			const uint32_t tot = simd_sum( x );
			if ( simdLane < sgCount ) {
				tgSimdBases[simdLane] = ex;
			}
			if ( simdLane == 0u ) {
				tgCtrl[1] = tot;
				tgCtrl[0] = ( tot > 0u )
								? atomic_fetch_add_explicit( &counters->phase2Candidates, tot,
															 memory_order_relaxed )
								: 0u;
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( tgCtrl[1] > 0u ) {
			tgAtomicBatches += 1u;
			if ( deferPhase2 ) {
				const uint32_t slot = tgCtrl[0] + tgSimdBases[simdGroup] + sgOff;
				if ( slot < cam.maxPhase2Candidates ) {
					phase2Candidates[slot] = instIdx;
				}
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	// ------------------------------------------------------------------------
	// Threadgroup-Reduced Telemetry Counter Writes
	// ------------------------------------------------------------------------
	const uint32_t sTested = popcount( gs_detail::simdBallotMask( tested ) );
	const uint32_t sFrustum = popcount( gs_detail::simdBallotMask( frustumCulled ) );
	const uint32_t sHiZ = popcount( gs_detail::simdBallotMask( hiZCulled ) );
	const uint32_t sInactive = popcount( gs_detail::simdBallotMask( inactiveSkipped ) );
	const uint32_t sSimple = popcount( gs_detail::simdBallotMask( emitSimple ) );
	const uint32_t sComplex = popcount( gs_detail::simdBallotMask( emitComplex ) );
	const uint32_t sP1Vis = popcount( gs_detail::simdBallotMask( !isPhase2 && emitAny ) );
	const uint32_t sP2Vis = popcount( gs_detail::simdBallotMask( isPhase2 && emitAny ) );
	const uint32_t sSubPx = popcount( gs_detail::simdBallotMask( subPixelCulled ) );

	if ( simdLane == 0u ) {
		tgStats[0][simdGroup] = sTested;
		tgStats[1][simdGroup] = sFrustum;
		tgStats[2][simdGroup] = sHiZ;
		tgStats[3][simdGroup] = sInactive;
		tgStats[4][simdGroup] = sSimple;
		tgStats[5][simdGroup] = sComplex;
		tgStats[6][simdGroup] = sP1Vis;
		tgStats[7][simdGroup] = sP2Vis;
		tgStats[8][simdGroup] = sSubPx;
		tgStats[9][simdGroup] = 0u;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( simdGroup == 0u ) {
		if ( simdLane < 9u ) {
			uint32_t sum = 0u;
			for ( uint32_t s = 0u; s < sgCount; ++s ) {
				sum += tgStats[simdLane][s];
			}
			if ( sum > 0u ) {
				switch ( simdLane ) {
					case 0u:
						atomic_fetch_add_explicit( &counters->totalTested, sum, memory_order_relaxed );
						break;
					case 1u:
						atomic_fetch_add_explicit( &counters->frustumCulled, sum, memory_order_relaxed );
						break;
					case 2u:
						atomic_fetch_add_explicit( &counters->hiZCulled, sum, memory_order_relaxed );
						break;
					case 3u:
						atomic_fetch_add_explicit( &counters->inactiveSkipped, sum, memory_order_relaxed );
						break;
					case 4u:
						atomic_fetch_add_explicit( &counters->simpleStaticVisible, sum, memory_order_relaxed );
						break;
					case 5u:
						atomic_fetch_add_explicit( &counters->complexDynamicVisible, sum, memory_order_relaxed );
						break;
					case 6u:
						atomic_fetch_add_explicit( &counters->phase1Visible, sum, memory_order_relaxed );
						break;
					case 7u:
						atomic_fetch_add_explicit( &counters->phase2Visible, sum, memory_order_relaxed );
						break;
					case 8u:
						atomic_fetch_add_explicit( &counters->subPixelCulled, sum, memory_order_relaxed );
						break;
					default:
						break;
				}
			}
		} else if ( simdLane == 9u && tgSimpleOverflow > 0u ) {
			atomic_fetch_add_explicit( &counters->simpleOverflow, tgSimpleOverflow, memory_order_relaxed );
		} else if ( simdLane == 10u && tgComplexOverflow > 0u ) {
			atomic_fetch_add_explicit( &counters->complexOverflow, tgComplexOverflow, memory_order_relaxed );
		} else if ( simdLane == 11u && tgAtomicBatches > 0u ) {
			atomic_fetch_add_explicit( &counters->simdCompactionBatches, tgAtomicBatches, memory_order_relaxed );
		}
	}
}

// ============================================================================
// Kernel 4: Finalize Indirect Dispatch Args & Phase-1/Phase-2 Draw Slices
// ============================================================================
kernel void gpuSceneFinalizeDispatchArgsKernel( constant GpuCameraFrameData& cam [[buffer( 0 )]],
												const device GpuDrawIndexedIndirectArgs* simpleSummaryArgs
												[[buffer( 1 )]],
												const device GpuDrawIndexedIndirectArgs* complexSummaryArgs
												[[buffer( 2 )]],
												device GpuSceneCounters* counters [[buffer( 3 )]],
												device GpuDispatchIndirectArgs* simpleDispatchArgs [[buffer( 4 )]],
												device GpuDispatchIndirectArgs* complexDispatchArgs
												[[buffer( 5 )]],
												device GpuDispatchIndirectArgs* phase2DispatchArgs [[buffer( 6 )]],
												device GpuPhaseDrawRange* simplePhaseRange [[buffer( 7 )]],
												device GpuPhaseDrawRange* complexPhaseRange [[buffer( 8 )]],
												device GpuDispatchIndirectArgs* remapDispatchArgs [[buffer( 9 )]],
												uint32_t tid [[thread_position_in_grid]] ) {
	if ( tid != 0u ) {
		return;
	}
	const uint32_t simpleCount = min( simpleSummaryArgs->instanceCount, cam.maxSimpleDraws );
	const uint32_t complexCount = min( complexSummaryArgs->instanceCount, cam.maxComplexDraws );
	const uint32_t p2Count = min( counters->phase2Candidates, cam.maxPhase2Candidates );

	if ( cam.phase == kGpuCullPhase1 ) {
		simplePhaseRange->phase1Count = simpleCount;
		simplePhaseRange->phase2Offset = simpleCount;
		simplePhaseRange->phase2Count = 0u;
		simplePhaseRange->totalCount = simpleCount;

		complexPhaseRange->phase1Count = complexCount;
		complexPhaseRange->phase2Offset = complexCount;
		complexPhaseRange->phase2Count = 0u;
		complexPhaseRange->totalCount = complexCount;
	} else {
		const uint32_t p1S = simplePhaseRange->phase1Count;
		simplePhaseRange->phase2Offset = p1S;
		simplePhaseRange->phase2Count = ( simpleCount > p1S ) ? ( simpleCount - p1S ) : 0u;
		simplePhaseRange->totalCount = simpleCount;

		const uint32_t p1C = complexPhaseRange->phase1Count;
		complexPhaseRange->phase2Offset = p1C;
		complexPhaseRange->phase2Count = ( complexCount > p1C ) ? ( complexCount - p1C ) : 0u;
		complexPhaseRange->totalCount = complexCount;
	}

	// Reset remap counter right before building/rebuilding the frame's instance-to-cluster remap table.
	counters->remapEntryCount = 0u;
	counters->remapOverflow = 0u;

	simpleDispatchArgs->threadgroupsPerGridX =
		( simpleCount + kGpuSceneWorkgroupSize - 1u ) / kGpuSceneWorkgroupSize;
	simpleDispatchArgs->threadgroupsPerGridY = 1u;
	simpleDispatchArgs->threadgroupsPerGridZ = 1u;

	complexDispatchArgs->threadgroupsPerGridX =
		( complexCount + kGpuSceneWorkgroupSize - 1u ) / kGpuSceneWorkgroupSize;
	complexDispatchArgs->threadgroupsPerGridY = 1u;
	complexDispatchArgs->threadgroupsPerGridZ = 1u;

	phase2DispatchArgs->threadgroupsPerGridX = ( p2Count + kGpuSceneWorkgroupSize - 1u ) / kGpuSceneWorkgroupSize;
	phase2DispatchArgs->threadgroupsPerGridY = 1u;
	phase2DispatchArgs->threadgroupsPerGridZ = 1u;

	const uint32_t totalVisible = simpleCount + complexCount;
	remapDispatchArgs->threadgroupsPerGridX =
		( totalVisible + kGpuSceneWorkgroupSize - 1u ) / kGpuSceneWorkgroupSize;
	remapDispatchArgs->threadgroupsPerGridY = 1u;
	remapDispatchArgs->threadgroupsPerGridZ = 1u;
}

// ============================================================================
// Kernel 5: GPU Instance-to-Cluster Remap Table Builder (Shared Meshes!)
//
// Expands visible simple & complex instances + their preserved ClusterLodDag
// root ranges on GPU into flat GpuInstanceClusterRemap[] entries so shared
// meshes/DAGs under distinct entities retain per-instance transforms, motion
// vectors, material overrides, and deformer offsets!
// ============================================================================
kernel void gpuSceneBuildInstanceClusterRemapKernel(
	constant GpuRemapBuildUniforms& u [[buffer( 0 )]],
	const device GpuDrawIndexedIndirectArgs* simpleSummaryArgs [[buffer( 1 )]],
	const device GpuDrawIndexedIndirectArgs* complexSummaryArgs [[buffer( 2 )]],
	const device GpuVisibleInstanceRef* simpleVisibleRefs [[buffer( 3 )]],
	const device GpuVisibleInstanceRef* complexVisibleRefs [[buffer( 4 )]],
	const device GpuMeshletBatchRecord* meshBatches [[buffer( 5 )]],
	device GpuInstanceClusterRemap* outRemap [[buffer( 6 )]],
	device gs_detail::GpuSceneCountersAtomic* counters [[buffer( 7 )]], uint32_t tid [[thread_position_in_grid]],
	uint32_t simdLane [[thread_index_in_simdgroup]] ) {
	const uint32_t simpleCount = min( simpleSummaryArgs->instanceCount, u.maxSimpleDraws );
	const uint32_t complexCount = min( complexSummaryArgs->instanceCount, u.maxComplexDraws );
	const uint32_t totalVisible = simpleCount + complexCount;

	bool active = ( tid < totalVisible );
	GpuVisibleInstanceRef ref;
	ref.instanceIndex = kGpuSceneInvalidSlot;
	ref.meshBatchId = kGpuSceneInvalidSlot;
	ref.materialSlotId = kGpuSceneInvalidSlot;
	ref.packedClassAndPhase = 0u;
	ref.clusterDagRootNode = kGpuSceneInvalidSlot;
	ref.clusterDagRootCount = 0u;
	ref.customDataOffset = 0u;
	ref.entityGeneration = 0u;

	uint32_t emitCount = 0u;
	uint32_t meshletBase = 0u;
	if ( active ) {
		ref = ( tid < simpleCount ) ? simpleVisibleRefs[tid] : complexVisibleRefs[tid - simpleCount];
		const bool hasDag = ( ref.clusterDagRootNode != kGpuSceneInvalidSlot ) && ( ref.clusterDagRootCount > 0u );
		emitCount = hasDag ? ref.clusterDagRootCount : 1u;
		if ( ref.meshBatchId < u.meshBatchCount ) {
			meshletBase = meshBatches[ref.meshBatchId].meshletOffset;
		}
	}

	const uint32_t sgTotal = simd_sum( emitCount );
	const uint32_t sgOff = simd_prefix_exclusive_sum( emitCount );
	uint32_t sgBase = 0u;
	if ( simdLane == 0u && sgTotal > 0u ) {
		sgBase = atomic_fetch_add_explicit( &counters->remapEntryCount, sgTotal, memory_order_relaxed );
		if ( sgBase >= u.maxRemapEntries ) {
			atomic_fetch_min_explicit( &counters->remapEntryCount, u.maxRemapEntries, memory_order_relaxed );
			atomic_fetch_add_explicit( &counters->remapOverflow, sgTotal, memory_order_relaxed );
		} else if ( sgTotal > ( u.maxRemapEntries - sgBase ) ) {
			atomic_fetch_min_explicit( &counters->remapEntryCount, u.maxRemapEntries, memory_order_relaxed );
			atomic_fetch_add_explicit( &counters->remapOverflow, sgTotal - ( u.maxRemapEntries - sgBase ),
									   memory_order_relaxed );
		}
	}
	sgBase = simd_broadcast_first( sgBase );

	if ( active && emitCount > 0u ) {
		const bool hasDag = ( ref.clusterDagRootNode != kGpuSceneInvalidSlot ) && ( ref.clusterDagRootCount > 0u );
		for ( uint32_t k = 0u; k < emitCount; ++k ) {
			const uint32_t slot = sgBase + sgOff + k;
			if ( slot >= u.maxRemapEntries ) {
				break;
			}
			GpuInstanceClusterRemap entry;
			entry.instanceIndex = ref.instanceIndex;
			entry.clusterNodeId = hasDag ? ( ref.clusterDagRootNode + k ) : kGpuSceneInvalidSlot;
			entry.meshletId = meshletBase + k;
			entry.materialSlotId = ref.materialSlotId;
			entry.customDataOffset = ref.customDataOffset;
			entry.meshBatchId = ref.meshBatchId;
			entry.drawFlags = ref.packedClassAndPhase;
			entry.entityGeneration = ref.entityGeneration;
			outRemap[slot] = entry;
		}
	}
}
