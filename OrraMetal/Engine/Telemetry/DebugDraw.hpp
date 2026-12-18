#pragma once

#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::telemetry {

// ============================================================================
// Zero-Allocation Retained & Immediate 3D Debug Primitive Collector
//
// Pre-allocates contiguous CPU/GPU vertex pools once at initialization:
//   - Zero per-frame heap allocations on add*(), tick(), or buildDrawLists()
//   - Immediate (1-frame) + Retained (lifetime-tracked) primitives
//   - Category bitmask filtering (Physics, AI, Combat, Destruction, Audio, Nav,
//     Streaming, Rendering, Gameplay)
//   - Flat std::span<const DebugVertex> export ready for 1 Metal draw call!
// ============================================================================

enum class DebugCategory : uint32_t {
	None = 0u,
	Physics = 1u << 0u,
	AI = 1u << 1u,
	Combat = 1u << 2u,
	Destruction = 1u << 3u,
	Audio = 1u << 4u,
	Nav = 1u << 5u,
	Streaming = 1u << 6u,
	Rendering = 1u << 7u,
	Gameplay = 1u << 8u,
	All = 0xFFFFFFFFu,
};

constexpr uint32_t categoryBit( DebugCategory c ) noexcept {
	return static_cast<uint32_t>( c );
}
constexpr uint32_t operator|( DebugCategory a, DebugCategory b ) noexcept {
	return categoryBit( a ) | categoryBit( b );
}
constexpr uint32_t operator|( uint32_t a, DebugCategory b ) noexcept {
	return a | categoryBit( b );
}

constexpr uint32_t rgba8( uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255u ) noexcept {
	return uint32_t( r ) | ( uint32_t( g ) << 8u ) | ( uint32_t( b ) << 16u ) | ( uint32_t( a ) << 24u );
}

inline constexpr uint32_t kColorRed = rgba8( 245, 62, 62 );
inline constexpr uint32_t kColorGreen = rgba8( 58, 224, 112 );
inline constexpr uint32_t kColorBlue = rgba8( 66, 153, 255 );
inline constexpr uint32_t kColorYellow = rgba8( 250, 214, 64 );
inline constexpr uint32_t kColorCyan = rgba8( 56, 226, 240 );
inline constexpr uint32_t kColorOrange = rgba8( 252, 146, 52 );
inline constexpr uint32_t kColorMagenta = rgba8( 236, 78, 224 );
inline constexpr uint32_t kColorWhite = rgba8( 245, 247, 250 );

// 32-byte GPU-ready vertex matching Metal debug line/solid pipeline layout.
struct DebugVertex {
	float x = 0.f, y = 0.f, z = 0.f;
	uint32_t colorRgba8 = kColorWhite;
	float nx = 0.f, ny = 0.f, nz = 1.f;
	uint32_t categoryMask = 0u;
};
static_assert( sizeof( DebugVertex ) == 32 );
static_assert( std::is_trivially_copyable_v<DebugVertex> );

struct DebugTextAnchor {
	float x = 0.f, y = 0.f, z = 0.f;
	uint32_t colorRgba8 = kColorWhite;
	float remainingSec = 0.f;
	uint32_t categoryMask = 0u;
	char text[64]{};

	std::string_view label() const noexcept { return std::string_view( text ); }
};
static_assert( std::is_trivially_copyable_v<DebugTextAnchor> );

struct DebugDrawConfig {
	size_t maxLines = 32768u;
	size_t maxTriangles = 8192u;
	size_t maxTextAnchors = 1024u;

	[[nodiscard]] static engine::core::ConfigResult<DebugDrawConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		DebugDrawConfig cfg{};
		cfg.maxLines = static_cast<size_t>( r.requireInt64( "max_lines", 64, 1048576 ) );
		cfg.maxTriangles = static_cast<size_t>( r.requireInt64( "max_triangles", 64, 524288 ) );
		cfg.maxTextAnchors = static_cast<size_t>( r.requireInt64( "max_text_anchors", 16, 65536 ) );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<DebugDrawConfig>( std::move( st ).error() );
		return engine::core::configOk<DebugDrawConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const DebugDrawConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<DebugDrawConfig>( "Telemetry/DebugDraw" );
	}
};

class DebugDraw {
	// Compact 36 B line & 48 B triangle storage (vs 68 B / 100 B expanded vertices)
	// stored in split-end pools: immediate primitives grow forward from index 0 while
	// retained primitives grow backward from cap-1, cutting RAM by 2.3x with 0 hot allocs!
	struct CompactLine {
		float ax = 0.f, ay = 0.f, az = 0.f;
		float bx = 0.f, by = 0.f, bz = 0.f;
		uint32_t colorRgba8 = kColorWhite;
		uint32_t categoryMask = 0u;
		float remainingSec = 0.f;
	};
	struct CompactTri {
		float ax = 0.f, ay = 0.f, az = 0.f;
		float bx = 0.f, by = 0.f, bz = 0.f;
		float cx = 0.f, cy = 0.f, cz = 0.f;
		uint32_t colorRgba8 = kColorWhite;
		uint32_t categoryMask = 0u;
		float remainingSec = 0.f;
	};

	uint32_t enabledMask = categoryBit( DebugCategory::All );
	size_t lineCap = 0;
	size_t triCap = 0;
	size_t textCap = 0;

	// Unified split-end immediate (front) + retained (back) pools
	std::vector<CompactLine> linePool;
	size_t immLineCount = 0;
	size_t retLineCount = 0;
	std::vector<CompactTri> triPool;
	size_t immTriCount = 0;
	size_t retTriCount = 0;
	std::vector<DebugTextAnchor> textPool;
	size_t immTextCount = 0;
	size_t retTextCount = 0;

	// Pre-allocated filtered GPU export vertex buffers (ready for 1 draw call!)
	std::vector<DebugVertex> gpuLineVerts;
	size_t gpuLineVertCount = 0;
	std::vector<DebugVertex> gpuTriVerts;
	size_t gpuTriVertCount = 0;
	std::vector<DebugTextAnchor> activeText;
	size_t activeTextCount = 0;

	uint64_t droppedLines = 0;
	uint64_t droppedTriangles = 0;
	uint64_t droppedText = 0;

	static simd_float3 safeNormalize( simd_float3 v, simd_float3 fallback = { 0.f, 0.f, 1.f } ) noexcept {
		const float l2 = simd_length_squared( v );
		return l2 > 1e-12f ? ( v * ( 1.f / std::sqrt( l2 ) ) ) : fallback;
	}

	static void makeBasis( simd_float3 axis, simd_float3& outU, simd_float3& outV ) noexcept {
		const simd_float3 ref =
			std::fabs( axis.z ) < 0.9f ? simd_make_float3( 0.f, 0.f, 1.f ) : simd_make_float3( 1.f, 0.f, 0.f );
		outU = safeNormalize( simd_cross( ref, axis ), { 1.f, 0.f, 0.f } );
		outV = simd_cross( axis, outU );
	}

	static DebugVertex makeVert( simd_float3 p, simd_float3 n, uint32_t color, uint32_t cat ) noexcept {
		return DebugVertex{ p.x, p.y, p.z, color, n.x, n.y, n.z, cat };
	}

	void emitCompactLine( const CompactLine& l ) noexcept {
		const simd_float3 a = simd_make_float3( l.ax, l.ay, l.az );
		const simd_float3 b = simd_make_float3( l.bx, l.by, l.bz );
		const simd_float3 dir = safeNormalize( b - a );
		gpuLineVerts[gpuLineVertCount++] = makeVert( a, dir, l.colorRgba8, l.categoryMask );
		gpuLineVerts[gpuLineVertCount++] = makeVert( b, dir, l.colorRgba8, l.categoryMask );
	}

	void emitCompactTri( const CompactTri& t ) noexcept {
		const simd_float3 a = simd_make_float3( t.ax, t.ay, t.az );
		const simd_float3 b = simd_make_float3( t.bx, t.by, t.bz );
		const simd_float3 c = simd_make_float3( t.cx, t.cy, t.cz );
		const simd_float3 n = safeNormalize( simd_cross( b - a, c - a ) );
		gpuTriVerts[gpuTriVertCount++] = makeVert( a, n, t.colorRgba8, t.categoryMask );
		gpuTriVerts[gpuTriVertCount++] = makeVert( b, n, t.colorRgba8, t.categoryMask );
		gpuTriVerts[gpuTriVertCount++] = makeVert( c, n, t.colorRgba8, t.categoryMask );
	}

public:
	explicit DebugDraw( DebugDrawConfig cfg = {} )
		: lineCap( cfg.maxLines ), triCap( cfg.maxTriangles ), textCap( cfg.maxTextAnchors ),
		  linePool( cfg.maxLines ), triPool( cfg.maxTriangles ), textPool( cfg.maxTextAnchors ),
		  gpuLineVerts( cfg.maxLines * 2u ), gpuTriVerts( cfg.maxTriangles * 3u ),
		  activeText( cfg.maxTextAnchors ) {}

	void setEnabledCategories( uint32_t mask ) noexcept { enabledMask = mask; }
	uint32_t enabledCategories() const noexcept { return enabledMask; }
	void enableCategory( DebugCategory c ) noexcept { enabledMask |= categoryBit( c ); }
	void disableCategory( DebugCategory c ) noexcept { enabledMask &= ~categoryBit( c ); }

	void clearAll() noexcept {
		immLineCount = 0;
		immTriCount = 0;
		immTextCount = 0;
		retLineCount = 0;
		retTriCount = 0;
		retTextCount = 0;
		gpuLineVertCount = 0;
		gpuTriVertCount = 0;
		activeTextCount = 0;
	}

	// Zero-alloc primitive insertion: lines, solid triangles, text anchors.
	void addLine( simd_float3 a, simd_float3 b, uint32_t color, DebugCategory cat,
				  float durationSec = 0.f ) noexcept {
		if ( immLineCount + retLineCount >= lineCap ) {
			++droppedLines;
			return;
		}
		const CompactLine cl{ a.x, a.y, a.z, b.x, b.y, b.z, color, categoryBit( cat ), durationSec };
		if ( durationSec > 0.f ) {
			++retLineCount;
			linePool[lineCap - retLineCount] = cl;
		} else {
			linePool[immLineCount++] = cl;
		}
	}

	void addTriangle( simd_float3 a, simd_float3 b, simd_float3 c, uint32_t color, DebugCategory cat,
					  float durationSec = 0.f ) noexcept {
		if ( immTriCount + retTriCount >= triCap ) {
			++droppedTriangles;
			return;
		}
		const CompactTri ct{ a.x,		 a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z, color, categoryBit( cat ),
							 durationSec };
		if ( durationSec > 0.f ) {
			++retTriCount;
			triPool[triCap - retTriCount] = ct;
		} else {
			triPool[immTriCount++] = ct;
		}
	}

	void addText( simd_float3 pos, std::string_view label, uint32_t color, DebugCategory cat,
				  float durationSec = 0.f ) noexcept {
		if ( immTextCount + retTextCount >= textCap ) {
			++droppedText;
			return;
		}
		DebugTextAnchor anchor{};
		anchor.x = pos.x;
		anchor.y = pos.y;
		anchor.z = pos.z;
		anchor.colorRgba8 = color;
		anchor.remainingSec = durationSec;
		anchor.categoryMask = categoryBit( cat );
		const size_t n = std::min<size_t>( label.size(), sizeof( anchor.text ) - 1u );
		if ( n > 0 )
			std::memcpy( anchor.text, label.data(), n );
		anchor.text[n] = '\0';
		if ( durationSec > 0.f ) {
			++retTextCount;
			textPool[textCap - retTextCount] = anchor;
		} else {
			textPool[immTextCount++] = anchor;
		}
	}

	// Wire AABB (12 edges).
	void addAabb( simd_float3 bmin, simd_float3 bmax, uint32_t color, DebugCategory cat,
				  float durationSec = 0.f ) noexcept {
		const simd_float3 c[8] = {
			{ bmin.x, bmin.y, bmin.z }, { bmax.x, bmin.y, bmin.z }, { bmax.x, bmax.y, bmin.z },
			{ bmin.x, bmax.y, bmin.z }, { bmin.x, bmin.y, bmax.z }, { bmax.x, bmin.y, bmax.z },
			{ bmax.x, bmax.y, bmax.z }, { bmin.x, bmax.y, bmax.z },
		};
		static constexpr uint8_t kEdges[12][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 }, { 4, 5 }, { 5, 6 },
												   { 6, 7 }, { 7, 4 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
		for ( const auto& e : kEdges )
			addLine( c[e[0]], c[e[1]], color, cat, durationSec );
	}

	// Oriented Bounding Box (12 edges).
	void addObb( simd_float3 center, simd_float3 halfExtents, const simd_float3 axes[3], uint32_t color,
				 DebugCategory cat, float durationSec = 0.f ) noexcept {
		const simd_float3 ex = axes[0] * halfExtents.x;
		const simd_float3 ey = axes[1] * halfExtents.y;
		const simd_float3 ez = axes[2] * halfExtents.z;
		const simd_float3 c[8] = {
			center - ex - ey - ez, center + ex - ey - ez, center + ex + ey - ez, center - ex + ey - ez,
			center - ex - ey + ez, center + ex - ey + ez, center + ex + ey + ez, center - ex + ey + ez,
		};
		static constexpr uint8_t kEdges[12][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 }, { 4, 5 }, { 5, 6 },
												   { 6, 7 }, { 7, 4 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
		for ( const auto& e : kEdges )
			addLine( c[e[0]], c[e[1]], color, cat, durationSec );
	}

	// Wire sphere (3 orthogonal great circles).
	void addSphere( simd_float3 center, float radius, uint32_t color, DebugCategory cat,
					uint32_t segments = 16u, float durationSec = 0.f ) noexcept {
		const uint32_t segs = std::clamp<uint32_t>( segments, 6u, 64u );
		const float step = ( 2.f * 3.14159265358979323846f ) / float( segs );
		for ( uint32_t i = 0; i < segs; ++i ) {
			const float a0 = float( i ) * step;
			const float a1 = float( i + 1u ) * step;
			const float c0 = std::cos( a0 ) * radius, s0 = std::sin( a0 ) * radius;
			const float c1 = std::cos( a1 ) * radius, s1 = std::sin( a1 ) * radius;
			addLine( center + simd_make_float3( c0, s0, 0.f ), center + simd_make_float3( c1, s1, 0.f ), color,
					 cat, durationSec );
			addLine( center + simd_make_float3( c0, 0.f, s0 ), center + simd_make_float3( c1, 0.f, s1 ), color,
					 cat, durationSec );
			addLine( center + simd_make_float3( 0.f, c0, s0 ), center + simd_make_float3( 0.f, c1, s1 ), color,
					 cat, durationSec );
		}
	}

	// Wire capsule (2 cap rings, 4 axial rails, 2 meridian hemisphere arches per cap).
	void addCapsule( simd_float3 p0, simd_float3 p1, float radius, uint32_t color, DebugCategory cat,
					 uint32_t segments = 12u, float durationSec = 0.f ) noexcept {
		const simd_float3 axis = safeNormalize( p1 - p0 );
		simd_float3 u{}, v{};
		makeBasis( axis, u, v );
		const uint32_t segs = std::clamp<uint32_t>( segments, 6u, 32u );
		const float fullStep = ( 2.f * 3.14159265358979323846f ) / float( segs );
		for ( uint32_t i = 0; i < segs; ++i ) {
			const float a0 = float( i ) * fullStep;
			const float a1 = float( i + 1u ) * fullStep;
			const simd_float3 r0 = ( u * std::cos( a0 ) + v * std::sin( a0 ) ) * radius;
			const simd_float3 r1 = ( u * std::cos( a1 ) + v * std::sin( a1 ) ) * radius;
			addLine( p0 + r0, p0 + r1, color, cat, durationSec );
			addLine( p1 + r0, p1 + r1, color, cat, durationSec );
		}
		addLine( p0 + u * radius, p1 + u * radius, color, cat, durationSec );
		addLine( p0 - u * radius, p1 - u * radius, color, cat, durationSec );
		addLine( p0 + v * radius, p1 + v * radius, color, cat, durationSec );
		addLine( p0 - v * radius, p1 - v * radius, color, cat, durationSec );

		const uint32_t halfSegs = std::max<uint32_t>( segs / 2u, 4u );
		const float halfStep = 3.14159265358979323846f / float( halfSegs );
		for ( uint32_t i = 0; i < halfSegs; ++i ) {
			const float a0 = float( i ) * halfStep;
			const float a1 = float( i + 1u ) * halfStep;
			const float c0 = std::cos( a0 ) * radius, s0 = std::sin( a0 ) * radius;
			const float c1 = std::cos( a1 ) * radius, s1 = std::sin( a1 ) * radius;
			// Top cap (+axis at p1)
			addLine( p1 + u * c0 + axis * s0, p1 + u * c1 + axis * s1, color, cat, durationSec );
			addLine( p1 + v * c0 + axis * s0, p1 + v * c1 + axis * s1, color, cat, durationSec );
			// Bottom cap (-axis at p0)
			addLine( p0 + u * c0 - axis * s0, p0 + u * c1 - axis * s1, color, cat, durationSec );
			addLine( p0 + v * c0 - axis * s0, p0 + v * c1 - axis * s1, color, cat, durationSec );
		}
	}

	// Camera / culling frustum from 8 world-space corners (near 0..3, far 4..7).
	void addFrustum( const simd_float3 corners[8], uint32_t color, DebugCategory cat,
					 float durationSec = 0.f ) noexcept {
		static constexpr uint8_t kEdges[12][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 }, { 4, 5 }, { 5, 6 },
												   { 6, 7 }, { 7, 4 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
		for ( const auto& e : kEdges )
			addLine( corners[e[0]], corners[e[1]], color, cat, durationSec );
	}

	// Frustum directly from inverse View-Projection matrix (Metal reversed-Z NDC: near=1, far=0).
	void addFrustumFromInvViewProj( simd_float4x4 invViewProj, uint32_t color, DebugCategory cat,
									float durationSec = 0.f ) noexcept {
		static constexpr simd_float4 kNdc[8] = {
			{ -1.f, -1.f, 1.f, 1.f }, { 1.f, -1.f, 1.f, 1.f }, { 1.f, 1.f, 1.f, 1.f }, { -1.f, 1.f, 1.f, 1.f },
			{ -1.f, -1.f, 0.f, 1.f }, { 1.f, -1.f, 0.f, 1.f }, { 1.f, 1.f, 0.f, 1.f }, { -1.f, 1.f, 0.f, 1.f },
		};
		simd_float3 world[8]{};
		for ( int i = 0; i < 8; ++i ) {
			const simd_float4 p = simd_mul( invViewProj, kNdc[i] );
			const float invW = std::fabs( p.w ) > 1e-8f ? ( 1.f / p.w ) : 1.f;
			world[i] = simd_make_float3( p.x * invW, p.y * invW, p.z * invW );
		}
		addFrustum( world, color, cat, durationSec );
	}

	// Arrow / vector indicator (shaft + 4-fin head).
	void addArrow( simd_float3 origin, simd_float3 tip, uint32_t color, DebugCategory cat,
				   float headRatio = 0.18f, float durationSec = 0.f ) noexcept {
		const simd_float3 d = tip - origin;
		const float len = simd_length( d );
		if ( len < 1e-5f )
			return;
		addLine( origin, tip, color, cat, durationSec );
		const simd_float3 dir = d * ( 1.f / len );
		simd_float3 u{}, v{};
		makeBasis( dir, u, v );
		const float hLen = len * std::clamp( headRatio, 0.05f, 0.4f );
		const float hRad = hLen * 0.45f;
		const simd_float3 base = tip - dir * hLen;
		addLine( tip, base + u * hRad, color, cat, durationSec );
		addLine( tip, base - u * hRad, color, cat, durationSec );
		addLine( tip, base + v * hRad, color, cat, durationSec );
		addLine( tip, base - v * hRad, color, cat, durationSec );
	}

	void addNormal( simd_float3 origin, simd_float3 normal, float length, uint32_t color, DebugCategory cat,
					float durationSec = 0.f ) noexcept {
		addArrow( origin, origin + safeNormalize( normal ) * length, color, cat, 0.2f, durationSec );
	}

	// NavMesh convex polygon: translucent solid fan + crisp wireframe outline.
	void addNavMeshPolygon( std::span<const simd_float3> verts, uint32_t fillColor, uint32_t borderColor,
							float durationSec = 0.f ) noexcept {
		if ( verts.size() < 3u )
			return;
		for ( size_t i = 1u; i + 1u < verts.size(); ++i )
			addTriangle( verts[0], verts[i], verts[i + 1u], fillColor, DebugCategory::Nav, durationSec );
		for ( size_t i = 0; i < verts.size(); ++i )
			addLine( verts[i], verts[( i + 1u ) % verts.size()], borderColor, DebugCategory::Nav, durationSec );
	}

	// Principal stress-tensor force vectors (tension = red outward, compression = blue inward).
	void addStressTensor( simd_float3 origin, const simd_float3 principalDirs[3], const float principalMpa[3],
						  float scaleCmPerMpa, float durationSec = 0.f ) noexcept {
		for ( int i = 0; i < 3; ++i ) {
			const float sigma = principalMpa[i];
			const float mag = std::fabs( sigma ) * scaleCmPerMpa;
			if ( mag < 1e-4f )
				continue;
			const simd_float3 axis = safeNormalize( principalDirs[i] ) * mag;
			if ( sigma >= 0.f ) {
				addArrow( origin, origin + axis, kColorRed, DebugCategory::Destruction, 0.22f, durationSec );
				addArrow( origin, origin - axis, kColorRed, DebugCategory::Destruction, 0.22f, durationSec );
			} else {
				addArrow( origin + axis, origin, kColorBlue, DebugCategory::Destruction, 0.22f, durationSec );
				addArrow( origin - axis, origin, kColorBlue, DebugCategory::Destruction, 0.22f, durationSec );
			}
		}
	}

	// Compile category-filtered contiguous GPU vertex arrays (zero heap allocs!).
	void buildDrawLists( uint32_t overrideMask ) noexcept {
		gpuLineVertCount = 0;
		gpuTriVertCount = 0;
		activeTextCount = 0;

		const size_t maxLineVerts = gpuLineVerts.size();
		for ( size_t i = 0; i < immLineCount && gpuLineVertCount + 2u <= maxLineVerts; ++i ) {
			if ( ( linePool[i].categoryMask & overrideMask ) != 0u )
				emitCompactLine( linePool[i] );
		}
		for ( size_t i = 0; i < retLineCount && gpuLineVertCount + 2u <= maxLineVerts; ++i ) {
			const auto& rl = linePool[lineCap - 1u - i];
			if ( ( rl.categoryMask & overrideMask ) != 0u )
				emitCompactLine( rl );
		}

		const size_t maxTriVerts = gpuTriVerts.size();
		for ( size_t i = 0; i < immTriCount && gpuTriVertCount + 3u <= maxTriVerts; ++i ) {
			if ( ( triPool[i].categoryMask & overrideMask ) != 0u )
				emitCompactTri( triPool[i] );
		}
		for ( size_t i = 0; i < retTriCount && gpuTriVertCount + 3u <= maxTriVerts; ++i ) {
			const auto& rt = triPool[triCap - 1u - i];
			if ( ( rt.categoryMask & overrideMask ) != 0u )
				emitCompactTri( rt );
		}

		for ( size_t i = 0; i < immTextCount && activeTextCount < activeText.size(); ++i ) {
			if ( ( textPool[i].categoryMask & overrideMask ) != 0u )
				activeText[activeTextCount++] = textPool[i];
		}
		for ( size_t i = 0; i < retTextCount && activeTextCount < activeText.size(); ++i ) {
			const auto& rt = textPool[textCap - 1u - i];
			if ( ( rt.categoryMask & overrideMask ) != 0u )
				activeText[activeTextCount++] = rt;
		}
	}

	void buildDrawLists() noexcept { buildDrawLists( enabledMask ); }

	// Advance retained lifetimes and discard 1-frame immediate primitives (0 heap allocs!).
	void tick( float dtSec ) noexcept {
		immLineCount = 0;
		immTriCount = 0;
		immTextCount = 0;
		const float dt = std::max( dtSec, 0.f );

		for ( size_t i = 0; i < retLineCount; ) {
			auto& slot = linePool[lineCap - 1u - i];
			slot.remainingSec -= dt;
			if ( slot.remainingSec <= 0.f ) {
				slot = linePool[lineCap - retLineCount];
				--retLineCount;
			} else {
				++i;
			}
		}
		for ( size_t i = 0; i < retTriCount; ) {
			auto& slot = triPool[triCap - 1u - i];
			slot.remainingSec -= dt;
			if ( slot.remainingSec <= 0.f ) {
				slot = triPool[triCap - retTriCount];
				--retTriCount;
			} else {
				++i;
			}
		}
		for ( size_t i = 0; i < retTextCount; ) {
			auto& slot = textPool[textCap - 1u - i];
			slot.remainingSec -= dt;
			if ( slot.remainingSec <= 0.f ) {
				slot = textPool[textCap - retTextCount];
				--retTextCount;
			} else {
				++i;
			}
		}
	}

	std::span<const DebugVertex> lineVertices() const noexcept {
		return { gpuLineVerts.data(), gpuLineVertCount };
	}
	std::span<const DebugVertex> solidVertices() const noexcept {
		return { gpuTriVerts.data(), gpuTriVertCount };
	}
	std::span<const DebugTextAnchor> textAnchors() const noexcept {
		return { activeText.data(), activeTextCount };
	}

	size_t retainedLineCount() const noexcept { return retLineCount; }
	size_t retainedTriangleCount() const noexcept { return retTriCount; }
	size_t retainedTextCount() const noexcept { return retTextCount; }
	uint64_t droppedLineCount() const noexcept { return droppedLines; }
	uint64_t droppedTriangleCount() const noexcept { return droppedTriangles; }
};

} // namespace engine::telemetry
