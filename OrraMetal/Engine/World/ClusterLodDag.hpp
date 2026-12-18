#pragma once

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/World/ClusterLodDag.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <queue>
#include <simd/simd.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::world {

// ============================================================================
// Mirrored Config Schema (Engine/Config/World/cluster_lod_dag_config.json)
// ============================================================================
struct ClusterLodDagConfig {
	uint32_t maxMeshletVertices = 64u;
	uint32_t maxMeshletTriangles = 126u;
	uint32_t groupMinChildren = 4u;
	uint32_t groupMaxChildren = 8u;
	uint32_t groupMaxMeshletBudget = 12u;
	float groupSimplifyRatio = 0.5f;
	uint32_t maxDagLevels = 8u;
	float minMonotonicErrorRatio = 1.25f;
	float qemUvSeamPenalty = 250.0f;
	float qemMaterialSeamPenalty = 500.0f;
	float qemNormalCreasePenalty = 150.0f;
	float qemMaxNormalFlipCos = 0.25f;
	float defaultErrorThresholdPx = 1.0f;
	float mainPassErrorBias = 1.0f;
	float shadowPassErrorBias = 2.5f;
	float giPassErrorBias = 4.0f;
	float crossFadeWidthRatio = 0.25f;
	uint32_t nodesPerStreamingPage = 32u;
	uint32_t impostorGridSize = 8u;
	uint32_t impostorCardTriangles = 6u;
	float impostorMinDistanceCm = 200000.0f;
	float impostorErrorScale = 2.0f;
	bool impostorHemisphereMode = true;
	uint32_t maxVisibleDraws = 65536u;
	uint32_t maxWorklistCapacity = 65536u;

	[[nodiscard]] static engine::core::ConfigResult<ClusterLodDagConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ClusterLodDagConfig cfg{};
		// Bounds reflect genuine hardware/ABI bitfield ceilings (e.g. uint8_t local index <= 256 verts,
		// 4-bit childCount <= 15, uint8_t impostor grid <= 255) so users can override defaults cleanly upward!
		cfg.maxMeshletVertices = r.requireUint( "max_meshlet_vertices", 3u, 256u );
		cfg.maxMeshletTriangles = r.requireUint( "max_meshlet_triangles", 1u, 1024u );
		cfg.groupMinChildren = r.requireUint( "group_min_children", 2u, kDagMaxChildrenPerNode );
		cfg.groupMaxChildren = r.requireUint( "group_max_children", 2u, kDagMaxChildrenPerNode );
		cfg.groupMaxMeshletBudget = r.requireUint( "group_max_meshlet_budget", 2u, 256u );
		cfg.groupSimplifyRatio = r.requireFloat( "group_simplify_ratio", 0.05f, 0.99f );
		cfg.maxDagLevels = r.requireUint( "max_dag_levels", 1u, 64u );
		cfg.minMonotonicErrorRatio = r.requireFloat( "min_monotonic_error_ratio", 1.001f, 32.0f );
		cfg.qemUvSeamPenalty = r.requireFloat( "qem_uv_seam_penalty", 0.0f, 1e9f );
		cfg.qemMaterialSeamPenalty = r.requireFloat( "qem_material_seam_penalty", 0.0f, 1e9f );
		cfg.qemNormalCreasePenalty = r.requireFloat( "qem_normal_crease_penalty", 0.0f, 1e9f );
		cfg.qemMaxNormalFlipCos = r.requireFloat( "qem_max_normal_flip_cos", -1.0f, 0.999f );
		cfg.defaultErrorThresholdPx = r.requireFloat( "default_error_threshold_px", 0.01f, 256.0f );
		cfg.mainPassErrorBias = r.requireFloat( "main_pass_error_bias", 0.05f, 256.0f );
		cfg.shadowPassErrorBias = r.requireFloat( "shadow_pass_error_bias", 0.05f, 256.0f );
		cfg.giPassErrorBias = r.requireFloat( "gi_pass_error_bias", 0.05f, 256.0f );
		cfg.crossFadeWidthRatio = r.requireFloat( "cross_fade_width_ratio", 0.0f, 8.0f );
		cfg.nodesPerStreamingPage = r.requireUint( "nodes_per_streaming_page", 1u, 1048576u );
		cfg.impostorGridSize = r.requireUint( "impostor_grid_size", 2u, 255u );
		cfg.impostorCardTriangles = r.requireUint( "impostor_card_triangles", 2u, 15u );
		cfg.impostorMinDistanceCm = r.requireFloat( "impostor_min_distance_cm", 100.0f, 1e9f );
		cfg.impostorErrorScale = r.requireFloat( "impostor_error_scale", 0.25f, 32.0f );
		cfg.impostorHemisphereMode = r.requireBool( "impostor_hemisphere_mode" );
		cfg.maxVisibleDraws = r.requireUint( "max_visible_draws", 1u, 16777216u );
		cfg.maxWorklistCapacity = r.requireUint( "max_worklist_capacity", 1u, 16777216u );

		if ( r.ok() && cfg.groupMinChildren > cfg.groupMaxChildren ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "group_min_children",
					"group_min_children must be <= group_max_children" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<ClusterLodDagConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<ClusterLodDagConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ClusterLodDagConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ClusterLodDagConfig>( "World/ClusterLodDag" );
	}
};

// ============================================================================
// Internal Math, Morton Coding, Bounding Sphere & Hash Helpers
// ============================================================================
namespace dag_internal {

inline uint64_t hashMix64( uint64_t h, uint64_t v ) noexcept {
	h ^= v;
	h *= 1099511628211ull;
	return h;
}

inline uint64_t hashQuantPosKey( simd_float3 p, float invEps ) noexcept {
	const int64_t ix = static_cast<int64_t>( std::llround( static_cast<double>( p.x ) * invEps ) );
	const int64_t iy = static_cast<int64_t>( std::llround( static_cast<double>( p.y ) * invEps ) );
	const int64_t iz = static_cast<int64_t>( std::llround( static_cast<double>( p.z ) * invEps ) );
	uint64_t h = 14695981039346656037ull;
	h = hashMix64( h, static_cast<uint64_t>( ix ) );
	h = hashMix64( h, static_cast<uint64_t>( iy ) );
	h = hashMix64( h, static_cast<uint64_t>( iz ) );
	h ^= h >> 33u;
	h *= 0xff51afd7ed558ccdull;
	h ^= h >> 33u;
	return h;
}

struct QuantPosKey {
	int64_t x = 0;
	int64_t y = 0;
	int64_t z = 0;

	static QuantPosKey fromPos( simd_float3 p, double invEps ) noexcept {
		return QuantPosKey{ static_cast<int64_t>( std::llround( static_cast<double>( p.x ) * invEps ) ),
							static_cast<int64_t>( std::llround( static_cast<double>( p.y ) * invEps ) ),
							static_cast<int64_t>( std::llround( static_cast<double>( p.z ) * invEps ) ) };
	}

	bool operator==( const QuantPosKey& ) const noexcept = default;
};

struct QuantPosKeyHash {
	size_t operator()( const QuantPosKey& k ) const noexcept {
		uint64_t h = 14695981039346656037ull;
		h = hashMix64( h, static_cast<uint64_t>( k.x ) );
		h = hashMix64( h, static_cast<uint64_t>( k.y ) );
		h = hashMix64( h, static_cast<uint64_t>( k.z ) );
		h ^= h >> 33u;
		h *= 0xff51afd7ed558ccdull;
		h ^= h >> 33u;
		return static_cast<size_t>( h );
	}
};

inline uint64_t packEdgeKey( uint32_t a, uint32_t b ) noexcept {
	const uint32_t lo = std::min( a, b );
	const uint32_t hi = std::max( a, b );
	return ( static_cast<uint64_t>( lo ) << 32u ) | static_cast<uint64_t>( hi );
}

inline uint32_t expandBits10( uint32_t v ) noexcept {
	v &= 0x3FFu;
	v = ( v | ( v << 16u ) ) & 0x030000FFu;
	v = ( v | ( v << 8u ) ) & 0x0300F00Fu;
	v = ( v | ( v << 4u ) ) & 0x030C30C3u;
	v = ( v | ( v << 2u ) ) & 0x09249249u;
	return v;
}

inline uint32_t morton3D( simd_float3 p, simd_float3 bmin, simd_float3 invExtent ) noexcept {
	const float nx = std::clamp( ( p.x - bmin.x ) * invExtent.x, 0.0f, 1.0f );
	const float ny = std::clamp( ( p.y - bmin.y ) * invExtent.y, 0.0f, 1.0f );
	const float nz = std::clamp( ( p.z - bmin.z ) * invExtent.z, 0.0f, 1.0f );
	const uint32_t ix = static_cast<uint32_t>( nx * 1023.0f );
	const uint32_t iy = static_cast<uint32_t>( ny * 1023.0f );
	const uint32_t iz = static_cast<uint32_t>( nz * 1023.0f );
	return expandBits10( ix ) | ( expandBits10( iy ) << 1u ) | ( expandBits10( iz ) << 2u );
}

// Ritter + exact enclosure refinement bounding sphere over 3D points.
inline simd_float4 computeBoundingSphere( std::span<const simd_float3> pts ) noexcept {
	if ( pts.empty() ) {
		return simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f };
	}
	simd_float3 bmin = pts[0];
	simd_float3 bmax = pts[0];
	for ( size_t i = 1u; i < pts.size(); ++i ) {
		bmin = simd_min( bmin, pts[i] );
		bmax = simd_max( bmax, pts[i] );
	}
	simd_float3 center = ( bmin + bmax ) * 0.5f;
	float radiusSq = 0.0f;
	for ( const auto& p : pts ) {
		radiusSq = std::max( radiusSq, simd_length_squared( p - center ) );
	}
	float radius = std::sqrt( radiusSq );
	// Two Ritter refinement passes tighten elongated meshes cleanly.
	for ( int pass = 0; pass < 2; ++pass ) {
		for ( const auto& p : pts ) {
			const simd_float3 d = p - center;
			const float distSq = simd_length_squared( d );
			if ( distSq > radius * radius ) {
				const float dist = std::sqrt( distSq );
				const float newRad = 0.5f * ( radius + dist );
				center += d * ( ( newRad - radius ) / dist );
				radius = newRad;
			}
		}
	}
	// Guarantee exact strict containment of every point.
	for ( const auto& p : pts ) {
		const float dist = simd_length( p - center );
		if ( dist > radius ) {
			radius = dist;
		}
	}
	return simd_float4{ center.x, center.y, center.z, radius + 1e-3f };
}

// Exact union sphere strictly containing every sphere in `spheres` (parentSphere ⊇ childSphere guaranteed!).
inline simd_float4 mergeBoundingSpheres( std::span<const simd_float4> spheres ) noexcept {
	if ( spheres.empty() ) {
		return simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f };
	}
	simd_float3 c = spheres[0].xyz;
	float r = spheres[0].w;
	for ( size_t i = 1u; i < spheres.size(); ++i ) {
		const simd_float3 ci = spheres[i].xyz;
		const float ri = spheres[i].w;
		const simd_float3 delta = ci - c;
		const float dist = simd_length( delta );
		if ( dist + ri <= r ) {
			continue;
		}
		if ( dist + r <= ri ) {
			c = ci;
			r = ri;
			continue;
		}
		const float newR = 0.5f * ( r + ri + dist );
		if ( dist > 1e-6f ) {
			c += delta * ( ( newR - r ) / dist );
		}
		r = newR;
	}
	// Final exact verification pass guarantees mathematical parentSphere ⊇ childSphere for ALL children!
	for ( const auto& s : spheres ) {
		const float needR = simd_length( s.xyz - c ) + s.w;
		if ( needR > r ) {
			r = needR;
		}
	}
	return simd_float4{ c.x, c.y, c.z, r + 1e-3f };
}

inline simd_float4 snapSphereToLattice( simd_float4 sphere, float quantStepCm ) noexcept {
	if ( quantStepCm <= 0.0f ) {
		return sphere;
	}
	const float invStep = 1.0f / quantStepCm;
	const simd_float3 snapped{ std::round( sphere.x * invStep ) * quantStepCm,
							   std::round( sphere.y * invStep ) * quantStepCm,
							   std::round( sphere.z * invStep ) * quantStepCm };
	const float shift = simd_length( snapped - sphere.xyz );
	return simd_float4{ snapped.x, snapped.y, snapped.z, sphere.w + shift + 1e-3f };
}

inline float nextPowerOfTwoStep( float rawStep ) noexcept {
	const float clamped = std::max( rawStep, 1.0f / 1024.0f );
	int exp = 0;
	const float m = std::frexp( clamped, &exp );
	// frexp returns m in [0.5, 1.0) so value = m * 2^exp.
	if ( m <= 0.5f ) {
		return std::ldexp( 1.0f, exp - 1 );
	}
	return std::ldexp( 1.0f, exp );
}

inline void packNormalCone( std::span<const simd_float3> triNormals, int8_t outCone[4] ) noexcept {
	if ( triNormals.empty() ) {
		outCone[0] = 0;
		outCone[1] = 0;
		outCone[2] = 0;
		outCone[3] = 127;
		return;
	}
	simd_float3 axisSum{ 0.0f, 0.0f, 0.0f };
	for ( const auto& n : triNormals ) {
		axisSum += n;
	}
	const float len = simd_length( axisSum );
	if ( len < 1e-5f ) {
		outCone[0] = 0;
		outCone[1] = 0;
		outCone[2] = 0;
		outCone[3] = 127;
		return;
	}
	const simd_float3 axis = axisSum / len;
	float minDot = 1.0f;
	for ( const auto& n : triNormals ) {
		minDot = std::min( minDot, simd_dot( n, axis ) );
	}
	if ( minDot <= 0.02f ) {
		outCone[0] = 0;
		outCone[1] = 0;
		outCone[2] = 0;
		outCone[3] = 127;
		return;
	}
	const float sinAlpha = std::sqrt( std::max( 0.0f, 1.0f - minDot * minDot ) );
	// Add +2 LSB (~0.0157) conservative safety margin covering int8 axis quantization error (<= 0.0068).
	const int32_t cutoff = static_cast<int32_t>( std::ceil( sinAlpha * 127.0f ) ) + 2;
	if ( cutoff >= 127 ) {
		outCone[0] = 0;
		outCone[1] = 0;
		outCone[2] = 0;
		outCone[3] = 127;
		return;
	}
	outCone[0] = static_cast<int8_t>(
		std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( axis.x * 127.0f ) ), -127, 127 ) );
	outCone[1] = static_cast<int8_t>(
		std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( axis.y * 127.0f ) ), -127, 127 ) );
	outCone[2] = static_cast<int8_t>(
		std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( axis.z * 127.0f ) ), -127, 127 ) );
	outCone[3] = static_cast<int8_t>( std::clamp<int32_t>( cutoff, -127, 127 ) );
}

inline uint32_t lerpRgba8( uint32_t a, uint32_t b, float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	const float w = 1.0f - u;
	const uint32_t r = static_cast<uint32_t>(
		std::clamp( std::lrintf( w * float( a & 0xFFu ) + u * float( b & 0xFFu ) ), 0l, 255l ) );
	const uint32_t g = static_cast<uint32_t>( std::clamp(
		std::lrintf( w * float( ( a >> 8u ) & 0xFFu ) + u * float( ( b >> 8u ) & 0xFFu ) ), 0l, 255l ) );
	const uint32_t bl = static_cast<uint32_t>( std::clamp(
		std::lrintf( w * float( ( a >> 16u ) & 0xFFu ) + u * float( ( b >> 16u ) & 0xFFu ) ), 0l, 255l ) );
	const uint32_t al = static_cast<uint32_t>( std::clamp(
		std::lrintf( w * float( ( a >> 24u ) & 0xFFu ) + u * float( ( b >> 24u ) & 0xFFu ) ), 0l, 255l ) );
	return r | ( g << 8u ) | ( bl << 16u ) | ( al << 24u );
}

// Strict fp16 monotonicity helper: guarantees dagHalfToFloat(result) > dagHalfToFloat(minStrictBelow).
inline uint16_t encodeMonotonicErrorHalf( float errorCm, uint16_t minStrictBelowHalf,
										  bool hasLowerBound ) noexcept {
	const float clamped = std::clamp( std::isfinite( errorCm ) ? errorCm : 65504.0f, 0.0f, 65504.0f );
	uint16_t h = dagFloatToHalf( clamped );
	if ( hasLowerBound ) {
		const uint16_t minAllowed = ( minStrictBelowHalf < kDagHalfMaxFinite )
										? static_cast<uint16_t>( minStrictBelowHalf + 1u )
										: static_cast<uint16_t>( kDagHalfMaxFinite );
		if ( h < minAllowed ) {
			h = minAllowed;
		}
	}
	return h;
}

} // namespace dag_internal

// ============================================================================
// Boundary-Locked Attribute-Aware Garland-Heckbert QEM Simplifier
//
// Guarantees:
//   - Zero holes (no triangle-array truncation!)
//   - Strict exterior boundary locking (zero cracks / zero T-junctions across
//     neighboring tiles & mixed-depth cluster cuts!)
//   - Material-seam & UV-seam preservation via geometric-vertex + wedge model
//     (zero UV scrambling across material IDs!)
//   - Exact conservative geometric error `maxErrorCm` from unweighted plane QEM
//   - 100% deterministic tie-breaking (1T == 18T bitwise identical!)
// ============================================================================
struct QemVertex {
	simd_float3 posCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 normal{ 0.0f, 0.0f, 1.0f };
	simd_float2 uv{ 0.0f, 0.0f };
	uint32_t colorRgba8 = 0xFFFFFFFFu;
	uint16_t materialId = 0u;
	uint16_t surfaceDomain = 0u;
	uint16_t flags = 0u;
	uint8_t locked = 0u; // 1 = strictly immovable/unremovable exterior boundary vertex
	uint8_t pad0 = 0u;
};

struct QemTriangle {
	uint32_t i0 = 0u;
	uint32_t i1 = 0u;
	uint32_t i2 = 0u;
	uint16_t materialId = 0u;
	uint16_t surfaceDomain = 0u;
	uint16_t filterBits = 0u;
	uint16_t pad0 = 0u;
};

struct QemSimplifyOptions {
	uint32_t targetTriangles = 0u;
	float maxErrorCm = std::numeric_limits<float>::infinity();
	bool lockOpenBoundaries = true;
	bool strictLockExteriorEdges = true;
	bool allowSmallShellCollapse = false; // Only for distant coarse HLOD2/3 multi-prop proxies
	float uvSeamPenalty = 250.0f;
	float materialSeamPenalty = 500.0f;
	float normalCreasePenalty = 150.0f;
	float maxNormalFlipCos = 0.25f;
	float weldEpsilonCm = 1e-3f;
};

struct QemSimplifyResult {
	std::vector<QemVertex> vertices{};
	std::vector<QemTriangle> triangles{};
	float maxErrorCm = 0.0f;
	uint32_t collapsesPerformed = 0u;
	uint32_t smallShellsCollapsed = 0u;
	uint32_t lockedBoundaryEdges = 0u;
};

class QemSimplifier {
	struct SymQuadric {
		double a00 = 0.0, a01 = 0.0, a02 = 0.0, a03 = 0.0;
		double a11 = 0.0, a12 = 0.0, a13 = 0.0;
		double a22 = 0.0, a23 = 0.0;
		double a33 = 0.0;

		void addPlane( double nx, double ny, double nz, double d, double weight = 1.0 ) noexcept {
			const double wx = weight * nx;
			const double wy = weight * ny;
			const double wz = weight * nz;
			const double wd = weight * d;
			a00 += wx * nx;
			a01 += wx * ny;
			a02 += wx * nz;
			a03 += wx * d;
			a11 += wy * ny;
			a12 += wy * nz;
			a13 += wy * d;
			a22 += wz * nz;
			a23 += wz * d;
			a33 += wd * d;
		}

		SymQuadric operator+( const SymQuadric& o ) const noexcept {
			return SymQuadric{ a00 + o.a00, a01 + o.a01, a02 + o.a02, a03 + o.a03, a11 + o.a11,
							   a12 + o.a12, a13 + o.a13, a22 + o.a22, a23 + o.a23, a33 + o.a33 };
		}

		SymQuadric& operator+=( const SymQuadric& o ) noexcept {
			a00 += o.a00;
			a01 += o.a01;
			a02 += o.a02;
			a03 += o.a03;
			a11 += o.a11;
			a12 += o.a12;
			a13 += o.a13;
			a22 += o.a22;
			a23 += o.a23;
			a33 += o.a33;
			return *this;
		}

		double evaluate( simd_float3 p ) const noexcept {
			const double x = p.x;
			const double y = p.y;
			const double z = p.z;
			const double val = a00 * x * x + 2.0 * a01 * x * y + 2.0 * a02 * x * z + 2.0 * a03 * x +
							   a11 * y * y + 2.0 * a12 * y * z + 2.0 * a13 * y + a22 * z * z + 2.0 * a23 * z +
							   a33;
			return val > 0.0 ? val : 0.0;
		}

		bool solveOptimal( simd_float3 pA, simd_float3 pB, simd_float3& outPos ) const noexcept {
			const double c00 = a11 * a22 - a12 * a12;
			const double c01 = -( a01 * a22 - a12 * a02 );
			const double c02 = a01 * a12 - a11 * a02;
			const double det = a00 * c00 + a01 * c01 + a02 * c02;
			const double trace = std::fabs( a00 ) + std::fabs( a11 ) + std::fabs( a22 );
			if ( std::fabs( det ) <= 1e-9 * std::max( trace * trace * trace, 1.0 ) ) {
				return false;
			}
			const double c11 = a00 * a22 - a02 * a02;
			const double c12 = -( a00 * a12 - a01 * a02 );
			const double c22 = a00 * a11 - a01 * a01;
			const double invDet = 1.0 / det;
			const double x = -( c00 * a03 + c01 * a13 + c02 * a23 ) * invDet;
			const double y = -( c01 * a03 + c11 * a13 + c12 * a23 ) * invDet;
			const double z = -( c02 * a03 + c12 * a13 + c22 * a23 ) * invDet;
			if ( !std::isfinite( x ) || !std::isfinite( y ) || !std::isfinite( z ) ) {
				return false;
			}
			const simd_float3 cand{ static_cast<float>( x ), static_cast<float>( y ), static_cast<float>( z ) };
			const simd_float3 mid = ( pA + pB ) * 0.5f;
			const float maxDrift = std::max( simd_length( pB - pA ) * 1.5f, 1.0f );
			if ( simd_length( cand - mid ) > maxDrift ) {
				return false;
			}
			outPos = cand;
			return true;
		}
	};

	struct Wedge {
		simd_float3 normal{ 0.0f, 0.0f, 1.0f };
		simd_float2 uv{ 0.0f, 0.0f };
		uint32_t colorRgba8 = 0xFFFFFFFFu;
		uint16_t materialId = 0u;
		uint16_t surfaceDomain = 0u;
		uint16_t flags = 0u;
		uint8_t locked = 0u;
		uint8_t pad0 = 0u;
	};

	struct GeoVert {
		simd_float3 pos{ 0.0f, 0.0f, 0.0f };
		SymQuadric qOpt{};
		SymQuadric qGeom{};
		double qGeomPlanes = 0.0;
		int32_t headCorner = -1;
		uint32_t version = 0u;
		uint8_t locked = 0u;
		uint8_t onMaterialSeam = 0u;
		uint8_t alive = 1u;
		uint8_t pad0 = 0u;
	};

	struct WorkTri {
		uint32_t g[3]{ 0u, 0u, 0u };
		uint32_t w[3]{ 0u, 0u, 0u };
		uint16_t materialId = 0u;
		uint16_t surfaceDomain = 0u;
		uint16_t filterBits = 0u;
		uint8_t alive = 1u;
		uint8_t pad0 = 0u;
	};

	struct HeapEntry {
		double cost = 0.0;
		double geomErrSq = 0.0;
		simd_float3 targetPos{ 0.0f, 0.0f, 0.0f };
		uint32_t u = 0u;
		uint32_t v = 0u;
		uint32_t verU = 0u;
		uint32_t verV = 0u;
		uint8_t collapseMode = 0u; // 0 = free, 1 = collapse v->u (fixed u), 2 = collapse u->v (fixed v)

		// Deterministic strict weak ordering for min-heap (greater-than for std::priority_queue).
		bool operator>( const HeapEntry& o ) const noexcept {
			// Quantize cost to 1e-7 relative tolerance? No — exact double order is deterministic on ARM64!
			if ( cost != o.cost ) {
				return cost > o.cost;
			}
			if ( u != o.u ) {
				return u > o.u;
			}
			if ( v != o.v ) {
				return v > o.v;
			}
			return collapseMode > o.collapseMode;
		}
	};

	static simd_float3 triNormal( simd_float3 p0, simd_float3 p1, simd_float3 p2, float& outArea2 ) noexcept {
		const simd_float3 cr = simd_cross( p1 - p0, p2 - p0 );
		outArea2 = simd_length( cr );
		if ( outArea2 <= 1e-9f ) {
			return simd_float3{ 0.0f, 0.0f, 0.0f };
		}
		return cr / outArea2;
	}

public:
	[[nodiscard]] static QemSimplifyResult simplify( std::span<const QemVertex> inVertices,
													 std::span<const QemTriangle> inTriangles,
													 const QemSimplifyOptions& opt ) {
		QemSimplifyResult res{};
		if ( inVertices.empty() || inTriangles.empty() ) {
			return res;
		}

		// 1. Build geometric vertices (welded strictly by 3D position for manifold topology)
		//    and preserve EVERY attribute corner as its own Wedge (0 UV/material scrambling!).
		const double invWeldEps = 1.0 / std::max<double>( opt.weldEpsilonCm, 1e-6 );
		engine::core::FlatHashMap<dag_internal::QuantPosKey, uint32_t, dag_internal::QuantPosKeyHash> posToGeo(
			inVertices.size() * 2u + 16u );
		std::vector<GeoVert> gVerts;
		gVerts.reserve( inVertices.size() );
		std::vector<uint32_t> inVertToGeo( inVertices.size(), 0u );
		std::vector<Wedge> wedges( inVertices.size() );

		for ( size_t i = 0u; i < inVertices.size(); ++i ) {
			const auto& iv = inVertices[i];
			const auto key = dag_internal::QuantPosKey::fromPos( iv.posCm, invWeldEps );
			uint32_t gId = 0u;
			if ( uint32_t* found = posToGeo.findPtr( key ) ) {
				gId = *found;
				if ( iv.locked ) {
					gVerts[gId].locked = 1u;
				}
			} else {
				gId = static_cast<uint32_t>( gVerts.size() );
				GeoVert gv{};
				gv.pos = iv.posCm;
				gv.locked = iv.locked;
				gVerts.push_back( gv );
				posToGeo.insert_or_assign( key, gId );
			}
			inVertToGeo[i] = gId;
			wedges[i] = Wedge{ iv.normal,		 iv.uv,	   iv.colorRgba8, iv.materialId,
							   iv.surfaceDomain, iv.flags, iv.locked,	  0u };
		}

		// 2. Build working triangles and intrusive zero-alloc corner-adjacency lists.
		std::vector<WorkTri> tris;
		tris.reserve( inTriangles.size() );
		for ( const auto& t : inTriangles ) {
			if ( t.i0 >= inVertices.size() || t.i1 >= inVertices.size() || t.i2 >= inVertices.size() ) {
				continue;
			}
			const uint32_t g0 = inVertToGeo[t.i0];
			const uint32_t g1 = inVertToGeo[t.i1];
			const uint32_t g2 = inVertToGeo[t.i2];
			if ( g0 == g1 || g1 == g2 || g2 == g0 ) {
				continue;
			}
			WorkTri wt{};
			wt.g[0] = g0;
			wt.g[1] = g1;
			wt.g[2] = g2;
			wt.w[0] = t.i0;
			wt.w[1] = t.i1;
			wt.w[2] = t.i2;
			wt.materialId = t.materialId;
			wt.surfaceDomain = t.surfaceDomain;
			wt.filterBits = t.filterBits;
			wt.alive = 1u;
			tris.push_back( wt );
		}

		const uint32_t numTris = static_cast<uint32_t>( tris.size() );
		if ( numTris == 0u ) {
			return res;
		}
		std::vector<int32_t> triNext( static_cast<size_t>( numTris ) * 3u, -1 );
		for ( uint32_t t = 0u; t < numTris; ++t ) {
			for ( uint32_t k = 0u; k < 3u; ++k ) {
				const uint32_t g = tris[t].g[k];
				const int32_t corner = static_cast<int32_t>( t * 3u + k );
				triNext[static_cast<size_t>( corner )] = gVerts[g].headCorner;
				gVerts[g].headCorner = corner;
			}
		}

		// 3. Accumulate exact Garland-Heckbert plane quadrics (qOpt area-weighted, qGeom unit-normal).
		for ( uint32_t t = 0u; t < numTris; ++t ) {
			const auto& wt = tris[t];
			const simd_float3 p0 = gVerts[wt.g[0]].pos;
			const simd_float3 p1 = gVerts[wt.g[1]].pos;
			const simd_float3 p2 = gVerts[wt.g[2]].pos;
			float area2 = 0.0f;
			const simd_float3 n = triNormal( p0, p1, p2, area2 );
			if ( area2 <= 1e-9f ) {
				continue;
			}
			const double d = -( static_cast<double>( n.x ) * p0.x + static_cast<double>( n.y ) * p0.y +
								static_cast<double>( n.z ) * p0.z );
			const double areaW = std::max<double>( 0.5 * static_cast<double>( area2 ), 1e-4 );
			for ( uint32_t k = 0u; k < 3u; ++k ) {
				gVerts[wt.g[k]].qOpt.addPlane( n.x, n.y, n.z, d, areaW );
				gVerts[wt.g[k]].qGeom.addPlane( n.x, n.y, n.z, d, 1.0 );
				gVerts[wt.g[k]].qGeomPlanes += 1.0;
			}
		}

		// 4. Discover all undirected geometric edges deterministically & classify boundaries / seams / creases!
		struct EdgeRef {
			uint32_t lo;
			uint32_t hi;
			uint32_t triIdx;
			uint8_t localA; // corner index in tri corresponding to lo
			uint8_t localB; // corner index in tri corresponding to hi
		};
		std::vector<EdgeRef> edgeRefs;
		edgeRefs.reserve( static_cast<size_t>( numTris ) * 3u );
		for ( uint32_t t = 0u; t < numTris; ++t ) {
			const auto& wt = tris[t];
			for ( uint8_t k = 0u; k < 3u; ++k ) {
				const uint8_t kNext = static_cast<uint8_t>( ( k + 1u ) % 3u );
				const uint32_t a = wt.g[k];
				const uint32_t b = wt.g[kNext];
				if ( a < b ) {
					edgeRefs.push_back( EdgeRef{ a, b, t, k, kNext } );
				} else {
					edgeRefs.push_back( EdgeRef{ b, a, t, kNext, k } );
				}
			}
		}
		std::sort( edgeRefs.begin(), edgeRefs.end(), []( const EdgeRef& a, const EdgeRef& b ) noexcept {
			if ( a.lo != b.lo ) {
				return a.lo < b.lo;
			}
			if ( a.hi != b.hi ) {
				return a.hi < b.hi;
			}
			return a.triIdx < b.triIdx;
		} );

		engine::core::FlatHashSet<uint64_t> lockedEdges( gVerts.size() + 32u );
		engine::core::FlatHashSet<uint64_t> materialSeamEdges( gVerts.size() + 32u );
		std::vector<std::pair<uint32_t, uint32_t>> initialEdges;
		initialEdges.reserve( edgeRefs.size() / 2u + 16u );

		auto addPerpendicularEdgePlane = [&]( uint32_t u, uint32_t v, uint32_t triIdx, double penalty ) {
			if ( penalty <= 0.0 ) {
				return;
			}
			const auto& wt = tris[triIdx];
			float area2 = 0.0f;
			const simd_float3 fn =
				triNormal( gVerts[wt.g[0]].pos, gVerts[wt.g[1]].pos, gVerts[wt.g[2]].pos, area2 );
			if ( area2 <= 1e-9f ) {
				return;
			}
			const simd_float3 edgeDir = gVerts[v].pos - gVerts[u].pos;
			const float edgeLen = simd_length( edgeDir );
			if ( edgeLen <= 1e-6f ) {
				return;
			}
			const simd_float3 perp = simd_cross( edgeDir / edgeLen, fn );
			const float pLen = simd_length( perp );
			if ( pLen <= 1e-6f ) {
				return;
			}
			const simd_float3 pn = perp / pLen;
			const simd_float3 p0 = gVerts[u].pos;
			const double d = -( static_cast<double>( pn.x ) * p0.x + static_cast<double>( pn.y ) * p0.y +
								static_cast<double>( pn.z ) * p0.z );
			const double w = penalty * static_cast<double>( edgeLen );
			gVerts[u].qOpt.addPlane( pn.x, pn.y, pn.z, d, w );
			gVerts[v].qOpt.addPlane( pn.x, pn.y, pn.z, d, w );
		};

		size_t eCursor = 0u;
		while ( eCursor < edgeRefs.size() ) {
			const uint32_t u = edgeRefs[eCursor].lo;
			const uint32_t v = edgeRefs[eCursor].hi;
			size_t eEnd = eCursor + 1u;
			while ( eEnd < edgeRefs.size() && edgeRefs[eEnd].lo == u && edgeRefs[eEnd].hi == v ) {
				++eEnd;
			}
			const size_t deg = eEnd - eCursor;
			const uint64_t eKey = dag_internal::packEdgeKey( u, v );
			initialEdges.emplace_back( u, v );

			if ( deg == 1u ) {
				if ( opt.lockOpenBoundaries ) {
					gVerts[u].locked = 1u;
					gVerts[v].locked = 1u;
					lockedEdges.insert( eKey );
				} else {
					addPerpendicularEdgePlane( u, v, edgeRefs[eCursor].triIdx, opt.materialSeamPenalty * 2.0 );
				}
			} else if ( deg == 2u ) {
				const auto& r0 = edgeRefs[eCursor];
				const auto& r1 = edgeRefs[eCursor + 1u];
				const auto& t0 = tris[r0.triIdx];
				const auto& t1 = tris[r1.triIdx];
				const bool matSeam =
					( t0.materialId != t1.materialId ) || ( t0.surfaceDomain != t1.surfaceDomain );
				if ( matSeam ) {
					gVerts[u].onMaterialSeam = 1u;
					gVerts[v].onMaterialSeam = 1u;
					materialSeamEdges.insert( eKey );
					addPerpendicularEdgePlane( u, v, r0.triIdx, opt.materialSeamPenalty );
					addPerpendicularEdgePlane( u, v, r1.triIdx, opt.materialSeamPenalty );
				} else {
					const auto& wu0 = wedges[t0.w[r0.localA]];
					const auto& wu1 = wedges[t1.w[r1.localA]];
					const auto& wv0 = wedges[t0.w[r0.localB]];
					const auto& wv1 = wedges[t1.w[r1.localB]];
					const bool uvSeam = ( simd_length_squared( wu0.uv - wu1.uv ) > 1e-6f ) ||
										( simd_length_squared( wv0.uv - wv1.uv ) > 1e-6f );
					const bool normCrease = ( simd_dot( wu0.normal, wu1.normal ) < 0.98f ) ||
											( simd_dot( wv0.normal, wv1.normal ) < 0.98f );
					if ( uvSeam ) {
						addPerpendicularEdgePlane( u, v, r0.triIdx, opt.uvSeamPenalty );
						addPerpendicularEdgePlane( u, v, r1.triIdx, opt.uvSeamPenalty );
					} else if ( normCrease ) {
						addPerpendicularEdgePlane( u, v, r0.triIdx, opt.normalCreasePenalty );
						addPerpendicularEdgePlane( u, v, r1.triIdx, opt.normalCreasePenalty );
					}
				}
			} else {
				// Non-manifold edge (> 2 incident tris): lock endpoints to prevent tearing.
				gVerts[u].locked = 1u;
				gVerts[v].locked = 1u;
				lockedEdges.insert( eKey );
			}
			eCursor = eEnd;
		}

		// Record caller-locked edges (both endpoints explicitly locked by caller!).
		for ( const auto& [u, v] : initialEdges ) {
			if ( gVerts[u].locked && gVerts[v].locked ) {
				lockedEdges.insert( dag_internal::packEdgeKey( u, v ) );
			}
		}
		res.lockedBoundaryEdges = static_cast<uint32_t>( lockedEdges.size() );

		// Early out if already at/under target triangles.
		uint32_t aliveTris = numTris;
		if ( aliveTris <= opt.targetTriangles ) {
			res.vertices.assign( inVertices.begin(), inVertices.end() );
			res.triangles.assign( inTriangles.begin(), inTriangles.end() );
			return res;
		}

		// Helper to evaluate a candidate edge collapse (u, v).
		auto evaluateCandidate = [&]( uint32_t a, uint32_t b, HeapEntry& outEntry ) noexcept -> bool {
			const uint32_t u = std::min( a, b );
			const uint32_t v = std::max( a, b );
			if ( u == v || !gVerts[u].alive || !gVerts[v].alive ) {
				return false;
			}
			const bool lockU = ( gVerts[u].locked != 0u );
			const bool lockV = ( gVerts[v].locked != 0u );
			if ( lockU && lockV ) {
				return false; // Strictly locked exterior boundary edge!
			}

			const bool seamU = ( gVerts[u].onMaterialSeam != 0u );
			const bool seamV = ( gVerts[v].onMaterialSeam != 0u );
			if ( seamU && seamV && !materialSeamEdges.contains( dag_internal::packEdgeKey( u, v ) ) ) {
				return false; // Never pull two distinct material seams together across an interior face!
			}
			if ( ( lockU && seamV && !seamU ) || ( lockV && seamU && !seamV ) ) {
				return false; // Never pull a material seam off its boundary onto an unrelated locked vertex!
			}

			const SymQuadric qOptSum = gVerts[u].qOpt + gVerts[v].qOpt;
			const SymQuadric qGeomSum = gVerts[u].qGeom + gVerts[v].qGeom;
			simd_float3 bestPos{};
			uint8_t mode = 0u;

			if ( lockU || ( seamU && !seamV && !lockV ) ) {
				bestPos = gVerts[u].pos;
				mode = 1u; // collapse v -> u, u fixed
			} else if ( lockV || ( seamV && !seamU ) ) {
				bestPos = gVerts[v].pos;
				mode = 2u; // collapse u -> v, v fixed
			} else {
				simd_float3 solved{};
				if ( qOptSum.solveOptimal( gVerts[u].pos, gVerts[v].pos, solved ) ) {
					bestPos = solved;
					mode = 0u;
				} else {
					const simd_float3 mid = ( gVerts[u].pos + gVerts[v].pos ) * 0.5f;
					const double cU = qOptSum.evaluate( gVerts[u].pos );
					const double cV = qOptSum.evaluate( gVerts[v].pos );
					const double cM = qOptSum.evaluate( mid );
					if ( cU <= cV && cU <= cM ) {
						bestPos = gVerts[u].pos;
						mode = 1u;
					} else if ( cV <= cM ) {
						bestPos = gVerts[v].pos;
						mode = 2u;
					} else {
						bestPos = mid;
						mode = 0u;
					}
				}
			}

			const double cost = qOptSum.evaluate( bestPos );
			const double planeNorm = std::max( gVerts[u].qGeomPlanes + gVerts[v].qGeomPlanes, 1.0 );
			const double geomSq = qGeomSum.evaluate( bestPos ) / planeNorm;
			outEntry = HeapEntry{ cost, geomSq, bestPos, u, v, gVerts[u].version, gVerts[v].version, mode };
			return true;
		};

		// 5. Seed deterministic binary min-heap with all initial candidate edges.
		std::priority_queue<HeapEntry, std::vector<HeapEntry>, std::greater<HeapEntry>> heap;
		for ( const auto& [u, v] : initialEdges ) {
			HeapEntry entry{};
			if ( evaluateCandidate( u, v, entry ) ) {
				heap.push( entry );
			}
		}

		// Scratch vectors reused across collapses (0 steady-state heap allocs inside collapse loop, 0 fixed
		// std::array valence caps!).
		std::vector<uint32_t> ringTrisU;
		std::vector<uint32_t> ringTrisV;
		std::vector<uint32_t> killedTris;
		std::vector<uint32_t> killedThird;
		std::vector<std::pair<uint32_t, uint32_t>> wedgePairs;
		std::vector<uint32_t> neighbors;
		ringTrisU.reserve( 32u );
		ringTrisV.reserve( 32u );
		killedTris.reserve( 8u );
		killedThird.reserve( 8u );
		wedgePairs.reserve( 8u );
		neighbors.reserve( 32u );

		auto gatherLiveRing = [&]( uint32_t g, std::vector<uint32_t>& out ) {
			out.clear();
			int32_t prev = -1;
			int32_t cur = gVerts[g].headCorner;
			while ( cur != -1 ) {
				const uint32_t tIdx = static_cast<uint32_t>( cur ) / 3u;
				const int32_t nxt = triNext[static_cast<size_t>( cur )];
				if ( !tris[tIdx].alive ) {
					// Lazily unlink dead corner to keep ring short!
					if ( prev == -1 ) {
						gVerts[g].headCorner = nxt;
					} else {
						triNext[static_cast<size_t>( prev )] = nxt;
					}
				} else {
					out.push_back( tIdx );
					prev = cur;
				}
				cur = nxt;
			}
		};

		const double maxErrSq = std::isfinite( opt.maxErrorCm ) ? static_cast<double>( opt.maxErrorCm ) *
																	  static_cast<double>( opt.maxErrorCm )
																: std::numeric_limits<double>::infinity();
		double peakGeomErrSq = 0.0;

		// 6. Iterative Garland-Heckbert QEM edge collapse loop.
		while ( aliveTris > opt.targetTriangles && !heap.empty() ) {
			const HeapEntry top = heap.top();
			heap.pop();

			if ( !gVerts[top.u].alive || !gVerts[top.v].alive ) {
				continue;
			}
			if ( gVerts[top.u].version != top.verU || gVerts[top.v].version != top.verV ) {
				continue; // Stale entry superseded by earlier neighboring collapse.
			}
			if ( top.geomErrSq > maxErrSq ) {
				break;
			}

			// Decide survivor `keep` and removed `drop` (locked / seam vertex ALWAYS survives!).
			uint32_t keep = top.u;
			uint32_t drop = top.v;
			if ( !gVerts[top.u].locked &&
				 ( top.collapseMode == 2u || gVerts[top.v].locked ||
				   ( gVerts[top.v].onMaterialSeam && !gVerts[top.u].onMaterialSeam ) ) ) {
				keep = top.v;
				drop = top.u;
			}
			if ( gVerts[drop].locked ) {
				continue;
			}

			gatherLiveRing( keep, ringTrisU );
			gatherLiveRing( drop, ringTrisV );
			if ( ringTrisU.empty() || ringTrisV.empty() ) {
				continue;
			}

			// Identify killed triangles (containing both keep and drop).
			killedTris.clear();
			for ( const uint32_t tIdx : ringTrisV ) {
				const auto& wt = tris[tIdx];
				if ( wt.g[0] == keep || wt.g[1] == keep || wt.g[2] == keep ) {
					killedTris.push_back( tIdx );
				}
			}
			if ( killedTris.empty() ) {
				continue; // Edge no longer exists!
			}

			// Exact Topological Link Condition (Hoppe / Dey-Edelsbrunner-Guha) & Strict Locked Boundary Guard:
			//   Rule A: Every common neighbor w in N(keep) ∩ N(drop) MUST be a third vertex of a killed
			//   triangle
			//           (prevents non-manifold edges, duplicate triangles, and interior pinches!).
			//   Rule B: When keep is locked, collapsing drop -> keep MUST NOT create any new edge between two
			//           locked vertices (prevents boundary chord fins!), and every locked edge (keep, w) on a
			//           killed triangle MUST transfer cleanly to exactly one surviving triangle on drop!
			{
				bool violatesTopology = false;

				// Collect third vertices K of killed triangles (unbounded dynamic scratch, 0 arbitrary cap!).
				killedThird.clear();
				for ( const uint32_t kt : killedTris ) {
					const auto& wt = tris[kt];
					for ( uint32_t k = 0u; k < 3u; ++k ) {
						const uint32_t w = wt.g[k];
						if ( w != keep && w != drop ) {
							killedThird.push_back( w );
						}
					}
				}
				auto inKilledThird = [&]( uint32_t w ) noexcept -> bool {
					for ( const uint32_t kw : killedThird ) {
						if ( kw == w ) {
							return true;
						}
					}
					return false;
				};

				// Gather unique neighbors of keep and drop into scratch `neighbors` (0 allocs!).
				neighbors.clear();
				for ( const uint32_t tu : ringTrisU ) {
					const auto& wt = tris[tu];
					for ( uint32_t k = 0u; k < 3u; ++k ) {
						const uint32_t nb = wt.g[k];
						if ( nb != keep && nb != drop ) {
							neighbors.push_back( nb );
						}
					}
				}
				std::sort( neighbors.begin(), neighbors.end() );
				neighbors.erase( std::unique( neighbors.begin(), neighbors.end() ), neighbors.end() );

				for ( const uint32_t tv : ringTrisV ) {
					const auto& wt = tris[tv];
					for ( uint32_t k = 0u; k < 3u; ++k ) {
						const uint32_t w = wt.g[k];
						if ( w == keep || w == drop ) {
							continue;
						}
						// Rule A: common neighbor w in N(keep) ∩ N(drop) must be in killedThird!
						if ( std::binary_search( neighbors.begin(), neighbors.end(), w ) &&
							 !inKilledThird( w ) ) {
							violatesTopology = true;
							break;
						}
						// Rule B (chord guard): if keep is locked and w is locked, w MUST be in killedThird!
						if ( opt.strictLockExteriorEdges && gVerts[keep].locked && gVerts[w].locked &&
							 !inKilledThird( w ) ) {
							violatesTopology = true;
							break;
						}
					}
					if ( violatesTopology ) {
						break;
					}
				}

				// Rule B (locked edge preservation): every locked edge (keep, w) on a killed triangle MUST be
				// replaced by exactly 1 surviving triangle on drop containing w (and not creating a degree-2
				// seam chord!).
				if ( !violatesTopology && opt.strictLockExteriorEdges && gVerts[keep].locked ) {
					for ( const uint32_t w : killedThird ) {
						if ( lockedEdges.contains( dag_internal::packEdgeKey( keep, w ) ) ) {
							uint32_t survivingWithW = 0u;
							for ( const uint32_t st : ringTrisV ) {
								const auto& swt = tris[st];
								if ( swt.g[0] == keep || swt.g[1] == keep || swt.g[2] == keep ) {
									continue;
								}
								if ( swt.g[0] == w || swt.g[1] == w || swt.g[2] == w ) {
									++survivingWithW;
								}
							}
							if ( survivingWithW != 1u ) {
								violatesTopology = true;
								break;
							}
						}
					}
				}

				if ( violatesTopology ) {
					continue;
				}
			}

			// Normal-flip, degeneracy, and duplicate-triangle foldover guard across ALL surviving ring
			// triangles!
			bool invalidCollapse = false;
			auto checkRing = [&]( const std::vector<uint32_t>& ring, uint32_t movedVert ) -> bool {
				for ( const uint32_t tIdx : ring ) {
					const auto& wt = tris[tIdx];
					if ( ( wt.g[0] == keep || wt.g[1] == keep || wt.g[2] == keep ) &&
						 ( wt.g[0] == drop || wt.g[1] == drop || wt.g[2] == drop ) ) {
						continue; // killed triangle
					}
					const simd_float3 oldP[3] = { gVerts[wt.g[0]].pos, gVerts[wt.g[1]].pos,
												  gVerts[wt.g[2]].pos };
					simd_float3 newP[3] = { oldP[0], oldP[1], oldP[2] };
					for ( uint32_t k = 0u; k < 3u; ++k ) {
						if ( wt.g[k] == movedVert ) {
							newP[k] = top.targetPos;
						}
					}
					float oldArea2 = 0.0f;
					float newArea2 = 0.0f;
					const simd_float3 oldN = triNormal( oldP[0], oldP[1], oldP[2], oldArea2 );
					const simd_float3 newN = triNormal( newP[0], newP[1], newP[2], newArea2 );
					if ( newArea2 <= 1e-6f ) {
						return false; // sliver / zero-area fold
					}
					if ( oldArea2 > 1e-7f && simd_dot( oldN, newN ) < opt.maxNormalFlipCos ) {
						return false; // normal flip!
					}
				}
				return true;
			};

			if ( !checkRing( ringTrisU, keep ) || !checkRing( ringTrisV, drop ) ) {
				invalidCollapse = true;
			}

			// Link-condition / duplicate surviving triangle guard: no surviving triangle from `drop` may match
			// the exact same triple of GeoVerts as an existing surviving triangle on `keep`!
			if ( !invalidCollapse ) {
				for ( const uint32_t stV : ringTrisV ) {
					const auto& tv = tris[stV];
					if ( tv.g[0] == keep || tv.g[1] == keep || tv.g[2] == keep ) {
						continue;
					}
					uint32_t nv[3] = { tv.g[0] == drop ? keep : tv.g[0], tv.g[1] == drop ? keep : tv.g[1],
									   tv.g[2] == drop ? keep : tv.g[2] };
					if ( nv[0] > nv[1] ) {
						std::swap( nv[0], nv[1] );
					}
					if ( nv[1] > nv[2] ) {
						std::swap( nv[1], nv[2] );
					}
					if ( nv[0] > nv[1] ) {
						std::swap( nv[0], nv[1] );
					}
					for ( const uint32_t stU : ringTrisU ) {
						const auto& tu = tris[stU];
						if ( tu.g[0] == drop || tu.g[1] == drop || tu.g[2] == drop ) {
							continue;
						}
						uint32_t nu[3] = { tu.g[0], tu.g[1], tu.g[2] };
						if ( nu[0] > nu[1] ) {
							std::swap( nu[0], nu[1] );
						}
						if ( nu[1] > nu[2] ) {
							std::swap( nu[1], nu[2] );
						}
						if ( nu[0] > nu[1] ) {
							std::swap( nu[0], nu[1] );
						}
						if ( nu[0] == nv[0] && nu[1] == nv[1] && nu[2] == nv[2] ) {
							invalidCollapse = true;
							break;
						}
					}
					if ( invalidCollapse ) {
						break;
					}
				}
			}

			if ( invalidCollapse ) {
				continue;
			}

			// Commit the collapse! Compute interpolation parameter t in [0, 1] along keep -> drop.
			const simd_float3 seg = gVerts[drop].pos - gVerts[keep].pos;
			const float segLenSq = simd_length_squared( seg );
			const float lerpT =
				( segLenSq > 1e-8f )
					? std::clamp( simd_dot( top.targetPos - gVerts[keep].pos, seg ) / segLenSq, 0.0f, 1.0f )
					: 0.0f;

			// Build material-safe wedge correspondence from killed triangles (wDrop -> wKeep).
			wedgePairs.clear();
			for ( const uint32_t kt : killedTris ) {
				const auto& wt = tris[kt];
				uint32_t wKeep = UINT32_MAX;
				uint32_t wDrop = UINT32_MAX;
				for ( uint32_t k = 0u; k < 3u; ++k ) {
					if ( wt.g[k] == keep ) {
						wKeep = wt.w[k];
					} else if ( wt.g[k] == drop ) {
						wDrop = wt.w[k];
					}
				}
				if ( wKeep != UINT32_MAX && wDrop != UINT32_MAX ) {
					const auto& wk = wedges[wKeep];
					const auto& wd = wedges[wDrop];
					// Only merge wedges that match materialId, surfaceDomain, and smooth normal!
					if ( wk.materialId == wd.materialId && wk.surfaceDomain == wd.surfaceDomain &&
						 simd_dot( wk.normal, wd.normal ) >= 0.7f ) {
						bool dup = false;
						for ( const auto& wp : wedgePairs ) {
							if ( wp.first == wDrop ) {
								dup = true;
								break;
							}
						}
						if ( !dup ) {
							wedgePairs.emplace_back( wDrop, wKeep );
							// Interpolate matched wedge attributes smoothly along edge (never across
							// materials!).
							if ( lerpT > 1e-4f && !gVerts[keep].locked ) {
								auto& dst = wedges[wKeep];
								const simd_float3 bn = dst.normal * ( 1.0f - lerpT ) + wd.normal * lerpT;
								const float nLen = simd_length( bn );
								dst.normal = ( nLen > 1e-5f ) ? ( bn / nLen ) : dst.normal;
								dst.uv = dst.uv * ( 1.0f - lerpT ) + wd.uv * lerpT;
								dst.colorRgba8 =
									dag_internal::lerpRgba8( dst.colorRgba8, wd.colorRgba8, lerpT );
							}
						}
					}
				}
			}

			// Mark killed triangles dead.
			for ( const uint32_t kt : killedTris ) {
				if ( tris[kt].alive ) {
					tris[kt].alive = 0u;
					--aliveTris;
				}
			}

			// Update survivor geometric vertex state.
			gVerts[keep].pos = top.targetPos;
			gVerts[keep].qOpt += gVerts[drop].qOpt;
			gVerts[keep].qGeom += gVerts[drop].qGeom;
			gVerts[keep].qGeomPlanes += gVerts[drop].qGeomPlanes;
			gVerts[keep].version += 1u;
			gVerts[drop].alive = 0u;
			gVerts[drop].version += 1u;

			// Splice surviving triangles from `drop` onto `keep` (zero heap allocs!).
			int32_t cur = gVerts[drop].headCorner;
			while ( cur != -1 ) {
				const int32_t nxt = triNext[static_cast<size_t>( cur )];
				const uint32_t tIdx = static_cast<uint32_t>( cur ) / 3u;
				const uint32_t k = static_cast<uint32_t>( cur ) % 3u;
				if ( tris[tIdx].alive && tris[tIdx].g[k] == drop ) {
					tris[tIdx].g[k] = keep;
					const uint32_t oldW = tris[tIdx].w[k];
					// Remap wedge ONLY to a compatible same-material wedge; otherwise retain `oldW` intact!
					for ( const auto& wp : wedgePairs ) {
						if ( wp.first == oldW ) {
							tris[tIdx].w[k] = wp.second;
							break;
						}
					}
					triNext[static_cast<size_t>( cur )] = gVerts[keep].headCorner;
					gVerts[keep].headCorner = cur;
				}
				cur = nxt;
			}
			gVerts[drop].headCorner = -1;

			peakGeomErrSq = std::max( peakGeomErrSq, top.geomErrSq );
			++res.collapsesPerformed;

			// Re-evaluate all edges incident to `keep` deterministically.
			neighbors.clear();
			gatherLiveRing( keep, ringTrisU );
			for ( const uint32_t tIdx : ringTrisU ) {
				const auto& wt = tris[tIdx];
				for ( uint32_t k = 0u; k < 3u; ++k ) {
					if ( wt.g[k] != keep && gVerts[wt.g[k]].alive ) {
						neighbors.push_back( wt.g[k] );
					}
				}
			}
			std::sort( neighbors.begin(), neighbors.end() );
			neighbors.erase( std::unique( neighbors.begin(), neighbors.end() ), neighbors.end() );

			// Update materialSeamEdges if `drop` was on a material seam.
			if ( gVerts[drop].onMaterialSeam && !gVerts[keep].onMaterialSeam ) {
				gVerts[keep].onMaterialSeam = 1u;
			}
			for ( const uint32_t nb : neighbors ) {
				if ( materialSeamEdges.contains( dag_internal::packEdgeKey( drop, nb ) ) ) {
					materialSeamEdges.insert( dag_internal::packEdgeKey( keep, nb ) );
				}
				HeapEntry nextEntry{};
				if ( evaluateCandidate( keep, nb, nextEntry ) ) {
					heap.push( nextEntry );
				}
			}
		}

		// 7. Optional whole-shell micro-prop pruning ONLY for distant coarse HLOD2/3 multi-prop proxies
		//    (NEVER punches partial holes inside a building; removes smallest unlocked whole shells only!).
		if ( opt.allowSmallShellCollapse && aliveTris > opt.targetTriangles && opt.targetTriangles > 0u ) {
			std::vector<uint32_t> compId( gVerts.size(), UINT32_MAX );
			struct ShellInfo {
				uint32_t id = 0u;
				uint32_t triCount = 0u;
				uint32_t minVert = UINT32_MAX;
				float radiusCm = 0.0f;
				bool touchesLocked = false;
			};
			std::vector<ShellInfo> shells;
			std::vector<uint32_t> bfsQueue;
			std::vector<simd_float3> shellPts;

			for ( uint32_t v = 0u; v < gVerts.size(); ++v ) {
				if ( !gVerts[v].alive || compId[v] != UINT32_MAX ) {
					continue;
				}
				gatherLiveRing( v, ringTrisU );
				if ( ringTrisU.empty() ) {
					continue;
				}
				const uint32_t sid = static_cast<uint32_t>( shells.size() );
				ShellInfo info{};
				info.id = sid;
				info.minVert = v;
				bfsQueue.clear();
				shellPts.clear();
				compId[v] = sid;
				bfsQueue.push_back( v );
				for ( size_t q = 0u; q < bfsQueue.size(); ++q ) {
					const uint32_t curV = bfsQueue[q];
					if ( gVerts[curV].locked ) {
						info.touchesLocked = true;
					}
					shellPts.push_back( gVerts[curV].pos );
					gatherLiveRing( curV, ringTrisV );
					for ( const uint32_t tIdx : ringTrisV ) {
						const auto& wt = tris[tIdx];
						for ( uint32_t k = 0u; k < 3u; ++k ) {
							const uint32_t nb = wt.g[k];
							if ( compId[nb] == UINT32_MAX ) {
								compId[nb] = sid;
								bfsQueue.push_back( nb );
							}
						}
					}
				}
				const simd_float4 sp = dag_internal::computeBoundingSphere( shellPts );
				info.radiusCm = sp.w;
				shells.push_back( info );
			}
			for ( const auto& wt : tris ) {
				if ( !wt.alive ) {
					continue;
				}
				const uint32_t sid = compId[wt.g[0]];
				if ( sid < shells.size() ) {
					++shells[sid].triCount;
				}
			}
			std::sort( shells.begin(), shells.end(), []( const ShellInfo& a, const ShellInfo& b ) noexcept {
				if ( a.radiusCm != b.radiusCm ) {
					return a.radiusCm < b.radiusCm;
				}
				if ( a.triCount != b.triCount ) {
					return a.triCount < b.triCount;
				}
				return a.minVert < b.minVert;
			} );

			std::vector<uint8_t> killShell( shells.size(), 0u );
			uint32_t remainingShells = static_cast<uint32_t>( shells.size() );
			for ( const auto& sh : shells ) {
				if ( aliveTris <= opt.targetTriangles || remainingShells <= 1u ) {
					break;
				}
				if ( sh.touchesLocked || sh.triCount == 0u ) {
					continue;
				}
				killShell[sh.id] = 1u;
				aliveTris = ( aliveTris > sh.triCount ) ? ( aliveTris - sh.triCount ) : 0u;
				peakGeomErrSq = std::max( peakGeomErrSq, static_cast<double>( sh.radiusCm ) *
															 static_cast<double>( sh.radiusCm ) );
				++res.smallShellsCollapsed;
				--remainingShells;
			}
			if ( res.smallShellsCollapsed > 0u ) {
				for ( auto& wt : tris ) {
					if ( wt.alive && compId[wt.g[0]] < killShell.size() && killShell[compId[wt.g[0]]] ) {
						wt.alive = 0u;
					}
				}
			}
		}

		// 8. Compact surviving (GeoVert, Wedge) pairs into clean output vertices & triangles.
		engine::core::FlatHashMap<uint64_t, uint32_t> pairToOut( wedges.size() + 32u );
		res.vertices.reserve( std::min( wedges.size(), static_cast<size_t>( aliveTris ) * 3u ) );
		res.triangles.reserve( aliveTris );

		auto emitOutVert = [&]( uint32_t gIdx, uint32_t wIdx ) -> uint32_t {
			const uint64_t pk = ( static_cast<uint64_t>( gIdx ) << 32u ) | static_cast<uint64_t>( wIdx );
			if ( uint32_t* found = pairToOut.findPtr( pk ) ) {
				return *found;
			}
			const uint32_t ni = static_cast<uint32_t>( res.vertices.size() );
			const auto& wd = wedges[wIdx];
			QemVertex ov{};
			ov.posCm = gVerts[gIdx].pos;
			ov.normal = wd.normal;
			ov.uv = wd.uv;
			ov.colorRgba8 = wd.colorRgba8;
			ov.materialId = wd.materialId;
			ov.surfaceDomain = wd.surfaceDomain;
			ov.flags = wd.flags;
			ov.locked = gVerts[gIdx].locked;
			res.vertices.push_back( ov );
			pairToOut.insert_or_assign( pk, ni );
			return ni;
		};

		for ( const auto& wt : tris ) {
			if ( !wt.alive ) {
				continue;
			}
			const uint32_t i0 = emitOutVert( wt.g[0], wt.w[0] );
			const uint32_t i1 = emitOutVert( wt.g[1], wt.w[1] );
			const uint32_t i2 = emitOutVert( wt.g[2], wt.w[2] );
			if ( i0 == i1 || i1 == i2 || i2 == i0 ) {
				continue;
			}
			res.triangles.push_back(
				QemTriangle{ i0, i1, i2, wt.materialId, wt.surfaceDomain, wt.filterBits, 0u } );
		}
		res.maxErrorCm = static_cast<float>( std::sqrt( std::max( 0.0, peakGeomErrSq ) ) );
		return res;
	}
};

// ============================================================================
// Octahedral Vista Impostor Baker (2..8 Tri Cards + 8x8 View-Interpolated Atlas)
// ============================================================================
struct BakedOctahedralImpostor {
	OctahedralImpostorCard card{};
	std::vector<OctahedralViewSample> samples{}; // gridSize * gridSize view cells
};

class OctahedralImpostorBaker {
public:
	[[nodiscard]] static BakedOctahedralImpostor
	bake( std::span<const QemVertex> vertices, std::span<const QemTriangle> triangles, simd_float4 boundSphere,
		  uint32_t gridSize = 8u, uint32_t cardTriangles = 6u, bool hemiMode = true, uint32_t atlasSlice = 0u,
		  float sourceErrorCm = 100.0f ) {
		BakedOctahedralImpostor out{};
		const uint32_t gs = std::clamp( gridSize, 2u, 255u );
		const uint32_t trisOnCard = std::clamp( cardTriangles, 2u, 15u );
		const uint32_t hemiFlag = hemiMode ? 1u : 0u;

		out.card.centerRadius = boundSphere;
		out.card.atlasUvMinScale = simd_float4{ 0.0f, 0.0f, 1.0f, 1.0f };
		out.card.gridAndCardInfo = dagPackImpostorInfo( gs, gs, trisOnCard, hemiFlag, atlasSlice );
		out.card.sourceErrorHalf = dagFloatToHalf( std::clamp( sourceErrorCm, 0.1f, 65504.0f ) );
		out.card.materialId = triangles.empty() ? 0u : triangles[0].materialId;

		// Precompute triangle face normals, areas, and mean RGBA colors.
		struct TriCache {
			simd_float3 n;
			float area;
			simd_float4 rgba;
		};
		std::vector<TriCache> triCache;
		triCache.reserve( triangles.size() );
		simd_float4 globalRgba{ 0.0f, 0.0f, 0.0f, 0.0f };
		simd_float3 globalNorm{ 0.0f, 0.0f, 0.0f };
		float totalArea = 0.0f;

		auto unpackColor = []( uint32_t c ) noexcept -> simd_float4 {
			return simd_float4{ float( c & 0xFFu ), float( ( c >> 8u ) & 0xFFu ), float( ( c >> 16u ) & 0xFFu ),
								float( ( c >> 24u ) & 0xFFu ) } *
				   ( 1.0f / 255.0f );
		};

		for ( const auto& t : triangles ) {
			const auto& v0 = vertices[t.i0];
			const auto& v1 = vertices[t.i1];
			const auto& v2 = vertices[t.i2];
			const simd_float3 cr = simd_cross( v1.posCm - v0.posCm, v2.posCm - v0.posCm );
			const float a2 = simd_length( cr );
			if ( a2 <= 1e-6f ) {
				continue;
			}
			const simd_float3 fn = cr / a2;
			const float area = 0.5f * a2;
			const simd_float4 c =
				( unpackColor( v0.colorRgba8 ) + unpackColor( v1.colorRgba8 ) + unpackColor( v2.colorRgba8 ) ) *
				( 1.0f / 3.0f );
			triCache.push_back( TriCache{ fn, area, c } );
			globalRgba += c * area;
			globalNorm += fn * area;
			totalArea += area;
		}

		auto packRgba = []( simd_float4 c ) noexcept -> uint32_t {
			const uint32_t r = static_cast<uint32_t>( std::clamp( std::lrintf( c.x * 255.0f ), 0l, 255l ) );
			const uint32_t g = static_cast<uint32_t>( std::clamp( std::lrintf( c.y * 255.0f ), 0l, 255l ) );
			const uint32_t b = static_cast<uint32_t>( std::clamp( std::lrintf( c.z * 255.0f ), 0l, 255l ) );
			const uint32_t a = static_cast<uint32_t>( std::clamp( std::lrintf( c.w * 255.0f ), 0l, 255l ) );
			return r | ( g << 8u ) | ( b << 16u ) | ( a << 24u );
		};

		const simd_float4 meanRgba =
			( totalArea > 1e-5f ) ? ( globalRgba / totalArea ) : simd_float4{ 0.75f, 0.75f, 0.75f, 1.0f };
		const float gnLen = simd_length( globalNorm );
		const simd_float3 meanNorm =
			( gnLen > 1e-5f ) ? ( globalNorm / gnLen ) : simd_float3{ 0.0f, 0.0f, 1.0f };
		out.card.albedoTintRgba8 = packRgba( meanRgba );
		dagEncodeOctNormal( meanNorm, out.card.dominantNormalOct[0], out.card.dominantNormalOct[1] );

		// Bake every (gx, gy) octahedral view cell analytically by projecting front-facing triangles onto
		// viewDir!
		out.samples.resize( static_cast<size_t>( gs ) * static_cast<size_t>( gs ) );
		const float invDen = 1.0f / static_cast<float>( gs - 1u );
		for ( uint32_t gy = 0u; gy < gs; ++gy ) {
			for ( uint32_t gx = 0u; gx < gs; ++gx ) {
				const simd_float2 uv{ static_cast<float>( gx ) * invDen, static_cast<float>( gy ) * invDen };
				const simd_float3 viewDir = dagOctUvToDir( uv, hemiFlag );

				simd_float4 accumRgba{ 0.0f, 0.0f, 0.0f, 0.0f };
				simd_float3 accumNorm{ 0.0f, 0.0f, 0.0f };
				float projAreaSum = 0.0f;

				for ( const auto& tc : triCache ) {
					const float ndotv = simd_dot( tc.n, viewDir );
					if ( ndotv > 0.0f ) {
						const float w = tc.area * ndotv;
						accumRgba += tc.rgba * w;
						accumNorm += tc.n * w;
						projAreaSum += w;
					}
				}

				OctahedralViewSample s{};
				if ( projAreaSum > 1e-5f ) {
					simd_float4 col = accumRgba / projAreaSum;
					col.w = std::clamp(
						projAreaSum / std::max( 3.14159265f * boundSphere.w * boundSphere.w * 0.25f, 1.0f ),
						0.1f, 1.0f );
					s.albedoRgba8 = packRgba( col );
					const float nl = simd_length( accumNorm );
					const simd_float3 sn = ( nl > 1e-5f ) ? ( accumNorm / nl ) : viewDir;
					dagEncodeOctNormal( sn, s.octNx, s.octNy );
				} else {
					s.albedoRgba8 = out.card.albedoTintRgba8;
					dagEncodeOctNormal( viewDir, s.octNx, s.octNy );
				}
				out.samples[gy * gs + gx] = s;
			}
		}
		return out;
	}

	// Exact CPU reference matching evaluateOctahedralImpostorKernel in ClusterLodDag.metal!
	[[nodiscard]] static OctahedralImpostorEval
	sampleViewInterpolated( const OctahedralImpostorCard& card, std::span<const OctahedralViewSample> samples,
							simd_float3 viewDir ) noexcept {
		const uint32_t gw = std::max( dagImpostorGridW( card ), 2u );
		const uint32_t gh = std::max( dagImpostorGridH( card ), 2u );
		const uint32_t hemi = dagImpostorHemiMode( card );
		const simd_float2 octUv = dagDirToOctUv( viewDir, hemi );
		const float gx = octUv.x * static_cast<float>( gw - 1u );
		const float gy = octUv.y * static_cast<float>( gh - 1u );
		const uint32_t ix = std::min( static_cast<uint32_t>( std::floor( gx ) ), gw - 2u );
		const uint32_t iy = std::min( static_cast<uint32_t>( std::floor( gy ) ), gh - 2u );
		const float fx = std::clamp( gx - static_cast<float>( ix ), 0.0f, 1.0f );
		const float fy = std::clamp( gy - static_cast<float>( iy ), 0.0f, 1.0f );

		uint32_t c0x = ix, c0y = iy;
		uint32_t c1x = ix, c1y = iy;
		uint32_t c2x = ix + 1u, c2y = iy + 1u;
		float w0 = 0.0f, w1 = 0.0f, w2 = 0.0f;
		if ( fx >= fy ) {
			c1x = ix + 1u;
			c1y = iy;
			w0 = 1.0f - fx;
			w1 = fx - fy;
			w2 = fy;
		} else {
			c1x = ix;
			c1y = iy + 1u;
			w0 = 1.0f - fy;
			w1 = fy - fx;
			w2 = fx;
		}

		const auto& s0 = samples[c0y * gw + c0x];
		const auto& s1 = samples[c1y * gw + c1x];
		const auto& s2 = samples[c2y * gw + c2x];

		auto unpackRgba = []( uint32_t p ) noexcept -> simd_float4 {
			return simd_float4{ float( p & 0xFFu ), float( ( p >> 8u ) & 0xFFu ), float( ( p >> 16u ) & 0xFFu ),
								float( ( p >> 24u ) & 0xFFu ) } *
				   ( 1.0f / 255.0f );
		};

		const simd_float4 a0 = unpackRgba( s0.albedoRgba8 );
		const simd_float4 a1 = unpackRgba( s1.albedoRgba8 );
		const simd_float4 a2 = unpackRgba( s2.albedoRgba8 );
		const simd_float3 n0 = dagDecodeOctNormal( s0.octNx, s0.octNy );
		const simd_float3 n1 = dagDecodeOctNormal( s1.octNx, s1.octNy );
		const simd_float3 n2 = dagDecodeOctNormal( s2.octNx, s2.octNy );

		// Alpha-weighted albedo & normal blending matching ClusterLodDag.metal (eliminates silhouette halos!).
		const float aw0 = w0 * a0.w;
		const float aw1 = w1 * a1.w;
		const float aw2 = w2 * a2.w;
		const float awSum = aw0 + aw1 + aw2;
		const float blendAlpha = a0.w * w0 + a1.w * w1 + a2.w * w2;
		simd_float3 blendRgb{ 0.0f, 0.0f, 0.0f };
		simd_float3 blendN{ 0.0f, 0.0f, 1.0f };
		if ( awSum > 1e-5f ) {
			const float invAw = 1.0f / awSum;
			blendRgb = ( a0.xyz * aw0 + a1.xyz * aw1 + a2.xyz * aw2 ) * invAw;
			blendN = ( n0 * aw0 + n1 * aw1 + n2 * aw2 ) * invAw;
		} else {
			blendRgb = a0.xyz * w0 + a1.xyz * w1 + a2.xyz * w2;
			blendN = n0 * w0 + n1 * w1 + n2 * w2;
		}
		const simd_float4 blendAlbedo{ blendRgb.x, blendRgb.y, blendRgb.z, blendAlpha };
		const float nLen = simd_length( blendN );
		const simd_float3 unitN = ( nLen > 1e-5f ) ? ( blendN / nLen ) : simd_float3{ 0.0f, 0.0f, 1.0f };

		OctahedralImpostorEval out{};
		out.albedoRgba = blendAlbedo;
		out.normalAndU = simd_float4{ unitN.x, unitN.y, unitN.z, octUv.x };
		out.weightsAndV = simd_float4{ w0, w1, w2, octUv.y };
		return out;
	}
};

// ============================================================================
// Cooked Cluster-LOD DAG Asset (Strict Opt-In Composition — 0 B when unused!)
// ============================================================================
struct DagInvariantReport {
	bool ok = true;
	uint32_t nodesChecked = 0u;
	uint32_t errorMonotonicityViolations = 0u;
	uint32_t sphereContainmentViolations = 0u;
	uint32_t parentMetadataMismatchViolations = 0u;
	uint32_t childRangeViolations = 0u;
	uint32_t meshletLimitViolations = 0u;
	float maxContainmentSlackCm = 0.0f;
};

struct ClusterDagAsset {
	std::vector<ClusterDagNode> nodes{};
	std::vector<ClusterMeshletDesc> meshlets{};
	std::vector<CompactClusterVertex> vertices{};
	std::vector<uint8_t> localIndices{}; // 1 byte/index = 3 bytes/triangle!
	std::vector<OctahedralImpostorCard> impostors{};
	std::vector<OctahedralViewSample> impostorSamples{};
	std::vector<uint32_t> rootIndices{};

	float quantStepCm = 0.125f;
	uint32_t levelCount = 0u;
	uint32_t streamingPageCount = 0u;
	uint32_t leafTriangleCount = 0u;
	uint32_t leafVertexCount = 0u;
	uint64_t geometryHash = 0ull;
	uint32_t threadsUsed = 1u;
	double buildTimeMs = 0.0;
	uint32_t totalCrossGroupCutEdges = 0u;
	float meanGroupBoundingRadiusCm = 0.0f;
	uint32_t multilevelGroupCount = 0u;
	uint32_t simpleStaticClusterCount = 0u;
	uint32_t complexDeformingClusterCount = 0u;
	bool isComplexDeforming = false;

	[[nodiscard]] size_t totalGpuBytes() const noexcept {
		return nodes.size() * sizeof( ClusterDagNode ) + meshlets.size() * sizeof( ClusterMeshletDesc ) +
			   vertices.size() * sizeof( CompactClusterVertex ) + localIndices.size() * sizeof( uint8_t ) +
			   impostors.size() * sizeof( OctahedralImpostorCard ) +
			   impostorSamples.size() * sizeof( OctahedralViewSample ) +
			   rootIndices.size() * sizeof( uint32_t );
	}

	[[nodiscard]] double bytesPerNode() const noexcept {
		return nodes.empty()
				   ? 0.0
				   : ( static_cast<double>( nodes.size() * sizeof( ClusterDagNode ) ) / nodes.size() );
	}

	[[nodiscard]] double bytesPerVertex() const noexcept {
		return vertices.empty() ? 0.0
								: ( static_cast<double>( vertices.size() * sizeof( CompactClusterVertex ) ) /
									vertices.size() );
	}

	[[nodiscard]] simd_float3 decodeVertexPosCm( uint32_t nodeIdx, uint32_t vertIdx ) const noexcept {
		const auto& n = nodes[nodeIdx];
		const auto& v = vertices[vertIdx];
		return simd_float3{ n.boundSphere.x + static_cast<float>( v.px ) * quantStepCm,
							n.boundSphere.y + static_cast<float>( v.py ) * quantStepCm,
							n.boundSphere.z + static_cast<float>( v.pz ) * quantStepCm };
	}

	// Formally verifies ALL mathematical DAG invariants across EVERY node and meshlet!
	[[nodiscard]] DagInvariantReport
	verifyInvariants( uint32_t maxMeshletVerts = kDagMaxMeshletVertices,
					  uint32_t maxMeshletTris = kDagMaxMeshletTriangles ) const noexcept {
		DagInvariantReport rep{};
		rep.nodesChecked = static_cast<uint32_t>( nodes.size() );
		const uint32_t vCap = std::clamp<uint32_t>( maxMeshletVerts, 3u, 256u );
		const uint32_t tCap = std::clamp<uint32_t>( maxMeshletTris, 1u, 1024u );

		for ( uint32_t i = 0u; i < static_cast<uint32_t>( nodes.size() ); ++i ) {
			const auto& p = nodes[i];
			const uint32_t flags = dagNodeFlags( p );
			const uint32_t firstChild = dagNodeFirstChild( p );
			const uint32_t childCount = dagNodeChildCount( p );
			const uint32_t mOff = dagNodeMeshletOffset( p );
			const uint32_t mCnt = dagNodeMeshletCount( p );

			if ( ( flags & kDagFlagImpostor ) == 0u ) {
				if ( mOff + mCnt > meshlets.size() ) {
					++rep.meshletLimitViolations;
				} else {
					for ( uint32_t m = 0u; m < mCnt; ++m ) {
						const auto& md = meshlets[mOff + m];
						if ( md.vertexCount > vCap || md.triangleCount > tCap ||
							 md.vertexOffset + md.vertexCount > vertices.size() ||
							 md.triangleOffset + uint32_t( md.triangleCount ) * 3u > localIndices.size() ) {
							++rep.meshletLimitViolations;
						}
					}
				}
			} else if ( mOff >= impostors.size() ) {
				++rep.meshletLimitViolations;
			}

			if ( childCount == 0u ) {
				continue;
			}
			if ( firstChild == kDagNoChild || firstChild + childCount > nodes.size() ) {
				++rep.childRangeViolations;
				continue;
			}

			const float pErr = dagHalfToFloat( p.selfErrorHalf );
			for ( uint32_t c = 0u; c < childCount; ++c ) {
				const auto& ch = nodes[firstChild + c];
				const float cErr = dagHalfToFloat( ch.selfErrorHalf );
				if ( !( pErr > cErr ) ) {
					++rep.errorMonotonicityViolations;
				}
				const float dist = simd_length( ch.boundSphere.xyz - p.boundSphere.xyz );
				const float slack = ( dist + ch.boundSphere.w ) - p.boundSphere.w;
				if ( slack > 1e-3f ) {
					++rep.sphereContainmentViolations;
					rep.maxContainmentSlackCm = std::max( rep.maxContainmentSlackCm, slack );
				}
				if ( ch.parentErrorHalf != p.selfErrorHalf ||
					 simd_length( ch.parentSphere.xyz - p.boundSphere.xyz ) > 1e-4f ||
					 std::fabs( ch.parentSphere.w - p.boundSphere.w ) > 1e-4f ) {
					++rep.parentMetadataMismatchViolations;
				}
			}
		}

		rep.ok = ( rep.errorMonotonicityViolations == 0u ) && ( rep.sphereContainmentViolations == 0u ) &&
				 ( rep.parentMetadataMismatchViolations == 0u ) && ( rep.childRangeViolations == 0u ) &&
				 ( rep.meshletLimitViolations == 0u );
		return rep;
	}
};

// ============================================================================
// CPU Reference Traversal Result (1:1 Oracle for GPU Metal Verification!)
// ============================================================================
struct CpuDagTraversalResult {
	std::vector<VisibleClusterDraw> draws{};
	DagTraversalStats stats{};
};

// ============================================================================
// Nanite-Class Bottom-Up Meshlet-Cluster DAG Builder (18-Core Deterministic!)
// ============================================================================
struct ClusterDagBuildOptions {
	bool generateVistaImpostor = true;
	bool lockOpenBoundaries = true;
	bool twoSided = false;
	uint32_t maxThreads = 0u; // 0 = all 18 M5 Max cores via allCoreTeam()
	bool complexDeforming = false;
	bool alphaMasked = false;
	bool foliage = false;
};

class ClusterDagBuilder {
	struct RawMeshlet {
		std::vector<QemVertex> vertices{};
		std::vector<QemTriangle> triangles{}; // local vertex indices 0..vertices.size()-1
		simd_float4 boundSphere{ 0.0f, 0.0f, 0.0f, 0.0f };
		int8_t normalCone[4]{ 0, 0, 0, 127 };
		uint16_t materialId = 0u;
		uint16_t flags = 0u;
	};

	struct TempDagNode {
		std::vector<RawMeshlet> meshlets{};
		std::vector<QemVertex> mergedVerts{};
		std::vector<QemTriangle> mergedTris{};
		simd_float4 boundSphere{ 0.0f, 0.0f, 0.0f, 0.0f };
		int8_t normalCone[4]{ 0, 0, 0, 127 };
		uint16_t selfErrorHalf = 0u;
		uint32_t flags = 0u;
		std::vector<uint32_t> prevLevelChildren{};
		uint32_t level = 0u;
		uint32_t mortonCode = 0u;
	};

	// Spatial + connectivity greedy meshlet partitioner (<= 64 verts / <= 126 tris).
	static std::vector<RawMeshlet> partitionIntoMeshlets( std::span<const QemVertex> verts,
														  std::span<const QemTriangle> tris, uint32_t maxVerts,
														  uint32_t maxTris, bool twoSided,
														  uint16_t extraClusterFlags = kDagClusterFlagSimpleStatic ) {
		std::vector<RawMeshlet> out;
		if ( verts.empty() || tris.empty() ) {
			return out;
		}
		const uint32_t vLimit = std::clamp<uint32_t>( maxVerts, 3u, 256u );
		const uint32_t tLimit = std::clamp<uint32_t>( maxTris, 1u, 1024u );
		const uint32_t nTris = static_cast<uint32_t>( tris.size() );

		// Compute centroids & global AABB for deterministic 3D Morton ordering.
		std::vector<simd_float3> centroids( nTris );
		simd_float3 bmin{ std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
						  std::numeric_limits<float>::max() };
		simd_float3 bmax{ -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
						  -std::numeric_limits<float>::max() };
		for ( uint32_t t = 0u; t < nTris; ++t ) {
			const simd_float3 c =
				( verts[tris[t].i0].posCm + verts[tris[t].i1].posCm + verts[tris[t].i2].posCm ) *
				( 1.0f / 3.0f );
			centroids[t] = c;
			bmin = simd_min( bmin, c );
			bmax = simd_max( bmax, c );
		}
		const simd_float3 ext = simd_max( bmax - bmin, simd_float3{ 1e-3f, 1e-3f, 1e-3f } );
		const simd_float3 invExt{ 1.0f / ext.x, 1.0f / ext.y, 1.0f / ext.z };

		std::vector<uint32_t> triMorton( nTris );
		std::vector<uint32_t> order( nTris );
		for ( uint32_t t = 0u; t < nTris; ++t ) {
			triMorton[t] = dag_internal::morton3D( centroids[t], bmin, invExt );
			order[t] = t;
		}
		std::sort( order.begin(), order.end(), [&]( uint32_t a, uint32_t b ) noexcept {
			if ( tris[a].materialId != tris[b].materialId ) {
				return tris[a].materialId < tris[b].materialId;
			}
			if ( triMorton[a] != triMorton[b] ) {
				return triMorton[a] < triMorton[b];
			}
			return a < b;
		} );

		// Build geometric-vertex -> incident-triangle CSR adjacency so meshlets stay tight & connected.
		const double invEps = 1000.0;
		engine::core::FlatHashMap<dag_internal::QuantPosKey, uint32_t, dag_internal::QuantPosKeyHash> posMap(
			verts.size() * 2u + 16u );
		std::vector<uint32_t> vPosId( verts.size(), 0u );
		uint32_t posCount = 0u;
		for ( size_t i = 0u; i < verts.size(); ++i ) {
			const auto key = dag_internal::QuantPosKey::fromPos( verts[i].posCm, invEps );
			if ( uint32_t* found = posMap.findPtr( key ) ) {
				vPosId[i] = *found;
			} else {
				vPosId[i] = posCount;
				posMap.insert_or_assign( key, posCount );
				++posCount;
			}
		}
		std::vector<uint32_t> vertTriDeg( posCount, 0u );
		for ( uint32_t t = 0u; t < nTris; ++t ) {
			++vertTriDeg[vPosId[tris[t].i0]];
			++vertTriDeg[vPosId[tris[t].i1]];
			++vertTriDeg[vPosId[tris[t].i2]];
		}
		std::vector<uint32_t> vertTriOff( posCount + 1u, 0u );
		for ( uint32_t p = 0u; p < posCount; ++p ) {
			vertTriOff[p + 1u] = vertTriOff[p] + vertTriDeg[p];
		}
		std::vector<uint32_t> vertTriData( vertTriOff[posCount], 0u );
		std::vector<uint32_t> writeHead = vertTriOff;
		for ( uint32_t t = 0u; t < nTris; ++t ) {
			vertTriData[writeHead[vPosId[tris[t].i0]]++] = t;
			vertTriData[writeHead[vPosId[tris[t].i1]]++] = t;
			vertTriData[writeHead[vPosId[tris[t].i2]]++] = t;
		}

		std::vector<uint8_t> triUsed( nTris, 0u );
		std::vector<uint32_t> vertStamp( verts.size(), 0u );
		std::vector<uint32_t> vertLocalIdx( verts.size(), 0u );
		std::vector<uint32_t> posStamp( posCount, 0u );
		uint32_t curStamp = 1u;

		std::vector<uint32_t> frontier;
		frontier.reserve( 256u );
		std::vector<simd_float3> meshletPts;
		std::vector<simd_float3> meshletNormals;
		size_t seedCursor = 0u;

		while ( true ) {
			while ( seedCursor < order.size() && triUsed[order[seedCursor]] ) {
				++seedCursor;
			}
			if ( seedCursor >= order.size() ) {
				break;
			}
			const uint32_t seed = order[seedCursor];
			const uint16_t matId = tris[seed].materialId;

			RawMeshlet ml{};
			ml.materialId = matId;
			ml.flags = static_cast<uint16_t>( ( twoSided ? kDagFlagTwoSided : 0u ) | extraClusterFlags );
			ml.vertices.reserve( vLimit );
			ml.triangles.reserve( tLimit );
			meshletPts.clear();
			meshletNormals.clear();
			frontier.clear();
			++curStamp;

			simd_float3 centerSum{ 0.0f, 0.0f, 0.0f };
			auto addTriToMeshlet = [&]( uint32_t tIdx ) {
				triUsed[tIdx] = 1u;
				const auto& srcT = tris[tIdx];
				uint32_t localI[3];
				const uint32_t srcI[3] = { srcT.i0, srcT.i1, srcT.i2 };
				for ( uint32_t k = 0u; k < 3u; ++k ) {
					const uint32_t gv = srcI[k];
					if ( vertStamp[gv] != curStamp ) {
						vertStamp[gv] = curStamp;
						vertLocalIdx[gv] = static_cast<uint32_t>( ml.vertices.size() );
						ml.vertices.push_back( verts[gv] );
						meshletPts.push_back( verts[gv].posCm );
					}
					localI[k] = vertLocalIdx[gv];
					const uint32_t pid = vPosId[gv];
					if ( posStamp[pid] != curStamp ) {
						posStamp[pid] = curStamp;
						for ( uint32_t e = vertTriOff[pid]; e < vertTriOff[pid + 1u]; ++e ) {
							const uint32_t nb = vertTriData[e];
							if ( !triUsed[nb] && tris[nb].materialId == matId ) {
								frontier.push_back( nb );
							}
						}
					}
				}
				ml.triangles.push_back( QemTriangle{ localI[0], localI[1], localI[2], srcT.materialId,
													 srcT.surfaceDomain, srcT.filterBits, 0u } );
				centerSum += centroids[tIdx];
				const simd_float3 cr = simd_cross( verts[srcT.i1].posCm - verts[srcT.i0].posCm,
												   verts[srcT.i2].posCm - verts[srcT.i0].posCm );
				const float cl = simd_length( cr );
				if ( cl > 1e-7f ) {
					meshletNormals.push_back( cr / cl );
				}
			};

			addTriToMeshlet( seed );

			while ( ml.triangles.size() < tLimit ) {
				const simd_float3 curCenter = centerSum / static_cast<float>( ml.triangles.size() );
				uint32_t bestTri = UINT32_MAX;
				int32_t bestShared = -1;
				float bestDistSq = std::numeric_limits<float>::max();

				size_t writeF = 0u;
				for ( size_t f = 0u; f < frontier.size(); ++f ) {
					const uint32_t cand = frontier[f];
					if ( triUsed[cand] ) {
						continue;
					}
					frontier[writeF++] = cand;
					const auto& ct = tris[cand];
					uint32_t addedVerts = 0u;
					int32_t sharedVerts = 0;
					const uint32_t ci[3] = { ct.i0, ct.i1, ct.i2 };
					for ( uint32_t k = 0u; k < 3u; ++k ) {
						if ( vertStamp[ci[k]] == curStamp ) {
							++sharedVerts;
						} else {
							++addedVerts;
						}
					}
					if ( ml.vertices.size() + addedVerts > vLimit ) {
						continue;
					}
					const float dSq = simd_length_squared( centroids[cand] - curCenter );
					if ( sharedVerts > bestShared || ( sharedVerts == bestShared && dSq < bestDistSq ) ||
						 ( sharedVerts == bestShared && dSq == bestDistSq && cand < bestTri ) ) {
						bestShared = sharedVerts;
						bestDistSq = dSq;
						bestTri = cand;
					}
				}
				frontier.resize( writeF );

				if ( bestTri == UINT32_MAX ) {
					// If meshlet is tiny (< 16 tris), greedily pull next spatially adjacent same-material tri
					// in Morton order so disconnected micro-components pack cleanly into compact meshlets.
					if ( ml.triangles.size() < 16u ) {
						for ( size_t s = seedCursor; s < order.size() && s < seedCursor + 64u; ++s ) {
							const uint32_t cand = order[s];
							if ( triUsed[cand] || tris[cand].materialId != matId ) {
								continue;
							}
							const auto& ct = tris[cand];
							uint32_t addedVerts = 0u;
							if ( vertStamp[ct.i0] != curStamp ) {
								++addedVerts;
							}
							if ( vertStamp[ct.i1] != curStamp ) {
								++addedVerts;
							}
							if ( vertStamp[ct.i2] != curStamp ) {
								++addedVerts;
							}
							if ( ml.vertices.size() + addedVerts <= vLimit ) {
								bestTri = cand;
								break;
							}
						}
					}
					if ( bestTri == UINT32_MAX ) {
						break;
					}
				}
				addTriToMeshlet( bestTri );
			}

			ml.boundSphere = dag_internal::computeBoundingSphere( meshletPts );
			dag_internal::packNormalCone( meshletNormals, ml.normalCone );
			out.push_back( std::move( ml ) );
		}
		return out;
	}

	static void computeNodeCone( const std::vector<RawMeshlet>& meshlets, int8_t outCone[4] ) noexcept {
		std::vector<simd_float3> normals;
		size_t totalTris = 0u;
		for ( const auto& ml : meshlets ) {
			totalTris += ml.triangles.size();
		}
		normals.reserve( totalTris );
		for ( const auto& ml : meshlets ) {
			for ( const auto& t : ml.triangles ) {
				const simd_float3 cr = simd_cross( ml.vertices[t.i1].posCm - ml.vertices[t.i0].posCm,
												   ml.vertices[t.i2].posCm - ml.vertices[t.i0].posCm );
				const float cl = simd_length( cr );
				if ( cl > 1e-7f ) {
					normals.push_back( cr / cl );
				}
			}
		}
		dag_internal::packNormalCone( normals, outCone );
	}

	// ========================================================================
	// METIS-Class Multilevel Balanced Cluster Graph Partitioner
	//   1. Exact topological shared-edge + shared-vertex dual graph construction
	//   2. Heavy-Edge Matching (HEM) multilevel coarsening with spatial compactness
	//   3. Multi-start balanced recursive bisection (GGGP + coarse 2-way FM/KL)
	//   4. Multilevel uncoarsening with k-way FM boundary moves (KL prefix rollback)
	//      and KL pairwise balanced boundary swaps minimizing BOTH cross-group
	//      shared edges and cluster bounding-sphere growth!
	// 100% deterministic (identical on 1T and 18T!).
	// ========================================================================
	struct ClusterDualEdge {
		uint32_t to = 0u;
		uint32_t weight = 0u;
		uint32_t topoEdges = 0u;
	};

	struct ClusterDualGraph {
		uint32_t numNodes = 0u;
		std::vector<uint32_t> nodeWeight{};
		std::vector<uint32_t> meshletCost{};
		std::vector<simd_float4> boundSphere{};
		std::vector<uint32_t> morton{};
		std::vector<std::vector<ClusterDualEdge>> adj{};
	};

	struct PartitionQualityMetrics {
		uint32_t cutEdges = 0u;
		float meanSphereRadiusCm = 0.0f;
	};

	static ClusterDualGraph buildClusterDualGraph( std::span<const TempDagNode> prevLvl,
												   std::span<const uint32_t> nodeMorton,
												   double invPosEps ) {
		const uint32_t n = static_cast<uint32_t>( prevLvl.size() );
		ClusterDualGraph g{};
		g.numNodes = n;
		g.nodeWeight.assign( n, 1u );
		g.meshletCost.resize( n, 1u );
		g.boundSphere.resize( n );
		g.morton.assign( nodeMorton.begin(), nodeMorton.end() );
		g.adj.resize( n );

		size_t totalVerts = 0u;
		size_t totalTris = 0u;
		for ( uint32_t i = 0u; i < n; ++i ) {
			g.meshletCost[i] = std::max<uint32_t>( 1u, static_cast<uint32_t>( prevLvl[i].meshlets.size() ) );
			g.boundSphere[i] = prevLvl[i].boundSphere;
			totalVerts += prevLvl[i].mergedVerts.size();
			totalTris += prevLvl[i].mergedTris.size();
		}

		// Map every unique quantized 3D position across all clusters to a compact position ID.
		engine::core::FlatHashMap<dag_internal::QuantPosKey, uint32_t, dag_internal::QuantPosKeyHash> posToId(
			totalVerts * 2u + 64u );
		uint32_t nextPosId = 0u;

		struct KeyOwner {
			uint64_t key;
			uint32_t nodeIdx;
		};
		std::vector<KeyOwner> edgeIncidence;
		edgeIncidence.reserve( totalTris * 3u );
		std::vector<KeyOwner> vertIncidence;
		vertIncidence.reserve( totalVerts );

		std::vector<uint32_t> localPosIds;
		std::vector<uint64_t> localEdges;
		std::vector<uint32_t> localUniquePos;

		for ( uint32_t i = 0u; i < n; ++i ) {
			const auto& nd = prevLvl[i];
			localPosIds.resize( nd.mergedVerts.size() );
			localUniquePos.clear();
			localUniquePos.reserve( nd.mergedVerts.size() );
			for ( size_t v = 0u; v < nd.mergedVerts.size(); ++v ) {
				const auto pk = dag_internal::QuantPosKey::fromPos( nd.mergedVerts[v].posCm, invPosEps );
				uint32_t pid = 0u;
				if ( uint32_t* found = posToId.findPtr( pk ) ) {
					pid = *found;
				} else {
					pid = nextPosId++;
					posToId.insert_or_assign( pk, pid );
				}
				localPosIds[v] = pid;
				localUniquePos.push_back( pid );
			}
			std::sort( localUniquePos.begin(), localUniquePos.end() );
			localUniquePos.erase( std::unique( localUniquePos.begin(), localUniquePos.end() ),
								  localUniquePos.end() );
			for ( const uint32_t pid : localUniquePos ) {
				vertIncidence.push_back( KeyOwner{ static_cast<uint64_t>( pid ), i } );
			}

			localEdges.clear();
			localEdges.reserve( nd.mergedTris.size() * 3u );
			for ( const auto& t : nd.mergedTris ) {
				if ( t.i0 >= localPosIds.size() || t.i1 >= localPosIds.size() || t.i2 >= localPosIds.size() ) {
					continue;
				}
				const uint32_t p0 = localPosIds[t.i0];
				const uint32_t p1 = localPosIds[t.i1];
				const uint32_t p2 = localPosIds[t.i2];
				if ( p0 != p1 ) {
					localEdges.push_back( dag_internal::packEdgeKey( p0, p1 ) );
				}
				if ( p1 != p2 ) {
					localEdges.push_back( dag_internal::packEdgeKey( p1, p2 ) );
				}
				if ( p2 != p0 ) {
					localEdges.push_back( dag_internal::packEdgeKey( p2, p0 ) );
				}
			}
			std::sort( localEdges.begin(), localEdges.end() );
			localEdges.erase( std::unique( localEdges.begin(), localEdges.end() ), localEdges.end() );
			for ( const uint64_t ek : localEdges ) {
				edgeIncidence.push_back( KeyOwner{ ek, i } );
			}
		}

		auto sortKeyOwner = []( const KeyOwner& a, const KeyOwner& b ) noexcept {
			if ( a.key != b.key ) {
				return a.key < b.key;
			}
			return a.nodeIdx < b.nodeIdx;
		};
		std::sort( edgeIncidence.begin(), edgeIncidence.end(), sortKeyOwner );
		std::sort( vertIncidence.begin(), vertIncidence.end(), sortKeyOwner );

		struct PairAcc {
			uint32_t topoEdges = 0u;
			uint32_t sharedVerts = 0u;
		};
		engine::core::FlatHashMap<uint64_t, PairAcc> pairMap( size_t( n ) * 12u + 64u );
		std::vector<uint64_t> pairKeys;
		pairKeys.reserve( size_t( n ) * 8u + 64u );

		auto addPair = [&]( uint32_t u, uint32_t v, bool isEdge ) {
			if ( u == v ) {
				return;
			}
			const uint64_t pk = dag_internal::packEdgeKey( u, v );
			if ( PairAcc* acc = pairMap.findPtr( pk ) ) {
				if ( isEdge ) {
					++acc->topoEdges;
				} else {
					++acc->sharedVerts;
				}
			} else {
				PairAcc init{};
				if ( isEdge ) {
					init.topoEdges = 1u;
				} else {
					init.sharedVerts = 1u;
				}
				pairMap.insert_or_assign( pk, init );
				pairKeys.push_back( pk );
			}
		};

		// Exact pair accumulation with ZERO silent node truncation:
		//   - For stars up to 64 incident clusters, emit every exact pair (a < b).
		//   - For extreme high-valence hubs (>64 welded clusters on a single pole/vertex),
		//     sort all incident clusters by Morton code and connect EVERY node to its k=8
		//     spatial ring neighbors in O(runLen * k) so zero clusters are dropped!
		std::vector<uint32_t> hubNodes;
		auto accumulateRuns = [&]( const std::vector<KeyOwner>& inc, bool isEdge ) {
			size_t cur = 0u;
			while ( cur < inc.size() ) {
				size_t end = cur + 1u;
				while ( end < inc.size() && inc[end].key == inc[cur].key ) {
					++end;
				}
				const size_t runLen = end - cur;
				if ( runLen >= 2u ) {
					if ( runLen <= 64u ) {
						for ( size_t a = 0u; a < runLen; ++a ) {
							for ( size_t b = a + 1u; b < runLen; ++b ) {
								addPair( inc[cur + a].nodeIdx, inc[cur + b].nodeIdx, isEdge );
							}
						}
					} else {
						hubNodes.clear();
						hubNodes.reserve( runLen );
						for ( size_t a = 0u; a < runLen; ++a ) {
							hubNodes.push_back( inc[cur + a].nodeIdx );
						}
						std::sort( hubNodes.begin(), hubNodes.end(), [&]( uint32_t a, uint32_t b ) noexcept {
							if ( nodeMorton[a] != nodeMorton[b] ) {
								return nodeMorton[a] < nodeMorton[b];
							}
							return a < b;
						} );
						constexpr size_t kRingK = 8u;
						for ( size_t a = 0u; a < runLen; ++a ) {
							for ( size_t step = 1u; step <= kRingK; ++step ) {
								const size_t b = ( a + step ) % runLen;
								addPair( hubNodes[a], hubNodes[b], isEdge );
							}
						}
					}
				}
				cur = end;
			}
		};
		accumulateRuns( edgeIncidence, true );
		accumulateRuns( vertIncidence, false );

		std::sort( pairKeys.begin(), pairKeys.end() );

		for ( const uint64_t pk : pairKeys ) {
			const uint32_t u = static_cast<uint32_t>( pk >> 32u );
			const uint32_t v = static_cast<uint32_t>( pk & 0xFFFFFFFFu );
			const PairAcc* acc = pairMap.findPtr( pk );
			if ( acc == nullptr ) {
				continue;
			}
			const uint32_t w = acc->topoEdges * 100u + acc->sharedVerts * 8u;
			if ( w == 0u ) {
				continue;
			}
			g.adj[u].push_back( ClusterDualEdge{ v, w, acc->topoEdges } );
			g.adj[v].push_back( ClusterDualEdge{ u, w, acc->topoEdges } );
		}

		// Connect any isolated shell cluster to its nearest spatial neighbor via O(N log N)
		// Morton-ordered bounded window search (eliminates O(N^2) scan on disconnected props!).
		if ( n > 1u ) {
			bool anyIsolated = false;
			for ( uint32_t i = 0u; i < n; ++i ) {
				if ( g.adj[i].empty() ) {
					anyIsolated = true;
					break;
				}
			}
			if ( anyIsolated ) {
				std::vector<uint32_t> mortonOrder( n );
				std::vector<uint32_t> mortonRank( n, 0u );
				for ( uint32_t i = 0u; i < n; ++i ) {
					mortonOrder[i] = i;
				}
				std::sort( mortonOrder.begin(), mortonOrder.end(), [&]( uint32_t a, uint32_t b ) noexcept {
					if ( nodeMorton[a] != nodeMorton[b] ) {
						return nodeMorton[a] < nodeMorton[b];
					}
					return a < b;
				} );
				for ( uint32_t r = 0u; r < n; ++r ) {
					mortonRank[mortonOrder[r]] = r;
				}
				constexpr uint32_t kSpatialWindow = 32u;
				for ( uint32_t i = 0u; i < n; ++i ) {
					if ( !g.adj[i].empty() ) {
						continue;
					}
					const uint32_t rank = mortonRank[i];
					const uint32_t lo = ( rank > kSpatialWindow ) ? ( rank - kSpatialWindow ) : 0u;
					const uint32_t hi = std::min<uint32_t>( n - 1u, rank + kSpatialWindow );
					uint32_t bestNb = UINT32_MAX;
					float bestDSq = std::numeric_limits<float>::max();
					for ( uint32_t r = lo; r <= hi; ++r ) {
						const uint32_t j = mortonOrder[r];
						if ( j == i ) {
							continue;
						}
						const float dSq = simd_length_squared( g.boundSphere[j].xyz - g.boundSphere[i].xyz );
						if ( dSq < bestDSq || ( dSq == bestDSq && j < bestNb ) ) {
							bestDSq = dSq;
							bestNb = j;
						}
					}
					if ( bestNb != UINT32_MAX ) {
						g.adj[i].push_back( ClusterDualEdge{ bestNb, 2u, 0u } );
						g.adj[bestNb].push_back( ClusterDualEdge{ i, 2u, 0u } );
					}
				}
			}
		}

		for ( auto& list : g.adj ) {
			std::sort( list.begin(), list.end(),
					   []( const ClusterDualEdge& a, const ClusterDualEdge& b ) noexcept { return a.to < b.to; } );
		}
		return g;
	}

	static PartitionQualityMetrics
	evaluatePartitionQuality( const ClusterDualGraph& g,
							  const std::vector<std::vector<uint32_t>>& groups ) noexcept {
		PartitionQualityMetrics q{};
		if ( g.numNodes == 0u || groups.empty() ) {
			return q;
		}
		std::vector<uint32_t> part( g.numNodes, UINT32_MAX );
		std::vector<simd_float4> sphBuf;
		double radSum = 0.0;
		uint32_t nonEmpty = 0u;
		for ( uint32_t gi = 0u; gi < static_cast<uint32_t>( groups.size() ); ++gi ) {
			if ( groups[gi].empty() ) {
				continue;
			}
			sphBuf.clear();
			for ( const uint32_t u : groups[gi] ) {
				part[u] = gi;
				sphBuf.push_back( g.boundSphere[u] );
			}
			const simd_float4 merged = dag_internal::mergeBoundingSpheres( sphBuf );
			radSum += static_cast<double>( merged.w );
			++nonEmpty;
		}
		uint64_t doubledCut = 0ull;
		for ( uint32_t u = 0u; u < g.numNodes; ++u ) {
			const uint32_t pu = part[u];
			for ( const auto& e : g.adj[u] ) {
				if ( part[e.to] != pu ) {
					doubledCut += e.topoEdges;
				}
			}
		}
		q.cutEdges = static_cast<uint32_t>( doubledCut / 2ull );
		q.meanSphereRadiusCm = nonEmpty > 0u ? static_cast<float>( radSum / static_cast<double>( nonEmpty ) ) : 0.0f;
		return q;
	}

	static ClusterDualGraph coarsenHeavyEdge( const ClusterDualGraph& fine, uint32_t maxCoarseNodeWeight,
											  std::vector<uint32_t>& outFineToCoarse ) {
		const uint32_t n = fine.numNodes;
		outFineToCoarse.assign( n, UINT32_MAX );
		std::vector<uint32_t> order( n );
		double radSum = 0.0;
		for ( uint32_t i = 0u; i < n; ++i ) {
			order[i] = i;
			radSum += static_cast<double>( fine.boundSphere[i].w );
		}
		const float avgRad = std::max( static_cast<float>( radSum / std::max<uint32_t>( n, 1u ) ), 1.0f );

		std::sort( order.begin(), order.end(), [&]( uint32_t a, uint32_t b ) noexcept {
			if ( fine.nodeWeight[a] != fine.nodeWeight[b] ) {
				return fine.nodeWeight[a] < fine.nodeWeight[b];
			}
			if ( fine.morton[a] != fine.morton[b] ) {
				return fine.morton[a] < fine.morton[b];
			}
			return a < b;
		} );

		ClusterDualGraph coarse{};
		coarse.nodeWeight.reserve( n );
		coarse.meshletCost.reserve( n );
		coarse.boundSphere.reserve( n );
		coarse.morton.reserve( n );

		for ( const uint32_t u : order ) {
			if ( outFineToCoarse[u] != UINT32_MAX ) {
				continue;
			}
			uint32_t bestV = UINT32_MAX;
			double bestScore = -1.0;
			for ( const auto& e : fine.adj[u] ) {
				const uint32_t v = e.to;
				if ( outFineToCoarse[v] != UINT32_MAX ) {
					continue;
				}
				if ( fine.nodeWeight[u] + fine.nodeWeight[v] > maxCoarseNodeWeight ) {
					continue;
				}
				const float dist = simd_length( fine.boundSphere[v].xyz - fine.boundSphere[u].xyz );
				const double score = static_cast<double>( e.weight ) / ( 1.0 + 0.25 * double( dist ) / double( avgRad ) );
				if ( score > bestScore || ( score == bestScore && v < bestV ) ) {
					bestScore = score;
					bestV = v;
				}
			}
			const uint32_t cid = coarse.numNodes++;
			outFineToCoarse[u] = cid;
			if ( bestV != UINT32_MAX ) {
				outFineToCoarse[bestV] = cid;
				coarse.nodeWeight.push_back( fine.nodeWeight[u] + fine.nodeWeight[bestV] );
				coarse.meshletCost.push_back( fine.meshletCost[u] + fine.meshletCost[bestV] );
				const simd_float4 pairSph[2] = { fine.boundSphere[u], fine.boundSphere[bestV] };
				coarse.boundSphere.push_back( dag_internal::mergeBoundingSpheres( pairSph ) );
				coarse.morton.push_back( std::min( fine.morton[u], fine.morton[bestV] ) );
			} else {
				coarse.nodeWeight.push_back( fine.nodeWeight[u] );
				coarse.meshletCost.push_back( fine.meshletCost[u] );
				coarse.boundSphere.push_back( fine.boundSphere[u] );
				coarse.morton.push_back( fine.morton[u] );
			}
		}

		// Contract edges deterministically into coarse graph adjacency lists.
		coarse.adj.resize( coarse.numNodes );
		for ( uint32_t u = 0u; u < n; ++u ) {
			const uint32_t cu = outFineToCoarse[u];
			for ( const auto& e : fine.adj[u] ) {
				const uint32_t cv = outFineToCoarse[e.to];
				if ( cu == cv ) {
					continue;
				}
				coarse.adj[cu].push_back( ClusterDualEdge{ cv, e.weight, e.topoEdges } );
			}
		}
		for ( auto& list : coarse.adj ) {
			if ( list.empty() ) {
				continue;
			}
			std::sort( list.begin(), list.end(),
					   []( const ClusterDualEdge& a, const ClusterDualEdge& b ) noexcept { return a.to < b.to; } );
			size_t wIdx = 0u;
			for ( size_t rIdx = 1u; rIdx < list.size(); ++rIdx ) {
				if ( list[rIdx].to == list[wIdx].to ) {
					list[wIdx].weight += list[rIdx].weight;
					list[wIdx].topoEdges += list[rIdx].topoEdges;
				} else {
					list[++wIdx] = list[rIdx];
				}
			}
			list.resize( wIdx + 1u );
		}
		return coarse;
	}

	// Balanced recursive bisection (multi-start GGGP + coarse 2-way FM/KL refinement).
	static void recursiveBisectGraph( const ClusterDualGraph& g, const std::vector<uint32_t>& subNodes,
									  uint32_t kParts, uint32_t partBase, std::vector<uint32_t>& outPart ) {
		const uint32_t m = static_cast<uint32_t>( subNodes.size() );
		if ( m == 0u ) {
			return;
		}
		if ( kParts <= 1u || m <= 1u ) {
			for ( const uint32_t u : subNodes ) {
				outPart[u] = partBase;
			}
			return;
		}

		const uint32_t kLeft = kParts / 2u;
		const uint32_t kRight = kParts - kLeft;

		// Map global node ID -> local index [0..m-1] inside `subNodes`.
		std::vector<uint32_t> globalToLocal( g.numNodes, UINT32_MAX );
		uint32_t totalW = 0u;
		simd_float3 bmin{ std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
						  std::numeric_limits<float>::max() };
		simd_float3 bmax{ -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
						  -std::numeric_limits<float>::max() };
		double radSum = 0.0;
		for ( uint32_t i = 0u; i < m; ++i ) {
			const uint32_t u = subNodes[i];
			globalToLocal[u] = i;
			totalW += g.nodeWeight[u];
			bmin = simd_min( bmin, g.boundSphere[u].xyz );
			bmax = simd_max( bmax, g.boundSphere[u].xyz );
			radSum += static_cast<double>( g.boundSphere[u].w );
		}
		const float avgRad = std::max( static_cast<float>( radSum / static_cast<double>( m ) ), 1.0f );
		const uint32_t targetLeftW =
			std::clamp<uint32_t>( ( totalW * kLeft + kParts / 2u ) / kParts, 1u, totalW - 1u );

		// Build compact induced local adjacency.
		std::vector<std::vector<ClusterDualEdge>> localAdj( m );
		for ( uint32_t i = 0u; i < m; ++i ) {
			const uint32_t u = subNodes[i];
			for ( const auto& e : g.adj[u] ) {
				const uint32_t lv = globalToLocal[e.to];
				if ( lv != UINT32_MAX ) {
					localAdj[i].push_back( ClusterDualEdge{ lv, e.weight, e.topoEdges } );
				}
			}
		}

		// Pick 4 deterministic extremal / peripheral seeds.
		const simd_float3 ext = bmax - bmin;
		const uint32_t axis = ( ext.x >= ext.y && ext.x >= ext.z ) ? 0u : ( ( ext.y >= ext.z ) ? 1u : 2u );
		auto axisCoord = [&]( uint32_t localIdx ) noexcept -> float {
			const simd_float3 c = g.boundSphere[subNodes[localIdx]].xyz;
			return ( axis == 0u ) ? c.x : ( ( axis == 1u ) ? c.y : c.z );
		};
		uint32_t minAxisSeed = 0u;
		uint32_t maxAxisSeed = 0u;
		for ( uint32_t i = 1u; i < m; ++i ) {
			if ( axisCoord( i ) < axisCoord( minAxisSeed ) ) {
				minAxisSeed = i;
			}
			if ( axisCoord( i ) > axisCoord( maxAxisSeed ) ) {
				maxAxisSeed = i;
			}
		}
		auto bfsFarthest = [&]( uint32_t start ) -> uint32_t {
			std::vector<uint32_t> dist( m, UINT32_MAX );
			std::vector<uint32_t> q;
			q.reserve( m );
			dist[start] = 0u;
			q.push_back( start );
			uint32_t farNode = start;
			for ( size_t head = 0u; head < q.size(); ++head ) {
				const uint32_t cur = q[head];
				farNode = cur;
				for ( const auto& e : localAdj[cur] ) {
					if ( dist[e.to] == UINT32_MAX ) {
						dist[e.to] = dist[cur] + 1u;
						q.push_back( e.to );
					}
				}
			}
			return farNode;
		};
		const uint32_t periphA = bfsFarthest( minAxisSeed );
		const uint32_t periphB = bfsFarthest( periphA );
		const std::array<uint32_t, 4> seeds = { minAxisSeed, maxAxisSeed, periphA, periphB };

		std::vector<uint8_t> bestSide( m, 1u );
		double bestObj = std::numeric_limits<double>::max();
		std::vector<simd_float4> sphL;
		std::vector<simd_float4> sphR;
		sphL.reserve( m );
		sphR.reserve( m );

		const uint32_t maxSingleW = [&]() noexcept {
			uint32_t mw = 1u;
			for ( const uint32_t u : subNodes ) {
				mw = std::max( mw, g.nodeWeight[u] );
			}
			return mw;
		}();
		const uint32_t balTol = std::max<uint32_t>( maxSingleW, ( totalW + 19u ) / 20u );
		const uint32_t minLeftW = ( targetLeftW > balTol ) ? ( targetLeftW - balTol ) : 1u;
		const uint32_t maxLeftW = std::min<uint32_t>( totalW - 1u, targetLeftW + balTol );

		for ( uint32_t sIdx = 0u; sIdx < seeds.size(); ++sIdx ) {
			const uint32_t seed = seeds[sIdx];
			bool dupSeed = false;
			for ( uint32_t prev = 0u; prev < sIdx; ++prev ) {
				if ( seeds[prev] == seed ) {
					dupSeed = true;
					break;
				}
			}
			if ( dupSeed ) {
				continue;
			}

			// Step 1: GGGP (Greedy Graph Growing Partitioning) from `seed`.
			std::vector<uint8_t> side( m, 1u ); // 0 = Left, 1 = Right
			std::vector<int64_t> extGain( m, 0 );
			std::vector<uint8_t> onFrontier( m, 0u );
			side[seed] = 0u;
			uint32_t leftW = g.nodeWeight[subNodes[seed]];
			uint32_t leftCnt = 1u;
			simd_float3 leftCenterSum = g.boundSphere[subNodes[seed]].xyz;

			for ( uint32_t i = 0u; i < m; ++i ) {
				int64_t degSum = 0;
				for ( const auto& e : localAdj[i] ) {
					degSum += static_cast<int64_t>( e.weight );
				}
				extGain[i] = -degSum;
			}
			for ( const auto& e : localAdj[seed] ) {
				extGain[e.to] += 2 * static_cast<int64_t>( e.weight );
				onFrontier[e.to] = 1u;
			}

			while ( leftW < targetLeftW && leftCnt + 1u < m ) {
				const simd_float3 curCenter = leftCenterSum / static_cast<float>( leftCnt );
				uint32_t pick = UINT32_MAX;
				double pickScore = -1e30;
				for ( uint32_t i = 0u; i < m; ++i ) {
					if ( side[i] == 0u || !onFrontier[i] ) {
						continue;
					}
					const float dist = simd_length( g.boundSphere[subNodes[i]].xyz - curCenter );
					const double sc = static_cast<double>( extGain[i] ) - 8.0 * double( dist ) / double( avgRad );
					if ( sc > pickScore || ( sc == pickScore && i < pick ) ) {
						pickScore = sc;
						pick = i;
					}
				}
				if ( pick == UINT32_MAX ) {
					// Disconnected component: pick spatially closest unassigned node to Left centroid.
					float bestDSq = std::numeric_limits<float>::max();
					for ( uint32_t i = 0u; i < m; ++i ) {
						if ( side[i] == 0u ) {
							continue;
						}
						const float dSq = simd_length_squared( g.boundSphere[subNodes[i]].xyz - curCenter );
						if ( dSq < bestDSq || ( dSq == bestDSq && i < pick ) ) {
							bestDSq = dSq;
							pick = i;
						}
					}
				}
				if ( pick == UINT32_MAX ) {
					break;
				}
				side[pick] = 0u;
				leftW += g.nodeWeight[subNodes[pick]];
				++leftCnt;
				leftCenterSum += g.boundSphere[subNodes[pick]].xyz;
				onFrontier[pick] = 0u;
				for ( const auto& e : localAdj[pick] ) {
					if ( side[e.to] != 0u ) {
						extGain[e.to] += 2 * static_cast<int64_t>( e.weight );
						onFrontier[e.to] = 1u;
					}
				}
			}

			// Step 2: Coarse 2-Way Fiduccia-Mattheyses (FM) boundary refinement with KL prefix rollback!
			for ( uint32_t pass = 0u; pass < 6u; ++pass ) {
				std::vector<uint8_t> locked( m, 0u );
				struct FmStep {
					uint32_t node;
					uint8_t oldSide;
				};
				std::vector<FmStep> hist;
				hist.reserve( m );
				int64_t cumGain = 0;
				int64_t bestCumGain = 0;
				size_t bestPrefix = 0u;
				uint32_t curLeftW = leftW;
				uint32_t curLeftCnt = leftCnt;

				for ( uint32_t step = 0u; step < std::min<uint32_t>( m, 64u ); ++step ) {
					uint32_t bestN = UINT32_MAX;
					int64_t bestG = std::numeric_limits<int64_t>::min();
					for ( uint32_t i = 0u; i < m; ++i ) {
						if ( locked[i] ) {
							continue;
						}
						const uint32_t wi = g.nodeWeight[subNodes[i]];
						if ( side[i] == 0u ) {
							if ( curLeftCnt <= 1u || curLeftW < wi + minLeftW ) {
								continue;
							}
						} else {
							if ( m - curLeftCnt <= 1u || curLeftW + wi > maxLeftW ) {
								continue;
							}
						}
						int64_t intW = 0;
						int64_t extW = 0;
						bool isBoundary = false;
						for ( const auto& e : localAdj[i] ) {
							if ( side[e.to] == side[i] ) {
								intW += static_cast<int64_t>( e.weight );
							} else {
								extW += static_cast<int64_t>( e.weight );
								isBoundary = true;
							}
						}
						if ( !isBoundary ) {
							continue;
						}
						const int64_t gain = extW - intW;
						if ( gain > bestG || ( gain == bestG && i < bestN ) ) {
							bestG = gain;
							bestN = i;
						}
					}
					if ( bestN == UINT32_MAX ) {
						break;
					}
					const uint8_t oldS = side[bestN];
					side[bestN] = oldS ^ 1u;
					locked[bestN] = 1u;
					if ( oldS == 0u ) {
						curLeftW -= g.nodeWeight[subNodes[bestN]];
						--curLeftCnt;
					} else {
						curLeftW += g.nodeWeight[subNodes[bestN]];
						++curLeftCnt;
					}
					hist.push_back( FmStep{ bestN, oldS } );
					cumGain += bestG;
					if ( cumGain > bestCumGain ) {
						bestCumGain = cumGain;
						bestPrefix = hist.size();
					}
				}
				// Roll back suffix past `bestPrefix`.
				for ( size_t r = hist.size(); r > bestPrefix; --r ) {
					const auto& st = hist[r - 1u];
					side[st.node] = st.oldSide;
				}
				// Recompute exact leftW / leftCnt.
				leftW = 0u;
				leftCnt = 0u;
				for ( uint32_t i = 0u; i < m; ++i ) {
					if ( side[i] == 0u ) {
						leftW += g.nodeWeight[subNodes[i]];
						++leftCnt;
					}
				}
				if ( bestCumGain <= 0 ) {
					break;
				}
			}

			// Evaluate exact bisection objective: cutWeight + bounding sphere compactness + balance penalty.
			uint64_t cutW = 0ull;
			sphL.clear();
			sphR.clear();
			for ( uint32_t i = 0u; i < m; ++i ) {
				if ( side[i] == 0u ) {
					sphL.push_back( g.boundSphere[subNodes[i]] );
					for ( const auto& e : localAdj[i] ) {
						if ( side[e.to] != 0u ) {
							cutW += e.weight;
						}
					}
				} else {
					sphR.push_back( g.boundSphere[subNodes[i]] );
				}
			}
			const float radL = dag_internal::mergeBoundingSpheres( sphL ).w;
			const float radR = dag_internal::mergeBoundingSpheres( sphR ).w;
			const double balPen =
				10.0 * std::fabs( static_cast<double>( leftW ) - static_cast<double>( targetLeftW ) );
			const double obj = static_cast<double>( cutW ) +
							   12.0 * static_cast<double>( radL + radR ) / static_cast<double>( avgRad ) + balPen;
			if ( obj < bestObj ) {
				bestObj = obj;
				bestSide = std::move( side );
			}
		}

		std::vector<uint32_t> leftSub;
		std::vector<uint32_t> rightSub;
		leftSub.reserve( m );
		rightSub.reserve( m );
		for ( uint32_t i = 0u; i < m; ++i ) {
			if ( bestSide[i] == 0u ) {
				leftSub.push_back( subNodes[i] );
			} else {
				rightSub.push_back( subNodes[i] );
			}
		}
		if ( leftSub.empty() || rightSub.empty() ) {
			leftSub.clear();
			rightSub.clear();
			const uint32_t split = std::max<uint32_t>( 1u, ( m * kLeft ) / kParts );
			for ( uint32_t i = 0u; i < m; ++i ) {
				if ( i < split ) {
					leftSub.push_back( subNodes[i] );
				} else {
					rightSub.push_back( subNodes[i] );
				}
			}
		}
		recursiveBisectGraph( g, leftSub, kLeft, partBase, outPart );
		recursiveBisectGraph( g, rightSub, kRight, partBase + kLeft, outPart );
	}

	// Multilevel k-Way Boundary FM Moves (with KL prefix rollback) + KL Pairwise Boundary Swaps
	// jointly minimizing cross-group shared edges AND bounding-sphere growth!
	static void refineKWayKlFm( const ClusterDualGraph& g, uint32_t kParts, uint32_t minGroupW,
								uint32_t maxGroupW, uint32_t maxMeshletBudget, uint32_t maxPasses,
								std::vector<uint32_t>& part ) {
		const uint32_t n = g.numNodes;
		if ( n <= 1u || kParts <= 1u ) {
			return;
		}
		double radSum = 0.0;
		for ( uint32_t i = 0u; i < n; ++i ) {
			radSum += static_cast<double>( g.boundSphere[i].w );
		}
		const double avgRad = std::max( radSum / static_cast<double>( n ), 1.0 );
		// 1 shared geometric boundary edge = weight 100. Scale sphere compactness weight so edge-cut
		// minimization is primary while bounding-sphere tightness cleanly eliminates elongated clusters!
		const double sphereWeight = 16.0 / avgRad;

		std::vector<uint32_t> grpW( kParts, 0u );
		std::vector<uint32_t> grpMeshlets( kParts, 0u );
		std::vector<std::vector<uint32_t>> grpMembers( kParts );
		std::vector<float> grpRadius( kParts, 0.0f );
		std::vector<simd_float4> sphScratch;
		sphScratch.reserve( maxGroupW + 4u );

		auto recomputeGroupRadius = [&]( uint32_t gid ) noexcept -> float {
			sphScratch.clear();
			for ( const uint32_t m : grpMembers[gid] ) {
				sphScratch.push_back( g.boundSphere[m] );
			}
			return dag_internal::mergeBoundingSpheres( sphScratch ).w;
		};
		auto sphereRadiusWithout = [&]( uint32_t gid, uint32_t skipNode ) noexcept -> float {
			sphScratch.clear();
			for ( const uint32_t m : grpMembers[gid] ) {
				if ( m != skipNode ) {
					sphScratch.push_back( g.boundSphere[m] );
				}
			}
			return dag_internal::mergeBoundingSpheres( sphScratch ).w;
		};
		auto sphereRadiusWith = [&]( uint32_t gid, uint32_t addNode ) noexcept -> float {
			sphScratch.clear();
			for ( const uint32_t m : grpMembers[gid] ) {
				sphScratch.push_back( g.boundSphere[m] );
			}
			sphScratch.push_back( g.boundSphere[addNode] );
			return dag_internal::mergeBoundingSpheres( sphScratch ).w;
		};
		auto sphereRadiusSwap = [&]( uint32_t gid, uint32_t removeNode, uint32_t addNode ) noexcept -> float {
			sphScratch.clear();
			for ( const uint32_t m : grpMembers[gid] ) {
				if ( m != removeNode ) {
					sphScratch.push_back( g.boundSphere[m] );
				}
			}
			sphScratch.push_back( g.boundSphere[addNode] );
			return dag_internal::mergeBoundingSpheres( sphScratch ).w;
		};

		for ( uint32_t i = 0u; i < n; ++i ) {
			const uint32_t p = part[i];
			grpW[p] += g.nodeWeight[i];
			grpMeshlets[p] += g.meshletCost[i];
			grpMembers[p].push_back( i );
		}
		for ( uint32_t p = 0u; p < kParts; ++p ) {
			grpRadius[p] = recomputeGroupRadius( p );
		}

		auto applyMove = [&]( uint32_t v, uint32_t fromG, uint32_t toG ) {
			part[v] = toG;
			grpW[fromG] -= g.nodeWeight[v];
			grpW[toG] += g.nodeWeight[v];
			grpMeshlets[fromG] -= g.meshletCost[v];
			grpMeshlets[toG] += g.meshletCost[v];
			auto& fm = grpMembers[fromG];
			for ( size_t idx = 0u; idx < fm.size(); ++idx ) {
				if ( fm[idx] == v ) {
					fm[idx] = fm.back();
					fm.pop_back();
					break;
				}
			}
			grpMembers[toG].push_back( v );
			grpRadius[fromG] = recomputeGroupRadius( fromG );
			grpRadius[toG] = recomputeGroupRadius( toG );
		};

		std::vector<uint32_t> candGroups;
		std::vector<uint32_t> candConn;
		candGroups.reserve( 16u );
		candConn.reserve( 16u );

		for ( uint32_t pass = 0u; pass < maxPasses; ++pass ) {
			bool improved = false;

			// Phase A: k-Way FM Boundary Move Pass with KL Best-Prefix Rollback!
			{
				std::vector<uint8_t> locked( n, 0u );
				struct MoveRec {
					uint32_t node;
					uint32_t fromG;
					uint32_t toG;
				};
				std::vector<MoveRec> hist;
				const uint32_t maxMoves = std::min<uint32_t>( n, 96u );
				hist.reserve( maxMoves );

				double cumGain = 0.0;
				double bestCumGain = 1e-6;
				size_t bestPrefix = 0u;

				for ( uint32_t step = 0u; step < maxMoves; ++step ) {
					uint32_t bestV = UINT32_MAX;
					uint32_t bestTo = UINT32_MAX;
					double bestScore = -120.0; // Allow small lookahead steps to escape local minima!

					for ( uint32_t v = 0u; v < n; ++v ) {
						if ( locked[v] ) {
							continue;
						}
						const uint32_t gFrom = part[v];
						const uint32_t wv = g.nodeWeight[v];
						if ( grpMembers[gFrom].size() <= 1u || grpW[gFrom] < wv + minGroupW ) {
							continue;
						}

						uint32_t intConn = 0u;
						candGroups.clear();
						candConn.clear();
						for ( const auto& e : g.adj[v] ) {
							const uint32_t gp = part[e.to];
							if ( gp == gFrom ) {
								intConn += e.weight;
							} else {
								bool found = false;
								for ( size_t c = 0u; c < candGroups.size(); ++c ) {
									if ( candGroups[c] == gp ) {
										candConn[c] += e.weight;
										found = true;
										break;
									}
								}
								if ( !found ) {
									candGroups.push_back( gp );
									candConn.push_back( e.weight );
								}
							}
						}
						if ( candGroups.empty() ) {
							continue; // Interior vertex
						}

						const float oldRadFrom = grpRadius[gFrom];
						const float newRadFrom = sphereRadiusWithout( gFrom, v );
						for ( size_t c = 0u; c < candGroups.size(); ++c ) {
							const uint32_t gTo = candGroups[c];
							if ( grpW[gTo] + wv > maxGroupW ) {
								continue;
							}
							if ( grpMeshlets[gTo] + g.meshletCost[v] > maxMeshletBudget &&
								 grpMeshlets[gFrom] <= maxMeshletBudget ) {
								continue;
							}
							const int64_t cutGain =
								static_cast<int64_t>( candConn[c] ) - static_cast<int64_t>( intConn );
							const float oldRadTo = grpRadius[gTo];
							const float newRadTo = sphereRadiusWith( gTo, v );
							const double radDelta =
								static_cast<double>( ( newRadFrom + newRadTo ) - ( oldRadFrom + oldRadTo ) );
							const double score = static_cast<double>( cutGain ) - sphereWeight * radDelta;
							if ( score > bestScore ||
								 ( score == bestScore &&
								   ( v < bestV || ( v == bestV && gTo < bestTo ) ) ) ) {
								bestScore = score;
								bestV = v;
								bestTo = gTo;
							}
						}
					}

					if ( bestV == UINT32_MAX ) {
						break;
					}
					const uint32_t fromG = part[bestV];
					applyMove( bestV, fromG, bestTo );
					locked[bestV] = 1u;
					hist.push_back( MoveRec{ bestV, fromG, bestTo } );
					cumGain += bestScore;
					if ( cumGain > bestCumGain ) {
						bestCumGain = cumGain;
						bestPrefix = hist.size();
					}
				}

				for ( size_t r = hist.size(); r > bestPrefix; --r ) {
					const auto& mv = hist[r - 1u];
					applyMove( mv.node, mv.toG, mv.fromG );
				}
				if ( bestPrefix > 0u ) {
					improved = true;
				}
			}

			// Phase B: Kernighan-Lin Pairwise Balanced Boundary Swap Pass!
			// Preserves exact group sizes even when groups sit right at [minGroupW .. maxGroupW]!
			{
				std::vector<uint8_t> swapLocked( n, 0u );
				auto connToGroup = [&]( uint32_t u, uint32_t targetG ) noexcept -> uint32_t {
					uint32_t sum = 0u;
					for ( const auto& e : g.adj[u] ) {
						if ( part[e.to] == targetG ) {
							sum += e.weight;
						}
					}
					return sum;
				};

				for ( uint32_t swapIter = 0u; swapIter < std::min<uint32_t>( n / 2u, 48u ); ++swapIter ) {
					uint32_t bestU = UINT32_MAX;
					uint32_t bestV = UINT32_MAX;
					double bestSwapScore = 1e-4;

					for ( uint32_t u = 0u; u < n; ++u ) {
						if ( swapLocked[u] ) {
							continue;
						}
						const uint32_t gA = part[u];
						const uint32_t connUA = connToGroup( u, gA );

						for ( const auto& e : g.adj[u] ) {
							const uint32_t v = e.to;
							if ( v <= u || swapLocked[v] ) {
								continue;
							}
							const uint32_t gB = part[v];
							if ( gA == gB ) {
								continue;
							}
							const uint32_t newWA = grpW[gA] - g.nodeWeight[u] + g.nodeWeight[v];
							const uint32_t newWB = grpW[gB] - g.nodeWeight[v] + g.nodeWeight[u];
							if ( newWA < minGroupW || newWA > maxGroupW || newWB < minGroupW || newWB > maxGroupW ) {
								continue;
							}
							const uint32_t connUB = connToGroup( u, gB );
							const uint32_t connVA = connToGroup( v, gA );
							const uint32_t connVB = connToGroup( v, gB );
							const int64_t swapCutGain =
								( static_cast<int64_t>( connUB ) - static_cast<int64_t>( connUA ) ) +
								( static_cast<int64_t>( connVA ) - static_cast<int64_t>( connVB ) ) -
								2 * static_cast<int64_t>( e.weight );

							const float newRadA = sphereRadiusSwap( gA, u, v );
							const float newRadB = sphereRadiusSwap( gB, v, u );
							const double radDelta = static_cast<double>(
								( newRadA + newRadB ) - ( grpRadius[gA] + grpRadius[gB] ) );
							const double score = static_cast<double>( swapCutGain ) - sphereWeight * radDelta;
							if ( score > bestSwapScore ||
								 ( score == bestSwapScore &&
								   ( u < bestU || ( u == bestU && v < bestV ) ) ) ) {
								bestSwapScore = score;
								bestU = u;
								bestV = v;
							}
						}
					}

					if ( bestU == UINT32_MAX ) {
						break;
					}
					const uint32_t gA = part[bestU];
					const uint32_t gB = part[bestV];
					applyMove( bestU, gA, gB );
					applyMove( bestV, gB, gA );
					swapLocked[bestU] = 1u;
					swapLocked[bestV] = 1u;
					improved = true;
				}
			}

			if ( !improved ) {
				break;
			}
		}
	}

	static std::vector<std::vector<uint32_t>>
	partitionClustersMultilevel( const ClusterDualGraph& fineGraph, uint32_t minGroup, uint32_t maxGroup,
								 uint32_t maxMeshletBudget ) {
		const uint32_t n = fineGraph.numNodes;
		std::vector<std::vector<uint32_t>> groups;
		if ( n == 0u ) {
			return groups;
		}
		if ( n <= maxGroup ) {
			std::vector<uint32_t> all( n );
			for ( uint32_t i = 0u; i < n; ++i ) {
				all[i] = i;
			}
			groups.push_back( std::move( all ) );
			return groups;
		}

		const uint32_t targetGroupSize = std::clamp<uint32_t>( ( minGroup + maxGroup ) / 2u, 4u, maxGroup );
		uint32_t totalMeshlets = 0u;
		for ( uint32_t i = 0u; i < n; ++i ) {
			totalMeshlets += fineGraph.meshletCost[i];
		}
		const uint32_t kTarget = ( n + targetGroupSize - 1u ) / targetGroupSize;
		const uint32_t kMinCap = ( n + maxGroup - 1u ) / maxGroup;
		const uint32_t kBudget =
			std::max<uint32_t>( 1u, ( totalMeshlets + std::max( maxMeshletBudget, 2u ) - 1u ) /
										std::max( maxMeshletBudget, 2u ) );
		const uint32_t kParts =
			std::clamp<uint32_t>( std::max( { kTarget, kMinCap, kBudget } ), 2u, std::max<uint32_t>( 2u, n / 2u ) );

		// Stage 1: Multilevel Heavy-Edge Coarsening Hierarchy
		std::vector<ClusterDualGraph> hierarchy;
		std::vector<std::vector<uint32_t>> maps;
		hierarchy.push_back( fineGraph );
		const uint32_t coarseStopNodes = std::max<uint32_t>( kParts * 2u, 16u );
		const uint32_t maxCoarseNodeW = std::max<uint32_t>( 2u, maxGroup / 2u );

		while ( hierarchy.back().numNodes > coarseStopNodes && hierarchy.size() < 12u ) {
			std::vector<uint32_t> f2c;
			ClusterDualGraph nextG = coarsenHeavyEdge( hierarchy.back(), maxCoarseNodeW, f2c );
			if ( nextG.numNodes >= ( hierarchy.back().numNodes * 9u ) / 10u || nextG.numNodes < kParts ) {
				break;
			}
			maps.push_back( std::move( f2c ) );
			hierarchy.push_back( std::move( nextG ) );
		}

		// Stage 2: Multi-Start Balanced Recursive Bisection on Coarsest Graph
		const ClusterDualGraph& coarsest = hierarchy.back();
		std::vector<uint32_t> allCoarse( coarsest.numNodes );
		for ( uint32_t i = 0u; i < coarsest.numNodes; ++i ) {
			allCoarse[i] = i;
		}
		std::vector<uint32_t> part( coarsest.numNodes, 0u );
		recursiveBisectGraph( coarsest, allCoarse, kParts, 0u, part );

		const uint32_t minAllowed = std::min<uint32_t>( minGroup, std::max<uint32_t>( 2u, n / kParts ) );
		refineKWayKlFm( coarsest, kParts, minAllowed, maxGroup, maxMeshletBudget, 6u, part );

		// Stage 3: Uncoarsening Projection + Multilevel k-Way FM/KL Refinement
		for ( size_t lvl = maps.size(); lvl > 0u; --lvl ) {
			const auto& f2c = maps[lvl - 1u];
			const ClusterDualGraph& curG = hierarchy[lvl - 1u];
			std::vector<uint32_t> finePart( curG.numNodes, 0u );
			for ( uint32_t u = 0u; u < curG.numNodes; ++u ) {
				finePart[u] = part[f2c[u]];
			}
			part = std::move( finePart );
			const uint32_t passes = ( lvl == 1u ) ? 10u : 5u;
			refineKWayKlFm( curG, kParts, minAllowed, maxGroup, maxMeshletBudget, passes, part );
		}

		// Stage 4: Collect non-empty groups and enforce hard [2 .. maxGroup] invariants.
		std::vector<std::vector<uint32_t>> rawGroups( kParts );
		for ( uint32_t u = 0u; u < n; ++u ) {
			rawGroups[part[u]].push_back( u );
		}
		for ( auto& rg : rawGroups ) {
			if ( rg.empty() ) {
				continue;
			}
			if ( rg.size() <= maxGroup ) {
				groups.push_back( std::move( rg ) );
			} else {
				// Cleanly bisect any oversized group into balanced halves <= maxGroup.
				const uint32_t subK =
					static_cast<uint32_t>( ( rg.size() + maxGroup - 1u ) / maxGroup );
				std::vector<uint32_t> subPart( n, 0u );
				recursiveBisectGraph( fineGraph, rg, subK, 0u, subPart );
				std::vector<std::vector<uint32_t>> splitG( subK );
				for ( const uint32_t u : rg ) {
					splitG[subPart[u]].push_back( u );
				}
				for ( auto& sg : splitG ) {
					if ( !sg.empty() ) {
						groups.push_back( std::move( sg ) );
					}
				}
			}
		}

		// Merge any singleton group into its best-connected neighbor group with capacity < maxGroup.
		for ( size_t gi = 0u; gi < groups.size(); ) {
			if ( groups[gi].size() < 2u && groups.size() >= 2u ) {
				const uint32_t orphan = groups[gi][0];
				size_t bestTarget = SIZE_MAX;
				uint32_t bestConn = 0u;
				float bestDSq = std::numeric_limits<float>::max();
				for ( size_t tj = 0u; tj < groups.size(); ++tj ) {
					if ( tj == gi || groups[tj].size() >= maxGroup ) {
						continue;
					}
					uint32_t conn = 0u;
					simd_float3 center{ 0.0f, 0.0f, 0.0f };
					for ( const uint32_t m : groups[tj] ) {
						center += fineGraph.boundSphere[m].xyz;
						for ( const auto& e : fineGraph.adj[orphan] ) {
							if ( e.to == m ) {
								conn += e.weight;
							}
						}
					}
					center /= static_cast<float>( groups[tj].size() );
					const float dSq = simd_length_squared( fineGraph.boundSphere[orphan].xyz - center );
					if ( conn > bestConn || ( conn == bestConn && dSq < bestDSq ) ) {
						bestConn = conn;
						bestDSq = dSq;
						bestTarget = tj;
					}
				}
				if ( bestTarget != SIZE_MAX ) {
					groups[bestTarget].push_back( orphan );
					groups.erase( groups.begin() + static_cast<ptrdiff_t>( gi ) );
					continue;
				}
			}
			++gi;
		}

		for ( auto& grp : groups ) {
			std::sort( grp.begin(), grp.end() );
		}
		std::sort( groups.begin(), groups.end(),
				   []( const std::vector<uint32_t>& a, const std::vector<uint32_t>& b ) noexcept {
					   return a.front() < b.front();
				   } );
		return groups;
	}

public:
	// Builds a complete Nanite-class bottom-up Meshlet-Cluster DAG in parallel across all 18 M5 Max cores.
	// Guaranteed 100% bitwise deterministic across 1..18 threads!
	[[nodiscard]] static ClusterDagAsset build( std::span<const QemVertex> inVertices,
												std::span<const QemTriangle> inTriangles,
												const ClusterLodDagConfig& cfg,
												const ClusterDagBuildOptions& opt = {} ) {
		const uint64_t tStart = engine::core::readHardwareCounter();
		ClusterDagAsset asset{};
		auto& team = engine::core::allCoreTeam();
		asset.threadsUsed = team.resolveThreads( opt.maxThreads, engine::core::ExecutionTier::AllCores );
		if ( inVertices.empty() || inTriangles.empty() ) {
			return asset;
		}

		asset.leafVertexCount = static_cast<uint32_t>( inVertices.size() );
		asset.leafTriangleCount = static_cast<uint32_t>( inTriangles.size() );
		const bool isComplexAsset = opt.complexDeforming || opt.alphaMasked || opt.foliage;
		asset.isComplexDeforming = isComplexAsset;
		const uint16_t clusterClassFlags = static_cast<uint16_t>(
			( isComplexAsset ? kDagClusterFlagComplexDeforming : kDagClusterFlagSimpleStatic ) |
			( opt.alphaMasked ? kDagClusterFlagAlphaMasked : 0u ) |
			( opt.foliage ? kDagClusterFlagFoliage : 0u ) );

		// 1. Partition input mesh into <=64-vert / <=126-tri spatial leaf meshlets (LOD 0).
		std::vector<RawMeshlet> leafMeshlets =
			partitionIntoMeshlets( inVertices, inTriangles, cfg.maxMeshletVertices, cfg.maxMeshletTriangles,
								   opt.twoSided, clusterClassFlags );
		if ( leafMeshlets.empty() ) {
			return asset;
		}

		std::vector<std::vector<TempDagNode>> levels;
		{
			std::vector<TempDagNode> lvl0;
			lvl0.reserve( leafMeshlets.size() );
			for ( auto& ml : leafMeshlets ) {
				TempDagNode n{};
				n.boundSphere = ml.boundSphere;
				std::memcpy( n.normalCone, ml.normalCone, 4u );
				n.selfErrorHalf = 0u; // Exact source geometry -> 0.0 cm error!
				n.flags = kDagFlagLeaf | ( opt.twoSided ? kDagFlagTwoSided : 0u );
				n.level = 0u;
				n.mergedVerts = ml.vertices;
				n.mergedTris = ml.triangles;
				n.meshlets.push_back( std::move( ml ) );
				lvl0.push_back( std::move( n ) );
			}
			levels.push_back( std::move( lvl0 ) );
		}

		// Record global exterior vertices (explicitly locked by caller OR open mesh boundary) so they remain
		// locked at EVERY level!
		const double invPosEps = 1000.0;
		engine::core::FlatHashSet<dag_internal::QuantPosKey, dag_internal::QuantPosKeyHash> globalLockedPos(
			inVertices.size() + 32u );
		for ( const auto& v : inVertices ) {
			if ( v.locked ) {
				globalLockedPos.insert( dag_internal::QuantPosKey::fromPos( v.posCm, invPosEps ) );
			}
		}

		// 2. Bottom-up iterative grouping (config-driven children/meshlet budgets) -> exterior boundary lock ->
		// QEM -> re-split.
		const uint32_t minGroup = std::clamp<uint32_t>( cfg.groupMinChildren, 2u, kDagMaxChildrenPerNode );
		const uint32_t maxGroup =
			std::clamp<uint32_t>( cfg.groupMaxChildren, minGroup, kDagMaxChildrenPerNode );
		const uint32_t maxMeshletBudget = std::max<uint32_t>( cfg.groupMaxMeshletBudget, 2u );
		double totalGroupRadiusSumCm = 0.0;
		uint32_t totalGroupCountAllLevels = 0u;

		for ( uint32_t lvl = 1u; lvl < cfg.maxDagLevels; ++lvl ) {
			const auto& prevLvl = levels.back();
			const uint32_t nPrev = static_cast<uint32_t>( prevLvl.size() );
			if ( nPrev <= 1u ) {
				break;
			}

			// Compute Morton codes of previous level node centers for deterministic spatial grouping.
			simd_float3 bmin{ std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
							  std::numeric_limits<float>::max() };
			simd_float3 bmax{ -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
							  -std::numeric_limits<float>::max() };
			for ( const auto& n : prevLvl ) {
				bmin = simd_min( bmin, n.boundSphere.xyz );
				bmax = simd_max( bmax, n.boundSphere.xyz );
			}
			const simd_float3 ext = simd_max( bmax - bmin, simd_float3{ 1e-3f, 1e-3f, 1e-3f } );
			const simd_float3 invExt{ 1.0f / ext.x, 1.0f / ext.y, 1.0f / ext.z };

			std::vector<uint32_t> nodeMorton( nPrev );
			for ( uint32_t i = 0u; i < nPrev; ++i ) {
				nodeMorton[i] = dag_internal::morton3D( prevLvl[i].boundSphere.xyz, bmin, invExt );
			}

			// Build exact topological shared-edge dual graph over previous level's clusters and
			// partition exclusively via METIS-Class Multilevel Balanced Graph Partitioning
			// (Heavy-Edge Coarsening -> Multi-Start Balanced Recursive Bisection -> k-Way FM/KL Refinement)!
			const ClusterDualGraph dualGraph = buildClusterDualGraph( prevLvl, nodeMorton, invPosEps );
			std::vector<std::vector<uint32_t>> groups =
				partitionClustersMultilevel( dualGraph, minGroup, maxGroup, maxMeshletBudget );

			// Canonicalize child order inside each group for deterministic 1T == 18T hashing.
			for ( auto& g : groups ) {
				std::sort( g.begin(), g.end() );
			}

			// Record exact cross-group boundary edge-cut & mean group bounding sphere radius!
			const PartitionQualityMetrics qm = evaluatePartitionQuality( dualGraph, groups );
			asset.totalCrossGroupCutEdges += qm.cutEdges;
			totalGroupRadiusSumCm += static_cast<double>( qm.meanSphereRadiusCm ) *
									 static_cast<double>( groups.size() );
			totalGroupCountAllLevels += static_cast<uint32_t>( groups.size() );

			// Precompute exact cross-group boundary positions (O(V) read-only table for 18-core parallel
			// phase!): Any vertex position referenced by >= 2 distinct groups MUST be strictly locked!
			engine::core::FlatHashMap<dag_internal::QuantPosKey, uint32_t, dag_internal::QuantPosKeyHash>
				posOwnerGroup( nPrev * 64u + 64u );
			constexpr uint32_t kMultiGroupShared = UINT32_MAX;
			for ( uint32_t gi = 0u; gi < static_cast<uint32_t>( groups.size() ); ++gi ) {
				for ( const uint32_t cIdx : groups[gi] ) {
					for ( const auto& v : prevLvl[cIdx].mergedVerts ) {
						const auto key = dag_internal::QuantPosKey::fromPos( v.posCm, invPosEps );
						if ( uint32_t* owner = posOwnerGroup.findPtr( key ) ) {
							if ( *owner != gi ) {
								*owner = kMultiGroupShared;
							}
						} else {
							posOwnerGroup.insert_or_assign( key, gi );
						}
					}
				}
			}

			// 3. 18-core parallel deterministic simplification of every group independently!
			std::vector<TempDagNode> nextLvl( groups.size() );
			team.parallelForDeterministic(
				groups.size(),
				[&]( size_t gi ) {
					const auto& gChildren = groups[gi];
					std::vector<QemVertex> mergedV;
					std::vector<QemTriangle> mergedT;
					std::vector<simd_float4> childSpheres;
					childSpheres.reserve( gChildren.size() );

					uint16_t maxChildErrHalf = 0u;
					uint32_t totalSrcTris = 0u;
					for ( const uint32_t cIdx : gChildren ) {
						const auto& ch = prevLvl[cIdx];
						childSpheres.push_back( ch.boundSphere );
						maxChildErrHalf = std::max( maxChildErrHalf, ch.selfErrorHalf );
						totalSrcTris += static_cast<uint32_t>( ch.mergedTris.size() );
					}
					mergedV.reserve( totalSrcTris * 2u );
					mergedT.reserve( totalSrcTris );

					for ( const uint32_t cIdx : gChildren ) {
						const auto& ch = prevLvl[cIdx];
						const uint32_t vBase = static_cast<uint32_t>( mergedV.size() );
						for ( auto v : ch.mergedVerts ) {
							const auto key = dag_internal::QuantPosKey::fromPos( v.posCm, invPosEps );
							const uint32_t* owner = posOwnerGroup.findPtr( key );
							const bool sharedWithNeighborGroup =
								( owner != nullptr && *owner == kMultiGroupShared );
							if ( sharedWithNeighborGroup || globalLockedPos.contains( key ) ) {
								v.locked = 1u;
							}
							mergedV.push_back( v );
						}
						for ( auto t : ch.mergedTris ) {
							t.i0 += vBase;
							t.i1 += vBase;
							t.i2 += vBase;
							mergedT.push_back( t );
						}
					}

					const uint32_t maxParentTris = std::min<uint32_t>(
						4u * cfg.maxMeshletTriangles,
						static_cast<uint32_t>(
							std::floor( static_cast<float>( mergedT.size() ) * cfg.groupSimplifyRatio ) ) );
					const uint32_t targetTris = std::max<uint32_t>( 4u, maxParentTris );
					QemSimplifyOptions qOpt{};
					qOpt.targetTriangles = targetTris;
					qOpt.lockOpenBoundaries = opt.lockOpenBoundaries;
					qOpt.strictLockExteriorEdges = true;
					qOpt.allowSmallShellCollapse = false;
					qOpt.uvSeamPenalty = cfg.qemUvSeamPenalty;
					qOpt.materialSeamPenalty = cfg.qemMaterialSeamPenalty;
					qOpt.normalCreasePenalty = cfg.qemNormalCreasePenalty;
					qOpt.maxNormalFlipCos = cfg.qemMaxNormalFlipCos;

					QemSimplifyResult simp = QemSimplifier::simplify( mergedV, mergedT, qOpt );
					if ( simp.triangles.empty() ) {
						simp.vertices = std::move( mergedV );
						simp.triangles = std::move( mergedT );
					}

					// Re-split simplified group cleanly into <= kDagMaxMeshletsPerNode compact parent meshlets
					// (never truncating triangles!).
					std::vector<RawMeshlet> parentMeshlets =
						partitionIntoMeshlets( simp.vertices, simp.triangles, cfg.maxMeshletVertices,
											   cfg.maxMeshletTriangles, opt.twoSided, clusterClassFlags );
					if ( parentMeshlets.size() > kDagMaxMeshletsPerNode ) {
						qOpt.targetTriangles = std::max<uint32_t>( 4u, ( kDagMaxMeshletsPerNode - 2u ) *
																		   ( cfg.maxMeshletTriangles / 2u ) );
						QemSimplifyResult tighter =
							QemSimplifier::simplify( simp.vertices, simp.triangles, qOpt );
						if ( !tighter.triangles.empty() ) {
							simp.maxErrorCm = std::max( simp.maxErrorCm, tighter.maxErrorCm );
							simp.vertices = std::move( tighter.vertices );
							simp.triangles = std::move( tighter.triangles );
							parentMeshlets = partitionIntoMeshlets( simp.vertices, simp.triangles,
																	cfg.maxMeshletVertices, cfg.maxMeshletTriangles,
																	opt.twoSided, clusterClassFlags );
						}
					}

					// Compute strictly enclosing parent bounding sphere (parentSphere ⊇ EVERY childSphere AND
					// EVERY simplified parent meshlet!).
					std::vector<simd_float4> allSpheres = childSpheres;
					for ( const auto& pm : parentMeshlets ) {
						allSpheres.push_back( pm.boundSphere );
					}
					const simd_float4 parentSphere = dag_internal::mergeBoundingSpheres( allSpheres );

					// Strict monotonic geometric error (parent.selfError > max(child.selfError)!).
					const float prevMaxErrCm = dagHalfToFloat( maxChildErrHalf );
					const float baseFloorCm = std::max( 0.05f, parentSphere.w * 0.002f );
					const float rawErrCm = std::max( prevMaxErrCm + std::max( simp.maxErrorCm, baseFloorCm ),
													 prevMaxErrCm * cfg.minMonotonicErrorRatio );
					const uint16_t parentErrHalf =
						dag_internal::encodeMonotonicErrorHalf( rawErrCm, maxChildErrHalf, true );

					TempDagNode parentNode{};
					parentNode.boundSphere = parentSphere;
					computeNodeCone( parentMeshlets, parentNode.normalCone );
					parentNode.selfErrorHalf = parentErrHalf;
					parentNode.flags = opt.twoSided ? kDagFlagTwoSided : 0u;
					parentNode.level = lvl;
					parentNode.prevLevelChildren = gChildren;
					parentNode.meshlets = std::move( parentMeshlets );
					parentNode.mergedVerts = std::move( simp.vertices );
					parentNode.mergedTris = std::move( simp.triangles );
					nextLvl[gi] = std::move( parentNode );
				},
				opt.maxThreads, engine::core::ExecutionTier::AllCores );

			const bool stalled = ( nextLvl.size() >= prevLvl.size() );
			levels.push_back( std::move( nextLvl ) );
			if ( stalled || levels.back().size() <= 1u ) {
				break;
			}
		}

		asset.multilevelGroupCount = totalGroupCountAllLevels;
		asset.meanGroupBoundingRadiusCm =
			( totalGroupCountAllLevels > 0u )
				? static_cast<float>( totalGroupRadiusSumCm / static_cast<double>( totalGroupCountAllLevels ) )
				: 0.0f;

		// 4. Choose uniform power-of-two DAG vertex lattice step so shared boundary vertices decode
		//    BIT-FOR-BIT IDENTICALLY across all nodes & LOD levels (zero quantization cracks!).
		float maxNodeRadius = 1.0f;
		for ( const auto& lvlVec : levels ) {
			for ( const auto& n : lvlVec ) {
				maxNodeRadius = std::max( maxNodeRadius, n.boundSphere.w );
			}
		}
		asset.quantStepCm = dag_internal::nextPowerOfTwoStep( maxNodeRadius / 32000.0f );

		// Snap every node sphere to the uniform lattice bottom-up, re-enforcing strict parentSphere ⊇
		// childSphere!
		for ( size_t l = 0u; l < levels.size(); ++l ) {
			for ( auto& n : levels[l] ) {
				if ( l == 0u ) {
					n.boundSphere = dag_internal::snapSphereToLattice( n.boundSphere, asset.quantStepCm );
				} else {
					std::vector<simd_float4> childSpheres;
					childSpheres.reserve( n.prevLevelChildren.size() + n.meshlets.size() );
					for ( const uint32_t cIdx : n.prevLevelChildren ) {
						childSpheres.push_back( levels[l - 1u][cIdx].boundSphere );
					}
					for ( const auto& ml : n.meshlets ) {
						childSpheres.push_back( ml.boundSphere );
					}
					const simd_float4 merged = dag_internal::mergeBoundingSpheres( childSpheres );
					n.boundSphere = dag_internal::snapSphereToLattice( merged, asset.quantStepCm );
					// Final hard guarantee after snap!
					for ( const uint32_t cIdx : n.prevLevelChildren ) {
						const auto& cs = levels[l - 1u][cIdx].boundSphere;
						const float needR = simd_length( cs.xyz - n.boundSphere.xyz ) + cs.w + 1e-3f;
						if ( needR > n.boundSphere.w ) {
							n.boundSphere.w = needR;
						}
					}
				}
			}
		}

		// 5. Optional Octahedral Vista Impostor root(s) wrapping the coarsest geometry level!
		//    One unified DAG traversal path: far distance (2..10 km) stops at Vista Impostor card
		//    (2..8 tris = >=50x fewer vertices!), zoom/approach refines straight into real 3D geometry!
		const bool addImpostorLevel = opt.generateVistaImpostor && !levels.empty();

		// 6. Flatten hierarchy TOP-DOWN so every parent's children occupy a STRICTLY CONTIGUOUS slice
		//    [firstChild .. firstChild + childCount - 1] and roots sit cleanly at the front!
		const uint32_t geoLevelCount = static_cast<uint32_t>( levels.size() );
		asset.levelCount = geoLevelCount + ( addImpostorLevel ? 1u : 0u );

		// Allocate flat indices level-by-level from top (coarsest) to bottom (finest leaf level 0)
		// using exact parent-ordered child permutation so children of each parent are ALWAYS contiguous!
		std::vector<std::vector<uint32_t>> levelOrder( geoLevelCount );
		{
			const uint32_t topGeoLvl = geoLevelCount - 1u;
			levelOrder[topGeoLvl].resize( levels[topGeoLvl].size() );
			for ( uint32_t i = 0u; i < static_cast<uint32_t>( levels[topGeoLvl].size() ); ++i ) {
				levelOrder[topGeoLvl][i] = i;
			}
			for ( int32_t l = static_cast<int32_t>( topGeoLvl ); l > 0; --l ) {
				auto& childPerm = levelOrder[static_cast<size_t>( l - 1 )];
				childPerm.reserve( levels[static_cast<size_t>( l - 1 )].size() );
				for ( const uint32_t parentLocal : levelOrder[static_cast<size_t>( l )] ) {
					for ( const uint32_t chLocal :
						  levels[static_cast<size_t>( l )][parentLocal].prevLevelChildren ) {
						childPerm.push_back( chLocal );
					}
				}
			}
		}

		// Assign flat node indices top-down.
		std::vector<std::vector<uint32_t>> localToFlat( geoLevelCount );
		uint32_t flatCursor = 0u;

		// Optional impostor roots sit at [0 .. topGeoCount - 1].
		const uint32_t topGeoCount = static_cast<uint32_t>( levels.back().size() );
		if ( addImpostorLevel ) {
			flatCursor += topGeoCount;
		}
		for ( int32_t l = static_cast<int32_t>( geoLevelCount ) - 1; l >= 0; --l ) {
			const size_t ul = static_cast<size_t>( l );
			localToFlat[ul].assign( levels[ul].size(), 0u );
			for ( const uint32_t localIdx : levelOrder[ul] ) {
				localToFlat[ul][localIdx] = flatCursor++;
			}
		}

		asset.nodes.resize( flatCursor );
		const float invStep = 1.0f / asset.quantStepCm;
		const uint32_t nodesPerPage = std::max( cfg.nodesPerStreamingPage, 1u );

		// Emit optional Vista Octahedral Impostor root nodes (always on Streaming Page 0 = resident!).
		if ( addImpostorLevel ) {
			const size_t topGeoIdx = geoLevelCount - 1u;
			for ( uint32_t r = 0u; r < topGeoCount; ++r ) {
				const uint32_t geoLocal = levelOrder[topGeoIdx][r];
				const auto& geoRoot = levels[topGeoIdx][geoLocal];
				const uint32_t geoFlat = localToFlat[topGeoIdx][geoLocal];

				// Vista impostor error is strictly larger than the coarsest geometry root!
				const float geoRootErrCm = dagHalfToFloat( geoRoot.selfErrorHalf );
				const float vistaErrCm = std::max( { geoRootErrCm * cfg.minMonotonicErrorRatio,
													 geoRoot.boundSphere.w * 0.04f, geoRootErrCm + 2.0f } );
				const uint16_t vistaErrHalf =
					dag_internal::encodeMonotonicErrorHalf( vistaErrCm, geoRoot.selfErrorHalf, true );

				BakedOctahedralImpostor baked = OctahedralImpostorBaker::bake(
					geoRoot.mergedVerts, geoRoot.mergedTris, geoRoot.boundSphere, cfg.impostorGridSize,
					cfg.impostorCardTriangles, cfg.impostorHemisphereMode, r, dagHalfToFloat( vistaErrHalf ) );
				const uint32_t cardIdx = static_cast<uint32_t>( asset.impostors.size() );
				asset.impostors.push_back( baked.card );
				asset.impostorSamples.insert( asset.impostorSamples.end(), baked.samples.begin(),
											  baked.samples.end() );

				ClusterDagNode vNode{};
				vNode.boundSphere = geoRoot.boundSphere;
				vNode.parentSphere = geoRoot.boundSphere;
				vNode.normalConeAxisCutoff[0] = 0;
				vNode.normalConeAxisCutoff[1] = 0;
				vNode.normalConeAxisCutoff[2] = 0;
				vNode.normalConeAxisCutoff[3] = 127; // Billboard/impostor always faces camera!
				vNode.selfErrorHalf = vistaErrHalf;
				vNode.parentErrorHalf = static_cast<uint16_t>( kDagHalfPosInf );
				vNode.childAndFlags = dagPackChildAndFlags( geoFlat, 1u, 1u, kDagFlagImpostor | kDagFlagRoot );
				vNode.meshletAndPage = dagPackMeshletAndPage( cardIdx, 0u ); // Page 0 always resident!
				asset.nodes[r] = vNode;
				asset.rootIndices.push_back( r );
			}
		} else {
			for ( const uint32_t geoLocal : levelOrder[geoLevelCount - 1u] ) {
				asset.rootIndices.push_back( localToFlat[geoLevelCount - 1u][geoLocal] );
			}
		}

		// Emit every geometry DAG node, packing its CompactClusterVertex (16 B) & uint8_t local indices (3
		// B/tri)!
		uint32_t maxPageId = 0u;
		for ( int32_t l = static_cast<int32_t>( geoLevelCount ) - 1; l >= 0; --l ) {
			const size_t ul = static_cast<size_t>( l );
			const bool isTopGeo = ( l == static_cast<int32_t>( geoLevelCount ) - 1 );
			for ( const uint32_t localIdx : levelOrder[ul] ) {
				const auto& src = levels[ul][localIdx];
				const uint32_t flatIdx = localToFlat[ul][localIdx];

				const uint32_t firstMeshlet = static_cast<uint32_t>( asset.meshlets.size() );
				const uint32_t meshletCnt =
					static_cast<uint32_t>( std::min<size_t>( src.meshlets.size(), kDagMaxMeshletsPerNode ) );

				for ( uint32_t m = 0u; m < meshletCnt; ++m ) {
					const auto& ml = src.meshlets[m];
					const uint32_t vOff = static_cast<uint32_t>( asset.vertices.size() );
					const uint32_t tOff = static_cast<uint32_t>( asset.localIndices.size() );

					for ( const auto& v : ml.vertices ) {
						const simd_float3 rel = v.posCm - src.boundSphere.xyz;
						CompactClusterVertex cv{};
						cv.px = static_cast<int16_t>(
							std::clamp<long>( std::lrintf( rel.x * invStep ), -32767l, 32767l ) );
						cv.py = static_cast<int16_t>(
							std::clamp<long>( std::lrintf( rel.y * invStep ), -32767l, 32767l ) );
						cv.pz = static_cast<int16_t>(
							std::clamp<long>( std::lrintf( rel.z * invStep ), -32767l, 32767l ) );
						cv.materialId = v.materialId;
						dagEncodeOctNormal( v.normal, cv.octNx, cv.octNy );
						cv.u = static_cast<uint16_t>( std::clamp<long>(
							std::lrintf( std::clamp( v.uv.x, 0.0f, 1.0f ) * 65535.0f ), 0l, 65535l ) );
						cv.v = static_cast<uint16_t>( std::clamp<long>(
							std::lrintf( std::clamp( v.uv.y, 0.0f, 1.0f ) * 65535.0f ), 0l, 65535l ) );
						asset.vertices.push_back( cv );
					}
					for ( const auto& tri : ml.triangles ) {
						asset.localIndices.push_back( static_cast<uint8_t>( tri.i0 ) );
						asset.localIndices.push_back( static_cast<uint8_t>( tri.i1 ) );
						asset.localIndices.push_back( static_cast<uint8_t>( tri.i2 ) );
					}

					ClusterMeshletDesc md{};
					md.vertexOffset = vOff;
					md.triangleOffset = tOff;
					md.vertexCount = static_cast<uint16_t>( ml.vertices.size() );
					md.triangleCount = static_cast<uint16_t>( ml.triangles.size() );
					md.materialId = ml.materialId;
					md.flags = ml.flags;
					if ( ( md.flags & kDagClusterFlagComplexDeforming ) != 0u ) {
						++asset.complexDeformingClusterCount;
					} else if ( ( md.flags & kDagClusterFlagSimpleStatic ) != 0u ) {
						++asset.simpleStaticClusterCount;
					}
					asset.meshlets.push_back( md );
				}

				uint32_t firstChildFlat = kDagNoChild;
				uint32_t childCnt = 0u;
				if ( l > 0 && !src.prevLevelChildren.empty() ) {
					firstChildFlat = localToFlat[ul - 1u][src.prevLevelChildren[0]];
					childCnt = static_cast<uint32_t>( src.prevLevelChildren.size() );
				}

				// Assign streamingPageId: top coarsest root(s) stay on Page 0 (always resident);
				// deeper nodes get spatially grouped streaming pages 1..8191!
				uint32_t pageId = 0u;
				if ( !isTopGeo ) {
					pageId = 1u + ( flatIdx / nodesPerPage );
					pageId = std::min<uint32_t>( pageId, kDagMaxStreamingPages - 1u );
				}
				maxPageId = std::max( maxPageId, pageId );

				ClusterDagNode dn{};
				dn.boundSphere = src.boundSphere;
				dn.parentSphere = src.boundSphere; // stamped below from actual parent!
				std::memcpy( dn.normalConeAxisCutoff, src.normalCone, 4u );
				dn.selfErrorHalf = src.selfErrorHalf;
				dn.parentErrorHalf = static_cast<uint16_t>( kDagHalfPosInf );
				const uint32_t nFlags = src.flags | ( ( isTopGeo && !addImpostorLevel ) ? kDagFlagRoot : 0u );
				dn.childAndFlags = dagPackChildAndFlags( firstChildFlat, childCnt, meshletCnt, nFlags );
				dn.meshletAndPage = dagPackMeshletAndPage( firstMeshlet, pageId );
				asset.nodes[flatIdx] = dn;
			}
		}

		// Stamp exact parentSphere & parentErrorHalf from every parent onto EVERY contiguous child!
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( asset.nodes.size() ); ++i ) {
			const auto& p = asset.nodes[i];
			const uint32_t fc = dagNodeFirstChild( p );
			const uint32_t cc = dagNodeChildCount( p );
			if ( cc == 0u || fc == kDagNoChild ) {
				continue;
			}
			for ( uint32_t c = 0u; c < cc; ++c ) {
				auto& ch = asset.nodes[fc + c];
				ch.parentSphere = p.boundSphere;
				ch.parentErrorHalf = p.selfErrorHalf;
			}
		}

		asset.streamingPageCount = maxPageId + 1u;

		// Deterministic content digest across the entire cooked DAG!
		uint64_t digest = 14695981039346656037ull;
		digest = dag_internal::hashMix64( digest, asset.nodes.size() );
		digest = dag_internal::hashMix64( digest, asset.meshlets.size() );
		digest = dag_internal::hashMix64( digest, asset.vertices.size() );
		digest = dag_internal::hashMix64( digest, asset.localIndices.size() );
		for ( const auto& n : asset.nodes ) {
			digest = dag_internal::hashMix64( digest, n.childAndFlags );
			digest = dag_internal::hashMix64( digest, n.meshletAndPage );
			digest = dag_internal::hashMix64( digest, ( static_cast<uint64_t>( n.selfErrorHalf ) << 16u ) |
														  n.parentErrorHalf );
		}
		asset.geometryHash = digest;

		static const double kMsPerTick = 1e3 / static_cast<double>( engine::core::hardwareCounterFreqHz() );
		asset.buildTimeMs = static_cast<double>( engine::core::readHardwareCounter() - tStart ) * kMsPerTick;
		return asset;
	}

	// Builds a massive synthetic open-world multi-level DAG directly (e.g. 65,536+ nodes!) for stress
	// benchmarking 40-core Apple M5 Max GPU traversal, culled subtree ratios, and VRAM compactness.
	[[nodiscard]] static ClusterDagAsset buildSyntheticOpenWorldDag( uint32_t gridRootsX, uint32_t gridRootsY,
																	 uint32_t depthLevels, float tileSpanCm,
																	 uint32_t nodesPerPage = 32u ) {
		const uint64_t tStart = engine::core::readHardwareCounter();
		ClusterDagAsset asset{};
		asset.quantStepCm = 0.25f;
		asset.levelCount = depthLevels;

		// Build a clean quadtree forest (4 children per internal node, exact strict monotonicity &
		// containment!).
		struct LevelDesc {
			uint32_t offset = 0u;
			uint32_t count = 0u;
			uint32_t w = 0u;
			uint32_t h = 0u;
		};
		std::vector<LevelDesc> levelDescs( depthLevels );
		uint32_t totalNodes = 0u;
		for ( uint32_t d = 0u; d < depthLevels; ++d ) {
			const uint32_t w = gridRootsX << d;
			const uint32_t h = gridRootsY << d;
			levelDescs[d] = LevelDesc{ totalNodes, w * h, w, h };
			totalNodes += w * h;
		}
		asset.nodes.resize( totalNodes );
		// Share a compact set of representative meshlet descriptors (1 per leaf/internal type) plus 1 impostor.
		asset.meshlets.resize( totalNodes );
		asset.vertices.resize( 64u );
		asset.localIndices.resize( 126u * 3u, 0u );

		// Create 1 baked Vista impostor card for top roots.
		OctahedralImpostorCard dummyCard{};
		dummyCard.centerRadius = simd_float4{ 0.0f, 0.0f, 0.0f, tileSpanCm * 0.75f };
		dummyCard.atlasUvMinScale = simd_float4{ 0.0f, 0.0f, 1.0f, 1.0f };
		dummyCard.gridAndCardInfo = dagPackImpostorInfo( 8u, 8u, 6u, 1u, 0u );
		dummyCard.albedoTintRgba8 = 0xFF90A098u;
		dagEncodeOctNormal( simd_float3{ 0.0f, 0.0f, 1.0f }, dummyCard.dominantNormalOct[0],
							dummyCard.dominantNormalOct[1] );
		dummyCard.sourceErrorHalf = dagFloatToHalf( 400.0f );
		dummyCard.materialId = 0u;
		asset.impostors.push_back( dummyCard );
		asset.impostorSamples.resize( 64u, OctahedralViewSample{ 0xFF90A098u, 0, 0 } );

		const float worldHalfX = 0.5f * static_cast<float>( gridRootsX ) * tileSpanCm;
		const float worldHalfY = 0.5f * static_cast<float>( gridRootsY ) * tileSpanCm;

		// Assign flat indices so each parent's 4 children are strictly contiguous!
		// Recursively allocate indices per parent in BFS level order.
		std::vector<uint32_t> levelStart( depthLevels, 0u );
		std::vector<uint32_t> nodeX( totalNodes, 0u );
		std::vector<uint32_t> nodeY( totalNodes, 0u );
		std::vector<uint32_t> firstChildArr( totalNodes, kDagNoChild );

		uint32_t cursor = 0u;
		levelStart[0] = 0u;
		for ( uint32_t ry = 0u; ry < gridRootsY; ++ry ) {
			for ( uint32_t rx = 0u; rx < gridRootsX; ++rx ) {
				nodeX[cursor] = rx;
				nodeY[cursor] = ry;
				asset.rootIndices.push_back( cursor );
				++cursor;
			}
		}
		for ( uint32_t d = 1u; d < depthLevels; ++d ) {
			levelStart[d] = cursor;
			const uint32_t prevBegin = levelStart[d - 1u];
			const uint32_t prevEnd = levelStart[d];
			for ( uint32_t p = prevBegin; p < prevEnd; ++p ) {
				firstChildArr[p] = cursor;
				const uint32_t px = nodeX[p];
				const uint32_t py = nodeY[p];
				for ( uint32_t dy = 0u; dy < 2u; ++dy ) {
					for ( uint32_t dx = 0u; dx < 2u; ++dx ) {
						nodeX[cursor] = px * 2u + dx;
						nodeY[cursor] = py * 2u + dy;
						++cursor;
					}
				}
			}
		}

		// Compute geometric spheres & strict monotonic errors bottom-up!
		uint32_t maxPage = 0u;
		for ( int32_t d = static_cast<int32_t>( depthLevels ) - 1; d >= 0; --d ) {
			const uint32_t ud = static_cast<uint32_t>( d );
			const uint32_t beginIdx = levelStart[ud];
			const uint32_t endIdx = ( ud + 1u < depthLevels ) ? levelStart[ud + 1u] : totalNodes;
			const float cellSpan = tileSpanCm / static_cast<float>( 1u << ud );
			const bool isLeaf = ( ud + 1u == depthLevels );
			const bool isRoot = ( ud == 0u );
			const uint32_t heightFromLeaf = ( depthLevels - 1u ) - ud;
			// Realistic 0.38% tile geometric error (24 cm on 62.5 m tile), growing 2.2x per 2x spatial quadtree
			// level!
			const float levelErrCm =
				isLeaf ? 0.0f : ( 24.0f * std::pow( 2.2f, static_cast<float>( heightFromLeaf - 1u ) ) );

			for ( uint32_t idx = beginIdx; idx < endIdx; ++idx ) {
				ClusterDagNode n{};
				if ( isLeaf ) {
					const float cx = -worldHalfX + ( static_cast<float>( nodeX[idx] ) + 0.5f ) * cellSpan;
					const float cy = -worldHalfY + ( static_cast<float>( nodeY[idx] ) + 0.5f ) * cellSpan;
					const float r = cellSpan * 0.75f;
					n.boundSphere =
						dag_internal::snapSphereToLattice( simd_float4{ cx, cy, 0.0f, r }, asset.quantStepCm );
					n.selfErrorHalf = 0u;
				} else {
					const uint32_t fc = firstChildArr[idx];
					simd_float4 chSpheres[4];
					uint16_t maxChErr = 0u;
					for ( uint32_t c = 0u; c < 4u; ++c ) {
						chSpheres[c] = asset.nodes[fc + c].boundSphere;
						maxChErr = std::max( maxChErr, asset.nodes[fc + c].selfErrorHalf );
					}
					const simd_float4 merged =
						dag_internal::mergeBoundingSpheres( std::span<const simd_float4>( chSpheres, 4u ) );
					n.boundSphere = dag_internal::snapSphereToLattice( merged, asset.quantStepCm );
					for ( uint32_t c = 0u; c < 4u; ++c ) {
						const float needR =
							simd_length( chSpheres[c].xyz - n.boundSphere.xyz ) + chSpheres[c].w + 1e-3f;
						if ( needR > n.boundSphere.w ) {
							n.boundSphere.w = needR;
						}
					}
					n.selfErrorHalf = dag_internal::encodeMonotonicErrorHalf( levelErrCm, maxChErr, true );
				}
				n.parentSphere = n.boundSphere;
				n.parentErrorHalf = static_cast<uint16_t>( kDagHalfPosInf );
				n.normalConeAxisCutoff[0] = 0;
				n.normalConeAxisCutoff[1] = 0;
				n.normalConeAxisCutoff[2] = 127;
				n.normalConeAxisCutoff[3] =
					127; // Disable cone cull on synthetic terrain tiles so frustum+LOD drive count

				const uint32_t pageId = isRoot
											? 0u
											: std::min<uint32_t>( 1u + ( idx / std::max( nodesPerPage, 1u ) ),
																  kDagMaxStreamingPages - 1u );
				maxPage = std::max( maxPage, pageId );
				const uint32_t flags = ( isLeaf ? kDagFlagLeaf : 0u ) | ( isRoot ? kDagFlagRoot : 0u );
				n.childAndFlags = dagPackChildAndFlags( firstChildArr[idx], isLeaf ? 0u : 4u, 1u, flags );
				n.meshletAndPage = dagPackMeshletAndPage( idx, pageId );
				asset.nodes[idx] = n;

				ClusterMeshletDesc md{};
				md.vertexOffset = 0u;
				md.triangleOffset = 0u;
				md.vertexCount = 64u;
				md.triangleCount = 120u;
				md.materialId = static_cast<uint16_t>( idx & 7u );
				md.flags = 0u;
				asset.meshlets[idx] = md;
			}
		}

		// Stamp parentSphere & parentErrorHalf onto every child.
		for ( uint32_t i = 0u; i < totalNodes; ++i ) {
			const uint32_t fc = dagNodeFirstChild( asset.nodes[i] );
			const uint32_t cc = dagNodeChildCount( asset.nodes[i] );
			for ( uint32_t c = 0u; c < cc; ++c ) {
				asset.nodes[fc + c].parentSphere = asset.nodes[i].boundSphere;
				asset.nodes[fc + c].parentErrorHalf = asset.nodes[i].selfErrorHalf;
			}
		}
		asset.streamingPageCount = maxPage + 1u;
		static const double kMsPerTick = 1e3 / static_cast<double>( engine::core::hardwareCounterFreqHz() );
		asset.buildTimeMs = static_cast<double>( engine::core::readHardwareCounter() - tStart ) * kMsPerTick;
		return asset;
	}

	// Exact CPU reference traversal matching ClusterLodDag.metal (used to prove 100% GPU == CPU parity!).
	[[nodiscard]] static CpuDagTraversalResult
	evaluateCpuReferenceTraversal( const ClusterDagAsset& asset, const DagTraversalUniforms& u,
								   std::span<const uint32_t> pageResidencyBits,
								   std::span<uint32_t> pageDemandOut = {} ) {
		CpuDagTraversalResult res{};
		auto isPageRes = [&]( uint32_t pageId ) noexcept -> bool {
			const uint32_t word = pageId >> 5u;
			if ( word >= pageResidencyBits.size() ) {
				return false;
			}
			return ( ( pageResidencyBits[word] >> ( pageId & 31u ) ) & 1u ) != 0u;
		};

		std::vector<uint32_t> curQ;
		if ( u.maxWorklistCapacity > 0u && asset.rootIndices.size() > u.maxWorklistCapacity ) {
			curQ.assign( asset.rootIndices.begin(),
						 asset.rootIndices.begin() + static_cast<ptrdiff_t>( u.maxWorklistCapacity ) );
			res.stats.worklistOverflowCount +=
				static_cast<uint32_t>( asset.rootIndices.size() - u.maxWorklistCapacity );
		} else {
			curQ = asset.rootIndices;
		}
		std::vector<uint32_t> nextQ;
		nextQ.reserve( 1024u );

		const simd_float3 c0 = u.dagToCamRel.columns[0].xyz;
		const simd_float3 c1 = u.dagToCamRel.columns[1].xyz;
		const simd_float3 c2 = u.dagToCamRel.columns[2].xyz;
		const float maxScale = dagMatrix3SpectralNorm( c0, c1, c2 );

		uint32_t depth = 0u;
		while ( !curQ.empty() ) {
			nextQ.clear();
			for ( const uint32_t nodeIdx : curQ ) {
				++res.stats.visitedNodeCount;
				if ( nodeIdx >= asset.nodes.size() ) {
					continue;
				}
				const auto& node = asset.nodes[nodeIdx];
				const uint32_t nFlags = dagNodeFlags( node );
				const bool isLeaf = ( ( nFlags & kDagFlagLeaf ) != 0u );
				const bool isImpostor = ( ( nFlags & kDagFlagImpostor ) != 0u );
				const bool isTwoSided = ( ( nFlags & kDagFlagTwoSided ) != 0u );
				const uint32_t fc = dagNodeFirstChild( node );
				const uint32_t cc = dagNodeChildCount( node );
				const uint32_t mOff = dagNodeMeshletOffset( node );
				const uint32_t mCnt = dagNodeMeshletCount( node );

				const simd_float4 camRelH =
					simd_mul( u.dagToCamRel,
							  simd_float4{ node.boundSphere.x, node.boundSphere.y, node.boundSphere.z, 1.0f } );
				const simd_float3 camRelCenter = camRelH.xyz;
				const float worldRadius = node.boundSphere.w * maxScale;

				if ( ( u.flags & kDagTraverseFrustumCull ) != 0u ) {
					bool inFrustum = true;
					for ( uint32_t p = 0u; p < 6u; ++p ) {
						const auto pl = u.frustumPlanes[p];
						if ( simd_dot( camRelCenter, pl.xyz ) + pl.w + worldRadius < -0.001f ) {
							inFrustum = false;
							break;
						}
					}
					if ( !inFrustum ) {
						++res.stats.frustumCulledNodes;
						continue;
					}
				}

				const float distCm = simd_length( camRelCenter );
				const float selfErrCm = dagHalfToFloat( node.selfErrorHalf ) * maxScale;
				const float selfErrPx = dagProjectErrorPx( selfErrCm, distCm, worldRadius, u.nearPlaneCm,
														   u.viewportHeightPx, u.projP11 );
				const float bias = std::max( u.passErrorBias, 1e-4f );
				const float baseThresh = isImpostor ? u.impostorErrorThresholdPx : u.errorThresholdPx;
				const float effThresh = baseThresh * bias;
				const bool forceBypassImpostor =
					isImpostor && ( ( u.flags & kDagTraverseEnableImpostors ) == 0u );

				const bool canRefine = ( !isLeaf ) && ( cc > 0u ) && ( fc != kDagNoChild );
				const bool wantsRefine = canRefine && ( forceBypassImpostor || ( selfErrPx > effThresh ) );

				bool doEmit = false;
				bool residencyFallback = false;
				bool worklistFallback = false;
				if ( wantsRefine ) {
					bool allRes = ( fc + cc <= asset.nodes.size() );
					for ( uint32_t c = 0u; allRes && c < cc; ++c ) {
						if ( !isPageRes( dagNodeStreamingPage( asset.nodes[fc + c] ) ) ) {
							allRes = false;
						}
					}
					if ( allRes ) {
						const bool fitsWorklist =
							( u.maxWorklistCapacity == 0u ) ||
							( nextQ.size() <= u.maxWorklistCapacity &&
							  cc <= ( u.maxWorklistCapacity - nextQ.size() ) );
						if ( fitsWorklist ) {
							++res.stats.refinedNodeCount;
							res.stats.maxVisitedDepth = std::max( res.stats.maxVisitedDepth, depth + 1u );
							for ( uint32_t c = 0u; c < cc; ++c ) {
								nextQ.push_back( fc + c );
							}
						} else {
							// Zero-drop subtree safety: hold the resident parent node when worklist fills!
							worklistFallback = true;
							++res.stats.worklistOverflowCount;
							doEmit = true;
						}
					} else {
						residencyFallback = true;
						++res.stats.residencyFallbackCount;
						doEmit = true;
						if ( ( u.flags & kDagTraverseEmitPageDemand ) != 0u && !pageDemandOut.empty() &&
							 fc + cc <= asset.nodes.size() ) {
							const uint32_t demandCap = std::min<uint32_t>(
								u.pageDemandCapacity, static_cast<uint32_t>( pageDemandOut.size() ) );
							const uint32_t word = dagPackPageDemandWord( 5u, std::max( selfErrPx, effThresh ),
																		 1u << ( u.demandViewBit & 7u ) );
							for ( uint32_t c = 0u; c < cc; ++c ) {
								const uint32_t childPage = dagNodeStreamingPage( asset.nodes[fc + c] );
								if ( childPage < demandCap && !isPageRes( childPage ) ) {
									pageDemandOut[childPage] = std::max( pageDemandOut[childPage], word );
								}
							}
						}
					}
				} else {
					doEmit = true;
					if ( canRefine && ( u.flags & kDagTraverseEmitPageDemand ) != 0u &&
						 !pageDemandOut.empty() && u.prefetchErrorMultiplier > 0.0f &&
						 u.prefetchErrorMultiplier < 1.0f &&
						 selfErrPx > ( effThresh * u.prefetchErrorMultiplier ) &&
						 fc + cc <= asset.nodes.size() ) {
						const uint32_t demandCap = std::min<uint32_t>(
							u.pageDemandCapacity, static_cast<uint32_t>( pageDemandOut.size() ) );
						const uint32_t word =
							dagPackPageDemandWord( 2u, selfErrPx, 1u << ( u.demandViewBit & 7u ) );
						for ( uint32_t c = 0u; c < cc; ++c ) {
							const uint32_t childPage = dagNodeStreamingPage( asset.nodes[fc + c] );
							if ( childPage < demandCap && !isPageRes( childPage ) ) {
								pageDemandOut[childPage] = std::max( pageDemandOut[childPage], word );
							}
						}
					}
				}

				if ( doEmit && ( u.flags & kDagTraverseConeCull ) != 0u && !isTwoSided && !isImpostor &&
					 node.normalConeAxisCutoff[3] < 127 ) {
					const float cutoff = static_cast<float>( node.normalConeAxisCutoff[3] ) * ( 1.0f / 127.0f );
					const simd_float3 localAxis =
						simd_float3{ static_cast<float>( node.normalConeAxisCutoff[0] ),
									 static_cast<float>( node.normalConeAxisCutoff[1] ),
									 static_cast<float>( node.normalConeAxisCutoff[2] ) } *
						( 1.0f / 127.0f );
					if ( simd_length_squared( localAxis ) >= 1e-4f && distCm > worldRadius ) {
						const simd_float3 r0 = simd_cross( c1, c2 );
						const simd_float3 r1 = simd_cross( c2, c0 );
						const simd_float3 r2 = simd_cross( c0, c1 );
						const float det = simd_dot( c0, r0 );
						if ( std::fabs( det ) >= 1e-8f ) {
							const float detSign = ( det >= 0.0f ) ? 1.0f : -1.0f;
							const simd_float3 rawAxis =
								( r0 * localAxis.x + r1 * localAxis.y + r2 * localAxis.z ) * detSign;
							const float al = simd_length( rawAxis );
							if ( al >= 1e-4f ) {
								const simd_float3 worldAxis = rawAxis / al;
								if ( simd_dot( camRelCenter, worldAxis ) > ( distCm * cutoff + worldRadius ) ) {
									++res.stats.coneCulledNodes;
									doEmit = false;
								}
							}
						}
					}
				}

				if ( doEmit ) {
					++res.stats.visibleNodeCount;
					const uint32_t emitCount = isImpostor ? 1u : mCnt;
					if ( isImpostor ) {
						++res.stats.visibleImpostorCount;
						res.stats.visibleTriangleCount += dagImpostorTriCount( asset.impostors[mOff] );
					} else {
						res.stats.visibleMeshletCount += emitCount;
						for ( uint32_t m = 0u; m < mCnt; ++m ) {
							res.stats.visibleTriangleCount += asset.meshlets[mOff + m].triangleCount;
						}
					}
					float crossFadeWeight = 1.0f;
					bool isCrossFading = false;
					if ( ( u.flags & kDagTraverseCrossFade ) != 0u && !residencyFallback && !worklistFallback &&
						 u.crossFadeWidthRatio > 1e-4f ) {
						const simd_float3 pCam =
							simd_mul( u.dagToCamRel, simd_float4{ node.parentSphere.x, node.parentSphere.y,
																  node.parentSphere.z, 1.0f } )
								.xyz;
						const float pRad = node.parentSphere.w * maxScale;
						const float pErrCm = dagHalfToFloat( node.parentErrorHalf ) * maxScale;
						const float pErrPx = dagProjectErrorPx( pErrCm, simd_length( pCam ), pRad,
																u.nearPlaneCm, u.viewportHeightPx, u.projP11 );
						const float h = std::clamp( u.crossFadeWidthRatio, 0.0f, 0.95f );
						const float bandLo = effThresh * ( 1.0f - h );
						const float bandHi = effThresh * ( 1.0f + h );
						const float bandSpan = std::max( bandHi - bandLo, 1e-4f );
						const float tIn = std::clamp( ( pErrPx - bandLo ) / bandSpan, 0.0f, 1.0f );
						const float fadeIn = tIn * tIn * ( 3.0f - 2.0f * tIn );
						float fadeOut = 1.0f;
						if ( canRefine ) {
							const float tOut = std::clamp( ( selfErrPx - bandLo ) / bandSpan, 0.0f, 1.0f );
							fadeOut = 1.0f - tOut * tOut * ( 3.0f - 2.0f * tOut );
						}
						crossFadeWeight = std::clamp( std::min( fadeIn, fadeOut ), 0.0f, 1.0f );
						isCrossFading = ( crossFadeWeight < 0.999f );
					}
					const uint32_t drawFlags = ( isImpostor ? kDagDrawImpostor : 0u ) |
											   ( residencyFallback ? kDagDrawResidencyFallback : 0u ) |
											   ( isTwoSided ? kDagDrawTwoSided : 0u ) |
											   ( isCrossFading ? kDagDrawCrossFading : 0u ) |
											   ( worklistFallback ? kDagDrawWorklistFallback : 0u );
					const float dither = dagInterleavedGradientNoise( nodeIdx, 0u );
					for ( uint32_t m = 0u; m < emitCount; ++m ) {
						if ( u.maxVisibleDraws > 0u && res.draws.size() >= u.maxVisibleDraws ) {
							++res.stats.drawOverflowCount;
							continue;
						}
						VisibleClusterDraw vd{};
						vd.nodeIndex = nodeIdx;
						vd.meshletIndex = mOff + m;
						vd.materialId =
							isImpostor ? asset.impostors[mOff].materialId : asset.meshlets[mOff + m].materialId;
						uint32_t perDrawFlags = drawFlags;
						if ( !isImpostor ) {
							const uint16_t mf = asset.meshlets[mOff + m].flags;
							if ( ( mf & kDagClusterFlagSimpleStatic ) != 0u ) {
								perDrawFlags |= kDagDrawSimpleStatic;
							}
							if ( ( mf & kDagClusterFlagComplexDeforming ) != 0u ) {
								perDrawFlags |= kDagDrawComplexDeforming;
							}
						}
						vd.drawFlags = perDrawFlags;
						vd.crossFadeWeight = crossFadeWeight;
						vd.ditherThreshold = dither;
						vd.projectedErrorPx = selfErrPx;
						vd.lodDepth = depth;
						res.draws.push_back( vd );
					}
				}
			}
			curQ.swap( nextQ );
			++depth;
		}
		return res;
	}
};

// ============================================================================
// Camera Optics & Frustum Helper for Focal-Length / DRS Uniform Construction
// ============================================================================
struct DagCameraParams {
	simd_float3 positionCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 forward{ 1.0f, 0.0f, 0.0f }; // right-handed Z-up (+X forward)
	simd_float3 right{ 0.0f, -1.0f, 0.0f };
	simd_float3 up{ 0.0f, 0.0f, 1.0f };
	float focalLengthMm = 50.0f;
	float sensorHeightMm = 24.0f;
	float viewportWidthPx = 1920.0f;
	float viewportHeightPx = 1080.0f;
	float nearPlaneCm = 10.0f;
	float farPlaneCm = 2000000.0f; // 20 km

	static DagCameraParams lookAt( simd_float3 eyeCm, simd_float3 targetCm, float focalMm = 50.0f,
								   float vpW = 1920.0f, float vpH = 1080.0f,
								   float sensorHMm = 24.0f ) noexcept {
		DagCameraParams cam{};
		cam.positionCm = eyeCm;
		cam.focalLengthMm = focalMm;
		cam.sensorHeightMm = sensorHMm;
		cam.viewportWidthPx = vpW;
		cam.viewportHeightPx = vpH;
		const simd_float3 f = simd_normalize( targetCm - eyeCm );
		const simd_float3 worldUp =
			( std::fabs( f.z ) > 0.99f ) ? simd_float3{ 0.0f, 1.0f, 0.0f } : simd_float3{ 0.0f, 0.0f, 1.0f };
		cam.forward = f;
		cam.right = simd_normalize( simd_cross( f, worldUp ) );
		cam.up = simd_cross( cam.right, cam.forward );
		return cam;
	}

	[[nodiscard]] float projP11() const noexcept {
		return ( 2.0f * std::max( focalLengthMm, 1.0f ) ) / std::max( sensorHeightMm, 1.0f );
	}

	[[nodiscard]] simd_float4x4 cameraRelativeViewProj() const noexcept {
		const float aspect = std::max( viewportWidthPx, 1.0f ) / std::max( viewportHeightPx, 1.0f );
		const float p11 = projP11();
		const float p00 = p11 / aspect;
		// View matrix mapping camera-relative world point p to camera space (right=+X, up=+Y, forward=+Z).
		const simd_float4x4 view{
			simd_float4{ right.x, up.x, forward.x, 0.0f },
			simd_float4{ right.y, up.y, forward.y, 0.0f },
			simd_float4{ right.z, up.z, forward.z, 0.0f },
			simd_float4{ 0.0f, 0.0f, 0.0f, 1.0f },
		};
		// Reversed-Z projection: nearPlaneCm -> 1.0, farPlaneCm -> 0.0 (exact Metal NDC [0, 1]).
		const float n = std::max( nearPlaneCm, 1.0f );
		const float f = std::max( farPlaneCm, n + 100.0f );
		const float a = -n / ( f - n );
		const float b = ( f * n ) / ( f - n );
		const simd_float4x4 proj{
			simd_float4{ p00, 0.0f, 0.0f, 0.0f },
			simd_float4{ 0.0f, p11, 0.0f, 0.0f },
			simd_float4{ 0.0f, 0.0f, a, 1.0f },
			simd_float4{ 0.0f, 0.0f, b, 0.0f },
		};
		return simd_mul( proj, view );
	}

	[[nodiscard]] DagTraversalUniforms
	makeTraversalUniforms( const ClusterDagAsset& asset, const ClusterLodDagConfig& cfg,
						   simd_float3 dagWorldOriginCm, DagPassKind passKind = kDagPassMainCamera,
						   float errorThresholdPx = -1.0f, uint32_t frameSeed = 0u,
						   uint32_t flags = kDagTraverseDefault ) const noexcept {
		DagTraversalUniforms u{};
		const simd_float3 relOrigin = dagWorldOriginCm - positionCm;
		u.dagToCamRel = simd_float4x4{
			simd_float4{ 1.0f, 0.0f, 0.0f, 0.0f },
			simd_float4{ 0.0f, 1.0f, 0.0f, 0.0f },
			simd_float4{ 0.0f, 0.0f, 1.0f, 0.0f },
			simd_float4{ relOrigin.x, relOrigin.y, relOrigin.z, 1.0f },
		};
		u.viewProj = cameraRelativeViewProj();

		const simd_float4 row0{ u.viewProj.columns[0].x, u.viewProj.columns[1].x, u.viewProj.columns[2].x,
								u.viewProj.columns[3].x };
		const simd_float4 row1{ u.viewProj.columns[0].y, u.viewProj.columns[1].y, u.viewProj.columns[2].y,
								u.viewProj.columns[3].y };
		const simd_float4 row2{ u.viewProj.columns[0].z, u.viewProj.columns[1].z, u.viewProj.columns[2].z,
								u.viewProj.columns[3].z };
		const simd_float4 row3{ u.viewProj.columns[0].w, u.viewProj.columns[1].w, u.viewProj.columns[2].w,
								u.viewProj.columns[3].w };

		auto normalizePlane = []( simd_float4 pl ) noexcept -> simd_float4 {
			const float len = simd_length( pl.xyz );
			return ( len > 1e-6f ) ? ( pl / len ) : pl;
		};
		u.frustumPlanes[0] = normalizePlane( row3 + row0 ); // left
		u.frustumPlanes[1] = normalizePlane( row3 - row0 ); // right
		u.frustumPlanes[2] = normalizePlane( row3 + row1 ); // bottom
		u.frustumPlanes[3] = normalizePlane( row3 - row1 ); // top
		u.frustumPlanes[4] = normalizePlane( row3 - row2 ); // near (Reversed-Z: z <= w)
		u.frustumPlanes[5] = normalizePlane( row2 );		// far  (Reversed-Z: z >= 0)

		u.hiZParams = simd_float4{ 0.0f, 0.0f, 0.0f, 1e-4f };
		u.projP11 = projP11();
		u.viewportHeightPx = viewportHeightPx;
		u.errorThresholdPx = ( errorThresholdPx > 0.0f ) ? errorThresholdPx : cfg.defaultErrorThresholdPx;
		if ( passKind == kDagPassShadowCascade ) {
			u.passErrorBias = cfg.shadowPassErrorBias;
		} else if ( passKind == kDagPassGlobalIllumination ) {
			u.passErrorBias = cfg.giPassErrorBias;
		} else {
			u.passErrorBias = cfg.mainPassErrorBias;
		}
		u.nearPlaneCm = nearPlaneCm;
		u.crossFadeWidthRatio = cfg.crossFadeWidthRatio;
		// Horizon Vista impostors transition smoothly at config-driven impostorErrorScale * base pixel budget
		// (eliminates horizon thrashing while telephoto zoom immediately refines back into real 3D meshlets!).
		u.impostorErrorThresholdPx = u.errorThresholdPx * std::max( cfg.impostorErrorScale, 0.25f );
		u.quantStepCm = asset.quantStepCm;
		u.totalNodeCount = static_cast<uint32_t>( asset.nodes.size() );
		u.rootNodeCount = static_cast<uint32_t>( asset.rootIndices.size() );
		u.pageBitWordCount = ( std::max( asset.streamingPageCount, 1u ) + 31u ) / 32u;
		u.frameSeed = frameSeed;
		u.maxVisibleDraws = cfg.maxVisibleDraws;
		u.maxWorklistCapacity = cfg.maxWorklistCapacity;
		u.flags = flags;
		u.passKind = static_cast<uint32_t>( passKind );
		u.prefetchErrorMultiplier = 0.65f;
		u.pageDemandCapacity = 0u;
		u.demandViewBit = 0u;
		u.demandPad0 = 0u;
		return u;
	}
};

#ifdef __OBJC__
// ============================================================================
// 40-Core Apple Silicon Metal GPU Hierarchical DAG Runtime Driver
//
// Zero steady-state CPU heap allocations during encodeTraversal()!
// Supports independent Main / Shadow / GI passes over ONE shared GPU DAG buffer
// and a compact L1-cached GPU-visible Streaming Residency Bitset.
// ============================================================================
class ClusterLodDagRuntime {
	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	id<MTLComputePipelineState> psoReset_ = nil;
	id<MTLComputePipelineState> psoTraverse_ = nil;
	id<MTLComputePipelineState> psoAdvance_ = nil;
	id<MTLComputePipelineState> psoEvalImpostor_ = nil;

	// Immutable shared GPU DAG buffers
	id<MTLBuffer> nodesBuf_ = nil;
	id<MTLBuffer> meshletsBuf_ = nil;
	id<MTLBuffer> verticesBuf_ = nil;
	id<MTLBuffer> localIndicesBuf_ = nil;
	id<MTLBuffer> impostorsBuf_ = nil;
	id<MTLBuffer> impostorSamplesBuf_ = nil;
	id<MTLBuffer> rootIndicesBuf_ = nil;

	// Compact GPU-visible Streaming Residency Bitset + Double-Buffered Page Demand Feedback
	id<MTLBuffer> pageResidencyBuf_ = nil;
	id<MTLBuffer> pageDemandBuf_[2] = { nil, nil };
	id<MTLBuffer> dummyDemandBuf_ = nil;
	uint32_t pageBitWordCount_ = 1u;
	uint32_t streamingPageCount_ = 1u;
	uint32_t activeDemandSlot_ = 0u;

	// Pre-allocated ping-pong traversal queues, indirect args, visible draws & stats (0 frame allocs!)
	id<MTLBuffer> worklistBuf_[2] = { nil, nil };
	id<MTLBuffer> countersBuf_ = nil;
	id<MTLBuffer> dispatchArgsBuf_ = nil;
	id<MTLBuffer> visibleDrawsBuf_ = nil;
	id<MTLBuffer> perDrawArgsBuf_ = nil;
	id<MTLBuffer> summaryDrawArgsBuf_ = nil;
	id<MTLBuffer> statsBuf_ = nil;
	id<MTLTexture> dummyHiZTex_ = nil;

	uint32_t levelCount_ = 1u;
	uint32_t rootCount_ = 0u;
	uint32_t maxVisibleDraws_ = 0u;
	mutable uint32_t lastEncodedMaxVisibleDraws_ = 0u;
	uint32_t maxWorklistCapacity_ = 0u;
	size_t staticDagGpuBytes_ = 0u;
	size_t transientScratchGpuBytes_ = 0u;

	static void requireOk( bool ok, const char* what, NSError* err = nil ) {
		if ( !ok ) {
			std::string msg( what );
			if ( err ) {
				msg += ": ";
				msg += err.localizedDescription.UTF8String;
			}
			throw std::runtime_error( msg );
		}
	}

	static std::string readSourceFile( const char* relPath ) {
		std::ifstream f( relPath );
		if ( !f ) {
			f.open( std::string( "../" ) + relPath );
		}
		requireOk( bool( f ), ( std::string( "Missing ClusterLodDag shader file: " ) + relPath ).c_str() );
		std::string s{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
		if ( s.starts_with( "#pragma once" ) ) {
			const size_t nl = s.find( '\n' );
			if ( nl != std::string::npos ) {
				s.erase( 0, nl + 1u );
			}
		}
		return s + "\n";
	}

	static constexpr uint32_t roundUpSimd32( uint32_t count,
											 uint32_t maxTg = kDagWorkgroupSize ) noexcept {
		const uint32_t clamped = std::max( count, 1u );
		const uint32_t rounded = ( ( clamped + 31u ) / 32u ) * 32u;
		return std::min( rounded, maxTg );
	}

	id<MTLComputePipelineState> buildPso( NSString* fnName ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		requireOk( fn != nil, "Missing ClusterLodDag Metal kernel" );
		id<MTLComputePipelineState> pso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		requireOk( pso != nil, "Failed to build ClusterLodDag compute PSO", err );
		return pso;
	}

public:
	ClusterLodDagRuntime() = default;

	void initialize( id<MTLDevice> device, const ClusterDagAsset& asset, const ClusterLodDagConfig& cfg,
					 const char* headerPath = "OrraMetal/Engine/World/ClusterLodDag.h",
					 const char* metalPath = "OrraMetal/Engine/World/ClusterLodDag.metal" ) {
		requireOk( device != nil, "ClusterLodDagRuntime requires a valid MTLDevice" );
		device_ = device;

		const std::string combinedSource = readSourceFile( headerPath ) + readSourceFile( metalPath );
		MTLCompileOptions* opts = [MTLCompileOptions new];
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
		NSError* err = nil;
		library_ = [device_ newLibraryWithSource:[NSString stringWithUTF8String:combinedSource.c_str()]
										 options:opts
										   error:&err];
		requireOk( library_ != nil, "Failed to compile ClusterLodDag.metal", err );

		psoReset_ = buildPso( @"resetClusterDagTraversal" );
		psoTraverse_ = buildPso( @"traverseClusterDagKernel" );
		psoAdvance_ = buildPso( @"advanceClusterDagLevel" );
		psoEvalImpostor_ = buildPso( @"evaluateOctahedralImpostorKernel" );

		uploadAsset( asset, cfg );
	}

	void uploadAsset( const ClusterDagAsset& asset, const ClusterLodDagConfig& cfg ) {
		auto makeSharedBuf = [&]( const void* data, size_t bytes ) -> id<MTLBuffer> {
			const size_t allocBytes = std::max<size_t>( bytes, 16u );
			id<MTLBuffer> buf = [device_ newBufferWithLength:allocBytes options:MTLResourceStorageModeShared];
			requireOk( buf != nil, "Failed to allocate ClusterLodDag Metal buffer" );
			std::memset( buf.contents, 0, allocBytes );
			if ( data != nullptr && bytes > 0u ) {
				std::memcpy( buf.contents, data, bytes );
			}
			return buf;
		};
		auto makePrivateBuf = [&]( size_t bytes ) -> id<MTLBuffer> {
			const size_t allocBytes = std::max<size_t>( bytes, 16u );
			id<MTLBuffer> buf = [device_ newBufferWithLength:allocBytes options:MTLResourceStorageModePrivate];
			requireOk( buf != nil, "Failed to allocate ClusterLodDag private Metal buffer" );
			return buf;
		};

		const size_t nodesB = asset.nodes.size() * sizeof( ClusterDagNode );
		const size_t meshletsB = asset.meshlets.size() * sizeof( ClusterMeshletDesc );
		const size_t vertsB = asset.vertices.size() * sizeof( CompactClusterVertex );
		const size_t idxB = asset.localIndices.size() * sizeof( uint8_t );
		const size_t impB = asset.impostors.size() * sizeof( OctahedralImpostorCard );
		const size_t impSampB = asset.impostorSamples.size() * sizeof( OctahedralViewSample );
		const size_t rootsB = asset.rootIndices.size() * sizeof( uint32_t );

		nodesBuf_ = makeSharedBuf( nodesB ? asset.nodes.data() : nullptr, nodesB );
		meshletsBuf_ = makeSharedBuf( meshletsB ? asset.meshlets.data() : nullptr, meshletsB );
		verticesBuf_ = makeSharedBuf( vertsB ? asset.vertices.data() : nullptr, vertsB );
		localIndicesBuf_ = makeSharedBuf( idxB ? asset.localIndices.data() : nullptr, idxB );
		impostorsBuf_ = makeSharedBuf( impB ? asset.impostors.data() : nullptr, impB );
		impostorSamplesBuf_ = makeSharedBuf( impSampB ? asset.impostorSamples.data() : nullptr, impSampB );
		rootIndicesBuf_ = makeSharedBuf( rootsB ? asset.rootIndices.data() : nullptr, rootsB );

		streamingPageCount_ = std::max( asset.streamingPageCount, 1u );
		pageBitWordCount_ = ( streamingPageCount_ + 31u ) / 32u;
		pageResidencyBuf_ = makeSharedBuf( nullptr, pageBitWordCount_ * sizeof( uint32_t ) );
		pageDemandBuf_[0] = makeSharedBuf( nullptr, streamingPageCount_ * sizeof( uint32_t ) );
		pageDemandBuf_[1] = makeSharedBuf( nullptr, streamingPageCount_ * sizeof( uint32_t ) );
		dummyDemandBuf_ = makeSharedBuf( nullptr, sizeof( uint32_t ) );
		activeDemandSlot_ = 0u;
		clearPageDemand( 0u );
		clearPageDemand( 1u );
		std::memset( dummyDemandBuf_.contents, 0, sizeof( uint32_t ) );
		setAllPagesResident( true );

		levelCount_ = std::max( asset.levelCount, 1u );
		rootCount_ = static_cast<uint32_t>( asset.rootIndices.size() );
		maxVisibleDraws_ = std::max( cfg.maxVisibleDraws, 256u );
		lastEncodedMaxVisibleDraws_ = maxVisibleDraws_;
		maxWorklistCapacity_ = std::max( cfg.maxWorklistCapacity, std::max( rootCount_, 256u ) );

		// GPU-only internal ping-pong worklists, counters & indirect dispatch args stay Private
		// (zero CPU coherency overhead!); CPU-readback buffers stay Shared for zero-copy views.
		worklistBuf_[0] = makePrivateBuf( maxWorklistCapacity_ * sizeof( uint32_t ) );
		worklistBuf_[1] = makePrivateBuf( maxWorklistCapacity_ * sizeof( uint32_t ) );
		countersBuf_ = makePrivateBuf( sizeof( DagWorklistCounters ) );
		dispatchArgsBuf_ = makePrivateBuf( sizeof( DagDispatchIndirectArgs ) );
		visibleDrawsBuf_ = makeSharedBuf( nullptr, maxVisibleDraws_ * sizeof( VisibleClusterDraw ) );
		perDrawArgsBuf_ = makeSharedBuf( nullptr, maxVisibleDraws_ * sizeof( DagDrawIndirectArgs ) );
		summaryDrawArgsBuf_ = makeSharedBuf( nullptr, sizeof( DagDrawIndirectArgs ) );
		statsBuf_ = makeSharedBuf( nullptr, sizeof( DagTraversalStats ) );

		// 1x1 dummy R32Float Hi-Z texture when caller doesn't bind an active Hi-Z pyramid.
		MTLTextureDescriptor* td =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
															   width:1
															  height:1
														   mipmapped:NO];
		td.usage = MTLTextureUsageShaderRead;
		td.storageMode = MTLStorageModeShared;
		dummyHiZTex_ = [device_ newTextureWithDescriptor:td];
		const float zeroDepth = 0.0f;
		[dummyHiZTex_ replaceRegion:MTLRegionMake2D( 0, 0, 1, 1 )
						mipmapLevel:0
						  withBytes:&zeroDepth
						bytesPerRow:4];

		staticDagGpuBytes_ = nodesB + meshletsB + vertsB + idxB + impB + impSampB + rootsB +
							 pageBitWordCount_ * sizeof( uint32_t );
		transientScratchGpuBytes_ =
			2u * maxWorklistCapacity_ * sizeof( uint32_t ) + sizeof( DagWorklistCounters ) +
			sizeof( DagDispatchIndirectArgs ) +
			maxVisibleDraws_ * ( sizeof( VisibleClusterDraw ) + sizeof( DagDrawIndirectArgs ) ) +
			sizeof( DagDrawIndirectArgs ) + sizeof( DagTraversalStats ) +
			2u * streamingPageCount_ * sizeof( uint32_t );
	}

	void setAllPagesResident( bool resident ) noexcept {
		auto* words = static_cast<uint32_t*>( pageResidencyBuf_.contents );
		std::memset( words, resident ? 0xFF : 0x00, pageBitWordCount_ * sizeof( uint32_t ) );
	}

	void setPageResident( uint32_t pageId, bool resident ) noexcept {
		if ( pageId >= streamingPageCount_ ) {
			return;
		}
		auto* words = static_cast<uint32_t*>( pageResidencyBuf_.contents );
		const uint32_t w = pageId >> 5u;
		const uint32_t mask = 1u << ( pageId & 31u );
		if ( resident ) {
			words[w] |= mask;
		} else {
			words[w] &= ~mask;
		}
	}

	// Zero-allocation sync hook from ResourceStreamEngine residency predicates!
	template <class Predicate> void syncResidency( Predicate&& isPageResidentFn ) noexcept {
		auto* words = static_cast<uint32_t*>( pageResidencyBuf_.contents );
		for ( uint32_t w = 0u; w < pageBitWordCount_; ++w ) {
			uint32_t bits = 0u;
			const uint32_t basePage = w * 32u;
			const uint32_t endPage = std::min( basePage + 32u, streamingPageCount_ );
			for ( uint32_t p = basePage; p < endPage; ++p ) {
				if ( isPageResidentFn( p ) ) {
					bits |= ( 1u << ( p - basePage ) );
				}
			}
			words[w] = bits;
		}
	}

	[[nodiscard]] std::span<const uint32_t> pageResidencyWords() const noexcept {
		return std::span<const uint32_t>( static_cast<const uint32_t*>( pageResidencyBuf_.contents ),
										  pageBitWordCount_ );
	}

	void clearPageDemand( uint32_t slot ) noexcept {
		const uint32_t idx = slot & 1u;
		if ( pageDemandBuf_[idx] != nil ) {
			std::memset( pageDemandBuf_[idx].contents, 0, streamingPageCount_ * sizeof( uint32_t ) );
		}
	}

	void clearActivePageDemand() noexcept { clearPageDemand( activeDemandSlot_ ); }

	void advanceDemandSlot() noexcept { activeDemandSlot_ ^= 1u; }

	[[nodiscard]] std::span<const uint32_t> readbackPageDemand() const noexcept {
		id<MTLBuffer> buf = pageDemandBuf_[activeDemandSlot_];
		if ( buf == nil ) {
			return {};
		}
		return std::span<const uint32_t>( static_cast<const uint32_t*>( buf.contents ), streamingPageCount_ );
	}

	[[nodiscard]] id<MTLBuffer> pageDemandBuffer() const noexcept { return pageDemandBuf_[activeDemandSlot_]; }

	// Dispatches top-down hierarchical GPU traversal into an existing compute encoder with ZERO CPU heap
	// allocations. Passes per-pass uniforms via inline setBytes so independent Main / Shadow / GI passes
	// encoded into the same MTLCommandBuffer never overwrite each other's parameters.
	void encodeTraversalWithDemandEncoder( id<MTLComputeCommandEncoder> enc,
										   const DagTraversalUniforms& uniforms, id<MTLBuffer> pageDemandBuf,
										   uint32_t pageDemandCapacity, id<MTLTexture> hiZTexture = nil,
										   NSUInteger pageDemandByteOffset = 0u ) const noexcept {
		DagTraversalUniforms eff = uniforms;
		eff.maxVisibleDraws = std::min( eff.maxVisibleDraws, maxVisibleDraws_ );
		eff.maxWorklistCapacity = std::min( eff.maxWorklistCapacity, maxWorklistCapacity_ );
		eff.rootNodeCount = std::min( eff.rootNodeCount, rootCount_ );
		lastEncodedMaxVisibleDraws_ = eff.maxVisibleDraws;

		id<MTLBuffer> boundDemand = dummyDemandBuf_;
		NSUInteger boundDemandOffset = 0u;
		if ( pageDemandBuf != nil && pageDemandCapacity > 0u ) {
			boundDemand = pageDemandBuf;
			boundDemandOffset = pageDemandByteOffset;
			eff.flags |= kDagTraverseEmitPageDemand;
			eff.pageDemandCapacity = pageDemandCapacity;
		} else {
			eff.flags &= ~kDagTraverseEmitPageDemand;
			eff.pageDemandCapacity = 0u;
		}
		id<MTLTexture> boundHiZ = hiZTexture ? hiZTexture : dummyHiZTex_;

		// 1. Reset counters & seed root worklist[0].
		[enc setComputePipelineState:psoReset_];
		[enc setBytes:&eff length:sizeof( eff ) atIndex:0];
		[enc setBuffer:rootIndicesBuf_ offset:0 atIndex:1];
		[enc setBuffer:worklistBuf_[0] offset:0 atIndex:2];
		[enc setBuffer:countersBuf_ offset:0 atIndex:3];
		[enc setBuffer:dispatchArgsBuf_ offset:0 atIndex:4];
		[enc setBuffer:summaryDrawArgsBuf_ offset:0 atIndex:5];
		[enc setBuffer:statsBuf_ offset:0 atIndex:6];
		const uint32_t resetThreads = std::max( eff.rootNodeCount, 1u );
		const uint32_t resetTg = roundUpSimd32( resetThreads, kDagWorkgroupSize );
		const uint32_t resetGroups = ( resetThreads + resetTg - 1u ) / resetTg;
		[enc dispatchThreadgroups:MTLSizeMake( resetGroups, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( resetTg, 1, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// 2. Ping-pong top-down level queues driven by GPU indirect dispatch (empty levels = 0 TGs!).
		const MTLSize tgSize = MTLSizeMake( kDagWorkgroupSize, 1, 1 );
		for ( uint32_t depth = 0u; depth < levelCount_; ++depth ) {
			const uint32_t inSlot = depth & 1u;
			const uint32_t outSlot = inSlot ^ 1u;

			[enc setComputePipelineState:psoTraverse_];
			[enc setBytes:&eff length:sizeof( eff ) atIndex:0];
			[enc setBuffer:nodesBuf_ offset:0 atIndex:1];
			[enc setBuffer:meshletsBuf_ offset:0 atIndex:2];
			[enc setBuffer:impostorsBuf_ offset:0 atIndex:3];
			[enc setBuffer:pageResidencyBuf_ offset:0 atIndex:4];
			[enc setBuffer:worklistBuf_[inSlot] offset:0 atIndex:5];
			[enc setBuffer:worklistBuf_[outSlot] offset:0 atIndex:6];
			[enc setBuffer:countersBuf_ offset:0 atIndex:7];
			[enc setBuffer:visibleDrawsBuf_ offset:0 atIndex:8];
			[enc setBuffer:perDrawArgsBuf_ offset:0 atIndex:9];
			[enc setBuffer:summaryDrawArgsBuf_ offset:0 atIndex:10];
			[enc setBuffer:statsBuf_ offset:0 atIndex:11];
			[enc setBuffer:boundDemand offset:boundDemandOffset atIndex:12];
			[enc setTexture:boundHiZ atIndex:0];
			[enc dispatchThreadgroupsWithIndirectBuffer:dispatchArgsBuf_
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgSize];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

			if ( depth + 1u < levelCount_ ) {
				[enc setComputePipelineState:psoAdvance_];
				[enc setBytes:&eff length:sizeof( eff ) atIndex:0];
				[enc setBuffer:countersBuf_ offset:0 atIndex:1];
				[enc setBuffer:dispatchArgsBuf_ offset:0 atIndex:2];
				[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			}
		}
	}

	void encodeTraversalWithEncoder( id<MTLComputeCommandEncoder> enc, const DagTraversalUniforms& uniforms,
									 id<MTLTexture> hiZTexture = nil ) const noexcept {
		encodeTraversalWithDemandEncoder( enc, uniforms, nil, 0u, hiZTexture );
	}

	// Dispatches top-down hierarchical GPU traversal into `cmdBuf` with ZERO engine CPU heap allocations!
	void encodeTraversal( id<MTLCommandBuffer> cmdBuf, const DagTraversalUniforms& uniforms,
						  id<MTLTexture> hiZTexture = nil ) const {
		id<MTLComputeCommandEncoder> enc = [cmdBuf computeCommandEncoder];
		encodeTraversalWithEncoder( enc, uniforms, hiZTexture );
		[enc endEncoding];
	}

	// Dispatches traversal with closed-loop GPU page-demand emission into either `externalPageDemandBuf`
	// (e.g. ViewDependentStreamer's shared GPU demand buffer) or the internal double-buffered demand table.
	void encodeTraversalWithDemand( id<MTLCommandBuffer> cmdBuf, const DagTraversalUniforms& uniforms,
									id<MTLBuffer> externalPageDemandBuf = nil,
									uint32_t externalDemandCapacity = 0u, id<MTLTexture> hiZTexture = nil,
									bool clearInternalDemand = true,
									NSUInteger externalDemandByteOffset = 0u ) {
		id<MTLBuffer> demandBuf = externalPageDemandBuf;
		uint32_t demandCap = externalDemandCapacity;
		NSUInteger demandByteOff = externalDemandByteOffset;
		if ( demandBuf == nil ) {
			if ( clearInternalDemand ) {
				clearActivePageDemand();
			}
			demandBuf = pageDemandBuf_[activeDemandSlot_];
			demandCap = streamingPageCount_;
			demandByteOff = 0u;
		}
		id<MTLComputeCommandEncoder> enc = [cmdBuf computeCommandEncoder];
		encodeTraversalWithDemandEncoder( enc, uniforms, demandBuf, demandCap, hiZTexture, demandByteOff );
		[enc endEncoding];
	}

	// GPU batch evaluation of octahedral view-interpolated albedo + normal for Vista impostors.
	void encodeImpostorEval( id<MTLCommandBuffer> cmdBuf, id<MTLBuffer> queriesBuf, id<MTLBuffer> resultsBuf,
							 uint32_t queryCount ) const {
		if ( queryCount == 0u ) {
			return;
		}
		id<MTLComputeCommandEncoder> enc = [cmdBuf computeCommandEncoder];
		[enc setComputePipelineState:psoEvalImpostor_];
		[enc setBuffer:impostorsBuf_ offset:0 atIndex:0];
		[enc setBuffer:impostorSamplesBuf_ offset:0 atIndex:1];
		[enc setBuffer:queriesBuf offset:0 atIndex:2];
		[enc setBuffer:resultsBuf offset:0 atIndex:3];
		[enc setBytes:&queryCount length:sizeof( queryCount ) atIndex:4];
		const uint32_t evalTg = roundUpSimd32( queryCount, kDagWorkgroupSize );
		const uint32_t evalGroups = ( queryCount + evalTg - 1u ) / evalTg;
		[enc dispatchThreadgroups:MTLSizeMake( evalGroups, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( evalTg, 1, 1 )];
		[enc endEncoding];
	}

	[[nodiscard]] DagTraversalStats readStats() const noexcept {
		return *static_cast<const DagTraversalStats*>( statsBuf_.contents );
	}
	[[nodiscard]] DagDrawIndirectArgs readSummaryDrawArgs() const noexcept {
		return *static_cast<const DagDrawIndirectArgs*>( summaryDrawArgsBuf_.contents );
	}
	[[nodiscard]] std::span<const VisibleClusterDraw> visibleDrawsView() const noexcept {
		const uint32_t effCap = std::min( maxVisibleDraws_, lastEncodedMaxVisibleDraws_ );
		const uint32_t n = std::min( readSummaryDrawArgs().instanceCount, effCap );
		return std::span<const VisibleClusterDraw>(
			static_cast<const VisibleClusterDraw*>( visibleDrawsBuf_.contents ), n );
	}
	[[nodiscard]] std::span<const DagDrawIndirectArgs> perDrawArgsView() const noexcept {
		const uint32_t effCap = std::min( maxVisibleDraws_, lastEncodedMaxVisibleDraws_ );
		const uint32_t n = std::min( readSummaryDrawArgs().instanceCount, effCap );
		return std::span<const DagDrawIndirectArgs>(
			static_cast<const DagDrawIndirectArgs*>( perDrawArgsBuf_.contents ), n );
	}

	[[nodiscard]] size_t staticDagGpuBytes() const noexcept { return staticDagGpuBytes_; }
	[[nodiscard]] size_t transientScratchGpuBytes() const noexcept { return transientScratchGpuBytes_; }
	[[nodiscard]] size_t totalGpuBytes() const noexcept {
		return staticDagGpuBytes_ + transientScratchGpuBytes_;
	}
	[[nodiscard]] uint32_t streamingPageCount() const noexcept { return streamingPageCount_; }
	[[nodiscard]] id<MTLBuffer> nodesBuffer() const noexcept { return nodesBuf_; }
	[[nodiscard]] id<MTLBuffer> visibleDrawsBuffer() const noexcept { return visibleDrawsBuf_; }
	[[nodiscard]] id<MTLBuffer> perDrawArgsBuffer() const noexcept { return perDrawArgsBuf_; }
	[[nodiscard]] id<MTLBuffer> summaryDrawArgsBuffer() const noexcept { return summaryDrawArgsBuf_; }
};
#endif

} // namespace engine::world
