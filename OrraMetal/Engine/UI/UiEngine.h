#pragma once
#ifndef ORRA_UI_UI_ENGINE_H_INCLUDED
#define ORRA_UI_UI_ENGINE_H_INCLUDED

// ============================================================================
// Hardware-Accelerated Retained UI, Flexbox Layout & TrueType MSDF Vector Text
//
// Features:
//  - Single-draw instanced Metal renderer (uiQuadVertex / uiQuadFragment)
//  - Analytical AA rounded SDF boxes, crisp borders & drop shadows
//  - Smooth analytical scissor clipping per hierarchy container
//  - Real SFNT TrueType/OpenType Multi-Channel Signed Distance Field (MTSDF)
//    glyph rendering via FontAndTextEngine for razor-sharp 4K/5K post-TAA text
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_UI_FLOAT2 float2
#define ORRA_UI_FLOAT4 float4
#define ORRA_UI_CONST constant
#else
#include <cstdint>
#include <simd/simd.h>
#define ORRA_UI_FLOAT2 simd_float2
#define ORRA_UI_FLOAT4 simd_float4
#define ORRA_UI_CONST inline constexpr
#endif

namespace engine {
namespace ui {

ORRA_UI_CONST uint32_t kUiMaxPrimitives = 8192u;
ORRA_UI_CONST uint32_t kUiMsdfAtlasWidth = 512u;
ORRA_UI_CONST uint32_t kUiMsdfAtlasHeight = 256u;
ORRA_UI_CONST uint32_t kUiMsdfCellPx = 32u;
ORRA_UI_CONST float kUiMsdfPxRange = 4.0f;

enum UiPrimitiveKind : uint32_t {
	kUiPrimRoundedBox = 0u,
	kUiPrimMsdfGlyph = 1u,
	kUiPrimTexturedQuad = 2u,
};

// Single instanced UI draw primitive (128 bytes, 8 x 128-bit aligned loads).
struct UiPrimitive {
	ORRA_UI_FLOAT4 rectPx;		// x, y, width, height in native display pixels
	ORRA_UI_FLOAT4 clipRectPx;	// xMin, yMin, xMax, yMax scissor clip rectangle in pixels
	ORRA_UI_FLOAT4 fillColor;	// RGBA fill or glyph foreground tint
	ORRA_UI_FLOAT4 borderColor; // RGBA analytical border stroke color
	ORRA_UI_FLOAT4 shadowColor; // RGBA analytical drop-shadow color
	ORRA_UI_FLOAT4 uvRect;		// uMin, vMin, uMax, vMax in MSDF/icon atlas
	ORRA_UI_FLOAT4 styleParams; // x = cornerRadius, y = borderW, z = shadowBlur, w = shadowOffY
	ORRA_UI_FLOAT4 msdfParams;	// x = kind, y = msdfPxRange, z = edgeThreshold (0.5), w = opacity
};
static_assert( sizeof( UiPrimitive ) == 128, "UiPrimitive ABI must be 128 bytes" );

// Per-frame UI viewport & MSDF atlas uniforms (32 bytes).
struct UiFrameUniforms {
	ORRA_UI_FLOAT2 viewportPx;
	ORRA_UI_FLOAT2 invViewportPx;
	ORRA_UI_FLOAT2 atlasSizePx;
	float uiScale;
	float timeSec;
};
static_assert( sizeof( UiFrameUniforms ) == 32, "UiFrameUniforms ABI must be 32 bytes" );

} // namespace ui
} // namespace engine

#undef ORRA_UI_FLOAT2
#undef ORRA_UI_FLOAT4
#undef ORRA_UI_CONST

#endif // ORRA_UI_UI_ENGINE_H_INCLUDED
