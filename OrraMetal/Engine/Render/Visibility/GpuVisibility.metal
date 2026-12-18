// ============================================================================
// Decima + Nanite GPU Visibility Pipeline — Compute Shaders (Metal)
//
// Hardware-Roofline Optimizations for Apple Silicon (M5 Max):
//   - SPD-style 4-mip-per-dispatch Hi-Z pyramid in threadgroup SRAM (exact
//     reversed-Z conservative MIN including odd-dimension border taps)
//   - 1 m integer-snapped camera-relative precision conversion
//   - Specialized uber-kernels via function constants:
//       kEnableHiZ, kEnableLodCrossFade, kEncodeICB,
//       kEnableConeCull, kEnableSubPixelCull
//   - 1-Matmul + 7-Add AABB screen projection + sameViewProj rect reuse
//   - Lean memory loads (filterMask early-out, skip unused prevLocalTransform,
//     frustum before normal-cone, 1-tap Hi-Z when pxMin == pxMax)
//   - Non-atomic SIMD-ballot currVisibleBits store (zero clear / zero atomics)
//   - 256-thread TG (8 SIMD-groups) with 1-cycle simd_ballot + popcount,
//     TG-reduced stats/compaction, inline Phase 2 indirect dispatch sizing,
//     and exact 32-lane SIMD batch accounting
//   - Dynamic articulated actor frustum + sub-pixel + Hi-Z culling
// ============================================================================

#ifndef ORRA_GPU_VISIBILITY_H_INCLUDED
#include "GpuVisibility.h"
#endif

using namespace metal;
using namespace engine::render::visibility;

constant bool kEnableHiZ [[function_constant( 0 )]];
constant bool kEnableLodCrossFade [[function_constant( 1 )]];
constant bool kEncodeICB [[function_constant( 2 )]];
constant bool kEnableConeCull [[function_constant( 3 )]];
constant bool kEnableSubPixelCull [[function_constant( 4 )]];

namespace vis_detail {

struct DrawIndexedIndirectArgsAtomic {
	uint32_t indexCount;
	atomic_uint instanceCount;
	uint32_t indexStart;
	int32_t baseVertex;
	uint32_t baseInstance;
};
static_assert( sizeof( DrawIndexedIndirectArgsAtomic ) == sizeof( DrawIndexedIndirectArgs ),
			   "Atomic draw args must match DrawIndexedIndirectArgs" );

struct VisibilityIcbRangeAtomic {
	uint32_t location;
	atomic_uint length;
};
static_assert( sizeof( VisibilityIcbRangeAtomic ) == sizeof( VisibilityIcbRange ),
			   "Atomic ICB range must match VisibilityIcbRange" );

struct VisibilityDispatchIndirectArgsAtomic {
	atomic_uint threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
};
static_assert( sizeof( VisibilityDispatchIndirectArgsAtomic ) == sizeof( VisibilityDispatchIndirectArgs ),
			   "Atomic dispatch args must match VisibilityDispatchIndirectArgs" );

struct VisibilityStatsAtomic {
	atomic_uint phase1VisibleCount;
	atomic_uint phase2CandidateCount;
	atomic_uint phase2VisibleCount;
	atomic_uint dynamicVisibleCount;
	atomic_uint frustumCulledCount;
	atomic_uint hiZCulledCount;
	atomic_uint lodCulledCount;
	atomic_uint filterCulledCount;
	atomic_uint coneCulledCount;
	atomic_uint subPixelCulledCount;
	atomic_uint simdAtomicBatches;
	atomic_uint icbOverflowCount;
};
static_assert( sizeof( VisibilityStatsAtomic ) == sizeof( VisibilityStats ),
			   "Atomic stats must match VisibilityStats" );

// Metal 3 Tier-2 Argument Buffer for GPU-encoded Indirect Command Buffer draws.
struct VisibilityIcbArgs {
	command_buffer icb;
	const device uint32_t* indexBuffer;
	uint32_t maxCommands;
	uint32_t pad0;
};

inline uint32_t simdBallotMask( bool cond ) {
	return static_cast<uint32_t>( static_cast<simd_vote::vote_t>( simd_ballot( cond ) ) );
}

inline float3 computeCameraRelativeOrigin( int3 worldCellM, float3 localOffsetCm,
										   constant VisibilityFrameUniforms& u ) {
	const int3 cellDeltaM = worldCellM - u.cameraCellM;
	return float3( cellDeltaM ) * float( kVisCellCentimetres ) + ( localOffsetCm - u.cameraLocalCm );
}

inline void transformAABBToCameraRelative( float4x4 localToCamRel, float3 localCenter, float3 localExtent,
										   thread float3& outCenter, thread float3& outExtent ) {
	outCenter = ( localToCamRel * float4( localCenter, 1.0f ) ).xyz;
	const float3 c0 = abs( localToCamRel[0].xyz );
	const float3 c1 = abs( localToCamRel[1].xyz );
	const float3 c2 = abs( localToCamRel[2].xyz );
	outExtent = c0 * localExtent.x + c1 * localExtent.y + c2 * localExtent.z;
}

// Matches OrraMetal Visibility.hpp inward-facing plane convention:
// dot(p, plane.xyz) + plane.w >= 0 is inside.
inline bool testFrustumAABB( constant float4* planes, float3 center, float3 extent ) {
	for ( uint32_t p = 0u; p < 6u; ++p ) {
		const float4 plane = planes[p];
		const float reach = dot( extent, abs( plane.xyz ) );
		if ( dot( center, plane.xyz ) + plane.w + reach < -0.001f ) {
			return false;
		}
	}
	return true;
}

// Nanite / Meshlet Normal-Cone Backface Culling (sphere-bound conservative proof):
// Returns true if potentially front-facing (VISIBLE), false if provably 100% backfacing (CULLED).
// Camera is at origin (0,0,0) in camera-relative space.
inline bool testNormalConeVisible( float4x4 localToCamRel, float4 localCenterRadius,
								   float4 normalConeAxisCutoff, uint32_t objectFlags ) {
	const float cutoff = normalConeAxisCutoff.w;
	if ( cutoff >= 1.0f || ( objectFlags & kVisObjTwoSided ) != 0u ) {
		return true;
	}
	const float3 localAxis = normalConeAxisCutoff.xyz;
	if ( dot( localAxis, localAxis ) < 1e-6f ) {
		return true;
	}

	const float3 c0 = localToCamRel[0].xyz;
	const float3 c1 = localToCamRel[1].xyz;
	const float3 c2 = localToCamRel[2].xyz;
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

	const float3 sphereCenter = ( localToCamRel * float4( localCenterRadius.xyz, 1.0f ) ).xyz;
	const float maxScale = max( length( c0 ), max( length( c1 ), length( c2 ) ) );
	const float sphereRadius = localCenterRadius.w * maxScale;
	const float dist = length( sphereCenter );
	if ( dist <= sphereRadius ) {
		return true;
	}

	// Strictly backfacing across all points in sphere & all normals in cone iff:
	// dot(sphereCenter, worldAxis) > dist * sin(halfAngle) + sphereRadius.
	return dot( sphereCenter, worldAxis ) <= ( dist * cutoff + sphereRadius );
}

// Simultaneous Parent/Child LOD range + smooth complementary cross-fade [0..1].
inline float evaluateLodFade( float childLodDistCm, float parentLodDistCm, float lodTransitionWidthCm,
							  float distCm ) {
	const bool hasChildMin = ( childLodDistCm > 0.0f );
	const bool hasParentMax = ( parentLodDistCm > 0.0f );

	if ( !kEnableLodCrossFade ) {
		if ( hasChildMin && distCm < childLodDistCm ) {
			return 0.0f;
		}
		if ( hasParentMax && distCm >= parentLodDistCm ) {
			return 0.0f;
		}
		return 1.0f;
	}

	const float refDist = max( childLodDistCm, parentLodDistCm );
	const float band = ( lodTransitionWidthCm > 0.0f ) ? lodTransitionWidthCm : max( 100.0f, 0.1f * refDist );
	const float halfBand = 0.5f * band;

	float fadeIn = 1.0f;
	if ( hasChildMin ) {
		const float lo = childLodDistCm - halfBand;
		const float hi = childLodDistCm + halfBand;
		if ( distCm <= lo ) {
			return 0.0f;
		}
		fadeIn = saturate( ( distCm - lo ) / max( hi - lo, 1e-4f ) );
	}

	float fadeOut = 1.0f;
	if ( hasParentMax ) {
		const float lo = parentLodDistCm - halfBand;
		const float hi = parentLodDistCm + halfBand;
		if ( distCm >= hi ) {
			return 0.0f;
		}
		fadeOut = saturate( ( hi - distCm ) / max( hi - lo, 1e-4f ) );
	}

	return fadeIn * fadeOut;
}

struct ProjectedRect {
	float2 uvMin;
	float2 uvMax;
	float boxMaxZ;
	bool valid;
	bool offScreen;
};

// 1-Matmul + 3 scaled edge vectors + 7 vector adds AABB projection (4x less ALU).
inline ProjectedRect projectAABBToScreen( float4x4 viewProj, float3 center, float3 extent ) {
	ProjectedRect rect;
	rect.uvMin = float2( 0.0f );
	rect.uvMax = float2( 0.0f );
	rect.boxMaxZ = 0.0f;
	rect.valid = true;
	rect.offScreen = false;

	const float3 bMin = center - extent;
	const float3 span = 2.0f * extent;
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

	// Straddling or behind near plane: cannot safely sub-pixel or Hi-Z cull.
	const float minW = min( min( min( c000.w, c100.w ), min( c010.w, c110.w ) ),
							min( min( c001.w, c101.w ), min( c011.w, c111.w ) ) );
	const float maxZSubW =
		max( max( max( c000.z - c000.w, c100.z - c100.w ), max( c010.z - c010.w, c110.z - c110.w ) ),
			 max( max( c001.z - c001.w, c101.z - c101.w ), max( c011.z - c011.w, c111.z - c111.w ) ) );
	if ( minW <= 1e-4f || maxZSubW >= 0.0f ) {
		rect.valid = false;
		return rect;
	}

	const float inv000 = 1.0f / c000.w;
	const float inv100 = 1.0f / c100.w;
	const float inv010 = 1.0f / c010.w;
	const float inv110 = 1.0f / c110.w;
	const float inv001 = 1.0f / c001.w;
	const float inv101 = 1.0f / c101.w;
	const float inv011 = 1.0f / c011.w;
	const float inv111 = 1.0f / c111.w;

	const float2 n000 = c000.xy * inv000;
	const float2 n100 = c100.xy * inv100;
	const float2 n010 = c010.xy * inv010;
	const float2 n110 = c110.xy * inv110;
	const float2 n001 = c001.xy * inv001;
	const float2 n101 = c101.xy * inv101;
	const float2 n011 = c011.xy * inv011;
	const float2 n111 = c111.xy * inv111;

	const float2 ndcMin =
		min( min( min( n000, n100 ), min( n010, n110 ) ), min( min( n001, n101 ), min( n011, n111 ) ) );
	const float2 ndcMax =
		max( max( max( n000, n100 ), max( n010, n110 ) ), max( max( n001, n101 ), max( n011, n111 ) ) );

	const float maxZ =
		max( max( max( c000.z * inv000, c100.z * inv100 ), max( c010.z * inv010, c110.z * inv110 ) ),
			 max( max( c001.z * inv001, c101.z * inv101 ), max( c011.z * inv011, c111.z * inv111 ) ) );

	// Matches OrraMetal Glass.metal toUV(): +Y NDC maps to top (v = 0).
	rect.uvMin = float2( 0.5f + 0.5f * ndcMin.x, 0.5f - 0.5f * ndcMax.y );
	rect.uvMax = float2( 0.5f + 0.5f * ndcMax.x, 0.5f - 0.5f * ndcMin.y );
	rect.boxMaxZ = saturate( max( maxZ, 0.0f ) );

	if ( rect.uvMax.x < 0.0f || rect.uvMin.x > 1.0f || rect.uvMax.y < 0.0f || rect.uvMin.y > 1.0f ) {
		rect.offScreen = true;
	}
	return rect;
}

inline bool testSubPixelRectVisible( ProjectedRect rect, float2 viewportSizePx, float minSubPixelExtentPx ) {
	if ( !rect.valid || minSubPixelExtentPx <= 0.0f ) {
		return true;
	}
	if ( rect.offScreen ) {
		return false;
	}
	const float2 uvLo = clamp( rect.uvMin, float2( 0.0f ), float2( 1.0f ) );
	const float2 uvHi = clamp( rect.uvMax, float2( 0.0f ), float2( 1.0f ) );
	const float2 extentPx = ( uvHi - uvLo ) * viewportSizePx;
	return max( extentPx.x, extentPx.y ) >= minSubPixelExtentPx;
}

// Conservative reversed-Z Hi-Z visibility test (returns true if VISIBLE, false if OCCLUDED).
// Reversed-Z convention: near = 1.0, far = 0.0.
// Hi-Z pyramid stores conservative MINIMUM depth (farthest occluder in footprint).
inline bool testHiZRectVisible( texture2d<float, access::read> hiZ, ProjectedRect rect, uint2 hiZSize,
								uint32_t hiZMipCount, float depthBias ) {
	if ( !rect.valid || rect.offScreen || hiZMipCount == 0u || hiZSize.x == 0u || hiZSize.y == 0u ) {
		return true;
	}

	const float2 uvLo = clamp( rect.uvMin, float2( 0.0f ), float2( 1.0f ) );
	const float2 uvHi = clamp( rect.uvMax, float2( 0.0f ), float2( 1.0f ) );

	const float2 sizePx = ( uvHi - uvLo ) * float2( hiZSize );
	const float maxDim = max( sizePx.x, sizePx.y );
	const int32_t maxMip = int32_t( min( hiZMipCount, uint32_t( kVisMaxHiZMips ) ) ) - 1;
	int32_t mip = ( maxDim > 1.0f ) ? int32_t( ceil( log2( maxDim ) ) ) : 0;
	mip = clamp( mip, 0, maxMip );

	uint2 mipDims = uint2( max( 1u, hiZSize.x >> uint32_t( mip ) ), max( 1u, hiZSize.y >> uint32_t( mip ) ) );
	int2 pxMin = clamp( int2( floor( uvLo * float2( mipDims ) ) ), int2( 0 ), int2( mipDims ) - int2( 1 ) );
	int2 pxMax = clamp( int2( floor( uvHi * float2( mipDims ) ) ), int2( 0 ), int2( mipDims ) - int2( 1 ) );

	// Non-power-of-two guard: bump one mip if projected span touches 3 texels along an axis.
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

	return ( rect.boxMaxZ + depthBias ) >= hiZMinDepth;
}

inline float reduce2x2Or3x3FromTile( const threadgroup float* srcTile, uint32_t tileStride, uint2 lid,
									 uint2 maxLocal, bool oddX, bool oddY ) {
	const uint2 base = lid * 2u;
	const uint2 c00 = min( base, maxLocal );
	const uint2 c10 = min( base + uint2( 1u, 0u ), maxLocal );
	const uint2 c01 = min( base + uint2( 0u, 1u ), maxLocal );
	const uint2 c11 = min( base + uint2( 1u, 1u ), maxLocal );
	float d = min( min( srcTile[c00.y * tileStride + c00.x], srcTile[c10.y * tileStride + c10.x] ),
				   min( srcTile[c01.y * tileStride + c01.x], srcTile[c11.y * tileStride + c11.x] ) );
	if ( oddX ) {
		const uint2 c20 = min( base + uint2( 2u, 0u ), maxLocal );
		const uint2 c21 = min( base + uint2( 2u, 1u ), maxLocal );
		d = min( d, min( srcTile[c20.y * tileStride + c20.x], srcTile[c21.y * tileStride + c21.x] ) );
	}
	if ( oddY ) {
		const uint2 c02 = min( base + uint2( 0u, 2u ), maxLocal );
		const uint2 c12 = min( base + uint2( 1u, 2u ), maxLocal );
		d = min( d, min( srcTile[c02.y * tileStride + c02.x], srcTile[c12.y * tileStride + c12.x] ) );
	}
	if ( oddX && oddY ) {
		const uint2 c22 = min( base + uint2( 2u, 2u ), maxLocal );
		d = min( d, srcTile[c22.y * tileStride + c22.x] );
	}
	return d;
}

// Fused SPD-style 4-mip-per-dispatch threadgroup SRAM conservative MIN reducer.
// Host guarantees each fused step either has even source dimensions or fits in 1 TG.
inline void reduceHiZTile4Mips( float d0, uint2 gid, uint2 lid, uint2 tgid,
								constant HiZDownsampleParams& params, texture2d<float, access::write> dst0,
								texture2d<float, access::write> dst1, texture2d<float, access::write> dst2,
								texture2d<float, access::write> dst3, threadgroup float* tile0,
								threadgroup float* tile1, threadgroup float* tile2 ) {
	if ( gid.x < params.dstSize[0].x && gid.y < params.dstSize[0].y ) {
		dst0.write( float4( d0, 0.0f, 0.0f, 0.0f ), gid );
	}
	if ( params.outMipCount <= 1u ) {
		return;
	}

	tile0[lid.y * 16u + lid.x] = d0;
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Output mip 1 (8x8 per 16x16 TG)
	{
		const uint2 g1 = tgid * 8u + lid;
		if ( lid.x < 8u && lid.y < 8u && g1.x < params.dstSize[1].x && g1.y < params.dstSize[1].y ) {
			const uint2 maxLocal = min( uint2( 15u ), params.dstSize[0] - uint2( 1u ) - tgid * 16u );
			const bool oddX = ( ( params.dstSize[0].x & 1u ) != 0u ) && ( params.dstSize[0].x > 1u );
			const bool oddY = ( ( params.dstSize[0].y & 1u ) != 0u ) && ( params.dstSize[0].y > 1u );
			const float d1 = reduce2x2Or3x3FromTile( tile0, 16u, lid, maxLocal, oddX, oddY );
			dst1.write( float4( d1, 0.0f, 0.0f, 0.0f ), g1 );
			tile1[lid.y * 8u + lid.x] = d1;
		}
	}
	if ( params.outMipCount <= 2u ) {
		return;
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Output mip 2 (4x4 per 16x16 TG)
	{
		const uint2 g2 = tgid * 4u + lid;
		if ( lid.x < 4u && lid.y < 4u && g2.x < params.dstSize[2].x && g2.y < params.dstSize[2].y ) {
			const uint2 maxLocal = min( uint2( 7u ), params.dstSize[1] - uint2( 1u ) - tgid * 8u );
			const bool oddX = ( ( params.dstSize[1].x & 1u ) != 0u ) && ( params.dstSize[1].x > 1u );
			const bool oddY = ( ( params.dstSize[1].y & 1u ) != 0u ) && ( params.dstSize[1].y > 1u );
			const float d2 = reduce2x2Or3x3FromTile( tile1, 8u, lid, maxLocal, oddX, oddY );
			dst2.write( float4( d2, 0.0f, 0.0f, 0.0f ), g2 );
			tile2[lid.y * 4u + lid.x] = d2;
		}
	}
	if ( params.outMipCount <= 3u ) {
		return;
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Output mip 3 (2x2 per 16x16 TG)
	{
		const uint2 g3 = tgid * 2u + lid;
		if ( lid.x < 2u && lid.y < 2u && g3.x < params.dstSize[3].x && g3.y < params.dstSize[3].y ) {
			const uint2 maxLocal = min( uint2( 3u ), params.dstSize[2] - uint2( 1u ) - tgid * 4u );
			const bool oddX = ( ( params.dstSize[2].x & 1u ) != 0u ) && ( params.dstSize[2].x > 1u );
			const bool oddY = ( ( params.dstSize[2].y & 1u ) != 0u ) && ( params.dstSize[2].y > 1u );
			const float d3 = reduce2x2Or3x3FromTile( tile2, 4u, lid, maxLocal, oddX, oddY );
			dst3.write( float4( d3, 0.0f, 0.0f, 0.0f ), g3 );
		}
	}
}

// Cover the full half-open footprint when the configured base grid
// differs from the source. The two axes need not use the same ratio.
// A partially covered texel belongs to each of its overlapping cells.
// In reversed depth, uncovered samples (zero) must win the minimum.
inline float readDepthSample( depth2d<float, access::read> source, uint2 p ) {
	return source.read( p );
}
inline float readDepthSample( texture2d<float, access::read> source, uint2 p ) {
	return source.read( p ).x;
}
template <typename Depth>
inline float minSourceDepth( Depth source, uint2 cell, uint2 src, uint2 dst ) {
	if ( any( cell >= dst ) )
		return 1.f;
	if ( all( src == dst ) )
		return readDepthSample( source, cell );
	if ( all( src == 2u * dst ) ) {
		const uint2 p = cell * 2u;
		return min( min( readDepthSample( source, p ), readDepthSample( source, p + uint2( 1u, 0u ) ) ),
					 min( readDepthSample( source, p + uint2( 0u, 1u ) ), readDepthSample( source, p + 1u ) ) );
	}
	// 2D Metal extents fit these products in 32 bits. Integer endpoints
	// avoid missing a single uncovered texel at a rational boundary.
	const uint2 first = cell * src / dst;
	const uint2 limit = ( ( cell + 1u ) * src + dst - 1u ) / dst;
	float nearestOpen = 1.f;
	for ( uint y = first.y; y < limit.y; ++y )
		for ( uint x = first.x; x < limit.x; ++x )
			nearestOpen = min( nearestOpen, readDepthSample( source, uint2( x, y ) ) );
	return nearestOpen;
}

} // namespace vis_detail
using namespace vis_detail;

// ----------------------------------------------------------------------------
// SPD-Style Hi-Z Pyramid Generation (4 Mips/Dispatch, Reversed-Z MIN)
// ----------------------------------------------------------------------------

kernel void buildHiZMip0FromDepth( depth2d<float, access::read> srcDepth [[texture( 0 )]],
								   texture2d<float, access::write> dst0 [[texture( 1 )]],
								   texture2d<float, access::write> dst1 [[texture( 2 )]],
								   texture2d<float, access::write> dst2 [[texture( 3 )]],
								   texture2d<float, access::write> dst3 [[texture( 4 )]],
								   constant HiZDownsampleParams& params [[buffer( 0 )]],
								   uint2 gid [[thread_position_in_grid]],
								   uint2 lid [[thread_position_in_threadgroup]],
								   uint2 tgid [[threadgroup_position_in_grid]] ) {
	threadgroup float tile0[256];
	threadgroup float tile1[64];
	threadgroup float tile2[16];

	const float d0 = minSourceDepth( srcDepth, gid, params.srcSize, params.dstSize[0] );
	reduceHiZTile4Mips( d0, gid, lid, tgid, params, dst0, dst1, dst2, dst3, tile0, tile1, tile2 );
}

kernel void buildHiZMip0( texture2d<float, access::read> srcDepth [[texture( 0 )]],
						  texture2d<float, access::write> dst0 [[texture( 1 )]],
						  texture2d<float, access::write> dst1 [[texture( 2 )]],
						  texture2d<float, access::write> dst2 [[texture( 3 )]],
						  texture2d<float, access::write> dst3 [[texture( 4 )]],
						  constant HiZDownsampleParams& params [[buffer( 0 )]],
						  uint2 gid [[thread_position_in_grid]], uint2 lid [[thread_position_in_threadgroup]],
						  uint2 tgid [[threadgroup_position_in_grid]] ) {
	threadgroup float tile0[256];
	threadgroup float tile1[64];
	threadgroup float tile2[16];

	const float d0 = minSourceDepth( srcDepth, gid, params.srcSize, params.dstSize[0] );
	reduceHiZTile4Mips( d0, gid, lid, tgid, params, dst0, dst1, dst2, dst3, tile0, tile1, tile2 );
}

kernel void buildHiZMipDown( texture2d<float, access::read> srcHiZ [[texture( 0 )]],
							 texture2d<float, access::write> dst0 [[texture( 1 )]],
							 texture2d<float, access::write> dst1 [[texture( 2 )]],
							 texture2d<float, access::write> dst2 [[texture( 3 )]],
							 texture2d<float, access::write> dst3 [[texture( 4 )]],
							 constant HiZDownsampleParams& params [[buffer( 0 )]],
							 uint2 gid [[thread_position_in_grid]],
							 uint2 lid [[thread_position_in_threadgroup]],
							 uint2 tgid [[threadgroup_position_in_grid]] ) {
	threadgroup float tile0[256];
	threadgroup float tile1[64];
	threadgroup float tile2[16];

	float d0 = 1.0f;
	if ( gid.x < params.dstSize[0].x && gid.y < params.dstSize[0].y ) {
		const uint2 base = gid * 2u;
		const uint2 maxCoord = params.srcSize - uint2( 1u, 1u );
		d0 = min( min( srcHiZ.read( min( base, maxCoord ) ).x,
					   srcHiZ.read( min( base + uint2( 1u, 0u ), maxCoord ) ).x ),
				  min( srcHiZ.read( min( base + uint2( 0u, 1u ), maxCoord ) ).x,
					   srcHiZ.read( min( base + uint2( 1u, 1u ), maxCoord ) ).x ) );

		// Conservative odd-dimension border taps cover every overlapping source texel.
		const bool oddX = ( ( params.srcSize.x & 1u ) != 0u ) && ( params.srcSize.x > 1u );
		const bool oddY = ( ( params.srcSize.y & 1u ) != 0u ) && ( params.srcSize.y > 1u );
		if ( oddX ) {
			d0 = min( d0, min( srcHiZ.read( min( base + uint2( 2u, 0u ), maxCoord ) ).x,
							   srcHiZ.read( min( base + uint2( 2u, 1u ), maxCoord ) ).x ) );
		}
		if ( oddY ) {
			d0 = min( d0, min( srcHiZ.read( min( base + uint2( 0u, 2u ), maxCoord ) ).x,
							   srcHiZ.read( min( base + uint2( 1u, 2u ), maxCoord ) ).x ) );
		}
		if ( oddX && oddY ) {
			d0 = min( d0, srcHiZ.read( min( base + uint2( 2u, 2u ), maxCoord ) ).x );
		}
	}

	reduceHiZTile4Mips( d0, gid, lid, tgid, params, dst0, dst1, dst2, dst3, tile0, tile1, tile2 );
}

// ----------------------------------------------------------------------------
// Pass Reset (also initializes Phase 2 indirect dispatch args to {0, 1, 1})
// ----------------------------------------------------------------------------

kernel void resetVisibilityPass( constant VisibilityFrameUniforms& u [[buffer( 0 )]],
								 const device QuerySetup* setups [[buffer( 1 )]],
								 device DrawIndexedIndirectArgsAtomic* drawArgs [[buffer( 2 )]],
								 device VisibilityStatsAtomic& stats [[buffer( 3 )]],
								 device VisibilityIcbRangeAtomic& icbRange [[buffer( 4 )]],
								 device VisibilityDispatchIndirectArgsAtomic& phase2DispatchArgs
								 [[buffer( 5 )]],
								 uint32_t tid [[thread_position_in_grid]] ) {
	if ( tid == 0u ) {
		icbRange.location = 0u;
		atomic_store_explicit( &icbRange.length, 0u, memory_order_relaxed );
		if ( u.phase == kVisPhase1 ) {
			atomic_store_explicit( &phase2DispatchArgs.threadgroupsPerGridX, 0u, memory_order_relaxed );
			phase2DispatchArgs.threadgroupsPerGridY = 1u;
			phase2DispatchArgs.threadgroupsPerGridZ = 1u;
			atomic_store_explicit( &stats.phase1VisibleCount, 0u, memory_order_relaxed );
			atomic_store_explicit( &stats.phase2CandidateCount, 0u, memory_order_relaxed );
			atomic_store_explicit( &stats.phase2VisibleCount, 0u, memory_order_relaxed );
			atomic_store_explicit( &stats.dynamicVisibleCount, 0u, memory_order_relaxed );
			atomic_store_explicit( &stats.frustumCulledCount, 0u, memory_order_relaxed );
			atomic_store_explicit( &stats.hiZCulledCount, 0u, memory_order_relaxed );
			atomic_store_explicit( &stats.lodCulledCount, 0u, memory_order_relaxed );
			atomic_store_explicit( &stats.filterCulledCount, 0u, memory_order_relaxed );
			atomic_store_explicit( &stats.coneCulledCount, 0u, memory_order_relaxed );
			atomic_store_explicit( &stats.subPixelCulledCount, 0u, memory_order_relaxed );
			atomic_store_explicit( &stats.simdAtomicBatches, 0u, memory_order_relaxed );
			atomic_store_explicit( &stats.icbOverflowCount, 0u, memory_order_relaxed );
		} else {
			atomic_store_explicit( &stats.phase2VisibleCount, 0u, memory_order_relaxed );
			atomic_store_explicit( &stats.icbOverflowCount, 0u, memory_order_relaxed );
		}
	}

	if ( tid < u.setupCount ) {
		const QuerySetup s = setups[tid];
		drawArgs[tid].indexCount = s.indexCount;
		atomic_store_explicit( &drawArgs[tid].instanceCount, 0u, memory_order_relaxed );
		drawArgs[tid].indexStart = s.indexOffset;
		drawArgs[tid].baseVertex = s.baseVertex;
		drawArgs[tid].baseInstance = 0u;
	}
}

// ----------------------------------------------------------------------------
// Phase 1 Compute Culling (256-thread TG = 8 SIMD-groups)
//   - Lean loads (filterMask first, skip unused prevLocalTransform)
//   - Frustum before normal-cone, 1-matmul+7-add AABB projection, sameViewProj
//   - Non-atomic SIMD-ballot write to currVisibleBits
//   - 1-cycle simd_ballot/popcount + TG-reduced stats, compaction & dispatch args
// ----------------------------------------------------------------------------

kernel void cullPhase1(
	constant VisibilityFrameUniforms& u [[buffer( 0 )]], const device QueryInstance* instances [[buffer( 1 )]],
	const device QuerySetup* setups [[buffer( 2 )]], const device QueryObject* objects [[buffer( 3 )]],
	const device uint32_t* prevVisibleBits [[buffer( 4 )]], device uint32_t* currVisibleBits [[buffer( 5 )]],
	device VisibleInstance* visibleOut [[buffer( 6 )]],
	device DrawIndexedIndirectArgsAtomic* drawArgs [[buffer( 7 )]],
	device uint32_t* phase2Candidates [[buffer( 8 )]], device VisibilityStatsAtomic& stats [[buffer( 9 )]],
	device VisibilityDispatchIndirectArgsAtomic& phase2DispatchArgs [[buffer( 10 )]],
	constant VisibilityIcbArgs& icbArgs [[buffer( 11 ), function_constant( kEncodeICB )]],
	device VisibilityIcbRangeAtomic& icbRange [[buffer( 12 ), function_constant( kEncodeICB )]],
	texture2d<float, access::read> prevHiZ [[texture( 0 ), function_constant( kEnableHiZ )]],
	uint32_t id [[thread_position_in_grid]], uint32_t lid [[thread_index_in_threadgroup]],
	uint32_t laneId [[thread_index_in_simdgroup]], uint32_t simdGroupId [[simdgroup_index_in_threadgroup]] ) {
	threadgroup uint32_t tgSimdVisCount[8];
	threadgroup uint32_t tgSimdVisOff[8];
	threadgroup uint32_t tgSimdCandCount[8];
	threadgroup uint32_t tgSimdCandOff[8];
	threadgroup uint32_t tgSimdMinBucket[8];
	threadgroup uint32_t tgSimdMaxBucket[8];
	threadgroup uint32_t tgSimdStats[8][6];
	threadgroup uint32_t tgBases[4]; // [0]=visBase, [1]=icbBase, [2]=candBase, [3]=uniformBucket

	// Keep all 256 threads convergent through SIMD ballot & TG reduction (no early returns!).
	const bool active = ( id < u.instanceCount );

	bool emitVisible = false;
	bool emitCandidate = false;
	bool filterCulled = false;
	bool lodCulled = false;
	bool coneCulled = false;
	bool frustumCulled = false;
	bool subPixelCulled = false;
	bool hiZCulled = false;

	float4x4 camRelMat = float4x4( 1.0f );
	float lodFade = 0.0f;
	uint32_t setupIndex = 0u;
	uint32_t objectIndex = 0u;
	uint32_t drawArgsBucket = 0u;
	uint32_t setupIndexCount = 0u;
	uint32_t setupIndexOffset = 0u;
	int32_t setupBaseVertex = 0;

	if ( active ) {
		const device QueryInstance& instRef = instances[id];
		if ( ( instRef.filterMask & u.passFilterMask ) != u.passFilterMask ) {
			filterCulled = true;
		} else {
			const uint32_t objIdx = instRef.objectIndex;
			const device QueryObject& objRef = objects[objIdx];
			const float3 camRelOrigin =
				computeCameraRelativeOrigin( instRef.worldCellM, instRef.localOffsetCm, u );
			camRelMat = objRef.localTransform;
			camRelMat[3].xyz += camRelOrigin;

			const float4 localCenterRadius = instRef.localBoundsCenterRadius;
			float3 aabbCenter;
			float3 aabbExtent;
			transformAABBToCameraRelative( camRelMat, localCenterRadius.xyz, instRef.localBoundsExtent,
										   aabbCenter, aabbExtent );

			const float distCm = length( aabbCenter ) * max( u.lodBias, 1e-4f );
			lodFade = evaluateLodFade( instRef.childLodDistCm, instRef.parentLodDistCm,
									   instRef.lodTransitionWidthCm, distCm );

			if ( lodFade <= 0.0f ) {
				lodCulled = true;
			} else if ( !testFrustumAABB( u.frustumPlanes, aabbCenter, aabbExtent ) ) {
				frustumCulled = true;
			} else if ( kEnableConeCull &&
						!testNormalConeVisible( camRelMat, localCenterRadius, instRef.normalConeAxisCutoff,
												objRef.flags ) ) {
				coneCulled = true;
			} else {
				ProjectedRect currRect{};
				bool hasCurrRect = false;
				bool subPixelAlive = true;
				if ( kEnableSubPixelCull && u.minSubPixelExtentPx > 0.0f ) {
					currRect = projectAABBToScreen( u.viewProj, aabbCenter, aabbExtent );
					hasCurrRect = true;
					subPixelAlive =
						testSubPixelRectVisible( currRect, u.viewportSizePx, u.minSubPixelExtentPx );
				}

				if ( !subPixelAlive ) {
					subPixelCulled = true;
				} else {
					const bool wasVisible = ( ( prevVisibleBits[id >> 5u] >> ( id & 31u ) ) & 1u ) != 0u;
					if ( !wasVisible ) {
						emitCandidate = true;
					} else if ( kEnableHiZ && ( u.prevHiZAvailable != 0u ) ) {
						const ProjectedRect prevRect =
							( hasCurrRect && ( ( u.flags & kVisFrameSameViewProj ) != 0u ) )
								? currRect
								: projectAABBToScreen( u.prevViewProj, aabbCenter, aabbExtent );
						const bool hiZPass =
							testHiZRectVisible( prevHiZ, prevRect, u.hiZSize, u.hiZMipCount, u.hiZDepthBias );
						if ( !hiZPass ) {
							hiZCulled = true;
							emitCandidate = true;
						} else {
							emitVisible = true;
						}
					} else {
						emitVisible = true;
					}

					if ( emitVisible ) {
						setupIndex = instRef.setupIndex;
						objectIndex = objIdx;
						const QuerySetup setup = setups[setupIndex];
						drawArgsBucket = setup.drawArgsIndex;
						setupIndexCount = setup.indexCount;
						setupIndexOffset = setup.indexOffset;
						setupBaseVertex = setup.baseVertex;
					}
				}
			}
		}
	}

	// 1-cycle SIMD ballot & popcount across all 8 SIMD-groups.
	const uint32_t laneMask = ( 1u << laneId ) - 1u;
	const uint32_t visMask = simdBallotMask( emitVisible );
	const uint32_t visSimdTotal = popcount( visMask );
	const uint32_t visLaneOff = popcount( visMask & laneMask );

	// Non-atomic aligned store to currVisibleBits (each 32-lane SIMD-group owns unique word id >> 5).
	const uint32_t wordIdx = id >> 5u;
	if ( laneId == 0u && wordIdx < u.visibleBitWordCount ) {
		currVisibleBits[wordIdx] = visMask;
	}

	const uint32_t candMask = simdBallotMask( emitCandidate );
	const uint32_t candSimdTotal = popcount( candMask );
	const uint32_t candLaneOff = popcount( candMask & laneMask );

	const uint32_t simdFilter = popcount( simdBallotMask( filterCulled ) );
	const uint32_t simdLod = popcount( simdBallotMask( lodCulled ) );
	const uint32_t simdCone = popcount( simdBallotMask( coneCulled ) );
	const uint32_t simdFrustum = popcount( simdBallotMask( frustumCulled ) );
	const uint32_t simdSubPx = popcount( simdBallotMask( subPixelCulled ) );
	const uint32_t simdHiZ = popcount( simdBallotMask( hiZCulled ) );

	const uint32_t simdMinB = simd_min( emitVisible ? drawArgsBucket : 0xffffffffu );
	const uint32_t simdMaxB = simd_max( emitVisible ? drawArgsBucket : 0u );

	if ( laneId == 0u ) {
		tgSimdVisCount[simdGroupId] = visSimdTotal;
		tgSimdCandCount[simdGroupId] = candSimdTotal;
		tgSimdMinBucket[simdGroupId] = simdMinB;
		tgSimdMaxBucket[simdGroupId] = simdMaxB;
		tgSimdStats[simdGroupId][0] = simdFilter;
		tgSimdStats[simdGroupId][1] = simdLod;
		tgSimdStats[simdGroupId][2] = simdCone;
		tgSimdStats[simdGroupId][3] = simdFrustum;
		tgSimdStats[simdGroupId][4] = simdSubPx;
		tgSimdStats[simdGroupId][5] = simdHiZ;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Single-thread TG reduction: 1 atomic per 256-thread TG (8x less L2 contention)!
	if ( lid == 0u ) {
		uint32_t visPrefix = 0u;
		uint32_t candPrefix = 0u;
		uint32_t visBatches = 0u;
		uint32_t tgMinB = 0xffffffffu;
		uint32_t tgMaxB = 0u;
		uint32_t sumFilter = 0u;
		uint32_t sumLod = 0u;
		uint32_t sumCone = 0u;
		uint32_t sumFrustum = 0u;
		uint32_t sumSubPx = 0u;
		uint32_t sumHiZ = 0u;

		for ( uint32_t s = 0u; s < 8u; ++s ) {
			const uint32_t vc = tgSimdVisCount[s];
			tgSimdVisOff[s] = visPrefix;
			visPrefix += vc;
			if ( vc > 0u ) {
				++visBatches;
				tgMinB = min( tgMinB, tgSimdMinBucket[s] );
				tgMaxB = max( tgMaxB, tgSimdMaxBucket[s] );
			}

			const uint32_t cc = tgSimdCandCount[s];
			tgSimdCandOff[s] = candPrefix;
			candPrefix += cc;

			sumFilter += tgSimdStats[s][0];
			sumLod += tgSimdStats[s][1];
			sumCone += tgSimdStats[s][2];
			sumFrustum += tgSimdStats[s][3];
			sumSubPx += tgSimdStats[s][4];
			sumHiZ += tgSimdStats[s][5];
		}

		if ( sumFilter > 0u ) {
			atomic_fetch_add_explicit( &stats.filterCulledCount, sumFilter, memory_order_relaxed );
		}
		if ( sumLod > 0u ) {
			atomic_fetch_add_explicit( &stats.lodCulledCount, sumLod, memory_order_relaxed );
		}
		if ( sumCone > 0u ) {
			atomic_fetch_add_explicit( &stats.coneCulledCount, sumCone, memory_order_relaxed );
		}
		if ( sumFrustum > 0u ) {
			atomic_fetch_add_explicit( &stats.frustumCulledCount, sumFrustum, memory_order_relaxed );
		}
		if ( sumSubPx > 0u ) {
			atomic_fetch_add_explicit( &stats.subPixelCulledCount, sumSubPx, memory_order_relaxed );
		}
		if ( sumHiZ > 0u ) {
			atomic_fetch_add_explicit( &stats.hiZCulledCount, sumHiZ, memory_order_relaxed );
		}
		if ( visBatches > 0u ) {
			atomic_fetch_add_explicit( &stats.simdAtomicBatches, visBatches, memory_order_relaxed );
		}

		uint32_t vBase = 0u;
		uint32_t iBase = 0u;
		uint32_t uniformB = 0u;
		if ( visPrefix > 0u ) {
			vBase = atomic_fetch_add_explicit( &stats.phase1VisibleCount, visPrefix, memory_order_relaxed );
			if ( kEncodeICB ) {
				iBase = atomic_fetch_add_explicit( &icbRange.length, visPrefix, memory_order_relaxed );
				if ( iBase + visPrefix > icbArgs.maxCommands ) {
					atomic_fetch_min_explicit( &icbRange.length, icbArgs.maxCommands, memory_order_relaxed );
				}
				const uint32_t validVisCount =
					( vBase < u.maxVisibleInstances ) ? min( visPrefix, u.maxVisibleInstances - vBase ) : 0u;
				const uint32_t icbEnd = iBase + validVisCount;
				if ( validVisCount > 0u && icbEnd > icbArgs.maxCommands ) {
					const uint32_t tgOverflow = icbEnd - max( iBase, icbArgs.maxCommands );
					atomic_fetch_add_explicit( &stats.icbOverflowCount, tgOverflow, memory_order_relaxed );
				}
			}
			if ( tgMinB == tgMaxB ) {
				uniformB = 1u;
				if ( tgMinB < u.setupCount ) {
					atomic_fetch_add_explicit( &drawArgs[tgMinB].instanceCount, visPrefix,
											   memory_order_relaxed );
				}
			}
		}
		tgBases[0] = vBase;
		tgBases[1] = iBase;
		tgBases[3] = uniformB;

		uint32_t cBase = 0u;
		if ( candPrefix > 0u ) {
			cBase = atomic_fetch_add_explicit( &stats.phase2CandidateCount, candPrefix, memory_order_relaxed );
			const uint32_t neededGroups = ( min( cBase + candPrefix, u.instanceCount ) + 255u ) / 256u;
			atomic_fetch_max_explicit( &phase2DispatchArgs.threadgroupsPerGridX, neededGroups,
									   memory_order_relaxed );
		}
		tgBases[2] = cBase;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Fallback drawArgs bucket update only when multiple setups share a 256-thread TG.
	if ( tgBases[3] == 0u && visSimdTotal > 0u ) {
		if ( simdMinB == simdMaxB ) {
			if ( laneId == 0u && simdMinB < u.setupCount ) {
				atomic_fetch_add_explicit( &drawArgs[simdMinB].instanceCount, visSimdTotal,
										   memory_order_relaxed );
			}
		} else if ( emitVisible && drawArgsBucket < u.setupCount ) {
			atomic_fetch_add_explicit( &drawArgs[drawArgsBucket].instanceCount, 1u, memory_order_relaxed );
		}
	}

	if ( emitCandidate ) {
		const uint32_t candIdx = tgBases[2] + tgSimdCandOff[simdGroupId] + candLaneOff;
		if ( candIdx < u.instanceCount ) {
			phase2Candidates[candIdx] = id;
		}
	}

	if ( emitVisible ) {
		const uint32_t tgOff = tgSimdVisOff[simdGroupId] + visLaneOff;
		const uint32_t outSlot = tgBases[0] + tgOff;
		if ( outSlot < u.maxVisibleInstances ) {
			VisibleInstance vis;
			vis.cameraRelativeTransform = camRelMat;
			vis.lodFade = lodFade;
			vis.setupIndex = setupIndex;
			vis.objectIndex = objectIndex;
			vis.instanceIndex = id;
			visibleOut[outSlot] = vis;

			if ( kEncodeICB ) {
				const uint32_t icbIdx = tgBases[1] + tgOff;
				if ( icbIdx < icbArgs.maxCommands ) {
					render_command cmd( icbArgs.icb, icbIdx );
					cmd.draw_indexed_primitives( primitive_type::triangle, setupIndexCount,
												 icbArgs.indexBuffer + setupIndexOffset, 1u,
												 uint32_t( setupBaseVertex ), outSlot );
				}
			}
		}
	}
}

// ----------------------------------------------------------------------------
// Phase 2 Compute Culling (256-thread TG, Fresh Current-Frame Hi-Z -> 0 Pop-In)
// ----------------------------------------------------------------------------

kernel void cullPhase2(
	constant VisibilityFrameUniforms& u [[buffer( 0 )]], const device QueryInstance* instances [[buffer( 1 )]],
	const device QuerySetup* setups [[buffer( 2 )]], const device QueryObject* objects [[buffer( 3 )]],
	const device uint32_t* phase2Candidates [[buffer( 4 )]],
	device atomic_uint* currVisibleBits [[buffer( 5 )]], device VisibleInstance* visibleOut [[buffer( 6 )]],
	device DrawIndexedIndirectArgsAtomic* drawArgs [[buffer( 7 )]],
	device VisibilityStatsAtomic& stats [[buffer( 8 )]],
	constant VisibilityIcbArgs& icbArgs [[buffer( 9 ), function_constant( kEncodeICB )]],
	device VisibilityIcbRangeAtomic& icbRange [[buffer( 10 ), function_constant( kEncodeICB )]],
	texture2d<float, access::read> currHiZ [[texture( 0 ), function_constant( kEnableHiZ )]],
	uint32_t tid [[thread_position_in_grid]], uint32_t lid [[thread_index_in_threadgroup]],
	uint32_t laneId [[thread_index_in_simdgroup]], uint32_t simdGroupId [[simdgroup_index_in_threadgroup]] ) {
	threadgroup uint32_t tgSimdVisCount[8];
	threadgroup uint32_t tgSimdVisOff[8];
	threadgroup uint32_t tgSimdMinBucket[8];
	threadgroup uint32_t tgSimdMaxBucket[8];
	threadgroup uint32_t tgBases[3]; // [0]=visBase, [1]=icbBase, [2]=uniformBucket

	const uint32_t candCount =
		min( atomic_load_explicit( &stats.phase2CandidateCount, memory_order_relaxed ), u.instanceCount );
	const bool active = ( tid < candCount );

	bool emitVisible = false;
	uint32_t id = 0u;
	float4x4 camRelMat = float4x4( 1.0f );
	float lodFade = 0.0f;
	uint32_t setupIndex = 0u;
	uint32_t objectIndex = 0u;
	uint32_t drawArgsBucket = 0u;
	uint32_t setupIndexCount = 0u;
	uint32_t setupIndexOffset = 0u;
	int32_t setupBaseVertex = 0;

	if ( active ) {
		id = phase2Candidates[tid];
		if ( id < u.instanceCount ) {
			const device QueryInstance& instRef = instances[id];
			const uint32_t objIdx = instRef.objectIndex;
			const device QueryObject& objRef = objects[objIdx];
			const float3 camRelOrigin =
				computeCameraRelativeOrigin( instRef.worldCellM, instRef.localOffsetCm, u );
			camRelMat = objRef.localTransform;
			camRelMat[3].xyz += camRelOrigin;

			float3 aabbCenter;
			float3 aabbExtent;
			transformAABBToCameraRelative( camRelMat, instRef.localBoundsCenterRadius.xyz,
										   instRef.localBoundsExtent, aabbCenter, aabbExtent );

			const float distCm = length( aabbCenter ) * max( u.lodBias, 1e-4f );
			lodFade = evaluateLodFade( instRef.childLodDistCm, instRef.parentLodDistCm,
									   instRef.lodTransitionWidthCm, distCm );

			if ( lodFade > 0.0f ) {
				bool hiZPass = true;
				if ( kEnableHiZ ) {
					const ProjectedRect currRect = projectAABBToScreen( u.viewProj, aabbCenter, aabbExtent );
					hiZPass = testHiZRectVisible( currHiZ, currRect, u.hiZSize, u.hiZMipCount, u.hiZDepthBias );
				}
				if ( hiZPass ) {
					emitVisible = true;
					setupIndex = instRef.setupIndex;
					objectIndex = objIdx;
					const QuerySetup setup = setups[setupIndex];
					drawArgsBucket = setup.drawArgsIndex;
					setupIndexCount = setup.indexCount;
					setupIndexOffset = setup.indexOffset;
					setupBaseVertex = setup.baseVertex;
				}
			}
		}
	}

	// Update temporal persistent bitfield so newly recovered instances hit Phase 1 next frame!
	if ( emitVisible ) {
		const uint32_t wordIdx = id >> 5u;
		if ( wordIdx < u.visibleBitWordCount ) {
			atomic_fetch_or_explicit( &currVisibleBits[wordIdx], 1u << ( id & 31u ), memory_order_relaxed );
		}
	}

	const uint32_t laneMask = ( 1u << laneId ) - 1u;
	const uint32_t visMask = simdBallotMask( emitVisible );
	const uint32_t visSimdTotal = popcount( visMask );
	const uint32_t visLaneOff = popcount( visMask & laneMask );
	const uint32_t simdMinB = simd_min( emitVisible ? drawArgsBucket : 0xffffffffu );
	const uint32_t simdMaxB = simd_max( emitVisible ? drawArgsBucket : 0u );

	if ( laneId == 0u ) {
		tgSimdVisCount[simdGroupId] = visSimdTotal;
		tgSimdMinBucket[simdGroupId] = simdMinB;
		tgSimdMaxBucket[simdGroupId] = simdMaxB;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lid == 0u ) {
		uint32_t visPrefix = 0u;
		uint32_t visBatches = 0u;
		uint32_t tgMinB = 0xffffffffu;
		uint32_t tgMaxB = 0u;
		for ( uint32_t s = 0u; s < 8u; ++s ) {
			const uint32_t vc = tgSimdVisCount[s];
			tgSimdVisOff[s] = visPrefix;
			visPrefix += vc;
			if ( vc > 0u ) {
				++visBatches;
				tgMinB = min( tgMinB, tgSimdMinBucket[s] );
				tgMaxB = max( tgMaxB, tgSimdMaxBucket[s] );
			}
		}
		if ( visBatches > 0u ) {
			atomic_fetch_add_explicit( &stats.simdAtomicBatches, visBatches, memory_order_relaxed );
		}
		uint32_t vBase = 0u;
		uint32_t iBase = 0u;
		uint32_t uniformB = 0u;
		if ( visPrefix > 0u ) {
			vBase = atomic_fetch_add_explicit( &stats.phase2VisibleCount, visPrefix, memory_order_relaxed );
			if ( kEncodeICB ) {
				iBase = atomic_fetch_add_explicit( &icbRange.length, visPrefix, memory_order_relaxed );
				if ( iBase + visPrefix > icbArgs.maxCommands ) {
					atomic_fetch_min_explicit( &icbRange.length, icbArgs.maxCommands, memory_order_relaxed );
				}
				const uint32_t validVisCount =
					( vBase < u.maxVisibleInstances ) ? min( visPrefix, u.maxVisibleInstances - vBase ) : 0u;
				const uint32_t icbEnd = iBase + validVisCount;
				if ( validVisCount > 0u && icbEnd > icbArgs.maxCommands ) {
					const uint32_t tgOverflow = icbEnd - max( iBase, icbArgs.maxCommands );
					atomic_fetch_add_explicit( &stats.icbOverflowCount, tgOverflow, memory_order_relaxed );
				}
			}
			if ( tgMinB == tgMaxB ) {
				uniformB = 1u;
				if ( tgMinB < u.setupCount ) {
					atomic_fetch_add_explicit( &drawArgs[tgMinB].instanceCount, visPrefix,
											   memory_order_relaxed );
				}
			}
		}
		tgBases[0] = vBase;
		tgBases[1] = iBase;
		tgBases[2] = uniformB;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( tgBases[2] == 0u && visSimdTotal > 0u ) {
		if ( simdMinB == simdMaxB ) {
			if ( laneId == 0u && simdMinB < u.setupCount ) {
				atomic_fetch_add_explicit( &drawArgs[simdMinB].instanceCount, visSimdTotal,
										   memory_order_relaxed );
			}
		} else if ( emitVisible && drawArgsBucket < u.setupCount ) {
			atomic_fetch_add_explicit( &drawArgs[drawArgsBucket].instanceCount, 1u, memory_order_relaxed );
		}
	}

	if ( emitVisible ) {
		const uint32_t tgOff = tgSimdVisOff[simdGroupId] + visLaneOff;
		const uint32_t outSlot = tgBases[0] + tgOff;
		if ( outSlot < u.maxVisibleInstances ) {
			VisibleInstance vis;
			vis.cameraRelativeTransform = camRelMat;
			vis.lodFade = lodFade;
			vis.setupIndex = setupIndex;
			vis.objectIndex = objectIndex;
			vis.instanceIndex = id;
			visibleOut[outSlot] = vis;

			if ( kEncodeICB ) {
				const uint32_t icbIdx = tgBases[1] + tgOff;
				if ( icbIdx < icbArgs.maxCommands ) {
					render_command cmd( icbArgs.icb, icbIdx );
					cmd.draw_indexed_primitives( primitive_type::triangle, setupIndexCount,
												 icbArgs.indexBuffer + setupIndexOffset, 1u,
												 uint32_t( setupBaseVertex ), outSlot );
				}
			}
		}
	}
}

// ----------------------------------------------------------------------------
// Dynamic Articulated Actor Culling (Frustum + Sub-Pixel + Hi-Z + Ballot Compact)
// Closes CasterBounds's 0% animated actor culling gap.
// ----------------------------------------------------------------------------

kernel void cullDynamicActors(
	constant VisibilityFrameUniforms& u [[buffer( 0 )]], const device DynamicActorQuery* actors [[buffer( 1 )]],
	device uint8_t* visibleMask [[buffer( 2 )]], device uint32_t* visibleActorIndices [[buffer( 3 )]],
	device VisibilityStatsAtomic& stats [[buffer( 4 )]], constant uint32_t& actorCount [[buffer( 5 )]],
	texture2d<float, access::read> hiZ [[texture( 0 ), function_constant( kEnableHiZ )]],
	uint32_t tid [[thread_position_in_grid]], uint32_t laneId [[thread_index_in_simdgroup]] ) {
	const bool active = ( tid < actorCount );
	bool survived = false;
	uint32_t actorIdx = 0u;

	if ( active ) {
		const device DynamicActorQuery& actor = actors[tid];
		visibleMask[tid] = 0u;
		actorIdx = actor.actorIndex;

		if ( ( actor.filterMask & u.passFilterMask ) == u.passFilterMask ) {
			const int3 cellDeltaM = actor.worldCellM - u.cameraCellM;
			const float3 cellOrigin = float3( cellDeltaM ) * float( kVisCellCentimetres ) - u.cameraLocalCm;
			const float3 boxMin = cellOrigin + actor.localMinCm;
			const float3 boxMax = cellOrigin + actor.localMaxCm;
			const float3 center = 0.5f * ( boxMin + boxMax );
			const float3 extent = 0.5f * ( boxMax - boxMin );

			if ( testFrustumAABB( u.frustumPlanes, center, extent ) ) {
				const ProjectedRect rect = projectAABBToScreen( u.viewProj, center, extent );
				bool ok = true;
				if ( kEnableSubPixelCull && u.minSubPixelExtentPx > 0.0f ) {
					ok = testSubPixelRectVisible( rect, u.viewportSizePx, u.minSubPixelExtentPx );
				}
				if ( ok && kEnableHiZ ) {
					ok = testHiZRectVisible( hiZ, rect, u.hiZSize, u.hiZMipCount, u.hiZDepthBias );
				}
				if ( ok ) {
					visibleMask[tid] = 1u;
					survived = true;
				}
			}
		}
	}

	const uint32_t mask = simdBallotMask( survived );
	const uint32_t groupTotal = popcount( mask );
	const uint32_t laneOff = popcount( mask & ( ( 1u << laneId ) - 1u ) );
	uint32_t groupBase = 0u;
	if ( laneId == 0u && groupTotal > 0u ) {
		groupBase = atomic_fetch_add_explicit( &stats.dynamicVisibleCount, groupTotal, memory_order_relaxed );
	}
	groupBase = simd_broadcast_first( groupBase );
	if ( survived ) {
		const uint32_t slot = groupBase + laneOff;
		if ( slot < actorCount ) {
			visibleActorIndices[slot] = actorIdx;
		}
	}
}
