#pragma once
#ifndef ORRA_UI_FONT_AND_TEXT_ENGINE_H_INCLUDED
#define ORRA_UI_FONT_AND_TEXT_ENGINE_H_INCLUDED

// ============================================================================
// Native SFNT TrueType/OpenType Font Engine, Analytical Quadratic/Cubic MSDF
// Atlas Generator & Subpixel Metal 3.1 Text Renderer — Shared CPU/GPU ABI
//
// Compiles cleanly in both:
//   - C++20 (-std=c++20 -Wall -Wextra -Werror)
//   - Metal 3.1 (-std=metal3.1 -fmetal-math-mode=safe -Werror)
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_FT_FLOAT2 float2
#define ORRA_FT_FLOAT4 float4
#define ORRA_FT_CONST constant
#else
#include <cstdint>
#include <simd/simd.h>
#define ORRA_FT_FLOAT2 simd_float2
#define ORRA_FT_FLOAT4 simd_float4
#define ORRA_FT_CONST inline constexpr
#endif

namespace engine {
namespace ui {

// Curve segment kinds stored in GPU/CPU contour buffers.
ORRA_FT_CONST uint32_t kFtSegmentLinear = 0u;
ORRA_FT_CONST uint32_t kFtSegmentQuadratic = 1u;
ORRA_FT_CONST uint32_t kFtSegmentCubic = 2u;

// Chlumsky MSDF 3-channel edge-coloring bitmasks (R=1, G=2, B=4).
ORRA_FT_CONST uint32_t kFtEdgeColorRed = 1u;
ORRA_FT_CONST uint32_t kFtEdgeColorGreen = 2u;
ORRA_FT_CONST uint32_t kFtEdgeColorBlue = 4u;
ORRA_FT_CONST uint32_t kFtEdgeColorYellow = 3u;	 // R | G
ORRA_FT_CONST uint32_t kFtEdgeColorMagenta = 5u; // R | B
ORRA_FT_CONST uint32_t kFtEdgeColorCyan = 6u;	 // G | B
ORRA_FT_CONST uint32_t kFtEdgeColorWhite = 7u;	 // R | G | B

// Tile rasterization mode flags.
ORRA_FT_CONST uint32_t kFtRasterModeMtsdf = 0u; // RGB = 3-channel MSDF, A = true Euclidean SDF
ORRA_FT_CONST uint32_t kFtRasterModeSdf = 1u;	// RGBA = single-channel true Euclidean SDF

// Default MSDF full distance range in atlas texels ([-pxRange/2 .. +pxRange/2]).
ORRA_FT_CONST float kFtDefaultMsdfPxRange = 4.0f;

// Single contour curve segment in glyph font-unit coordinates (48 bytes).
struct FtCurveSegment {
	ORRA_FT_FLOAT2 p0;		// Start point
	ORRA_FT_FLOAT2 p1;		// Linear end, or quad/cubic control point 1
	ORRA_FT_FLOAT2 p2;		// Quad end, or cubic control point 2
	ORRA_FT_FLOAT2 p3;		// Cubic end
	uint32_t kind;			// kFtSegmentLinear / kFtSegmentQuadratic / kFtSegmentCubic
	uint32_t colorMask;		// Bitmask of channels (R=1, G=2, B=4)
	uint32_t contourIndex;	// Owning contour index
	uint32_t pad0;
};
static_assert( sizeof( FtCurveSegment ) == 48u, "FtCurveSegment ABI must be 48 bytes" );

// One glyph MSDF/SDF tile job dispatched to fontMsdfGenerateTilesKernel (64 bytes).
struct FtMsdfTileJob {
	uint32_t atlasX;		// Destination X inside persistent GPU MSDF atlas (px)
	uint32_t atlasY;		// Destination Y inside persistent GPU MSDF atlas (px)
	uint32_t tileWidth;		// Tile width (px)
	uint32_t tileHeight;	// Tile height (px)
	uint32_t segmentOffset; // First FtCurveSegment index
	uint32_t segmentCount;	// Number of FtCurveSegment entries
	uint32_t mode;			// kFtRasterModeMtsdf / kFtRasterModeSdf
	float pxRange;			// Full signed distance range in atlas texels
	ORRA_FT_FLOAT4 glyphBounds; // xMin, yMin, xMax, yMax in font units
	ORRA_FT_FLOAT4 mapping;		// x = scale (px/unit), y = invScale (unit/px), z = originX (unit at lx=0), w = originY (unit at ly=0)
};
static_assert( sizeof( FtMsdfTileJob ) == 64u, "FtMsdfTileJob ABI must be 64 bytes" );

// Compute dispatch uniforms for batch MSDF atlas generation (16 bytes).
struct FtMsdfDispatchUniforms {
	uint32_t jobCount;
	uint32_t maxTileWidth;
	uint32_t maxTileHeight;
	uint32_t atlasWidth;
};
static_assert( sizeof( FtMsdfDispatchUniforms ) == 16u, "FtMsdfDispatchUniforms ABI must be 16 bytes" );

// Instanced MSDF glyph draw quad for fontTextVertex / fontTextFragment (128 bytes).
struct FtGlyphQuad {
	ORRA_FT_FLOAT4 rectPx;		 // x, y, width, height in screen pixels (subpixel-exact)
	ORRA_FT_FLOAT4 uvRect;		 // u0, v0, u1, v1 in persistent MSDF atlas
	ORRA_FT_FLOAT4 clipRectPx;	 // xMin, yMin, xMax, yMax scissor clip rect in screen pixels
	ORRA_FT_FLOAT4 fillColor;	 // RGBA glyph foreground fill tint
	ORRA_FT_FLOAT4 outlineColor; // RGBA crisp MSDF outline stroke color
	ORRA_FT_FLOAT4 effectColor;	 // RGBA drop-shadow or outer-glow color
	ORRA_FT_FLOAT4 params;		 // x = pxRange, y = outlineWidthPx, z = shadowSoftnessPx, w = opacity
	ORRA_FT_FLOAT4 effectParams; // x = shadowOffX (px), y = shadowOffY (px), z = glowRadiusPx, w = edgeThreshold (0.5)
};
static_assert( sizeof( FtGlyphQuad ) == 128u, "FtGlyphQuad ABI must be 128 bytes" );

// Per-frame viewport and atlas uniforms for standalone GPU MSDF text pass (32 bytes).
struct FtTextFrameUniforms {
	ORRA_FT_FLOAT2 viewportPx;
	ORRA_FT_FLOAT2 invViewportPx;
	ORRA_FT_FLOAT2 atlasSizePx;
	float dpiScale;
	float timeSec;
};
static_assert( sizeof( FtTextFrameUniforms ) == 32u, "FtTextFrameUniforms ABI must be 32 bytes" );

} // namespace ui
} // namespace engine

#undef ORRA_FT_FLOAT2
#undef ORRA_FT_FLOAT4
#undef ORRA_FT_CONST

#endif // ORRA_UI_FONT_AND_TEXT_ENGINE_H_INCLUDED
