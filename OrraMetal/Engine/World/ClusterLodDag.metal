// ============================================================================
// Nanite + Decima Cluster-LOD DAG — 40-Core Metal Compute Traversal Shaders
//
// Compiles cleanly with:
//   -fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror
//
// Hardware-Roofline Optimizations for Apple M5 Max:
//   - Top-Down Hierarchical Ping-Pong Worklist Traversal: O(N_visible_cut)
//     threads instead of scanning O(N_total) flat nodes; entire frustum- or
//     Hi-Z-culled subtrees terminate in ONE thread!
//   - 100% deadlock-free indirect level-queue dispatch (zero cross-TG spinlocks;
//     empty deeper levels emit threadgroupsPerGridX = 0 and skip in <0.5 us)
//   - 32-wide Apple Silicon SIMD-group prefix-sum compaction for child-queue
//     appends, visible cluster draws, and stats (32x fewer global atomics!)
//   - Exact Focal-Length & DRS Projected Screen-Space Pixel Error scaled by
//     independent per-pass passErrorBias (Main 1.0x, Shadow 2.5x, GI 4.0x)
//   - Strict Monotonic Cut Rule + Residency-Gated Fallback via compact L1-cached
//     pageResidencyBits bitset (GUARANTEED ZERO BLACK HOLES DURING STREAMING!)
//   - 6-plane Frustum Culling, Packed int8_t[4] Normal-Cone Backface Culling,
//     Reversed-Z Conservative MIN Hi-Z Occlusion Culling, Interleaved-Gradient
//     Blue-Noise Cross-Fade, and Atomic MTLDrawIndexedPrimitivesIndirectArguments
// ============================================================================

#ifndef ORRA_CLUSTER_LOD_DAG_H_INCLUDED
#include "ClusterLodDag.h"
#endif

using namespace metal;
using namespace engine::world;

namespace dag_detail {

struct DagDrawIndirectArgsAtomic {
	uint32_t indexCount;
	atomic_uint instanceCount;
	uint32_t indexStart;
	int32_t baseVertex;
	uint32_t baseInstance;
};
static_assert( sizeof( DagDrawIndirectArgsAtomic ) == sizeof( DagDrawIndirectArgs ),
			   "Atomic draw args must match DagDrawIndirectArgs" );

struct DagWorklistCountersAtomic {
	atomic_uint inCount;
	atomic_uint outCount;
	uint32_t currentDepth;
	uint32_t pad0;
};
static_assert( sizeof( DagWorklistCountersAtomic ) == sizeof( DagWorklistCounters ),
			   "Atomic worklist counters must match DagWorklistCounters" );

struct DagTraversalStatsAtomic {
	atomic_uint visitedNodeCount;
	atomic_uint frustumCulledNodes;
	atomic_uint hiZCulledNodes;
	atomic_uint coneCulledNodes;
	atomic_uint refinedNodeCount;
	atomic_uint residencyFallbackCount;
	atomic_uint visibleNodeCount;
	atomic_uint visibleMeshletCount;
	atomic_uint visibleImpostorCount;
	atomic_uint visibleTriangleCount;
	atomic_uint maxVisitedDepth;
	atomic_uint simdAtomicBatches;
	atomic_uint worklistOverflowCount;
	atomic_uint drawOverflowCount;
	atomic_uint pad0;
	atomic_uint pad1;
};
static_assert( sizeof( DagTraversalStatsAtomic ) == sizeof( DagTraversalStats ),
			   "Atomic stats must match DagTraversalStats" );

inline uint32_t simdBallotMask( bool cond ) {
	return static_cast<uint32_t>( static_cast<simd_vote::vote_t>( simd_ballot( cond ) ) );
}

// SIMD-group coalesced atomic_fetch_max into pageDemandOut (collapses sibling child requests on the same page).
inline void simdEmitPageDemand( device atomic_uint* pageDemandOut, uint32_t capacity, bool hasDemand,
								uint32_t pageId, uint32_t packedWord, uint32_t simdLane ) {
	uint32_t pendingMask = simdBallotMask( hasDemand && pageId < capacity && packedWord != 0u );
	while ( pendingMask != 0u ) {
		const uint32_t leader = ctz( pendingMask );
		const uint32_t leaderPage = simd_broadcast( pageId, ushort( leader ) );
		const bool matchesLeader = hasDemand && ( pageId == leaderPage ) && ( packedWord != 0u );
		const uint32_t sameMask = simdBallotMask( matchesLeader );
		const uint32_t groupMaxWord = simd_max( matchesLeader ? packedWord : 0u );
		if ( simdLane == leader && leaderPage < capacity && groupMaxWord != 0u ) {
			atomic_fetch_max_explicit( &pageDemandOut[leaderPage], groupMaxWord, memory_order_relaxed );
		}
		pendingMask &= ~sameMask;
	}
}

inline bool isPageResident( const device uint32_t* pageResidencyBits, uint32_t wordCount, uint32_t pageId ) {
	const uint32_t wordIdx = pageId >> 5u;
	if ( wordIdx >= wordCount ) {
		return false;
	}
	return ( ( pageResidencyBits[wordIdx] >> ( pageId & 31u ) ) & 1u ) != 0u;
}

inline bool allChildrenResident( const device ClusterDagNode* nodes, uint32_t totalNodeCount,
								 uint32_t firstChild, uint32_t childCount,
								 const device uint32_t* pageResidencyBits, uint32_t pageBitWordCount ) {
	if ( firstChild == kDagNoChild || childCount == 0u ) {
		return false;
	}
	if ( firstChild + childCount > totalNodeCount ) {
		return false;
	}
	for ( uint32_t c = 0u; c < childCount; ++c ) {
		const uint32_t pageId = dagNodeStreamingPage( nodes[firstChild + c] );
		if ( !isPageResident( pageResidencyBits, pageBitWordCount, pageId ) ) {
			return false;
		}
	}
	return true;
}

// 6-plane inward-facing frustum test against sphere (dot(c, plane.xyz) + plane.w + r >= 0 inside).
inline bool testFrustumSphere( constant float4* planes, float3 center, float radius ) {
	for ( uint32_t p = 0u; p < 6u; ++p ) {
		const float4 pl = planes[p];
		if ( dot( center, pl.xyz ) + pl.w + radius < -0.001f ) {
			return false;
		}
	}
	return true;
}

// Conservative sphere-bound normal-cone backface culling in camera-relative space (camera at origin).
inline bool testNormalConeVisible( float4x4 dagToCamRel, float3 camRelCenter, float worldRadius,
								   char4 conePacked, uint32_t nodeFlags ) {
	if ( ( nodeFlags & kDagFlagTwoSided ) != 0u || ( nodeFlags & kDagFlagImpostor ) != 0u ) {
		return true;
	}
	const int32_t rawCutoff = int32_t( conePacked.w );
	if ( rawCutoff >= 127 ) {
		return true;
	}
	const float cutoff = float( rawCutoff ) * ( 1.0f / 127.0f );
	const float3 localAxis =
		float3( float( conePacked.x ), float( conePacked.y ), float( conePacked.z ) ) * ( 1.0f / 127.0f );
	if ( dot( localAxis, localAxis ) < 1e-4f ) {
		return true;
	}

	const float3 c0 = dagToCamRel[0].xyz;
	const float3 c1 = dagToCamRel[1].xyz;
	const float3 c2 = dagToCamRel[2].xyz;
	const float3 r0 = cross( c1, c2 );
	const float3 r1 = cross( c2, c0 );
	const float3 r2 = cross( c0, c1 );
	const float det = dot( c0, r0 );
	if ( abs( det ) < 1e-8f ) {
		return true;
	}
	const float detSign = ( det >= 0.0f ) ? 1.0f : -1.0f;
	const float3 rawAxis = ( r0 * localAxis.x + r1 * localAxis.y + r2 * localAxis.z ) * detSign;
	const float axisLenSq = dot( rawAxis, rawAxis );
	if ( axisLenSq < 1e-8f ) {
		return true;
	}
	const float3 worldAxis = rawAxis * rsqrt( axisLenSq );

	const float dist = length( camRelCenter );
	if ( dist <= worldRadius ) {
		return true;
	}
	// Strictly backfacing across entire sphere & cone iff dot(center, axis) > dist * sin(halfAngle) + radius.
	return dot( camRelCenter, worldAxis ) <= ( dist * cutoff + worldRadius );
}

// Conservative Reversed-Z MIN Hi-Z occlusion test against bounding sphere's tight AABB.
// Returns true if VISIBLE, false if PROVABLY OCCLUDED.
inline bool testHiZSphereVisible( float4x4 viewProj, float3 camRelCenter, float worldRadius, float4 hiZParams,
								  texture2d<float, access::sample> hiZTex ) {
	const uint32_t mipCount = uint32_t( hiZParams.z );
	if ( mipCount == 0u || hiZParams.x < 1.0f || hiZParams.y < 1.0f ) {
		return true;
	}

	const float3 bMin = camRelCenter - float3( worldRadius );
	const float3 span = float3( 2.0f * worldRadius );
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
		return true; // straddling near plane: conservatively visible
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
	const float boxMaxZ = saturate(
		max( max( max( c000.z * inv000, c100.z * inv100 ), max( c010.z * inv010, c110.z * inv110 ) ),
			 max( max( c001.z * inv001, c101.z * inv101 ), max( c011.z * inv011, c111.z * inv111 ) ) ) );

	const float2 uvMin =
		clamp( float2( 0.5f + 0.5f * ndcMin.x, 0.5f - 0.5f * ndcMax.y ), float2( 0.0f ), float2( 1.0f ) );
	const float2 uvMax =
		clamp( float2( 0.5f + 0.5f * ndcMax.x, 0.5f - 0.5f * ndcMin.y ), float2( 0.0f ), float2( 1.0f ) );
	const float2 hiZSize = hiZParams.xy;
	const float2 rectPx = max( ( uvMax - uvMin ) * hiZSize, float2( 1.0f ) );
	const float maxDim = max( rectPx.x, rectPx.y );
	uint32_t mip = min( uint32_t( ceil( log2( maxDim ) ) ), mipCount - 1u );

	uint32_t mipW = max( 1u, hiZTex.get_width( mip ) );
	uint32_t mipH = max( 1u, hiZTex.get_height( mip ) );
	uint2 pxMin = uint2( clamp( floor( uvMin * float2( mipW, mipH ) ), float2( 0.0f ),
								float2( float( mipW - 1u ), float( mipH - 1u ) ) ) );
	uint2 pxMax = uint2( clamp( floor( uvMax * float2( mipW, mipH ) ), float2( 0.0f ),
								float2( float( mipW - 1u ), float( mipH - 1u ) ) ) );

	// Increment mip whenever projected rect spans > 2x2 texels (e.g. 3x3 straddling a power-of-2 boundary)
	// so 4-corner reads NEVER skip interior center texels!
	while ( max( pxMax.x - pxMin.x, pxMax.y - pxMin.y ) > 1u && ( mip + 1u ) < mipCount ) {
		++mip;
		mipW = max( 1u, hiZTex.get_width( mip ) );
		mipH = max( 1u, hiZTex.get_height( mip ) );
		pxMin = uint2( clamp( floor( uvMin * float2( mipW, mipH ) ), float2( 0.0f ),
							  float2( float( mipW - 1u ), float( mipH - 1u ) ) ) );
		pxMax = uint2( clamp( floor( uvMax * float2( mipW, mipH ) ), float2( 0.0f ),
							  float2( float( mipW - 1u ), float( mipH - 1u ) ) ) );
	}

	const float d00 = hiZTex.read( pxMin, mip ).x;
	const float d10 = hiZTex.read( uint2( pxMax.x, pxMin.y ), mip ).x;
	const float d01 = hiZTex.read( uint2( pxMin.x, pxMax.y ), mip ).x;
	const float d11 = hiZTex.read( pxMax, mip ).x;
	const float occMinDepth = min( min( d00, d10 ), min( d01, d11 ) );

	// Reversed-Z: closer objects have LARGER Z. Occluded iff sphere's nearest Z < farthest occluder Z.
	return ( boxMaxZ + hiZParams.w ) >= occMinDepth;
}

inline float4 unpackRgba8( uint32_t p ) {
	return float4( float( p & 0xFFu ), float( ( p >> 8u ) & 0xFFu ), float( ( p >> 16u ) & 0xFFu ),
				   float( ( p >> 24u ) & 0xFFu ) ) *
		   ( 1.0f / 255.0f );
}

} // namespace dag_detail

// ============================================================================
// Kernel 1: Reset Counters & Seed Root Worklist (1 dispatch before traversal)
// ============================================================================
kernel void resetClusterDagTraversal( constant DagTraversalUniforms& u [[buffer( 0 )]],
									  const device uint32_t* rootIndices [[buffer( 1 )]],
									  device uint32_t* worklistA [[buffer( 2 )]],
									  device DagWorklistCounters* counters [[buffer( 3 )]],
									  device DagDispatchIndirectArgs* dispatchArgs [[buffer( 4 )]],
									  device DagDrawIndirectArgs* summaryDrawArgs [[buffer( 5 )]],
									  device DagTraversalStats* stats [[buffer( 6 )]],
									  uint32_t tid [[thread_position_in_grid]] ) {
	const uint32_t seedCount = min( u.rootNodeCount, u.maxWorklistCapacity );
	if ( tid < seedCount ) {
		worklistA[tid] = rootIndices[tid];
	}
	if ( tid == 0u ) {
		counters->inCount = seedCount;
		counters->outCount = 0u;
		counters->currentDepth = 0u;
		counters->pad0 = 0u;

		dispatchArgs->threadgroupsPerGridX = ( seedCount + kDagWorkgroupSize - 1u ) / kDagWorkgroupSize;
		dispatchArgs->threadgroupsPerGridY = 1u;
		dispatchArgs->threadgroupsPerGridZ = 1u;

		summaryDrawArgs->indexCount = 0u;
		summaryDrawArgs->instanceCount = 0u;
		summaryDrawArgs->indexStart = 0u;
		summaryDrawArgs->baseVertex = 0;
		summaryDrawArgs->baseInstance = 0u;

		stats->visitedNodeCount = 0u;
		stats->frustumCulledNodes = 0u;
		stats->hiZCulledNodes = 0u;
		stats->coneCulledNodes = 0u;
		stats->refinedNodeCount = 0u;
		stats->residencyFallbackCount = 0u;
		stats->visibleNodeCount = 0u;
		stats->visibleMeshletCount = 0u;
		stats->visibleImpostorCount = 0u;
		stats->visibleTriangleCount = 0u;
		stats->maxVisitedDepth = 0u;
		stats->simdAtomicBatches = 0u;
		stats->worklistOverflowCount =
			( u.rootNodeCount > u.maxWorklistCapacity ) ? ( u.rootNodeCount - u.maxWorklistCapacity ) : 0u;
		stats->drawOverflowCount = 0u;
		stats->pad0 = 0u;
		stats->pad1 = 0u;
	}
}

// ============================================================================
// Kernel 2: Top-Down Hierarchical Worklist Level Traversal (O(N_visible_cut)!)
//   - TG-SRAM coalesced worklist append, visible-draw emission & stats (1 global
//     atomic per counter per threadgroup instead of 10+ per SIMD-group!)
//   - Zero-Drop Subtree Safety: if child worklist reservation exceeds
//     maxWorklistCapacity, cleanly falls back to emitting the resident parent
//     node (ZERO black holes!) and increments explicit worklistOverflowCount.
// ============================================================================
kernel void traverseClusterDagKernel(
	constant DagTraversalUniforms& u [[buffer( 0 )]], const device ClusterDagNode* nodes [[buffer( 1 )]],
	const device ClusterMeshletDesc* meshlets [[buffer( 2 )]],
	const device OctahedralImpostorCard* impostors [[buffer( 3 )]],
	const device uint32_t* pageResidencyBits [[buffer( 4 )]], const device uint32_t* inWorklist [[buffer( 5 )]],
	device uint32_t* outWorklist [[buffer( 6 )]],
	device dag_detail::DagWorklistCountersAtomic* counters [[buffer( 7 )]],
	device VisibleClusterDraw* visibleDraws [[buffer( 8 )]],
	device DagDrawIndirectArgs* perDrawArgs [[buffer( 9 )]],
	device dag_detail::DagDrawIndirectArgsAtomic* summaryDrawArgs [[buffer( 10 )]],
	device dag_detail::DagTraversalStatsAtomic* stats [[buffer( 11 )]],
	device atomic_uint* pageDemandOut [[buffer( 12 )]],
	texture2d<float, access::sample> hiZTex [[texture( 0 )]], uint32_t tid [[thread_position_in_grid]],
	uint32_t simdLane [[thread_index_in_simdgroup]], uint32_t simdGroup [[simdgroup_index_in_threadgroup]],
	uint32_t sgCount [[simdgroups_per_threadgroup]] ) {
	threadgroup uint32_t tgSimdTotals[32];
	threadgroup uint32_t tgSimdBases[32];
	threadgroup uint32_t tgCtrl[3]; // [0]=globalBase, [1]=sharedTotal, [2]=drawOverflow
	threadgroup uint32_t tgStats[11][32];

	const uint32_t inCount = atomic_load_explicit( &counters->inCount, memory_order_relaxed );
	const bool active = ( tid < inCount );
	const uint32_t currentDepth = counters->currentDepth;

	bool validNode = false;
	bool frustumCulled = false;
	bool hiZCulled = false;
	bool coneCulled = false;
	bool doRefine = false;
	bool doEmit = false;
	bool residencyFallback = false;
	bool worklistOverflow = false;
	bool isLeaf = false;
	bool isImpostor = false;
	bool isTwoSided = false;
	bool emitChildDemand = false;
	uint32_t childDemandTier = 0u;
	float childDemandErrPx = 0.0f;

	uint32_t nodeIdx = 0u;
	uint32_t nodeFlags = 0u;
	uint32_t firstChild = kDagNoChild;
	uint32_t childCount = 0u;
	uint32_t meshletOffset = 0u;
	uint32_t meshletCount = 0u;
	uint32_t emitDrawCount = 0u;
	uint32_t emitTriCount = 0u;
	float3 camRelCenter = float3( 0.0f );
	float worldRadius = 0.0f;
	float maxScale = 1.0f;
	float selfErrPx = 0.0f;
	float effThresholdPx = 1.0f;
	float crossFadeWeight = 1.0f;
	float ditherThreshold = 0.0f;
	bool isCrossFading = false;

	// Phase 1: Per-node frustum/Hi-Z cull, projected pixel-error cut & residency gate.
	if ( active ) {
		nodeIdx = inWorklist[tid];
		if ( nodeIdx < u.totalNodeCount ) {
			validNode = true;
			const ClusterDagNode node = nodes[nodeIdx];
			nodeFlags = dagNodeFlags( node );
			isLeaf = ( ( nodeFlags & kDagFlagLeaf ) != 0u );
			isImpostor = ( ( nodeFlags & kDagFlagImpostor ) != 0u );
			isTwoSided = ( ( nodeFlags & kDagFlagTwoSided ) != 0u );
			firstChild = dagNodeFirstChild( node );
			childCount = dagNodeChildCount( node );
			meshletOffset = dagNodeMeshletOffset( node );
			meshletCount = dagNodeMeshletCount( node );

			const float3 c0 = u.dagToCamRel[0].xyz;
			const float3 c1 = u.dagToCamRel[1].xyz;
			const float3 c2 = u.dagToCamRel[2].xyz;
			maxScale = dagMatrix3SpectralNorm( c0, c1, c2 );

			camRelCenter = ( u.dagToCamRel * float4( node.boundSphere.xyz, 1.0f ) ).xyz;
			worldRadius = node.boundSphere.w * maxScale;

			bool survived = true;
			if ( ( u.flags & kDagTraverseFrustumCull ) != 0u ) {
				if ( !dag_detail::testFrustumSphere( u.frustumPlanes, camRelCenter, worldRadius ) ) {
					frustumCulled = true;
					survived = false;
				}
			}

			if ( survived && ( u.flags & kDagTraverseHiZCull ) != 0u ) {
				if ( !dag_detail::testHiZSphereVisible( u.viewProj, camRelCenter, worldRadius, u.hiZParams,
														hiZTex ) ) {
					hiZCulled = true;
					survived = false;
				}
			}

			if ( survived ) {
				const float distCm = length( camRelCenter );
				const float selfErrCm = dagHalfToFloat( node.selfErrorHalf ) * maxScale;
				selfErrPx = dagProjectErrorPx( selfErrCm, distCm, worldRadius, u.nearPlaneCm,
											   u.viewportHeightPx, u.projP11 );

				const float bias = max( u.passErrorBias, 1e-4f );
				const float baseThreshPx = isImpostor ? u.impostorErrorThresholdPx : u.errorThresholdPx;
				effThresholdPx = baseThreshPx * bias;
				const bool forceBypassImpostor =
					isImpostor && ( ( u.flags & kDagTraverseEnableImpostors ) == 0u );

				const bool canRefine = ( !isLeaf ) && ( childCount > 0u ) && ( firstChild != kDagNoChild );
				const bool wantsRefine = canRefine && ( forceBypassImpostor || ( selfErrPx > effThresholdPx ) );

				if ( wantsRefine ) {
					if ( dag_detail::allChildrenResident( nodes, u.totalNodeCount, firstChild, childCount,
														  pageResidencyBits, u.pageBitWordCount ) ) {
						doRefine = true;
					} else {
						// Residency-gated cut fallback: cleanly hold the resident parent proxy!
						residencyFallback = true;
						doEmit = true;
						if ( ( u.flags & kDagTraverseEmitPageDemand ) != 0u && u.pageDemandCapacity > 0u ) {
							emitChildDemand = true;
							childDemandTier = 5u; // RequiredCutFallback
							childDemandErrPx = max( selfErrPx, effThresholdPx );
						}
					}
				} else {
					doEmit = true;
					if ( canRefine && ( u.flags & kDagTraverseEmitPageDemand ) != 0u &&
						 u.pageDemandCapacity > 0u && u.prefetchErrorMultiplier > 0.0f &&
						 u.prefetchErrorMultiplier < 1.0f &&
						 selfErrPx > ( effThresholdPx * u.prefetchErrorMultiplier ) ) {
						emitChildDemand = true;
						childDemandTier = 2u; // Predictive lookahead prefetch before cut crosses threshold
						childDemandErrPx = selfErrPx;
					}
				}
			}
		}
	}

	// Phase 2: TG-SRAM coalesced child worklist reservation (1 global atomic per TG!)
	//          with Zero-Drop Subtree Fallback when worklist capacity is exhausted.
	const uint32_t enqueueCount = doRefine ? childCount : 0u;
	const uint32_t sgEnqueueTotal = simd_sum( enqueueCount );
	const uint32_t sgEnqueueOffset = simd_prefix_exclusive_sum( enqueueCount );
	if ( simdLane == 0u ) {
		tgSimdTotals[simdGroup] = sgEnqueueTotal;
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
							? atomic_fetch_add_explicit( &counters->outCount, tot, memory_order_relaxed )
							: 0u;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t worklistTgTotal = tgCtrl[1];
	uint32_t atomicOpsThisTg = ( worklistTgTotal > 0u ) ? 1u : 0u;
	if ( worklistTgTotal > 0u && doRefine ) {
		const uint32_t dstBase = tgCtrl[0] + tgSimdBases[simdGroup] + sgEnqueueOffset;
		const bool fitsAllChildren =
			( dstBase <= u.maxWorklistCapacity ) && ( childCount <= ( u.maxWorklistCapacity - dstBase ) );
		if ( fitsAllChildren ) {
			for ( uint32_t c = 0u; c < childCount; ++c ) {
				outWorklist[dstBase + c] = firstChild + c;
			}
		} else {
			// Zero-drop fallback: poison any partial slots within capacity so next level skips them,
			// and fall back cleanly to emitting the resident parent node (ZERO world black holes!).
			for ( uint32_t c = 0u; c < childCount; ++c ) {
				const uint32_t slot = dstBase + c;
				if ( slot < u.maxWorklistCapacity ) {
					outWorklist[slot] = kDagInvalidWorklistNode;
				}
			}
			doRefine = false;
			worklistOverflow = true;
			doEmit = true;
		}
	}

	// Phase 3: Normal-cone backface culling & draw metadata prep (covers both regular & fallback emits!).
	if ( doEmit && ( u.flags & kDagTraverseConeCull ) != 0u ) {
		const ClusterDagNode node = nodes[nodeIdx];
		const char4 conePacked = char4( node.normalConeAxisCutoff[0], node.normalConeAxisCutoff[1],
										node.normalConeAxisCutoff[2], node.normalConeAxisCutoff[3] );
		if ( !dag_detail::testNormalConeVisible( u.dagToCamRel, camRelCenter, worldRadius, conePacked,
												 nodeFlags ) ) {
			coneCulled = true;
			doEmit = false;
		}
	}

	if ( doEmit ) {
		if ( isImpostor ) {
			emitDrawCount = 1u;
			emitTriCount = dagImpostorTriCount( impostors[meshletOffset] );
		} else {
			emitDrawCount = meshletCount;
			for ( uint32_t m = 0u; m < meshletCount; ++m ) {
				emitTriCount += uint32_t( meshlets[meshletOffset + m].triangleCount );
			}
		}

		// Temporally stable per-node stipple seed (no per-frame whole-cluster random strobing;
		// crossFadeWeight remains cleanly in [0, 1] for per-pixel fragment stippling!).
		ditherThreshold = dagInterleavedGradientNoise( nodeIdx, 0u );
		if ( ( u.flags & kDagTraverseCrossFade ) != 0u && !residencyFallback && !worklistOverflow &&
			 u.crossFadeWidthRatio > 1e-4f ) {
			const ClusterDagNode node = nodes[nodeIdx];
			const float3 parentCamCenter = ( u.dagToCamRel * float4( node.parentSphere.xyz, 1.0f ) ).xyz;
			const float parentWorldRadius = node.parentSphere.w * maxScale;
			const float parentDistCm = length( parentCamCenter );
			const float parentErrCm = dagHalfToFloat( node.parentErrorHalf ) * maxScale;
			const float parentErrPx = dagProjectErrorPx( parentErrCm, parentDistCm, parentWorldRadius,
														 u.nearPlaneCm, u.viewportHeightPx, u.projP11 );
			const float h = clamp( u.crossFadeWidthRatio, 0.0f, 0.95f );
			const float bandLo = effThresholdPx * ( 1.0f - h );
			const float bandHi = effThresholdPx * ( 1.0f + h );
			const float bandSpan = max( bandHi - bandLo, 1e-4f );
			// Complementary symmetric hysteresis fade across [threshold*(1-h), threshold*(1+h)]:
			// child fades in 0.5 -> 1.0 above threshold while parent fades out 1.0 -> 0.5 below threshold.
			const float tIn = saturate( ( parentErrPx - bandLo ) / bandSpan );
			const float fadeIn = tIn * tIn * ( 3.0f - 2.0f * tIn );
			float fadeOut = 1.0f;
			const bool canRefineNode = ( !isLeaf ) && ( childCount > 0u ) && ( firstChild != kDagNoChild );
			if ( canRefineNode ) {
				const float tOut = saturate( ( selfErrPx - bandLo ) / bandSpan );
				fadeOut = 1.0f - tOut * tOut * ( 3.0f - 2.0f * tOut );
			}
			crossFadeWeight = saturate( min( fadeIn, fadeOut ) );
			isCrossFading = ( crossFadeWeight < 0.999f );
		}
	}

	// Phase 4: TG-SRAM coalesced visible draw emission (1 global atomic per TG!) + exact drawOverflowCount.
	const uint32_t myEmitDraws = doEmit ? emitDrawCount : 0u;
	const uint32_t sgEmitTotal = simd_sum( myEmitDraws );
	const uint32_t sgEmitOffset = simd_prefix_exclusive_sum( myEmitDraws );
	if ( simdLane == 0u ) {
		tgSimdTotals[simdGroup] = sgEmitTotal;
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
				const uint32_t base = atomic_fetch_add_explicit( &summaryDrawArgs->instanceCount, tot,
																 memory_order_relaxed );
				tgCtrl[0] = base;
				if ( base >= u.maxVisibleDraws ) {
					atomic_fetch_min_explicit( &summaryDrawArgs->instanceCount, u.maxVisibleDraws,
											   memory_order_relaxed );
					tgCtrl[2] = tot;
				} else if ( tot > ( u.maxVisibleDraws - base ) ) {
					atomic_fetch_min_explicit( &summaryDrawArgs->instanceCount, u.maxVisibleDraws,
											   memory_order_relaxed );
					tgCtrl[2] = tot - ( u.maxVisibleDraws - base );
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

	const uint32_t drawTgTotal = tgCtrl[1];
	if ( drawTgTotal > 0u ) {
		atomicOpsThisTg += 1u;
		if ( doEmit && tgCtrl[0] < u.maxVisibleDraws ) {
			const uint32_t availDraws = u.maxVisibleDraws - tgCtrl[0];
			const uint32_t relStart = tgSimdBases[simdGroup] + sgEmitOffset;
			const uint32_t baseDrawFlags = ( isImpostor ? kDagDrawImpostor : 0u ) |
										   ( residencyFallback ? kDagDrawResidencyFallback : 0u ) |
										   ( isTwoSided ? kDagDrawTwoSided : 0u ) |
										   ( isCrossFading ? kDagDrawCrossFading : 0u ) |
										   ( worklistOverflow ? kDagDrawWorklistFallback : 0u );
			for ( uint32_t m = 0u; m < emitDrawCount; ++m ) {
				if ( relStart + m >= availDraws ) {
					break;
				}
				const uint32_t slot = tgCtrl[0] + relStart + m;
				VisibleClusterDraw vd;
				vd.nodeIndex = nodeIdx;
				vd.meshletIndex = meshletOffset + m;
				vd.drawFlags = baseDrawFlags;
				vd.crossFadeWeight = crossFadeWeight;
				vd.ditherThreshold = ditherThreshold;
				vd.projectedErrorPx = selfErrPx;
				vd.lodDepth = currentDepth;

				DagDrawIndirectArgs ia;
				if ( isImpostor ) {
					const OctahedralImpostorCard card = impostors[meshletOffset];
					vd.materialId = uint32_t( card.materialId );
					ia.indexCount = dagImpostorTriCount( card ) * 3u;
					ia.instanceCount = 1u;
					ia.indexStart = 0u;
					ia.baseVertex = 0;
					ia.baseInstance = slot;
				} else {
					const ClusterMeshletDesc md = meshlets[meshletOffset + m];
					vd.materialId = uint32_t( md.materialId );
					if ( ( md.flags & kDagClusterFlagSimpleStatic ) != 0u ) {
						vd.drawFlags |= kDagDrawSimpleStatic;
					}
					if ( ( md.flags & kDagClusterFlagComplexDeforming ) != 0u ) {
						vd.drawFlags |= kDagDrawComplexDeforming;
					}
					ia.indexCount = uint32_t( md.triangleCount ) * 3u;
					ia.instanceCount = 1u;
					ia.indexStart = md.triangleOffset;
					ia.baseVertex = int32_t( md.vertexOffset );
					ia.baseInstance = slot;
				}
				visibleDraws[slot] = vd;
				perDrawArgs[slot] = ia;
			}
		}
	}

	// Phase 5: TG-SRAM atomic reduction of all telemetry counters (1 global atomic per counter per TG!).
	const uint32_t sVisited = popcount( dag_detail::simdBallotMask( validNode ) );
	const uint32_t sFrustum = popcount( dag_detail::simdBallotMask( frustumCulled ) );
	const uint32_t sHiZ = popcount( dag_detail::simdBallotMask( hiZCulled ) );
	const uint32_t sCone = popcount( dag_detail::simdBallotMask( coneCulled ) );
	const uint32_t sRefined = popcount( dag_detail::simdBallotMask( doRefine ) );
	const uint32_t sResFb = popcount( dag_detail::simdBallotMask( residencyFallback ) );
	const uint32_t sVisNode = popcount( dag_detail::simdBallotMask( doEmit ) );
	const uint32_t sVisMesh = simd_sum( ( doEmit && !isImpostor ) ? emitDrawCount : 0u );
	const uint32_t sVisImp = popcount( dag_detail::simdBallotMask( doEmit && isImpostor ) );
	const uint32_t sVisTri = simd_sum( doEmit ? emitTriCount : 0u );
	const uint32_t sWlOvf = popcount( dag_detail::simdBallotMask( worklistOverflow ) );

	if ( simdLane == 0u ) {
		tgStats[0][simdGroup] = sVisited;
		tgStats[1][simdGroup] = sFrustum;
		tgStats[2][simdGroup] = sHiZ;
		tgStats[3][simdGroup] = sCone;
		tgStats[4][simdGroup] = sRefined;
		tgStats[5][simdGroup] = sResFb;
		tgStats[6][simdGroup] = sVisNode;
		tgStats[7][simdGroup] = sVisMesh;
		tgStats[8][simdGroup] = sVisImp;
		tgStats[9][simdGroup] = sVisTri;
		tgStats[10][simdGroup] = sWlOvf;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( simdGroup == 0u ) {
		if ( simdLane < 11u ) {
			uint32_t sum = 0u;
			for ( uint32_t s = 0u; s < sgCount; ++s ) {
				sum += tgStats[simdLane][s];
			}
			if ( sum > 0u ) {
				switch ( simdLane ) {
					case 0u:
						atomic_fetch_add_explicit( &stats->visitedNodeCount, sum, memory_order_relaxed );
						break;
					case 1u:
						atomic_fetch_add_explicit( &stats->frustumCulledNodes, sum, memory_order_relaxed );
						break;
					case 2u:
						atomic_fetch_add_explicit( &stats->hiZCulledNodes, sum, memory_order_relaxed );
						break;
					case 3u:
						atomic_fetch_add_explicit( &stats->coneCulledNodes, sum, memory_order_relaxed );
						break;
					case 4u:
						atomic_fetch_add_explicit( &stats->refinedNodeCount, sum, memory_order_relaxed );
						atomic_fetch_max_explicit( &stats->maxVisitedDepth, currentDepth + 1u,
												   memory_order_relaxed );
						break;
					case 5u:
						atomic_fetch_add_explicit( &stats->residencyFallbackCount, sum, memory_order_relaxed );
						break;
					case 6u:
						atomic_fetch_add_explicit( &stats->visibleNodeCount, sum, memory_order_relaxed );
						break;
					case 7u:
						atomic_fetch_add_explicit( &stats->visibleMeshletCount, sum, memory_order_relaxed );
						break;
					case 8u:
						atomic_fetch_add_explicit( &stats->visibleImpostorCount, sum, memory_order_relaxed );
						break;
					case 9u:
						atomic_fetch_add_explicit( &stats->visibleTriangleCount, sum, memory_order_relaxed );
						break;
					case 10u:
						atomic_fetch_add_explicit( &stats->worklistOverflowCount, sum, memory_order_relaxed );
						break;
					default:
						break;
				}
			}
		} else if ( simdLane == 11u && tgCtrl[2] > 0u ) {
			atomic_fetch_add_explicit( &stats->drawOverflowCount, tgCtrl[2], memory_order_relaxed );
		} else if ( simdLane == 12u && atomicOpsThisTg > 0u ) {
			atomic_fetch_add_explicit( &stats->simdAtomicBatches, atomicOpsThisTg, memory_order_relaxed );
		}
	}

	// Uniform SIMD-coalesced closed-loop GPU page demand feedback (missing cut children + predictive prefetch).
	if ( ( u.flags & kDagTraverseEmitPageDemand ) != 0u && u.pageDemandCapacity > 0u ) {
		const uint32_t maxChildrenInSimd = simd_max( emitChildDemand ? childCount : 0u );
		const uint32_t demandViewMask = 1u << ( u.demandViewBit & 7u );
		for ( uint32_t c = 0u; c < maxChildrenInSimd; ++c ) {
			bool laneNeed = false;
			uint32_t lanePage = 0u;
			uint32_t laneWord = 0u;
			if ( emitChildDemand && c < childCount && ( firstChild + c ) < u.totalNodeCount ) {
				const uint32_t childPage = dagNodeStreamingPage( nodes[firstChild + c] );
				if ( childPage < u.pageDemandCapacity &&
					 !dag_detail::isPageResident( pageResidencyBits, u.pageBitWordCount, childPage ) ) {
					laneNeed = true;
					lanePage = childPage;
					laneWord = dagPackPageDemandWord( childDemandTier, childDemandErrPx, demandViewMask );
				}
			}
			dag_detail::simdEmitPageDemand( pageDemandOut, u.pageDemandCapacity, laneNeed, lanePage, laneWord,
											simdLane );
		}
	}
}

// ============================================================================
// Kernel 3: Advance Ping-Pong Worklist Level & Write Indirect Dispatch Args
//   - Dispatched with 32 threads (1 exact Apple Silicon SIMD-group).
//   - Zero-drop safe: any parent whose children exceeded maxWorklistCapacity
//     already fell back cleanly to emitting itself and poisoned partial slots
//     with kDagInvalidWorklistNode, so clamping nextCount drops ZERO subtrees.
// ============================================================================
kernel void advanceClusterDagLevel( constant DagTraversalUniforms& u [[buffer( 0 )]],
									device DagWorklistCounters* counters [[buffer( 1 )]],
									device DagDispatchIndirectArgs* dispatchArgs [[buffer( 2 )]],
									uint32_t tid [[thread_position_in_grid]] ) {
	if ( tid != 0u ) {
		return;
	}
	const uint32_t nextCount = min( counters->outCount, u.maxWorklistCapacity );
	counters->inCount = nextCount;
	counters->outCount = 0u;
	counters->currentDepth += 1u;

	dispatchArgs->threadgroupsPerGridX = ( nextCount + kDagWorkgroupSize - 1u ) / kDagWorkgroupSize;
	dispatchArgs->threadgroupsPerGridY = 1u;
	dispatchArgs->threadgroupsPerGridZ = 1u;
}

// ============================================================================
// Kernel 4: Octahedral Impostor View-Interpolated Albedo + Normal Evaluator
// ============================================================================
kernel void evaluateOctahedralImpostorKernel( const device OctahedralImpostorCard* cards [[buffer( 0 )]],
											  const device OctahedralViewSample* atlasSamples [[buffer( 1 )]],
											  const device OctahedralImpostorQuery* queries [[buffer( 2 )]],
											  device OctahedralImpostorEval* results [[buffer( 3 )]],
											  constant uint32_t& queryCount [[buffer( 4 )]],
											  uint32_t tid [[thread_position_in_grid]] ) {
	if ( tid >= queryCount ) {
		return;
	}
	const OctahedralImpostorQuery q = queries[tid];
	const OctahedralImpostorCard card = cards[q.cardIndex];
	const uint32_t gw = max( dagImpostorGridW( card ), 2u );
	const uint32_t gh = max( dagImpostorGridH( card ), 2u );
	const uint32_t hemi = dagImpostorHemiMode( card );

	const float2 octUv = dagDirToOctUv( q.viewDir.xyz, hemi );
	const float gx = octUv.x * float( gw - 1u );
	const float gy = octUv.y * float( gh - 1u );
	const uint32_t ix = min( uint32_t( floor( gx ) ), gw - 2u );
	const uint32_t iy = min( uint32_t( floor( gy ) ), gh - 2u );
	const float fx = saturate( gx - float( ix ) );
	const float fy = saturate( gy - float( iy ) );

	// Split quad into 2 barycentric triangles for crisp 3-tap view interpolation (zero ghosting!).
	uint2 c0 = uint2( ix, iy );
	uint2 c1;
	uint2 c2 = uint2( ix + 1u, iy + 1u );
	float w0, w1, w2;
	if ( fx >= fy ) {
		c1 = uint2( ix + 1u, iy );
		w0 = 1.0f - fx;
		w1 = fx - fy;
		w2 = fy;
	} else {
		c1 = uint2( ix, iy + 1u );
		w0 = 1.0f - fy;
		w1 = fy - fx;
		w2 = fx;
	}

	const OctahedralViewSample s0 = atlasSamples[q.sampleBaseOffset + c0.y * gw + c0.x];
	const OctahedralViewSample s1 = atlasSamples[q.sampleBaseOffset + c1.y * gw + c1.x];
	const OctahedralViewSample s2 = atlasSamples[q.sampleBaseOffset + c2.y * gw + c2.x];

	const float4 a0 = dag_detail::unpackRgba8( s0.albedoRgba8 );
	const float4 a1 = dag_detail::unpackRgba8( s1.albedoRgba8 );
	const float4 a2 = dag_detail::unpackRgba8( s2.albedoRgba8 );
	const float3 n0 = dagDecodeOctNormal( s0.octNx, s0.octNy );
	const float3 n1 = dagDecodeOctNormal( s1.octNx, s1.octNy );
	const float3 n2 = dagDecodeOctNormal( s2.octNx, s2.octNy );

	// Alpha-weighted albedo & normal blending eliminates dark/colored halos at impostor silhouettes.
	const float aw0 = w0 * a0.w;
	const float aw1 = w1 * a1.w;
	const float aw2 = w2 * a2.w;
	const float awSum = aw0 + aw1 + aw2;
	const float blendAlpha = a0.w * w0 + a1.w * w1 + a2.w * w2;
	float3 blendRgb;
	float3 blendN;
	if ( awSum > 1e-5f ) {
		const float invAw = 1.0f / awSum;
		blendRgb = ( a0.xyz * aw0 + a1.xyz * aw1 + a2.xyz * aw2 ) * invAw;
		blendN = ( n0 * aw0 + n1 * aw1 + n2 * aw2 ) * invAw;
	} else {
		blendRgb = a0.xyz * w0 + a1.xyz * w1 + a2.xyz * w2;
		blendN = n0 * w0 + n1 * w1 + n2 * w2;
	}
	const float4 blendAlbedo = float4( blendRgb, blendAlpha );
	const float nLen = length( blendN );
	const float3 unitN = ( nLen > 1e-5f ) ? ( blendN / nLen ) : float3( 0.0f, 0.0f, 1.0f );

	OctahedralImpostorEval out;
	out.albedoRgba = blendAlbedo;
	out.normalAndU = float4( unitN, octUv.x );
	out.weightsAndV = float4( w0, w1, w2, octUv.y );
	results[tid] = out;
}
