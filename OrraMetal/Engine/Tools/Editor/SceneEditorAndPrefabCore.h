#pragma once
#ifndef ORRA_ENGINE_TOOLS_EDITOR_SCENE_EDITOR_AND_PREFAB_CORE_H
#define ORRA_ENGINE_TOOLS_EDITOR_SCENE_EDITOR_AND_PREFAB_CORE_H

// ============================================================================
// OrraMetal SceneEditorAndPrefabCore — Shared C++20 / Metal 3.1 POD ABI
//
// 100% engine-generic shared data layouts & ray-picking math for:
//   - GPU Viewport ID-Buffer Picking (PickablePrimitiveGpu, IdPickUniforms,
//     IdPickResultGpu)
//   - 3D Viewport Transform / Spline Gizmo Enumerations
//   - Multi-User Hybrid Logical Clock (HLC) CRDT Timestamps
//
// Identical struct sizes, alignments, and ray-primitive intersection math on
// ARM64 C++20 CPU and Apple Silicon Metal 3.1 GPU.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_EDITOR_CONST static constant constexpr
#define ORRA_EDITOR_INIT( ... )
#define ORRA_EDITOR_THREAD thread
#define ORRA_EDITOR_NODISCARD
#define ORRA_EDITOR_NOEXCEPT
#else
#include <algorithm>
#include <bit>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_EDITOR_CONST inline constexpr
#define ORRA_EDITOR_INIT( ... ) = __VA_ARGS__
#define ORRA_EDITOR_THREAD
#define ORRA_EDITOR_NODISCARD [[nodiscard]]
#define ORRA_EDITOR_NOEXCEPT noexcept
#endif

namespace engine {
namespace tools {
namespace editor {

#ifdef __METAL_VERSION__
using EditorFloat2 = metal::float2;
using EditorFloat3 = metal::float3;
using EditorFloat4 = metal::float4;
using EditorUShort2 = metal::ushort2;
using EditorMat4 = metal::float4x4;
#else
using EditorFloat2 = simd_float2;
using EditorFloat3 = simd_float3;
using EditorFloat4 = simd_float4;
using EditorUShort2 = simd_ushort2;
using EditorMat4 = simd_float4x4;
#endif

#ifndef __METAL_VERSION__
inline constexpr float kEditorPi = 3.14159265358979323846f;
inline constexpr float kEditorDegToRad = 0.01745329251994329577f;
inline constexpr float kEditorRadToDeg = 57.2957795130823208768f;
#endif
ORRA_EDITOR_CONST float kEditorRayEps = 1.0e-6f;
ORRA_EDITOR_CONST float kEditorInsideHitMinDepthM = 1.0e-5f;
ORRA_EDITOR_CONST uint32_t kEditorPickNoHitKey = 0xFFFFFFFFu;
ORRA_EDITOR_CONST uint32_t kEditorPickInvalidIndex = 0xFFFFFFFFu;
ORRA_EDITOR_CONST uint32_t kEditorPickDepthBitsMask = 0x7FFFFFFFu;
ORRA_EDITOR_CONST uint32_t kEditorPickNonGizmoPriorityBit = 0x80000000u;

// ============================================================================
// Enumerations & Bit Flags
// ============================================================================

enum GizmoAxisKind : uint32_t {
	kAxisNone = 0u,
	kAxisX = 1u,
	kAxisY = 2u,
	kAxisZ = 3u,
	kPlaneXY = 4u,
	kPlaneXZ = 5u,
	kPlaneYZ = 6u,
	kAxisUniform = 7u,
	kArcballFree = 8u,
};

enum GizmoMode : uint32_t {
	kGizmoTranslate = 0u,
	kGizmoRotate = 1u,
	kGizmoScale = 2u,
	kGizmoSplineHandle = 3u,
};

enum PickablePrimitiveFlags : uint32_t {
	kPickFlagNone = 0u,
	kPickFlagHidden = 1u << 0u,
	kPickFlagLocked = 1u << 1u,
	kPickFlagGizmoOverlay = 1u << 2u,
};

enum IdPickUniformFlags : uint32_t {
	kIdPickFlagNone = 0u,
	kIdPickFlagIgnoreLocked = 1u << 0u,
	kIdPickFlagGizmoPriority = 1u << 1u,
	kIdPickFlagOrthographic = 1u << 2u,
};

// ============================================================================
// Exact-Size Shared C++20 / Metal 3.1 POD ABI Structs
// ============================================================================

// Compact 12-byte packed float3 (4-byte aligned on both C++20 and Metal 3.1).
struct EditorPackedFloat3 {
	float x ORRA_EDITOR_INIT( 0.0f );
	float y ORRA_EDITOR_INIT( 0.0f );
	float z ORRA_EDITOR_INIT( 0.0f );
};
static_assert( sizeof( EditorPackedFloat3 ) == 12u, "EditorPackedFloat3 ABI must be 12 bytes" );
static_assert( alignof( EditorPackedFloat3 ) == 4u, "EditorPackedFloat3 alignment must be 4 bytes" );

// Pickable scene / gizmo primitive uploaded to GPU ID-buffer pick pass (48 B).
// Layout:
//   0..15  : worldCenter (EditorFloat3, 16-byte aligned)
//   16..19 : radiusM
//   20..23 : entityId
//   24..27 : subPartId
//   28..31 : flags (PickablePrimitiveFlags)
//   32..47 : padding[4]
struct PickablePrimitiveGpu {
	EditorFloat3 worldCenter ORRA_EDITOR_INIT( {} );
	float radiusM ORRA_EDITOR_INIT( 0.0f );
	uint32_t entityId ORRA_EDITOR_INIT( 0u );
	uint32_t subPartId ORRA_EDITOR_INIT( 0u );
	uint32_t flags ORRA_EDITOR_INIT( 0u );
	uint32_t padding[4] ORRA_EDITOR_INIT( {} );
};
static_assert( sizeof( EditorFloat3 ) == 16u, "EditorFloat3 ABI must be 16 bytes" );
static_assert( sizeof( PickablePrimitiveGpu ) == 48u, "PickablePrimitiveGpu ABI must be 48 bytes" );

// GPU viewport ray-pick uniform block (96 B).
// Layout:
//   0..63  : invViewProj (EditorMat4, 16-byte aligned)
//   64..75 : cameraPos (EditorPackedFloat3)
//   76..79 : primitiveCount
//   80..87 : pickPixelXY (EditorFloat2, 8-byte aligned)
//   88..91 : viewportDims (EditorUShort2, width & height px up to 65535)
//   92..95 : flags (IdPickUniformFlags)
struct IdPickUniforms {
	EditorMat4 invViewProj ORRA_EDITOR_INIT( {} );
	EditorPackedFloat3 cameraPos ORRA_EDITOR_INIT( {} );
	uint32_t primitiveCount ORRA_EDITOR_INIT( 0u );
	EditorFloat2 pickPixelXY ORRA_EDITOR_INIT( {} );
	EditorUShort2 viewportDims ORRA_EDITOR_INIT( {} );
	uint32_t flags ORRA_EDITOR_INIT( 0u );
};
static_assert( sizeof( EditorMat4 ) == 64u, "EditorMat4 ABI must be 64 bytes" );
static_assert( sizeof( EditorFloat2 ) == 8u, "EditorFloat2 ABI must be 8 bytes" );
static_assert( sizeof( EditorUShort2 ) == 4u, "EditorUShort2 ABI must be 4 bytes" );
static_assert( sizeof( IdPickUniforms ) == 96u, "IdPickUniforms ABI must be 96 bytes" );

// GPU nearest-hit ID-buffer pick result (16 B).
struct IdPickResultGpu {
	uint32_t hitEntityId ORRA_EDITOR_INIT( 0u );
	uint32_t hitSubPartId ORRA_EDITOR_INIT( 0u );
	float hitDepthZ ORRA_EDITOR_INIT( 0.0f );
	uint32_t hitValid ORRA_EDITOR_INIT( 0u );
};
static_assert( sizeof( IdPickResultGpu ) == 16u, "IdPickResultGpu ABI must be 16 bytes" );

// Multi-user Hybrid Logical Clock (HLC) timestamp with total strict order (16 B).
struct HybridLogicalClock {
	uint64_t physicalTimeMs ORRA_EDITOR_INIT( 0ull );
	uint32_t logicalCounter ORRA_EDITOR_INIT( 0u );
	uint32_t peerId ORRA_EDITOR_INIT( 0u );
#ifndef __METAL_VERSION__
	[[nodiscard]] constexpr auto operator<=>( const HybridLogicalClock& ) const noexcept = default;
	[[nodiscard]] constexpr bool operator==( const HybridLogicalClock& ) const noexcept = default;
#endif
};
static_assert( sizeof( HybridLogicalClock ) == 16u, "HybridLogicalClock ABI must be 16 bytes" );

// ============================================================================
// Portable C++20 / Metal 3.1 Ray Unprojection & Pick Intersection Math
// ============================================================================

ORRA_EDITOR_NODISCARD inline EditorPackedFloat3 editorMakePackedFloat3( float x, float y,
																		float z ) ORRA_EDITOR_NOEXCEPT {
	EditorPackedFloat3 out;
	out.x = x;
	out.y = y;
	out.z = z;
	return out;
}

ORRA_EDITOR_NODISCARD inline EditorFloat3 editorMakeFloat3( float x, float y, float z ) ORRA_EDITOR_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

ORRA_EDITOR_NODISCARD inline EditorFloat4 editorMakeFloat4( float x, float y, float z,
															float w ) ORRA_EDITOR_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::float4( x, y, z, w );
#else
	return simd_make_float4( x, y, z, w );
#endif
}

ORRA_EDITOR_NODISCARD inline EditorFloat4 editorMulMat4Vec4( EditorMat4 m, EditorFloat4 v ) ORRA_EDITOR_NOEXCEPT {
#ifdef __METAL_VERSION__
	return m * v;
#else
	return simd_mul( m, v );
#endif
}

ORRA_EDITOR_NODISCARD inline float editorDot3( EditorFloat3 a, EditorFloat3 b ) ORRA_EDITOR_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::dot( a, b );
#else
	return simd_dot( a, b );
#endif
}

ORRA_EDITOR_NODISCARD inline EditorFloat3 editorCross3( EditorFloat3 a, EditorFloat3 b ) ORRA_EDITOR_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::cross( a, b );
#else
	return simd_cross( a, b );
#endif
}

ORRA_EDITOR_NODISCARD inline float editorLength3( EditorFloat3 v ) ORRA_EDITOR_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::length( v );
#else
	return simd_length( v );
#endif
}

ORRA_EDITOR_NODISCARD inline float editorSqrt( float v ) ORRA_EDITOR_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::sqrt( v );
#else
	return std::sqrt( v );
#endif
}

ORRA_EDITOR_NODISCARD inline float editorFabs( float v ) ORRA_EDITOR_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::fabs( v );
#else
	return std::fabs( v );
#endif
}

ORRA_EDITOR_NODISCARD inline bool editorIsFinite( float v ) ORRA_EDITOR_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::isfinite( v );
#else
	return std::isfinite( v );
#endif
}

ORRA_EDITOR_NODISCARD inline bool editorIsFinite3( EditorFloat3 v ) ORRA_EDITOR_NOEXCEPT {
	return editorIsFinite( v.x ) && editorIsFinite( v.y ) && editorIsFinite( v.z );
}

ORRA_EDITOR_NODISCARD inline uint32_t editorFloatToBits( float v ) ORRA_EDITOR_NOEXCEPT {
#ifdef __METAL_VERSION__
	return as_type<uint32_t>( v );
#else
	return std::bit_cast<uint32_t>( v );
#endif
}

ORRA_EDITOR_NODISCARD inline float editorBitsToFloat( uint32_t bits ) ORRA_EDITOR_NOEXCEPT {
#ifdef __METAL_VERSION__
	return as_type<float>( bits );
#else
	return std::bit_cast<float>( bits );
#endif
}

// Encodes positive finite depth + optional gizmo overlay priority into a
// strictly monotonic sortable 32-bit unsigned atomic key (< kEditorPickNoHitKey).
ORRA_EDITOR_NODISCARD inline uint32_t editorEncodePickDepthKey( float positiveDepth, uint32_t primFlags,
																uint32_t uniformFlags ) ORRA_EDITOR_NOEXCEPT {
	const uint32_t rawBits = editorFloatToBits( positiveDepth ) & kEditorPickDepthBitsMask;
	const bool gizmoPriority = ( uniformFlags & kIdPickFlagGizmoPriority ) != 0u;
	const bool isGizmo = ( primFlags & kPickFlagGizmoOverlay ) != 0u;
	if ( gizmoPriority && !isGizmo ) {
		return rawBits | kEditorPickNonGizmoPriorityBit;
	}
	return rawBits;
}

ORRA_EDITOR_NODISCARD inline float editorDecodePickDepthKey( uint32_t key ) ORRA_EDITOR_NOEXCEPT {
	return editorBitsToFloat( key & kEditorPickDepthBitsMask );
}

// Reconstructs world-space pick ray from viewport pixel coordinates & invViewProj.
// Automatically handles Standard-Z, Finite Reversed-Z, Infinite Reversed-Z, and Orthographic cameras.
ORRA_EDITOR_NODISCARD inline bool editorUnprojectPickRay( IdPickUniforms u,
														  ORRA_EDITOR_THREAD EditorFloat3& outOrigin,
														  ORRA_EDITOR_THREAD EditorFloat3& outDir )
	ORRA_EDITOR_NOEXCEPT {
	const float vpW = static_cast<float>( u.viewportDims.x );
	const float vpH = static_cast<float>( u.viewportDims.y );
	if ( vpW < 1.0f || vpH < 1.0f ) {
		return false;
	}
	if ( !editorIsFinite( u.pickPixelXY.x ) || !editorIsFinite( u.pickPixelXY.y ) ) {
		return false;
	}

	const float ndcX = ( u.pickPixelXY.x / vpW ) * 2.0f - 1.0f;
	const float ndcY = 1.0f - ( u.pickPixelXY.y / vpH ) * 2.0f;
	const bool isOrtho = ( u.flags & kIdPickFlagOrthographic ) != 0u;

	const float zA = isOrtho ? 0.0f : 0.25f;
	const float zB = isOrtho ? 1.0f : 0.75f;
	const EditorFloat4 h0 = editorMulMat4Vec4( u.invViewProj, editorMakeFloat4( ndcX, ndcY, zA, 1.0f ) );
	const EditorFloat4 h1 = editorMulMat4Vec4( u.invViewProj, editorMakeFloat4( ndcX, ndcY, zB, 1.0f ) );
	if ( editorFabs( h0.w ) <= kEditorRayEps || editorFabs( h1.w ) <= kEditorRayEps ) {
		return false;
	}

	const float invW0 = 1.0f / h0.w;
	const float invW1 = 1.0f / h1.w;
	const EditorFloat3 p0 = editorMakeFloat3( h0.x * invW0, h0.y * invW0, h0.z * invW0 );
	const EditorFloat3 p1 = editorMakeFloat3( h1.x * invW1, h1.y * invW1, h1.z * invW1 );
	if ( !editorIsFinite3( p0 ) || !editorIsFinite3( p1 ) ) {
		return false;
	}

	if ( isOrtho ) {
		const EditorFloat3 seg = p1 - p0;
		const float segLen = editorLength3( seg );
		if ( segLen <= kEditorRayEps ) {
			return false;
		}
		// Orient orthographic ray along right-handed camera forward (Up x Right) so
		// BOTH Standard-Z (z=0 near) and Reversed-Z (z=1 near) start on the near plane,
		// even for symmetric near/far bounds like [-50, +50].
		const EditorFloat4 hRight =
			editorMulMat4Vec4( u.invViewProj, editorMakeFloat4( ndcX + 1.0f, ndcY, zA, 1.0f ) );
		const EditorFloat4 hUp =
			editorMulMat4Vec4( u.invViewProj, editorMakeFloat4( ndcX, ndcY + 1.0f, zA, 1.0f ) );
		bool p0IsNear = true;
		if ( editorFabs( hRight.w ) > kEditorRayEps && editorFabs( hUp.w ) > kEditorRayEps ) {
			const float invWR = 1.0f / hRight.w;
			const float invWU = 1.0f / hUp.w;
			const EditorFloat3 pRight = editorMakeFloat3( hRight.x * invWR, hRight.y * invWR, hRight.z * invWR );
			const EditorFloat3 pUp = editorMakeFloat3( hUp.x * invWU, hUp.y * invWU, hUp.z * invWU );
			if ( editorIsFinite3( pRight ) && editorIsFinite3( pUp ) ) {
				const EditorFloat3 camFwd = editorCross3( pUp - p0, pRight - p0 );
				p0IsNear = ( editorDot3( seg, camFwd ) >= 0.0f );
			}
		}
		const EditorFloat3 nearPt = p0IsNear ? p0 : p1;
		const EditorFloat3 farPt = p0IsNear ? p1 : p0;
		outOrigin = nearPt;
		outDir = ( farPt - nearPt ) * ( 1.0f / segLen );
		return editorIsFinite3( outOrigin ) && editorIsFinite3( outDir );
	}

	const EditorFloat3 camPos = editorMakeFloat3( u.cameraPos.x, u.cameraPos.y, u.cameraPos.z );
	if ( !editorIsFinite3( camPos ) ) {
		return false;
	}

	const EditorFloat3 d0 = p0 - camPos;
	const EditorFloat3 d1 = p1 - camPos;
	const float distSq0 = editorDot3( d0, d0 );
	const float distSq1 = editorDot3( d1, d1 );
	const EditorFloat3 nearPt = ( distSq1 >= distSq0 ) ? p0 : p1;
	const EditorFloat3 farPt = ( distSq1 >= distSq0 ) ? p1 : p0;
	const EditorFloat3 rayVec = farPt - nearPt;
	const float rayLen = editorLength3( rayVec );
	if ( rayLen <= kEditorRayEps ) {
		return false;
	}

	outOrigin = camPos;
	outDir = rayVec * ( 1.0f / rayLen );
	return editorIsFinite3( outOrigin ) && editorIsFinite3( outDir );
}

// Analytical ray-sphere intersection respecting primitive visibility & lock flags.
ORRA_EDITOR_NODISCARD inline bool editorIntersectRayPrimitive( EditorFloat3 rayOrigin, EditorFloat3 rayDir,
															   PickablePrimitiveGpu prim, uint32_t uniformFlags,
															   ORRA_EDITOR_THREAD float& outHitDepth )
	ORRA_EDITOR_NOEXCEPT {
	if ( ( prim.flags & kPickFlagHidden ) != 0u ) {
		return false;
	}
	if ( ( uniformFlags & kIdPickFlagIgnoreLocked ) != 0u && ( prim.flags & kPickFlagLocked ) != 0u ) {
		return false;
	}
	if ( !editorIsFinite( prim.radiusM ) || prim.radiusM <= 0.0f || !editorIsFinite3( prim.worldCenter ) ) {
		return false;
	}

	// Precision-preserving ray-sphere intersection (Ray Tracing Gems Ch. 7):
	// compute perpendicular distance to ray line BEFORE taking discriminant to prevent
	// b^2 - c catastrophic cancellation at large camera-to-sphere distances.
	const EditorFloat3 toCenter = prim.worldCenter - rayOrigin;
	const float tClosest = editorDot3( toCenter, rayDir );
	const EditorFloat3 perp = toCenter - rayDir * tClosest;
	const float perpDistSq = editorDot3( perp, perp );
	const float disc = prim.radiusM * prim.radiusM - perpDistSq;
	if ( !editorIsFinite( disc ) || disc < 0.0f ) {
		return false;
	}

	const float halfChord = editorSqrt( disc );
	const float tEnter = tClosest - halfChord;
	const float tExit = tClosest + halfChord;
	if ( !editorIsFinite( tExit ) || tExit <= 0.0f ) {
		return false;
	}

	const float tHit = ( tEnter > 0.0f ) ? tEnter : kEditorInsideHitMinDepthM;
	if ( !editorIsFinite( tHit ) || tHit <= 0.0f ) {
		return false;
	}

	outHitDepth = tHit;
	return true;
}

} // namespace editor
} // namespace tools
} // namespace engine

#endif // ORRA_ENGINE_TOOLS_EDITOR_SCENE_EDITOR_AND_PREFAB_CORE_H
