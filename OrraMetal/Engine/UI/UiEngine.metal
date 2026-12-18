// ============================================================================
// Single-Draw Instanced Hardware-Accelerated UI & MSDF Vector Text (Metal)
//
// Shaders:
//  - uiQuadVertex   : Expands 6 vertices per UiPrimitive instance with automatic
//                     drop-shadow bounding margin & exact native-pixel NDC
//  - uiQuadFragment : Smooth analytical scissor clip + rounded SDF boxes with
//                     fwidth AA borders/drop-shadows + Chlumsky MSDF vector glyphs
// ============================================================================

#ifndef ORRA_UI_UI_ENGINE_H_INCLUDED
#include "UiEngine.h"
#endif

using namespace metal;
using namespace engine::ui;

namespace ui_detail {

struct UiVertexOut {
	float4 clipPos [[position]];
	float2 pixelPos;
	float2 uv;
	uint32_t instanceId [[flat]];
};

inline float median3( float a, float b, float c ) {
	return max( min( a, b ), min( max( a, b ), c ) );
}

// Exact Inigo Quilez 2D rounded-box signed distance function.
inline float sdRoundedBox( float2 p, float2 halfExtent, float radius ) {
	const float r = clamp( radius, 0.0f, min( halfExtent.x, halfExtent.y ) );
	const float2 q = abs( p ) - halfExtent + float2( r );
	return min( max( q.x, q.y ), 0.0f ) + length( max( q, float2( 0.0f ) ) ) - r;
}

// Smooth analytical 1-pixel scissor clipping mask in native display pixels.
inline float scissorAlpha( float2 px, float4 clipRect ) {
	const float dLeft = px.x - clipRect.x;
	const float dRight = clipRect.z - px.x;
	const float dTop = px.y - clipRect.y;
	const float dBottom = clipRect.w - px.y;
	const float minDist = min( min( dLeft, dRight ), min( dTop, dBottom ) );
	return smoothstep( -0.5f, 0.5f, minDist );
}

} // namespace ui_detail

vertex ui_detail::UiVertexOut uiQuadVertex( uint vertexId [[vertex_id]], uint instanceId [[instance_id]],
											constant UiFrameUniforms& frame [[buffer( 0 )]],
											device const UiPrimitive* prims [[buffer( 1 )]] ) {
	const UiPrimitive prim = prims[instanceId];
	const uint kind = uint( prim.msdfParams.x + 0.5f );

	// Expand quad slightly for drop-shadow halo on rounded SDF boxes
	float pad = 0.0f;
	if ( kind == kUiPrimRoundedBox && prim.shadowColor.a > 1e-4f && prim.styleParams.z > 0.0f ) {
		pad = prim.styleParams.z + abs( prim.styleParams.w ) + 2.0f;
	}

	const float x0 = prim.rectPx.x - pad;
	const float y0 = prim.rectPx.y - pad;
	const float x1 = prim.rectPx.x + prim.rectPx.z + pad;
	const float y1 = prim.rectPx.y + prim.rectPx.w + pad;

	// Two triangles (CCW): 0=(0,0), 1=(1,0), 2=(1,1), 3=(0,0), 4=(1,1), 5=(0,1)
	const uint corner = vertexId % 6u;
	float2 cornerT;
	if ( corner == 0u || corner == 3u ) {
		cornerT = float2( 0.0f, 0.0f );
	} else if ( corner == 1u ) {
		cornerT = float2( 1.0f, 0.0f );
	} else if ( corner == 2u || corner == 4u ) {
		cornerT = float2( 1.0f, 1.0f );
	} else {
		cornerT = float2( 0.0f, 1.0f );
	}

	const float2 px = float2( mix( x0, x1, cornerT.x ), mix( y0, y1, cornerT.y ) );
	const float2 ndc = float2( px.x * frame.invViewportPx.x * 2.0f - 1.0f,
							   1.0f - px.y * frame.invViewportPx.y * 2.0f );

	ui_detail::UiVertexOut out;
	out.clipPos = float4( ndc, 0.0f, 1.0f );
	out.pixelPos = px;
	out.uv = float2( mix( prim.uvRect.x, prim.uvRect.z, cornerT.x ),
					 mix( prim.uvRect.y, prim.uvRect.w, cornerT.y ) );
	out.instanceId = instanceId;
	return out;
}

fragment half4 uiQuadFragment( ui_detail::UiVertexOut in [[stage_in]],
							   constant UiFrameUniforms& frame [[buffer( 0 )]],
							   device const UiPrimitive* prims [[buffer( 1 )]],
							   texture2d<half, access::sample> msdfAtlas [[texture( 0 )]] ) {
	const UiPrimitive prim = prims[in.instanceId];
	const float clipA = ui_detail::scissorAlpha( in.pixelPos, prim.clipRectPx );
	if ( clipA <= 1e-4f ) {
		discard_fragment();
	}

	const float opacity = saturate( prim.msdfParams.w );
	const uint kind = uint( prim.msdfParams.x + 0.5f );

	float4 outColor = float4( 0.0f );

	if ( kind == kUiPrimRoundedBox ) {
		const float2 halfSize = max( prim.rectPx.zw * 0.5f, float2( 0.5f ) );
		const float2 center = prim.rectPx.xy + halfSize;
		const float2 local = in.pixelPos - center;
		const float radius = prim.styleParams.x;
		const float borderW = max( prim.styleParams.y, 0.0f );
		const float shadowBlur = max( prim.styleParams.z, 0.0f );
		const float shadowOffY = prim.styleParams.w;

		// 1. Analytical drop shadow strictly behind box
		if ( shadowBlur > 0.01f && prim.shadowColor.a > 1e-4f ) {
			const float dShadow = ui_detail::sdRoundedBox( local - float2( 0.0f, shadowOffY ), halfSize, radius );
			const float shadowMask = 1.0f - smoothstep( -shadowBlur * 0.5f, shadowBlur, dShadow );
			const float sAlpha = prim.shadowColor.a * shadowMask;
			outColor = float4( prim.shadowColor.rgb * sAlpha, sAlpha );
		}

		// 2. Crisp analytical AA rounded box interior + border stroke
		const float d = ui_detail::sdRoundedBox( local, halfSize, radius );
		const float aa = max( fwidth( d ) * 0.5f, 0.5f );
		const float boxCoverage = 1.0f - smoothstep( -aa, aa, d );

		if ( boxCoverage > 1e-4f ) {
			float4 surf = prim.fillColor;
			if ( borderW > 0.01f && prim.borderColor.a > 1e-4f ) {
				const float innerD = d + borderW;
				const float borderMask = smoothstep( -aa, aa, innerD ) * boxCoverage;
				surf.rgb = mix( surf.rgb, prim.borderColor.rgb, borderMask * prim.borderColor.a );
				surf.a = max( surf.a, prim.borderColor.a * borderMask );
			}
			const float fgA = surf.a * boxCoverage;
			// Porter-Duff source-over composite (premultiplied) over shadow
			outColor.rgb = surf.rgb * fgA + outColor.rgb * ( 1.0f - fgA );
			outColor.a = fgA + outColor.a * ( 1.0f - fgA );
		}

		if ( outColor.a <= 1e-4f ) {
			discard_fragment();
		}
		// Un-premultiply for standard srcAlpha / oneMinusSrcAlpha blend state
		outColor.rgb /= max( outColor.a, 1e-4f );
		outColor.a *= clipA * opacity;
	} else if ( kind == kUiPrimMsdfGlyph ) {
		constexpr sampler msdfSampler( coord::normalized, address::clamp_to_edge, filter::linear );
		const float4 sampleRgba = float4( msdfAtlas.sample( msdfSampler, in.uv ) );
		const float sd = ui_detail::median3( sampleRgba.r, sampleRgba.g, sampleRgba.b );

		// Chlumsky (2015) screen-space distance range for razor-sharp 4K/5K vector edges
		const float2 unitRange = float2( max( prim.msdfParams.y, 1.0f ) ) / max( frame.atlasSizePx, float2( 1.0f ) );
		const float2 screenTexSize = float2( 1.0f ) / max( fwidth( in.uv ), float2( 1e-6f ) );
		const float screenPxRange = max( 0.5f * dot( unitRange, screenTexSize ), 1.0f );
		const float screenPxDist = screenPxRange * ( sd - prim.msdfParams.z );
		const float glyphAlpha = saturate( screenPxDist + 0.5f );

		const float outlineW = max( prim.styleParams.y, 0.0f );
		const float shadowBlur = max( prim.styleParams.z, 0.0f );
		const bool hasOutline = ( outlineW > 0.01f && prim.borderColor.a > 1e-4f );
		const bool hasShadow = ( shadowBlur > 0.01f && prim.shadowColor.a > 1e-4f );

		if ( !hasOutline && !hasShadow ) {
			if ( glyphAlpha <= 1e-4f ) {
				discard_fragment();
			}
			outColor = float4( prim.fillColor.rgb, prim.fillColor.a * glyphAlpha * clipA * opacity );
		} else {
			float4 premul = float4( 0.0f );
			if ( hasShadow ) {
				const float shadowDist = screenPxRange * ( sampleRgba.a - prim.msdfParams.z );
				const float shadowMask = smoothstep( -shadowBlur, 0.5f, shadowDist );
				const float sA = prim.shadowColor.a * shadowMask;
				premul = float4( prim.shadowColor.rgb * sA, sA );
			}
			if ( hasOutline ) {
				const float outerCov = saturate( screenPxDist + outlineW + 0.5f );
				const float ringCov = saturate( outerCov - glyphAlpha );
				const float oA = prim.borderColor.a * ringCov;
				premul.rgb = prim.borderColor.rgb * oA + premul.rgb * ( 1.0f - oA );
				premul.a = oA + premul.a * ( 1.0f - oA );
			}
			if ( glyphAlpha > 1e-4f ) {
				const float fA = prim.fillColor.a * glyphAlpha;
				premul.rgb = prim.fillColor.rgb * fA + premul.rgb * ( 1.0f - fA );
				premul.a = fA + premul.a * ( 1.0f - fA );
			}
			if ( premul.a <= 1e-4f ) {
				discard_fragment();
			}
			outColor = float4( premul.rgb / max( premul.a, 1e-4f ), premul.a * clipA * opacity );
		}
	} else {
		constexpr sampler texSampler( coord::normalized, address::clamp_to_edge, filter::linear );
		const float4 texCol = float4( msdfAtlas.sample( texSampler, in.uv ) );
		const float2 halfSize = max( prim.rectPx.zw * 0.5f, float2( 0.5f ) );
		const float2 center = prim.rectPx.xy + halfSize;
		const float d = ui_detail::sdRoundedBox( in.pixelPos - center, halfSize, prim.styleParams.x );
		const float aa = max( fwidth( d ) * 0.5f, 0.5f );
		const float mask = 1.0f - smoothstep( -aa, aa, d );
		outColor = float4( texCol.rgb * prim.fillColor.rgb, texCol.a * prim.fillColor.a * mask * clipA * opacity );
		if ( outColor.a <= 1e-4f ) {
			discard_fragment();
		}
	}

	return half4( half3( saturate( outColor.rgb ) ), half( saturate( outColor.a ) ) );
}
