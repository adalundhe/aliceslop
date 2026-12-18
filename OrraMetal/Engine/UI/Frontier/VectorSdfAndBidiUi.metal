// ============================================================================
// Frontier Tile-Binned 40-Core Vector SDF UI & Diegetic 3D Shaders (Metal 3.1/4)
//
// Kernels & Shaders:
//  1. vectorSdfBinTilesKernel   : Bins analytical vector SDF & glyph primitives
//                                 into 16x16 screen tiles in exact draw/CSG order.
//  2. vectorSdfShadeTilesKernel : 40-core tile-binned compute rasterizer with:
//                                  - Rounded boxes, circles, curved arc gauges
//                                  - Exact quadratic & cubic Bezier curves
//                                  - Boolean CSG (union, subtract, intersect,
//                                    smooth-min union/subtract)
//                                  - Anti-aliased gradients, strokes, drop shadows
//                                  - Dynamic R8Unorm skyline glyph atlas sampling
//                                  - Daltonization & High-Contrast matrix
//                                  - Dual output: UI Color + TSR/Bloom Reactive Mask
//  3. diegeticUiVertex          : Procedural tessellated 3D planar / cylindrical
//                                 curved HUD geometry (zero vertex buffer needed).
//  4. diegeticUiFragment        : Hardware depth-tested 3D UI fragment shader
//                                 emitting dual MRT (color + reactive mask).
//
// Metal Binding Reservations Respected:
//   Uses only buffer(0..4) and texture(0..2) — ZERO overlap with fragment 15/24,
//   vertex 17/18, or textures 48..51.
// ============================================================================

#include <metal_stdlib>
#ifndef ORRA_UI_FRONTIER_VECTOR_SDF_AND_BIDI_UI_H_INCLUDED
#include "VectorSdfAndBidiUi.h"
#endif

using namespace metal;
using namespace engine::ui::frontier;
using namespace engine::ui::frontier::detail;

namespace vsdf_gpu {

inline bool aabbIntersectsTile( float4 boundsPx, float tileMinX, float tileMinY, float tileMaxX,
								float tileMaxY ) {
	return boundsPx.z >= tileMinX && boundsPx.x <= tileMaxX && boundsPx.w >= tileMinY &&
		   boundsPx.y <= tileMaxY;
}

inline void compositePremul( thread float4& dst, float4 srcPremul ) {
	const float invA = 1.0f - saturate( srcPremul.a );
	dst.rgb = srcPremul.rgb + dst.rgb * invA;
	dst.a = saturate( srcPremul.a + dst.a * invA );
}

// Shades a completed analytical SDF distance value (either standalone or boolean CSG group)
// with optional drop shadow, anti-aliased linear/radial gradient fill, stroke, and reactive mask.
inline void shadeAnalyticalSdf( const VectorSdfPrimitive stylePrim, float d, float shadowD, float2 px,
								float aaHalfPx, float reactiveBoost, thread float4& outColorPremul,
								thread float& outReactive ) {
	const float opacity = saturate( stylePrim.styleParams.w );
	if ( opacity <= 1e-5f )
		return;

	const uint32_t flags = stylePrim.meta.z;
	const float strokeW = max( stylePrim.styleParams.x, 0.0f );
	const float shadowBlur = max( stylePrim.styleParams.y, 0.0f );
	const bool strokeOnly = ( flags & kSdfFlagStrokeOnly ) != 0u;
	const bool hasShadow = ( ( flags & kSdfFlagHasShadow ) != 0u ) && ( shadowBlur > 0.01f ) &&
						   ( stylePrim.shadowColor.a > 1e-4f );
	const bool writeReactive = ( flags & kSdfFlagWriteReactiveMask ) != 0u;

	// 1. Analytical drop shadow strictly behind shape.
	if ( hasShadow ) {
		const float shadowMask = 1.0f - vsdfSmoothstep( -shadowBlur * 0.5f, shadowBlur, shadowD );
		const float sA = saturate( stylePrim.shadowColor.a * shadowMask * opacity );
		if ( sA > 1e-5f ) {
			compositePremul( outColorPremul, float4( stylePrim.shadowColor.rgb * sA, sA ) );
		}
	}

	// 2. Analytical shape fill + optional crisp stroke outline.
	float4 surf = evaluatePrimitiveFillColor( stylePrim, px );
	float coverage = 0.0f;

	if ( strokeOnly ) {
		const float halfStroke = max( 0.5f, strokeW * 0.5f );
		const float dStroke = abs( d ) - halfStroke;
		coverage = 1.0f - vsdfSmoothstep( -aaHalfPx, aaHalfPx, dStroke );
		if ( stylePrim.strokeColor.a > 1e-4f ) {
			surf = stylePrim.strokeColor;
		}
	} else {
		coverage = 1.0f - vsdfSmoothstep( -aaHalfPx, aaHalfPx, d );
		if ( coverage > 1e-5f && strokeW > 0.01f && stylePrim.strokeColor.a > 1e-4f &&
			 stylePrim.meta.x != kSdfShapeCubicBezier ) {
			const float innerD = d + strokeW;
			const float borderMask = vsdfSmoothstep( -aaHalfPx, aaHalfPx, innerD );
			const float mixW = borderMask * stylePrim.strokeColor.a;
			surf.rgb = mix( surf.rgb, stylePrim.strokeColor.rgb, mixW );
			surf.a = max( surf.a, stylePrim.strokeColor.a * borderMask );
		}
	}

	const float fgA = saturate( surf.a * coverage * opacity );
	if ( fgA > 1e-5f ) {
		compositePremul( outColorPremul, float4( surf.rgb * fgA, fgA ) );
		if ( writeReactive ) {
			outReactive = max( outReactive, saturate( fgA * reactiveBoost ) );
		}
	}
}

inline void shadeAtlasGlyph( const VectorSdfPrimitive prim, float2 px,
							 texture2d<float, access::sample> glyphAtlas, float reactiveBoost,
							 thread float4& outColorPremul, thread float& outReactive ) {
	const float rx = prim.geomA.x;
	const float ry = prim.geomA.y;
	const float rw = prim.geomA.z;
	const float rh = prim.geomA.w;
	if ( px.x < rx || px.x > rx + rw || px.y < ry || px.y > ry + rh || rw <= 1e-4f || rh <= 1e-4f )
		return;

	const float tx = ( px.x - rx ) / rw;
	const float ty = ( px.y - ry ) / rh;
	const float2 uv = float2( mix( prim.geomB.x, prim.geomB.z, tx ), mix( prim.geomB.y, prim.geomB.w, ty ) );
	constexpr sampler atlasSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float glyphCov = glyphAtlas.sample( atlasSampler, uv ).r;
	const float fgA = saturate( glyphCov * prim.fillColorA.a * saturate( prim.styleParams.w ) );
	if ( fgA > 1e-5f ) {
		compositePremul( outColorPremul, float4( prim.fillColorA.rgb * fgA, fgA ) );
		if ( ( prim.meta.z & kSdfFlagWriteReactiveMask ) != 0u ) {
			outReactive = max( outReactive, saturate( fgA * reactiveBoost ) );
		}
	}
}

} // namespace vsdf_gpu

// ============================================================================
// Pass 1: Deterministic Tile-Binning Kernel (1 thread per screen tile)
// Preserves exact painter & CSG group order; tracks overflow telemetry for
// seamless unbounded fallback in Pass 2 (ZERO arbitrary per-tile cap!).
// ============================================================================
kernel void vectorSdfBinTilesKernel( constant VectorSdfUniforms& u [[buffer( 0 )]],
									 const device VectorSdfPrimitive* prims [[buffer( 1 )]],
									 device VectorSdfTileHeader* tileHeaders [[buffer( 2 )]],
									 device uint32_t* tilePrimIndices [[buffer( 3 )]],
									 device atomic_uint* telemetry [[buffer( 4 )]],
									 uint2 tileCoord [[thread_position_in_grid]] ) {
	if ( tileCoord.x >= u.tilesX || tileCoord.y >= u.tilesY )
		return;

	const uint32_t tileIdx = tileCoord.y * u.tilesX + tileCoord.x;
	const uint32_t slotBase = tileIdx * u.maxPrimsPerTile;
	const float tileMinX = float( tileCoord.x * u.tileSize );
	const float tileMinY = float( tileCoord.y * u.tileSize );
	const float tileMaxX = float( ( tileCoord.x + 1u ) * u.tileSize );
	const float tileMaxY = float( ( tileCoord.y + 1u ) * u.tileSize );

	uint32_t count = 0u;
	for ( uint32_t i = 0u; i < u.primitiveCount; ++i ) {
		const float4 b = prims[i].boundsPx;
		if ( vsdf_gpu::aabbIntersectsTile( b, tileMinX, tileMinY, tileMaxX, tileMaxY ) ) {
			if ( count < u.maxPrimsPerTile ) {
				tilePrimIndices[slotBase + count] = i;
			}
			++count;
		}
	}

	tileHeaders[tileIdx] = VectorSdfTileHeader{ slotBase, count };
	if ( count > 0u ) {
		atomic_fetch_add_explicit( &telemetry[0], count, memory_order_relaxed );
		atomic_fetch_max_explicit( &telemetry[1], count, memory_order_relaxed );
		atomic_fetch_add_explicit( &telemetry[3], 1u, memory_order_relaxed );
		if ( count > u.maxPrimsPerTile ) {
			atomic_fetch_add_explicit( &telemetry[2], 1u, memory_order_relaxed );
		}
	}
}

// ============================================================================
// Pass 2: 40-Core Tile-Binned Analytical Vector SDF + CSG + Glyph Rasterizer
// Writes crisp anti-aliased RGBA color AND exact TSR/Bloom Reactive Mask!
// ============================================================================
kernel void vectorSdfShadeTilesKernel( constant VectorSdfUniforms& u [[buffer( 0 )]],
									   const device VectorSdfPrimitive* prims [[buffer( 1 )]],
									   const device VectorSdfTileHeader* tileHeaders [[buffer( 2 )]],
									   const device uint32_t* tilePrimIndices [[buffer( 3 )]],
									   texture2d<float, access::sample> glyphAtlas [[texture( 0 )]],
									   texture2d<float, access::write> outColor [[texture( 1 )]],
									   texture2d<float, access::write> outReactive [[texture( 2 )]],
									   uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= u.viewportWidth || gid.y >= u.viewportHeight )
		return;

	const uint32_t tx = gid.x / max( u.tileSize, 1u );
	const uint32_t ty = gid.y / max( u.tileSize, 1u );
	const uint32_t tileIdx = ty * u.tilesX + tx;
	const VectorSdfTileHeader hdr = tileHeaders[tileIdx];

	if ( hdr.count == 0u ) {
		outColor.write( float4( 0.0f ), gid );
		outReactive.write( float4( 0.0f ), gid );
		return;
	}

	const float2 px = float2( float( gid.x ) + 0.5f, float( gid.y ) + 0.5f );
	const float aaHalf = max( 0.25f, u.aaWidthPx * 0.5f );
	const float tileMinX = float( tx * u.tileSize );
	const float tileMinY = float( ty * u.tileSize );
	const float tileMaxX = float( ( tx + 1u ) * u.tileSize );
	const float tileMaxY = float( ( ty + 1u ) * u.tileSize );

	const bool useUnboundedFallback = ( hdr.count > u.maxPrimsPerTile );
	const uint32_t iterCount = useUnboundedFallback ? u.primitiveCount : hdr.count;

	float4 accumPremul = float4( 0.0f );
	float accumReactive = 0.0f;

	// Active boolean CSG group state (accumulates consecutive primitives sharing csgGroupId > 0).
	bool hasOpenCsg = false;
	uint32_t openCsgGroup = 0u;
	float openCsgD = 1e6f;
	float openCsgShadowD = 1e6f;
	VectorSdfPrimitive openCsgStyle{};

	for ( uint32_t k = 0u; k < iterCount; ++k ) {
		const uint32_t primIdx = useUnboundedFallback ? k : tilePrimIndices[hdr.offset + k];
		const VectorSdfPrimitive prim = prims[primIdx];
		if ( useUnboundedFallback &&
			 !vsdf_gpu::aabbIntersectsTile( prim.boundsPx, tileMinX, tileMinY, tileMaxX, tileMaxY ) ) {
			continue;
		}

		const uint32_t shapeKind = prim.meta.x;
		const uint32_t csgOp = unpackCsgOp( prim.meta.y );
		const uint32_t csgGroup = unpackCsgGroupId( prim.meta.y );

		// Flush any previously open CSG group when switching groups, hitting a glyph, or hitting kCsgReplace.
		if ( hasOpenCsg && ( shapeKind == kSdfShapeAtlasGlyph || csgGroup == 0u ||
							 csgGroup != openCsgGroup || csgOp == kCsgReplace ) ) {
			vsdf_gpu::shadeAnalyticalSdf( openCsgStyle, openCsgD, openCsgShadowD, px, aaHalf,
										  u.reactiveBoost, accumPremul, accumReactive );
			hasOpenCsg = false;
			openCsgGroup = 0u;
		}

		if ( shapeKind == kSdfShapeAtlasGlyph ) {
			vsdf_gpu::shadeAtlasGlyph( prim, px, glyphAtlas, u.reactiveBoost, accumPremul, accumReactive );
			continue;
		}

		const float d = evaluatePrimitiveSdf( prim, px );
		const float2 shadowOff = float2( prim.gradAndShadow.z, prim.gradAndShadow.w );
		const bool primHasShadow = ( ( prim.meta.z & kSdfFlagHasShadow ) != 0u ) &&
								   ( prim.styleParams.y > 0.01f ) && ( prim.shadowColor.a > 1e-4f );
		const float shadowD =
			primHasShadow ? evaluatePrimitiveSdf( prim, px - shadowOff ) : ( d + 1e6f );

		if ( csgGroup > 0u ) {
			if ( !hasOpenCsg ) {
				hasOpenCsg = true;
				openCsgGroup = csgGroup;
				openCsgD = d;
				openCsgShadowD = shadowD;
				openCsgStyle = prim;
			} else {
				const float smoothK = max( 0.0f, prim.styleParams.z );
				openCsgD = applyCsgOp( openCsgD, d, csgOp, smoothK );
				if ( ( openCsgStyle.meta.z & kSdfFlagHasShadow ) != 0u ) {
					const float2 baseShadowOff =
						float2( openCsgStyle.gradAndShadow.z, openCsgStyle.gradAndShadow.w );
					const float dAtShadow = evaluatePrimitiveSdf( prim, px - baseShadowOff );
					openCsgShadowD = applyCsgOp( openCsgShadowD, dAtShadow, csgOp, smoothK );
				}
			}
		} else {
			vsdf_gpu::shadeAnalyticalSdf( prim, d, shadowD, px, aaHalf, u.reactiveBoost, accumPremul,
										  accumReactive );
		}
	}

	if ( hasOpenCsg ) {
		vsdf_gpu::shadeAnalyticalSdf( openCsgStyle, openCsgD, openCsgShadowD, px, aaHalf, u.reactiveBoost,
									  accumPremul, accumReactive );
	}

	// Un-premultiply for Daltonization / High-Contrast color-vision correction, then re-premultiply.
	float4 finalOut = accumPremul;
	if ( u.colorVisionMode != kColorVisionNormal && finalOut.a > 1e-5f ) {
		const float3 straight = saturate( finalOut.rgb / finalOut.a );
		const float3 corrected =
			applyColorVisionCorrection( straight, u.colorVisionMode, u.colorMatrixRow0, u.colorMatrixRow1,
										u.colorMatrixRow2, u.highContrastGain );
		finalOut.rgb = corrected * finalOut.a;
	}

	outColor.write( saturate( finalOut ), gid );
	outReactive.write( float4( saturate( accumReactive ), 0.0f, 0.0f, 1.0f ), gid );
}

// ============================================================================
// Diegetic 3D World-Space Curved/Planar UI Graphics Pipeline
// Hardware Depth Tested + Dual MRT Output (Color + TSR/Bloom Reactive Mask)
// ============================================================================
struct DiegeticVertexOut {
	float4 clipPos [[position]];
	float2 uv;
};

struct DiegeticFragmentOut {
	float4 color [[color( 0 )]];
	float reactive [[color( 1 )]];
};

vertex DiegeticVertexOut diegeticUiVertex( uint vertexId [[vertex_id]],
										   constant DiegeticPanelUniforms& panel [[buffer( 0 )]] ) {
	const uint segX = max( panel.panelFlags.y, 1u );
	const uint segY = max( panel.panelFlags.z, 1u );
	const uint quadIdx = vertexId / 6u;
	const uint corner = vertexId % 6u;
	const uint qx = quadIdx % segX;
	const uint qy = min( quadIdx / segX, segY - 1u );

	float2 localCorner = float2( 0.0f, 0.0f );
	if ( corner == 1u ) {
		localCorner = float2( 1.0f, 0.0f );
	} else if ( corner == 2u || corner == 4u ) {
		localCorner = float2( 1.0f, 1.0f );
	} else if ( corner == 5u ) {
		localCorner = float2( 0.0f, 1.0f );
	}

	const float2 uv = float2( ( float( qx ) + localCorner.x ) / float( segX ),
							  ( float( qy ) + localCorner.y ) / float( segY ) );
	const float3 worldPos = projectDiegeticWorldPos( uv, panel );
	float4 clip = mulMat4Vec4( panel.viewProjRow0, panel.viewProjRow1, panel.viewProjRow2,
							   panel.viewProjRow3, float4( worldPos, 1.0f ) );
	// Apply subtle analytical depth bias toward camera so coplanar diegetic decals avoid Z-fighting.
	clip.z -= panel.panelMetrics.z * clip.w;

	DiegeticVertexOut out;
	out.clipPos = clip;
	out.uv = uv;
	return out;
}

fragment DiegeticFragmentOut diegeticUiFragment( DiegeticVertexOut in [[stage_in]],
												 constant DiegeticPanelUniforms& panel [[buffer( 0 )]],
												 texture2d<float, access::sample> uiColorTex [[texture( 0 )]],
												 texture2d<float, access::sample> uiReactiveTex [[texture( 1 )]] ) {
	constexpr sampler uiSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float4 col = uiColorTex.sample( uiSampler, in.uv );
	if ( col.a <= 1e-4f ) {
		discard_fragment();
	}
	const float rawReactive = uiReactiveTex.sample( uiSampler, in.uv ).r;
	DiegeticFragmentOut out;
	out.color = col;
	out.reactive = saturate( max( rawReactive, col.a ) * panel.panelMetrics.w );
	return out;
}
