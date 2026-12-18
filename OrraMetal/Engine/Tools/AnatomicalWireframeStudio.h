#pragma once
#ifndef ORRA_TOOLS_ANATOMICAL_WIREFRAME_STUDIO_H
#define ORRA_TOOLS_ANATOMICAL_WIREFRAME_STUDIO_H

// ============================================================================
// OrraMetal Anatomical Wireframe, Silhouette & Motion-Arc Studio
// Shared C++20 <-> Metal 3.1 ABI (Compact 32-Byte GPU Primitives)
//
// Strictly opt-in composable engine tooling (`namespace engine::tools::modeling`,
// 0 B overhead when unattached, zero arbitrary hard caps).
//
// Metal resource bindings used by AnatomicalWireframeStudio.metal:
//   Vertex:   buffer(0) = WireframeViewUniforms, buffer(1) = WireframePrimitiveGpu[]
//   Fragment: buffer(0) = WireframeViewUniforms
// (Zero collision with reserved fragment 15/24, vertex 17/18, or textures 48-51.)
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#endif

namespace engine {
namespace tools {
namespace modeling {

#ifdef __METAL_VERSION__
using WireVec2 = metal::float2;
using WireVec3 = metal::float3;
using WireVec4 = metal::float4;
using WireMat4 = metal::float4x4;
#define ORRA_WIRE_CONST constant constexpr
#else
using WireVec2 = simd_float2;
using WireVec3 = simd_float3;
using WireVec4 = simd_float4;
using WireMat4 = simd_float4x4;
#define ORRA_WIRE_CONST inline constexpr
#endif

// Fixed-point cm radius encoding: 1/128 cm resolution (~0.0078 cm precision, range [0, 511.99] cm).
ORRA_WIRE_CONST float kWireRadiusScale = 128.0f;
ORRA_WIRE_CONST float kWireInvRadiusScale = 1.0f / 128.0f;

// 6 Independent Anatomical Inspection Layer Bits.
ORRA_WIRE_CONST uint32_t kLayerBitSkeletalLandmarks = 1u << 0u;
ORRA_WIRE_CONST uint32_t kLayerBitMuscleAndTendonFibers = 1u << 1u;
ORRA_WIRE_CONST uint32_t kLayerBitVolumetricAnatomicalCage = 1u << 2u;
ORRA_WIRE_CONST uint32_t kLayerBitContactsAndSupport = 1u << 3u;
ORRA_WIRE_CONST uint32_t kLayerBitMotionArcsAndSpacing = 1u << 4u;
ORRA_WIRE_CONST uint32_t kLayerBitSilhouetteMask = 1u << 5u;
ORRA_WIRE_CONST uint32_t kLayerMaskAllWireframe = 0x1Fu;

// Layer indices encoded in WireframePrimitiveGpu::layerAndFlags bits [0..2].
ORRA_WIRE_CONST uint8_t kLayerIdxSkeletalLandmarks = 0u;
ORRA_WIRE_CONST uint8_t kLayerIdxMuscleAndTendonFibers = 1u;
ORRA_WIRE_CONST uint8_t kLayerIdxVolumetricAnatomicalCage = 2u;
ORRA_WIRE_CONST uint8_t kLayerIdxContactsAndSupport = 3u;
ORRA_WIRE_CONST uint8_t kLayerIdxMotionArcsAndSpacing = 4u;
ORRA_WIRE_CONST uint8_t kLayerIdxSilhouetteMask = 5u;

// Primitive kinds encoded in WireframePrimitiveGpu::kind.
ORRA_WIRE_CONST uint8_t kPrimLineSegment = 0u;
ORRA_WIRE_CONST uint8_t kPrimVolumetricCapsule = 1u;
ORRA_WIRE_CONST uint8_t kPrimJointSphere = 2u;
ORRA_WIRE_CONST uint8_t kPrimContactDisc = 3u;
ORRA_WIRE_CONST uint8_t kPrimMotionArcRibbon = 4u;
ORRA_WIRE_CONST uint8_t kPrimGroundGridLine = 5u;

// Anatomical side tags encoded in WireframePrimitiveGpu::layerAndFlags bits [3..4].
ORRA_WIRE_CONST uint8_t kSideTagCenter = 0u;
ORRA_WIRE_CONST uint8_t kSideTagLeft = 1u;
ORRA_WIRE_CONST uint8_t kSideTagRight = 2u;
ORRA_WIRE_CONST uint8_t kSideTagNeutral = 3u;

// Bitflags in WireframePrimitiveGpu::layerAndFlags bits [5..7].
ORRA_WIRE_CONST uint8_t kPrimFlagSilhouette = 1u << 5u;
ORRA_WIRE_CONST uint8_t kPrimFlagSpacingTick = 1u << 6u;
ORRA_WIRE_CONST uint8_t kPrimFlagDepthBiasFront = 1u << 7u;

// View uniform flags in WireframeViewUniforms::flags.
ORRA_WIRE_CONST uint32_t kViewFlagDrawCapsuleFill = 1u << 0u;
ORRA_WIRE_CONST uint32_t kViewFlagHighlightSideRim = 1u << 1u;

// Compact 32-byte GPU primitive (4-byte aligned, identical layout in C++20 and Metal 3.1).
// For kPrimContactDisc: (ax, ay, az) = world center, (bx, by, bz) = unit surface normal.
// For kPrimJointSphere: (ax, ay, az) = (bx, by, bz) = world joint center.
// For line/capsule/arc/grid: (ax, ay, az) -> (bx, by, bz) = world segment endpoints in cm.
struct WireframePrimitiveGpu {
	float ax;
	float ay;
	float az;
	float bx;
	float by;
	float bz;
	uint32_t rgba8;
	uint16_t radiusScaled;
	uint8_t kind;
	uint8_t layerAndFlags;
};
static_assert( sizeof( WireframePrimitiveGpu ) == 32u, "WireframePrimitiveGpu ABI must be 32 bytes" );

// View & rasterization uniform block (208 bytes, 16-byte aligned).
struct WireframeViewUniforms {
	WireMat4 viewMatrix;
	WireMat4 projMatrix;
	WireVec4 viewportSizeAa;   // (widthPx, heightPx, aaFeatherPx, isOrtho ? 1.0f : 0.0f)
	WireVec4 silhouetteFgRgba; // Pure silhouette foreground RGBA [0..1]
	WireVec4 studioBgRgba;	   // Studio background RGBA [0..1] for capsule interior tinting
	WireVec4 cameraPosOrtho;   // (eyeX, eyeY, eyeZ, orthoHalfHeightCm)
	uint32_t activeLayerMask;  // Bitmask of kLayerBit*
	uint32_t silhouetteOnly;   // 1 = pure line-free silhouette pass; 0 = multi-layer wireframe
	uint32_t primitiveCount;   // Active primitive count
	uint32_t flags;			   // kViewFlag*
};
static_assert( sizeof( WireframeViewUniforms ) == 208u, "WireframeViewUniforms ABI must be 208 bytes" );

inline uint32_t packWireRgba8( uint8_t r, uint8_t g, uint8_t b, uint8_t a ) {
	return static_cast<uint32_t>( r ) | ( static_cast<uint32_t>( g ) << 8u ) |
		   ( static_cast<uint32_t>( b ) << 16u ) | ( static_cast<uint32_t>( a ) << 24u );
}

inline uint8_t packWireLayerFlags( uint8_t layerIdx, uint8_t sideTag, bool silhouette, bool spacingTick,
								   bool depthBiasFront ) {
	uint8_t out = static_cast<uint8_t>( layerIdx & 0x07u );
	out = static_cast<uint8_t>( out | static_cast<uint8_t>( ( sideTag & 0x03u ) << 3u ) );
	if ( silhouette ) {
		out = static_cast<uint8_t>( out | kPrimFlagSilhouette );
	}
	if ( spacingTick ) {
		out = static_cast<uint8_t>( out | kPrimFlagSpacingTick );
	}
	if ( depthBiasFront ) {
		out = static_cast<uint8_t>( out | kPrimFlagDepthBiasFront );
	}
	return out;
}

#ifndef __METAL_VERSION__
inline uint16_t packWireRadiusCm( float radiusCm ) noexcept {
	const float clamped = std::clamp( radiusCm * kWireRadiusScale, 0.0f, 65535.0f );
	return static_cast<uint16_t>( std::lround( clamped ) );
}

inline WireVec4 unpackWireRgba8Float( uint32_t rgba8 ) noexcept {
	constexpr float kInv255 = 1.0f / 255.0f;
	return simd_make_float4( static_cast<float>( rgba8 & 0xFFu ) * kInv255,
							 static_cast<float>( ( rgba8 >> 8u ) & 0xFFu ) * kInv255,
							 static_cast<float>( ( rgba8 >> 16u ) & 0xFFu ) * kInv255,
							 static_cast<float>( ( rgba8 >> 24u ) & 0xFFu ) * kInv255 );
}
#endif

} // namespace modeling
} // namespace tools
} // namespace engine

#endif // ORRA_TOOLS_ANATOMICAL_WIREFRAME_STUDIO_H
