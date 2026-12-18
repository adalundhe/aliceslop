// 40-Core Metal Compute Shaders for engine::streaming::ViewDependentStreamer.
// Compiles cleanly with:
//   xcrun -sdk macosx metal -std=metal3.1 -fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror

#ifndef ORRA_VIEW_DEPENDENT_STREAMER_H_INCLUDED
#include "ViewDependentStreamer.h"
#endif

using namespace metal;
using namespace engine::streaming;

namespace vd_detail {

struct ViewDemandStatsAtomic {
	atomic_uint evaluatedPages;
	atomic_uint visibleFrustumPages;
	atomic_uint cutPrewarmPages;
	atomic_uint sweepPrefetchPages;
	atomic_uint rearSafetyShellPages;
	atomic_uint hiZAttenuatedPages;
	atomic_uint pinnedRootPages;
	atomic_uint nonZeroDemandPages;
};
static_assert( sizeof( ViewDemandStatsAtomic ) == sizeof( ViewDemandStats ),
			   "Atomic demand stats must match ViewDemandStats" );

inline uint32_t simdBallotMask( bool cond ) {
	return static_cast<uint32_t>( static_cast<simd_vote::vote_t>( simd_ballot( cond ) ) );
}

inline void simdAddBoolStat( device atomic_uint* counter, bool cond, uint32_t simdLane ) {
	const uint32_t mask = simdBallotMask( cond );
	if ( simdLane == 0u && mask != 0u ) {
		atomic_fetch_add_explicit( counter, popcount( mask ), memory_order_relaxed );
	}
}

inline bool testWorldFrustumSphere( thread const StreamingViewDesc& view, float3 center, float radius ) {
	for ( uint32_t p = 0u; p < 6u; ++p ) {
		const float4 pl = view.frustumPlanes[p];
		if ( dot( center, pl.xyz ) + pl.w + radius < -0.001f ) {
			return false;
		}
	}
	return true;
}

// Conservative Reversed-Z MIN Hi-Z occlusion check against tight world-space bounding AABB.
// Returns true if visible, false if provably occluded behind near occluders.
inline bool testHiZWorldSphereVisible( float4x4 viewProj, float3 center, float radius, float4 hiZParams,
									   texture2d<float, access::sample> hiZTex ) {
	const uint32_t mipCount = uint32_t( hiZParams.z );
	if ( mipCount == 0u || hiZParams.x < 1.0f || hiZParams.y < 1.0f ) {
		return true;
	}

	const float3 bMin = center - float3( radius );
	const float3 span = float3( 2.0f * radius );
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
		return true;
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
	const float2 rectPx = max( ( uvMax - uvMin ) * hiZParams.xy, float2( 1.0f ) );
	const float maxDim = max( rectPx.x, rectPx.y );
	const uint32_t mip = min( uint32_t( ceil( log2( maxDim ) ) ), mipCount - 1u );

	const uint32_t mipW = max( 1u, hiZTex.get_width( mip ) );
	const uint32_t mipH = max( 1u, hiZTex.get_height( mip ) );
	const uint2 pxMin = uint2( clamp( floor( uvMin * float2( mipW, mipH ) ), float2( 0.0f ),
									  float2( float( mipW - 1u ), float( mipH - 1u ) ) ) );
	const uint2 pxMax = uint2( clamp( floor( uvMax * float2( mipW, mipH ) ), float2( 0.0f ),
									  float2( float( mipW - 1u ), float( mipH - 1u ) ) ) );

	const float d00 = hiZTex.read( pxMin, mip ).x;
	const float d10 = hiZTex.read( uint2( pxMax.x, pxMin.y ), mip ).x;
	const float d01 = hiZTex.read( uint2( pxMin.x, pxMax.y ), mip ).x;
	const float d11 = hiZTex.read( pxMax, mip ).x;
	const float occMinDepth = min( min( d00, d10 ), min( d01, d11 ) );

	return ( boxMaxZ + hiZParams.w ) >= occMinDepth;
}

} // namespace vd_detail

// Clears double-buffered atomic page demand table (4 B/page) and telemetry stats.
kernel void resetViewPageDemandKernel( device uint32_t* pageDemand [[buffer( 0 )]],
									   device ViewDemandStats* stats [[buffer( 1 )]],
									   constant uint32_t& pageCount [[buffer( 2 )]],
									   uint32_t tid [[thread_position_in_grid]] ) {
	if ( tid < pageCount ) {
		pageDemand[tid] = 0u;
	}
	if ( tid == 0u ) {
		stats->evaluatedPages = 0u;
		stats->visibleFrustumPages = 0u;
		stats->cutPrewarmPages = 0u;
		stats->sweepPrefetchPages = 0u;
		stats->rearSafetyShellPages = 0u;
		stats->hiZAttenuatedPages = 0u;
		stats->pinnedRootPages = 0u;
		stats->nonZeroDemandPages = 0u;
	}
}

// Evaluates arbitrary pageCount pages against N active StreamingViewDesc views in parallel.
// Fuses into pageDemandOut via relaxed atomic_fetch_max without stalling GPU or overwriting higher demand.
kernel void evaluateViewDependentDemandKernel( constant ViewDependentUniforms& u [[buffer( 0 )]],
											   const device ViewPageDesc* pages [[buffer( 1 )]],
											   constant StreamingViewDesc* views [[buffer( 2 )]],
											   device atomic_uint* pageDemandOut [[buffer( 3 )]],
											   device vd_detail::ViewDemandStatsAtomic* stats [[buffer( 4 )]],
											   texture2d<float, access::sample> hiZTex [[texture( 0 )]],
											   uint32_t tid [[thread_position_in_grid]],
											   uint32_t simdLane [[thread_index_in_simdgroup]] ) {
	const bool active = ( tid < u.pageCount );
	const uint32_t viewCount = min( u.activeViewCount, kViewMaxActiveViews );

	uint32_t bestTier = kUrgencyBackground;
	uint32_t bestQuantErr = 0u;
	uint32_t viewMask = 0u;
	bool wasHiZAttenuated = false;
	bool isPinnedRoot = false;

	if ( active ) {
		const ViewPageDesc page = pages[tid];
		const float3 center = page.centerRadius.xyz;
		const float radius = max( page.centerRadius.w, 0.0f );
		isPinnedRoot = ( ( page.flags & kViewPagePinnedRoot ) != 0u );

		if ( isPinnedRoot ) {
			bestTier = kUrgencyRequiredCutFallback;
			bestQuantErr = kViewPriorityErrMask;
			viewMask = 1u;
		}

		for ( uint32_t v = 0u; v < viewCount; ++v ) {
			const StreamingViewDesc view = views[v];
			const float3 camPos = view.positionAndNearCm.xyz;
			const float nearCm = view.positionAndNearCm.w;
			const float3 fwd = view.forwardAndProjP11.xyz;
			const float projP11 = view.forwardAndProjP11.w;
			const float3 right = view.rightAndViewportH.xyz;
			const float viewportH = view.rightAndViewportH.w;
			const float3 up = view.upAndWeight.xyz;
			const float viewWeight = max( view.upAndWeight.w, 0.0f );
			if ( viewWeight <= 0.0f ) {
				continue;
			}
			const float3 linVel = view.linearVelAndCutLead.xyz;
			const float cutLeadSec = max( view.linearVelAndCutLead.w, 0.0f );
			const float3 angVel = view.angularVelAndAspect.xyz;
			const float aspect = view.angularVelAndAspect.w;
			const float errScale = max( view.errorScale, 0.0f );

			const float3 deltaNow = center - camPos;
			const float distNow = length( deltaNow );

			// Closest predicted eye point along linear trajectory segment [camPos, camPos + linVel * lead].
			float3 eyeOnPath = camPos;
			float distPred = distNow;
			const bool useVelLead =
				( ( view.viewFlags & kViewFlagEnableVelocityLead ) != 0u ) && ( u.linearLeadSec > 0.0f );
			if ( useVelLead ) {
				const float3 travel = linVel * u.linearLeadSec;
				const float travelLenSq = dot( travel, travel );
				if ( travelLenSq > 1e-4f ) {
					const float tProj = saturate( dot( deltaNow, travel ) / travelLenSq );
					eyeOnPath = camPos + travel * tProj;
					distPred = length( center - eyeOnPath );
				}
			}

			const float effDist = min( distNow, distPred );
			const float teleBoost = viewTelephotoBoostFactor(
				projP11, view.viewKind, view.viewFlags, u.telephotoErrorBoost, u.telephotoFocalThresholdP11 );
			const float rawErrPx =
				viewProjectErrorPx( page.geometricErrorCm, effDist, radius, nearCm, viewportH, projP11 ) *
				viewWeight * errScale * teleBoost;

			const bool inPrimaryFrustum = vd_detail::testWorldFrustumSphere( view, center, radius );
			const bool useAngSweep = ( ( view.viewFlags & kViewFlagEnableAngularSweep ) != 0u );

			bool inSweptFrustum = inPrimaryFrustum;
			if ( !inSweptFrustum ) {
				const float3 localNow =
					float3( dot( deltaNow, right ), dot( deltaNow, up ), dot( deltaNow, fwd ) );
				inSweptFrustum =
					viewTestSweptFrustumLocal( localNow, radius, projP11, aspect, nearCm, u.guardBandAngleRad,
											   angVel, u.angularLeadSec, useAngSweep );
				if ( !inSweptFrustum && useVelLead ) {
					const float3 deltaPath = center - eyeOnPath;
					const float3 localPath =
						float3( dot( deltaPath, right ), dot( deltaPath, up ), dot( deltaPath, fwd ) );
					inSweptFrustum =
						viewTestSweptFrustumLocal( localPath, radius, projP11, aspect, nearCm,
												   u.guardBandAngleRad, angVel, u.angularLeadSec, useAngSweep );
				}
			}

			const float surfaceDistCm = max( distNow - radius, 0.0f );
			const bool inRearShell = ( surfaceDistCm <= u.backShellRadiusCm );

			uint32_t tier = kUrgencyBackground;
			float effErrPx = rawErrPx;

			if ( view.viewKind == kViewKindCinematicCutPrewarm ) {
				if ( inPrimaryFrustum || inSweptFrustum ) {
					tier = kUrgencyCutPrewarm;
					const float leadBoost = 1.0f + saturate( 1.0f - cutLeadSec * 0.5f );
					effErrPx = rawErrPx * leadBoost;
				} else if ( inRearShell ) {
					tier = kUrgencyRearSafetyShell;
					effErrPx = rawErrPx * 0.5f;
				} else {
					effErrPx = 0.0f;
				}
			} else if ( inPrimaryFrustum ) {
				bool hiZVisible = true;
				if ( ( view.viewFlags & kViewFlagUseHiZ ) != 0u && view.hiZParams.z >= 1.0f ) {
					hiZVisible = vd_detail::testHiZWorldSphereVisible( view.viewProj, center, radius,
																	   view.hiZParams, hiZTex );
				}
				if ( hiZVisible ) {
					tier = kUrgencyVisibleInFrustum;
				} else {
					wasHiZAttenuated = true;
					tier = inRearShell ? kUrgencyRearSafetyShell : kUrgencyBackground;
					effErrPx = rawErrPx * u.occludedPriorityScale;
				}
			} else if ( inSweptFrustum ) {
				tier = kUrgencyAngularSweepOrVelPrefetch;
			} else if ( inRearShell ) {
				tier = kUrgencyRearSafetyShell;
				const float shellFactor =
					1.0f - saturate( surfaceDistCm / max( u.backShellRadiusCm, 1.0f ) ) * 0.5f;
				effErrPx = max( rawErrPx * shellFactor, u.loadPriorityThreshold * 1.1f );
			} else {
				// Mid/far behind-camera or peripheral off-frustum: aggressively downgrade to background.
				tier = kUrgencyBackground;
				effErrPx = ( ( page.flags & kViewPageVistaImpostor ) != 0u ) ? ( rawErrPx * 0.25f ) : 0.0f;
			}

			const uint32_t qErr = viewQuantizeErrorPx( effErrPx );
			if ( tier >= kUrgencyRearSafetyShell || qErr > 0u ) {
				viewMask |= ( 1u << v );
			}
			if ( tier > bestTier || ( tier == bestTier && qErr > bestQuantErr ) ) {
				bestTier = tier;
				bestQuantErr = qErr;
			}
		}

		const uint32_t packed = viewPackPriorityWordQuantized( bestTier, bestQuantErr, viewMask );
		if ( packed != 0u ) {
			atomic_fetch_max_explicit( &pageDemandOut[tid], packed, memory_order_relaxed );
		}
	}

	const bool nonZero = active && ( bestTier > kUrgencyBackground || bestQuantErr > 0u );
	vd_detail::simdAddBoolStat( &stats->evaluatedPages, active, simdLane );
	vd_detail::simdAddBoolStat( &stats->visibleFrustumPages, active && bestTier == kUrgencyVisibleInFrustum,
								simdLane );
	vd_detail::simdAddBoolStat( &stats->cutPrewarmPages, active && bestTier == kUrgencyCutPrewarm, simdLane );
	vd_detail::simdAddBoolStat( &stats->sweepPrefetchPages,
								active && bestTier == kUrgencyAngularSweepOrVelPrefetch, simdLane );
	vd_detail::simdAddBoolStat( &stats->rearSafetyShellPages, active && bestTier == kUrgencyRearSafetyShell,
								simdLane );
	vd_detail::simdAddBoolStat( &stats->hiZAttenuatedPages, active && wasHiZAttenuated, simdLane );
	vd_detail::simdAddBoolStat( &stats->pinnedRootPages, active && isPinnedRoot, simdLane );
	vd_detail::simdAddBoolStat( &stats->nonZeroDemandPages, nonZero, simdLane );
}
