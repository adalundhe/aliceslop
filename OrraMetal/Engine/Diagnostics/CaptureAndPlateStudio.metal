// ============================================================================
// CaptureAndPlateStudio.metal — Live Apple Silicon Metal 3.1 Compute Kernels
//
// Compiles cleanly under:
//   -std=metal3.1 -fmetal-math-mode=safe -Wall -Werror
//
// Kernels:
//   1. plateSideBySideCompositeKernel :
//        Composites dry Left reference texture + live Right engine texture
//        into a side-by-side comparison plate with optional center split line,
//        optional nearest-neighbor ROI loupe inset, optional ROI box highlight,
//        and optional 3rd amplified |L - R| perceptual heatmap panel (zero
//        blurring, zero temporal blending, zero re-compression).
//   2. plateRoiErrorReduceKernel :
//        Threadgroup-reduced (4.0 KiB <= 8 KiB SRAM, threadgroup-uniform
//        barriers) exact per-ROI sumAbsErr, sumSqErr, maxAbsErr, meanL, meanR,
//        luma moments, min/max luma, exact-pixel count, and shared central-
//        difference gradient edge energy.
//   3. plateTemporalShimmerKernel :
//        Threadgroup-reduced (1.5 KiB <= 8 KiB SRAM, threadgroup-uniform
//        barriers) per-pixel 2nd-difference temporal flicker
//        |I(t-1) - 2*I(t) + I(t+1)| / sqrt(6) with optional motion-compensated
//        subpixel alignment and shared 3-frame central-difference edge energy.
//
// 100% engine-generic. Zero project-specific dependencies.
// ============================================================================

#ifndef ORRA_ENGINE_DIAGNOSTICS_CAPTURE_AND_PLATE_STUDIO_H_INCLUDED
#include "CaptureAndPlateStudio.h"
#endif

using namespace metal;
using namespace engine::diagnostics::capture;

namespace cps_metal_detail {

inline bool pointInRect( uint2 p, RoiRect r ) {
	return ( r.width > 0u ) && ( r.height > 0u ) && ( p.x >= r.x ) && ( p.x < ( r.x + r.width ) ) &&
		   ( p.y >= r.y ) && ( p.y < ( r.y + r.height ) );
}

inline bool pointOnRectBorder( uint2 p, RoiRect r ) {
	if ( !pointInRect( p, r ) ) {
		return false;
	}
	return ( p.x == r.x ) || ( p.x == ( r.x + r.width - 1u ) ) || ( p.y == r.y ) ||
		   ( p.y == ( r.y + r.height - 1u ) );
}

inline float readScaledLuma( texture2d<float, access::read> tex, uint32_t x, uint32_t y, uint32_t colorSpace,
							 float valueScale ) {
	ORRA_CPS_NO_FP_CONTRACT
	const float3 rgb = tex.read( uint2( x, y ) ).rgb * valueScale;
	return cpsLuma( rgb.x, rgb.y, rgb.z, colorSpace );
}

inline float sampleScaledLumaBilinear( texture2d<float, access::read> tex, uint32_t imgW, uint32_t imgH,
									   float fx, float fy, uint32_t colorSpace, float valueScale ) {
	ORRA_CPS_NO_FP_CONTRACT
	if ( imgW == 0u || imgH == 0u ) {
		return 0.0f;
	}
	const float maxX = float( imgW - 1u );
	const float maxY = float( imgH - 1u );
	const float cx = cpsClampF( fx, 0.0f, maxX );
	const float cy = cpsClampF( fy, 0.0f, maxY );
	const uint32_t x0 = uint32_t( floor( cx ) );
	const uint32_t y0 = uint32_t( floor( cy ) );
	const uint32_t x1 = min( x0 + 1u, imgW - 1u );
	const uint32_t y1 = min( y0 + 1u, imgH - 1u );
	const float tx = cx - float( x0 );
	const float ty = cy - float( y0 );

	if ( tx == 0.0f && ty == 0.0f ) {
		return readScaledLuma( tex, x0, y0, colorSpace, valueScale );
	}
	const float l00 = readScaledLuma( tex, x0, y0, colorSpace, valueScale );
	const float l10 = readScaledLuma( tex, x1, y0, colorSpace, valueScale );
	const float l01 = readScaledLuma( tex, x0, y1, colorSpace, valueScale );
	const float l11 = readScaledLuma( tex, x1, y1, colorSpace, valueScale );
	const float top = l00 + ( ( l10 - l00 ) * tx );
	const float bot = l01 + ( ( l11 - l01 ) * tx );
	return top + ( ( bot - top ) * ty );
}

inline float2 sampleLumaGradientCentral( texture2d<float, access::read> tex, uint32_t imgW, uint32_t imgH,
										 uint32_t px, uint32_t py, float offX, float offY, bool applyMotion,
										 uint32_t colorSpace, float valueScale ) {
	ORRA_CPS_NO_FP_CONTRACT
	if ( !applyMotion || ( offX == 0.0f && offY == 0.0f ) ) {
		const float lL = readScaledLuma( tex, px - 1u, py, colorSpace, valueScale );
		const float lR = readScaledLuma( tex, px + 1u, py, colorSpace, valueScale );
		const float lU = readScaledLuma( tex, px, py - 1u, colorSpace, valueScale );
		const float lD = readScaledLuma( tex, px, py + 1u, colorSpace, valueScale );
		return float2( 0.5f * ( lR - lL ), 0.5f * ( lD - lU ) );
	}
	const float fx = float( px ) + offX;
	const float fy = float( py ) + offY;
	const float lL = sampleScaledLumaBilinear( tex, imgW, imgH, fx - 1.0f, fy, colorSpace, valueScale );
	const float lR = sampleScaledLumaBilinear( tex, imgW, imgH, fx + 1.0f, fy, colorSpace, valueScale );
	const float lU = sampleScaledLumaBilinear( tex, imgW, imgH, fx, fy - 1.0f, colorSpace, valueScale );
	const float lD = sampleScaledLumaBilinear( tex, imgW, imgH, fx, fy + 1.0f, colorSpace, valueScale );
	return float2( 0.5f * ( lR - lL ), 0.5f * ( lD - lU ) );
}

} // namespace cps_metal_detail

// ============================================================================
// 1. Side-by-Side Plate Composite Kernel (Left Ref | Right Engine | Optional Heatmap)
// ============================================================================

kernel void plateSideBySideCompositeKernel( constant PlateCompositeUniforms& u [[buffer( 0 )]],
											texture2d<float, access::read> leftRefTex [[texture( 0 )]],
											texture2d<float, access::read> rightEngTex [[texture( 1 )]],
											texture2d<float, access::write> outPlateTex [[texture( 2 )]],
											uint2 gid [[thread_position_in_grid]] ) {
	ORRA_CPS_NO_FP_CONTRACT
	if ( gid.x >= u.outputWidth || gid.y >= u.outputHeight ) {
		return;
	}
	if ( u.panelWidth == 0u || u.panelHeight == 0u || gid.y >= u.panelHeight ) {
		outPlateTex.write( float4( 0.0f, 0.0f, 0.0f, 1.0f ), gid );
		return;
	}

	const bool hasHeatmap = ( u.flags & kPlateFlagAmplifiedHeatmapPanel ) != 0u;
	float4 outColor = float4( 0.0f, 0.0f, 0.0f, 1.0f );

	if ( gid.x < u.panelWidth ) {
		outColor = leftRefTex.read( uint2( gid.x, gid.y ) );
	} else if ( gid.x < ( 2u * u.panelWidth ) ) {
		outColor = rightEngTex.read( uint2( gid.x - u.panelWidth, gid.y ) );
	} else if ( hasHeatmap && gid.x < ( 3u * u.panelWidth ) ) {
		const uint2 panelCoord = uint2( gid.x - ( 2u * u.panelWidth ), gid.y );
		const float3 leftRgb = leftRefTex.read( panelCoord ).rgb;
		const float3 rightRgb = rightEngTex.read( panelCoord ).rgb;
		const float meanAbs = ( cpsAbsF( rightRgb.x - leftRgb.x ) + cpsAbsF( rightRgb.y - leftRgb.y ) +
								cpsAbsF( rightRgb.z - leftRgb.z ) ) *
							  ( 1.0f / 3.0f );
		const PlateRgb3 hm = cpsPerceptualHeatmapRgb( cpsClampF( meanAbs * u.heatmapGain, 0.0f, 1.0f ) );
		outColor = float4( hm.r, hm.g, hm.b, 1.0f );
	}

	// Optional crisp 1-pixel ROI highlight box on both Left and Right halves.
	if ( ( u.flags & kPlateFlagHighlightRoiBox ) != 0u && u.loupeSourceRoi.width > 0u &&
		 u.loupeSourceRoi.height > 0u && gid.x < ( 2u * u.panelWidth ) ) {
		const uint2 localCoord =
			uint2( ( gid.x < u.panelWidth ) ? gid.x : ( gid.x - u.panelWidth ), gid.y );
		if ( cps_metal_detail::pointOnRectBorder( localCoord, u.loupeSourceRoi ) ) {
			outColor = float4( 0.15f, 0.90f, 1.0f, 1.0f );
		}
	}

	// Optional nearest-neighbor ROI loupe insets (strictly zero spatial blurring).
	if ( ( u.flags & kPlateFlagRoiLoupeInset ) != 0u && u.loupeZoom >= 1u && u.loupeSourceRoi.width > 0u &&
		 u.loupeSourceRoi.height > 0u ) {
		const float4 borderCol = float4( u.splitLineR, u.splitLineG, u.splitLineB, u.splitLineA );
		if ( cps_metal_detail::pointInRect( gid, u.loupeDestLeft ) ) {
			if ( cps_metal_detail::pointOnRectBorder( gid, u.loupeDestLeft ) ) {
				outColor = borderCol;
			} else {
				const uint32_t sx =
					min( u.loupeSourceRoi.x + ( ( gid.x - u.loupeDestLeft.x ) / u.loupeZoom ),
						 u.panelWidth - 1u );
				const uint32_t sy =
					min( u.loupeSourceRoi.y + ( ( gid.y - u.loupeDestLeft.y ) / u.loupeZoom ),
						 u.panelHeight - 1u );
				outColor = leftRefTex.read( uint2( sx, sy ) );
			}
		} else if ( cps_metal_detail::pointInRect( gid, u.loupeDestRight ) ) {
			if ( cps_metal_detail::pointOnRectBorder( gid, u.loupeDestRight ) ) {
				outColor = borderCol;
			} else {
				const uint32_t sx =
					min( u.loupeSourceRoi.x + ( ( gid.x - u.loupeDestRight.x ) / u.loupeZoom ),
						 u.panelWidth - 1u );
				const uint32_t sy =
					min( u.loupeSourceRoi.y + ( ( gid.y - u.loupeDestRight.y ) / u.loupeZoom ),
						 u.panelHeight - 1u );
				outColor = rightEngTex.read( uint2( sx, sy ) );
			}
		}
	}

	// Optional crisp center split line (and heatmap panel divider when enabled).
	if ( ( u.flags & kPlateFlagCenterSplitLine ) != 0u && u.splitLineWidthPx > 0u ) {
		const uint32_t halfLeft = u.splitLineWidthPx / 2u;
		const uint32_t halfRight = u.splitLineWidthPx - halfLeft;
		const bool onPrimarySeam =
			( ( gid.x + halfLeft ) >= u.panelWidth ) && ( gid.x < ( u.panelWidth + halfRight ) );
		const bool onHeatmapSeam = hasHeatmap && ( ( gid.x + halfLeft ) >= ( 2u * u.panelWidth ) ) &&
								   ( gid.x < ( ( 2u * u.panelWidth ) + halfRight ) );
		if ( onPrimarySeam || onHeatmapSeam ) {
			outColor = float4( u.splitLineR, u.splitLineG, u.splitLineB, u.splitLineA );
		}
	}

	outPlateTex.write( outColor, gid );
}

// ============================================================================
// 2. Threadgroup-Reduced Per-ROI Error & Shared Edge Energy Kernel
//    SRAM Footprint: 32 * 128 B = 4,096 B (4.0 KiB <= 8.0 KiB limit)
// ============================================================================

kernel void plateRoiErrorReduceKernel( constant PlateRoiReduceUniforms& u [[buffer( 0 )]],
									   texture2d<float, access::read> leftRefTex [[texture( 0 )]],
									   texture2d<float, access::read> rightEngTex [[texture( 1 )]],
									   device PlateRoiReduceTileResult* tileResults [[buffer( 1 )]],
									   uint2 gid [[thread_position_in_grid]],
									   uint2 tgid [[threadgroup_position_in_grid]],
									   uint lid [[thread_index_in_threadgroup]],
									   uint simdLane [[thread_index_in_simdgroup]],
									   uint simdId [[simdgroup_index_in_threadgroup]],
									   uint simdGroups [[simdgroups_per_threadgroup]] ) {
	ORRA_CPS_NO_FP_CONTRACT
	threadgroup PlateRoiReduceTileResult tgSlots[kMaxReduceSimdGroups];

	float lSumAbsR = 0.0f;
	float lSumAbsG = 0.0f;
	float lSumAbsB = 0.0f;
	float lSumAbsLuma = 0.0f;
	float lSumSqR = 0.0f;
	float lSumSqG = 0.0f;
	float lSumSqB = 0.0f;
	float lSumSqLuma = 0.0f;
	float lSumLR = 0.0f;
	float lSumLG = 0.0f;
	float lSumLB = 0.0f;
	float lSumLumaL = 0.0f;
	float lSumRR = 0.0f;
	float lSumRG = 0.0f;
	float lSumRB = 0.0f;
	float lSumLumaR = 0.0f;
	float lSumLumaLSq = 0.0f;
	float lSumLumaRSq = 0.0f;
	float lSumLumaLR = 0.0f;
	float lSharedEdge = 0.0f;
	float lMaxAbsRgb = 0.0f;
	float lMaxAbsLuma = 0.0f;
	float lMinLumaL = 1.0e30f;
	float lMaxLumaL = -1.0e30f;
	float lMinLumaR = 1.0e30f;
	float lMaxLumaR = -1.0e30f;
	float lSumSignedR = 0.0f;
	float lSumSignedG = 0.0f;
	float lSumSignedB = 0.0f;
	uint32_t lPixelCount = 0u;
	uint32_t lExactCount = 0u;
	uint32_t lEdgeCount = 0u;

	const uint32_t px = u.roi.x + gid.x;
	const uint32_t py = u.roi.y + gid.y;
	const bool active = ( gid.x < u.roi.width ) && ( gid.y < u.roi.height ) && ( px < u.imageWidth ) &&
						( py < u.imageHeight );

	if ( active ) {
		const float3 leftRgb = leftRefTex.read( uint2( px, py ) ).rgb * u.valueScale;
		const float3 rightRgb = rightEngTex.read( uint2( px, py ) ).rgb * u.valueScale;
		const float3 diff = rightRgb - leftRgb;
		const float3 absDiff = float3( cpsAbsF( diff.x ), cpsAbsF( diff.y ), cpsAbsF( diff.z ) );

		const float lumaL = cpsLuma( leftRgb.x, leftRgb.y, leftRgb.z, u.colorSpace );
		const float lumaR = cpsLuma( rightRgb.x, rightRgb.y, rightRgb.z, u.colorSpace );
		const float diffLuma = lumaR - lumaL;
		const float absLuma = cpsAbsF( diffLuma );

		lSumAbsR = absDiff.x;
		lSumAbsG = absDiff.y;
		lSumAbsB = absDiff.z;
		lSumAbsLuma = absLuma;

		lSumSqR = diff.x * diff.x;
		lSumSqG = diff.y * diff.y;
		lSumSqB = diff.z * diff.z;
		lSumSqLuma = diffLuma * diffLuma;

		lSumLR = leftRgb.x;
		lSumLG = leftRgb.y;
		lSumLB = leftRgb.z;
		lSumLumaL = lumaL;

		lSumRR = rightRgb.x;
		lSumRG = rightRgb.y;
		lSumRB = rightRgb.z;
		lSumLumaR = lumaR;

		lSumLumaLSq = lumaL * lumaL;
		lSumLumaRSq = lumaR * lumaR;
		lSumLumaLR = lumaL * lumaR;

		lMaxAbsRgb = cpsMaxF( absDiff.x, cpsMaxF( absDiff.y, absDiff.z ) );
		lMaxAbsLuma = absLuma;
		lMinLumaL = lumaL;
		lMaxLumaL = lumaL;
		lMinLumaR = lumaR;
		lMaxLumaR = lumaR;

		lSumSignedR = diff.x;
		lSumSignedG = diff.y;
		lSumSignedB = diff.z;

		lPixelCount = 1u;
		lExactCount = ( lMaxAbsRgb <= u.exactMatchTolerance ) ? 1u : 0u;

		const bool wantEdges = ( u.flags & kRoiReduceFlagIncludeEdges ) != 0u;
		const bool hasInteriorNeighbors = ( gid.x > 0u ) && ( ( gid.x + 1u ) < u.roi.width ) &&
										  ( gid.y > 0u ) && ( ( gid.y + 1u ) < u.roi.height ) &&
										  ( px > 0u ) && ( ( px + 1u ) < u.imageWidth ) && ( py > 0u ) &&
										  ( ( py + 1u ) < u.imageHeight );
		if ( wantEdges && hasInteriorNeighbors ) {
			const float2 gradL = cps_metal_detail::sampleLumaGradientCentral(
				leftRefTex, u.imageWidth, u.imageHeight, px, py, 0.0f, 0.0f, false, u.colorSpace,
				u.valueScale );
			const float2 gradR = cps_metal_detail::sampleLumaGradientCentral(
				rightEngTex, u.imageWidth, u.imageHeight, px, py, 0.0f, 0.0f, false, u.colorSpace,
				u.valueScale );
			lSharedEdge = ( gradL.x * gradR.x ) + ( gradL.y * gradR.y );
			lEdgeCount = 1u;
		}
	}

	// Stage 1: Uniform SIMD-group reduction across all lanes.
	const float sgSumAbsR = simd_sum( lSumAbsR );
	const float sgSumAbsG = simd_sum( lSumAbsG );
	const float sgSumAbsB = simd_sum( lSumAbsB );
	const float sgSumAbsLuma = simd_sum( lSumAbsLuma );
	const float sgSumSqR = simd_sum( lSumSqR );
	const float sgSumSqG = simd_sum( lSumSqG );
	const float sgSumSqB = simd_sum( lSumSqB );
	const float sgSumSqLuma = simd_sum( lSumSqLuma );
	const float sgSumLR = simd_sum( lSumLR );
	const float sgSumLG = simd_sum( lSumLG );
	const float sgSumLB = simd_sum( lSumLB );
	const float sgSumLumaL = simd_sum( lSumLumaL );
	const float sgSumRR = simd_sum( lSumRR );
	const float sgSumRG = simd_sum( lSumRG );
	const float sgSumRB = simd_sum( lSumRB );
	const float sgSumLumaR = simd_sum( lSumLumaR );
	const float sgSumLumaLSq = simd_sum( lSumLumaLSq );
	const float sgSumLumaRSq = simd_sum( lSumLumaRSq );
	const float sgSumLumaLR = simd_sum( lSumLumaLR );
	const float sgSharedEdge = simd_sum( lSharedEdge );
	const float sgMaxAbsRgb = simd_max( lMaxAbsRgb );
	const float sgMaxAbsLuma = simd_max( lMaxAbsLuma );
	const float sgMinLumaL = simd_min( lMinLumaL );
	const float sgMaxLumaL = simd_max( lMaxLumaL );
	const float sgMinLumaR = simd_min( lMinLumaR );
	const float sgMaxLumaR = simd_max( lMaxLumaR );
	const float sgSumSignedR = simd_sum( lSumSignedR );
	const float sgSumSignedG = simd_sum( lSumSignedG );
	const float sgSumSignedB = simd_sum( lSumSignedB );
	const uint32_t sgPixelCount = simd_sum( lPixelCount );
	const uint32_t sgExactCount = simd_sum( lExactCount );
	const uint32_t sgEdgeCount = simd_sum( lEdgeCount );

	if ( simdLane == 0u && simdId < kMaxReduceSimdGroups ) {
		PlateRoiReduceTileResult slot;
		slot.sumAbsErrR = sgSumAbsR;
		slot.sumAbsErrG = sgSumAbsG;
		slot.sumAbsErrB = sgSumAbsB;
		slot.sumAbsErrLuma = sgSumAbsLuma;
		slot.sumSqErrR = sgSumSqR;
		slot.sumSqErrG = sgSumSqG;
		slot.sumSqErrB = sgSumSqB;
		slot.sumSqErrLuma = sgSumSqLuma;
		slot.sumLR = sgSumLR;
		slot.sumLG = sgSumLG;
		slot.sumLB = sgSumLB;
		slot.sumLumaL = sgSumLumaL;
		slot.sumRR = sgSumRR;
		slot.sumRG = sgSumRG;
		slot.sumRB = sgSumRB;
		slot.sumLumaR = sgSumLumaR;
		slot.sumLumaLSq = sgSumLumaLSq;
		slot.sumLumaRSq = sgSumLumaRSq;
		slot.sumLumaLR = sgSumLumaLR;
		slot.sharedEdgeEnergySum = sgSharedEdge;
		slot.maxAbsErrRgb = sgMaxAbsRgb;
		slot.maxAbsErrLuma = sgMaxAbsLuma;
		slot.minLumaL = sgMinLumaL;
		slot.maxLumaL = sgMaxLumaL;
		slot.minLumaR = sgMinLumaR;
		slot.maxLumaR = sgMaxLumaR;
		slot.sumSignedDiffR = sgSumSignedR;
		slot.sumSignedDiffG = sgSumSignedG;
		slot.sumSignedDiffB = sgSumSignedB;
		slot.pixelCount = sgPixelCount;
		slot.exactPixelCount = sgExactCount;
		slot.edgePixelCount = sgEdgeCount;
		tgSlots[simdId] = slot;
	}

	// Stage 2: Unconditional threadgroup-uniform barrier before final tile merge.
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lid == 0u && tgid.x < u.tileGridX && tgid.y < u.tileGridY ) {
		const uint32_t safeGroups = min( simdGroups, kMaxReduceSimdGroups );
		PlateRoiReduceTileResult acc;
		acc.sumAbsErrR = 0.0f;
		acc.sumAbsErrG = 0.0f;
		acc.sumAbsErrB = 0.0f;
		acc.sumAbsErrLuma = 0.0f;
		acc.sumSqErrR = 0.0f;
		acc.sumSqErrG = 0.0f;
		acc.sumSqErrB = 0.0f;
		acc.sumSqErrLuma = 0.0f;
		acc.sumLR = 0.0f;
		acc.sumLG = 0.0f;
		acc.sumLB = 0.0f;
		acc.sumLumaL = 0.0f;
		acc.sumRR = 0.0f;
		acc.sumRG = 0.0f;
		acc.sumRB = 0.0f;
		acc.sumLumaR = 0.0f;
		acc.sumLumaLSq = 0.0f;
		acc.sumLumaRSq = 0.0f;
		acc.sumLumaLR = 0.0f;
		acc.sharedEdgeEnergySum = 0.0f;
		acc.maxAbsErrRgb = 0.0f;
		acc.maxAbsErrLuma = 0.0f;
		acc.minLumaL = 1.0e30f;
		acc.maxLumaL = -1.0e30f;
		acc.minLumaR = 1.0e30f;
		acc.maxLumaR = -1.0e30f;
		acc.sumSignedDiffR = 0.0f;
		acc.sumSignedDiffG = 0.0f;
		acc.sumSignedDiffB = 0.0f;
		acc.pixelCount = 0u;
		acc.exactPixelCount = 0u;
		acc.edgePixelCount = 0u;

		for ( uint32_t s = 0u; s < safeGroups; ++s ) {
			const PlateRoiReduceTileResult slot = tgSlots[s];
			if ( slot.pixelCount == 0u ) {
				continue;
			}
			acc.sumAbsErrR += slot.sumAbsErrR;
			acc.sumAbsErrG += slot.sumAbsErrG;
			acc.sumAbsErrB += slot.sumAbsErrB;
			acc.sumAbsErrLuma += slot.sumAbsErrLuma;
			acc.sumSqErrR += slot.sumSqErrR;
			acc.sumSqErrG += slot.sumSqErrG;
			acc.sumSqErrB += slot.sumSqErrB;
			acc.sumSqErrLuma += slot.sumSqErrLuma;
			acc.sumLR += slot.sumLR;
			acc.sumLG += slot.sumLG;
			acc.sumLB += slot.sumLB;
			acc.sumLumaL += slot.sumLumaL;
			acc.sumRR += slot.sumRR;
			acc.sumRG += slot.sumRG;
			acc.sumRB += slot.sumRB;
			acc.sumLumaR += slot.sumLumaR;
			acc.sumLumaLSq += slot.sumLumaLSq;
			acc.sumLumaRSq += slot.sumLumaRSq;
			acc.sumLumaLR += slot.sumLumaLR;
			acc.sharedEdgeEnergySum += slot.sharedEdgeEnergySum;
			acc.maxAbsErrRgb = cpsMaxF( acc.maxAbsErrRgb, slot.maxAbsErrRgb );
			acc.maxAbsErrLuma = cpsMaxF( acc.maxAbsErrLuma, slot.maxAbsErrLuma );
			acc.minLumaL = cpsMinF( acc.minLumaL, slot.minLumaL );
			acc.maxLumaL = cpsMaxF( acc.maxLumaL, slot.maxLumaL );
			acc.minLumaR = cpsMinF( acc.minLumaR, slot.minLumaR );
			acc.maxLumaR = cpsMaxF( acc.maxLumaR, slot.maxLumaR );
			acc.sumSignedDiffR += slot.sumSignedDiffR;
			acc.sumSignedDiffG += slot.sumSignedDiffG;
			acc.sumSignedDiffB += slot.sumSignedDiffB;
			acc.pixelCount += slot.pixelCount;
			acc.exactPixelCount += slot.exactPixelCount;
			acc.edgePixelCount += slot.edgePixelCount;
		}
		if ( acc.pixelCount == 0u ) {
			acc.minLumaL = 0.0f;
			acc.maxLumaL = 0.0f;
			acc.minLumaR = 0.0f;
			acc.maxLumaR = 0.0f;
		}
		tileResults[( tgid.y * u.tileGridX ) + tgid.x] = acc;
	}
}

// ============================================================================
// 3. Threadgroup-Reduced 3-Frame Temporal Shimmer & Edge Gradient Kernel
//    SRAM Footprint: 32 * 48 B = 1,536 B (1.5 KiB <= 8.0 KiB limit)
// ============================================================================

kernel void plateTemporalShimmerKernel( constant PlateTemporalShimmerUniforms& u [[buffer( 0 )]],
										texture2d<float, access::read> prevTex [[texture( 0 )]],
										texture2d<float, access::read> currTex [[texture( 1 )]],
										texture2d<float, access::read> nextTex [[texture( 2 )]],
										device PlateTemporalShimmerTileResult* tileResults [[buffer( 1 )]],
										texture2d<float, access::write> debugShimmerTex [[texture( 3 )]],
										uint2 gid [[thread_position_in_grid]],
										uint2 tgid [[threadgroup_position_in_grid]],
										uint lid [[thread_index_in_threadgroup]],
										uint simdLane [[thread_index_in_simdgroup]],
										uint simdId [[simdgroup_index_in_threadgroup]],
										uint simdGroups [[simdgroups_per_threadgroup]] ) {
	ORRA_CPS_NO_FP_CONTRACT
	threadgroup PlateTemporalShimmerTileResult tgSlots[kMaxReduceSimdGroups];

	float lSumShimmer = 0.0f;
	float lMaxShimmer = 0.0f;
	float lSumAlignedDiff = 0.0f;
	float lSumRawDiff = 0.0f;
	float lSumSharedEdge = 0.0f;
	float lSumLuma = 0.0f;
	float lMinLuma = 1.0e30f;
	float lMaxLuma = -1.0e30f;
	uint32_t lPixelCount = 0u;
	uint32_t lEdgeCount = 0u;

	const uint32_t px = u.roi.x + gid.x;
	const uint32_t py = u.roi.y + gid.y;
	const bool active = ( gid.x < u.roi.width ) && ( gid.y < u.roi.height ) && ( px < u.imageWidth ) &&
						( py < u.imageHeight );

	if ( active ) {
		const bool applyMotion = ( u.flags & kShimmerFlagApplyMotionOffset ) != 0u;
		const float lumaCurr =
			cps_metal_detail::readScaledLuma( currTex, px, py, u.colorSpace, u.valueScale );
		const float lumaNextRaw =
			cps_metal_detail::readScaledLuma( nextTex, px, py, u.colorSpace, u.valueScale );

		float lumaPrev = 0.0f;
		float lumaNext = 0.0f;
		if ( !applyMotion || ( u.prevMotionOffsetX == 0.0f && u.prevMotionOffsetY == 0.0f ) ) {
			lumaPrev = cps_metal_detail::readScaledLuma( prevTex, px, py, u.colorSpace, u.valueScale );
		} else {
			lumaPrev = cps_metal_detail::sampleScaledLumaBilinear(
				prevTex, u.imageWidth, u.imageHeight, float( px ) + u.prevMotionOffsetX,
				float( py ) + u.prevMotionOffsetY, u.colorSpace, u.valueScale );
		}
		if ( !applyMotion || ( u.nextMotionOffsetX == 0.0f && u.nextMotionOffsetY == 0.0f ) ) {
			lumaNext = lumaNextRaw;
		} else {
			lumaNext = cps_metal_detail::sampleScaledLumaBilinear(
				nextTex, u.imageWidth, u.imageHeight, float( px ) + u.nextMotionOffsetX,
				float( py ) + u.nextMotionOffsetY, u.colorSpace, u.valueScale );
		}

		// Exact 2nd-difference temporal flicker: |I(t-1) - 2*I(t) + I(t+1)| / sqrt(6).
		const float secondDiff = ( lumaPrev - ( 2.0f * lumaCurr ) ) + lumaNext;
		const float shimmer = cpsAbsF( secondDiff ) * kInvSqrt6F;
		const float alignedDiff = cpsAbsF( lumaNext - lumaCurr );
		const float rawDiff = cpsAbsF( lumaNextRaw - lumaCurr );

		lSumShimmer = shimmer;
		lMaxShimmer = shimmer;
		lSumAlignedDiff = alignedDiff;
		lSumRawDiff = rawDiff;
		lSumLuma = lumaCurr;
		lMinLuma = lumaCurr;
		lMaxLuma = lumaCurr;
		lPixelCount = 1u;

		const bool hasInteriorNeighbors = ( gid.x > 0u ) && ( ( gid.x + 1u ) < u.roi.width ) &&
										  ( gid.y > 0u ) && ( ( gid.y + 1u ) < u.roi.height ) &&
										  ( px > 0u ) && ( ( px + 1u ) < u.imageWidth ) && ( py > 0u ) &&
										  ( ( py + 1u ) < u.imageHeight );
		if ( hasInteriorNeighbors ) {
			const float2 gPrev = cps_metal_detail::sampleLumaGradientCentral(
				prevTex, u.imageWidth, u.imageHeight, px, py, u.prevMotionOffsetX, u.prevMotionOffsetY,
				applyMotion, u.colorSpace, u.valueScale );
			const float2 gCurr = cps_metal_detail::sampleLumaGradientCentral(
				currTex, u.imageWidth, u.imageHeight, px, py, 0.0f, 0.0f, false, u.colorSpace,
				u.valueScale );
			const float2 gNext = cps_metal_detail::sampleLumaGradientCentral(
				nextTex, u.imageWidth, u.imageHeight, px, py, u.nextMotionOffsetX, u.nextMotionOffsetY,
				applyMotion, u.colorSpace, u.valueScale );
			const float corrPrevCurr = ( gPrev.x * gCurr.x ) + ( gPrev.y * gCurr.y );
			const float corrCurrNext = ( gCurr.x * gNext.x ) + ( gCurr.y * gNext.y );
			lSumSharedEdge = 0.5f * ( corrPrevCurr + corrCurrNext );
			lEdgeCount = 1u;
		}

		if ( ( u.flags & kShimmerFlagWriteDebugMap ) != 0u ) {
			if ( px < debugShimmerTex.get_width() && py < debugShimmerTex.get_height() ) {
				debugShimmerTex.write( float4( shimmer, alignedDiff, lSumSharedEdge, 1.0f ),
									   uint2( px, py ) );
			}
		}
	}

	// Stage 1: Uniform SIMD-group reduction across all lanes.
	const float sgSumShimmer = simd_sum( lSumShimmer );
	const float sgMaxShimmer = simd_max( lMaxShimmer );
	const float sgSumAlignedDiff = simd_sum( lSumAlignedDiff );
	const float sgSumRawDiff = simd_sum( lSumRawDiff );
	const float sgSumSharedEdge = simd_sum( lSumSharedEdge );
	const float sgSumLuma = simd_sum( lSumLuma );
	const float sgMinLuma = simd_min( lMinLuma );
	const float sgMaxLuma = simd_max( lMaxLuma );
	const uint32_t sgPixelCount = simd_sum( lPixelCount );
	const uint32_t sgEdgeCount = simd_sum( lEdgeCount );

	if ( simdLane == 0u && simdId < kMaxReduceSimdGroups ) {
		PlateTemporalShimmerTileResult slot;
		slot.sumShimmer = sgSumShimmer;
		slot.maxShimmer = sgMaxShimmer;
		slot.sumAlignedDiff = sgSumAlignedDiff;
		slot.sumRawDiff = sgSumRawDiff;
		slot.sumSharedEdgeEnergy = sgSumSharedEdge;
		slot.sumLuma = sgSumLuma;
		slot.minLuma = sgMinLuma;
		slot.maxLuma = sgMaxLuma;
		slot.pixelCount = sgPixelCount;
		slot.edgePixelCount = sgEdgeCount;
		slot.reserved0 = 0u;
		slot.reserved1 = 0u;
		tgSlots[simdId] = slot;
	}

	// Stage 2: Unconditional threadgroup-uniform barrier before final tile merge.
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lid == 0u && tgid.x < u.tileGridX && tgid.y < u.tileGridY ) {
		const uint32_t safeGroups = min( simdGroups, kMaxReduceSimdGroups );
		PlateTemporalShimmerTileResult acc;
		acc.sumShimmer = 0.0f;
		acc.maxShimmer = 0.0f;
		acc.sumAlignedDiff = 0.0f;
		acc.sumRawDiff = 0.0f;
		acc.sumSharedEdgeEnergy = 0.0f;
		acc.sumLuma = 0.0f;
		acc.minLuma = 1.0e30f;
		acc.maxLuma = -1.0e30f;
		acc.pixelCount = 0u;
		acc.edgePixelCount = 0u;
		acc.reserved0 = 0u;
		acc.reserved1 = 0u;

		for ( uint32_t s = 0u; s < safeGroups; ++s ) {
			const PlateTemporalShimmerTileResult slot = tgSlots[s];
			if ( slot.pixelCount == 0u ) {
				continue;
			}
			acc.sumShimmer += slot.sumShimmer;
			acc.maxShimmer = cpsMaxF( acc.maxShimmer, slot.maxShimmer );
			acc.sumAlignedDiff += slot.sumAlignedDiff;
			acc.sumRawDiff += slot.sumRawDiff;
			acc.sumSharedEdgeEnergy += slot.sumSharedEdgeEnergy;
			acc.sumLuma += slot.sumLuma;
			acc.minLuma = cpsMinF( acc.minLuma, slot.minLuma );
			acc.maxLuma = cpsMaxF( acc.maxLuma, slot.maxLuma );
			acc.pixelCount += slot.pixelCount;
			acc.edgePixelCount += slot.edgePixelCount;
		}
		if ( acc.pixelCount == 0u ) {
			acc.minLuma = 0.0f;
			acc.maxLuma = 0.0f;
		}
		tileResults[( tgid.y * u.tileGridX ) + tgid.x] = acc;
	}
}
