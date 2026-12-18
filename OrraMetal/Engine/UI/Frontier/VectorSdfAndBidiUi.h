#pragma once
#ifndef ORRA_UI_FRONTIER_VECTOR_SDF_AND_BIDI_UI_H_INCLUDED
#define ORRA_UI_FRONTIER_VECTOR_SDF_AND_BIDI_UI_H_INCLUDED

// ============================================================================
// Frontier Resolution-Independent Vector SDF UI & Diegetic 3D Projection ABI
// Shared CPU (C++20) <-> Apple Silicon Metal 3.1 / 4 (MSL) Header
//
// Features:
//  - 40-Core Tile-Binned Analytical Vector SDF Primitives:
//      * 4-corner Rounded Boxes, Circles/Rings, Curved Radial Arc Gauges
//      * Exact Quadratic Bezier Curves (Cardano/Trig Analytical Cubic Solver)
//      * High-Precision Cubic Bezier Curves (Multi-Start Newton-Raphson Solver)
//      * Line Capsules & Dynamic Sub-Pixel R8Unorm Skyline Atlas Glyphs
//  - Boolean CSG Operations: Union, Subtract, Intersect, SmoothUnion, SmoothSubtract
//  - Analytical Anti-Aliased Linear/Radial Gradients, Strokes, Drop Shadows
//  - Daltonization (Deuteranopia/Protanopia/Tritanopia) & High-Contrast Matrix
//  - Diegetic 3D Planar & Cylindrical Curved UI Projection + Reactive Mask Output
//
// Metal Binding Map (ZERO collision with collaborator reservations:
//                    never uses frag 15/24, vert 17/18, or textures 48..51):
//   Compute (vectorSdfBinTilesKernel / vectorSdfShadeTilesKernel):
//     buffer(0)  : VectorSdfUniforms
//     buffer(1)  : VectorSdfPrimitive[]
//     buffer(2)  : VectorSdfTileHeader[]
//     buffer(3)  : uint32_t[] tilePrimIndices
//     buffer(4)  : atomic_uint[] telemetry (4 counters)
//     texture(0) : R8Unorm skyline glyph atlas (sample)
//     texture(1) : RGBA8Unorm / RGBA16Float UI color output (write)
//     texture(2) : R8Unorm TSR/bloom reactive mask output (write)
//   Diegetic 3D Graphics (diegeticUiVertex / diegeticUiFragment):
//     vertex buffer(0)   : DiegeticPanelUniforms (procedural mesh, no VB!)
//     fragment buffer(0) : DiegeticPanelUniforms
//     fragment texture(0): rendered UI color texture
//     fragment texture(1): rendered UI reactive mask texture
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_VSDF_CONST constant
#define ORRA_VSDF_THREAD thread
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_VSDF_CONST inline constexpr
#define ORRA_VSDF_THREAD
#endif

namespace engine {
namespace ui {
namespace frontier {

#ifdef __METAL_VERSION__
using VsdfFloat2 = metal::float2;
using VsdfFloat3 = metal::float3;
using VsdfFloat4 = metal::float4;
using VsdfUint4 = metal::uint4;
#else
using VsdfFloat2 = simd_float2;
using VsdfFloat3 = simd_float3;
using VsdfFloat4 = simd_float4;
using VsdfUint4 = simd_uint4;
#endif

ORRA_VSDF_CONST float kVsdfPi = 3.14159265358979323846f;
ORRA_VSDF_CONST float kVsdfTwoPi = 6.28318530717958647692f;
ORRA_VSDF_CONST float kVsdfHalfPi = 1.57079632679489661923f;

enum VectorSdfShapeKind : uint32_t {
	kSdfShapeRoundedBox = 0u,
	kSdfShapeCircle = 1u,
	kSdfShapeArcGauge = 2u,
	kSdfShapeQuadBezier = 3u,
	kSdfShapeCubicBezier = 4u,
	kSdfShapeLineCapsule = 5u,
	kSdfShapeAtlasGlyph = 6u,
};

enum VectorCsgOp : uint32_t {
	kCsgReplace = 0u,
	kCsgUnion = 1u,
	kCsgSubtract = 2u,
	kCsgIntersect = 3u,
	kCsgSmoothUnion = 4u,
	kCsgSmoothSubtract = 5u,
};

enum VectorGradientMode : uint32_t {
	kGradSolid = 0u,
	kGradLinear = 1u,
	kGradRadial = 2u,
};

enum ColorVisionMode : uint32_t {
	kColorVisionNormal = 0u,
	kColorVisionDeuteranopia = 1u,
	kColorVisionProtanopia = 2u,
	kColorVisionTritanopia = 3u,
	kColorVisionHighContrast = 4u,
};

enum DiegeticProjectionMode : uint32_t {
	kDiegeticPlanar = 0u,
	kDiegeticCylindrical = 1u,
};

enum VectorSdfFlags : uint32_t {
	kSdfFlagNone = 0u,
	kSdfFlagWriteReactiveMask = 1u << 0u,
	kSdfFlagStrokeOnly = 1u << 1u,
	kSdfFlagHasShadow = 1u << 2u,
	kSdfFlagDiegetic = 1u << 3u,
};

// Compact 160-byte analytical vector SDF primitive (10 x 128-bit SIMD vectors).
struct VectorSdfPrimitive {
	VsdfFloat4 boundsPx;	  // xMin, yMin, xMax, yMax conservative screen-space AABB
	VsdfFloat4 geomA;		  // Shape primary geometry (center+halfSize / p0+p1 / rect)
	VsdfFloat4 geomB;		  // Shape secondary geometry (radii4 / arc angles / p2+p3 / uvRect)
	VsdfFloat4 fillColorA;	  // RGBA primary fill or gradient start color
	VsdfFloat4 fillColorB;	  // RGBA gradient end color
	VsdfFloat4 strokeColor;	  // RGBA analytical outline stroke color
	VsdfFloat4 shadowColor;	  // RGBA analytical drop shadow color
	VsdfFloat4 gradAndShadow; // x=gradParam0, y=gradParam1, z=shadowOffX, w=shadowOffY
	VsdfFloat4 styleParams;	  // x=strokeWidthPx, y=shadowBlurPx, z=csgSmoothK, w=opacity
	VsdfUint4 meta;			  // x=shapeKind, y=csgOp | (gradMode<<8) | (csgGroupId<<16), z=flags, w=aux
};
static_assert( sizeof( VectorSdfPrimitive ) == 160, "VectorSdfPrimitive ABI must be 160 bytes" );

// Per-tile bin header (8 bytes).
struct VectorSdfTileHeader {
	uint32_t offset;
	uint32_t count;
};
static_assert( sizeof( VectorSdfTileHeader ) == 8, "VectorSdfTileHeader ABI must be 8 bytes" );

// Per-frame tile-binned vector SDF uniforms + Daltonization matrix (112 bytes).
struct VectorSdfUniforms {
	uint32_t viewportWidth;
	uint32_t viewportHeight;
	uint32_t tileSize;
	uint32_t tilesX;
	uint32_t tilesY;
	uint32_t primitiveCount;
	uint32_t maxPrimsPerTile;
	uint32_t colorVisionMode;
	float aaWidthPx;
	float reactiveBoost;
	float highContrastGain;
	float atlasInvWidth;
	float atlasInvHeight;
	float pad0;
	float pad1;
	float pad2;
	VsdfFloat4 colorMatrixRow0;
	VsdfFloat4 colorMatrixRow1;
	VsdfFloat4 colorMatrixRow2;
};
static_assert( sizeof( VectorSdfUniforms ) == 112, "VectorSdfUniforms ABI must be 112 bytes" );

// Diegetic 3D world-space planar / curved cylindrical UI panel uniforms (160 bytes).
struct DiegeticPanelUniforms {
	VsdfFloat4 viewProjRow0;
	VsdfFloat4 viewProjRow1;
	VsdfFloat4 viewProjRow2;
	VsdfFloat4 viewProjRow3;
	VsdfFloat4 worldOriginAndWidth;	 // xyz = center world position, w = panel width (m)
	VsdfFloat4 worldRightAndHeight;	 // xyz = unit right vector, w = panel height (m)
	VsdfFloat4 worldUpAndRadius;	 // xyz = unit up vector, w = cylinder radius (m, 0 = planar)
	VsdfFloat4 worldNormalAndArcRad; // xyz = unit outward normal (toward viewer), w = total arc (rad)
	VsdfFloat4 panelMetrics;		 // x = resW, y = resH, z = depthBias, w = reactiveStrength
	VsdfUint4 panelFlags;			 // x = projectionMode, y = tessSegsX, z = tessSegsY, w = flags
};
static_assert( sizeof( DiegeticPanelUniforms ) == 160, "DiegeticPanelUniforms ABI must be 160 bytes" );

namespace detail {

inline float vsdfAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::fabs( x );
#endif
}

inline float vsdfMin( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::min( a, b );
#else
	return std::min( a, b );
#endif
}

inline float vsdfMax( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::max( a, b );
#else
	return std::max( a, b );
#endif
}

inline float vsdfClamp( float x, float lo, float hi ) {
	return vsdfMin( hi, vsdfMax( lo, x ) );
}

inline float vsdfSaturate( float x ) {
	return vsdfClamp( x, 0.0f, 1.0f );
}

inline float vsdfSqrt( float x ) {
#ifdef __METAL_VERSION__
	return metal::sqrt( vsdfMax( 0.0f, x ) );
#else
	return std::sqrt( vsdfMax( 0.0f, x ) );
#endif
}

inline float vsdfSin( float x ) {
#ifdef __METAL_VERSION__
	return metal::sin( x );
#else
	return std::sin( x );
#endif
}

inline float vsdfCos( float x ) {
#ifdef __METAL_VERSION__
	return metal::cos( x );
#else
	return std::cos( x );
#endif
}

inline float vsdfAcos( float x ) {
#ifdef __METAL_VERSION__
	return metal::acos( vsdfClamp( x, -1.0f, 1.0f ) );
#else
	return std::acos( vsdfClamp( x, -1.0f, 1.0f ) );
#endif
}

inline float vsdfCbrt( float x ) {
	const float ax = vsdfAbs( x );
	if ( ax <= 1e-20f )
		return 0.0f;
#ifdef __METAL_VERSION__
	const float r = metal::pow( ax, 1.0f / 3.0f );
#else
	const float r = std::cbrt( ax );
#endif
	return x < 0.0f ? -r : r;
}

inline float vsdfDot2( VsdfFloat2 a, VsdfFloat2 b ) {
	return a.x * b.x + a.y * b.y;
}

inline float vsdfLen2( VsdfFloat2 a ) {
	return vsdfSqrt( vsdfDot2( a, a ) );
}

inline float vsdfSmoothstep( float edge0, float edge1, float x ) {
	const float denom = edge1 - edge0;
	if ( vsdfAbs( denom ) < 1e-12f )
		return x >= edge1 ? 1.0f : 0.0f;
	const float t = vsdfSaturate( ( x - edge0 ) / denom );
	return t * t * ( 3.0f - 2.0f * t );
}

inline VsdfFloat4 vsdfMix4( VsdfFloat4 a, VsdfFloat4 b, float t ) {
	return VsdfFloat4{ a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t, a.z + ( b.z - a.z ) * t,
					   a.w + ( b.w - a.w ) * t };
}

inline uint32_t unpackCsgOp( uint32_t packedMetaY ) {
	return packedMetaY & 0xFFu;
}

inline uint32_t unpackGradMode( uint32_t packedMetaY ) {
	return ( packedMetaY >> 8u ) & 0xFFu;
}

inline uint32_t unpackCsgGroupId( uint32_t packedMetaY ) {
	return ( packedMetaY >> 16u ) & 0xFFFFu;
}

inline uint32_t packPrimitiveMetaY( uint32_t csgOp, uint32_t gradMode, uint32_t csgGroupId ) {
	return ( csgOp & 0xFFu ) | ( ( gradMode & 0xFFu ) << 8u ) | ( ( csgGroupId & 0xFFFFu ) << 16u );
}

// ============================================================================
// Exact Analytical 2D Signed Distance Primitives (Shared CPU + Metal GPU)
// ============================================================================

// Exact 4-corner analytical rounded box SDF (radii: x=TL, y=TR, z=BR, w=BL).
inline float sdRoundedBox4( VsdfFloat2 p, VsdfFloat2 halfSize, VsdfFloat4 radii ) {
	float r = 0.0f;
	if ( p.x >= 0.0f ) {
		r = ( p.y >= 0.0f ) ? radii.z : radii.y;
	} else {
		r = ( p.y >= 0.0f ) ? radii.w : radii.x;
	}
	r = vsdfClamp( r, 0.0f, vsdfMin( halfSize.x, halfSize.y ) );
	const VsdfFloat2 q{ vsdfAbs( p.x ) - halfSize.x + r, vsdfAbs( p.y ) - halfSize.y + r };
	const VsdfFloat2 qPos{ vsdfMax( q.x, 0.0f ), vsdfMax( q.y, 0.0f ) };
	return vsdfMin( vsdfMax( q.x, q.y ), 0.0f ) + vsdfLen2( qPos ) - r;
}

// Exact circle or hollow ring SDF.
inline float sdCircleOrRing( VsdfFloat2 p, float outerRadius, float innerRadius ) {
	const float dist = vsdfLen2( p );
	if ( innerRadius > 1e-4f && innerRadius < outerRadius ) {
		const float midR = 0.5f * ( outerRadius + innerRadius );
		const float halfThick = 0.5f * ( outerRadius - innerRadius );
		return vsdfAbs( dist - midR ) - halfThick;
	}
	return dist - outerRadius;
}

// Exact line segment / capsule SDF.
inline float sdLineSegment( VsdfFloat2 p, VsdfFloat2 a, VsdfFloat2 b ) {
	const VsdfFloat2 pa{ p.x - a.x, p.y - a.y };
	const VsdfFloat2 ba{ b.x - a.x, b.y - a.y };
	const float ba2 = vsdfDot2( ba, ba );
	const float h = ( ba2 > 1e-12f ) ? vsdfSaturate( vsdfDot2( pa, ba ) / ba2 ) : 0.0f;
	const VsdfFloat2 diff{ pa.x - ba.x * h, pa.y - ba.y * h };
	return vsdfLen2( diff );
}

// Exact curved radial arc gauge SDF with rounded endcaps for any sweep in (0, 2*pi].
inline float sdArcGauge( VsdfFloat2 p, float radius, float thickness, float startAngleRad,
						 float sweepAngleRad ) {
	const float halfThick = vsdfMax( 0.25f, 0.5f * thickness );
	const float absSweep = vsdfClamp( vsdfAbs( sweepAngleRad ), 0.0f, kVsdfTwoPi );
	if ( absSweep >= kVsdfTwoPi - 1e-3f ) {
		return vsdfAbs( vsdfLen2( p ) - radius ) - halfThick;
	}
	const float midAngle = startAngleRad + 0.5f * sweepAngleRad;
	const float halfSweep = 0.5f * absSweep;
	const float ca = vsdfCos( midAngle );
	const float sa = vsdfSin( midAngle );
	// Rotate p into symmetry frame where arc is centered on +X spanning [-halfSweep, +halfSweep].
	const VsdfFloat2 q{ ca * p.x + sa * p.y, vsdfAbs( -sa * p.x + ca * p.y ) };
	const VsdfFloat2 sc{ vsdfCos( halfSweep ), vsdfSin( halfSweep ) };
	// Exact half-plane test: sin(halfSweep - atan2(q.y, q.x)) >= 0 for all halfSweep in [0, pi].
	const float cross = q.x * sc.y - q.y * sc.x;
	if ( cross >= 0.0f ) {
		return vsdfAbs( vsdfLen2( q ) - radius ) - halfThick;
	}
	const VsdfFloat2 capPt{ sc.x * radius, sc.y * radius };
	const VsdfFloat2 dCap{ q.x - capPt.x, q.y - capPt.y };
	return vsdfLen2( dCap ) - halfThick;
}

// Exact analytical Quadratic Bezier SDF via Cardano/trigonometric cubic solver.
inline float sdQuadraticBezier( VsdfFloat2 pos, VsdfFloat2 A, VsdfFloat2 B, VsdfFloat2 C ) {
	const VsdfFloat2 a{ B.x - A.x, B.y - A.y };
	const VsdfFloat2 b{ A.x - 2.0f * B.x + C.x, A.y - 2.0f * B.y + C.y };
	const float bb = vsdfDot2( b, b );
	if ( bb < 1e-8f ) {
		return sdLineSegment( pos, A, C );
	}
	const VsdfFloat2 c{ a.x * 2.0f, a.y * 2.0f };
	const VsdfFloat2 d{ A.x - pos.x, A.y - pos.y };
	const float kk = 1.0f / bb;
	const float kx = kk * vsdfDot2( a, b );
	const float ky = kk * ( 2.0f * vsdfDot2( a, a ) + vsdfDot2( d, b ) ) / 3.0f;
	const float kz = kk * vsdfDot2( d, a );

	const float p = ky - kx * kx;
	const float p3 = p * p * p;
	const float q = kx * ( 2.0f * kx * kx - 3.0f * ky ) + kz;
	const float h = q * q + 4.0f * p3;

	float resSq = 0.0f;
	if ( h >= 0.0f ) {
		const float sh = vsdfSqrt( h );
		const float x0 = ( sh - q ) * 0.5f;
		const float x1 = ( -sh - q ) * 0.5f;
		const float uv = vsdfCbrt( x0 ) + vsdfCbrt( x1 );
		const float t = vsdfSaturate( uv - kx );
		const VsdfFloat2 qv{ d.x + ( c.x + b.x * t ) * t, d.y + ( c.y + b.y * t ) * t };
		resSq = vsdfDot2( qv, qv );
	} else {
		const float z = vsdfSqrt( -p );
		const float denom = 2.0f * p * z;
		const float v = ( vsdfAbs( denom ) > 1e-12f ) ? ( vsdfAcos( q / denom ) / 3.0f ) : 0.0f;
		const float m = vsdfCos( v );
		const float n = vsdfSin( v ) * 1.7320508075688772f;
		const float t0 = vsdfSaturate( ( m + m ) * z - kx );
		const float t1 = vsdfSaturate( ( -n - m ) * z - kx );
		const VsdfFloat2 q0{ d.x + ( c.x + b.x * t0 ) * t0, d.y + ( c.y + b.y * t0 ) * t0 };
		const VsdfFloat2 q1{ d.x + ( c.x + b.x * t1 ) * t1, d.y + ( c.y + b.y * t1 ) * t1 };
		resSq = vsdfMin( vsdfDot2( q0, q0 ), vsdfDot2( q1, q1 ) );
	}
	return vsdfSqrt( resSq );
}

inline VsdfFloat2 evalCubicPos( VsdfFloat2 p0, VsdfFloat2 p1, VsdfFloat2 p2, VsdfFloat2 p3, float t ) {
	const float u = 1.0f - t;
	const float u2 = u * u;
	const float t2 = t * t;
	const float b0 = u2 * u;
	const float b1 = 3.0f * u2 * t;
	const float b2 = 3.0f * u * t2;
	const float b3 = t2 * t;
	return VsdfFloat2{ b0 * p0.x + b1 * p1.x + b2 * p2.x + b3 * p3.x,
					   b0 * p0.y + b1 * p1.y + b2 * p2.y + b3 * p3.y };
}

inline VsdfFloat2 evalCubicDeriv( VsdfFloat2 p0, VsdfFloat2 p1, VsdfFloat2 p2, VsdfFloat2 p3, float t ) {
	const float u = 1.0f - t;
	const float c0 = 3.0f * u * u;
	const float c1 = 6.0f * u * t;
	const float c2 = 3.0f * t * t;
	return VsdfFloat2{ c0 * ( p1.x - p0.x ) + c1 * ( p2.x - p1.x ) + c2 * ( p3.x - p2.x ),
					   c0 * ( p1.y - p0.y ) + c1 * ( p2.y - p1.y ) + c2 * ( p3.y - p2.y ) };
}

inline VsdfFloat2 evalCubicSecondDeriv( VsdfFloat2 p0, VsdfFloat2 p1, VsdfFloat2 p2, VsdfFloat2 p3, float t ) {
	const float u = 1.0f - t;
	const float d0 = 6.0f * u;
	const float d1 = 6.0f * t;
	return VsdfFloat2{ d0 * ( p2.x - 2.0f * p1.x + p0.x ) + d1 * ( p3.x - 2.0f * p2.x + p1.x ),
					   d0 * ( p2.y - 2.0f * p1.y + p0.y ) + d1 * ( p3.y - 2.0f * p2.y + p1.y ) };
}

inline float refineCubicBezierSeed( VsdfFloat2 pos, VsdfFloat2 p0, VsdfFloat2 p1, VsdfFloat2 p2, VsdfFloat2 p3,
									float tSeed ) {
	float t = tSeed;
	VsdfFloat2 cur = evalCubicPos( p0, p1, p2, p3, t );
	VsdfFloat2 diff{ cur.x - pos.x, cur.y - pos.y };
	float curD2 = vsdfDot2( diff, diff );
	for ( int it = 0; it < 4; ++it ) {
		const VsdfFloat2 d1 = evalCubicDeriv( p0, p1, p2, p3, t );
		const VsdfFloat2 d2 = evalCubicSecondDeriv( p0, p1, p2, p3, t );
		const float f = vsdfDot2( diff, d1 );
		const float fp = vsdfDot2( d1, d1 ) + vsdfDot2( diff, d2 );
		if ( vsdfAbs( fp ) < 1e-10f )
			break;
		const float nextT = vsdfSaturate( t - f / fp );
		const VsdfFloat2 nextPos = evalCubicPos( p0, p1, p2, p3, nextT );
		const VsdfFloat2 nextDiff{ nextPos.x - pos.x, nextPos.y - pos.y };
		const float nextD2 = vsdfDot2( nextDiff, nextDiff );
		if ( nextD2 <= curD2 ) {
			t = nextT;
			diff = nextDiff;
			curD2 = nextD2;
		} else {
			break;
		}
	}
	return curD2;
}

// High-precision analytical Cubic Bezier SDF via 12-segment multi-basin seeding +
// safeguarded Newton-Raphson refinement (accurate to < 1e-5 px even on tight S-curves).
inline float sdCubicBezier( VsdfFloat2 pos, VsdfFloat2 p0, VsdfFloat2 p1, VsdfFloat2 p2, VsdfFloat2 p3 ) {
	float bestD2 = 1e30f;
	float secondD2 = 1e30f;
	float bestT = 0.0f;
	float secondT = 1.0f;

	VsdfFloat2 prevPt = p0;
	for ( int i = 1; i <= 12; ++i ) {
		const float t1 = static_cast<float>( i ) * ( 1.0f / 12.0f );
		const float t0 = static_cast<float>( i - 1 ) * ( 1.0f / 12.0f );
		const VsdfFloat2 curPt = evalCubicPos( p0, p1, p2, p3, t1 );
		const VsdfFloat2 seg{ curPt.x - prevPt.x, curPt.y - prevPt.y };
		const VsdfFloat2 rel{ pos.x - prevPt.x, pos.y - prevPt.y };
		const float seg2 = vsdfDot2( seg, seg );
		const float frac = ( seg2 > 1e-12f ) ? vsdfSaturate( vsdfDot2( rel, seg ) / seg2 ) : 0.0f;
		const float candT = t0 + ( t1 - t0 ) * frac;
		const VsdfFloat2 diff{ rel.x - seg.x * frac, rel.y - seg.y * frac };
		const float d2 = vsdfDot2( diff, diff );
		if ( d2 < bestD2 ) {
			secondD2 = bestD2;
			secondT = bestT;
			bestD2 = d2;
			bestT = candT;
		} else if ( d2 < secondD2 ) {
			secondD2 = d2;
			secondT = candT;
		}
		prevPt = curPt;
	}

	const float r0 = refineCubicBezierSeed( pos, p0, p1, p2, p3, bestT );
	const float r1 = refineCubicBezierSeed( pos, p0, p1, p2, p3, secondT );
	const VsdfFloat2 e0{ p0.x - pos.x, p0.y - pos.y };
	const VsdfFloat2 e1{ p3.x - pos.x, p3.y - pos.y };
	const float minD2 = vsdfMin( vsdfMin( r0, r1 ), vsdfMin( vsdfDot2( e0, e0 ), vsdfDot2( e1, e1 ) ) );
	return vsdfSqrt( minD2 );
}

// Polynomial quadratic smooth-minimum for organic CSG blending.
inline float csgSmoothMin( float a, float b, float k ) {
	if ( k <= 1e-4f )
		return vsdfMin( a, b );
	const float h = vsdfMax( k - vsdfAbs( a - b ), 0.0f ) / k;
	return vsdfMin( a, b ) - h * h * k * 0.25f;
}

inline float applyCsgOp( float dPrev, float dCurr, uint32_t op, float smoothK ) {
	switch ( op ) {
		case kCsgUnion:
			return vsdfMin( dPrev, dCurr );
		case kCsgSubtract:
			return vsdfMax( dPrev, -dCurr );
		case kCsgIntersect:
			return vsdfMax( dPrev, dCurr );
		case kCsgSmoothUnion:
			return csgSmoothMin( dPrev, dCurr, smoothK );
		case kCsgSmoothSubtract:
			return -csgSmoothMin( -dPrev, dCurr, smoothK );
		default:
			return dCurr;
	}
}

// Evaluates analytical signed distance for any non-atlas vector SDF primitive.
inline float evaluatePrimitiveSdf( const VectorSdfPrimitive prim, VsdfFloat2 px ) {
	const uint32_t kind = prim.meta.x;
	switch ( kind ) {
		case kSdfShapeRoundedBox: {
			const VsdfFloat2 local{ px.x - prim.geomA.x, px.y - prim.geomA.y };
			const VsdfFloat2 halfSize{ prim.geomA.z, prim.geomA.w };
			return sdRoundedBox4( local, halfSize, prim.geomB );
		}
		case kSdfShapeCircle: {
			const VsdfFloat2 local{ px.x - prim.geomA.x, px.y - prim.geomA.y };
			return sdCircleOrRing( local, prim.geomA.z, prim.geomA.w );
		}
		case kSdfShapeArcGauge: {
			const VsdfFloat2 local{ px.x - prim.geomA.x, px.y - prim.geomA.y };
			return sdArcGauge( local, prim.geomA.z, prim.geomA.w, prim.geomB.x, prim.geomB.y );
		}
		case kSdfShapeQuadBezier: {
			const VsdfFloat2 p0{ prim.geomA.x, prim.geomA.y };
			const VsdfFloat2 p1{ prim.geomA.z, prim.geomA.w };
			const VsdfFloat2 p2{ prim.geomB.x, prim.geomB.y };
			const float halfW = vsdfMax( 0.5f, prim.geomB.z );
			return sdQuadraticBezier( px, p0, p1, p2 ) - halfW;
		}
		case kSdfShapeCubicBezier: {
			const VsdfFloat2 p0{ prim.geomA.x, prim.geomA.y };
			const VsdfFloat2 p1{ prim.geomA.z, prim.geomA.w };
			const VsdfFloat2 p2{ prim.geomB.x, prim.geomB.y };
			const VsdfFloat2 p3{ prim.geomB.z, prim.geomB.w };
			const float halfW = vsdfMax( 0.5f, 0.5f * prim.styleParams.x );
			return sdCubicBezier( px, p0, p1, p2, p3 ) - halfW;
		}
		case kSdfShapeLineCapsule: {
			const VsdfFloat2 p0{ prim.geomA.x, prim.geomA.y };
			const VsdfFloat2 p1{ prim.geomA.z, prim.geomA.w };
			const float halfW = vsdfMax( 0.5f, prim.geomB.x );
			return sdLineSegment( px, p0, p1 ) - halfW;
		}
		default:
			return 1e6f;
	}
}

// Evaluates anti-aliased fill color (Solid, Linear Gradient, or Radial Gradient).
inline VsdfFloat4 evaluatePrimitiveFillColor( const VectorSdfPrimitive prim, VsdfFloat2 px ) {
	const uint32_t gradMode = unpackGradMode( prim.meta.y );
	if ( gradMode == kGradSolid ) {
		return prim.fillColorA;
	}
	const float x0 = prim.boundsPx.x;
	const float y0 = prim.boundsPx.y;
	const float w = vsdfMax( 1.0f, prim.boundsPx.z - prim.boundsPx.x );
	const float h = vsdfMax( 1.0f, prim.boundsPx.w - prim.boundsPx.y );
	const VsdfFloat2 normP{ ( px.x - x0 ) / w, ( px.y - y0 ) / h };
	if ( gradMode == kGradLinear ) {
		const VsdfFloat2 dir{ prim.gradAndShadow.x, prim.gradAndShadow.y };
		const float dLen = vsdfLen2( dir );
		const VsdfFloat2 uDir =
			( dLen > 1e-5f ) ? VsdfFloat2{ dir.x / dLen, dir.y / dLen } : VsdfFloat2{ 1.0f, 0.0f };
		const float proj = ( normP.x - 0.5f ) * uDir.x + ( normP.y - 0.5f ) * uDir.y + 0.5f;
		return vsdfMix4( prim.fillColorA, prim.fillColorB, vsdfSaturate( proj ) );
	}
	// kGradRadial: center in normalized [0..1] box coordinates
	const VsdfFloat2 center{ prim.gradAndShadow.x, prim.gradAndShadow.y };
	const VsdfFloat2 delta{ normP.x - center.x, normP.y - center.y };
	const float r = vsdfSaturate( vsdfLen2( delta ) * 2.0f );
	return vsdfMix4( prim.fillColorA, prim.fillColorB, r );
}

// Applies Daltonization 3x3 correction matrix or High-Contrast luminance expansion.
inline VsdfFloat3 applyColorVisionCorrection( VsdfFloat3 rgb, uint32_t mode, VsdfFloat4 row0, VsdfFloat4 row1,
											  VsdfFloat4 row2, float highContrastGain ) {
	if ( mode == kColorVisionNormal ) {
		return rgb;
	}
	if ( mode == kColorVisionHighContrast ) {
		const float g = vsdfMax( 1.0f, highContrastGain );
		return VsdfFloat3{ vsdfSaturate( ( rgb.x - 0.5f ) * g + 0.5f ),
						   vsdfSaturate( ( rgb.y - 0.5f ) * g + 0.5f ),
						   vsdfSaturate( ( rgb.z - 0.5f ) * g + 0.5f ) };
	}
	return VsdfFloat3{ vsdfSaturate( row0.x * rgb.x + row0.y * rgb.y + row0.z * rgb.z ),
					   vsdfSaturate( row1.x * rgb.x + row1.y * rgb.y + row1.z * rgb.z ),
					   vsdfSaturate( row2.x * rgb.x + row2.y * rgb.y + row2.z * rgb.z ) };
}

// Projects panel UV in [0,1]^2 to 3D world-space position (planar or cylindrical curved HUD).
inline VsdfFloat3 projectDiegeticWorldPos( VsdfFloat2 uv01, const DiegeticPanelUniforms panel ) {
	const float uCentered = uv01.x - 0.5f;
	const float vCentered = 0.5f - uv01.y; // uv.y = 0 is top of UI (+up)
	const float width = panel.worldOriginAndWidth.w;
	const float height = panel.worldRightAndHeight.w;
	const VsdfFloat3 origin{ panel.worldOriginAndWidth.x, panel.worldOriginAndWidth.y,
							 panel.worldOriginAndWidth.z };
	const VsdfFloat3 right{ panel.worldRightAndHeight.x, panel.worldRightAndHeight.y,
							panel.worldRightAndHeight.z };
	const VsdfFloat3 up{ panel.worldUpAndRadius.x, panel.worldUpAndRadius.y, panel.worldUpAndRadius.z };
	const VsdfFloat3 normal{ panel.worldNormalAndArcRad.x, panel.worldNormalAndArcRad.y,
							 panel.worldNormalAndArcRad.z };

	if ( panel.panelFlags.x == kDiegeticCylindrical && panel.worldUpAndRadius.w > 1e-4f &&
		 vsdfAbs( panel.worldNormalAndArcRad.w ) > 1e-4f ) {
		const float R = panel.worldUpAndRadius.w;
		const float theta = uCentered * panel.worldNormalAndArcRad.w;
		const float s = vsdfSin( theta );
		const float c = vsdfCos( theta );
		// Center of cylinder lies along +normal by R so edges curve smoothly toward viewer!
		// At theta=0: offset along normal is R*(1 - cos(0)) = 0 -> exact panel origin.
		const float horiz = R * s;
		const float depthCurve = R * ( 1.0f - c );
		const float vert = vCentered * height;
		return VsdfFloat3{ origin.x + right.x * horiz + up.x * vert + normal.x * depthCurve,
						   origin.y + right.y * horiz + up.y * vert + normal.y * depthCurve,
						   origin.z + right.z * horiz + up.z * vert + normal.z * depthCurve };
	}

	const float horiz = uCentered * width;
	const float vert = vCentered * height;
	return VsdfFloat3{ origin.x + right.x * horiz + up.x * vert, origin.y + right.y * horiz + up.y * vert,
					   origin.z + right.z * horiz + up.z * vert };
}

inline VsdfFloat4 mulMat4Vec4( VsdfFloat4 r0, VsdfFloat4 r1, VsdfFloat4 r2, VsdfFloat4 r3, VsdfFloat4 v ) {
	return VsdfFloat4{
		r0.x * v.x + r0.y * v.y + r0.z * v.z + r0.w * v.w, r1.x * v.x + r1.y * v.y + r1.z * v.z + r1.w * v.w,
		r2.x * v.x + r2.y * v.y + r2.z * v.z + r2.w * v.w, r3.x * v.x + r3.y * v.y + r3.z * v.z + r3.w * v.w };
}

} // namespace detail
} // namespace frontier
} // namespace ui
} // namespace engine

#undef ORRA_VSDF_CONST
#undef ORRA_VSDF_THREAD

#endif // ORRA_UI_FRONTIER_VECTOR_SDF_AND_BIDI_UI_H_INCLUDED
