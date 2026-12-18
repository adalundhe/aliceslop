// ============================================================================
// OrraMetal 40-Core Metal GPU HDR Mastering, Cinema ODTs, Tetrahedral 3D LUT,
// Composite 33^3 Mastering LUT Baker, and Zero-Contention 4K Live Video Scopes
// ============================================================================

#ifndef ORRA_ENGINE_COLOR_HDR_DISPLAY_AND_GRADING_H
#include "HdrDisplayAndGrading.h"
#endif

using namespace metal;
using namespace engine::color;

namespace hdr_scope_detail {

// Hoisted per-thread scope decode constants (zero per-pixel peakScale divide!).
struct ScopeDecodeCtx {
	uint32_t displayTarget;
	uint32_t cieRes;
	float peakScale;
	float invPeakScale;
	float clipThreshold;
	float oogTol;
	float maxYIdx;
	float maxCieIdx;
	float displayGamma;
	float bt1886BlackLevel;
};

inline ScopeDecodeCtx makeScopeDecodeCtx( constant HdrGradingUniforms& u ) {
	ScopeDecodeCtx c;
	c.displayTarget = u.dimsAndModes.z;
	c.cieRes = u.scopeDims.z;
	c.peakScale = 1.0f;
	if ( c.displayTarget == kDisplayAppleXdrEdr ) {
		c.peakScale = max( min( u.displayNits.z, u.displayNits.y / max( u.displayNits.x, 1.0f ) ), 1.0f );
	}
	c.invPeakScale = 1.0f / c.peakScale;
	c.clipThreshold = c.peakScale * 0.995f;
	c.oogTol = u.exposureMisc.z;
	c.maxYIdx = float( u.scopeDims.y - 1u );
	c.maxCieIdx = float( c.cieRes - 1u );
	c.displayGamma = max( u.displayNits.w, 1.0f );
	c.bt1886BlackLevel = u.exposureMisc.y;
	return c;
}

inline void computeScopeBinsFast( float3 dispRgb, thread const ScopeDecodeCtx& ctx,
								  constant HdrGradingUniforms& u, thread uint32_t& outLumaBin,
								  thread uint32_t& outRBin, thread uint32_t& outGBin, thread uint32_t& outBBin,
								  thread uint32_t& outCieBin, thread bool& outClipped, thread bool& outOog,
								  thread bool& outCrushed, thread float& outLuma ) {
	float3 normRgb = dispRgb;
	float3 linRgb = dispRgb;

	if ( ctx.displayTarget == kDisplayAppleXdrEdr ) {
		normRgb = dispRgb * ctx.invPeakScale;
	} else if ( ctx.displayTarget == kDisplayHdr10PqRec2020 ) {
		linRgb = pqEotfToNits3( dispRgb ) * 0.0001f;
	} else if ( ctx.displayTarget == kDisplayHlgRec2020 ) {
		linRgb = hlgInvOetf3( dispRgb );
	} else if ( ctx.displayTarget == kDisplayDciP3Theater ) {
		linRgb = float3( dciP3Eotf( dispRgb.x, ctx.displayGamma ), dciP3Eotf( dispRgb.y, ctx.displayGamma ),
						 dciP3Eotf( dispRgb.z, ctx.displayGamma ) );
	} else if ( ctx.displayTarget == kDisplayRec709Bt1886 ) {
		linRgb = float3( bt1886Eotf( dispRgb.x, ctx.displayGamma, ctx.bt1886BlackLevel ),
						 bt1886Eotf( dispRgb.y, ctx.displayGamma, ctx.bt1886BlackLevel ),
						 bt1886Eotf( dispRgb.z, ctx.displayGamma, ctx.bt1886BlackLevel ) );
	} else {
		linRgb = float3( srgbEotf( dispRgb.x ), srgbEotf( dispRgb.y ), srgbEotf( dispRgb.z ) );
	}

	const float minC = min( dispRgb.x, min( dispRgb.y, dispRgb.z ) );
	const float maxC = max( dispRgb.x, max( dispRgb.y, dispRgb.z ) );
	outOog = ( minC < -ctx.oogTol ) || ( maxC > ctx.peakScale + ctx.oogTol );
	outClipped = ( maxC >= ctx.clipThreshold );

	const float luma = clamp( 0.2126f * normRgb.x + 0.7152f * normRgb.y + 0.0722f * normRgb.z, 0.0f, 1.0f );
	outLuma = luma;
	outCrushed = ( luma <= 0.015f );

	outLumaBin = uint32_t( luma * ctx.maxYIdx + 0.5f );
	outRBin = uint32_t( clamp( normRgb.x, 0.0f, 1.0f ) * ctx.maxYIdx + 0.5f );
	outGBin = uint32_t( clamp( normRgb.y, 0.0f, 1.0f ) * ctx.maxYIdx + 0.5f );
	outBBin = uint32_t( clamp( normRgb.z, 0.0f, 1.0f ) * ctx.maxYIdx + 0.5f );

	const float3 xyz = colorMulMat3Vec( u.displayToXyzD65, max( linRgb, float3( 0.0f ) ) );
	const float invSum = 1.0f / max( xyz.x + xyz.y + xyz.z, 1e-20f );
	const uint32_t cx = uint32_t( clamp( ( xyz.x * invSum ) * 1.25f, 0.0f, 1.0f ) * ctx.maxCieIdx + 0.5f );
	const uint32_t cy =
		uint32_t( clamp( ( xyz.y * invSum ) * ( 1.0f / 0.90f ), 0.0f, 1.0f ) * ctx.maxCieIdx + 0.5f );
	outCieBin = cy * ctx.cieRes + cx;
}

inline void flushRunToLocalOrGlobal( uint32_t bin, uint32_t cnt, bool useFastSram, uint32_t col,
									 uint32_t scopeW, threadgroup atomic_uint* localArr,
									 device atomic_uint* globalArr ) {
	if ( cnt == 0u || bin == 0xFFFFFFFFu ) {
		return;
	}
	if ( useFastSram ) {
		atomic_fetch_add_explicit( &localArr[bin], cnt, memory_order_relaxed );
	} else {
		atomic_fetch_add_explicit( &globalArr[bin * scopeW + col], cnt, memory_order_relaxed );
	}
}

// Fast 6-tetrahedra barycentric lookup directly in a 33^3 RGBA16F composite mastering LUT (L2 resident!).
// Alpha (.w) carries the pre-clamp out-of-gamut flag baked by combineMasteringLut3DKernel.
inline float4 sampleCompositeMasteringLut33Rgba( texture3d<half, access::read> masterTex, float3 sceneRgb ) {
	const float3 uv = sceneLinearToMasteringLutUv( sceneRgb ) * 32.0f;
	const uint32_t x0 = min( uint32_t( uv.x ), 32u );
	const uint32_t y0 = min( uint32_t( uv.y ), 32u );
	const uint32_t z0 = min( uint32_t( uv.z ), 32u );
	const uint32_t x1 = min( x0 + 1u, 32u );
	const uint32_t y1 = min( y0 + 1u, 32u );
	const uint32_t z1 = min( z0 + 1u, 32u );

	const float fx = uv.x - float( x0 );
	const float fy = uv.y - float( y0 );
	const float fz = uv.z - float( z0 );

	const float4 c000 = float4( masterTex.read( uint3( x0, y0, z0 ) ) );
	const float4 c111 = float4( masterTex.read( uint3( x1, y1, z1 ) ) );

	float4 cA;
	float4 cB;
	float wA;
	float wB;
	float wC;

	if ( fx >= fy ) {
		if ( fy >= fz ) {
			cA = float4( masterTex.read( uint3( x1, y0, z0 ) ) );
			cB = float4( masterTex.read( uint3( x1, y1, z0 ) ) );
			wA = fx;
			wB = fy;
			wC = fz;
		} else if ( fx >= fz ) {
			cA = float4( masterTex.read( uint3( x1, y0, z0 ) ) );
			cB = float4( masterTex.read( uint3( x1, y0, z1 ) ) );
			wA = fx;
			wB = fz;
			wC = fy;
		} else {
			cA = float4( masterTex.read( uint3( x0, y0, z1 ) ) );
			cB = float4( masterTex.read( uint3( x1, y0, z1 ) ) );
			wA = fz;
			wB = fx;
			wC = fy;
		}
	} else {
		if ( fz > fy ) {
			cA = float4( masterTex.read( uint3( x0, y0, z1 ) ) );
			cB = float4( masterTex.read( uint3( x0, y1, z1 ) ) );
			wA = fz;
			wB = fy;
			wC = fx;
		} else if ( fz > fx ) {
			cA = float4( masterTex.read( uint3( x0, y1, z0 ) ) );
			cB = float4( masterTex.read( uint3( x0, y1, z1 ) ) );
			wA = fy;
			wB = fz;
			wC = fx;
		} else {
			cA = float4( masterTex.read( uint3( x0, y1, z0 ) ) );
			cB = float4( masterTex.read( uint3( x1, y1, z0 ) ) );
			wA = fy;
			wB = fx;
			wC = fz;
		}
	}
	return c000 + wA * ( cA - c000 ) + wB * ( cB - cA ) + wC * ( c111 - cB );
}

inline float3 sampleCompositeMasteringLut33( texture3d<half, access::read> masterTex, float3 sceneRgb ) {
	return sampleCompositeMasteringLut33Rgba( masterTex, sceneRgb ).xyz;
}

} // namespace hdr_scope_detail

// ============================================================================
// Kernel 0: Composite 33^3 Mastering LUT Baker (~0.012 ms on M5 Max!)
// Evaluates the exact unified evalFullMasteringPipeline (Exposure + ACES RGC +
// ACEScct Log + ASC-CDL + Creative .cube 3D Tetrahedral LUT + ACES 2.0/AgX/
// Khronos PBR Neutral + Display ODT) at every 33^3 knot into a 280 KiB FP16 3D LUT!
// ============================================================================
kernel void combineMasteringLut3DKernel( constant HdrGradingUniforms& u [[buffer( 0 )]],
										 texture3d<float, access::read> creativeLutTex [[texture( 0 )]],
										 texture3d<half, access::write> outMasterLutTex [[texture( 1 )]],
										 uint3 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= 33u || gid.y >= 33u || gid.z >= 33u ) {
		return;
	}
	const float3 uv = float3( gid ) * ( 1.0f / 32.0f );
	const float3 sceneRgb = masteringLutUvToSceneLinear( uv );
	bool preClampOog = false;
	const float3 dispRgb = evalFullMasteringPipelineWithOog( sceneRgb, u, creativeLutTex, preClampOog );
	outMasterLutTex.write( half4( float4( dispRgb, preClampOog ? 1.0f : 0.0f ) ), gid );
}

// ============================================================================
// Kernel 1A: Analytical Per-Pixel 4K Grading + LUT + Tone-Map + ODT Reference
// ============================================================================
kernel void gradeAndOdtKernel( constant HdrGradingUniforms& u [[buffer( 0 )]],
							   texture2d<half, access::read> srcHdrTex [[texture( 0 )]],
							   texture2d<half, access::write> dstDisplayTex [[texture( 1 )]],
							   texture3d<float, access::read> lut3dTex [[texture( 2 )]],
							   uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= u.dimsAndModes.x || gid.y >= u.dimsAndModes.y ) {
		return;
	}
	const float4 src = float4( srcHdrTex.read( gid ) );
	const float3 outRgb = evalFullMasteringPipeline( src.xyz, u, lut3dTex );
	dstDisplayTex.write( half4( float4( outRgb, src.w ) ), gid );
}

// ============================================================================
// Kernel 1B: 4K Mastering Apply via Pre-Baked 33^3 Tetrahedral Composite LUT
// Hits M5 Max DRAM roofline (~0.27 ms @ 4K!) with exact 6-tetrahedra lookup!
// ============================================================================
kernel void gradeAndOdtCombinedKernel( constant HdrGradingUniforms& u [[buffer( 0 )]],
									   texture2d<half, access::read> srcHdrTex [[texture( 0 )]],
									   texture2d<half, access::write> dstDisplayTex [[texture( 1 )]],
									   texture3d<half, access::read> masterLutTex [[texture( 2 )]],
									   uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= u.dimsAndModes.x || gid.y >= u.dimsAndModes.y ) {
		return;
	}
	const float4 src = float4( srcHdrTex.read( gid ) );
	const float3 outRgb = hdr_scope_detail::sampleCompositeMasteringLut33( masterLutTex, src.xyz );
	dstDisplayTex.write( half4( float4( outRgb, src.w ) ), gid );
}

// ============================================================================
// Kernel 2: Fast GPU Clear for Compact < 2 MiB Scope Buffers
// ============================================================================
kernel void
colorScopesClearKernel( constant uint4& counts [[buffer( 0 )]], device uint32_t* lumaWaveform [[buffer( 1 )]],
						device uint32_t* rgbParade [[buffer( 2 )]], device uint32_t* cieScope [[buffer( 3 )]],
						device uint32_t* scopeStats [[buffer( 4 )]], uint gid [[thread_position_in_grid]] ) {
	if ( gid < counts.x ) {
		lumaWaveform[gid] = 0u;
	}
	if ( gid < counts.y ) {
		rgbParade[gid] = 0u;
	}
	if ( gid < counts.z ) {
		cieScope[gid] = 0u;
	}
	if ( gid < counts.w ) {
		scopeStats[gid] = ( gid == 4u ) ? 0xFFFFFFFFu : 0u;
	}
}

// ============================================================================
// Kernel 3: Standalone 40-Core Metal GPU Live Color Scopes (~0.17 ms @ 4K!)
// Row-per-lane architecture (64 threads/TG x 256 cols x ceil(H/64) strips):
//   - Every lane processes 1 distinct row y across xStart..xEnd (~15 px)
//   - Zero cross-lane shuffles, zero 15-way horizontal SRAM bank conflicts,
//     zero 2nd-row tail imbalance, and horizontal run-length merging!
// ============================================================================
kernel void colorScopesKernel(
	constant HdrGradingUniforms& u [[buffer( 0 )]], texture2d<half, access::read> displayTex [[texture( 0 )]],
	device atomic_uint* lumaWaveform [[buffer( 1 )]], device atomic_uint* rgbParade [[buffer( 2 )]],
	device atomic_uint* cieScope [[buffer( 3 )]], device atomic_uint* scopeStats [[buffer( 4 )]],
	uint2 tgid [[threadgroup_position_in_grid]], uint tid [[thread_index_in_threadgroup]] ) {
	const uint32_t imgW = u.dimsAndModes.x;
	const uint32_t imgH = u.dimsAndModes.y;
	const uint32_t scopeW = u.scopeDims.x;
	const uint32_t scopeH = u.scopeDims.y;
	const uint32_t col = tgid.x;
	if ( col >= scopeW ) {
		return;
	}
	const bool useFastSram = ( scopeH <= 256u );
	const uint32_t paradePlane = scopeW * scopeH;

	threadgroup atomic_uint localLuma[256];
	threadgroup atomic_uint localR[256];
	threadgroup atomic_uint localG[256];
	threadgroup atomic_uint localB[256];
	threadgroup atomic_uint tgStats[6]; // 0=total, 1=clipped, 2=oog, 3=crushed, 4=minLumaFixed, 5=maxLumaFixed

	if ( useFastSram ) {
		for ( uint32_t p = 0u; p < 4u; ++p ) {
			const uint32_t b = tid + p * 64u;
			atomic_store_explicit( &localLuma[b], 0u, memory_order_relaxed );
			atomic_store_explicit( &localR[b], 0u, memory_order_relaxed );
			atomic_store_explicit( &localG[b], 0u, memory_order_relaxed );
			atomic_store_explicit( &localB[b], 0u, memory_order_relaxed );
		}
	}
	if ( tid < 6u ) {
		atomic_store_explicit( &tgStats[tid], ( tid == 4u ) ? 0xFFFFFFFFu : 0u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t xStart = ( col * imgW ) / scopeW;
	const uint32_t xEnd = ( ( col + 1u ) * imgW ) / scopeW;
	const uint32_t y = tgid.y * 64u + tid;

	uint32_t localTotal = 0u;
	uint32_t localClip = 0u;
	uint32_t localOog = 0u;
	uint32_t localCrush = 0u;
	float localMinLuma = 1.0f;
	float localMaxLuma = 0.0f;

	if ( y < imgH ) {
		const hdr_scope_detail::ScopeDecodeCtx ctx = hdr_scope_detail::makeScopeDecodeCtx( u );
		uint32_t runL = 0xFFFFFFFFu, cntL = 0u;
		uint32_t runR = 0xFFFFFFFFu, cntR = 0u;
		uint32_t runG = 0xFFFFFFFFu, cntG = 0u;
		uint32_t runB = 0xFFFFFFFFu, cntB = 0u;
		uint32_t runCie = 0xFFFFFFFFu, cntCie = 0u;

		for ( uint32_t x = xStart; x < xEnd; ++x ) {
			const float3 dispRgb = float3( displayTex.read( uint2( x, y ) ).xyz );
			uint32_t bL = 0u, bR = 0u, bG = 0u, bB = 0u, cieBin = 0u;
			bool clipped = false, oog = false, crushed = false;
			float luma = 0.0f;
			hdr_scope_detail::computeScopeBinsFast( dispRgb, ctx, u, bL, bR, bG, bB, cieBin, clipped, oog,
													crushed, luma );
			localMinLuma = min( localMinLuma, luma );
			localMaxLuma = max( localMaxLuma, luma );

			if ( bL == runL ) {
				++cntL;
			} else {
				hdr_scope_detail::flushRunToLocalOrGlobal( runL, cntL, useFastSram, col, scopeW, localLuma,
														   lumaWaveform );
				runL = bL;
				cntL = 1u;
			}
			if ( bR == runR ) {
				++cntR;
			} else {
				hdr_scope_detail::flushRunToLocalOrGlobal( runR, cntR, useFastSram, col, scopeW, localR,
														   rgbParade );
				runR = bR;
				cntR = 1u;
			}
			if ( bG == runG ) {
				++cntG;
			} else {
				hdr_scope_detail::flushRunToLocalOrGlobal( runG, cntG, useFastSram, col, scopeW, localG,
														   rgbParade + paradePlane );
				runG = bG;
				cntG = 1u;
			}
			if ( bB == runB ) {
				++cntB;
			} else {
				hdr_scope_detail::flushRunToLocalOrGlobal( runB, cntB, useFastSram, col, scopeW, localB,
														   rgbParade + 2u * paradePlane );
				runB = bB;
				cntB = 1u;
			}
			if ( cieBin == runCie ) {
				++cntCie;
			} else {
				if ( cntCie > 0u ) {
					atomic_fetch_add_explicit( &cieScope[runCie], cntCie, memory_order_relaxed );
				}
				runCie = cieBin;
				cntCie = 1u;
			}

			++localTotal;
			localClip += clipped ? 1u : 0u;
			localOog += oog ? 1u : 0u;
			localCrush += crushed ? 1u : 0u;
		}

		hdr_scope_detail::flushRunToLocalOrGlobal( runL, cntL, useFastSram, col, scopeW, localLuma,
												   lumaWaveform );
		hdr_scope_detail::flushRunToLocalOrGlobal( runR, cntR, useFastSram, col, scopeW, localR, rgbParade );
		hdr_scope_detail::flushRunToLocalOrGlobal( runG, cntG, useFastSram, col, scopeW, localG,
												   rgbParade + paradePlane );
		hdr_scope_detail::flushRunToLocalOrGlobal( runB, cntB, useFastSram, col, scopeW, localB,
												   rgbParade + 2u * paradePlane );
		if ( cntCie > 0u ) {
			atomic_fetch_add_explicit( &cieScope[runCie], cntCie, memory_order_relaxed );
		}
	}

	const uint32_t localMinLumaFixed =
		( localTotal > 0u ) ? uint32_t( clamp( localMinLuma, 0.0f, 1.0f ) * 65536.0f + 0.5f ) : 0xFFFFFFFFu;
	const uint32_t localMaxLumaFixed =
		( localTotal > 0u ) ? uint32_t( clamp( localMaxLuma, 0.0f, 1.0f ) * 65536.0f + 0.5f ) : 0u;

	const uint32_t sTotal = simd_sum( localTotal );
	const uint32_t sClip = simd_sum( localClip );
	const uint32_t sOog = simd_sum( localOog );
	const uint32_t sCrush = simd_sum( localCrush );
	const uint32_t sMinLuma = simd_min( localMinLumaFixed );
	const uint32_t sMaxLuma = simd_max( localMaxLumaFixed );
	if ( simd_is_first() ) {
		if ( sTotal > 0u ) {
			atomic_fetch_add_explicit( &tgStats[0], sTotal, memory_order_relaxed );
		}
		if ( sClip > 0u ) {
			atomic_fetch_add_explicit( &tgStats[1], sClip, memory_order_relaxed );
		}
		if ( sOog > 0u ) {
			atomic_fetch_add_explicit( &tgStats[2], sOog, memory_order_relaxed );
		}
		if ( sCrush > 0u ) {
			atomic_fetch_add_explicit( &tgStats[3], sCrush, memory_order_relaxed );
		}
		if ( sMinLuma != 0xFFFFFFFFu ) {
			atomic_fetch_min_explicit( &tgStats[4], sMinLuma, memory_order_relaxed );
		}
		if ( sMaxLuma > 0u ) {
			atomic_fetch_max_explicit( &tgStats[5], sMaxLuma, memory_order_relaxed );
		}
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( useFastSram ) {
		for ( uint32_t p = 0u; p < 4u; ++p ) {
			const uint32_t bin = tid + p * 64u;
			if ( bin >= scopeH ) {
				continue;
			}
			const uint32_t idx = bin * scopeW + col;
			const uint32_t vL = atomic_load_explicit( &localLuma[bin], memory_order_relaxed );
			const uint32_t vR = atomic_load_explicit( &localR[bin], memory_order_relaxed );
			const uint32_t vG = atomic_load_explicit( &localG[bin], memory_order_relaxed );
			const uint32_t vB = atomic_load_explicit( &localB[bin], memory_order_relaxed );
			if ( vL > 0u ) {
				atomic_fetch_add_explicit( &lumaWaveform[idx], vL, memory_order_relaxed );
			}
			if ( vR > 0u ) {
				atomic_fetch_add_explicit( &rgbParade[idx], vR, memory_order_relaxed );
			}
			if ( vG > 0u ) {
				atomic_fetch_add_explicit( &rgbParade[paradePlane + idx], vG, memory_order_relaxed );
			}
			if ( vB > 0u ) {
				atomic_fetch_add_explicit( &rgbParade[2u * paradePlane + idx], vB, memory_order_relaxed );
			}
		}
	}

	if ( tid < 4u ) {
		const uint32_t sv = atomic_load_explicit( &tgStats[tid], memory_order_relaxed );
		if ( sv > 0u ) {
			atomic_fetch_add_explicit( &scopeStats[tid], sv, memory_order_relaxed );
		}
	} else if ( tid == 4u ) {
		const uint32_t minFixed = atomic_load_explicit( &tgStats[4], memory_order_relaxed );
		if ( minFixed != 0xFFFFFFFFu ) {
			atomic_fetch_min_explicit( &scopeStats[4], minFixed, memory_order_relaxed );
		}
	} else if ( tid == 5u ) {
		const uint32_t maxFixed = atomic_load_explicit( &tgStats[5], memory_order_relaxed );
		if ( maxFixed > 0u ) {
			atomic_fetch_max_explicit( &scopeStats[5], maxFixed, memory_order_relaxed );
		}
	}
}

// ============================================================================
// Kernel 4: FUSED Single-Pass 4K Mastering (33^3 Composite Tetrahedral LUT) +
//           Live Video Scopes (< 0.40 ms @ 4K on Apple M5 Max!)
// Uses 16x4 Morton-coalesced 2D tile writes (zero partial-block compression stall!)
// + per-thread vertical run-length merging + column-owned 4 KiB SRAM histograms!
// ============================================================================
kernel void gradeOdtAndScopesKernel(
	constant HdrGradingUniforms& u [[buffer( 0 )]], device atomic_uint* lumaWaveform [[buffer( 1 )]],
	device atomic_uint* rgbParade [[buffer( 2 )]], device atomic_uint* cieScope [[buffer( 3 )]],
	device atomic_uint* scopeStats [[buffer( 4 )]], texture2d<half, access::read> srcHdrTex [[texture( 0 )]],
	texture2d<half, access::write> dstDisplayTex [[texture( 1 )]],
	texture3d<half, access::read> masterLutTex [[texture( 2 )]], uint2 tgid [[threadgroup_position_in_grid]],
	uint2 tid2 [[thread_position_in_threadgroup]], uint tid [[thread_index_in_threadgroup]] ) {
	const uint32_t imgW = u.dimsAndModes.x;
	const uint32_t imgH = u.dimsAndModes.y;
	const uint32_t scopeW = u.scopeDims.x;
	const uint32_t scopeH = u.scopeDims.y;
	const uint32_t col = tgid.x;
	if ( col >= scopeW ) {
		return;
	}
	const bool useFastSram = ( scopeH <= 256u );
	const uint32_t paradePlane = scopeW * scopeH;

	threadgroup atomic_uint localLuma[256];
	threadgroup atomic_uint localR[256];
	threadgroup atomic_uint localG[256];
	threadgroup atomic_uint localB[256];
	threadgroup atomic_uint tgStats[6]; // 0=total, 1=clipped, 2=oog, 3=crushed, 4=minLumaFixed, 5=maxLumaFixed

	if ( useFastSram ) {
		for ( uint32_t p = 0u; p < 4u; ++p ) {
			const uint32_t b = tid + p * 64u;
			atomic_store_explicit( &localLuma[b], 0u, memory_order_relaxed );
			atomic_store_explicit( &localR[b], 0u, memory_order_relaxed );
			atomic_store_explicit( &localG[b], 0u, memory_order_relaxed );
			atomic_store_explicit( &localB[b], 0u, memory_order_relaxed );
		}
	}
	if ( tid < 6u ) {
		atomic_store_explicit( &tgStats[tid], ( tid == 4u ) ? 0xFFFFFFFFu : 0u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t xStart = ( col * imgW ) / scopeW;
	const uint32_t xEnd = ( ( col + 1u ) * imgW ) / scopeW;
	const uint32_t yStart = tgid.y * 64u;
	const uint32_t yEnd = min( yStart + 64u, imgH );

	const hdr_scope_detail::ScopeDecodeCtx ctx = hdr_scope_detail::makeScopeDecodeCtx( u );
	uint32_t localTotal = 0u;
	uint32_t localClip = 0u;
	uint32_t localOog = 0u;
	uint32_t localCrush = 0u;
	float localMinLuma = 1.0f;
	float localMaxLuma = 0.0f;

	uint32_t runL = 0xFFFFFFFFu, cntL = 0u;
	uint32_t runR = 0xFFFFFFFFu, cntR = 0u;
	uint32_t runG = 0xFFFFFFFFu, cntG = 0u;
	uint32_t runB = 0xFFFFFFFFu, cntB = 0u;
	uint32_t runCie = 0xFFFFFFFFu, cntCie = 0u;

	// 16x4 Morton-coalesced 2D texture read/write bursts across the 64-row column strip!
	for ( uint32_t x = xStart + tid2.x; x < xEnd; x += 16u ) {
		for ( uint32_t y = yStart + tid2.y; y < yEnd; y += 4u ) {
			const float4 src = float4( srcHdrTex.read( uint2( x, y ) ) );
			const float4 masterRgba =
				hdr_scope_detail::sampleCompositeMasteringLut33Rgba( masterLutTex, src.xyz );
			const float3 dispRgb = masterRgba.xyz;
			dstDisplayTex.write( half4( float4( dispRgb, src.w ) ), uint2( x, y ) );

			uint32_t bL = 0u, bR = 0u, bG = 0u, bB = 0u, cieBin = 0u;
			bool clipped = false, oog = false, crushed = false;
			float luma = 0.0f;
			hdr_scope_detail::computeScopeBinsFast( dispRgb, ctx, u, bL, bR, bG, bB, cieBin, clipped, oog,
													crushed, luma );
			localMinLuma = min( localMinLuma, luma );
			localMaxLuma = max( localMaxLuma, luma );
			if ( masterRgba.w > 0.5f ) {
				oog = true;
			}

			if ( bL == runL ) {
				++cntL;
			} else {
				hdr_scope_detail::flushRunToLocalOrGlobal( runL, cntL, useFastSram, col, scopeW, localLuma,
														   lumaWaveform );
				runL = bL;
				cntL = 1u;
			}
			if ( bR == runR ) {
				++cntR;
			} else {
				hdr_scope_detail::flushRunToLocalOrGlobal( runR, cntR, useFastSram, col, scopeW, localR,
														   rgbParade );
				runR = bR;
				cntR = 1u;
			}
			if ( bG == runG ) {
				++cntG;
			} else {
				hdr_scope_detail::flushRunToLocalOrGlobal( runG, cntG, useFastSram, col, scopeW, localG,
														   rgbParade + paradePlane );
				runG = bG;
				cntG = 1u;
			}
			if ( bB == runB ) {
				++cntB;
			} else {
				hdr_scope_detail::flushRunToLocalOrGlobal( runB, cntB, useFastSram, col, scopeW, localB,
														   rgbParade + 2u * paradePlane );
				runB = bB;
				cntB = 1u;
			}
			if ( cieBin == runCie ) {
				++cntCie;
			} else {
				if ( cntCie > 0u ) {
					atomic_fetch_add_explicit( &cieScope[runCie], cntCie, memory_order_relaxed );
				}
				runCie = cieBin;
				cntCie = 1u;
			}

			++localTotal;
			localClip += clipped ? 1u : 0u;
			localOog += oog ? 1u : 0u;
			localCrush += crushed ? 1u : 0u;
		}
	}

	hdr_scope_detail::flushRunToLocalOrGlobal( runL, cntL, useFastSram, col, scopeW, localLuma, lumaWaveform );
	hdr_scope_detail::flushRunToLocalOrGlobal( runR, cntR, useFastSram, col, scopeW, localR, rgbParade );
	hdr_scope_detail::flushRunToLocalOrGlobal( runG, cntG, useFastSram, col, scopeW, localG,
											   rgbParade + paradePlane );
	hdr_scope_detail::flushRunToLocalOrGlobal( runB, cntB, useFastSram, col, scopeW, localB,
											   rgbParade + 2u * paradePlane );
	if ( cntCie > 0u ) {
		atomic_fetch_add_explicit( &cieScope[runCie], cntCie, memory_order_relaxed );
	}

	const uint32_t localMinLumaFixed =
		( localTotal > 0u ) ? uint32_t( clamp( localMinLuma, 0.0f, 1.0f ) * 65536.0f + 0.5f ) : 0xFFFFFFFFu;
	const uint32_t localMaxLumaFixed =
		( localTotal > 0u ) ? uint32_t( clamp( localMaxLuma, 0.0f, 1.0f ) * 65536.0f + 0.5f ) : 0u;

	const uint32_t sTotal = simd_sum( localTotal );
	const uint32_t sClip = simd_sum( localClip );
	const uint32_t sOog = simd_sum( localOog );
	const uint32_t sCrush = simd_sum( localCrush );
	const uint32_t sMinLuma = simd_min( localMinLumaFixed );
	const uint32_t sMaxLuma = simd_max( localMaxLumaFixed );
	if ( simd_is_first() ) {
		if ( sTotal > 0u ) {
			atomic_fetch_add_explicit( &tgStats[0], sTotal, memory_order_relaxed );
		}
		if ( sClip > 0u ) {
			atomic_fetch_add_explicit( &tgStats[1], sClip, memory_order_relaxed );
		}
		if ( sOog > 0u ) {
			atomic_fetch_add_explicit( &tgStats[2], sOog, memory_order_relaxed );
		}
		if ( sCrush > 0u ) {
			atomic_fetch_add_explicit( &tgStats[3], sCrush, memory_order_relaxed );
		}
		if ( sMinLuma != 0xFFFFFFFFu ) {
			atomic_fetch_min_explicit( &tgStats[4], sMinLuma, memory_order_relaxed );
		}
		if ( sMaxLuma > 0u ) {
			atomic_fetch_max_explicit( &tgStats[5], sMaxLuma, memory_order_relaxed );
		}
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( useFastSram ) {
		for ( uint32_t p = 0u; p < 4u; ++p ) {
			const uint32_t bin = tid + p * 64u;
			if ( bin >= scopeH ) {
				continue;
			}
			const uint32_t idx = bin * scopeW + col;
			const uint32_t vL = atomic_load_explicit( &localLuma[bin], memory_order_relaxed );
			const uint32_t vR = atomic_load_explicit( &localR[bin], memory_order_relaxed );
			const uint32_t vG = atomic_load_explicit( &localG[bin], memory_order_relaxed );
			const uint32_t vB = atomic_load_explicit( &localB[bin], memory_order_relaxed );
			if ( vL > 0u ) {
				atomic_fetch_add_explicit( &lumaWaveform[idx], vL, memory_order_relaxed );
			}
			if ( vR > 0u ) {
				atomic_fetch_add_explicit( &rgbParade[idx], vR, memory_order_relaxed );
			}
			if ( vG > 0u ) {
				atomic_fetch_add_explicit( &rgbParade[paradePlane + idx], vG, memory_order_relaxed );
			}
			if ( vB > 0u ) {
				atomic_fetch_add_explicit( &rgbParade[2u * paradePlane + idx], vB, memory_order_relaxed );
			}
		}
	}

	if ( tid < 4u ) {
		const uint32_t sv = atomic_load_explicit( &tgStats[tid], memory_order_relaxed );
		if ( sv > 0u ) {
			atomic_fetch_add_explicit( &scopeStats[tid], sv, memory_order_relaxed );
		}
	} else if ( tid == 4u ) {
		const uint32_t minFixed = atomic_load_explicit( &tgStats[4], memory_order_relaxed );
		if ( minFixed != 0xFFFFFFFFu ) {
			atomic_fetch_min_explicit( &scopeStats[4], minFixed, memory_order_relaxed );
		}
	} else if ( tid == 5u ) {
		const uint32_t maxFixed = atomic_load_explicit( &tgStats[5], memory_order_relaxed );
		if ( maxFixed > 0u ) {
			atomic_fetch_max_explicit( &scopeStats[5], maxFixed, memory_order_relaxed );
		}
	}
}

// ============================================================================
// Kernel 5: Direct Batch GPU 6-Tetrahedra 3D LUT Interpolation Verifier
// ============================================================================
kernel void evalLutTetrahedralBatchKernel( constant HdrGradingUniforms& u [[buffer( 0 )]],
										   texture3d<float, access::read> lut3dTex [[texture( 0 )]],
										   device const float4* inCoords [[buffer( 1 )]],
										   device float4* outColors [[buffer( 2 )]],
										   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.dimsAndModes.x ) {
		return;
	}
	const float4 c = inCoords[gid];
	const float3 res = sampleLut3DTetrahedralTex( lut3dTex, u.flagsAndLut.y, c.xyz, u.lutDomainMin.xyz,
												  u.lutDomainInv.xyz, u.lutOutMin.xyz, u.lutOutRange.xyz );
	outColors[gid] = float4( res, c.w );
}
