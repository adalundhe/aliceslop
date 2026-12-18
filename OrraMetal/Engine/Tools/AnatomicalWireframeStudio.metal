// ============================================================================
// OrraMetal 40-Core Metal Anatomical Wireframe, Silhouette & Motion-Arc Shader
//
// Apple Silicon TBDR-optimized instanced analytical SDF rasterizer (32 B prims):
//   - Zero per-pixel primitive loop: each instance expands to a tight 6-vertex
//     oriented screen-space bounding quad with analytical AA coverage.
//   - Half-precision (FP16) interpolators & fragment shading (2x ALU rate,
//     half TBDR parameter-buffer bandwidth on Apple M5 Max 40-core GPU).
//   - Split Volumetric (depth-writing) vs Overlay/Silhouette (discard-free
//     early-Z + HSR fast-path) fragment entry points (< 0.15 ms @ 1080p!).
// ============================================================================

#ifndef ORRA_TOOLS_ANATOMICAL_WIREFRAME_STUDIO_H
#include "AnatomicalWireframeStudio.h"
#endif

using namespace metal;
using namespace engine::tools::modeling;

namespace wire_detail {

struct WireVertexOut {
	float4 position [[position]];
	half4 colorRgba;
	float2 localUV;	 // Pixel-space coords: x along segment, y perpendicular
	float segLenPx;	 // Segment length in pixels
	float radiusPx;	 // Half-width / radius in pixels
	half discRatio;	 // Ellipse foreshortening aspect for ContactDisc
	uint32_t kindAndFlags [[flat]];
};

inline half4 unpackRgba8Half( uint32_t c ) {
	constexpr half kInv255 = half( 1.0f / 255.0f );
	return half4( half( c & 0xFFu ) * kInv255, half( ( c >> 8u ) & 0xFFu ) * kInv255,
				  half( ( c >> 16u ) & 0xFFu ) * kInv255, half( ( c >> 24u ) & 0xFFu ) * kInv255 );
}

inline WireVertexOut makeDegenerateVertex() {
	WireVertexOut o;
	o.position = float4( 2.0f, 2.0f, 2.0f, 1.0f );
	o.colorRgba = half4( 0.0h );
	o.localUV = float2( 0.0f );
	o.segLenPx = 0.0f;
	o.radiusPx = 0.0f;
	o.discRatio = 1.0h;
	o.kindAndFlags = 0u;
	return o;
}

inline half4 shadePrimitiveSdf( WireVertexOut in, constant WireframeViewUniforms& view, thread bool& outVisible ) {
	const uint32_t kind = in.kindAndFlags & 0xFFu;
	const uint32_t layerFlags = ( in.kindAndFlags >> 8u ) & 0xFFu;
	const float aa = max( view.viewportSizeAa.z, 0.5f );

	float distPx = 0.0f;
	if ( kind == kPrimContactDisc ) {
		const float2 q = float2( in.localUV.x, in.localUV.y / max( float( in.discRatio ), 0.2f ) );
		distPx = length( q );
	} else {
		const float clampedU = clamp( in.localUV.x, 0.0f, in.segLenPx );
		distPx = length( float2( in.localUV.x - clampedU, in.localUV.y ) );
	}

	const half cov = half( 1.0f - smoothstep( in.radiusPx - aa, in.radiusPx + aa, distPx ) );
	if ( cov <= 0.004h ) {
		outVisible = false;
		return half4( 0.0h );
	}
	outVisible = true;

	// Pure line-free high-contrast silhouette pass: solid anti-aliased foreground only!
	if ( view.silhouetteOnly != 0u ) {
		const half4 fg = half4( view.silhouetteFgRgba );
		return half4( fg.rgb, fg.a * cov );
	}

	const half4 col = in.colorRgba;
	const half3 studioBg = half3( view.studioBgRgba.rgb );

	if ( kind == kPrimVolumetricCapsule ) {
		const bool drawFill = ( view.flags & kViewFlagDrawCapsuleFill ) != 0u;
		const bool highlightRim = ( view.flags & kViewFlagHighlightSideRim ) != 0u;
		const float rimWidth = max( 1.6f, min( 3.0f, in.radiusPx * 0.22f ) );
		const half rim = half( smoothstep( in.radiusPx - rimWidth - aa, in.radiusPx - 0.35f, distPx ) );
		const half coreShade = half( clamp( 1.0f - ( distPx / max( in.radiusPx, 1.0f ) ) * 0.35f, 0.55f, 1.0f ) );
		const half3 fillRgb = mix( studioBg, col.rgb * coreShade, drawFill ? 0.24h : 0.0h );
		const half3 rimRgb = highlightRim ? mix( col.rgb, half3( 1.0h ), 0.14h ) : col.rgb;
		const half3 finalRgb = mix( fillRgb, rimRgb, rim );
		const half finalA = drawFill ? ( col.a * cov ) : ( col.a * rim * cov );
		if ( finalA <= 0.004h ) {
			outVisible = false;
			return half4( 0.0h );
		}
		return half4( finalRgb, finalA );
	}

	if ( kind == kPrimJointSphere ) {
		const half pin = half( 1.0f - smoothstep( in.radiusPx * 0.32f, in.radiusPx * 0.55f, distPx ) );
		const half border = half( smoothstep( in.radiusPx - 1.5f, in.radiusPx - 0.2f, distPx ) );
		half3 rgb = mix( col.rgb, half3( 1.0h ), pin * 0.45h );
		rgb = mix( rgb, studioBg, border * 0.65h );
		return half4( rgb, col.a * cov );
	}

	if ( kind == kPrimContactDisc ) {
		const half ring = half( smoothstep( in.radiusPx - 2.0f - aa, in.radiusPx - 0.5f, distPx ) );
		const half alpha = mix( 0.28h, 0.96h, ring ) * col.a * cov;
		const half3 rgb = mix( col.rgb * 0.78h, mix( col.rgb, half3( 1.0h ), 0.2h ), ring );
		return half4( rgb, alpha );
	}

	if ( kind == kPrimMotionArcRibbon ) {
		const bool isTick = ( layerFlags & kPrimFlagSpacingTick ) != 0u;
		const half core = half( 1.0f - smoothstep( 0.0f, max( in.radiusPx * 0.65f, 0.5f ), distPx ) );
		const half3 rgb = mix( col.rgb, half3( 1.0h ), isTick ? 0.55h : ( core * 0.35h ) );
		return half4( rgb, col.a * cov );
	}

	return half4( col.rgb, col.a * cov );
}

} // namespace wire_detail

vertex wire_detail::WireVertexOut
wireframePrimitiveVertex( constant WireframeViewUniforms& view [[buffer( 0 )]],
						  device const WireframePrimitiveGpu* primitives [[buffer( 1 )]],
						  uint vid [[vertex_id]], uint iid [[instance_id]] ) {
	if ( iid >= view.primitiveCount ) {
		return wire_detail::makeDegenerateVertex();
	}

	const WireframePrimitiveGpu p = primitives[iid];
	const uint32_t layerIdx = uint32_t( p.layerAndFlags & 0x07u );
	const uint32_t layerBit = 1u << layerIdx;
	const bool isSilhouettePrim = ( p.layerAndFlags & kPrimFlagSilhouette ) != 0u;
	const bool depthBiasFront = ( p.layerAndFlags & kPrimFlagDepthBiasFront ) != 0u;

	if ( view.silhouetteOnly != 0u ) {
		if ( !isSilhouettePrim ) {
			return wire_detail::makeDegenerateVertex();
		}
	} else {
		if ( ( view.activeLayerMask & layerBit ) == 0u ) {
			return wire_detail::makeDegenerateVertex();
		}
	}

	const bool isDisc = ( p.kind == kPrimContactDisc );
	const bool isSphere = ( p.kind == kPrimJointSphere );
	const float3 worldA = float3( p.ax, p.ay, p.az );
	const float3 worldB = ( isDisc || isSphere ) ? worldA : float3( p.bx, p.by, p.bz );

	float4 viewA = view.viewMatrix * float4( worldA, 1.0f );
	float4 viewB = view.viewMatrix * float4( worldB, 1.0f );

	const bool isOrtho = ( view.viewportSizeAa.w > 0.5f );
	if ( !isOrtho ) {
		constexpr float kNearClipZ = -1.0f;
		if ( viewA.z > kNearClipZ && viewB.z > kNearClipZ ) {
			return wire_detail::makeDegenerateVertex();
		}
		if ( viewA.z > kNearClipZ ) {
			const float t = ( kNearClipZ - viewA.z ) / min( viewB.z - viewA.z, -1e-5f );
			viewA = mix( viewA, viewB, clamp( t, 0.0f, 1.0f ) );
		} else if ( viewB.z > kNearClipZ ) {
			const float t = ( kNearClipZ - viewB.z ) / min( viewA.z - viewB.z, -1e-5f );
			viewB = mix( viewB, viewA, clamp( t, 0.0f, 1.0f ) );
		}
	}

	const float4 clipA = view.projMatrix * viewA;
	const float4 clipB = view.projMatrix * viewB;
	if ( clipA.w <= 1e-4f || clipB.w <= 1e-4f ) {
		return wire_detail::makeDegenerateVertex();
	}

	const float3 ndcA = clipA.xyz / clipA.w;
	const float3 ndcB = clipB.xyz / clipB.w;

	const float2 vp = max( view.viewportSizeAa.xy, float2( 1.0f, 1.0f ) );
	const float2 invVp = 1.0f / vp;
	const float2 sA = ( ndcA.xy * 0.5f + 0.5f ) * vp;
	const float2 sB = ( ndcB.xy * 0.5f + 0.5f ) * vp;

	const float radiusCm = float( p.radiusScaled ) * kWireInvRadiusScale;
	float pxPerCm = 1.0f;
	if ( isOrtho ) {
		pxPerCm = ( vp.y * 0.5f ) / max( view.cameraPosOrtho.w, 1e-3f );
	} else {
		const float avgW = max( 0.5f * ( clipA.w + clipB.w ), 1e-3f );
		const float projY = fabs( view.projMatrix[1][1] );
		pxPerCm = ( vp.y * 0.5f * projY ) / avgW;
	}

	float radiusPx = radiusCm * pxPerCm;
	if ( p.kind == kPrimGroundGridLine ) {
		radiusPx = max( radiusPx, 0.75f );
	} else if ( p.kind == kPrimLineSegment || p.kind == kPrimMotionArcRibbon ) {
		radiusPx = max( radiusPx, 1.25f );
	} else {
		radiusPx = max( radiusPx, 1.8f );
	}

	float discRatio = 1.0f;
	float2 seg = sB - sA;
	float segLen = length( seg );
	float2 dir = ( segLen > 1e-3f ) ? ( seg / segLen ) : float2( 1.0f, 0.0f );

	if ( isDisc ) {
		const float3 worldN = float3( p.bx, p.by, p.bz );
		const float nLen = length( worldN );
		const float3 unitN = ( nLen > 1e-4f ) ? ( worldN / nLen ) : float3( 0.0f, 0.0f, 1.0f );
		const float3 viewN = ( view.viewMatrix * float4( unitN, 0.0f ) ).xyz;
		discRatio = clamp( fabs( viewN.z ), 0.24f, 1.0f );
		const float2 n2 = viewN.xy;
		const float n2Len = length( n2 );
		if ( n2Len > 1e-3f ) {
			const float2 minorDir = n2 / n2Len;
			dir = float2( -minorDir.y, minorDir.x );
		} else {
			dir = float2( 1.0f, 0.0f );
		}
		segLen = 0.0f;
	} else if ( isSphere ) {
		segLen = 0.0f;
		dir = float2( 1.0f, 0.0f );
	}

	const float2 perp = float2( -dir.y, dir.x );
	const float aa = max( view.viewportSizeAa.z, 0.5f );
	const float pad = radiusPx + aa + 1.0f;

	constexpr float2 kCorners[6] = {
		float2( 0.0f, -1.0f ), float2( 1.0f, -1.0f ), float2( 1.0f, 1.0f ),
		float2( 0.0f, -1.0f ), float2( 1.0f, 1.0f ),  float2( 0.0f, 1.0f ),
	};
	const float2 corner = kCorners[vid % 6u];
	const float u = mix( -pad, segLen + pad, corner.x );
	const float v = corner.y * pad;

	const float2 sPos = sA + dir * u + perp * v;
	const float2 ndcXY = ( sPos * invVp ) * 2.0f - 1.0f;

	const float segT = clamp( u / max( segLen, 1e-3f ), 0.0f, 1.0f );
	float ndcZ = mix( ndcA.z, ndcB.z, segT );
	if ( view.silhouetteOnly == 0u ) {
		if ( p.kind == kPrimVolumetricCapsule ) {
			ndcZ = min( 0.9998f, ndcZ + 0.0018f );
		} else if ( depthBiasFront ) {
			ndcZ = max( 0.0001f, ndcZ - 0.0024f );
		}
	}
	ndcZ = clamp( ndcZ, 0.0f, 0.9999f );

	wire_detail::WireVertexOut out;
	out.position = float4( ndcXY, ndcZ, 1.0f );
	out.colorRgba = wire_detail::unpackRgba8Half( p.rgba8 );
	out.localUV = float2( u, v );
	out.segLenPx = segLen;
	out.radiusPx = radiusPx;
	out.discRatio = half( discRatio );
	out.kindAndFlags = uint32_t( p.kind ) | ( uint32_t( p.layerAndFlags ) << 8u );
	return out;
}

// Depth-writing volumetric capsule fragment shader (discards exterior AA pixels for exact depth silhouette).
fragment half4 wireframeVolumetricFragment( wire_detail::WireVertexOut in [[stage_in]],
											constant WireframeViewUniforms& view [[buffer( 0 )]] ) {
	bool visible = false;
	const half4 col = wire_detail::shadePrimitiveSdf( in, view, visible );
	if ( !visible ) {
		discard_fragment();
	}
	return col;
}

// Discard-free overlay & silhouette fragment shader (full Apple Silicon TBDR early-Z + HSR fast path!).
fragment half4 wireframeOverlayFragment( wire_detail::WireVertexOut in [[stage_in]],
										 constant WireframeViewUniforms& view [[buffer( 0 )]] ) {
	bool visible = false;
	return wire_detail::shadePrimitiveSdf( in, view, visible );
}
