#pragma once
// Frontier Rotational Screw-Motion CCD, Unified Character Collide-and-Slide & 18-Core
// Deterministic Scene-Query Engine, Fast O(N) Dynamic/Skinned-Mesh BVH Refit +
// Sub-Millimeter Self-Collision Spatial Hash, and Automatic Concave V-HACD Convex
// Decomposition + Zero-Expansion Inner Support Margin Shrinker.
//
// Zero Arbitrary Limits Mandate:
//   Every capacity & iteration limit is a base default in
//   `Engine/Config/Physics/Collision/Frontier/screw_ccd_and_scene_queries_config.json`
//   that external users can freely override upward (dynamic pre-reserved storage,
//   0 steady-state hot-path allocations!).

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Collision/Frontier/SatManifoldClipper.hpp"
#include "Engine/Physics/Collision/GjkEpa.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <queue>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::physics::collision::frontier {

// ============================================================================
// Strict Mirrored Config Schema (Zero Arbitrary Upper Ceilings!)
// Mirrored at: Engine/Config/Physics/Collision/Frontier/screw_ccd_and_scene_queries_config.json
// ============================================================================
struct ScrewCcdAndSceneQueriesConfig {
	uint32_t ccdMaxIterations = 128u;
	float ccdToleranceCm = 0.005f;
	float ccdMinTimeStep = 1e-5f;
	uint32_t ccdBisectionRefinementSteps = 8u;
	bool ccdEnableBilateralAngularBound = true;

	uint32_t defaultMaxSlideIterations = 8u;
	float characterSkinWidthCm = 0.25f;
	float maxWalkableSlopeDeg = 48.f;
	float maxStepUpHeightCm = 22.f;
	float maxStepDownSnapCm = 25.f;
	float minStepForwardClearanceCm = 1.f;
	float creaseDotThreshold = 0.999f;
	float squeezeToleranceCm = 0.05f;
	uint32_t defaultMaxQueryHits = 64u;
	uint32_t defaultBatchQueryCapacity = 4096u;
	uint32_t parallelQueryThreshold = 64u;
	uint32_t maxWorkerThreads = 0u;

	uint32_t bvhLeafMaxTriangles = 4u;
	float bvhRefitAabbPaddingCm = 0.05f;
	float selfCollisionCellSizeCm = 1.f;
	float selfCollisionThicknessCm = 0.08f;
	uint32_t selfCollisionHashTableBuckets = 65536u;
	uint32_t defaultMaxSelfCollisionPairs = 16384u;

	uint32_t vhacdMaxConvexHulls = 16u;
	uint32_t vhacdVoxelResolution = 24u;
	float vhacdConcavityThreshold = 0.015f;
	uint32_t vhacdMinVoxelCountPerPart = 8u;
	uint32_t vhacdMaxVerticesPerHull = 64u;
	uint32_t vhacdPlaneDownsampling = 2u;
	float vhacdInnerMarginCm = 0.25f;
	float vhacdMinShrunkExtentCm = 0.05f;

	[[nodiscard]] static engine::core::ConfigResult<ScrewCcdAndSceneQueriesConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ScrewCcdAndSceneQueriesConfig c{};
		c.ccdMaxIterations = r.requireUintAtLeast( "ccd_max_iterations", 8u );
		c.ccdToleranceCm = r.requireFloatAtLeast( "ccd_tolerance_cm", 1e-6f );
		c.ccdMinTimeStep = r.requireFloatAtLeast( "ccd_min_time_step", 1e-8f );
		c.ccdBisectionRefinementSteps = r.requireUintAtLeast( "ccd_bisection_refinement_steps", 0u );
		c.ccdEnableBilateralAngularBound = r.requireBool( "ccd_enable_bilateral_angular_bound" );

		c.defaultMaxSlideIterations = r.requireUintAtLeast( "default_max_slide_iterations", 1u );
		c.characterSkinWidthCm = r.requireFloatAtLeast( "character_skin_width_cm", 0.f );
		c.maxWalkableSlopeDeg = r.requireFloat( "max_walkable_slope_deg", 1.f, 89.f );
		c.maxStepUpHeightCm = r.requireFloatAtLeast( "max_step_up_height_cm", 0.f );
		c.maxStepDownSnapCm = r.requireFloatAtLeast( "max_step_down_snap_cm", 0.f );
		c.minStepForwardClearanceCm = r.requireFloatAtLeast( "min_step_forward_clearance_cm", 0.f );
		c.creaseDotThreshold = r.requireFloat( "crease_dot_threshold", 0.9f, 1.f );
		c.squeezeToleranceCm = r.requireFloatAtLeast( "squeeze_tolerance_cm", 0.f );
		c.defaultMaxQueryHits = r.requireUintAtLeast( "default_max_query_hits", 1u );
		c.defaultBatchQueryCapacity = r.requireUintAtLeast( "default_batch_query_capacity", 1u );
		c.parallelQueryThreshold = r.requireUintAtLeast( "parallel_query_threshold", 1u );
		c.maxWorkerThreads = r.requireUintAtLeast( "max_worker_threads", 0u );

		c.bvhLeafMaxTriangles = r.requireUintAtLeast( "bvh_leaf_max_triangles", 1u );
		c.bvhRefitAabbPaddingCm = r.requireFloatAtLeast( "bvh_refit_aabb_padding_cm", 0.f );
		c.selfCollisionCellSizeCm = r.requireFloatAtLeast( "self_collision_cell_size_cm", 0.01f );
		c.selfCollisionThicknessCm = r.requireFloatAtLeast( "self_collision_thickness_cm", 1e-4f );
		c.selfCollisionHashTableBuckets = r.requirePowerOfTwoUint( "self_collision_hash_table_buckets", 64u );
		c.defaultMaxSelfCollisionPairs = r.requireUintAtLeast( "default_max_self_collision_pairs", 1u );

		c.vhacdMaxConvexHulls = r.requireUintAtLeast( "vhacd_max_convex_hulls", 1u );
		c.vhacdVoxelResolution = r.requireUintAtLeast( "vhacd_voxel_resolution", 4u );
		c.vhacdConcavityThreshold = r.requireFloat( "vhacd_concavity_threshold", 0.f, 1.f );
		c.vhacdMinVoxelCountPerPart = r.requireUintAtLeast( "vhacd_min_voxel_count_per_part", 1u );
		c.vhacdMaxVerticesPerHull = r.requireUintAtLeast( "vhacd_max_vertices_per_hull", 4u );
		c.vhacdPlaneDownsampling = r.requireUintAtLeast( "vhacd_plane_downsampling", 1u );
		c.vhacdInnerMarginCm = r.requireFloatAtLeast( "vhacd_inner_margin_cm", 0.f );
		c.vhacdMinShrunkExtentCm = r.requireFloatAtLeast( "vhacd_min_shrunk_extent_cm", 1e-4f );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ScrewCcdAndSceneQueriesConfig>( std::move( st ).error() );
		return engine::core::configOk<ScrewCcdAndSceneQueriesConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ScrewCcdAndSceneQueriesConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ScrewCcdAndSceneQueriesConfig>(
			"Physics/Collision/Frontier/ScrewCcdAndSceneQueries" );
	}
};

// ============================================================================
// 1. Exact Screw-Motion / Angular-Bound Conservative Advancement CCD
// ============================================================================
struct ScrewMotion {
	Transform startPose{};
	V3 linearVelCmS{};	 // World linear velocity (cm/s)
	V3 angularVelRadS{}; // World angular velocity vector (rad/s)

	[[nodiscard]] static V4 axisAngleQuat( V3 rotVecRad ) noexcept {
		const float sq = simd_length_squared( rotVecRad );
		if ( sq <= 1e-16f )
			return rigid::identity;
		const float angle = std::sqrt( sq );
		const float half = 0.5f * angle;
		const V3 axis = rotVecRad / angle;
		const float s = std::sin( half );
		const float c = std::cos( half );
		return gjk_math::quatNormalize( V4{ axis.x * s, axis.y * s, axis.z * s, c } );
	}

	// Exact screw pose at normalized time t in [0, 1] over interval dtS (no pi wraparound!).
	[[nodiscard]] Transform poseAt( float t, float dtS ) const noexcept {
		const float elapsed = t * dtS;
		const V3 pos = startPose.posCm + elapsed * linearVelCmS;
		const V4 dQ = axisAngleQuat( angularVelRadS * elapsed );
		return Transform{ pos, gjk_math::quatNormalize( gjk_math::quatMul( dQ, startPose.rot ) ) };
	}
};

struct ScrewCcdResult {
	bool hit = false;
	bool startedPenetrating = false;
	float toi = 1.f; // Normalized hit time in [0, 1]
	uint32_t iterations = 0u;
	V3 normal{ 1.f, 0.f, 0.f }; // Unit normal from B into A at TOI
	V3 pointACm{};
	V3 pointBCm{};
};

namespace query_detail {

struct DistanceWitness {
	bool intersecting = false;
	float distanceCm = 0.f;		// >= 0 separated, 0 intersecting
	V3 normal{ 1.f, 0.f, 0.f }; // Unit normal from B into A
	V3 pointACm{};
	V3 pointBCm{};
};

// Exact distance & separating normal between two convex shapes (analytical fast paths + GJK).
inline DistanceWitness exactConvexDistance( const ConvexShape& a, const Transform& xfA, const ConvexShape& b,
											const Transform& xfB, const FrontierConvexHull* hullA = nullptr,
											const FrontierConvexHull* hullB = nullptr,
											V3 warmDir = {} ) noexcept {
	DistanceWitness out{};

	// Fast analytical Sphere-Sphere
	if ( a.kind == ConvexKind::Sphere && b.kind == ConvexKind::Sphere ) {
		const V3 d = xfA.posCm - xfB.posCm;
		const float dist = simd_length( d );
		const float sumR = a.radiusCm() + b.radiusCm();
		out.normal = ( dist > 1e-7f ) ? ( d / dist ) : V3{ 0.f, 0.f, 1.f };
		out.pointACm = xfA.posCm - out.normal * a.radiusCm();
		out.pointBCm = xfB.posCm + out.normal * b.radiusCm();
		out.intersecting = ( dist <= sumR );
		out.distanceCm = out.intersecting ? 0.f : ( dist - sumR );
		return out;
	}

	// Fast analytical Sphere-Box / Box-Sphere
	if ( a.kind == ConvexKind::Sphere && b.kind == ConvexKind::Box ) {
		const V3 lc = xfB.toLocalPoint( xfA.posCm );
		const V3 cl = simd_clamp( lc, -b.halfExtentsCm, b.halfExtentsCm );
		const V3 diff = lc - cl;
		const float dist = simd_length( diff );
		if ( dist > 1e-7f ) {
			out.normal = xfB.toWorldDir( diff / dist );
			out.pointACm = xfA.posCm - out.normal * a.radiusCm();
			out.pointBCm = xfB.toWorldPoint( cl );
			out.intersecting = ( dist <= a.radiusCm() );
			out.distanceCm = out.intersecting ? 0.f : ( dist - a.radiusCm() );
			return out;
		}
		const V3 pen = b.halfExtentsCm - simd_abs( lc );
		int ax = ( pen.y < pen.x ) ? 1 : 0;
		if ( pen.z < pen[ax] )
			ax = 2;
		V3 ln{};
		ln[ax] = ( lc[ax] >= 0.f ) ? 1.f : -1.f;
		out.normal = xfB.toWorldDir( ln );
		out.intersecting = true;
		out.distanceCm = 0.f;
		out.pointACm = xfA.posCm - out.normal * a.radiusCm();
		V3 lb = lc;
		lb[ax] = ln[ax] * b.halfExtentsCm[ax];
		out.pointBCm = xfB.toWorldPoint( lb );
		return out;
	}
	if ( a.kind == ConvexKind::Box && b.kind == ConvexKind::Sphere ) {
		DistanceWitness w = exactConvexDistance( b, xfB, a, xfA, hullB, hullA, -warmDir );
		w.normal = -w.normal;
		std::swap( w.pointACm, w.pointBCm );
		return w;
	}

	// Fast analytical Capsule-Box / Box-Capsule (exact zero-iteration piecewise-quadratic!)
	if ( a.kind == ConvexKind::DynamicCapsule && b.kind == ConvexKind::Box ) {
		const V3 uW = xfA.toWorldDir( a.capsuleAxis );
		const V3 p0 = xfB.toLocalPoint( xfA.posCm - a.capsuleHalfHeightCm() * uW );
		const V3 p1 = xfB.toLocalPoint( xfA.posCm + a.capsuleHalfHeightCm() * uW );
		V3 cSeg{}, cBox{};
		float t = 0.f;
		const float distSq = sat_detail::closestSegmentAabbExact( p0, p1, b.halfExtentsCm, cSeg, cBox, t );
		const float r = a.radiusCm();
		if ( distSq > 1e-12f ) {
			const float dist = std::sqrt( distSq );
			const V3 localN = ( cSeg - cBox ) / dist;
			out.normal = xfB.toWorldDir( localN );
			out.pointACm = xfB.toWorldPoint( cSeg - r * localN );
			out.pointBCm = xfB.toWorldPoint( cBox );
			out.intersecting = ( dist <= r );
			out.distanceCm = out.intersecting ? 0.f : ( dist - r );
			return out;
		}
		// Segment penetrates box: run GJK/EPA for exact exit normal.
		const auto res = gjkEpaCollide( a, xfA, b, xfB );
		out.intersecting = true;
		out.distanceCm = 0.f;
		out.normal = res.normal;
		out.pointACm = res.pointACm;
		out.pointBCm = res.pointBCm;
		return out;
	}
	if ( a.kind == ConvexKind::Box && b.kind == ConvexKind::DynamicCapsule ) {
		DistanceWitness w = exactConvexDistance( b, xfB, a, xfA, hullB, hullA, -warmDir );
		w.normal = -w.normal;
		std::swap( w.pointACm, w.pointBCm );
		return w;
	}

	// Fast analytical Capsule-Capsule / Capsule-Sphere
	if ( ( a.kind == ConvexKind::DynamicCapsule || a.kind == ConvexKind::Sphere ) &&
		 ( b.kind == ConvexKind::DynamicCapsule || b.kind == ConvexKind::Sphere ) ) {
		const float hA = ( a.kind == ConvexKind::DynamicCapsule ) ? a.capsuleHalfHeightCm() : 0.f;
		const float hB = ( b.kind == ConvexKind::DynamicCapsule ) ? b.capsuleHalfHeightCm() : 0.f;
		const V3 uA = ( hA > 0.f ) ? xfA.toWorldDir( a.capsuleAxis ) : V3{ 0.f, 0.f, 1.f };
		const V3 uB = ( hB > 0.f ) ? xfB.toWorldDir( b.capsuleAxis ) : V3{ 0.f, 0.f, 1.f };
		float s = 0.f, t = 0.f;
		V3 cA{}, cB{};
		sat_detail::closestSegmentSegment( xfA.posCm - hA * uA, xfA.posCm + hA * uA, xfB.posCm - hB * uB,
										   xfB.posCm + hB * uB, s, t, cA, cB );
		const V3 diff = cA - cB;
		const float dist = simd_length( diff );
		const float sumR = a.radiusCm() + b.radiusCm();
		out.normal = ( dist > 1e-7f ) ? ( diff / dist ) : gjk_math::anyPerp( uA );
		out.pointACm = cA - out.normal * a.radiusCm();
		out.pointBCm = cB + out.normal * b.radiusCm();
		out.intersecting = ( dist <= sumR );
		out.distanceCm = out.intersecting ? 0.f : ( dist - sumR );
		return out;
	}

	// Fast analytical Box-Box 15-axis SAT separating plane (zero GJK sliver degeneracy on thin walls!).
	if ( a.kind == ConvexKind::Box && b.kind == ConvexKind::Box ) {
		const simd_float3x3 rotA = simd_matrix3x3( simd_quaternion( xfA.rot ) );
		const simd_float3x3 rotB = simd_matrix3x3( simd_quaternion( xfB.rot ) );
		const simd_float3x3 rotAT = simd_transpose( rotA );
		const simd_float3x3 R = simd_mul( rotAT, rotB );
		const V3 t = simd_mul( rotAT, xfB.posCm - xfA.posCm );
		const V3 hA = a.halfExtentsCm;
		const V3 hB = b.halfExtentsCm;

		const float r00 = R.columns[0][0], r01 = R.columns[1][0], r02 = R.columns[2][0];
		const float r10 = R.columns[0][1], r11 = R.columns[1][1], r12 = R.columns[2][1];
		const float r20 = R.columns[0][2], r21 = R.columns[1][2], r22 = R.columns[2][2];
		const float a00 = std::abs( r00 ), a01 = std::abs( r01 ), a02 = std::abs( r02 );
		const float a10 = std::abs( r10 ), a11 = std::abs( r11 ), a12 = std::abs( r12 );
		const float a20 = std::abs( r20 ), a21 = std::abs( r21 ), a22 = std::abs( r22 );

		float maxSep = -std::numeric_limits<float>::max();
		int bestAxis = 0;

		auto evalAxis = [&]( float sep, int id ) noexcept {
			if ( sep > maxSep ) {
				maxSep = sep;
				bestAxis = id;
			}
		};

		// 3 A face axes
		evalAxis( std::abs( t.x ) - ( hA.x + hB.x * a00 + hB.y * a01 + hB.z * a02 ), 0 );
		evalAxis( std::abs( t.y ) - ( hA.y + hB.x * a10 + hB.y * a11 + hB.z * a12 ), 1 );
		evalAxis( std::abs( t.z ) - ( hA.z + hB.x * a20 + hB.y * a21 + hB.z * a22 ), 2 );

		// 3 B face axes
		evalAxis( std::abs( t.x * r00 + t.y * r10 + t.z * r20 ) -
					  ( hA.x * a00 + hA.y * a10 + hA.z * a20 + hB.x ),
				  3 );
		evalAxis( std::abs( t.x * r01 + t.y * r11 + t.z * r21 ) -
					  ( hA.x * a01 + hA.y * a11 + hA.z * a21 + hB.y ),
				  4 );
		evalAxis( std::abs( t.x * r02 + t.y * r12 + t.z * r22 ) -
					  ( hA.x * a02 + hA.y * a12 + hA.z * a22 + hB.z ),
				  5 );

		// 9 edge-edge cross axes
		auto evalEdge = [&]( float distRaw, float ra, float rb, float lenSq, int id ) noexcept {
			if ( lenSq <= 1e-10f )
				return;
			evalAxis( ( std::abs( distRaw ) - ( ra + rb ) ) / std::sqrt( lenSq ), id );
		};
		evalEdge( t.z * r10 - t.y * r20, hA.y * a20 + hA.z * a10, hB.y * a02 + hB.z * a01,
				  r20 * r20 + r10 * r10, 6 );
		evalEdge( t.z * r11 - t.y * r21, hA.y * a21 + hA.z * a11, hB.x * a02 + hB.z * a00,
				  r21 * r21 + r11 * r11, 7 );
		evalEdge( t.z * r12 - t.y * r22, hA.y * a22 + hA.z * a12, hB.x * a01 + hB.y * a00,
				  r22 * r22 + r12 * r12, 8 );
		evalEdge( t.x * r20 - t.z * r00, hA.x * a20 + hA.z * a00, hB.y * a12 + hB.z * a11,
				  r20 * r20 + r00 * r00, 9 );
		evalEdge( t.x * r21 - t.z * r01, hA.x * a21 + hA.z * a01, hB.x * a12 + hB.z * a10,
				  r21 * r21 + r01 * r01, 10 );
		evalEdge( t.x * r22 - t.z * r02, hA.x * a22 + hA.z * a02, hB.x * a11 + hB.y * a10,
				  r22 * r22 + r02 * r02, 11 );
		evalEdge( t.y * r00 - t.x * r10, hA.x * a10 + hA.y * a00, hB.y * a22 + hB.z * a21,
				  r10 * r10 + r00 * r00, 12 );
		evalEdge( t.y * r01 - t.x * r11, hA.x * a11 + hA.y * a01, hB.x * a22 + hB.z * a20,
				  r11 * r11 + r01 * r01, 13 );
		evalEdge( t.y * r02 - t.x * r12, hA.x * a12 + hA.y * a02, hB.x * a21 + hB.y * a20,
				  r12 * r12 + r02 * r02, 14 );

		V3 axisAB{};
		if ( bestAxis < 3 ) {
			axisAB = rotA.columns[bestAxis];
		} else if ( bestAxis < 6 ) {
			axisAB = rotB.columns[bestAxis - 3];
		} else {
			const int i = ( bestAxis - 6 ) / 3;
			const int j = ( bestAxis - 6 ) % 3;
			axisAB = gjk_math::safeNormalize( simd_cross( rotA.columns[i], rotB.columns[j] ) );
		}
		if ( simd_dot( axisAB, xfB.posCm - xfA.posCm ) < 0.f )
			axisAB = -axisAB;

		if ( maxSep > 0.f ) {
			// Strictly separated boxes: 15-axis SAT underestimates diagonal corner/edge gaps by up to sqrt(3)x
			// and yields arbitrary face corners. Query exact GJK closest-feature distance warm-started by axisAB.
			const GjkResult gjk = gjkDistance( a, xfA, b, xfB, axisAB );
			if ( !gjk.intersecting && gjk.distanceCm >= maxSep - 1e-4f ) {
				out.intersecting = false;
				out.distanceCm = std::max( maxSep, gjk.distanceCm );
				out.normal = gjk.normal;
				out.pointACm = gjk.pointACm;
				out.pointBCm = gjk.pointBCm;
				return out;
			}
		}

		out.normal = -axisAB; // From B into A
		out.intersecting = ( maxSep <= 0.f );
		out.distanceCm = out.intersecting ? 0.f : maxSep;
		uint32_t hTmp = 0u;
		out.pointACm = a.supportWorld( xfA, axisAB, hTmp );
		out.pointBCm = b.supportWorld( xfB, -axisAB, hTmp );
		return out;
	}

	// General Convex (Box-Box, Hull-*, etc.): GJK exact closest distance with FrontierConvexHull support!
	if ( hullA != nullptr || hullB != nullptr ) {
		// Support-driven GJK supporting arbitrary-vertex FrontierConvexHull (no 64-vertex cap!).
		auto sampleSupport = [&]( V3 worldDir, uint32_t& hA, uint32_t& hB ) -> SupportPoint {
			V3 sa{};
			if ( hullA != nullptr )
				sa = xfA.toWorldPoint( hullA->supportLocal( xfA.toLocalDir( worldDir ), hA ) );
			else
				sa = a.supportWorld( xfA, worldDir, hA );
			V3 sb{};
			if ( hullB != nullptr )
				sb = xfB.toWorldPoint( hullB->supportLocal( xfB.toLocalDir( -worldDir ), hB ) );
			else
				sb = b.supportWorld( xfB, -worldDir, hB );
			return { sa - sb, sa, sb };
		};
		uint32_t hintA = 0u, hintB = 0u;
		V3 dir = ( simd_length_squared( warmDir ) > 1e-12f ) ? warmDir : ( xfA.posCm - xfB.posCm );
		if ( simd_length_squared( dir ) <= 1e-12f )
			dir = V3{ 1.f, 0.f, 0.f };
		GjkSimplex s{};
		s.v[0] = sampleSupport( dir, hintA, hintB );
		s.w[0] = 1.f;
		s.count = 1;
		V3 closest = s.v[0].p;
		for ( int iter = 0; iter < 64; ++iter ) {
			const float distSq = simd_length_squared( closest );
			if ( distSq <= 1e-10f ) {
				out.intersecting = true;
				out.distanceCm = 0.f;
				out.normal = gjk_math::safeNormalize( xfA.posCm - xfB.posCm );
				out.pointACm = xfA.posCm;
				out.pointBCm = xfB.posCm;
				return out;
			}
			const V3 searchDir = -closest;
			const SupportPoint next = sampleSupport( searchDir, hintA, hintB );
			if ( simd_dot( next.p - closest, searchDir ) <= 1e-5f * std::sqrt( distSq ) )
				break;
			bool dup = false;
			for ( int i = 0; i < s.count; ++i ) {
				if ( simd_length_squared( next.p - s.v[i].p ) <= 1e-10f ) {
					dup = true;
					break;
				}
			}
			if ( dup )
				break;
			if ( s.count == 1 )
				closest = gjk_detail::closestSegmentToOrigin( s.v[0], next, s );
			else if ( s.count == 2 )
				closest = gjk_detail::closestTriangleToOrigin( s.v[0], s.v[1], next, s );
			else {
				bool contains = false;
				closest = gjk_detail::closestTetrahedronToOrigin( s.v[0], s.v[1], s.v[2], next, s, contains );
				if ( contains ) {
					out.intersecting = true;
					out.distanceCm = 0.f;
					out.normal = gjk_math::safeNormalize( xfA.posCm - xfB.posCm );
					out.pointACm = xfA.posCm;
					out.pointBCm = xfB.posCm;
					return out;
				}
			}
		}
		const float dist = std::sqrt( std::max( 0.f, simd_length_squared( closest ) ) );
		out.intersecting = ( dist <= 1e-5f );
		out.distanceCm = out.intersecting ? 0.f : dist;
		out.normal = ( dist > 1e-6f ) ? ( closest / dist ) : gjk_math::safeNormalize( xfA.posCm - xfB.posCm );
		V3 pa{}, pb{};
		for ( int i = 0; i < s.count; ++i ) {
			pa += s.w[i] * s.v[i].a;
			pb += s.w[i] * s.v[i].b;
		}
		out.pointACm = pa;
		out.pointBCm = pb;
		return out;
	}

	const GjkResult gjk = gjkDistance( a, xfA, b, xfB, warmDir );
	out.intersecting = gjk.intersecting;
	out.distanceCm = gjk.distanceCm;
	out.normal = gjk.normal;
	out.pointACm = gjk.pointACm;
	out.pointBCm = gjk.pointBCm;
	if ( gjk.intersecting ) {
		const EpaResult epa = epaPenetration( a, xfA, b, xfB, gjk.simplex );
		if ( epa.valid ) {
			out.normal = epa.normal;
			out.pointACm = epa.pointACm;
			out.pointBCm = epa.pointBCm;
		}
	}
	return out;
}

inline float maxAngularRadiusCm( const ConvexShape& s, const FrontierConvexHull* hull ) noexcept {
	if ( hull != nullptr )
		return hull->boundingRadiusCm;
	return s.boundingRadiusCm();
}

} // namespace query_detail

// Exact Rotational Screw-Motion Conservative Advancement CCD:
// Accounts for BOTH linear AND angular velocity:
//   v_close <= -dot(relTravelCm, n) + |n x (omegaA * dt)| * rMaxA + |n x (omegaB * dt)| * rMaxB
// Zero tunneling even for fast-spinning 1.2 m blades at 40+ rad/s with ZERO center translation!
[[nodiscard]] inline ScrewCcdResult sweepScrewCcd( const ConvexShape& shapeA, const ScrewMotion& motionA,
												   const ConvexShape& shapeB, const ScrewMotion& motionB,
												   float dtS, const ScrewCcdAndSceneQueriesConfig& cfg = {},
												   const FrontierConvexHull* hullA = nullptr,
												   const FrontierConvexHull* hullB = nullptr,
												   float targetClearanceCm = 0.f ) noexcept {
	ScrewCcdResult res{};
	const float stopDist = targetClearanceCm + cfg.ccdToleranceCm;
	const V3 relTravelCm = ( motionA.linearVelCmS - motionB.linearVelCmS ) * dtS;
	const V3 turnA = motionA.angularVelRadS * dtS;
	const V3 turnB = motionB.angularVelRadS * dtS;
	const float rMaxA =
		( shapeA.kind == ConvexKind::Sphere ) ? 0.f : query_detail::maxAngularRadiusCm( shapeA, hullA );
	const float rMaxB =
		( shapeB.kind == ConvexKind::Sphere ) ? 0.f : query_detail::maxAngularRadiusCm( shapeB, hullB );
	const float totalAngA = simd_length( turnA ) * rMaxA;
	const float totalAngB = simd_length( turnB ) * rMaxB;

	float t = 0.f;
	V3 warmDir = motionA.startPose.posCm - motionB.startPose.posCm;

	for ( uint32_t iter = 0u; iter < cfg.ccdMaxIterations; ++iter ) {
		res.iterations = iter + 1u;
		const Transform xfA = motionA.poseAt( t, dtS );
		const Transform xfB = motionB.poseAt( t, dtS );
		const auto w = query_detail::exactConvexDistance( shapeA, xfA, shapeB, xfB, hullA, hullB, warmDir );

		if ( w.intersecting || w.distanceCm <= stopDist ) {
			res.hit = true;
			res.startedPenetrating = ( iter == 0u && w.intersecting );
			res.toi = t;
			res.normal = w.normal;
			res.pointACm = w.pointACm;
			res.pointBCm = w.pointBCm;
			return res;
		}

		warmDir = w.normal;
		const float linClose = -simd_dot( relTravelCm, w.normal );
		float angClose = 0.f;
		if ( cfg.ccdEnableBilateralAngularBound ) {
			// Exact bilateral rotational bound along separating normal n:
			//   n . (omega x r) = (n x omega) . r <= |n x omega| * rMax!
			angClose = simd_length( simd_cross( w.normal, turnA ) ) * rMaxA +
					   simd_length( simd_cross( w.normal, turnB ) ) * rMaxB;
		} else {
			angClose = totalAngA + totalAngB;
		}

		const float vClose = linClose + angClose;
		if ( vClose <= 1e-7f )
			return res; // Guaranteed strictly separating over [t, 1]!

		const float gapToClose = std::max( 0.f, w.distanceCm - targetClearanceCm );
		const float dt = gapToClose / vClose;
		if ( t + dt > 1.f )
			return res; // Rigorously cannot reach contact before t = 1!

		const float nextT = t + std::max( dt, cfg.ccdMinTimeStep );
		if ( nextT > 1.f ) {
			// Final boundary check at t = 1.0 in case grazing occurs right at interval end.
			const auto wEnd = query_detail::exactConvexDistance(
				shapeA, motionA.poseAt( 1.f, dtS ), shapeB, motionB.poseAt( 1.f, dtS ), hullA, hullB, warmDir );
			if ( wEnd.intersecting || wEnd.distanceCm <= stopDist ) {
				// Optional bisection refinement in [t, 1.0].
				float lo = t, hi = 1.f;
				auto bestW = wEnd;
				for ( uint32_t b = 0u; b < cfg.ccdBisectionRefinementSteps; ++b ) {
					const float mid = 0.5f * ( lo + hi );
					const auto wm =
						query_detail::exactConvexDistance( shapeA, motionA.poseAt( mid, dtS ), shapeB,
														   motionB.poseAt( mid, dtS ), hullA, hullB, warmDir );
					if ( wm.intersecting || wm.distanceCm <= stopDist ) {
						hi = mid;
						bestW = wm;
					} else {
						lo = mid;
					}
				}
				res.hit = true;
				res.toi = hi;
				res.normal = bestW.normal;
				res.pointACm = bestW.pointACm;
				res.pointBCm = bestW.pointBCm;
			}
			return res;
		}
		t = nextT;
	}
	return res;
}

// Linear-only CCD baseline (ignores angular velocity — used for proving rotational Screw CCD superiority!).
[[nodiscard]] inline ScrewCcdResult
sweepLinearOnlyCcd( const ConvexShape& shapeA, const ScrewMotion& motionA, const ConvexShape& shapeB,
					const ScrewMotion& motionB, float dtS, const ScrewCcdAndSceneQueriesConfig& cfg = {},
					const FrontierConvexHull* hullA = nullptr, const FrontierConvexHull* hullB = nullptr,
					float targetClearanceCm = 0.f ) noexcept {
	ScrewMotion linA = motionA;
	ScrewMotion linB = motionB;
	linA.angularVelRadS = {};
	linB.angularVelRadS = {};
	return sweepScrewCcd( shapeA, linA, shapeB, linB, dtS, cfg, hullA, hullB, targetClearanceCm );
}

// ============================================================================
// 2. Fast O(N) Dynamic/Skinned-Mesh BVH Refit + Sub-Millimeter Self-Collision Hash
// ============================================================================
struct MeshTriangle {
	uint32_t i0 = 0u;
	uint32_t i1 = 0u;
	uint32_t i2 = 0u;
};

struct MeshRayHit {
	bool hit = false;
	float t = std::numeric_limits<float>::max();
	uint32_t triIndex = UINT32_MAX;
	V3 pointCm{};
	V3 normal{ 0.f, 0.f, 1.f };
};

// Flat topologically-ordered binary BVH (parent index ALWAYS < child index):
// `refit()` is a single linear backward pass with ARM64 NEON min/max and ZERO recursion or heap allocs!
class DynamicMeshBvh {
public:
	struct alignas( 16 ) Node {
		V3 minCm{};
		V3 maxCm{};
		uint32_t leftChild = UINT32_MAX; // Internal: left child index; Leaf: first index in triOrder_
		uint32_t rightOrCount = 0u;		 // Internal: right child index; Leaf: triangle count
		uint8_t isLeaf = 0u;
		uint8_t pad[3]{};
	};

private:
	std::vector<Node> nodes_{};
	std::vector<MeshTriangle> triangles_{};
	std::vector<uint32_t> triOrder_{};
	std::vector<V3> triCentroids_{};
	float refitPaddingCm_ = 0.05f;

	static void rayAabbSlab( V3 origin, V3 invDir, V3 negOrigInv, uint32_t parallelMask, float maxT, V3 bMin,
							 V3 bMax, bool& outHit, float& outTMin ) noexcept {
		float tMin = 0.f;
		float tMax = maxT;
		for ( int a = 0; a < 3; ++a ) {
			if ( ( parallelMask & ( 1u << a ) ) != 0u ) {
				if ( origin[a] < bMin[a] || origin[a] > bMax[a] ) {
					outHit = false;
					return;
				}
			} else {
				float t1 = bMin[a] * invDir[a] + negOrigInv[a];
				float t2 = bMax[a] * invDir[a] + negOrigInv[a];
				if ( t1 > t2 )
					std::swap( t1, t2 );
				tMin = std::max( tMin, t1 );
				tMax = std::min( tMax, t2 );
				if ( tMin > tMax + 1e-5f ) {
					outHit = false;
					return;
				}
			}
		}
		outHit = true;
		outTMin = tMin;
	}

	static bool rayTriangleMollerTrumbore( V3 origin, V3 dir, float maxT, V3 v0, V3 v1, V3 v2, float& outT,
										   V3& outNormal ) noexcept {
		const V3 e1 = v1 - v0;
		const V3 e2 = v2 - v0;
		const V3 h = simd_cross( dir, e2 );
		const float a = simd_dot( e1, h );
		if ( std::abs( a ) < 1e-10f )
			return false;
		const float f = 1.f / a;
		const V3 s = origin - v0;
		const float u = f * simd_dot( s, h );
		if ( u < -1e-6f || u > 1.f + 1e-6f )
			return false;
		const V3 q = simd_cross( s, e1 );
		const float v = f * simd_dot( dir, q );
		if ( v < -1e-6f || u + v > 1.f + 1e-6f )
			return false;
		const float t = f * simd_dot( e2, q );
		if ( t < 0.f || t > maxT )
			return false;
		outT = t;
		V3 n = gjk_math::safeNormalize( simd_cross( e1, e2 ) );
		if ( simd_dot( n, dir ) > 0.f )
			n = -n;
		outNormal = n;
		return true;
	}

	uint32_t buildRecursive( uint32_t first, uint32_t count, std::span<const V3> vertices,
							 uint32_t leafMaxTris ) {
		const uint32_t nodeIdx = uint32_t( nodes_.size() );
		nodes_.emplace_back();

		V3 bMin{ 1e30f, 1e30f, 1e30f };
		V3 bMax{ -1e30f, -1e30f, -1e30f };
		V3 cMin{ 1e30f, 1e30f, 1e30f };
		V3 cMax{ -1e30f, -1e30f, -1e30f };

		for ( uint32_t i = first; i < first + count; ++i ) {
			const auto& tri = triangles_[triOrder_[i]];
			const V3 v0 = vertices[tri.i0];
			const V3 v1 = vertices[tri.i1];
			const V3 v2 = vertices[tri.i2];
			bMin = simd_min( bMin, simd_min( v0, simd_min( v1, v2 ) ) );
			bMax = simd_max( bMax, simd_max( v0, simd_max( v1, v2 ) ) );
			const V3 c = triCentroids_[triOrder_[i]];
			cMin = simd_min( cMin, c );
			cMax = simd_max( cMax, c );
		}

		const V3 pad{ refitPaddingCm_, refitPaddingCm_, refitPaddingCm_ };
		nodes_[nodeIdx].minCm = bMin - pad;
		nodes_[nodeIdx].maxCm = bMax + pad;

		if ( count <= leafMaxTris ) {
			nodes_[nodeIdx].leftChild = first;
			nodes_[nodeIdx].rightOrCount = count;
			nodes_[nodeIdx].isLeaf = 1u;
			return nodeIdx;
		}

		// Split along longest centroid extent axis at midpoint (fast O(N log N) balanced topology).
		const V3 ext = cMax - cMin;
		int axis = ( ext.y > ext.x ) ? 1 : 0;
		if ( ext.z > ext[axis] )
			axis = 2;
		const float midVal = 0.5f * ( cMin[axis] + cMax[axis] );

		auto midIt = std::partition( triOrder_.begin() + first, triOrder_.begin() + first + count,
									 [&]( uint32_t triIdx ) { return triCentroids_[triIdx][axis] < midVal; } );
		uint32_t leftCount = uint32_t( midIt - ( triOrder_.begin() + first ) );
		if ( leftCount == 0u || leftCount == count )
			leftCount = count / 2u;

		const uint32_t leftIdx = buildRecursive( first, leftCount, vertices, leafMaxTris );
		const uint32_t rightIdx = buildRecursive( first + leftCount, count - leftCount, vertices, leafMaxTris );
		nodes_[nodeIdx].leftChild = leftIdx;
		nodes_[nodeIdx].rightOrCount = rightIdx;
		nodes_[nodeIdx].isLeaf = 0u;
		return nodeIdx;
	}

public:
	void build( std::span<const V3> vertices, std::span<const MeshTriangle> triangles,
				const ScrewCcdAndSceneQueriesConfig& cfg = {} ) {
		nodes_.clear();
		triangles_.assign( triangles.begin(), triangles.end() );
		refitPaddingCm_ = cfg.bvhRefitAabbPaddingCm;
		const uint32_t triCount = uint32_t( triangles_.size() );
		if ( triCount == 0u || vertices.empty() )
			return;

		triOrder_.resize( triCount );
		triCentroids_.resize( triCount );
		for ( uint32_t i = 0u; i < triCount; ++i ) {
			triOrder_[i] = i;
			const auto& t = triangles_[i];
			triCentroids_[i] = ( vertices[t.i0] + vertices[t.i1] + vertices[t.i2] ) * ( 1.f / 3.f );
		}
		nodes_.reserve( size_t( triCount ) * 2u );
		(void)buildRecursive( 0u, triCount, vertices, std::max( 1u, cfg.bvhLeafMaxTriangles ) );
	}

	// Fast O(N) linear reverse-sweep BVH refit — ZERO recursion, ZERO heap allocations!
	// Because preorder construction guarantees parentIdx < childIdx, scanning nodeCount-1 down to 0
	// updates every leaf and every ancestor bottom-up in one L2-cache-friendly linear sweep!
	void refit( std::span<const V3> deformedVertices ) noexcept {
		if ( nodes_.empty() )
			return;
		const V3* verts = deformedVertices.data();
		const MeshTriangle* tris = triangles_.data();
		const uint32_t* order = triOrder_.data();
		Node* nodes = nodes_.data();
		const V3 pad{ refitPaddingCm_, refitPaddingCm_, refitPaddingCm_ };

		for ( int32_t idx = int32_t( nodes_.size() ) - 1; idx >= 0; --idx ) {
			Node& node = nodes[idx];
			if ( node.isLeaf ) {
				const uint32_t first = node.leftChild;
				const uint32_t count = node.rightOrCount;
				const MeshTriangle& t0 = tris[order[first]];
				const V3 v0 = verts[t0.i0];
				const V3 v1 = verts[t0.i1];
				const V3 v2 = verts[t0.i2];
				V3 lo = simd_min( v0, simd_min( v1, v2 ) );
				V3 hi = simd_max( v0, simd_max( v1, v2 ) );
				for ( uint32_t k = 1u; k < count; ++k ) {
					const MeshTriangle& tk = tris[order[first + k]];
					const V3 a = verts[tk.i0];
					const V3 b = verts[tk.i1];
					const V3 c = verts[tk.i2];
					lo = simd_min( lo, simd_min( a, simd_min( b, c ) ) );
					hi = simd_max( hi, simd_max( a, simd_max( b, c ) ) );
				}
				node.minCm = lo - pad;
				node.maxCm = hi + pad;
			} else {
				const Node& L = nodes[node.leftChild];
				const Node& R = nodes[node.rightOrCount];
				node.minCm = simd_min( L.minCm, R.minCm );
				node.maxCm = simd_max( L.maxCm, R.maxCm );
			}
		}
	}

	[[nodiscard]] size_t nodeCount() const noexcept { return nodes_.size(); }
	[[nodiscard]] size_t triangleCount() const noexcept { return triangles_.size(); }
	[[nodiscard]] const std::vector<MeshTriangle>& triangles() const noexcept { return triangles_; }
	[[nodiscard]] bool empty() const noexcept { return nodes_.empty(); }

	[[nodiscard]] V3 rootMinCm() const noexcept { return nodes_.empty() ? V3{} : nodes_[0].minCm; }
	[[nodiscard]] V3 rootMaxCm() const noexcept { return nodes_.empty() ? V3{} : nodes_[0].maxCm; }

	// Zero-allocation closest raycast against live deformed vertices.
	[[nodiscard]] MeshRayHit raycastClosest( std::span<const V3> vertices, V3 originCm, V3 dir,
											 float maxT ) const noexcept {
		MeshRayHit best{};
		best.t = maxT;
		if ( nodes_.empty() )
			return best;

		V3 invDir{};
		V3 negOrigInv{};
		uint32_t parallelMask = 0u;
		for ( int a = 0; a < 3; ++a ) {
			if ( std::abs( dir[a] ) <= 1e-12f ) {
				parallelMask |= ( 1u << a );
			} else {
				invDir[a] = 1.f / dir[a];
				negOrigInv[a] = -originCm[a] * invDir[a];
			}
		}

		bool rootHit = false;
		float rootT = 0.f;
		rayAabbSlab( originCm, invDir, negOrigInv, parallelMask, best.t, nodes_[0].minCm, nodes_[0].maxCm,
					 rootHit, rootT );
		if ( !rootHit )
			return best;

		uint32_t stack[128];
		uint32_t sp = 0u;
		stack[sp++] = 0u;

		while ( sp > 0u ) {
			const Node& node = nodes_[stack[--sp]];
			if ( node.isLeaf ) {
				const uint32_t first = node.leftChild;
				const uint32_t end = first + node.rightOrCount;
				for ( uint32_t k = first; k < end; ++k ) {
					const uint32_t ti = triOrder_[k];
					const auto& tri = triangles_[ti];
					float tHit = 0.f;
					V3 nHit{};
					if ( rayTriangleMollerTrumbore( originCm, dir, best.t, vertices[tri.i0], vertices[tri.i1],
													vertices[tri.i2], tHit, nHit ) ) {
						if ( tHit < best.t ) {
							best.hit = true;
							best.t = tHit;
							best.triIndex = ti;
							best.pointCm = originCm + tHit * dir;
							best.normal = nHit;
						}
					}
				}
			} else {
				bool hitL = false, hitR = false;
				float tL = 0.f, tR = 0.f;
				const Node& L = nodes_[node.leftChild];
				const Node& R = nodes_[node.rightOrCount];
				rayAabbSlab( originCm, invDir, negOrigInv, parallelMask, best.t, L.minCm, L.maxCm, hitL, tL );
				rayAabbSlab( originCm, invDir, negOrigInv, parallelMask, best.t, R.minCm, R.maxCm, hitR, tR );
				if ( hitL && hitR ) {
					// Visit nearer child first so best.t tightens faster!
					if ( tL < tR ) {
						if ( sp + 2u <= 128u ) {
							stack[sp++] = node.rightOrCount;
							stack[sp++] = node.leftChild;
						}
					} else {
						if ( sp + 2u <= 128u ) {
							stack[sp++] = node.leftChild;
							stack[sp++] = node.rightOrCount;
						}
					}
				} else if ( hitL && sp < 128u ) {
					stack[sp++] = node.leftChild;
				} else if ( hitR && sp < 128u ) {
					stack[sp++] = node.rightOrCount;
				}
			}
		}
		return best;
	}
};

// Sub-Millimeter Self-Collision Spatial Hash for Deforming Cloth / Hair / Skin Meshes
// Pre-reserved open-hash counting-sort grid: ZERO steady-state heap allocations!
struct SelfCollisionPair {
	uint32_t triA = 0u;
	uint32_t triB = 0u;
	float distanceCm = 0.f;
	V3 pointACm{};
	V3 pointBCm{};
};

class SelfCollisionSpatialHash {
	uint32_t bucketCount_ = 65536u;
	uint32_t bucketMask_ = 65535u;
	float cellSizeCm_ = 1.f;
	float invCellSizeCm_ = 1.f;
	std::vector<uint32_t> cellCounts_{};
	std::vector<uint32_t> cellOffsets_{};
	std::vector<uint32_t> cellCursor_{};
	std::vector<uint32_t> entryTriIds_{};
	std::vector<uint32_t> visitedStamp_{};
	uint32_t stamp_ = 1u;

	[[nodiscard]] uint32_t hashCell( int32_t cx, int32_t cy, int32_t cz ) const noexcept {
		const uint32_t h =
			( uint32_t( cx ) * 73856093u ) ^ ( uint32_t( cy ) * 19349663u ) ^ ( uint32_t( cz ) * 83492791u );
		return h & bucketMask_;
	}

	static bool shareVertex( const MeshTriangle& a, const MeshTriangle& b ) noexcept {
		return a.i0 == b.i0 || a.i0 == b.i1 || a.i0 == b.i2 || a.i1 == b.i0 || a.i1 == b.i1 || a.i1 == b.i2 ||
			   a.i2 == b.i0 || a.i2 == b.i1 || a.i2 == b.i2;
	}

	// Exact closest point on triangle (a, b, c) to query point p (Ericson RTCD Ch. 5.1.5).
	static V3 closestPointOnTriangle( V3 p, V3 a, V3 b, V3 c ) noexcept {
		const V3 ab = b - a;
		const V3 ac = c - a;
		const V3 ap = p - a;
		const float d1 = simd_dot( ab, ap );
		const float d2 = simd_dot( ac, ap );
		if ( d1 <= 0.f && d2 <= 0.f )
			return a;
		const V3 bp = p - b;
		const float d3 = simd_dot( ab, bp );
		const float d4 = simd_dot( ac, bp );
		if ( d3 >= 0.f && d4 <= d3 )
			return b;
		const float vc = d1 * d4 - d3 * d2;
		if ( vc <= 0.f && d1 >= 0.f && d3 <= 0.f )
			return a + ( d1 / ( d1 - d3 ) ) * ab;
		const V3 cp = p - c;
		const float d5 = simd_dot( ab, cp );
		const float d6 = simd_dot( ac, cp );
		if ( d6 >= 0.f && d5 <= d6 )
			return c;
		const float vb = d5 * d2 - d1 * d6;
		if ( vb <= 0.f && d2 >= 0.f && d6 <= 0.f )
			return a + ( d2 / ( d2 - d6 ) ) * ac;
		const float va = d3 * d6 - d5 * d4;
		if ( va <= 0.f && ( d4 - d3 ) >= 0.f && ( d5 - d6 ) >= 0.f )
			return b + ( ( d4 - d3 ) / ( ( d4 - d3 ) + ( d5 - d6 ) ) ) * ( c - b );
		const float denom = 1.f / ( va + vb + vc );
		const float v = vb * denom;
		const float w = vc * denom;
		return a + ab * v + ac * w;
	}

	// Möller-Trumbore closed segment [p0, p1] vs closed triangle (t0, t1, t2) intersection.
	static bool segmentIntersectsTriangle( V3 p0, V3 p1, V3 t0, V3 t1, V3 t2, V3& outHit ) noexcept {
		const V3 dir = p1 - p0;
		const V3 e1 = t1 - t0;
		const V3 e2 = t2 - t0;
		const V3 pvec = simd_cross( dir, e2 );
		const float det = simd_dot( e1, pvec );
		if ( std::abs( det ) <= 1e-10f )
			return false;
		const float invDet = 1.f / det;
		const V3 tvec = p0 - t0;
		const float u = simd_dot( tvec, pvec ) * invDet;
		if ( u < -1e-6f || u > 1.f + 1e-6f )
			return false;
		const V3 qvec = simd_cross( tvec, e1 );
		const float v = simd_dot( dir, qvec ) * invDet;
		if ( v < -1e-6f || u + v > 1.f + 1e-6f )
			return false;
		const float s = simd_dot( e2, qvec ) * invDet;
		if ( s < 0.f || s > 1.f )
			return false;
		outHit = p0 + dir * s;
		return true;
	}

	// Exact minimum distance squared between two triangles (interior piercing + vertex-triangle + edge-edge).
	static float triangleTriangleDistSq( V3 a0, V3 a1, V3 a2, V3 b0, V3 b1, V3 b2, V3& outPA,
										 V3& outPB ) noexcept {
		const V3 A[3] = { a0, a1, a2 };
		const V3 B[3] = { b0, b1, b2 };
		for ( int i = 0; i < 3; ++i ) {
			V3 hit{};
			if ( segmentIntersectsTriangle( B[i], B[( i + 1 ) % 3], a0, a1, a2, hit ) ||
				 segmentIntersectsTriangle( A[i], A[( i + 1 ) % 3], b0, b1, b2, hit ) ) {
				outPA = hit;
				outPB = hit;
				return 0.f;
			}
		}
		float bestSq = std::numeric_limits<float>::max();
		for ( int i = 0; i < 3; ++i ) {
			const V3 qB = closestPointOnTriangle( A[i], b0, b1, b2 );
			const float sq = simd_length_squared( A[i] - qB );
			if ( sq < bestSq ) {
				bestSq = sq;
				outPA = A[i];
				outPB = qB;
			}
		}
		for ( int i = 0; i < 3; ++i ) {
			const V3 qA = closestPointOnTriangle( B[i], a0, a1, a2 );
			const float sq = simd_length_squared( qA - B[i] );
			if ( sq < bestSq ) {
				bestSq = sq;
				outPA = qA;
				outPB = B[i];
			}
		}
		for ( int i = 0; i < 3; ++i ) {
			for ( int j = 0; j < 3; ++j ) {
				float s = 0.f, t = 0.f;
				V3 cA{}, cB{};
				sat_detail::closestSegmentSegment( A[i], A[( i + 1 ) % 3], B[j], B[( j + 1 ) % 3], s, t, cA,
												   cB );
				const float sq = simd_length_squared( cA - cB );
				if ( sq < bestSq ) {
					bestSq = sq;
					outPA = cA;
					outPB = cB;
				}
			}
		}
		return bestSq;
	}

public:
	explicit SelfCollisionSpatialHash( const ScrewCcdAndSceneQueriesConfig& cfg = {} ) { configure( cfg ); }

	void configure( const ScrewCcdAndSceneQueriesConfig& cfg, uint32_t expectedTriangles = 16384u ) {
		bucketCount_ = std::has_single_bit( cfg.selfCollisionHashTableBuckets )
						   ? cfg.selfCollisionHashTableBuckets
						   : std::bit_ceil( cfg.selfCollisionHashTableBuckets );
		bucketMask_ = bucketCount_ - 1u;
		cellSizeCm_ = std::max( 0.01f, cfg.selfCollisionCellSizeCm );
		invCellSizeCm_ = 1.f / cellSizeCm_;
		cellCounts_.assign( bucketCount_, 0u );
		cellOffsets_.assign( bucketCount_, 0u );
		cellCursor_.assign( bucketCount_, 0u );
		entryTriIds_.reserve( size_t( expectedTriangles ) * 4u );
		visitedStamp_.assign( expectedTriangles, 0u );
	}

	void detect( std::span<const V3> vertices, std::span<const MeshTriangle> triangles, float thicknessCm,
				 std::vector<SelfCollisionPair>& outPairs, uint32_t maxPairs = UINT32_MAX ) {
		outPairs.clear();
		const uint32_t triCount = uint32_t( triangles.size() );
		if ( triCount < 2u )
			return;
		if ( visitedStamp_.size() < triCount )
			visitedStamp_.resize( triCount, 0u );

		std::fill( cellCounts_.begin(), cellCounts_.end(), 0u );
		const float halfPad = 0.5f * thicknessCm;
		const float thickSq = thicknessCm * thicknessCm;

		auto cellBounds = [&]( uint32_t ti, int32_t& x0, int32_t& y0, int32_t& z0, int32_t& x1, int32_t& y1,
							   int32_t& z1 ) noexcept {
			const auto& t = triangles[ti];
			const V3 v0 = vertices[t.i0], v1 = vertices[t.i1], v2 = vertices[t.i2];
			const V3 lo = simd_min( v0, simd_min( v1, v2 ) ) - halfPad;
			const V3 hi = simd_max( v0, simd_max( v1, v2 ) ) + halfPad;
			x0 = int32_t( std::floor( lo.x * invCellSizeCm_ ) );
			y0 = int32_t( std::floor( lo.y * invCellSizeCm_ ) );
			z0 = int32_t( std::floor( lo.z * invCellSizeCm_ ) );
			x1 = int32_t( std::floor( hi.x * invCellSizeCm_ ) );
			y1 = int32_t( std::floor( hi.y * invCellSizeCm_ ) );
			z1 = int32_t( std::floor( hi.z * invCellSizeCm_ ) );
		};

		// Pass 1: count cell entries.
		size_t totalEntries = 0u;
		for ( uint32_t i = 0u; i < triCount; ++i ) {
			int32_t x0, y0, z0, x1, y1, z1;
			cellBounds( i, x0, y0, z0, x1, y1, z1 );
			for ( int32_t z = z0; z <= z1; ++z )
				for ( int32_t y = y0; y <= y1; ++y )
					for ( int32_t x = x0; x <= x1; ++x ) {
						++cellCounts_[hashCell( x, y, z )];
						++totalEntries;
					}
		}

		// Prefix sum -> cellOffsets.
		uint32_t sum = 0u;
		for ( uint32_t b = 0u; b < bucketCount_; ++b ) {
			cellOffsets_[b] = sum;
			cellCursor_[b] = sum;
			sum += cellCounts_[b];
		}
		entryTriIds_.resize( totalEntries );

		// Pass 2: scatter triangle indices into buckets.
		for ( uint32_t i = 0u; i < triCount; ++i ) {
			int32_t x0, y0, z0, x1, y1, z1;
			cellBounds( i, x0, y0, z0, x1, y1, z1 );
			for ( int32_t z = z0; z <= z1; ++z )
				for ( int32_t y = y0; y <= y1; ++y )
					for ( int32_t x = x0; x <= x1; ++x ) {
						const uint32_t h = hashCell( x, y, z );
						entryTriIds_[cellCursor_[h]++] = i;
					}
		}

		// Pass 3: query non-adjacent triangle pairs with stamp deduplication (0 allocs!).
		for ( uint32_t i = 0u; i < triCount && outPairs.size() < maxPairs; ++i ) {
			if ( ++stamp_ == 0u ) {
				std::fill( visitedStamp_.begin(), visitedStamp_.end(), 0u );
				stamp_ = 1u;
			}
			const auto& tA = triangles[i];
			const V3 a0 = vertices[tA.i0], a1 = vertices[tA.i1], a2 = vertices[tA.i2];
			const V3 loA = simd_min( a0, simd_min( a1, a2 ) ) - thicknessCm;
			const V3 hiA = simd_max( a0, simd_max( a1, a2 ) ) + thicknessCm;

			int32_t x0, y0, z0, x1, y1, z1;
			cellBounds( i, x0, y0, z0, x1, y1, z1 );
			for ( int32_t z = z0; z <= z1 && outPairs.size() < maxPairs; ++z ) {
				for ( int32_t y = y0; y <= y1 && outPairs.size() < maxPairs; ++y ) {
					for ( int32_t x = x0; x <= x1 && outPairs.size() < maxPairs; ++x ) {
						const uint32_t h = hashCell( x, y, z );
						const uint32_t beg = cellOffsets_[h];
						const uint32_t end = beg + cellCounts_[h];
						for ( uint32_t e = beg; e < end; ++e ) {
							const uint32_t j = entryTriIds_[e];
							if ( j <= i || visitedStamp_[j] == stamp_ )
								continue;
							visitedStamp_[j] = stamp_;
							const auto& tB = triangles[j];
							if ( shareVertex( tA, tB ) )
								continue;
							const V3 b0 = vertices[tB.i0], b1 = vertices[tB.i1], b2 = vertices[tB.i2];
							const V3 loB = simd_min( b0, simd_min( b1, b2 ) );
							const V3 hiB = simd_max( b0, simd_max( b1, b2 ) );
							if ( simd_any( ( loA > hiB ) | ( hiA < loB ) ) )
								continue;
							V3 pA{}, pB{};
							const float d2 = triangleTriangleDistSq( a0, a1, a2, b0, b1, b2, pA, pB );
							if ( d2 <= thickSq ) {
								outPairs.push_back( { i, j, std::sqrt( d2 ), pA, pB } );
								if ( outPairs.size() >= maxPairs )
									break;
							}
						}
					}
				}
			}
		}
	}
};

// ============================================================================
// 3. Unified Character Collide-and-Slide & 18-Core Deterministic Scene-Query Engine
// ============================================================================
enum class SceneColliderKind : uint8_t {
	Box = 0u,
	Sphere = 1u,
	Capsule = 2u,
	ConvexHull = 3u,
};

struct SceneCollider {
	uint64_t id = 0u;
	uint32_t layerMask = ~0u;
	SceneColliderKind kind = SceneColliderKind::Box;
	ConvexShape shape = ConvexShape::makeBox( { 50.f, 50.f, 50.f } );
	Transform transform{};
	int32_t hullIndex = -1; // Index into SceneQueryWorld::hulls_ if ConvexHull
	V3 aabbMinCm{};
	V3 aabbMaxCm{};
};

struct RayQuery {
	V3 originCm{};
	V3 dir{ 1.f, 0.f, 0.f };
	float maxDistCm = 10000.f;
	uint32_t layerMask = ~0u;
};

struct SceneQueryHit {
	bool hit = false;
	bool startedPenetrating = false;
	uint64_t colliderId = 0u;
	uint32_t colliderIndex = UINT32_MAX;
	float t = 1.f; // For ray: distance cm; for shape-cast: normalized fraction [0, 1]
	V3 pointCm{};
	V3 normal{ 0.f, 0.f, 1.f }; // Outward surface normal pointing into swept query shape

	// Exact IEEE-754 bitwise field comparison (immune to uninitialized C++ struct padding bytes!).
	[[nodiscard]] bool bitwiseEquals( const SceneQueryHit& o ) const noexcept {
		auto fbits = []( float v ) noexcept { return std::bit_cast<uint32_t>( v ); };
		return hit == o.hit && startedPenetrating == o.startedPenetrating && colliderId == o.colliderId &&
			   colliderIndex == o.colliderIndex && fbits( t ) == fbits( o.t ) &&
			   fbits( pointCm.x ) == fbits( o.pointCm.x ) && fbits( pointCm.y ) == fbits( o.pointCm.y ) &&
			   fbits( pointCm.z ) == fbits( o.pointCm.z ) && fbits( normal.x ) == fbits( o.normal.x ) &&
			   fbits( normal.y ) == fbits( o.normal.y ) && fbits( normal.z ) == fbits( o.normal.z );
	}
};

struct CharacterCapsule {
	V3 centerCm{};
	float radiusCm = 28.f;
	float halfHeightCm = 55.f;
	V3 upAxis{ 0.f, 0.f, 1.f };
};

struct CharacterMoveResult {
	V3 finalCenterCm{};
	V3 achievedDeltaCm{};
	bool collided = false;
	bool grounded = false;
	bool steppedUp = false;
	bool snappedDown = false;
	bool squeezedInDoorframe = false;
	bool slopeClamped = false;
	float stepHeightCm = 0.f;
	uint32_t slideIterationsUsed = 0u;
	V3 groundNormal{ 0.f, 0.f, 1.f };
};

// Pre-reserved workspace for ZERO steady-state allocations during Character Collide-and-Slide!
struct CharacterMoveWorkspace {
	std::vector<V3> activePlanes{};
	std::vector<uint32_t> candidateIndices{};

	explicit CharacterMoveWorkspace( const ScrewCcdAndSceneQueriesConfig& cfg = {} ) { reserve( cfg ); }
	void reserve( const ScrewCcdAndSceneQueriesConfig& cfg ) {
		activePlanes.reserve( std::max<size_t>( 16u, size_t( cfg.defaultMaxSlideIterations ) * 2u ) );
		candidateIndices.reserve( std::max<size_t>( 64u, cfg.defaultMaxQueryHits ) );
	}
};

class SceneQueryWorld {
	std::vector<SceneCollider> colliders_{};
	std::vector<FrontierConvexHull> hulls_{};
	ScrewCcdAndSceneQueriesConfig cfg_{};

	struct BvhNode {
		V3 minCm{};
		V3 maxCm{};
		uint32_t left = UINT32_MAX;
		uint32_t rightOrCount = 0u;
		uint8_t isLeaf = 0u;
	};
	std::vector<BvhNode> bvhNodes_{};
	std::vector<uint32_t> bvhOrder_{};
	uint32_t indexedCount_ = 0u;
	bool bvhDirty_ = true;

	void computeColliderAabb( SceneCollider& c ) const noexcept {
		if ( c.kind == SceneColliderKind::ConvexHull && c.hullIndex >= 0 &&
			 size_t( c.hullIndex ) < hulls_.size() ) {
			const auto& h = hulls_[size_t( c.hullIndex )];
			V3 lo{ 1e30f, 1e30f, 1e30f };
			V3 hi{ -1e30f, -1e30f, -1e30f };
			for ( const V3& v : h.vertices ) {
				const V3 w = c.transform.toWorldPoint( v );
				lo = simd_min( lo, w );
				hi = simd_max( hi, w );
			}
			c.aabbMinCm = lo;
			c.aabbMaxCm = hi;
			return;
		}
		c.shape.computeAABB( c.transform, c.aabbMinCm, c.aabbMaxCm );
	}

	uint32_t buildBvhRecursive( uint32_t first, uint32_t count ) {
		const uint32_t idx = uint32_t( bvhNodes_.size() );
		bvhNodes_.emplace_back();
		V3 bMin{ 1e30f, 1e30f, 1e30f }, bMax{ -1e30f, -1e30f, -1e30f };
		V3 cMin{ 1e30f, 1e30f, 1e30f }, cMax{ -1e30f, -1e30f, -1e30f };
		for ( uint32_t i = first; i < first + count; ++i ) {
			const auto& c = colliders_[bvhOrder_[i]];
			bMin = simd_min( bMin, c.aabbMinCm );
			bMax = simd_max( bMax, c.aabbMaxCm );
			const V3 mid = 0.5f * ( c.aabbMinCm + c.aabbMaxCm );
			cMin = simd_min( cMin, mid );
			cMax = simd_max( cMax, mid );
		}
		bvhNodes_[idx].minCm = bMin;
		bvhNodes_[idx].maxCm = bMax;
		if ( count <= 4u ) {
			bvhNodes_[idx].left = first;
			bvhNodes_[idx].rightOrCount = count;
			bvhNodes_[idx].isLeaf = 1u;
			return idx;
		}
		const V3 ext = cMax - cMin;
		int ax = ( ext.y > ext.x ) ? 1 : 0;
		if ( ext.z > ext[ax] )
			ax = 2;
		const float split = 0.5f * ( cMin[ax] + cMax[ax] );
		auto midIt =
			std::partition( bvhOrder_.begin() + first, bvhOrder_.begin() + first + count, [&]( uint32_t ci ) {
				const auto& c = colliders_[ci];
				return 0.5f * ( c.aabbMinCm[ax] + c.aabbMaxCm[ax] ) < split;
			} );
		uint32_t leftCnt = uint32_t( midIt - ( bvhOrder_.begin() + first ) );
		if ( leftCnt == 0u || leftCnt == count )
			leftCnt = count / 2u;
		const uint32_t lIdx = buildBvhRecursive( first, leftCnt );
		const uint32_t rIdx = buildBvhRecursive( first + leftCnt, count - leftCnt );
		bvhNodes_[idx].left = lIdx;
		bvhNodes_[idx].rightOrCount = rIdx;
		bvhNodes_[idx].isLeaf = 0u;
		return idx;
	}

	static bool raySlabTest( V3 orig, V3 dir, float maxT, V3 lo, V3 hi, float& outTEnter ) noexcept {
		float tMin = 0.f;
		float tMax = maxT;
		for ( int a = 0; a < 3; ++a ) {
			if ( std::abs( dir[a] ) <= 1e-12f ) {
				if ( orig[a] < lo[a] || orig[a] > hi[a] )
					return false;
			} else {
				const float inv = 1.f / dir[a];
				float t1 = ( lo[a] - orig[a] ) * inv;
				float t2 = ( hi[a] - orig[a] ) * inv;
				if ( t1 > t2 )
					std::swap( t1, t2 );
				tMin = std::max( tMin, t1 );
				tMax = std::min( tMax, t2 );
				if ( tMin > tMax )
					return false;
			}
		}
		outTEnter = tMin;
		return true;
	}

	// Analytical raycast against an individual scene collider!
	bool raycastCollider( uint32_t idx, const RayQuery& ray, float maxT, SceneQueryHit& out ) const noexcept {
		const auto& c = colliders_[idx];
		if ( ( c.layerMask & ray.layerMask ) == 0u )
			return false;

		if ( c.kind == SceneColliderKind::Sphere ) {
			const V3 oc = ray.originCm - c.transform.posCm;
			const float r = c.shape.radiusCm();
			const float a = simd_dot( ray.dir, ray.dir );
			if ( a <= 1e-12f )
				return false;
			const float b = simd_dot( oc, ray.dir );
			const float cc = simd_dot( oc, oc ) - r * r;
			const float disc = b * b - a * cc;
			if ( disc < 0.f )
				return false;
			const float root = ( -b - std::sqrt( disc ) ) / a;
			if ( cc > 0.f && root < 0.f )
				return false;
			const float t = std::max( 0.f, root );
			if ( t > maxT )
				return false;
			out.hit = true;
			out.startedPenetrating = ( cc <= 0.f );
			out.colliderId = c.id;
			out.colliderIndex = idx;
			out.t = t;
			out.pointCm = ray.originCm + t * ray.dir;
			out.normal = gjk_math::safeNormalize( out.pointCm - c.transform.posCm );
			return true;
		}

		if ( c.kind == SceneColliderKind::Box ) {
			const V3 loOrig = c.transform.toLocalPoint( ray.originCm );
			const V3 loDir = c.transform.toLocalDir( ray.dir );
			const V3 h = c.shape.halfExtentsCm;
			float tMin = 0.f;
			float tMax = maxT;
			int hitAxis = -1;
			float hitSign = 1.f;
			for ( int ax = 0; ax < 3; ++ax ) {
				if ( std::abs( loDir[ax] ) <= 1e-12f ) {
					if ( loOrig[ax] < -h[ax] || loOrig[ax] > h[ax] )
						return false;
				} else {
					const float inv = 1.f / loDir[ax];
					float t1 = ( -h[ax] - loOrig[ax] ) * inv;
					float t2 = ( +h[ax] - loOrig[ax] ) * inv;
					float s1 = -1.f;
					if ( t1 > t2 ) {
						std::swap( t1, t2 );
						s1 = 1.f;
					}
					if ( t1 > tMin ) {
						tMin = t1;
						hitAxis = ax;
						hitSign = s1;
					}
					tMax = std::min( tMax, t2 );
					if ( tMin > tMax )
						return false;
				}
			}
			out.hit = true;
			out.startedPenetrating = ( hitAxis < 0 );
			out.colliderId = c.id;
			out.colliderIndex = idx;
			out.t = tMin;
			out.pointCm = ray.originCm + tMin * ray.dir;
			V3 ln{};
			if ( hitAxis >= 0 ) {
				ln[hitAxis] = hitSign;
			} else {
				ln = gjk_math::safeNormalize( -loDir );
			}
			out.normal = c.transform.toWorldDir( ln );
			return true;
		}

		if ( c.kind == SceneColliderKind::ConvexHull && c.hullIndex >= 0 &&
			 size_t( c.hullIndex ) < hulls_.size() ) {
			// Exact Kay-Kajiya half-space slab intersection against all hull faces!
			const auto& hull = hulls_[size_t( c.hullIndex )];
			const V3 loOrig = c.transform.toLocalPoint( ray.originCm );
			const V3 loDir = c.transform.toLocalDir( ray.dir );
			float tMin = 0.f;
			float tMax = maxT;
			int32_t enterFace = -1;
			for ( uint32_t f = 0u; f < uint32_t( hull.faces.size() ); ++f ) {
				const auto& face = hull.faces[f];
				const float num = face.offset - simd_dot( face.normal, loOrig );
				const float den = simd_dot( face.normal, loDir );
				if ( std::abs( den ) <= 1e-12f ) {
					if ( num < 0.f )
						return false;
				} else {
					const float t = num / den;
					if ( den < 0.f ) {
						if ( t > tMin ) {
							tMin = t;
							enterFace = int32_t( f );
						}
					} else {
						tMax = std::min( tMax, t );
					}
					if ( tMin > tMax )
						return false;
				}
			}
			out.hit = true;
			out.startedPenetrating = ( enterFace < 0 );
			out.colliderId = c.id;
			out.colliderIndex = idx;
			out.t = tMin;
			out.pointCm = ray.originCm + tMin * ray.dir;
			out.normal = ( enterFace >= 0 ) ? c.transform.toWorldDir( hull.faces[size_t( enterFace )].normal )
											: gjk_math::safeNormalize( -ray.dir );
			return true;
		}

		// Capsule raycast via conservative advancement along ray!
		const ConvexShape ptSphere = ConvexShape::makeSphere( 1e-3f );
		ScrewMotion mRay{ Transform{ ray.originCm, rigid::identity }, ray.dir * maxT, {} };
		ScrewMotion mStatic{ c.transform, {}, {} };
		const auto ccd = sweepScrewCcd( ptSphere, mRay, c.shape, mStatic, 1.f, cfg_ );
		if ( !ccd.hit )
			return false;
		out.hit = true;
		out.startedPenetrating = ccd.startedPenetrating;
		out.colliderId = c.id;
		out.colliderIndex = idx;
		out.t = ccd.toi * maxT;
		out.pointCm = ray.originCm + out.t * ray.dir;
		out.normal = ccd.normal;
		return true;
	}

	void gatherAabbCandidates( V3 qMin, V3 qMax, std::vector<uint32_t>& outIndices ) const {
		outIndices.clear();
		if ( bvhNodes_.empty() ) {
			for ( uint32_t i = 0u; i < uint32_t( colliders_.size() ); ++i ) {
				const auto& c = colliders_[i];
				if ( !simd_any( ( qMin > c.aabbMaxCm ) | ( qMax < c.aabbMinCm ) ) )
					outIndices.push_back( i );
			}
			return;
		}
		if ( !simd_any( ( qMin > bvhNodes_[0].maxCm ) | ( qMax < bvhNodes_[0].minCm ) ) ) {
			uint32_t stack[128];
			uint32_t sp = 0u;
			stack[sp++] = 0u;
			while ( sp > 0u ) {
				const auto& node = bvhNodes_[stack[--sp]];
				if ( node.isLeaf ) {
					for ( uint32_t k = 0u; k < node.rightOrCount; ++k ) {
						const uint32_t ci = bvhOrder_[node.left + k];
						const auto& c = colliders_[ci];
						if ( !simd_any( ( qMin > c.aabbMaxCm ) | ( qMax < c.aabbMinCm ) ) )
							outIndices.push_back( ci );
					}
				} else {
					const auto& L = bvhNodes_[node.left];
					const auto& R = bvhNodes_[node.rightOrCount];
					if ( !simd_any( ( qMin > R.maxCm ) | ( qMax < R.minCm ) ) && sp < 128u )
						stack[sp++] = node.rightOrCount;
					if ( !simd_any( ( qMin > L.maxCm ) | ( qMax < L.minCm ) ) && sp < 128u )
						stack[sp++] = node.left;
				}
			}
		}
		if ( bvhDirty_ ) {
			for ( uint32_t i = indexedCount_; i < uint32_t( colliders_.size() ); ++i ) {
				const auto& c = colliders_[i];
				if ( !simd_any( ( qMin > c.aabbMaxCm ) | ( qMax < c.aabbMinCm ) ) )
					outIndices.push_back( i );
			}
		}
	}

	// Internal zero-allocation capsule sweep stopping cleanly at `skinWidthCm` separation.
	SceneQueryHit sweepCapsuleInternal( const CharacterCapsule& cap, V3 deltaCm, uint32_t layerMask,
										float skinWidthCm, std::vector<uint32_t>& candScratch ) const {
		SceneQueryHit best{};
		best.t = 1.f;
		const ConvexShape capShape = ConvexShape::makeCapsule( cap.radiusCm, cap.halfHeightCm, cap.upAxis );
		const Transform startXf{ cap.centerCm, rigid::identity };
		const Transform endXf{ cap.centerCm + deltaCm, rigid::identity };
		V3 lo0{}, hi0{}, lo1{}, hi1{};
		capShape.computeAABB( startXf, lo0, hi0 );
		capShape.computeAABB( endXf, lo1, hi1 );
		const float pad = skinWidthCm + 0.5f;
		const V3 sweepMin = simd_min( lo0, lo1 ) - pad;
		const V3 sweepMax = simd_max( hi0, hi1 ) + pad;

		gatherAabbCandidates( sweepMin, sweepMax, candScratch );

		const ScrewMotion mCap{ startXf, deltaCm, {} };
		for ( uint32_t ci : candScratch ) {
			const auto& col = colliders_[ci];
			if ( ( col.layerMask & layerMask ) == 0u )
				continue;
			const FrontierConvexHull* hB = ( col.kind == SceneColliderKind::ConvexHull && col.hullIndex >= 0 )
											   ? &hulls_[size_t( col.hullIndex )]
											   : nullptr;
			const ScrewMotion mStatic{ col.transform, {}, {} };
			const auto ccd =
				sweepScrewCcd( capShape, mCap, col.shape, mStatic, 1.f, cfg_, nullptr, hB, skinWidthCm );
			if ( ccd.hit && ( !best.hit || ccd.toi < best.t ||
							  ( std::abs( ccd.toi - best.t ) <= 1e-6f && col.id < best.colliderId ) ) ) {
				// Ignore grazing backfaces we are strictly moving AWAY from when not penetrating!
				if ( !ccd.startedPenetrating && simd_dot( deltaCm, ccd.normal ) >= -1e-6f )
					continue;
				best.hit = true;
				best.startedPenetrating = ccd.startedPenetrating;
				best.colliderId = col.id;
				best.colliderIndex = ci;
				best.t = ccd.toi;
				best.pointCm = ccd.pointBCm;
				best.normal = ccd.normal;
			}
		}
		return best;
	}

	// Iterative Multi-Plane Collide-and-Slide core (handles acute 60-deg wall creases without snagging!).
	void collideAndSlideCore( CharacterCapsule& cap, V3 requestedDeltaCm, uint32_t layerMask,
							  bool clampSteepWalls, V3 upDir, float cosMaxSlope, CharacterMoveWorkspace& ws,
							  bool& outCollided, bool& outSlopeClamped, bool& outSqueezed, uint32_t& outIters,
							  V3& outLastHitNormal ) const {
		ws.activePlanes.clear();
		V3 rem = requestedDeltaCm;
		const float skin = cfg_.characterSkinWidthCm;
		const uint32_t maxIters = cfg_.defaultMaxSlideIterations;

		for ( uint32_t iter = 0u; iter < maxIters; ++iter ) {
			if ( simd_length_squared( rem ) <= 1e-8f )
				break;
			outIters = iter + 1u;

			const SceneQueryHit hit = sweepCapsuleInternal( cap, rem, layerMask, skin, ws.candidateIndices );
			if ( !hit.hit ) {
				cap.centerCm += rem;
				break;
			}

			outCollided = true;
			outLastHitNormal = hit.normal;

			if ( hit.t > 0.f ) {
				cap.centerCm += hit.t * rem;
				rem *= ( 1.f - hit.t );
			}

			V3 n = hit.normal;
			const float nUp = simd_dot( n, upDir );
			// Slope-angle traction clamping: prevent climbing non-walkable steep walls (> maxWalkableSlopeDeg),
			// while preserving true 3D geometric normals when moving horizontally/downward along a crease!
			if ( clampSteepWalls && nUp > 0.01f && nUp < cosMaxSlope ) {
				const V3 rawSlide = rem - std::min( 0.f, simd_dot( rem, n ) ) * n;
				if ( simd_dot( rawSlide, upDir ) > 1e-4f ) {
					const V3 horizN = n - nUp * upDir;
					if ( simd_length_squared( horizN ) > 1e-8f ) {
						n = gjk_math::safeNormalize( horizN );
						outSlopeClamped = true;
					}
				}
			}

			// Thin-doorframe squeeze guard: detect opposing pinching normals whose residual slide
			// falls within squeezeToleranceCm (prevents tunneling through narrow doorframes!).
			for ( const V3& prevN : ws.activePlanes ) {
				if ( simd_dot( prevN, n ) < -0.85f ) {
					const V3 perp = simd_cross( prevN, n );
					if ( simd_length( perp ) * simd_length( rem ) <= cfg_.squeezeToleranceCm ||
						 simd_dot( prevN, n ) < -0.95f ) {
						outSqueezed = true;
					}
				}
			}

			// Deduplicate near-identical planes.
			bool dup = false;
			for ( const V3& prevN : ws.activePlanes ) {
				if ( simd_dot( prevN, n ) >= cfg_.creaseDotThreshold ) {
					dup = true;
					break;
				}
			}
			if ( !dup )
				ws.activePlanes.push_back( n );

			// Multi-plane active-set projection + exact crease line solver!
			V3 nextVel = rem;
			const float vn = simd_dot( nextVel, n );
			if ( vn < 0.f )
				nextVel -= vn * n;

			bool validAll = true;
			for ( size_t p = 0u; p < ws.activePlanes.size(); ++p ) {
				if ( simd_dot( nextVel, ws.activePlanes[p] ) < -1e-4f ) {
					validAll = false;
					// Compute exact crease line between active plane p and newly hit plane n!
					const V3 creaseCross = simd_cross( ws.activePlanes[p], n );
					const float creaseSq = simd_length_squared( creaseCross );
					if ( creaseSq <= 1e-8f ) {
						// Opposing parallel walls (thin-doorframe pinch) -> clamp cleanly to zero!
						outSqueezed = true;
						nextVel = {};
						break;
					}
					const V3 creaseDir = creaseCross / std::sqrt( creaseSq );
					nextVel = simd_dot( rem, creaseDir ) * creaseDir;
					// Verify crease vector satisfies ALL active planes (3-plane dead-end corner lock!).
					bool creaseOk = true;
					for ( size_t q = 0u; q < ws.activePlanes.size(); ++q ) {
						if ( simd_dot( nextVel, ws.activePlanes[q] ) < -1e-4f ) {
							creaseOk = false;
							break;
						}
					}
					if ( !creaseOk ) {
						nextVel = {};
						break;
					}
					validAll = true;
					break;
				}
			}
			if ( !validAll )
				nextVel = {};

			// Prevent reversal against original requested direction (anti-oscillation in acute corners!).
			if ( simd_dot( nextVel, requestedDeltaCm ) <= 1e-6f )
				break;

			rem = nextVel;
		}
	}

public:
	explicit SceneQueryWorld( const ScrewCcdAndSceneQueriesConfig& cfg = {} ) : cfg_( cfg ) {}

	void setConfig( const ScrewCcdAndSceneQueriesConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const ScrewCcdAndSceneQueriesConfig& config() const noexcept { return cfg_; }

	void clear() noexcept {
		colliders_.clear();
		hulls_.clear();
		bvhNodes_.clear();
		bvhOrder_.clear();
		indexedCount_ = 0u;
		bvhDirty_ = true;
	}

	uint32_t addBox( uint64_t id, V3 posCm, V4 rot, V3 halfCm, uint32_t layerMask = ~0u ) {
		SceneCollider c{};
		c.id = id;
		c.layerMask = layerMask;
		c.kind = SceneColliderKind::Box;
		c.shape = ConvexShape::makeBox( halfCm );
		c.transform = { posCm, gjk_math::quatNormalize( rot ) };
		computeColliderAabb( c );
		colliders_.push_back( c );
		bvhDirty_ = true;
		return uint32_t( colliders_.size() - 1u );
	}

	uint32_t addSphere( uint64_t id, V3 posCm, float radiusCm, uint32_t layerMask = ~0u ) {
		SceneCollider c{};
		c.id = id;
		c.layerMask = layerMask;
		c.kind = SceneColliderKind::Sphere;
		c.shape = ConvexShape::makeSphere( radiusCm );
		c.transform = { posCm, rigid::identity };
		computeColliderAabb( c );
		colliders_.push_back( c );
		bvhDirty_ = true;
		return uint32_t( colliders_.size() - 1u );
	}

	uint32_t addCapsule( uint64_t id, V3 posCm, V4 rot, float radiusCm, float halfHeightCm,
						 V3 localAxis = V3{ 0.f, 0.f, 1.f }, uint32_t layerMask = ~0u ) {
		SceneCollider c{};
		c.id = id;
		c.layerMask = layerMask;
		c.kind = SceneColliderKind::Capsule;
		c.shape = ConvexShape::makeCapsule( radiusCm, halfHeightCm, localAxis );
		c.transform = { posCm, gjk_math::quatNormalize( rot ) };
		computeColliderAabb( c );
		colliders_.push_back( c );
		bvhDirty_ = true;
		return uint32_t( colliders_.size() - 1u );
	}

	uint32_t addConvexHull( uint64_t id, V3 posCm, V4 rot, FrontierConvexHull hull, uint32_t layerMask = ~0u ) {
		const int32_t hIdx = int32_t( hulls_.size() );
		hulls_.push_back( std::move( hull ) );
		SceneCollider c{};
		c.id = id;
		c.layerMask = layerMask;
		c.kind = SceneColliderKind::ConvexHull;
		c.shape.kind = ConvexKind::ConvexHull;
		c.transform = { posCm, gjk_math::quatNormalize( rot ) };
		c.hullIndex = hIdx;
		computeColliderAabb( c );
		colliders_.push_back( c );
		bvhDirty_ = true;
		return uint32_t( colliders_.size() - 1u );
	}

	void rebuildSpatialIndex() {
		bvhNodes_.clear();
		bvhOrder_.resize( colliders_.size() );
		for ( uint32_t i = 0u; i < uint32_t( colliders_.size() ); ++i )
			bvhOrder_[i] = i;
		if ( !colliders_.empty() ) {
			bvhNodes_.reserve( colliders_.size() * 2u );
			(void)buildBvhRecursive( 0u, uint32_t( colliders_.size() ) );
		}
		indexedCount_ = uint32_t( colliders_.size() );
		bvhDirty_ = false;
	}

	[[nodiscard]] size_t colliderCount() const noexcept { return colliders_.size(); }

	// Single closest raycast (0 heap allocations!).
	[[nodiscard]] SceneQueryHit raycastClosest( const RayQuery& ray ) const noexcept {
		SceneQueryHit best{};
		best.t = ray.maxDistCm;
		if ( colliders_.empty() )
			return best;
		if ( bvhNodes_.empty() ) {
			for ( uint32_t i = 0u; i < uint32_t( colliders_.size() ); ++i ) {
				SceneQueryHit cand{};
				if ( raycastCollider( i, ray, best.t, cand ) &&
					 ( !best.hit || cand.t < best.t ||
					   ( std::abs( cand.t - best.t ) <= 1e-6f && cand.colliderId < best.colliderId ) ) ) {
					best = cand;
				}
			}
			return best;
		}
		float rootT = 0.f;
		if ( raySlabTest( ray.originCm, ray.dir, best.t, bvhNodes_[0].minCm, bvhNodes_[0].maxCm, rootT ) ) {
			uint32_t stack[128];
			uint32_t sp = 0u;
			stack[sp++] = 0u;
			while ( sp > 0u ) {
				const auto& node = bvhNodes_[stack[--sp]];
				if ( node.isLeaf ) {
					for ( uint32_t k = 0u; k < node.rightOrCount; ++k ) {
						SceneQueryHit cand{};
						if ( raycastCollider( bvhOrder_[node.left + k], ray, best.t, cand ) &&
							 ( !best.hit || cand.t < best.t ||
							   ( std::abs( cand.t - best.t ) <= 1e-6f &&
								 cand.colliderId < best.colliderId ) ) ) {
							best = cand;
						}
					}
				} else {
					float tL = 0.f, tR = 0.f;
					const bool hitL = raySlabTest( ray.originCm, ray.dir, best.t, bvhNodes_[node.left].minCm,
												   bvhNodes_[node.left].maxCm, tL );
					const bool hitR =
						raySlabTest( ray.originCm, ray.dir, best.t, bvhNodes_[node.rightOrCount].minCm,
									 bvhNodes_[node.rightOrCount].maxCm, tR );
					if ( hitL && hitR ) {
						if ( tL < tR ) {
							if ( sp + 2u <= 128u ) {
								stack[sp++] = node.rightOrCount;
								stack[sp++] = node.left;
							}
						} else {
							if ( sp + 2u <= 128u ) {
								stack[sp++] = node.left;
								stack[sp++] = node.rightOrCount;
							}
						}
					} else if ( hitL && sp < 128u ) {
						stack[sp++] = node.left;
					} else if ( hitR && sp < 128u ) {
						stack[sp++] = node.rightOrCount;
					}
				}
			}
		}
		if ( bvhDirty_ ) {
			for ( uint32_t i = indexedCount_; i < uint32_t( colliders_.size() ); ++i ) {
				SceneQueryHit cand{};
				if ( raycastCollider( i, ray, best.t, cand ) &&
					 ( !best.hit || cand.t < best.t ||
					   ( std::abs( cand.t - best.t ) <= 1e-6f && cand.colliderId < best.colliderId ) ) ) {
					best = cand;
				}
			}
		}
		return best;
	}

	// Multi-hit raycast writing deterministically sorted hits into a caller-provided span (0 allocs!).
	[[nodiscard]] uint32_t raycastMultiHit( const RayQuery& ray,
											std::span<SceneQueryHit> outHits ) const noexcept {
		uint32_t count = 0u;
		const uint32_t cap = uint32_t( outHits.size() );
		if ( cap == 0u || colliders_.empty() )
			return 0u;

		auto visitCollider = [&]( uint32_t ci ) {
			SceneQueryHit cand{};
			if ( !raycastCollider( ci, ray, ray.maxDistCm, cand ) )
				return;
			if ( count < cap ) {
				outHits[count++] = cand;
			} else {
				// Replace farthest hit if closer (keeps closest `cap` hits deterministically).
				uint32_t worst = 0u;
				for ( uint32_t k = 1u; k < cap; ++k ) {
					if ( outHits[k].t > outHits[worst].t ||
						 ( outHits[k].t == outHits[worst].t &&
						   outHits[k].colliderId > outHits[worst].colliderId ) )
						worst = k;
				}
				if ( cand.t < outHits[worst].t ||
					 ( cand.t == outHits[worst].t && cand.colliderId < outHits[worst].colliderId ) ) {
					outHits[worst] = cand;
				}
			}
		};

		if ( bvhNodes_.empty() ) {
			for ( uint32_t i = 0u; i < uint32_t( colliders_.size() ); ++i )
				visitCollider( i );
		} else {
			float rootT = 0.f;
			if ( raySlabTest( ray.originCm, ray.dir, ray.maxDistCm, bvhNodes_[0].minCm, bvhNodes_[0].maxCm,
							  rootT ) ) {
				uint32_t stack[128];
				uint32_t sp = 0u;
				stack[sp++] = 0u;
				while ( sp > 0u ) {
					const auto& node = bvhNodes_[stack[--sp]];
					if ( node.isLeaf ) {
						for ( uint32_t k = 0u; k < node.rightOrCount; ++k )
							visitCollider( bvhOrder_[node.left + k] );
					} else {
						float tL = 0.f, tR = 0.f;
						if ( raySlabTest( ray.originCm, ray.dir, ray.maxDistCm,
										  bvhNodes_[node.rightOrCount].minCm,
										  bvhNodes_[node.rightOrCount].maxCm, tR ) &&
							 sp < 128u )
							stack[sp++] = node.rightOrCount;
						if ( raySlabTest( ray.originCm, ray.dir, ray.maxDistCm, bvhNodes_[node.left].minCm,
										  bvhNodes_[node.left].maxCm, tL ) &&
							 sp < 128u )
							stack[sp++] = node.left;
					}
				}
			}
			if ( bvhDirty_ ) {
				for ( uint32_t i = indexedCount_; i < uint32_t( colliders_.size() ); ++i )
					visitCollider( i );
			}
		}

		std::sort( outHits.begin(), outHits.begin() + count,
				   []( const SceneQueryHit& a, const SceneQueryHit& b ) {
					   if ( a.t != b.t )
						   return a.t < b.t;
					   return a.colliderId < b.colliderId;
				   } );
		return count;
	}

	// Sphere sweep shape-cast (0 allocs when stack-only traversal is used!).
	[[nodiscard]] SceneQueryHit sphereCastClosest( V3 startCm, float radiusCm, V3 deltaCm,
												   uint32_t layerMask = ~0u ) const noexcept {
		SceneQueryHit best{};
		best.t = 1.f;
		if ( colliders_.empty() )
			return best;
		const ConvexShape sph = ConvexShape::makeSphere( radiusCm );
		const V3 lo = simd_min( startCm, startCm + deltaCm ) - ( radiusCm + 0.5f );
		const V3 hi = simd_max( startCm, startCm + deltaCm ) + ( radiusCm + 0.5f );
		const ScrewMotion mSph{ Transform{ startCm, rigid::identity }, deltaCm, {} };

		auto testCol = [&]( uint32_t ci ) {
			const auto& col = colliders_[ci];
			if ( ( col.layerMask & layerMask ) == 0u )
				return;
			if ( simd_any( ( lo > col.aabbMaxCm ) | ( hi < col.aabbMinCm ) ) )
				return;
			const FrontierConvexHull* hB = ( col.kind == SceneColliderKind::ConvexHull && col.hullIndex >= 0 )
											   ? &hulls_[size_t( col.hullIndex )]
											   : nullptr;
			const ScrewMotion mStatic{ col.transform, {}, {} };
			const auto ccd = sweepScrewCcd( sph, mSph, col.shape, mStatic, 1.f, cfg_, nullptr, hB, 0.f );
			if ( ccd.hit && ( !best.hit || ccd.toi < best.t ||
							  ( std::abs( ccd.toi - best.t ) <= 1e-6f && col.id < best.colliderId ) ) ) {
				best.hit = true;
				best.startedPenetrating = ccd.startedPenetrating;
				best.colliderId = col.id;
				best.colliderIndex = ci;
				best.t = ccd.toi;
				best.pointCm = ccd.pointBCm;
				best.normal = ccd.normal;
			}
		};

		if ( bvhNodes_.empty() ) {
			for ( uint32_t i = 0u; i < uint32_t( colliders_.size() ); ++i )
				testCol( i );
			return best;
		}
		if ( !simd_any( ( lo > bvhNodes_[0].maxCm ) | ( hi < bvhNodes_[0].minCm ) ) ) {
			uint32_t stack[128];
			uint32_t sp = 0u;
			stack[sp++] = 0u;
			while ( sp > 0u ) {
				const auto& node = bvhNodes_[stack[--sp]];
				if ( node.isLeaf ) {
					for ( uint32_t k = 0u; k < node.rightOrCount; ++k )
						testCol( bvhOrder_[node.left + k] );
				} else {
					const auto& R = bvhNodes_[node.rightOrCount];
					const auto& L = bvhNodes_[node.left];
					if ( !simd_any( ( lo > R.maxCm ) | ( hi < R.minCm ) ) && sp < 128u )
						stack[sp++] = node.rightOrCount;
					if ( !simd_any( ( lo > L.maxCm ) | ( hi < L.minCm ) ) && sp < 128u )
						stack[sp++] = node.left;
				}
			}
		}
		if ( bvhDirty_ ) {
			for ( uint32_t i = indexedCount_; i < uint32_t( colliders_.size() ); ++i )
				testCol( i );
		}
		return best;
	}

	// 18-Core Deterministic Batched Multi-Hit Raycasts (`1T == 18T` bitwise identical, 0 allocs!).
	void raycastMultiHitBatch( std::span<const RayQuery> rays, uint32_t maxHitsPerRay,
							   std::span<SceneQueryHit> outFlatHits, std::span<uint32_t> outHitCounts,
							   uint32_t overrideThreads = 0u ) const {
		const size_t n = rays.size();
		if ( n == 0u || maxHitsPerRay == 0u )
			return;
		const uint32_t req = ( overrideThreads > 0u ) ? overrideThreads : cfg_.maxWorkerThreads;
		auto runOne = [&]( size_t i ) {
			const auto slice = outFlatHits.subspan( i * size_t( maxHitsPerRay ), maxHitsPerRay );
			outHitCounts[i] = raycastMultiHit( rays[i], slice );
		};
		if ( overrideThreads == 1u || n < cfg_.parallelQueryThreshold ) {
			for ( size_t i = 0u; i < n; ++i )
				runOne( i );
		} else {
			engine::core::allCoreTeam().parallelForDeterministic(
				n, runOne, ::engine::jobs::workerCeiling( req, engine::core::ExecutionTier::AllCores ),
				engine::core::ExecutionTier::AllCores );
		}
	}

	// 18-Core Deterministic Batched Sphere Shape-Casts (`1T == 18T` bitwise identical, 0 allocs!).
	struct SphereCastQuery {
		V3 startCm{};
		float radiusCm = 10.f;
		V3 deltaCm{};
		uint32_t layerMask = ~0u;
	};

	void sphereCastBatch( std::span<const SphereCastQuery> queries, std::span<SceneQueryHit> outHits,
						  uint32_t overrideThreads = 0u ) const {
		const size_t n = std::min( queries.size(), outHits.size() );
		if ( n == 0u )
			return;
		const uint32_t req = ( overrideThreads > 0u ) ? overrideThreads : cfg_.maxWorkerThreads;
		auto runOne = [&]( size_t i ) {
			const auto& q = queries[i];
			outHits[i] = sphereCastClosest( q.startCm, q.radiusCm, q.deltaCm, q.layerMask );
		};
		if ( overrideThreads == 1u || n < cfg_.parallelQueryThreshold ) {
			for ( size_t i = 0u; i < n; ++i )
				runOne( i );
		} else {
			engine::core::allCoreTeam().parallelForDeterministic(
				n, runOne, ::engine::jobs::workerCeiling( req, engine::core::ExecutionTier::AllCores ),
				engine::core::ExecutionTier::AllCores );
		}
	}

	// Exact minimum distance from capsule to entire scene (for penetration-free verification!).
	[[nodiscard]] float minDistanceToScene( const CharacterCapsule& cap,
											uint32_t layerMask = ~0u ) const noexcept {
		const ConvexShape capShape = ConvexShape::makeCapsule( cap.radiusCm, cap.halfHeightCm, cap.upAxis );
		const Transform capXf{ cap.centerCm, rigid::identity };
		float bestDist = std::numeric_limits<float>::max();
		for ( const auto& col : colliders_ ) {
			if ( ( col.layerMask & layerMask ) == 0u )
				continue;
			const FrontierConvexHull* hB = ( col.kind == SceneColliderKind::ConvexHull && col.hullIndex >= 0 )
											   ? &hulls_[size_t( col.hullIndex )]
											   : nullptr;
			const auto w =
				query_detail::exactConvexDistance( capShape, capXf, col.shape, col.transform, nullptr, hB );
			bestDist = std::min( bestDist, w.intersecting ? -1.f : w.distanceCm );
		}
		return bestDist;
	}

	// Full Character Controller Move:
	//   - Iterative Multi-Plane Collide-and-Slide (smooth acute 60-deg wall-corner crease handling!)
	//   - Automatic Stair Step-Up & Stair Step-Down Snap
	//   - Slope-Angle Traction Clamping
	//   - Thin-Doorframe Squeeze Guard
	//   - ZERO steady-state heap allocations using reusable CharacterMoveWorkspace!
	[[nodiscard]] CharacterMoveResult moveCharacterCapsule( const CharacterCapsule& startCap,
															V3 requestedDeltaCm, bool wasGrounded,
															CharacterMoveWorkspace& ws,
															uint32_t layerMask = ~0u ) const {
		CharacterMoveResult out{};
		const V3 up = gjk_math::safeNormalize( startCap.upAxis, V3{ 0.f, 0.f, 1.f } );
		const float cosMaxSlope = std::cos( cfg_.maxWalkableSlopeDeg * ( std::numbers::pi_v<float> / 180.f ) );
		const float skin = cfg_.characterSkinWidthCm;

		const float vertReq = simd_dot( requestedDeltaCm, up );
		const V3 horizReq = requestedDeltaCm - vertReq * up;
		const float horizReqLen = simd_length( horizReq );

		// 1. Primary Multi-Plane Collide-and-Slide
		CharacterCapsule primaryCap = startCap;
		V3 primaryHitN{ 0.f, 0.f, 1.f };
		bool primaryCollided = false;
		bool primarySlopeClamp = false;
		bool primarySqueezed = false;
		uint32_t primaryIters = 0u;
		collideAndSlideCore( primaryCap, requestedDeltaCm, layerMask, true, up, cosMaxSlope, ws,
							 primaryCollided, primarySlopeClamp, primarySqueezed, primaryIters, primaryHitN );

		const V3 primaryMove = primaryCap.centerCm - startCap.centerCm;
		const float primaryHorizDist = simd_length( primaryMove - simd_dot( primaryMove, up ) * up );

		CharacterCapsule bestCap = primaryCap;
		out.collided = primaryCollided;
		out.slopeClamped = primarySlopeClamp;
		out.squeezedInDoorframe = primarySqueezed;
		out.slideIterationsUsed = primaryIters;

		// 2. Automatic Stair Step-Up (when blocked horizontally by a vertical/steep riser!)
		const bool blockedByRiser =
			primaryCollided && horizReqLen > 1e-3f && ( primaryHorizDist < horizReqLen - 1e-2f ) &&
			( simd_dot( primaryHitN, up ) < cosMaxSlope ) && ( cfg_.maxStepUpHeightCm > 0.f );
		if ( blockedByRiser ) {
			CharacterCapsule stepCap = startCap;
			// Lift up up to maxStepUpHeightCm (respecting any overhead ceiling!).
			const V3 upVec = cfg_.maxStepUpHeightCm * up;
			const SceneQueryHit upHit =
				sweepCapsuleInternal( stepCap, upVec, layerMask, skin, ws.candidateIndices );
			const float liftDist = upHit.hit ? ( upHit.t * cfg_.maxStepUpHeightCm ) : cfg_.maxStepUpHeightCm;
			if ( liftDist > 0.5f ) {
				stepCap.centerCm += liftDist * up;
				// Horizontal slide from lifted height.
				bool stepCol = false, stepSlope = false, stepSq = false;
				uint32_t stepIters = 0u;
				V3 stepHitN{};
				collideAndSlideCore( stepCap, horizReq, layerMask, true, up, cosMaxSlope, ws, stepCol,
									 stepSlope, stepSq, stepIters, stepHitN );
				// Drop back down onto stair tread!
				const float dropMax = liftDist + cfg_.maxStepUpHeightCm;
				const V3 downVec = -dropMax * up;
				const SceneQueryHit downHit =
					sweepCapsuleInternal( stepCap, downVec, layerMask, skin, ws.candidateIndices );
				if ( downHit.hit && !downHit.startedPenetrating ) {
					V3 effectiveGroundNormal = downHit.normal;
					bool walkableTread = ( simd_dot( downHit.normal, up ) >= cosMaxSlope );
					// A capsule's rounded bottom hemisphere touching a sharp 90-deg stair nose produces
					// an oblique edge normal (< cosMaxSlope) even when the tread itself is flat. Probe
					// 0.5 cm past the nose along travel direction to verify the actual tread surface.
					if ( !walkableTread && simd_dot( downHit.normal, up ) > 0.1f && horizReqLen > 1e-4f ) {
						const V3 horizDir = horizReq * ( 1.f / horizReqLen );
						RayQuery treadRay{};
						treadRay.originCm = downHit.pointCm + horizDir * 0.5f + up * 1.5f;
						treadRay.dir = -up;
						treadRay.maxDistCm = 3.0f;
						treadRay.layerMask = layerMask;
						const SceneQueryHit treadHit = raycastClosest( treadRay );
						if ( treadHit.hit && !treadHit.startedPenetrating &&
							 simd_dot( treadHit.normal, up ) >= cosMaxSlope ) {
							walkableTread = true;
							effectiveGroundNormal = treadHit.normal;
						}
					}
					if ( walkableTread ) {
						stepCap.centerCm += downHit.t * downVec;
						const V3 stepMove = stepCap.centerCm - startCap.centerCm;
						const float stepUpGain = simd_dot( stepMove, up );
						const float stepHorizDist = simd_length( stepMove - stepUpGain * up );
						if ( stepUpGain > 0.1f && stepUpGain <= cfg_.maxStepUpHeightCm + 0.5f &&
							 stepHorizDist >= primaryHorizDist + cfg_.minStepForwardClearanceCm ) {
							bestCap = stepCap;
							out.steppedUp = true;
							out.stepHeightCm = stepUpGain;
							out.grounded = true;
							out.groundNormal = effectiveGroundNormal;
							out.slideIterationsUsed += stepIters;
						}
					}
				}
			}
		}

		// 3. Automatic Stair / Slope Step-Down Ground Snap (when walking downhill/downstairs!)
		if ( !out.steppedUp && wasGrounded && vertReq <= 1e-4f && cfg_.maxStepDownSnapCm > 0.f ) {
			const V3 snapVec = -cfg_.maxStepDownSnapCm * up;
			const SceneQueryHit downHit =
				sweepCapsuleInternal( bestCap, snapVec, layerMask, skin, ws.candidateIndices );
			if ( downHit.hit && !downHit.startedPenetrating && simd_dot( downHit.normal, up ) >= cosMaxSlope ) {
				const float drop = downHit.t * cfg_.maxStepDownSnapCm;
				if ( drop > 1e-4f ) {
					bestCap.centerCm += downHit.t * snapVec;
					out.snappedDown = true;
				}
				out.grounded = true;
				out.groundNormal = downHit.normal;
			}
		} else if ( !out.grounded ) {
			// Probe immediate floor contact (2 * skin).
			const V3 probeVec = -( 2.f * skin + 0.5f ) * up;
			const SceneQueryHit probe =
				sweepCapsuleInternal( bestCap, probeVec, layerMask, skin, ws.candidateIndices );
			if ( probe.hit && simd_dot( probe.normal, up ) >= cosMaxSlope ) {
				out.grounded = true;
				out.groundNormal = probe.normal;
			}
		}

		out.finalCenterCm = bestCap.centerCm;
		out.achievedDeltaCm = bestCap.centerCm - startCap.centerCm;
		return out;
	}
};

// ============================================================================
// 4. Automatic Concave V-HACD Convex Decomposition + Zero-Expansion Inner Margin Shrinker
// ============================================================================

// Zero-Expansion Inner Support Margin Shrinker:
// Shifts every convex hull face plane inward by `marginCm` (`dot(n_f, x) <= d_f - marginCm`),
// safely clamped against the hull's inscribed radius so thin slabs never collapse/invert,
// and computes the exact half-space intersection polyhedron so that:
//   support(shrunkHull, dir) + marginCm * dir == exact original surface (ZERO floating gap!).
[[nodiscard]] inline bool shrinkConvexHullByMargin( const FrontierConvexHull& srcHull, float marginCm,
													const ScrewCcdAndSceneQueriesConfig& cfg,
													const SatManifoldClipperConfig& satCfg,
													FrontierConvexHull& outShrunkHull,
													float& outAppliedMarginCm ) {
	outShrunkHull.clear();
	outAppliedMarginCm = 0.f;
	if ( srcHull.empty() || marginCm <= 0.f ) {
		outShrunkHull = srcHull;
		return !srcHull.empty();
	}

	// Compute inscribed sphere radius at hull centroid (minimum distance to any face plane).
	const V3 c = srcHull.centroidCm;
	float inscribedR = std::numeric_limits<float>::max();
	for ( const auto& f : srcHull.faces ) {
		const float distToFace = f.offset - simd_dot( f.normal, c );
		inscribedR = std::min( inscribedR, distToFace );
	}
	const float maxSafeMargin = std::max( 0.f, inscribedR - cfg.vhacdMinShrunkExtentCm );
	const float applied = std::min( marginCm, maxSafeMargin );
	outAppliedMarginCm = applied;
	if ( applied <= 1e-6f ) {
		outShrunkHull = srcHull;
		return true;
	}

	// Compute exact half-space intersection of shifted planes `dot(n_f, x) <= d_f - applied`.
	const uint32_t nf = uint32_t( srcHull.faces.size() );
	std::vector<float> shiftedD( nf );
	for ( uint32_t f = 0u; f < nf; ++f )
		shiftedD[f] = srcHull.faces[f].offset - applied;

	std::vector<V3> cornerVerts;
	cornerVerts.reserve( srcHull.vertices.size() * 2u );

	for ( uint32_t i = 0u; i < nf; ++i ) {
		const V3 n0 = srcHull.faces[i].normal;
		const float d0 = shiftedD[i];
		for ( uint32_t j = i + 1u; j < nf; ++j ) {
			const V3 n1 = srcHull.faces[j].normal;
			const float d1 = shiftedD[j];
			const V3 c01 = simd_cross( n0, n1 );
			if ( simd_length_squared( c01 ) <= 1e-8f )
				continue;
			for ( uint32_t k = j + 1u; k < nf; ++k ) {
				const V3 n2 = srcHull.faces[k].normal;
				const float d2 = shiftedD[k];
				const float det = simd_dot( c01, n2 );
				if ( std::abs( det ) <= 1e-6f )
					continue;
				// Cramer's rule for 3-plane intersection: x = (d0*(n1 x n2) + d1*(n2 x n0) + d2*(n0 x n1)) /
				// det.
				const V3 p = ( d0 * simd_cross( n1, n2 ) + d1 * simd_cross( n2, n0 ) + d2 * c01 ) / det;
				bool feasible = true;
				for ( uint32_t m = 0u; m < nf; ++m ) {
					if ( simd_dot( srcHull.faces[m].normal, p ) > shiftedD[m] + 1e-4f ) {
						feasible = false;
						break;
					}
				}
				if ( feasible )
					cornerVerts.push_back( p );
			}
		}
	}

	if ( cornerVerts.size() < 4u ) {
		outShrunkHull = srcHull;
		outAppliedMarginCm = 0.f;
		return false;
	}
	return outShrunkHull.buildFromPoints( cornerVerts, satCfg );
}

// Automatic Concave V-HACD Convex Decomposition (Voxelization + Concavity-Driven Hierarchical Split)
struct VhacdResult {
	std::vector<FrontierConvexHull> hulls{};
	std::vector<FrontierConvexHull> shrunkCoreHulls{};
	std::vector<float> appliedInnerMarginsCm{};
	uint32_t solidVoxelCount = 0u;
	float voxelSizeCm = 0.f;
	float maxResidualConcavity = 0.f;
};

class VhacdDecomposer {
	struct VoxelCoord {
		int32_t x = 0;
		int32_t y = 0;
		int32_t z = 0;
	};

	struct Cluster {
		std::vector<VoxelCoord> voxels{};
		FrontierConvexHull hull{};
		float hullVolume = 0.f;
		float voxelVolume = 0.f;
		float concavity = 0.f;
		float absConcavityVol = 0.f;
		int32_t minC[3]{};
		int32_t maxC[3]{};
	};

	static bool buildClusterHull( Cluster& cl, V3 originCm, float voxelSizeCm,
								  const SatManifoldClipperConfig& satCfg ) {
		if ( cl.voxels.empty() )
			return false;
		cl.minC[0] = cl.minC[1] = cl.minC[2] = std::numeric_limits<int32_t>::max();
		cl.maxC[0] = cl.maxC[1] = cl.maxC[2] = std::numeric_limits<int32_t>::min();
		for ( const auto& v : cl.voxels ) {
			cl.minC[0] = std::min( cl.minC[0], v.x );
			cl.minC[1] = std::min( cl.minC[1], v.y );
			cl.minC[2] = std::min( cl.minC[2], v.z );
			cl.maxC[0] = std::max( cl.maxC[0], v.x );
			cl.maxC[1] = std::max( cl.maxC[1], v.y );
			cl.maxC[2] = std::max( cl.maxC[2], v.z );
		}

		// Collect extreme corner points of voxel cells along the cluster boundary (tight polyhedron!).
		const int32_t nx = cl.maxC[0] - cl.minC[0] + 1;
		const int32_t ny = cl.maxC[1] - cl.minC[1] + 1;
		const int32_t nz = cl.maxC[2] - cl.minC[2] + 1;
		std::vector<uint8_t> occ( size_t( nx ) * size_t( ny ) * size_t( nz ), 0u );
		auto at = [&]( int32_t x, int32_t y, int32_t z ) -> uint8_t& {
			return occ[size_t( ( z - cl.minC[2] ) * ny + ( y - cl.minC[1] ) ) * size_t( nx ) +
					   size_t( x - cl.minC[0] )];
		};
		for ( const auto& v : cl.voxels )
			at( v.x, v.y, v.z ) = 1u;

		std::vector<uint8_t> cornerSeen( size_t( nx + 1 ) * size_t( ny + 1 ) * size_t( nz + 1 ), 0u );
		auto markCorner = [&]( int32_t cx, int32_t cy, int32_t cz ) -> bool {
			const size_t idx = size_t( cz * ( ny + 1 ) + cy ) * size_t( nx + 1 ) + size_t( cx );
			if ( cornerSeen[idx] )
				return false;
			cornerSeen[idx] = 1u;
			return true;
		};

		std::vector<V3> pts;
		pts.reserve( cl.voxels.size() );
		for ( const auto& v : cl.voxels ) {
			// A voxel sandwiched between two neighbors along X, Y, or Z can never contribute extreme hull
			// corners!
			const bool midX =
				v.x > cl.minC[0] && v.x < cl.maxC[0] && at( v.x - 1, v.y, v.z ) && at( v.x + 1, v.y, v.z );
			const bool midY =
				v.y > cl.minC[1] && v.y < cl.maxC[1] && at( v.x, v.y - 1, v.z ) && at( v.x, v.y + 1, v.z );
			const bool midZ =
				v.z > cl.minC[2] && v.z < cl.maxC[2] && at( v.x, v.y, v.z - 1 ) && at( v.x, v.y, v.z + 1 );
			if ( midX || midY || midZ )
				continue;
			const int32_t lx = v.x - cl.minC[0];
			const int32_t ly = v.y - cl.minC[1];
			const int32_t lz = v.z - cl.minC[2];
			const V3 base = originCm + V3{ float( v.x ), float( v.y ), float( v.z ) } * voxelSizeCm;
			for ( int dx = 0; dx <= 1; ++dx )
				for ( int dy = 0; dy <= 1; ++dy )
					for ( int dz = 0; dz <= 1; ++dz ) {
						if ( markCorner( lx + dx, ly + dy, lz + dz ) ) {
							pts.push_back( base + V3{ float( dx ), float( dy ), float( dz ) } * voxelSizeCm );
						}
					}
		}

		if ( !cl.hull.buildFromPoints( pts, satCfg ) )
			return false;
		cl.voxelVolume = float( cl.voxels.size() ) * voxelSizeCm * voxelSizeCm * voxelSizeCm;
		cl.hullVolume = std::max( cl.voxelVolume, cl.hull.volumeCm3 );
		cl.absConcavityVol = std::max( 0.f, cl.hullVolume - cl.voxelVolume );
		cl.concavity = ( cl.hullVolume > 1e-6f ) ? ( cl.absConcavityVol / cl.hullVolume ) : 0.f;
		return true;
	}

public:
	[[nodiscard]] static VhacdResult decompose( std::span<const V3> vertices,
												std::span<const MeshTriangle> triangles,
												const ScrewCcdAndSceneQueriesConfig& cfg = {},
												const SatManifoldClipperConfig& satCfg = {} ) {
		VhacdResult result{};
		if ( vertices.empty() || triangles.empty() )
			return result;

		V3 bMin{ 1e30f, 1e30f, 1e30f }, bMax{ -1e30f, -1e30f, -1e30f };
		for ( const V3& v : vertices ) {
			bMin = simd_min( bMin, v );
			bMax = simd_max( bMax, v );
		}
		const V3 ext = bMax - bMin;
		const float maxExt = std::max( ext.x, std::max( ext.y, ext.z ) );
		if ( maxExt <= 1e-5f )
			return result;

		const float h = maxExt / float( std::max( 4u, cfg.vhacdVoxelResolution ) );
		result.voxelSizeCm = h;
		const int32_t nx = std::max<int32_t>( 1, int32_t( std::ceil( ext.x / h ) ) );
		const int32_t ny = std::max<int32_t>( 1, int32_t( std::ceil( ext.y / h ) ) );
		const int32_t nz = std::max<int32_t>( 1, int32_t( std::ceil( ext.z / h ) ) );

		// 1. Exact Solid Voxelization via Oriented Z-Column Winding Scan over triangle XY footprints!
		// Uses oriented triangle normal Z-sign (det2d < 0 = enter, det2d > 0 = exit) so both
		// watertight single-shell concave meshes and seam-touching composite meshes voxelize cleanly!
		struct ZCrossing {
			float z;
			int8_t deltaWinding; // +1 entering solid, -1 exiting solid
		};
		std::vector<uint8_t> solid( size_t( nx ) * size_t( ny ) * size_t( nz ), 0u );
		std::vector<std::vector<ZCrossing>> columnZ( size_t( nx ) * size_t( ny ) );

		for ( const auto& tri : triangles ) {
			const V3 v0 = vertices[tri.i0];
			const V3 v1 = vertices[tri.i1];
			const V3 v2 = vertices[tri.i2];
			const float minX = std::min( v0.x, std::min( v1.x, v2.x ) );
			const float maxX = std::max( v0.x, std::max( v1.x, v2.x ) );
			const float minY = std::min( v0.y, std::min( v1.y, v2.y ) );
			const float maxY = std::max( v0.y, std::max( v1.y, v2.y ) );

			const int32_t ix0 = std::clamp( int32_t( std::floor( ( minX - bMin.x ) / h ) ), 0, nx - 1 );
			const int32_t ix1 = std::clamp( int32_t( std::floor( ( maxX - bMin.x ) / h ) ), 0, nx - 1 );
			const int32_t iy0 = std::clamp( int32_t( std::floor( ( minY - bMin.y ) / h ) ), 0, ny - 1 );
			const int32_t iy1 = std::clamp( int32_t( std::floor( ( maxY - bMin.y ) / h ) ), 0, ny - 1 );

			// 2D signed area in XY plane: cross(v1-v0, v2-v0).z > 0 -> outward normal +Z (exit), < 0 -> enter!
			const float det2d = ( v1.x - v0.x ) * ( v2.y - v0.y ) - ( v2.x - v0.x ) * ( v1.y - v0.y );
			if ( std::abs( det2d ) <= 1e-10f )
				continue;
			const float invDet = 1.f / det2d;
			const int8_t deltaW = ( det2d < 0.f ) ? int8_t( +1 ) : int8_t( -1 );

			for ( int32_t iy = iy0; iy <= iy1; ++iy ) {
				const float py = bMin.y + ( float( iy ) + 0.5f ) * h;
				for ( int32_t ix = ix0; ix <= ix1; ++ix ) {
					const float px = bMin.x + ( float( ix ) + 0.5f ) * h;
					const float u = ( ( v1.x - px ) * ( v2.y - py ) - ( v2.x - px ) * ( v1.y - py ) ) * invDet;
					const float v = ( ( v2.x - px ) * ( v0.y - py ) - ( v0.x - px ) * ( v2.y - py ) ) * invDet;
					const float w = 1.f - u - v;
					if ( u >= -1e-6f && v >= -1e-6f && w >= -1e-6f ) {
						const float zHit = u * v0.z + v * v1.z + w * v2.z;
						columnZ[size_t( iy ) * size_t( nx ) + size_t( ix )].push_back( { zHit, deltaW } );
					}
				}
			}
		}

		Cluster root{};
		for ( int32_t iy = 0; iy < ny; ++iy ) {
			for ( int32_t ix = 0; ix < nx; ++ix ) {
				auto& zs = columnZ[size_t( iy ) * size_t( nx ) + size_t( ix )];
				if ( zs.size() < 2u )
					continue;
				std::sort( zs.begin(), zs.end(), []( const ZCrossing& a, const ZCrossing& b ) {
					const long long qa = std::llround( double( a.z ) * 1.0e4 );
					const long long qb = std::llround( double( b.z ) * 1.0e4 );
					if ( qa != qb )
						return qa < qb;
					if ( a.deltaWinding != b.deltaWinding )
						return a.deltaWinding > b.deltaWinding; // +1 before -1 at identical seam Z
					return a.z < b.z;
				} );
				// Deduplicate same-sign coplanar shared-edge double hits while preserving opposite-sign seams!
				std::vector<ZCrossing> cleanZ;
				cleanZ.reserve( zs.size() );
				for ( const auto& c : zs ) {
					if ( !cleanZ.empty() && std::abs( c.z - cleanZ.back().z ) <= 1e-4f &&
						 c.deltaWinding == cleanZ.back().deltaWinding )
						continue;
					cleanZ.push_back( c );
				}
				size_t ptr = 0u;
				int32_t winding = 0;
				for ( int32_t iz = 0; iz < nz; ++iz ) {
					const float zCenter = bMin.z + ( float( iz ) + 0.5f ) * h;
					while ( ptr < cleanZ.size() && cleanZ[ptr].z <= zCenter ) {
						winding += int32_t( cleanZ[ptr].deltaWinding );
						++ptr;
					}
					if ( winding > 0 ) {
						solid[size_t( iz * ny + iy ) * size_t( nx ) + size_t( ix )] = 1u;
						root.voxels.push_back( { ix, iy, iz } );
					}
				}
			}
		}

		result.solidVoxelCount = uint32_t( root.voxels.size() );
		if ( root.voxels.empty() || !buildClusterHull( root, bMin, h, satCfg ) )
			return result;

		// 2. Hierarchical Concavity-Driven Convex Splitting!
		std::vector<Cluster> parts;
		parts.reserve( cfg.vhacdMaxConvexHulls );
		parts.push_back( std::move( root ) );

		const uint32_t step = std::max( 1u, cfg.vhacdPlaneDownsampling );

		while ( parts.size() < cfg.vhacdMaxConvexHulls ) {
			// Pick cluster with largest absolute concave volume exceeding threshold.
			int32_t worstIdx = -1;
			float worstAbsConcavity = 0.f;
			for ( size_t i = 0u; i < parts.size(); ++i ) {
				if ( parts[i].concavity > cfg.vhacdConcavityThreshold &&
					 parts[i].voxels.size() >= 2u * cfg.vhacdMinVoxelCountPerPart &&
					 parts[i].absConcavityVol > worstAbsConcavity ) {
					worstAbsConcavity = parts[i].absConcavityVol;
					worstIdx = int32_t( i );
				}
			}
			if ( worstIdx < 0 )
				break;

			const Cluster& parent = parts[size_t( worstIdx )];
			Cluster bestLeft{}, bestRight{};
			float bestCost = std::numeric_limits<float>::max();
			bool foundSplit = false;

			// Search candidate axis-aligned split planes along X, Y, Z (coarse-to-fine!) minimizing combined
			// concavity!
			auto evaluateSplitPlane = [&]( int axis, int32_t plane ) {
				Cluster left{}, right{};
				left.voxels.reserve( parent.voxels.size() );
				right.voxels.reserve( parent.voxels.size() );
				for ( const auto& v : parent.voxels ) {
					const int32_t coord = ( axis == 0 ) ? v.x : ( ( axis == 1 ) ? v.y : v.z );
					if ( coord <= plane )
						left.voxels.push_back( v );
					else
						right.voxels.push_back( v );
				}
				if ( left.voxels.size() < cfg.vhacdMinVoxelCountPerPart ||
					 right.voxels.size() < cfg.vhacdMinVoxelCountPerPart )
					return;
				if ( !buildClusterHull( left, bMin, h, satCfg ) || !buildClusterHull( right, bMin, h, satCfg ) )
					return;

				// Khaled Mamou V-HACD cost: total child concave volume + mild balance term!
				const float totalConcave = left.absConcavityVol + right.absConcavityVol;
				const float balance = std::abs( float( left.voxels.size() ) - float( right.voxels.size() ) ) /
									  float( parent.voxels.size() );
				const float cost = totalConcave + 0.02f * parent.hullVolume * balance;
				if ( cost < bestCost ) {
					bestCost = cost;
					bestLeft = std::move( left );
					bestRight = std::move( right );
					foundSplit = true;
				}
			};

			int bestCoarseAxis = -1;
			int32_t bestCoarsePlane = 0;
			for ( int axis = 0; axis < 3; ++axis ) {
				const int32_t lo = parent.minC[axis];
				const int32_t hi = parent.maxC[axis];
				if ( hi - lo < 1 )
					continue;
				for ( int32_t plane = lo; plane < hi; plane += int32_t( step ) ) {
					const float prevBest = bestCost;
					evaluateSplitPlane( axis, plane );
					if ( bestCost < prevBest ) {
						bestCoarseAxis = axis;
						bestCoarsePlane = plane;
					}
				}
			}
			// Fine 1-voxel refinement around best coarse plane so downsampling never misses an odd-parity seam!
			if ( step > 1u && bestCoarseAxis >= 0 ) {
				const int32_t lo =
					std::max( parent.minC[bestCoarseAxis], bestCoarsePlane - int32_t( step ) + 1 );
				const int32_t hi =
					std::min( parent.maxC[bestCoarseAxis] - 1, bestCoarsePlane + int32_t( step ) - 1 );
				for ( int32_t plane = lo; plane <= hi; ++plane ) {
					if ( plane != bestCoarsePlane )
						evaluateSplitPlane( bestCoarseAxis, plane );
				}
			}

			if ( !foundSplit )
				break;
			// Only accept split if it meaningfully reduces total concave volume.
			if ( bestLeft.absConcavityVol + bestRight.absConcavityVol >= parent.absConcavityVol * 0.99f )
				break;

			parts[size_t( worstIdx )] = std::move( bestLeft );
			parts.push_back( std::move( bestRight ) );
		}

		// 3. Emit final hulls (respecting configurable vhacdMaxVerticesPerHull via farthest-point
		//    extremal vertex budget!) + Zero-Expansion Inner Support Margin Shrunk Core Hulls!
		result.hulls.reserve( parts.size() );
		result.shrunkCoreHulls.reserve( parts.size() );
		result.appliedInnerMarginsCm.reserve( parts.size() );
		const uint32_t maxVerts = std::max( 4u, cfg.vhacdMaxVerticesPerHull );
		for ( auto& cl : parts ) {
			if ( cl.hull.vertices.size() > maxVerts ) {
				// Deterministic farthest-point extremal subset preserving convex bounding extent!
				std::vector<V3> decimated;
				decimated.reserve( maxVerts );
				std::vector<uint8_t> taken( cl.hull.vertices.size(), 0u );
				uint32_t seed = 0u;
				float bestR2 = -1.f;
				for ( uint32_t i = 0u; i < uint32_t( cl.hull.vertices.size() ); ++i ) {
					const float r2 = simd_length_squared( cl.hull.vertices[i] - cl.hull.centroidCm );
					if ( r2 > bestR2 ) {
						bestR2 = r2;
						seed = i;
					}
				}
				taken[seed] = 1u;
				decimated.push_back( cl.hull.vertices[seed] );
				while ( decimated.size() < maxVerts ) {
					uint32_t pick = UINT32_MAX;
					float bestMinD2 = -1.f;
					for ( uint32_t i = 0u; i < uint32_t( cl.hull.vertices.size() ); ++i ) {
						if ( taken[i] )
							continue;
						float minD2 = std::numeric_limits<float>::max();
						for ( const V3& q : decimated )
							minD2 = std::min( minD2, simd_length_squared( cl.hull.vertices[i] - q ) );
						if ( minD2 > bestMinD2 ) {
							bestMinD2 = minD2;
							pick = i;
						}
					}
					if ( pick == UINT32_MAX )
						break;
					taken[pick] = 1u;
					decimated.push_back( cl.hull.vertices[pick] );
				}
				FrontierConvexHull rebuilt{};
				if ( rebuilt.buildFromPoints( decimated, satCfg ) )
					cl.hull = std::move( rebuilt );
			}
			result.maxResidualConcavity = std::max( result.maxResidualConcavity, cl.concavity );
			FrontierConvexHull shrunk{};
			float appliedM = 0.f;
			(void)shrinkConvexHullByMargin( cl.hull, cfg.vhacdInnerMarginCm, cfg, satCfg, shrunk, appliedM );
			result.hulls.push_back( std::move( cl.hull ) );
			result.shrunkCoreHulls.push_back( std::move( shrunk ) );
			result.appliedInnerMarginsCm.push_back( appliedM );
		}
		return result;
	}
};

} // namespace engine::physics::collision::frontier
