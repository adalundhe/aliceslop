// ============================================================================
// Bindless Residency & Hybrid 64-bit Visibility Buffer — Metal 3.1 / 3.2 Shaders
//
// Kernels & Pipeline Stages:
//   1. visClearPassState          : clears 64-bit VisBuffer, HDR outColor, counters & queues
//   2. visCullAndRouteMeshlets    : 2-Pass Hi-Z + Frustum + Normal-Cone + Sub-Pixel Culler
//                                   & Hybrid SW-Compute vs HW-Mesh Shader Router
//   3. visBuildIndirectArgs       : GPU-side indirect dispatch sizing for Pass 0 / Pass 1 / Shade
//   4. visSwRasterizeTriangles    : Persistent Edge-Function Compute SW Rasterizer with
//                                   Top-Left Fill Rule & Lock-Free 64-bit atomic_max
//   5. visObjectStage /
//      visMeshStage /
//      visMeshFragmentStage       : Metal 3.1 Hardware Object/Mesh Shader Pipeline for
//                                   medium/large meshlets writing identical 64-bit VisBuffer keys
//   6. visBuildHiZMip0 /
//      visDownsampleHiZMip        : Conservative MIN Reversed-Z Hi-Z Pyramid builder
//   7. visClassifyMaterialTiles   : TBDR 8x8 / 16x16 SIMD-group Material-Tile Classification
//   8. visShadeDeferredMaterialTile : Zero-G-Buffer Deferred Material Shading with Exact
//                                     Analytical Perspective Barycentrics & ddx/ddy Gradients
// ============================================================================

#ifndef ORRA_BINDLESS_RESIDENCY_AND_VISBUFFER_H_INCLUDED
#include "BindlessResidencyAndVisBuffer.h"
#endif

using namespace metal;
using namespace engine::render::frontier;

namespace vb_metal {

struct VisCountersAtomic {
	atomic_uint totalMeshlets;
	atomic_uint frustumCulled;
	atomic_uint hizCulled;
	atomic_uint coneCulled;
	atomic_uint swRasterMeshlets;
	atomic_uint hwMeshShaderMeshlets;
	atomic_uint swTrianglesRasterized;
	atomic_uint visiblePixels;
};
static_assert( sizeof( VisCountersAtomic ) == sizeof( VisBufferDrawRouteCounters ),
			   "VisCountersAtomic must match VisBufferDrawRouteCounters ABI" );

struct VisOverflowCountersAtomic {
	atomic_uint tileBinOverflowCount;
	atomic_uint postPassOverflowCount;
	atomic_uint swMeshletOverflowCount;
	atomic_uint hwMeshletOverflowCount;
};
static_assert( sizeof( VisOverflowCountersAtomic ) == sizeof( VisBufferOverflowCounters ),
			   "VisOverflowCountersAtomic must match VisBufferOverflowCounters ABI" );

struct VisQueueCursorsAtomic {
	atomic_uint swQueueCount;
	atomic_uint hwQueueCount;
};
static_assert( sizeof( VisQueueCursorsAtomic ) == sizeof( VisQueueCursorsGpu ),
			   "VisQueueCursorsAtomic must match VisQueueCursorsGpu ABI" );

// Pass-0 queue capacity cap: when maxCap < clusterCount in 2-pass Hi-Z mode, reserve up to 25%
// (bounded by excess clusters) exclusively for Pass-1 disocclusion-rescued meshlets so Pass 0
// cannot starve Pass 1. When maxCap >= clusterCount or 1-pass mode, allow full maxCap.
inline uint32_t visPass0QueueLimit( uint32_t maxCap, uint32_t clusterCount, uint32_t flags ) {
	const bool twoPassActive =
		( ( flags & kVisFlagEnableHiZCull ) != 0u ) && ( ( flags & kVisFlagPrevHiZValid ) != 0u );
	if ( !twoPassActive || maxCap == 0u || maxCap >= clusterCount ) {
		return maxCap;
	}
	const uint32_t excess = clusterCount - maxCap;
	const uint32_t reserved = min( max( maxCap >> 2u, 1u ), excess );
	return ( maxCap > reserved ) ? ( maxCap - reserved ) : 1u;
}

inline uint32_t simdBallotMask( bool cond ) {
	return static_cast<uint32_t>( static_cast<simd_vote::vote_t>( simd_ballot( cond ) ) );
}

inline void visAtomicMaxU64( device atomic_ulong* dst, uint64_t key ) {
#if defined( __HAVE_ATOMIC_ULONG_MIN_MAX__ )
	atomic_max_explicit( dst, ulong( key ), memory_order_relaxed );
#else
#error "BindlessResidencyAndVisBuffer requires Metal 64-bit atomic_max (__HAVE_ATOMIC_ULONG_MIN_MAX__)"
#endif
}

// Conservative Reversed-Z MIN Hi-Z visibility test (returns true if VISIBLE, false if OCCLUDED).
inline bool visTestHiZRectVisible( texture2d<float, access::read> hiZ, VisProjectedRect rect, uint2 hiZSize,
								   uint32_t hiZMipCount, float depthBias ) {
	if ( rect.valid == 0u || rect.offScreen != 0u || hiZMipCount == 0u || hiZSize.x == 0u || hiZSize.y == 0u ) {
		return true;
	}

	const float2 uvLo = clamp( rect.uvMin, float2( 0.0f ), float2( 1.0f ) );
	const float2 uvHi = clamp( rect.uvMax, float2( 0.0f ), float2( 1.0f ) );

	const float2 sizePx = ( uvHi - uvLo ) * float2( hiZSize );
	const float maxDim = max( sizePx.x, sizePx.y );
	const int32_t maxMip = int32_t( min( hiZMipCount, uint32_t( kVisMaxHiZMipLevels ) ) ) - 1;
	int32_t mip = ( maxDim > 1.0f ) ? int32_t( ceil( log2( maxDim ) ) ) : 0;
	mip = clamp( mip, 0, maxMip );

	uint2 mipDims = uint2( max( 1u, hiZSize.x >> uint32_t( mip ) ), max( 1u, hiZSize.y >> uint32_t( mip ) ) );
	int2 pxMin = clamp( int2( floor( uvLo * float2( mipDims ) ) ), int2( 0 ), int2( mipDims ) - int2( 1 ) );
	int2 pxMax = clamp( int2( floor( uvHi * float2( mipDims ) ) ), int2( 0 ), int2( mipDims ) - int2( 1 ) );

	if ( ( ( pxMax.x - pxMin.x ) > 1 || ( pxMax.y - pxMin.y ) > 1 ) && mip < maxMip ) {
		mip += 1;
		mipDims = uint2( max( 1u, hiZSize.x >> uint32_t( mip ) ), max( 1u, hiZSize.y >> uint32_t( mip ) ) );
		pxMin = clamp( int2( floor( uvLo * float2( mipDims ) ) ), int2( 0 ), int2( mipDims ) - int2( 1 ) );
		pxMax = clamp( int2( floor( uvHi * float2( mipDims ) ) ), int2( 0 ), int2( mipDims ) - int2( 1 ) );
	}

	const uint32_t uMip = uint32_t( mip );
	float hiZMinDepth = hiZ.read( uint2( uint32_t( pxMin.x ), uint32_t( pxMin.y ) ), uMip ).x;
	const bool diffX = ( pxMax.x != pxMin.x );
	const bool diffY = ( pxMax.y != pxMin.y );
	if ( diffX ) {
		hiZMinDepth = min( hiZMinDepth, hiZ.read( uint2( uint32_t( pxMax.x ), uint32_t( pxMin.y ) ), uMip ).x );
	}
	if ( diffY ) {
		hiZMinDepth = min( hiZMinDepth, hiZ.read( uint2( uint32_t( pxMin.x ), uint32_t( pxMax.y ) ), uMip ).x );
	}
	if ( diffX && diffY ) {
		hiZMinDepth = min( hiZMinDepth, hiZ.read( uint2( uint32_t( pxMax.x ), uint32_t( pxMax.y ) ), uMip ).x );
	}

	return ( rect.maxZ + depthBias ) >= hiZMinDepth;
}

// 256-slot threadgroup hash table (exact upper bound for 16x16 = 256 pixels/tile -> 0 dropped materials!).
constexpr constant uint32_t kVisTileMatTableSize = 256u;
constexpr constant uint32_t kVisTileMatTableMask = 255u;

inline void insertMaterialTileCount( threadgroup atomic_uint* tgSlotKey, threadgroup atomic_uint* tgSlotCount,
									 uint32_t matId, uint32_t addPixels ) {
	uint32_t slot = ( matId * 2654435761u ) & kVisTileMatTableMask;
	for ( uint32_t probe = 0u; probe < kVisTileMatTableSize; ++probe ) {
		const uint32_t cur = atomic_load_explicit( &tgSlotKey[slot], memory_order_relaxed );
		if ( cur == matId ) {
			atomic_fetch_add_explicit( &tgSlotCount[slot], addPixels, memory_order_relaxed );
			return;
		}
		if ( cur == 0xFFFFFFFFu ) {
			uint32_t expected = 0xFFFFFFFFu;
			bool claimed = false;
			while ( expected == 0xFFFFFFFFu ) {
				if ( atomic_compare_exchange_weak_explicit( &tgSlotKey[slot], &expected, matId,
															memory_order_relaxed, memory_order_relaxed ) ) {
					claimed = true;
					break;
				}
			}
			if ( claimed || expected == matId ) {
				atomic_fetch_add_explicit( &tgSlotCount[slot], addPixels, memory_order_relaxed );
				return;
			}
		}
		slot = ( slot + 1u ) & kVisTileMatTableMask;
	}
}

inline float edgeFuncScreen( float2 a, float2 b, float2 p ) {
	// Canonicalize undirected edge endpoint order so adjacent triangles sharing
	// (a, b) and (b, a) evaluate identical FP/FMA expressions with exact opposite
	// signs, preventing shared-diagonal cracks under Metal FMA contraction.
	const bool swapOrder = ( a.y > b.y ) || ( ( a.y == b.y ) && ( a.x > b.x ) );
	const float2 v0 = swapOrder ? b : a;
	const float2 v1 = swapOrder ? a : b;
	const float e = ( v1.y - v0.y ) * ( p.x - v0.x ) - ( v1.x - v0.x ) * ( p.y - v0.y );
	return swapOrder ? -e : e;
}

inline bool isTopLeftEdgeScreen( float2 a, float2 b ) {
	return ( b.y > a.y ) || ( ( b.y == a.y ) && ( b.x < a.x ) );
}

inline VisBufferInstanceGpu identityInstance() {
	VisBufferInstanceGpu inst;
	inst.worldFromLocal = float4x4( float4( 1.0f, 0.0f, 0.0f, 0.0f ), float4( 0.0f, 1.0f, 0.0f, 0.0f ),
									float4( 0.0f, 0.0f, 1.0f, 0.0f ), float4( 0.0f, 0.0f, 0.0f, 1.0f ) );
	inst.prevWorldFromLocal = inst.worldFromLocal;
	inst.materialSlotOverride = 0xFFFFFFFFu;
	inst.flags = kVisInstFlagActive;
	inst.entityId = 0u;
	inst.pad0 = 0u;
	return inst;
}

inline VisBufferInstanceGpu loadMeshletInstance( constant VisBufferUniforms& u, uint32_t clusterId,
												 const device VisBufferInstanceGpu* instances,
												 const device uint32_t* meshletInstanceIds ) {
	if ( ( u.flags & kVisFlagHasInstanceTable ) == 0u ) {
		return identityInstance();
	}
	const uint32_t instIdx = meshletInstanceIds[clusterId];
	if ( instIdx == 0xFFFFFFFFu ) {
		VisBufferInstanceGpu inactive = identityInstance();
		inactive.flags = 0u;
		return inactive;
	}
	return instances[instIdx];
}

inline float4 transformSphereWorld( float4x4 m, float4 localSphere ) {
	const float3 c = ( m * float4( localSphere.xyz, 1.0f ) ).xyz;
	const float sx = length( m[0].xyz );
	const float sy = length( m[1].xyz );
	const float sz = length( m[2].xyz );
	const float maxScale = max( sx, max( sy, sz ) );
	return float4( c, localSphere.w * maxScale );
}

inline float3 transformNormalWorld( float4x4 m, float3 localN ) {
	const float3x3 lin = float3x3( m[0].xyz, m[1].xyz, m[2].xyz );
	// Exact cofactor (adjugate transpose) preserves normal perpendicularity even under non-uniform scale.
	const float3 c0 = cross( lin[1], lin[2] );
	const float3 c1 = cross( lin[2], lin[0] );
	const float3 c2 = cross( lin[0], lin[1] );
	const float3 nW = c0 * localN.x + c1 * localN.y + c2 * localN.z;
	const float len = length( nW );
	return ( len > 1e-6f ) ? ( nW / len ) : float3( 0.0f, 0.0f, 1.0f );
}

inline float4 sampleRealAlbedoTex( constant VisBufferUniforms& u, VisBufferMaterialGpu mat, float2 uv,
								   float2 duvdx, float2 duvdy,
								   texture2d_array<float, access::sample> albedoTexArray ) {
	if ( ( mat.flags & kVisMatFlagHasAlbedoTex ) == 0u ) {
		return float4( 1.0f );
	}
	const uint32_t sliceCount = albedoTexArray.get_array_size();
	if ( ( u.flags & kVisFlagHasAlbedoTexArray ) == 0u || mat.bindlessTextureIndex >= sliceCount ) {
		// Never silently substitute white or clamp an invalid slice to the last valid texture.
		return float4( 1.0f, 0.0f, 1.0f, 1.0f );
	}
	constexpr sampler kMatSampler( coord::normalized, address::repeat, filter::linear, mip_filter::linear );
	const float uvScale = max( mat.uvScale, 1e-4f );
	return albedoTexArray.sample( kMatSampler, uv * uvScale, mat.bindlessTextureIndex,
								  gradient2d( duvdx * uvScale, duvdy * uvScale ) );
}

} // namespace vb_metal

// ============================================================================
// 1. Clear Per-Frame VisBuffer, HDR Output & Telemetry State
// ============================================================================
kernel void visClearPassState( uint2 gid [[thread_position_in_grid]],
							   constant VisBufferUniforms& u [[buffer( 0 )]],
							   device uint64_t* visBuffer [[buffer( 1 )]],
							   device uint32_t* countersRaw [[buffer( 2 )]],
							   device uint32_t* postPassCount [[buffer( 3 )]],
							   device uint32_t* tileBinCount [[buffer( 4 )]],
							   device VisActiveRangeGpu* activeRange [[buffer( 5 )]],
							   device uint32_t* overflowCountersRaw [[buffer( 6 )]],
							   device VisQueueCursorsGpu* queueCursors [[buffer( 7 )]],
							   texture2d<float, access::write> outColor [[texture( 0 )]] ) {
	if ( gid.x == 0u && gid.y == 0u ) {
		for ( uint32_t i = 0u; i < 8u; ++i ) {
			countersRaw[i] = 0u;
		}
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			overflowCountersRaw[i] = 0u;
		}
		postPassCount[0] = 0u;
		tileBinCount[0] = 0u;
		activeRange[0].swBase = 0u;
		activeRange[0].swCount = 0u;
		activeRange[0].hwBase = 0u;
		activeRange[0].hwCount = 0u;
		queueCursors[0].swQueueCount = 0u;
		queueCursors[0].hwQueueCount = 0u;
	}
	if ( gid.x < u.viewportDims.x && gid.y < u.viewportDims.y ) {
		visBuffer[gid.y * u.viewportDims.x + gid.x] = 0ull;
		outColor.write( float4( 0.0f ), gid );
	}
}

// ============================================================================
// 2. 2-Pass Hi-Z + Frustum + Normal-Cone + Sub-Pixel Culler & Hybrid Router
//    passIndex == 0: main pass using prevViewProj against prev Hi-Z;
//                    Hi-Z occluded meshlets enqueue into postPassOutQueue.
//    passIndex == 1: post-pass testing postPassInQueue against updated curr Hi-Z;
//                    disoccluded meshlets route cleanly into reserved Pass-1 headroom!
//    256-thread TG-SRAM coalescing: <= 1 global atomic per counter/queue per 256-thread TG!
// ============================================================================
kernel void visCullAndRouteMeshlets( uint gid [[thread_position_in_grid]],
									 uint lid [[thread_position_in_threadgroup]],
									 uint simdLane [[thread_index_in_simdgroup]],
									 uint simdGroupId [[simdgroup_index_in_threadgroup]],
									 uint simdGroupCount [[simdgroups_per_threadgroup]],
									 constant VisBufferUniforms& u [[buffer( 0 )]],
									 const device VisBufferMeshletGpu* meshlets [[buffer( 1 )]],
									 const device uint32_t* postPassInQueue [[buffer( 2 )]],
									 const device uint32_t* postPassInCount [[buffer( 3 )]],
									 device uint32_t* swMeshletQueue [[buffer( 4 )]],
									 device uint32_t* hwMeshletQueue [[buffer( 5 )]],
									 device uint32_t* postPassOutQueue [[buffer( 6 )]],
									 device atomic_uint* postPassOutCount [[buffer( 7 )]],
									 device vb_metal::VisCountersAtomic* counters [[buffer( 8 )]],
									 device vb_metal::VisOverflowCountersAtomic* overflowCounters [[buffer( 9 )]],
									 device vb_metal::VisQueueCursorsAtomic* queueCursors [[buffer( 10 )]],
									 const device VisBufferInstanceGpu* instances [[buffer( 11 )]],
									 const device uint32_t* meshletInstanceIds [[buffer( 12 )]],
									 texture2d<float, access::read> hiZTex [[texture( 0 )]] ) {
	const bool isPass1 = ( u.passIndex == 1u );
	const uint32_t totalWork = isPass1 ? min( postPassInCount[0], u.clusterCount ) : u.clusterCount;
	const bool active = ( gid < totalWork );

	uint32_t meshletIdx = 0u;
	bool frustumCulled = false;
	bool coneCulled = false;
	bool hizCulled = false;
	bool routeSw = false;
	bool routeHw = false;
	bool rescuedInPass1 = false;

	if ( active ) {
		meshletIdx = isPass1 ? postPassInQueue[gid] : gid;
		const VisBufferMeshletGpu m = meshlets[meshletIdx];
		const VisBufferInstanceGpu inst =
			vb_metal::loadMeshletInstance( u, meshletIdx, instances, meshletInstanceIds );
		const float4 worldSphere =
			( ( u.flags & kVisFlagHasInstanceTable ) != 0u )
				? vb_metal::transformSphereWorld( inst.worldFromLocal, m.boundSphere )
				: m.boundSphere;
		const float4 prevWorldSphere =
			( ( u.flags & kVisFlagHasInstanceTable ) != 0u )
				? vb_metal::transformSphereWorld( inst.prevWorldFromLocal, m.boundSphere )
				: m.boundSphere;
		const float4 worldCone =
			( ( u.flags & kVisFlagHasInstanceTable ) != 0u )
				? float4( vb_metal::transformNormalWorld( inst.worldFromLocal, m.normalCone.xyz ), m.normalCone.w )
				: m.normalCone;

		if ( m.triCount == 0u || m.vertexCount < 3u || ( inst.flags & kVisInstFlagActive ) == 0u ) {
			frustumCulled = !isPass1;
		} else if ( !isPass1 ) {
			// Pass 0: Frustum -> Normal-Cone -> Sub-Pixel -> Prev-Frame Hi-Z -> Hybrid Route.
			bool alive = true;
			if ( ( u.flags & kVisFlagEnableFrustumCull ) != 0u ) {
				if ( !visTestFrustumSphere( u, worldSphere ) ) {
					frustumCulled = true;
					alive = false;
				}
			}
			if ( alive && ( u.flags & kVisFlagEnableConeCull ) != 0u ) {
				if ( !visTestNormalConeVisible( worldSphere, worldCone, u.cameraPos.xyz, m.flags ) ) {
					coneCulled = true;
					alive = false;
				}
			}

			VisProjectedRect currRect;
			currRect.uvMin = float2( 0.0f );
			currRect.uvMax = float2( 1.0f );
			currRect.maxZ = 0.0f;
			currRect.valid = 0u;
			currRect.offScreen = 0u;

			if ( alive ) {
				currRect = visProjectSphereToScreen( u.viewProj, worldSphere );
				if ( currRect.valid != 0u && currRect.offScreen != 0u &&
					 ( u.flags & kVisFlagEnableFrustumCull ) != 0u ) {
					frustumCulled = true;
					alive = false;
				}
			}

			if ( alive && ( u.flags & kVisFlagEnableSubPixelCull ) != 0u && u.subpixelCullThresholdPx > 0.0f &&
				 currRect.valid != 0u ) {
				const float2 uvLo = clamp( currRect.uvMin, float2( 0.0f ), float2( 1.0f ) );
				const float2 uvHi = clamp( currRect.uvMax, float2( 0.0f ), float2( 1.0f ) );
				const float2 extPx = ( uvHi - uvLo ) * float2( u.viewportDims );
				if ( max( extPx.x, extPx.y ) < u.subpixelCullThresholdPx ) {
					frustumCulled = true;
					alive = false;
				}
			}

			if ( alive && ( u.flags & kVisFlagEnableHiZCull ) != 0u &&
				 ( u.flags & kVisFlagPrevHiZValid ) != 0u && u.hizMipCount > 0u ) {
				const VisProjectedRect prevRect = visProjectSphereToScreen( u.prevViewProj, prevWorldSphere );
				if ( prevRect.valid != 0u && prevRect.offScreen == 0u ) {
					if ( !vb_metal::visTestHiZRectVisible( hiZTex, prevRect, u.hiZDims, u.hizMipCount,
														   u.hiZDepthBias ) ) {
						hizCulled = true;
						alive = false;
					}
				}
			}

			if ( alive ) {
				const uint32_t route = visRouteVisibleMeshlet( m, currRect, u );
				routeSw = ( route == kVisRouteSwRaster );
				routeHw = ( route == kVisRouteHwMeshShader );
			}
		} else {
			// Pass 1: Re-test Pass-0 Hi-Z-culled candidates against updated current-frame Hi-Z.
			const VisProjectedRect currRect = visProjectSphereToScreen( u.viewProj, worldSphere );
			const bool nowVisible =
				( u.hizMipCount == 0u ) || ( currRect.valid == 0u ) ||
				vb_metal::visTestHiZRectVisible( hiZTex, currRect, u.hiZDims, u.hizMipCount, u.hiZDepthBias );
			if ( nowVisible ) {
				rescuedInPass1 = true;
				const uint32_t route = visRouteVisibleMeshlet( m, currRect, u );
				routeSw = ( route == kVisRouteSwRaster );
				routeHw = ( route == kVisRouteHwMeshShader );
			}
		}
	}

	// TG-SRAM coalesced telemetry & stream compaction (1 global atomic per queue/counter per 256-thread TG!).
	constexpr uint32_t kMaxSimdGroups = 8u;
	threadgroup uint32_t tgActiveCnt[kMaxSimdGroups];
	threadgroup uint32_t tgFrustCnt[kMaxSimdGroups];
	threadgroup uint32_t tgConeCnt[kMaxSimdGroups];
	threadgroup uint32_t tgHizCnt[kMaxSimdGroups];
	threadgroup uint32_t tgRescuedCnt[kMaxSimdGroups];
	threadgroup uint32_t tgSwCnt[kMaxSimdGroups];
	threadgroup uint32_t tgHwCnt[kMaxSimdGroups];
	threadgroup uint32_t tgPostOff[kMaxSimdGroups];
	threadgroup uint32_t tgSwOff[kMaxSimdGroups];
	threadgroup uint32_t tgHwOff[kMaxSimdGroups];
	threadgroup uint32_t tgGlobalPostBase;
	threadgroup uint32_t tgGlobalSwBase;
	threadgroup uint32_t tgGlobalHwBase;

	const uint32_t lowerMask = ( 1u << simdLane ) - 1u;
	const uint32_t numSgs = min( simdGroupCount, kMaxSimdGroups );

	const uint32_t activeMask = isPass1 ? 0u : vb_metal::simdBallotMask( active );
	const uint32_t frustMask = isPass1 ? 0u : vb_metal::simdBallotMask( frustumCulled );
	const uint32_t coneMask = isPass1 ? 0u : vb_metal::simdBallotMask( coneCulled );
	const uint32_t postMask = isPass1 ? 0u : vb_metal::simdBallotMask( hizCulled );
	const uint32_t rescuedMask = isPass1 ? vb_metal::simdBallotMask( rescuedInPass1 ) : 0u;
	const uint32_t swMask = vb_metal::simdBallotMask( routeSw );
	const uint32_t hwMask = vb_metal::simdBallotMask( routeHw );

	if ( simdLane == 0u && simdGroupId < kMaxSimdGroups ) {
		tgActiveCnt[simdGroupId] = popcount( activeMask );
		tgFrustCnt[simdGroupId] = popcount( frustMask );
		tgConeCnt[simdGroupId] = popcount( coneMask );
		tgHizCnt[simdGroupId] = popcount( postMask );
		tgRescuedCnt[simdGroupId] = popcount( rescuedMask );
		tgSwCnt[simdGroupId] = popcount( swMask );
		tgHwCnt[simdGroupId] = popcount( hwMask );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t swCap =
		isPass1 ? u.maxSwMeshlets : vb_metal::visPass0QueueLimit( u.maxSwMeshlets, u.clusterCount, u.flags );
	const uint32_t hwCap =
		isPass1 ? u.maxHwMeshlets : vb_metal::visPass0QueueLimit( u.maxHwMeshlets, u.clusterCount, u.flags );

	if ( lid == 0u ) {
		uint32_t sumActive = 0u;
		uint32_t sumFrust = 0u;
		uint32_t sumCone = 0u;
		uint32_t sumHiz = 0u;
		uint32_t sumRescued = 0u;
		uint32_t sumSw = 0u;
		uint32_t sumHw = 0u;
		for ( uint32_t sg = 0u; sg < numSgs; ++sg ) {
			tgPostOff[sg] = sumHiz;
			tgSwOff[sg] = sumSw;
			tgHwOff[sg] = sumHw;
			sumActive += tgActiveCnt[sg];
			sumFrust += tgFrustCnt[sg];
			sumCone += tgConeCnt[sg];
			sumHiz += tgHizCnt[sg];
			sumRescued += tgRescuedCnt[sg];
			sumSw += tgSwCnt[sg];
			sumHw += tgHwCnt[sg];
		}

		if ( !isPass1 ) {
			if ( sumActive > 0u ) {
				atomic_fetch_add_explicit( &counters->totalMeshlets, sumActive, memory_order_relaxed );
			}
			if ( sumFrust > 0u ) {
				atomic_fetch_add_explicit( &counters->frustumCulled, sumFrust, memory_order_relaxed );
			}
			if ( sumCone > 0u ) {
				atomic_fetch_add_explicit( &counters->coneCulled, sumCone, memory_order_relaxed );
			}
			if ( sumHiz > 0u ) {
				atomic_fetch_add_explicit( &counters->hizCulled, sumHiz, memory_order_relaxed );
				const uint32_t postBase =
					atomic_fetch_add_explicit( postPassOutCount, sumHiz, memory_order_relaxed );
				tgGlobalPostBase = postBase;
				const uint32_t postEnd = postBase + sumHiz;
				if ( postEnd > u.clusterCount ) {
					const uint32_t ovf = postEnd - max( postBase, u.clusterCount );
					atomic_fetch_add_explicit( &overflowCounters->postPassOverflowCount, ovf,
											   memory_order_relaxed );
				}
			} else {
				tgGlobalPostBase = 0u;
			}
		} else {
			tgGlobalPostBase = 0u;
			if ( sumRescued > 0u ) {
				atomic_fetch_sub_explicit( &counters->hizCulled, sumRescued, memory_order_relaxed );
			}
		}

		if ( sumSw > 0u ) {
			atomic_fetch_add_explicit( &counters->swRasterMeshlets, sumSw, memory_order_relaxed );
			const uint32_t swBase =
				atomic_fetch_add_explicit( &queueCursors->swQueueCount, sumSw, memory_order_relaxed );
			tgGlobalSwBase = swBase;
			const uint32_t swEnd = swBase + sumSw;
			if ( swEnd > swCap ) {
				const uint32_t ovf = swEnd - max( swBase, swCap );
				atomic_fetch_add_explicit( &overflowCounters->swMeshletOverflowCount, ovf, memory_order_relaxed );
			}
		} else {
			tgGlobalSwBase = 0u;
		}

		if ( sumHw > 0u ) {
			atomic_fetch_add_explicit( &counters->hwMeshShaderMeshlets, sumHw, memory_order_relaxed );
			const uint32_t hwBase =
				atomic_fetch_add_explicit( &queueCursors->hwQueueCount, sumHw, memory_order_relaxed );
			tgGlobalHwBase = hwBase;
			const uint32_t hwEnd = hwBase + sumHw;
			if ( hwEnd > hwCap ) {
				const uint32_t ovf = hwEnd - max( hwBase, hwCap );
				atomic_fetch_add_explicit( &overflowCounters->hwMeshletOverflowCount, ovf, memory_order_relaxed );
			}
		} else {
			tgGlobalHwBase = 0u;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( !isPass1 && hizCulled && simdGroupId < kMaxSimdGroups ) {
		const uint32_t dst = tgGlobalPostBase + tgPostOff[simdGroupId] + popcount( postMask & lowerMask );
		if ( dst < u.clusterCount ) {
			postPassOutQueue[dst] = meshletIdx;
		}
	}
	if ( routeSw && simdGroupId < kMaxSimdGroups ) {
		const uint32_t dst = tgGlobalSwBase + tgSwOff[simdGroupId] + popcount( swMask & lowerMask );
		if ( dst < swCap ) {
			swMeshletQueue[dst] = meshletIdx;
		}
	}
	if ( routeHw && simdGroupId < kMaxSimdGroups ) {
		const uint32_t dst = tgGlobalHwBase + tgHwOff[simdGroupId] + popcount( hwMask & lowerMask );
		if ( dst < hwCap ) {
			hwMeshletQueue[dst] = meshletIdx;
		}
	}
}

// ============================================================================
// 3. Build GPU Indirect Dispatch Arguments (Pass 0 / Pass 1 / Shade + Fallback)
//    Dispatched padded to 1x32x1 SIMD width; lane 0 updates indirect args cleanly.
// ============================================================================
kernel void visBuildIndirectArgs( uint gid [[thread_position_in_grid]],
								  constant VisBufferUniforms& u [[buffer( 0 )]],
								  const device VisBufferDrawRouteCounters* counters [[buffer( 1 )]],
								  const device uint32_t* postPassCount [[buffer( 2 )]],
								  const device uint32_t* tileBinCount [[buffer( 3 )]],
								  device VisActiveRangeGpu* activeRange [[buffer( 4 )]],
								  device VisBufferDispatchArgsGpu* swDispatchArgs [[buffer( 5 )]],
								  device VisBufferDispatchArgsGpu* hwObjectDispatchArgs [[buffer( 6 )]],
								  device VisBufferDispatchArgsGpu* postPassDispatchArgs [[buffer( 7 )]],
								  device VisBufferDispatchArgsGpu* shadeDispatchArgs [[buffer( 8 )]],
								  const device VisBufferOverflowCounters* overflowCounters [[buffer( 9 )]],
								  device VisQueueCursorsGpu* queueCursors [[buffer( 10 )]],
								  device VisBufferDispatchArgsGpu* overflowShadeDispatchArgs [[buffer( 11 )]] ) {
	if ( gid != 0u ) {
		return;
	}
	(void)counters;

	if ( u.passIndex == 0u ) {
		const uint32_t pass0SwLim = vb_metal::visPass0QueueLimit( u.maxSwMeshlets, u.clusterCount, u.flags );
		const uint32_t pass0HwLim = vb_metal::visPass0QueueLimit( u.maxHwMeshlets, u.clusterCount, u.flags );
		const uint32_t pass0Sw = min( queueCursors[0].swQueueCount, pass0SwLim );
		const uint32_t pass0Hw = min( queueCursors[0].hwQueueCount, pass0HwLim );

		// Clamp private cursors to exact Pass-0 committed slots so Pass 1 immediately
		// occupies its reserved headroom [pass0..maxMeshlets) without starvation.
		queueCursors[0].swQueueCount = pass0Sw;
		queueCursors[0].hwQueueCount = pass0Hw;

		activeRange[0].swBase = 0u;
		activeRange[0].swCount = pass0Sw;
		activeRange[0].hwBase = 0u;
		activeRange[0].hwCount = pass0Hw;

		swDispatchArgs[0] = { pass0Sw, 1u, 1u };
		hwObjectDispatchArgs[0] = { ( pass0Hw + 31u ) / 32u, 1u, 1u };
		const uint32_t postN = min( postPassCount[0], u.clusterCount );
		postPassDispatchArgs[0] = { ( postN + 255u ) / 256u, 1u, 1u };
	} else if ( u.passIndex == 1u ) {
		const uint32_t totalSw = min( queueCursors[0].swQueueCount, u.maxSwMeshlets );
		const uint32_t totalHw = min( queueCursors[0].hwQueueCount, u.maxHwMeshlets );
		const uint32_t prevSwEnd = activeRange[0].swBase + activeRange[0].swCount;
		const uint32_t prevHwEnd = activeRange[0].hwBase + activeRange[0].hwCount;
		const uint32_t newSw = ( totalSw > prevSwEnd ) ? ( totalSw - prevSwEnd ) : 0u;
		const uint32_t newHw = ( totalHw > prevHwEnd ) ? ( totalHw - prevHwEnd ) : 0u;

		activeRange[0].swBase = prevSwEnd;
		activeRange[0].swCount = newSw;
		activeRange[0].hwBase = prevHwEnd;
		activeRange[0].hwCount = newHw;

		swDispatchArgs[0] = { newSw, 1u, 1u };
		hwObjectDispatchArgs[0] = { ( newHw + 31u ) / 32u, 1u, 1u };
	} else {
		if ( overflowCounters[0].tileBinOverflowCount > 0u ) {
			// Safe full-screen VisBuffer fallback: zero screen tiles dropped to black!
			shadeDispatchArgs[0] = { 0u, 1u, 1u };
			overflowShadeDispatchArgs[0] = { u.tilesX, u.tilesY, 1u };
		} else {
			const uint32_t bins = min( tileBinCount[0], u.maxTileBins );
			shadeDispatchArgs[0] = { bins, 1u, 1u };
			overflowShadeDispatchArgs[0] = { 0u, 1u, 1u };
		}
	}
}

// ============================================================================
// 4. Persistent Edge-Function Compute Software Rasterizer (64-bit atomic_max!)
//    1 threadgroup (128 threads) per micro-meshlet; eliminates 2x2 quad over-shading!
// ============================================================================
kernel void visSwRasterizeTriangles( uint tgid [[threadgroup_position_in_grid]],
									 uint tid [[thread_position_in_threadgroup]],
									 uint simdLane [[thread_index_in_simdgroup]],
									 uint simdGroupId [[simdgroup_index_in_threadgroup]],
									 uint simdGroupCount [[simdgroups_per_threadgroup]],
									 constant VisBufferUniforms& u [[buffer( 0 )]],
									 const device VisBufferMeshletGpu* meshlets [[buffer( 1 )]],
									 const device VisBufferVertexGpu* vertices [[buffer( 2 )]],
									 const device uint8_t* localIndices [[buffer( 3 )]],
									 const device uint32_t* swMeshletQueue [[buffer( 4 )]],
									 const device VisActiveRangeGpu* activeRange [[buffer( 5 )]],
									 device atomic_ulong* visBuffer [[buffer( 6 )]],
									 device vb_metal::VisCountersAtomic* counters [[buffer( 7 )]],
									 const device VisBufferInstanceGpu* instances [[buffer( 8 )]],
									 const device uint32_t* meshletInstanceIds [[buffer( 9 )]] ) {
	if ( tgid >= activeRange[0].swCount ) {
		return;
	}
	const uint32_t queueSlot = activeRange[0].swBase + tgid;
	if ( queueSlot >= u.maxSwMeshlets ) {
		return;
	}
	const uint32_t meshletIdx = swMeshletQueue[queueSlot];
	const VisBufferMeshletGpu m = meshlets[meshletIdx];
	const VisBufferInstanceGpu inst =
		vb_metal::loadMeshletInstance( u, meshletIdx, instances, meshletInstanceIds );
	const float4x4 mvp = ( ( u.flags & kVisFlagHasInstanceTable ) != 0u ) ? ( u.viewProj * inst.worldFromLocal )
																		 : u.viewProj;
	const uint32_t vertCount = min( m.vertexCount, uint32_t( kVisMeshletMaxVerts ) );
	const uint32_t triCount = min( m.triCount, uint32_t( kVisMeshletMaxTris ) );

	// Cooperatively project up to 64 meshlet vertices into threadgroup SRAM.
	threadgroup float3 tgScreenPos[kVisMeshletMaxVerts];
	threadgroup float tgClipW[kVisMeshletMaxVerts];

	const float vpW = float( u.viewportDims.x );
	const float vpH = float( u.viewportDims.y );

	for ( uint32_t v = tid; v < vertCount; v += 128u ) {
		const VisBufferVertexGpu vtx = vertices[m.vertexOffset + v];
		const float4 clip = mvp * float4( vtx.posU.xyz, 1.0f );
		tgClipW[v] = clip.w;
		if ( clip.w > 1e-5f ) {
			const float invW = 1.0f / clip.w;
			const float sx = ( 0.5f + 0.5f * clip.x * invW ) * vpW;
			const float sy = ( 0.5f - 0.5f * clip.y * invW ) * vpH;
			tgScreenPos[v] = float3( sx, sy, clip.z * invW );
		} else {
			tgScreenPos[v] = float3( 0.0f, 0.0f, -1.0f );
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	bool rasterizedTri = false;
	if ( tid < triCount ) {
		const uint32_t idxBase = m.primOffset + tid * 3u;
		const uint32_t i0 = uint32_t( localIndices[idxBase + 0u] );
		const uint32_t i1 = uint32_t( localIndices[idxBase + 1u] );
		const uint32_t i2 = uint32_t( localIndices[idxBase + 2u] );

		if ( i0 < vertCount && i1 < vertCount && i2 < vertCount && tgClipW[i0] > 1e-5f && tgClipW[i1] > 1e-5f &&
			 tgClipW[i2] > 1e-5f ) {
			float3 s0 = tgScreenPos[i0];
			float3 s1 = tgScreenPos[i1];
			float3 s2 = tgScreenPos[i2];

			// CCW in NDC maps to negative signed area in top-left-origin pixel space.
			float area2 = ( s1.x - s0.x ) * ( s2.y - s0.y ) - ( s1.y - s0.y ) * ( s2.x - s0.x );
			bool validTri = ( abs( area2 ) >= 1e-5f );
			if ( validTri && area2 > 0.0f ) {
				if ( ( m.flags & kVisMeshletFlagTwoSided ) != 0u ) {
					const float3 tmp = s1;
					s1 = s2;
					s2 = tmp;
					area2 = -area2;
				} else {
					validTri = false;
				}
			}

			if ( validTri ) {
				const float posArea = -area2;
				const float invPosArea = 1.0f / posArea;

				const int32_t minX = max( 0, int32_t( floor( min( s0.x, min( s1.x, s2.x ) ) ) ) );
				const int32_t maxX =
					min( int32_t( u.viewportDims.x ) - 1, int32_t( floor( max( s0.x, max( s1.x, s2.x ) ) ) ) );
				const int32_t minY = max( 0, int32_t( floor( min( s0.y, min( s1.y, s2.y ) ) ) ) );
				const int32_t maxY =
					min( int32_t( u.viewportDims.y ) - 1, int32_t( floor( max( s0.y, max( s1.y, s2.y ) ) ) ) );

				if ( minX <= maxX && minY <= maxY ) {
					rasterizedTri = true;
					const float2 p0 = s0.xy;
					const float2 p1 = s1.xy;
					const float2 p2 = s2.xy;
					const bool tl0 = vb_metal::isTopLeftEdgeScreen( p1, p2 );
					const bool tl1 = vb_metal::isTopLeftEdgeScreen( p2, p0 );
					const bool tl2 = vb_metal::isTopLeftEdgeScreen( p0, p1 );

					for ( int32_t py = minY; py <= maxY; ++py ) {
						const float cy = float( py ) + 0.5f;
						const uint32_t rowBase = uint32_t( py ) * u.viewportDims.x;
						for ( int32_t px = minX; px <= maxX; ++px ) {
							const float2 p = float2( float( px ) + 0.5f, cy );
							const float e0 = vb_metal::edgeFuncScreen( p1, p2, p );
							const float e1 = vb_metal::edgeFuncScreen( p2, p0, p );
							const float e2 = vb_metal::edgeFuncScreen( p0, p1, p );

							const bool in0 = ( e0 > 0.0f ) || ( e0 == 0.0f && tl0 );
							const bool in1 = ( e1 > 0.0f ) || ( e1 == 0.0f && tl1 );
							const bool in2 = ( e2 > 0.0f ) || ( e2 == 0.0f && tl2 );

							if ( in0 && in1 && in2 ) {
								const float a0 = e0 * invPosArea;
								const float a1 = e1 * invPosArea;
								const float a2 = 1.0f - a0 - a1;
								const float depth = a0 * s0.z + a1 * s1.z + a2 * s2.z;
								if ( depth > 0.0f && depth <= 1.0f ) {
									const uint64_t key = visPackKey( depth, meshletIdx, tid );
									if ( key != 0ull ) {
										vb_metal::visAtomicMaxU64( &visBuffer[rowBase + uint32_t( px )], key );
									}
								}
							}
						}
					}
				}
			}
		}
	}

	threadgroup uint32_t tgSimdTris[4];
	const uint32_t triMask = vb_metal::simdBallotMask( rasterizedTri );
	if ( simdLane == 0u && simdGroupId < 4u ) {
		tgSimdTris[simdGroupId] = popcount( triMask );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );
	if ( tid == 0u ) {
		const uint32_t nSgs = min( simdGroupCount, 4u );
		uint32_t tgTris = 0u;
		for ( uint32_t sg = 0u; sg < nSgs; ++sg ) {
			tgTris += tgSimdTris[sg];
		}
		if ( tgTris > 0u ) {
			atomic_fetch_add_explicit( &counters->swTrianglesRasterized, tgTris, memory_order_relaxed );
		}
	}
}

// ============================================================================
// 5. Metal 3.1 Hardware Object + Mesh + Fragment VisBuffer Rasterization Stage
//    Handles medium/large meshlets with hardware clipping + TBDR Early-Z!
// ============================================================================
#if defined( __HAVE_MESH__ )

constant uint kVisObjectGroupSize = 32u;

struct VisObjectPayload {
	uint32_t meshletIndices[kVisObjectGroupSize];
	uint32_t meshletCount;
};

struct VisMeshVertexOut {
	float4 clipPos [[position]];
};

struct VisMeshPrimOut {
	uint32_t clusterId [[flat]];
	uint32_t triId [[flat]];
};

struct VisMeshFragIn {
	VisMeshVertexOut v;
	VisMeshPrimOut p;
};

using VisHwMesh = metal::mesh<VisMeshVertexOut, VisMeshPrimOut, kVisMeshletMaxVerts, kVisMeshletMaxTris,
							  topology::triangle>;

[[object]]
void visObjectStage( uint tgId [[threadgroup_position_in_grid]], uint laneId [[thread_index_in_threadgroup]],
					 const device uint32_t* hwMeshletQueue [[buffer( 0 )]],
					 const device VisBufferMeshletGpu* meshlets [[buffer( 1 )]],
					 const device VisActiveRangeGpu* activeRange [[buffer( 2 )]],
					 constant VisBufferUniforms& u [[buffer( 3 )]],
					 object_data VisObjectPayload& payload [[payload]], mesh_grid_properties mgp ) {
	const uint32_t localIdx = tgId * kVisObjectGroupSize + laneId;
	bool emit = false;
	uint32_t meshletIdx = 0u;

	if ( localIdx < activeRange[0].hwCount ) {
		const uint32_t queueSlot = activeRange[0].hwBase + localIdx;
		if ( queueSlot < u.maxHwMeshlets ) {
			meshletIdx = hwMeshletQueue[queueSlot];
			const VisBufferMeshletGpu m = meshlets[meshletIdx];
			emit = ( m.triCount > 0u && m.vertexCount >= 3u );
		}
	}

	const uint32_t ballot = vb_metal::simdBallotMask( emit );
	const uint32_t count = popcount( ballot );
	if ( emit ) {
		const uint32_t slot = popcount( ballot & ( ( 1u << laneId ) - 1u ) );
		payload.meshletIndices[slot] = meshletIdx;
	}
	if ( laneId == 0u ) {
		payload.meshletCount = count;
		mgp.set_threadgroups_per_grid( uint3( count, 1u, 1u ) );
	}
}

[[mesh]]
void visMeshStage( object_data const VisObjectPayload& payload [[payload]],
				   uint payloadIdx [[threadgroup_position_in_grid]], uint tid [[thread_index_in_threadgroup]],
				   const device VisBufferMeshletGpu* meshlets [[buffer( 0 )]],
				   const device VisBufferVertexGpu* vertices [[buffer( 1 )]],
				   const device uint8_t* localIndices [[buffer( 2 )]],
				   constant VisBufferUniforms& u [[buffer( 3 )]],
				   const device VisBufferInstanceGpu* instances [[buffer( 4 )]],
				   const device uint32_t* meshletInstanceIds [[buffer( 5 )]], VisHwMesh outMesh ) {
	if ( payloadIdx >= payload.meshletCount ) {
		if ( tid == 0u ) {
			outMesh.set_primitive_count( 0u );
		}
		return;
	}

	const uint32_t meshletIdx = payload.meshletIndices[payloadIdx];
	const VisBufferMeshletGpu m = meshlets[meshletIdx];
	const VisBufferInstanceGpu inst =
		vb_metal::loadMeshletInstance( u, meshletIdx, instances, meshletInstanceIds );
	const float4x4 mvp = ( ( u.flags & kVisFlagHasInstanceTable ) != 0u ) ? ( u.viewProj * inst.worldFromLocal )
																		 : u.viewProj;
	const uint32_t vertCount = min( m.vertexCount, uint32_t( kVisMeshletMaxVerts ) );
	const uint32_t triCount = min( m.triCount, uint32_t( kVisMeshletMaxTris ) );

	if ( tid == 0u ) {
		outMesh.set_primitive_count( triCount );
	}

	threadgroup float4 tgClip[kVisMeshletMaxVerts];
	for ( uint32_t v = tid; v < vertCount; v += 64u ) {
		const VisBufferVertexGpu src = vertices[m.vertexOffset + v];
		const float4 clip = mvp * float4( src.posU.xyz, 1.0f );
		tgClip[v] = clip;
		VisMeshVertexOut vOut;
		vOut.clipPos = clip;
		outMesh.set_vertex( v, vOut );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const bool twoSided = ( m.flags & kVisMeshletFlagTwoSided ) != 0u;
	for ( uint32_t t = tid; t < triCount; t += 64u ) {
		const uint32_t base = m.primOffset + t * 3u;
		const uchar i0 = uchar( localIndices[base + 0u] );
		const uchar i1 = uchar( localIndices[base + 1u] );
		const uchar i2 = uchar( localIndices[base + 2u] );
		bool emitTri = ( uint32_t( i0 ) < vertCount && uint32_t( i1 ) < vertCount && uint32_t( i2 ) < vertCount );
		if ( emitTri && !twoSided ) {
			const float4 c0 = tgClip[i0];
			const float4 c1 = tgClip[i1];
			const float4 c2 = tgClip[i2];
			if ( c0.w > 1e-5f && c1.w > 1e-5f && c2.w > 1e-5f ) {
				const float2 n0 = c0.xy / c0.w;
				const float2 n1 = c1.xy / c1.w;
				const float2 n2 = c2.xy / c2.w;
				const float ndcArea = ( n1.x - n0.x ) * ( n2.y - n0.y ) - ( n1.y - n0.y ) * ( n2.x - n0.x );
				if ( ndcArea <= 0.0f ) {
					emitTri = false;
				}
			}
		}
		VisMeshPrimOut pOut;
		pOut.clusterId = meshletIdx;
		pOut.triId = t;
		outMesh.set_primitive( t, pOut );
		if ( emitTri ) {
			outMesh.set_index( t * 3u + 0u, i0 );
			outMesh.set_index( t * 3u + 1u, i1 );
			outMesh.set_index( t * 3u + 2u, i2 );
		} else {
			outMesh.set_index( t * 3u + 0u, uchar( 0u ) );
			outMesh.set_index( t * 3u + 1u, uchar( 0u ) );
			outMesh.set_index( t * 3u + 2u, uchar( 0u ) );
		}
	}
}

fragment void visMeshFragmentStage( VisMeshFragIn in [[stage_in]],
									constant VisBufferUniforms& u [[buffer( 0 )]],
									device atomic_ulong* visBuffer [[buffer( 1 )]] ) {
	if ( in.v.clipPos.x < 0.0f || in.v.clipPos.y < 0.0f ) {
		return;
	}
	const uint2 px = uint2( in.v.clipPos.xy );
	if ( px.x >= u.viewportDims.x || px.y >= u.viewportDims.y ) {
		return;
	}
	const float depth = in.v.clipPos.z;
	if ( depth > 0.0f && depth <= 1.0f ) {
		const uint64_t key = visPackKey( depth, in.p.clusterId, in.p.triId );
		if ( key != 0ull ) {
			vb_metal::visAtomicMaxU64( &visBuffer[px.y * u.viewportDims.x + px.x], key );
		}
	}
}

#endif // __HAVE_MESH__

// ============================================================================
// 6. Conservative Reversed-Z MIN Hi-Z Pyramid Builder (from 64-bit VisBuffer)
// ============================================================================
kernel void visBuildHiZMip0( uint2 gid [[thread_position_in_grid]],
							 constant VisBufferUniforms& u [[buffer( 0 )]],
							 const device uint64_t* visBuffer [[buffer( 1 )]],
							 texture2d<float, access::write> hiZMip0 [[texture( 0 )]] ) {
	if ( gid.x >= u.hiZDims.x || gid.y >= u.hiZDims.y ) {
		return;
	}
	const uint32_t x0 = ( gid.x * u.viewportDims.x ) / max( u.hiZDims.x, 1u );
	const uint32_t x1 =
		min( u.viewportDims.x - 1u, max( x0, ( ( gid.x + 1u ) * u.viewportDims.x - 1u ) / max( u.hiZDims.x, 1u ) ) );
	const uint32_t y0 = ( gid.y * u.viewportDims.y ) / max( u.hiZDims.y, 1u );
	const uint32_t y1 =
		min( u.viewportDims.y - 1u, max( y0, ( ( gid.y + 1u ) * u.viewportDims.y - 1u ) / max( u.hiZDims.y, 1u ) ) );

	float minDepth = 1.0f;
	for ( uint32_t y = y0; y <= y1; ++y ) {
		const uint32_t row = y * u.viewportDims.x;
		for ( uint32_t x = x0; x <= x1; ++x ) {
			const float d = visUnpackDepth( visBuffer[row + x] );
			minDepth = min( minDepth, d );
		}
	}
	hiZMip0.write( float4( minDepth, 0.0f, 0.0f, 0.0f ), gid );
}

kernel void visDownsampleHiZMip( uint2 gid [[thread_position_in_grid]],
								 texture2d<float, access::read> srcMip [[texture( 0 )]],
								 texture2d<float, access::write> dstMip [[texture( 1 )]] ) {
	const uint2 dstDims = uint2( dstMip.get_width(), dstMip.get_height() );
	if ( gid.x >= dstDims.x || gid.y >= dstDims.y ) {
		return;
	}
	const uint2 srcDims = uint2( srcMip.get_width(), srcMip.get_height() );
	const uint2 maxSrc = srcDims - uint2( 1u );
	const uint2 base = gid * 2u;

	float d = min( min( srcMip.read( min( base, maxSrc ) ).x,
						srcMip.read( min( base + uint2( 1u, 0u ), maxSrc ) ).x ),
				   min( srcMip.read( min( base + uint2( 0u, 1u ), maxSrc ) ).x,
						srcMip.read( min( base + uint2( 1u, 1u ), maxSrc ) ).x ) );

	const bool oddX = ( ( srcDims.x & 1u ) != 0u ) && ( srcDims.x > 1u );
	const bool oddY = ( ( srcDims.y & 1u ) != 0u ) && ( srcDims.y > 1u );
	if ( oddX ) {
		d = min( d, min( srcMip.read( min( base + uint2( 2u, 0u ), maxSrc ) ).x,
						 srcMip.read( min( base + uint2( 2u, 1u ), maxSrc ) ).x ) );
	}
	if ( oddY ) {
		d = min( d, min( srcMip.read( min( base + uint2( 0u, 2u ), maxSrc ) ).x,
						 srcMip.read( min( base + uint2( 1u, 2u ), maxSrc ) ).x ) );
	}
	if ( oddX && oddY ) {
		d = min( d, srcMip.read( min( base + uint2( 2u, 2u ), maxSrc ) ).x );
	}
	dstMip.write( float4( d, 0.0f, 0.0f, 0.0f ), gid );
}

// ============================================================================
// 7. TBDR Material-Tile Classification (8x8 or 16x16 TG-SRAM Coalesced Binning)
//    Emits compact MaterialTileBinGpu records strictly for active (tile, material)
//    pairs using 1 global atomic per tile (0 per-material contention!) and tracks
//    any overflow explicitly in overflowCounters->tileBinOverflowCount.
// ============================================================================
kernel void visClassifyMaterialTiles( uint2 gid [[thread_position_in_grid]],
									  uint2 lid [[thread_position_in_threadgroup]],
									  uint2 tgid [[threadgroup_position_in_grid]],
									  uint simdLane [[thread_index_in_simdgroup]],
									  uint simdGroupId [[simdgroup_index_in_threadgroup]],
									  uint simdGroupCount [[simdgroups_per_threadgroup]],
									  constant VisBufferUniforms& u [[buffer( 0 )]],
									  const device uint64_t* visBuffer [[buffer( 1 )]],
									  const device VisBufferMeshletGpu* meshlets [[buffer( 2 )]],
									  device MaterialTileBinGpu* outTileBins [[buffer( 3 )]],
									  device atomic_uint* outTileBinCount [[buffer( 4 )]],
									  device vb_metal::VisCountersAtomic* counters [[buffer( 5 )]],
									  device vb_metal::VisOverflowCountersAtomic* overflowCounters [[buffer( 6 )]],
									  const device VisBufferInstanceGpu* instances [[buffer( 7 )]],
									  const device uint32_t* meshletInstanceIds [[buffer( 8 )]] ) {
	constexpr uint32_t kMaxTileSimdGroups = 8u;
	threadgroup atomic_uint tgSlotKey[vb_metal::kVisTileMatTableSize];
	threadgroup atomic_uint tgSlotCount[vb_metal::kVisTileMatTableSize];
	threadgroup uint32_t tgSimdVisPx[kMaxTileSimdGroups];
	threadgroup uint32_t tgOutMat[vb_metal::kVisTileMatTableSize];
	threadgroup uint32_t tgOutCnt[vb_metal::kVisTileMatTableSize];
	threadgroup uint32_t tgSimdBins[kMaxTileSimdGroups];
	threadgroup uint32_t tgSimdBinOff[kMaxTileSimdGroups];
	threadgroup uint32_t tgTileState[3]; // [0]=tileVisPx, [1]=totalTileBins, [2]=globalBinBase

	const uint32_t linTid = lid.y * u.tileSizePx + lid.x;
	const uint32_t tgThreads = u.tileSizePx * u.tileSizePx;
	const uint32_t numSgs = min( simdGroupCount, kMaxTileSimdGroups );
	for ( uint32_t i = linTid; i < vb_metal::kVisTileMatTableSize; i += tgThreads ) {
		atomic_store_explicit( &tgSlotKey[i], 0xFFFFFFFFu, memory_order_relaxed );
		atomic_store_explicit( &tgSlotCount[i], 0u, memory_order_relaxed );
	}
	if ( linTid < kMaxTileSimdGroups ) {
		tgSimdVisPx[linTid] = 0u;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	bool hasPixel = false;
	uint32_t matId = 0xFFFFFFFFu;
	if ( gid.x < u.viewportDims.x && gid.y < u.viewportDims.y ) {
		const uint64_t key = visBuffer[gid.y * u.viewportDims.x + gid.x];
		if ( visKeyIsValid( key ) ) {
			const uint32_t clusterId = visUnpackClusterId( key );
			if ( clusterId < u.clusterCount ) {
				hasPixel = true;
				const VisBufferInstanceGpu inst =
					vb_metal::loadMeshletInstance( u, clusterId, instances, meshletInstanceIds );
				matId = ( inst.materialSlotOverride != 0xFFFFFFFFu ) ? inst.materialSlotOverride
																	 : meshlets[clusterId].materialId;
			}
		}
	}

	// SIMD-group visible pixel count -> TG SRAM (1 global atomic per tile!) + fast coherent mat dedup.
	const uint32_t activeMask = vb_metal::simdBallotMask( hasPixel );
	if ( simdLane == 0u && simdGroupId < kMaxTileSimdGroups ) {
		tgSimdVisPx[simdGroupId] = popcount( activeMask );
	}
	if ( activeMask != 0u ) {
		const uint32_t activeCount = popcount( activeMask );
		const uint32_t firstLane = ctz( activeMask );
		const uint32_t firstMat = simd_broadcast( matId, ushort( firstLane ) );
		const bool allSameMat = ( vb_metal::simdBallotMask( !hasPixel || ( matId == firstMat ) ) == 0xFFFFFFFFu );
		if ( allSameMat ) {
			if ( simdLane == firstLane ) {
				vb_metal::insertMaterialTileCount( tgSlotKey, tgSlotCount, firstMat, activeCount );
			}
		} else if ( hasPixel ) {
			vb_metal::insertMaterialTileCount( tgSlotKey, tgSlotCount, matId, 1u );
		}
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( linTid == 0u ) {
		uint32_t tileVisPx = 0u;
		for ( uint32_t sg = 0u; sg < numSgs; ++sg ) {
			tileVisPx += tgSimdVisPx[sg];
		}
		tgTileState[0] = tileVisPx;
		tgTileState[1] = 0u;
		tgTileState[2] = 0u;
		if ( tileVisPx > 0u ) {
			atomic_fetch_add_explicit( &counters->visiblePixels, tileVisPx, memory_order_relaxed );
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Empty sky tile fast-out (uniform across every thread in tile).
	if ( tgTileState[0] == 0u ) {
		return;
	}

	// Compact populated hash-table slots into contiguous TG-SRAM arrays (1 iter for 16x16, 4 for 8x8).
	const uint32_t lowerMask = ( 1u << simdLane ) - 1u;
	for ( uint32_t base = 0u; base < vb_metal::kVisTileMatTableSize; base += tgThreads ) {
		const uint32_t idx = base + linTid;
		const uint32_t cnt = atomic_load_explicit( &tgSlotCount[idx], memory_order_relaxed );
		const bool populated = ( cnt > 0u );
		const uint32_t popMask = vb_metal::simdBallotMask( populated );
		if ( simdLane == 0u && simdGroupId < kMaxTileSimdGroups ) {
			tgSimdBins[simdGroupId] = popcount( popMask );
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( linTid == 0u ) {
			uint32_t running = tgTileState[1];
			for ( uint32_t sg = 0u; sg < numSgs; ++sg ) {
				tgSimdBinOff[sg] = running;
				running += tgSimdBins[sg];
			}
			tgTileState[1] = running;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( populated && simdGroupId < kMaxTileSimdGroups ) {
			const uint32_t outSlot = tgSimdBinOff[simdGroupId] + popcount( popMask & lowerMask );
			tgOutMat[outSlot] = atomic_load_explicit( &tgSlotKey[idx], memory_order_relaxed );
			tgOutCnt[outSlot] = cnt;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	// Single global atomic reservation for ALL materials in this tile!
	if ( linTid == 0u ) {
		const uint32_t nBins = tgTileState[1];
		if ( nBins > 0u ) {
			const uint32_t gBase = atomic_fetch_add_explicit( outTileBinCount, nBins, memory_order_relaxed );
			tgTileState[2] = gBase;
			const uint32_t gEnd = gBase + nBins;
			if ( gEnd > u.maxTileBins ) {
				const uint32_t ovf = gEnd - max( gBase, u.maxTileBins );
				atomic_fetch_add_explicit( &overflowCounters->tileBinOverflowCount, ovf, memory_order_relaxed );
			}
		} else {
			tgTileState[2] = 0u;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Coalesced global writes for this tile's MaterialTileBinGpu records.
	const uint32_t nBins = tgTileState[1];
	const uint32_t gBase = tgTileState[2];
	for ( uint32_t b = linTid; b < nBins; b += tgThreads ) {
		const uint32_t dst = gBase + b;
		if ( dst < u.maxTileBins ) {
			MaterialTileBinGpu bin;
			bin.tileX = tgid.x;
			bin.tileY = tgid.y;
			bin.materialId = tgOutMat[b];
			bin.pixelMaskOrCount = tgOutCnt[b];
			outTileBins[dst] = bin;
		}
	}
}

// ============================================================================
// 8. Deferred VisBuffer Material Shade Pass (Zero G-Buffer Bandwidth!)
//    Dispatched strictly over active MaterialTileBinGpu bins; evaluates every
//    visible pixel ONCE using exact analytical perspective barycentrics & ddx/ddy.
// ============================================================================
kernel void visShadeDeferredMaterialTile( uint3 tgid [[threadgroup_position_in_grid]],
										  uint3 lid [[thread_position_in_threadgroup]],
										  constant VisBufferUniforms& u [[buffer( 0 )]],
										  const device uint64_t* visBuffer [[buffer( 1 )]],
										  const device VisBufferMeshletGpu* meshlets [[buffer( 2 )]],
										  const device VisBufferVertexGpu* vertices [[buffer( 3 )]],
										  const device uint8_t* localIndices [[buffer( 4 )]],
										  const device VisBufferMaterialGpu* materials [[buffer( 5 )]],
										  const device MaterialTileBinGpu* tileBins [[buffer( 6 )]],
										  const device uint32_t* tileBinCount [[buffer( 7 )]],
										  const device VisBufferInstanceGpu* instances [[buffer( 8 )]],
										  const device uint32_t* meshletInstanceIds [[buffer( 9 )]],
										  texture2d<float, access::write> outColor [[texture( 0 )]],
										  texture2d_array<float, access::sample> albedoTexArray [[texture( 1 )]] ) {
	const uint32_t binIdx = tgid.x;
	const uint32_t maxBins = min( tileBinCount[0], u.maxTileBins );
	if ( binIdx >= maxBins ) {
		return;
	}

	const MaterialTileBinGpu bin = tileBins[binIdx];
	const uint2 px = uint2( bin.tileX * u.tileSizePx + lid.x, bin.tileY * u.tileSizePx + lid.y );
	if ( px.x >= u.viewportDims.x || px.y >= u.viewportDims.y ) {
		return;
	}

	const uint64_t key = visBuffer[px.y * u.viewportDims.x + px.x];
	if ( !visKeyIsValid( key ) ) {
		return;
	}

	const uint32_t clusterId = visUnpackClusterId( key );
	const uint32_t triId = visUnpackTriId( key );
	if ( clusterId >= u.clusterCount ) {
		return;
	}

	const VisBufferMeshletGpu m = meshlets[clusterId];
	const VisBufferInstanceGpu inst =
		vb_metal::loadMeshletInstance( u, clusterId, instances, meshletInstanceIds );
	const uint32_t effMatId = ( inst.materialSlotOverride != 0xFFFFFFFFu ) ? inst.materialSlotOverride : m.materialId;
	if ( effMatId != bin.materialId || triId >= m.triCount ) {
		return;
	}

	const uint32_t idxBase = m.primOffset + triId * 3u;
	const uint32_t i0 = uint32_t( localIndices[idxBase + 0u] );
	const uint32_t i1 = uint32_t( localIndices[idxBase + 1u] );
	const uint32_t i2 = uint32_t( localIndices[idxBase + 2u] );

	VisBufferVertexGpu v0 = vertices[m.vertexOffset + i0];
	VisBufferVertexGpu v1 = vertices[m.vertexOffset + i1];
	VisBufferVertexGpu v2 = vertices[m.vertexOffset + i2];
	if ( ( u.flags & kVisFlagHasInstanceTable ) != 0u ) {
		v0.posU.xyz = ( inst.worldFromLocal * float4( v0.posU.xyz, 1.0f ) ).xyz;
		v1.posU.xyz = ( inst.worldFromLocal * float4( v1.posU.xyz, 1.0f ) ).xyz;
		v2.posU.xyz = ( inst.worldFromLocal * float4( v2.posU.xyz, 1.0f ) ).xyz;
		v0.normalV.xyz = vb_metal::transformNormalWorld( inst.worldFromLocal, v0.normalV.xyz );
		v1.normalV.xyz = vb_metal::transformNormalWorld( inst.worldFromLocal, v1.normalV.xyz );
		v2.normalV.xyz = vb_metal::transformNormalWorld( inst.worldFromLocal, v2.normalV.xyz );
	}

	const float4 c0 = u.viewProj * float4( v0.posU.xyz, 1.0f );
	const float4 c1 = u.viewProj * float4( v1.posU.xyz, 1.0f );
	const float4 c2 = u.viewProj * float4( v2.posU.xyz, 1.0f );

	const VisBarycentrics bary =
		visComputePerspectiveBarycentrics( c0, c1, c2, float2( px ) + 0.5f, float2( u.viewportDims ) );
	if ( bary.valid == 0u ) {
		return;
	}

	const float2 uv0 = float2( v0.posU.w, v0.normalV.w );
	const float2 uv1 = float2( v1.posU.w, v1.normalV.w );
	const float2 uv2 = float2( v2.posU.w, v2.normalV.w );
	const float2 uv = visInterpolateFloat2( bary, uv0, uv1, uv2 );
	const float2 duvdx = visInterpolateFloat2Ddx( bary, uv0, uv1, uv2 );
	const float2 duvdy = visInterpolateFloat2Ddy( bary, uv0, uv1, uv2 );

	const uint32_t matSlot = min( effMatId, max( u.maxMaterialSlots, 1u ) - 1u );
	const VisBufferMaterialGpu mat = materials[matSlot];
	const float4 texSample = vb_metal::sampleRealAlbedoTex( u, mat, uv, duvdx, duvdy, albedoTexArray );
	const VisShadedSample sample =
		visEvaluateDeferredMaterialWithSample( bary, v0, v1, v2, mat, u.cameraPos.xyz, texSample );
	outColor.write( sample.colorDepth, px );
}

// ============================================================================
// 9. Overflow-Safe Full-Screen VisBuffer Shade Fallback
//    Dispatched indirectly with {0, 1, 1} when tileBinOverflowCount == 0 (0 GPU
//    cost!) and {tilesX, tilesY, 1} if tileBinOverflowCount > 0 so ZERO screen
//    tiles are EVER silently dropped to black.
// ============================================================================
kernel void visShadeOverflowFallback( uint2 gid [[thread_position_in_grid]],
									  constant VisBufferUniforms& u [[buffer( 0 )]],
									  const device uint64_t* visBuffer [[buffer( 1 )]],
									  const device VisBufferMeshletGpu* meshlets [[buffer( 2 )]],
									  const device VisBufferVertexGpu* vertices [[buffer( 3 )]],
									  const device uint8_t* localIndices [[buffer( 4 )]],
									  const device VisBufferMaterialGpu* materials [[buffer( 5 )]],
									  const device VisBufferInstanceGpu* instances [[buffer( 6 )]],
									  const device uint32_t* meshletInstanceIds [[buffer( 7 )]],
									  texture2d<float, access::write> outColor [[texture( 0 )]],
									  texture2d_array<float, access::sample> albedoTexArray [[texture( 1 )]] ) {
	if ( gid.x >= u.viewportDims.x || gid.y >= u.viewportDims.y ) {
		return;
	}

	const uint64_t key = visBuffer[gid.y * u.viewportDims.x + gid.x];
	if ( !visKeyIsValid( key ) ) {
		return;
	}

	const uint32_t clusterId = visUnpackClusterId( key );
	const uint32_t triId = visUnpackTriId( key );
	if ( clusterId >= u.clusterCount ) {
		return;
	}

	const VisBufferMeshletGpu m = meshlets[clusterId];
	if ( triId >= m.triCount ) {
		return;
	}

	const VisBufferInstanceGpu inst =
		vb_metal::loadMeshletInstance( u, clusterId, instances, meshletInstanceIds );
	const uint32_t effMatId = ( inst.materialSlotOverride != 0xFFFFFFFFu ) ? inst.materialSlotOverride : m.materialId;

	const uint32_t idxBase = m.primOffset + triId * 3u;
	const uint32_t i0 = uint32_t( localIndices[idxBase + 0u] );
	const uint32_t i1 = uint32_t( localIndices[idxBase + 1u] );
	const uint32_t i2 = uint32_t( localIndices[idxBase + 2u] );

	VisBufferVertexGpu v0 = vertices[m.vertexOffset + i0];
	VisBufferVertexGpu v1 = vertices[m.vertexOffset + i1];
	VisBufferVertexGpu v2 = vertices[m.vertexOffset + i2];
	if ( ( u.flags & kVisFlagHasInstanceTable ) != 0u ) {
		v0.posU.xyz = ( inst.worldFromLocal * float4( v0.posU.xyz, 1.0f ) ).xyz;
		v1.posU.xyz = ( inst.worldFromLocal * float4( v1.posU.xyz, 1.0f ) ).xyz;
		v2.posU.xyz = ( inst.worldFromLocal * float4( v2.posU.xyz, 1.0f ) ).xyz;
		v0.normalV.xyz = vb_metal::transformNormalWorld( inst.worldFromLocal, v0.normalV.xyz );
		v1.normalV.xyz = vb_metal::transformNormalWorld( inst.worldFromLocal, v1.normalV.xyz );
		v2.normalV.xyz = vb_metal::transformNormalWorld( inst.worldFromLocal, v2.normalV.xyz );
	}

	const float4 c0 = u.viewProj * float4( v0.posU.xyz, 1.0f );
	const float4 c1 = u.viewProj * float4( v1.posU.xyz, 1.0f );
	const float4 c2 = u.viewProj * float4( v2.posU.xyz, 1.0f );

	const VisBarycentrics bary =
		visComputePerspectiveBarycentrics( c0, c1, c2, float2( gid ) + 0.5f, float2( u.viewportDims ) );
	if ( bary.valid == 0u ) {
		return;
	}

	const float2 uv0 = float2( v0.posU.w, v0.normalV.w );
	const float2 uv1 = float2( v1.posU.w, v1.normalV.w );
	const float2 uv2 = float2( v2.posU.w, v2.normalV.w );
	const float2 uv = visInterpolateFloat2( bary, uv0, uv1, uv2 );
	const float2 duvdx = visInterpolateFloat2Ddx( bary, uv0, uv1, uv2 );
	const float2 duvdy = visInterpolateFloat2Ddy( bary, uv0, uv1, uv2 );

	const uint32_t matSlot = min( effMatId, max( u.maxMaterialSlots, 1u ) - 1u );
	const VisBufferMaterialGpu mat = materials[matSlot];
	const float4 texSample = vb_metal::sampleRealAlbedoTex( u, mat, uv, duvdx, duvdy, albedoTexArray );
	const VisShadedSample sample =
		visEvaluateDeferredMaterialWithSample( bary, v0, v1, v2, mat, u.cameraPos.xyz, texSample );
	outColor.write( sample.colorDepth, gid );
}

// ============================================================================
// 10. Frame-Connected Clear + Real GBuffer/Depth/Motion Attachment Resolve
//     Feeds real rasterized geometry, cooked textures, world normals, and
//     per-pixel camera + instance motion directly into EngineFrameRenderer!
// ============================================================================
kernel void visClearFrameAttachments( uint2 gid [[thread_position_in_grid]],
									  constant VisBufferUniforms& u [[buffer( 0 )]],
									  device uint64_t* visBuffer [[buffer( 1 )]],
									  device uint32_t* countersRaw [[buffer( 2 )]],
									  device uint32_t* postPassCount [[buffer( 3 )]],
									  device uint32_t* tileBinCount [[buffer( 4 )]],
									  device VisActiveRangeGpu* activeRange [[buffer( 5 )]],
									  device uint32_t* overflowCountersRaw [[buffer( 6 )]],
									  device VisQueueCursorsGpu* queueCursors [[buffer( 7 )]],
									  texture2d<float, access::write> outDepth [[texture( 0 )]],
									  texture2d<float, access::write> outGBufA [[texture( 1 )]],
									  texture2d<float, access::write> outGBufB [[texture( 2 )]],
									  texture2d<float, access::write> outMotion [[texture( 3 )]] ) {
	if ( gid.x == 0u && gid.y == 0u ) {
		for ( uint32_t i = 0u; i < 8u; ++i ) {
			countersRaw[i] = 0u;
		}
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			overflowCountersRaw[i] = 0u;
		}
		postPassCount[0] = 0u;
		tileBinCount[0] = 0u;
		activeRange[0].swBase = 0u;
		activeRange[0].swCount = 0u;
		activeRange[0].hwBase = 0u;
		activeRange[0].hwCount = 0u;
		queueCursors[0].swQueueCount = 0u;
		queueCursors[0].hwQueueCount = 0u;
	}
	if ( gid.x < u.viewportDims.x && gid.y < u.viewportDims.y ) {
		visBuffer[gid.y * u.viewportDims.x + gid.x] = 0ull;
	}
	const uint2 outDims = uint2( outDepth.get_width(), outDepth.get_height() );
	if ( gid.x >= outDims.x || gid.y >= outDims.y ) {
		return;
	}
	// Canonical OrraMetal GBuffer layout (shared 1:1 with EngineFrameRenderer, ClusteredPBR, RestirGi):
	//   GBufferA = (albedo.rgb, metallic)
	//   GBufferB = (worldNormal.xyz, roughness)
	outDepth.write( float4( 0.0f, 0.0f, 0.0f, 1.0f ), gid );
	outGBufA.write( float4( 0.0f, 0.0f, 0.0f, 0.0f ), gid );
	outGBufB.write( float4( 0.0f, 0.0f, 1.0f, 1.0f ), gid );

	// Sky reprojection motion from current camera ray into previous viewProj.
	const float2 currUv = ( float2( gid ) + 0.5f ) / float2( max( outDims.x, 1u ), max( outDims.y, 1u ) );
	const float2 ndc = float2( currUv.x * 2.0f - 1.0f, 1.0f - currUv.y * 2.0f );
	const float4 farW = u.invViewProj * float4( ndc.x, ndc.y, 1e-4f, 1.0f );
	float2 skyMotion = float2( 0.0f );
	if ( abs( farW.w ) > 1e-6f ) {
		const float3 worldFar = farW.xyz / farW.w;
		const float4 prevClip = u.prevViewProj * float4( worldFar, 1.0f );
		if ( prevClip.w > 1e-5f ) {
			const float invW = 1.0f / prevClip.w;
			const float2 prevUv = float2( 0.5f + 0.5f * prevClip.x * invW, 0.5f - 0.5f * prevClip.y * invW );
			skyMotion = currUv - prevUv;
		}
	}
	if ( gid.x < outMotion.get_width() && gid.y < outMotion.get_height() ) {
		outMotion.write( float4( skyMotion.x, skyMotion.y, 0.0f, 1.0f ), gid );
	}
}

namespace vb_metal {
inline void writeResolvedGBufferPixel( uint2 px, constant VisBufferUniforms& u, uint32_t clusterId, uint32_t triId,
									   VisBufferMeshletGpu m, VisBufferInstanceGpu inst, uint32_t effMatId,
									   const device VisBufferVertexGpu* vertices,
									   const device uint8_t* localIndices,
									   const device VisBufferMaterialGpu* materials,
									   texture2d_array<float, access::sample> albedoTexArray,
									   texture2d<float, access::write> outDepth,
									   texture2d<float, access::write> outGBufA,
									   texture2d<float, access::write> outGBufB,
									   texture2d<float, access::write> outMotion ) {
	(void)clusterId;
	const uint32_t idxBase = m.primOffset + triId * 3u;
	const uint32_t i0 = uint32_t( localIndices[idxBase + 0u] );
	const uint32_t i1 = uint32_t( localIndices[idxBase + 1u] );
	const uint32_t i2 = uint32_t( localIndices[idxBase + 2u] );

	const VisBufferVertexGpu lv0 = vertices[m.vertexOffset + i0];
	const VisBufferVertexGpu lv1 = vertices[m.vertexOffset + i1];
	const VisBufferVertexGpu lv2 = vertices[m.vertexOffset + i2];

	float3 p0 = lv0.posU.xyz;
	float3 p1 = lv1.posU.xyz;
	float3 p2 = lv2.posU.xyz;
	float3 pp0 = p0;
	float3 pp1 = p1;
	float3 pp2 = p2;
	float3 n0 = lv0.normalV.xyz;
	float3 n1 = lv1.normalV.xyz;
	float3 n2 = lv2.normalV.xyz;
	if ( ( u.flags & kVisFlagHasInstanceTable ) != 0u ) {
		p0 = ( inst.worldFromLocal * float4( lv0.posU.xyz, 1.0f ) ).xyz;
		p1 = ( inst.worldFromLocal * float4( lv1.posU.xyz, 1.0f ) ).xyz;
		p2 = ( inst.worldFromLocal * float4( lv2.posU.xyz, 1.0f ) ).xyz;
		pp0 = ( inst.prevWorldFromLocal * float4( lv0.posU.xyz, 1.0f ) ).xyz;
		pp1 = ( inst.prevWorldFromLocal * float4( lv1.posU.xyz, 1.0f ) ).xyz;
		pp2 = ( inst.prevWorldFromLocal * float4( lv2.posU.xyz, 1.0f ) ).xyz;
		n0 = transformNormalWorld( inst.worldFromLocal, lv0.normalV.xyz );
		n1 = transformNormalWorld( inst.worldFromLocal, lv1.normalV.xyz );
		n2 = transformNormalWorld( inst.worldFromLocal, lv2.normalV.xyz );
	}

	const float4 c0 = u.viewProj * float4( p0, 1.0f );
	const float4 c1 = u.viewProj * float4( p1, 1.0f );
	const float4 c2 = u.viewProj * float4( p2, 1.0f );

	const VisBarycentrics bary =
		visComputePerspectiveBarycentrics( c0, c1, c2, float2( px ) + 0.5f, float2( u.viewportDims ) );
	if ( bary.valid == 0u ) {
		return;
	}

	const float3 N = normalize( visInterpolateFloat3( bary, n0, n1, n2 ) );
	const float3 prevWorldPos = visInterpolateFloat3( bary, pp0, pp1, pp2 );
	const float2 uv0 = float2( lv0.posU.w, lv0.normalV.w );
	const float2 uv1 = float2( lv1.posU.w, lv1.normalV.w );
	const float2 uv2 = float2( lv2.posU.w, lv2.normalV.w );
	const float2 uv = visInterpolateFloat2( bary, uv0, uv1, uv2 );
	const float2 duvdx = visInterpolateFloat2Ddx( bary, uv0, uv1, uv2 );
	const float2 duvdy = visInterpolateFloat2Ddy( bary, uv0, uv1, uv2 );

	float3 albedo = float3( 1.0f, 0.0f, 1.0f );
	float roughness = 1.0f;
	float metallic = 0.0f;
	if ( effMatId < u.maxMaterialSlots ) {
		const VisBufferMaterialGpu mat = materials[effMatId];
		const float4 texSample = sampleRealAlbedoTex( u, mat, uv, duvdx, duvdy, albedoTexArray );
		albedo = clamp( mat.baseColorRoughness.xyz * texSample.xyz, float3( 0.0f ), float3( 1.0f ) );
		roughness = clamp( mat.baseColorRoughness.w, 0.04f, 1.0f );
		metallic = clamp( mat.metallic, 0.0f, 1.0f );
	}
	const float2 motionUv =
		visComputeScreenMotionUv( u.prevViewProj, prevWorldPos, float2( px ) + 0.5f, float2( u.viewportDims ) );

	if ( px.x < outDepth.get_width() && px.y < outDepth.get_height() ) {
		outDepth.write( float4( clamp( bary.depth, 0.0f, 1.0f ), 0.0f, 0.0f, 1.0f ), px );
	}
	if ( px.x < outGBufA.get_width() && px.y < outGBufA.get_height() ) {
		outGBufA.write( float4( albedo, metallic ), px );
	}
	if ( px.x < outGBufB.get_width() && px.y < outGBufB.get_height() ) {
		const bool castsShadow =
			( ( u.flags & kVisFlagHasInstanceTable ) == 0u ) || ( ( inst.flags & kVisInstFlagNoCastShadow ) == 0u );
		outGBufB.write( float4( N, castsShadow ? roughness : -roughness ), px );
	}
	if ( px.x < outMotion.get_width() && px.y < outMotion.get_height() ) {
		outMotion.write( float4( motionUv.x, motionUv.y, 0.0f, 1.0f ), px );
	}
}
} // namespace vb_metal

kernel void visResolveGBufferAndMotionTile( uint3 tgid [[threadgroup_position_in_grid]],
											uint3 lid [[thread_position_in_threadgroup]],
											constant VisBufferUniforms& u [[buffer( 0 )]],
											const device uint64_t* visBuffer [[buffer( 1 )]],
											const device VisBufferMeshletGpu* meshlets [[buffer( 2 )]],
											const device VisBufferVertexGpu* vertices [[buffer( 3 )]],
											const device uint8_t* localIndices [[buffer( 4 )]],
											const device VisBufferMaterialGpu* materials [[buffer( 5 )]],
											const device MaterialTileBinGpu* tileBins [[buffer( 6 )]],
											const device uint32_t* tileBinCount [[buffer( 7 )]],
											const device VisBufferInstanceGpu* instances [[buffer( 8 )]],
											const device uint32_t* meshletInstanceIds [[buffer( 9 )]],
											texture2d<float, access::write> outDepth [[texture( 0 )]],
											texture2d<float, access::write> outGBufA [[texture( 1 )]],
											texture2d<float, access::write> outGBufB [[texture( 2 )]],
											texture2d<float, access::write> outMotion [[texture( 3 )]],
											texture2d_array<float, access::sample> albedoTexArray [[texture( 4 )]] ) {
	const uint32_t binIdx = tgid.x;
	const uint32_t maxBins = min( tileBinCount[0], u.maxTileBins );
	if ( binIdx >= maxBins ) {
		return;
	}
	const MaterialTileBinGpu bin = tileBins[binIdx];
	const uint2 px = uint2( bin.tileX * u.tileSizePx + lid.x, bin.tileY * u.tileSizePx + lid.y );
	if ( px.x >= u.viewportDims.x || px.y >= u.viewportDims.y ) {
		return;
	}
	const uint64_t key = visBuffer[px.y * u.viewportDims.x + px.x];
	if ( !visKeyIsValid( key ) ) {
		return;
	}
	const uint32_t clusterId = visUnpackClusterId( key );
	const uint32_t triId = visUnpackTriId( key );
	if ( clusterId >= u.clusterCount ) {
		return;
	}
	const VisBufferMeshletGpu m = meshlets[clusterId];
	const VisBufferInstanceGpu inst =
		vb_metal::loadMeshletInstance( u, clusterId, instances, meshletInstanceIds );
	const uint32_t effMatId = ( inst.materialSlotOverride != 0xFFFFFFFFu ) ? inst.materialSlotOverride : m.materialId;
	if ( effMatId != bin.materialId || triId >= m.triCount ) {
		return;
	}
	vb_metal::writeResolvedGBufferPixel( px, u, clusterId, triId, m, inst, effMatId, vertices, localIndices, materials,
										 albedoTexArray, outDepth, outGBufA, outGBufB, outMotion );
}

kernel void visResolveGBufferAndMotionOverflow( uint2 gid [[thread_position_in_grid]],
												constant VisBufferUniforms& u [[buffer( 0 )]],
												const device uint64_t* visBuffer [[buffer( 1 )]],
												const device VisBufferMeshletGpu* meshlets [[buffer( 2 )]],
												const device VisBufferVertexGpu* vertices [[buffer( 3 )]],
												const device uint8_t* localIndices [[buffer( 4 )]],
												const device VisBufferMaterialGpu* materials [[buffer( 5 )]],
												const device VisBufferInstanceGpu* instances [[buffer( 6 )]],
												const device uint32_t* meshletInstanceIds [[buffer( 7 )]],
												texture2d<float, access::write> outDepth [[texture( 0 )]],
												texture2d<float, access::write> outGBufA [[texture( 1 )]],
												texture2d<float, access::write> outGBufB [[texture( 2 )]],
												texture2d<float, access::write> outMotion [[texture( 3 )]],
												texture2d_array<float, access::sample> albedoTexArray [[texture( 4 )]] ) {
	if ( gid.x >= u.viewportDims.x || gid.y >= u.viewportDims.y ) {
		return;
	}
	const uint64_t key = visBuffer[gid.y * u.viewportDims.x + gid.x];
	if ( !visKeyIsValid( key ) ) {
		return;
	}
	const uint32_t clusterId = visUnpackClusterId( key );
	const uint32_t triId = visUnpackTriId( key );
	if ( clusterId >= u.clusterCount ) {
		return;
	}
	const VisBufferMeshletGpu m = meshlets[clusterId];
	if ( triId >= m.triCount ) {
		return;
	}
	const VisBufferInstanceGpu inst =
		vb_metal::loadMeshletInstance( u, clusterId, instances, meshletInstanceIds );
	const uint32_t effMatId = ( inst.materialSlotOverride != 0xFFFFFFFFu ) ? inst.materialSlotOverride : m.materialId;
	vb_metal::writeResolvedGBufferPixel( gid, u, clusterId, triId, m, inst, effMatId, vertices, localIndices, materials,
										 albedoTexArray, outDepth, outGBufA, outGBufB, outMotion );
}

// ============================================================================
// GPU-Driven Canonical GpuScene Table Binding & Directional Raster Shadow Pass
//   - Consumes GpuScene-owned instances, materials, and culled cluster remap
//     directly on the GPU (zero CPU readback, zero duplicated draw lists!).
//   - Rasterizes active VisBuffer meshlets into a Reversed-Z directional shadow
//     map completely independent of hardware ray tracing.
// ============================================================================

kernel void visBindSceneInstances( uint gid [[thread_position_in_grid]],
								   constant VisSceneTableBindUniforms& bu [[buffer( 0 )]],
								   const device VisSceneInstanceAbi* sceneInstances [[buffer( 1 )]],
								   device VisBufferInstanceGpu* outInstances [[buffer( 2 )]] ) {
	if ( gid >= bu.sceneInstanceCount ) {
		return;
	}
	const VisSceneInstanceAbi src = sceneInstances[gid];
	VisBufferInstanceGpu dst{};
	dst.worldFromLocal = src.worldFromLocal;
	dst.prevWorldFromLocal = src.prevWorldFromLocal;
	dst.materialSlotOverride =
		( src.materialSlotId != 0xFFFFFFFFu && src.materialSlotId < bu.sceneMaterialCount )
			? src.materialSlotId
			: 0xFFFFFFFFu;
	// kGpuInstActive = 1 << 0, kGpuInstVisible = 1 << 1, kGpuInstCastShadow = 1 << 2
	uint32_t instFlags = ( ( src.flags & 0x3u ) == 0x3u ) ? kVisInstFlagActive : 0u;
	if ( ( src.flags & 0x4u ) == 0u ) {
		instFlags |= kVisInstFlagNoCastShadow;
	}
	dst.flags = instFlags;
	dst.entityId = src.entityIndex;
	dst.pad0 = src.entityGeneration;
	outInstances[gid] = dst;
}

kernel void visBindSceneMaterials( uint gid [[thread_position_in_grid]],
								   constant VisSceneTableBindUniforms& bu [[buffer( 0 )]],
								   const device VisSceneMaterialAbi* sceneMaterials [[buffer( 1 )]],
								   device VisBufferMaterialGpu* outMaterials [[buffer( 2 )]] ) {
	if ( gid >= bu.sceneMaterialCount ) {
		return;
	}
	const VisSceneMaterialAbi src = sceneMaterials[gid];
	VisBufferMaterialGpu dst{};
	dst.baseColorRoughness = float4( clamp( src.baseColorFactor.xyz, float3( 0.0f ), float3( 1.0f ) ),
									 clamp( src.emissiveRoughness.w, 0.04f, 1.0f ) );
	dst.metallic = clamp( src.metallic, 0.0f, 1.0f );
	dst.uvScale = 1.0f;
	const bool hasTex = ( src.textureBindlessBase != 0xFFFFFFFFu );
	dst.bindlessTextureIndex = hasTex ? src.textureBindlessBase : 0u;
	dst.flags = hasTex ? kVisMatFlagHasAlbedoTex : 0u;
	outMaterials[gid] = dst;
}

kernel void visBindSceneRemap( uint gid [[thread_position_in_grid]],
							   constant VisSceneTableBindUniforms& bu [[buffer( 0 )]],
							   const device VisSceneClusterRemapAbi* sceneRemap [[buffer( 1 )]],
							   const device uint32_t* sceneCountersRaw [[buffer( 2 )]],
							   device uint32_t* outMeshletInstIds [[buffer( 3 )]] ) {
	if ( gid >= bu.clusterCount ) {
		return;
	}
	// GpuSceneCounters::remapEntryCount is word index 14 (64 B struct of 16 uint32_t words).
	const uint32_t liveRemapCount =
		( bu.hasSceneCounters != 0u ) ? min( sceneCountersRaw[14], bu.remapEntryLimit ) : bu.remapEntryLimit;
	if ( gid < liveRemapCount ) {
		const uint32_t instIdx = sceneRemap[gid].instanceIndex;
		outMeshletInstIds[gid] = ( instIdx < bu.sceneInstanceCount ) ? instIdx : 0xFFFFFFFFu;
	} else {
		outMeshletInstIds[gid] = 0xFFFFFFFFu;
	}
}

vertex float4 visMeshletShadowVertex( uint vid [[vertex_id]],
									  uint iid [[instance_id]],
									  constant VisShadowDepthUniforms& su [[buffer( 0 )]],
									  const device VisBufferMeshletGpu* meshlets [[buffer( 1 )]],
									  const device VisBufferVertexGpu* vertices [[buffer( 2 )]],
									  const device uint8_t* localIndices [[buffer( 3 )]],
									  const device VisBufferInstanceGpu* instances [[buffer( 4 )]],
									  const device uint32_t* meshletInstanceIds [[buffer( 5 )]] ) {
	if ( iid >= su.clusterCount ) {
		return float4( 0.0f, 0.0f, -1.0f, 1.0f );
	}
	const VisBufferMeshletGpu m = meshlets[iid];
	const uint32_t triIdx = vid / 3u;
	if ( triIdx >= m.triCount ) {
		return float4( 0.0f, 0.0f, -1.0f, 1.0f );
	}
	const uint32_t corner = vid - triIdx * 3u;
	const uint32_t localVertIdx = uint32_t( localIndices[m.primOffset + triIdx * 3u + corner] );
	float3 worldPos = vertices[m.vertexOffset + localVertIdx].posU.xyz;
	if ( su.hasInstanceTable != 0u ) {
		const uint32_t instIdx = meshletInstanceIds[iid];
		if ( instIdx == 0xFFFFFFFFu ) {
			return float4( 0.0f, 0.0f, -1.0f, 1.0f );
		}
		const VisBufferInstanceGpu inst = instances[instIdx];
		if ( ( inst.flags & kVisInstFlagActive ) == 0u || ( inst.flags & kVisInstFlagNoCastShadow ) != 0u ) {
			return float4( 0.0f, 0.0f, -1.0f, 1.0f );
		}
		worldPos = ( inst.worldFromLocal * float4( worldPos, 1.0f ) ).xyz;
	}
	return su.shadowViewProj * float4( worldPos, 1.0f );
}
