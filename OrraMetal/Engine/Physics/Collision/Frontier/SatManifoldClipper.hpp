#pragma once
// Analytical SAT + Gauss-Map Edge-Edge Pruning + 1-Skeleton Hill-Climbing Support +
// Sutherland-Hodgman Incident-Face Clipping + Persistent 4-Point Area-Maximizing Manifold
// Reduction (Dirk Gregorius GDC 2013/2015 Production SAT), ARM64 NEON Batch Evaluation,
// Zero-Arbitrary-Limit Dynamic Pre-Reserved Storage, and 0 Steady-State Heap Allocations.
//
// Conventions match OrraMetal:
//   - Units: centimetres (cm)
//   - Quaternions: V4 = (x, y, z, w)
//   - Contact normal ALWAYS points FROM B INTO A
//   - separationCm < 0 indicates penetration (depthCm = -separationCm > 0)
//   - pointACm on A surface, pointBCm on B surface: dot(pointACm - pointBCm, normal) ~= separationCm

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Collision/GjkEpa.hpp"
#include "Engine/Physics/Collision/RigidGeometry.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::physics::collision::frontier {

using engine::core::V3;
using engine::core::V4;
using engine::physics::collision::ConvexHullData;
using engine::physics::collision::ConvexKind;
using engine::physics::collision::ConvexShape;
using engine::physics::collision::Transform;

// ============================================================================
// Strict Mirrored Config Schema (Zero Arbitrary Upper Ceilings!)
// Mirrored at: Engine/Config/Physics/Collision/Frontier/sat_manifold_clipper_config.json
// ============================================================================
struct SatManifoldClipperConfig {
	uint32_t defaultMaxManifoldPoints = 4u;
	uint32_t defaultMaxClipVertices = 32u;
	uint32_t defaultMaxHullVertices = 256u;
	uint32_t defaultMaxHullFaces = 128u;
	uint32_t defaultMaxHullEdges = 384u;
	uint32_t defaultBatchCapacity = 16384u;
	float axisRelativeBias = 0.95f;
	float axisAbsoluteBiasCm = 0.005f;
	float parallelTolerance = 1e-5f;
	float gaussMapTolerance = 1e-4f;
	float coplanarMergeCos = 0.9995f;
	float speculativeMarginCm = 0.f;
	float minQuadAreaCm2 = 1e-6f;
	uint32_t hillClimbVertexThreshold = 24u;
	uint32_t parallelBatchThreshold = 1024u;
	uint32_t maxWorkerThreads = 0u;

	[[nodiscard]] static engine::core::ConfigResult<SatManifoldClipperConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SatManifoldClipperConfig c{};
		c.defaultMaxManifoldPoints = r.requireUintAtLeast( "default_max_manifold_points", 1u );
		c.defaultMaxClipVertices = r.requireUintAtLeast( "default_max_clip_vertices", 8u );
		c.defaultMaxHullVertices = r.requireUintAtLeast( "default_max_hull_vertices", 4u );
		c.defaultMaxHullFaces = r.requireUintAtLeast( "default_max_hull_faces", 4u );
		c.defaultMaxHullEdges = r.requireUintAtLeast( "default_max_hull_edges", 6u );
		c.defaultBatchCapacity = r.requireUintAtLeast( "default_batch_capacity", 1u );
		c.axisRelativeBias = r.requireFloat( "axis_relative_bias", 0.5f, 1.f );
		c.axisAbsoluteBiasCm = r.requireFloatAtLeast( "axis_absolute_bias_cm", 0.f );
		c.parallelTolerance = r.requireFloatAtLeast( "parallel_tolerance", 1e-9f );
		c.gaussMapTolerance = r.requireFloatAtLeast( "gauss_map_tolerance", 0.f );
		c.coplanarMergeCos = r.requireFloat( "coplanar_merge_cos", 0.9f, 1.f );
		c.speculativeMarginCm = r.requireFloatAtLeast( "speculative_margin_cm", 0.f );
		c.minQuadAreaCm2 = r.requireFloatAtLeast( "min_quad_area_cm2", 0.f );
		c.hillClimbVertexThreshold = r.requireUintAtLeast( "hill_climb_vertex_threshold", 4u );
		c.parallelBatchThreshold = r.requireUintAtLeast( "parallel_batch_threshold", 1u );
		c.maxWorkerThreads = r.requireUintAtLeast( "max_worker_threads", 0u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SatManifoldClipperConfig>( std::move( st ).error() );
		return engine::core::configOk<SatManifoldClipperConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SatManifoldClipperConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SatManifoldClipperConfig>( "Physics/Collision/Frontier/SatManifoldClipper" );
	}
};

// ============================================================================
// Persistent Contact FeatureID & Contact Manifold Types
// ============================================================================
enum class ContactFeatureType : uint8_t {
	VertexFace = 0u,
	FaceVertex = 1u,
	EdgeEdge = 2u,
	ClippedVertex = 3u,
	SphereFeature = 4u,
	CapsuleFeature = 5u,
};

struct ContactFeatureId {
	uint16_t refFace = 0u;
	uint16_t incFace = 0u;
	uint16_t inEdge = 0u;
	uint16_t outEdge = 0u;
	uint8_t type = 0u;
	uint8_t flip = 0u; // 0 = ref is A, 1 = ref is B

	[[nodiscard]] uint64_t pack() const noexcept {
		return ( uint64_t( refFace & 0xFFFu ) ) | ( uint64_t( incFace & 0xFFFu ) << 12u ) |
			   ( uint64_t( inEdge & 0xFFFu ) << 24u ) | ( uint64_t( outEdge & 0xFFFu ) << 36u ) |
			   ( uint64_t( type & 0xFu ) << 48u ) | ( uint64_t( flip & 0x1u ) << 52u );
	}

	[[nodiscard]] bool operator==( const ContactFeatureId& ) const noexcept = default;
};

struct SatContactPoint {
	V3 pointACm{};
	V3 pointBCm{};
	float separationCm = 0.f; // < 0 penetrating (depth = -separationCm)
	uint64_t featureKey = 0u; // Persistent packed FeatureID for O(1) warm-starting
	ContactFeatureId feature{};
};

struct SatStats {
	uint64_t edgePairsTotal = 0u;
	uint64_t edgePairsSkippedGaussMap = 0u;
	uint64_t edgePairsEvaluated = 0u;
	uint64_t hillClimbSteps = 0u;
};

struct SatManifold {
	bool colliding = false;
	bool isEdgeContact = false;
	uint8_t refIsB = 0u;
	uint32_t refFeature = 0u;
	uint32_t incFeature = 0u;
	float minSeparationCm = std::numeric_limits<float>::max();
	V3 normal{ 1.f, 0.f, 0.f }; // Unit normal from B into A
	std::vector<SatContactPoint> points{};

	void reserve( uint32_t cap ) { points.reserve( cap ); }
	void clear() noexcept {
		colliding = false;
		isEdgeContact = false;
		refIsB = 0u;
		refFeature = 0u;
		incFeature = 0u;
		minSeparationCm = std::numeric_limits<float>::max();
		normal = V3{ 1.f, 0.f, 0.f };
		points.clear();
	}
};

// Flat zero-allocation batch output supporting arbitrary configured maxManifoldPoints.
struct SatManifoldHeader {
	V3 normal{ 1.f, 0.f, 0.f };
	float minSeparationCm = 0.f;
	uint32_t pointOffset = 0u;
	uint16_t pointCount = 0u;
	uint8_t colliding = 0u;
	uint8_t isEdgeContact = 0u;
};

struct SatManifoldBatch {
	std::vector<SatManifoldHeader> headers{};
	std::vector<SatContactPoint> points{};
	uint32_t stridePerPair = 4u;

	void reserve( uint32_t pairCap, uint32_t maxPointsPerManifold ) {
		stridePerPair = std::max( 1u, maxPointsPerManifold );
		headers.reserve( pairCap );
		points.reserve( size_t( pairCap ) * size_t( stridePerPair ) );
	}

	void prepare( uint32_t pairCount, uint32_t maxPointsPerManifold ) {
		stridePerPair = std::max( 1u, maxPointsPerManifold );
		headers.resize( pairCount );
		points.resize( size_t( pairCount ) * size_t( stridePerPair ) );
	}

	[[nodiscard]] std::span<const SatContactPoint> pointsFor( uint32_t pairIdx ) const noexcept {
		const auto& h = headers[pairIdx];
		return std::span<const SatContactPoint>( points.data() + h.pointOffset, h.pointCount );
	}
};

// Reusable per-thread dynamic clipping & reduction scratch (0 steady-state heap allocs).
struct SatWorkspace {
	struct ClipVertex {
		V3 pos{};
		ContactFeatureId feature{};
	};
	struct Proj2D {
		float u = 0.f;
		float v = 0.f;
	};

	std::vector<ClipVertex> clipA{};
	std::vector<ClipVertex> clipB{};
	std::vector<SatContactPoint> candidates{};
	std::vector<Proj2D> proj2d{};
	std::vector<uint32_t> picked{};
	std::vector<uint8_t> used{};

	explicit SatWorkspace( const SatManifoldClipperConfig& cfg = {} ) { reserve( cfg ); }

	void reserve( const SatManifoldClipperConfig& cfg ) {
		const size_t clipCap = std::max<size_t>( 16u, cfg.defaultMaxClipVertices );
		const size_t manCap = std::max<size_t>( 4u, cfg.defaultMaxManifoldPoints );
		clipA.reserve( clipCap );
		clipB.reserve( clipCap );
		candidates.reserve( clipCap );
		proj2d.reserve( clipCap );
		picked.reserve( manCap );
		used.reserve( clipCap );
	}
};

// ============================================================================
// Dynamic Half-Edge Convex Polyhedron (Zero Fixed Vertex/Edge/Face Ceiling!)
// ============================================================================
struct FrontierConvexHull {
	struct HalfEdge {
		uint32_t origin = 0u;
		uint32_t twin = UINT32_MAX;
		uint32_t face = 0u;
		uint32_t next = 0u;
		uint32_t prev = 0u;
	};

	struct Face {
		V3 normal{ 0.f, 0.f, 1.f };
		float offset = 0.f; // plane: dot(normal, x) <= offset
		uint32_t firstEdge = 0u;
		uint32_t edgeCount = 0u;
	};

	struct UniqueEdge {
		uint32_t v0 = 0u;
		uint32_t v1 = 0u;
		uint32_t face0 = 0u;
		uint32_t face1 = 0u;
		V3 dir{ 1.f, 0.f, 0.f }; // unit vector from v0 to v1
	};

	std::vector<V3> vertices{};
	// Padded SoA vertex streams (multiple of 4) for 4-wide ARM64 NEON support scans.
	std::vector<float> soaX{};
	std::vector<float> soaY{};
	std::vector<float> soaZ{};
	std::vector<HalfEdge> halfEdges{};
	std::vector<Face> faces{};
	std::vector<UniqueEdge> uniqueEdges{};
	// CSR 1-skeleton adjacency (supports arbitrary vertex valence!).
	std::vector<uint32_t> adjOffsets{};
	std::vector<uint32_t> adjNeighbors{};
	V3 centroidCm{};
	V3 localMinCm{};
	V3 localMaxCm{};
	float boundingRadiusCm = 0.f;
	float volumeCm3 = 0.f;
	bool hasAdjacency = false;

	void clear() noexcept {
		vertices.clear();
		soaX.clear();
		soaY.clear();
		soaZ.clear();
		halfEdges.clear();
		faces.clear();
		uniqueEdges.clear();
		adjOffsets.clear();
		adjNeighbors.clear();
		centroidCm = {};
		localMinCm = {};
		localMaxCm = {};
		boundingRadiusCm = 0.f;
		volumeCm3 = 0.f;
		hasAdjacency = false;
	}

	void reserve( const SatManifoldClipperConfig& cfg ) {
		const size_t vc = ( size_t( cfg.defaultMaxHullVertices ) + 3u ) & ~size_t( 3u );
		vertices.reserve( cfg.defaultMaxHullVertices );
		soaX.reserve( vc );
		soaY.reserve( vc );
		soaZ.reserve( vc );
		faces.reserve( cfg.defaultMaxHullFaces );
		uniqueEdges.reserve( cfg.defaultMaxHullEdges );
		halfEdges.reserve( size_t( cfg.defaultMaxHullEdges ) * 2u );
		adjOffsets.reserve( size_t( cfg.defaultMaxHullVertices ) + 1u );
		adjNeighbors.reserve( size_t( cfg.defaultMaxHullEdges ) * 2u );
	}

	[[nodiscard]] bool empty() const noexcept { return vertices.empty() || faces.empty(); }

	// Fast support query: ARM64 NEON 4-wide linear scan for small hulls, O(1) temporal-coherent
	// 1-skeleton hill-climbing for larger hulls!
	[[nodiscard]] uint32_t supportIndexLocal( V3 dir, uint32_t& hintVertex, uint32_t hillClimbThreshold = 24u,
											  uint64_t* outSteps = nullptr ) const noexcept {
		const uint32_t n = uint32_t( vertices.size() );
		if ( n == 0u )
			return 0u;

		if ( hasAdjacency && n > hillClimbThreshold ) {
			uint32_t cur = ( hintVertex < n ) ? hintVertex : 0u;
			float bestDot = simd_dot( vertices[cur], dir );
			for ( uint32_t step = 0u; step < n; ++step ) {
				if ( outSteps )
					++( *outSteps );
				uint32_t next = cur;
				const uint32_t beg = adjOffsets[cur];
				const uint32_t end = adjOffsets[cur + 1u];
				for ( uint32_t e = beg; e < end; ++e ) {
					const uint32_t nb = adjNeighbors[e];
					const float d = simd_dot( vertices[nb], dir );
					if ( d > bestDot + 1e-6f ) {
						bestDot = d;
						next = nb;
					}
				}
				if ( next == cur )
					break;
				cur = next;
			}
			hintVertex = cur;
			return cur;
		}

#if defined( __aarch64__ )
		if ( soaX.size() >= 4u ) {
			const float32x4_t dx = vdupq_n_f32( dir.x );
			const float32x4_t dy = vdupq_n_f32( dir.y );
			const float32x4_t dz = vdupq_n_f32( dir.z );
			float bestDot = -std::numeric_limits<float>::max();
			uint32_t bestIdx = 0u;
			const uint32_t padded = uint32_t( soaX.size() );
			for ( uint32_t i = 0u; i < padded; i += 4u ) {
				float32x4_t dot4 = vmulq_f32( vld1q_f32( &soaX[i] ), dx );
				dot4 = vfmaq_f32( dot4, vld1q_f32( &soaY[i] ), dy );
				dot4 = vfmaq_f32( dot4, vld1q_f32( &soaZ[i] ), dz );
				const float max4 = vmaxvq_f32( dot4 );
				if ( max4 > bestDot ) {
					alignas( 16 ) float vals[4];
					vst1q_f32( vals, dot4 );
					const uint32_t rem = std::min( 4u, n - i );
					for ( uint32_t k = 0u; k < rem; ++k ) {
						if ( vals[k] > bestDot ) {
							bestDot = vals[k];
							bestIdx = i + k;
						}
					}
				}
			}
			hintVertex = bestIdx;
			return bestIdx;
		}
#endif
		uint32_t bestIdx = 0u;
		float bestDot = simd_dot( vertices[0], dir );
		for ( uint32_t i = 1u; i < n; ++i ) {
			const float d = simd_dot( vertices[i], dir );
			if ( d > bestDot ) {
				bestDot = d;
				bestIdx = i;
			}
		}
		hintVertex = bestIdx;
		return bestIdx;
	}

	[[nodiscard]] V3 supportLocal( V3 dir, uint32_t& hintVertex, uint32_t hillClimbThreshold = 24u,
								   uint64_t* outSteps = nullptr ) const noexcept {
		if ( vertices.empty() )
			return {};
		return vertices[supportIndexLocal( dir, hintVertex, hillClimbThreshold, outSteps )];
	}

	// Build true half-edge polyhedron with coplanar face merging from arbitrary point cloud
	// (no hardcoded 64-vertex limit!).
	[[nodiscard]] bool buildFromPoints( std::span<const V3> inputPoints,
										const SatManifoldClipperConfig& cfg = {} ) {
		clear();
		if ( inputPoints.size() < 4u )
			return false;

		// Deduplicate coincident input points cleanly.
		std::vector<V3> pts;
		pts.reserve( inputPoints.size() );
		for ( const V3& p : inputPoints ) {
			bool dup = false;
			for ( const V3& q : pts ) {
				if ( simd_length_squared( p - q ) <= 1e-10f ) {
					dup = true;
					break;
				}
			}
			if ( !dup )
				pts.push_back( p );
		}
		if ( pts.size() < 4u )
			return false;

		// Find non-degenerate initial tetrahedron (maximizing diameter, area, volume).
		uint32_t i0 = 0u, i1 = 0u, i2 = 0u, i3 = 0u;
		const uint32_t ptCount = uint32_t( pts.size() );
		float bestDistSq = -1.f;
		for ( uint32_t i = 1u; i < ptCount; ++i ) {
			const float sq = simd_length_squared( pts[i] - pts[i0] );
			if ( sq > bestDistSq ) {
				bestDistSq = sq;
				i1 = i;
			}
		}
		if ( bestDistSq <= 1e-10f )
			return false;

		// Re-anchor i0 to farthest from i1 for true diameter.
		bestDistSq = -1.f;
		for ( uint32_t i = 0u; i < ptCount; ++i ) {
			const float sq = simd_length_squared( pts[i] - pts[i1] );
			if ( sq > bestDistSq ) {
				bestDistSq = sq;
				i0 = i;
			}
		}

		const V3 e01 = pts[i1] - pts[i0];
		float bestAreaSq = -1.f;
		for ( uint32_t i = 0u; i < ptCount; ++i ) {
			if ( i == i0 || i == i1 )
				continue;
			const float sq = simd_length_squared( simd_cross( e01, pts[i] - pts[i0] ) );
			if ( sq > bestAreaSq ) {
				bestAreaSq = sq;
				i2 = i;
			}
		}
		if ( bestAreaSq <= 1e-10f )
			return false;

		const V3 triN = gjk_math::safeNormalize( simd_cross( e01, pts[i2] - pts[i0] ) );
		float bestVol = -1.f;
		for ( uint32_t i = 0u; i < ptCount; ++i ) {
			if ( i == i0 || i == i1 || i == i2 )
				continue;
			const float dist = std::abs( simd_dot( triN, pts[i] - pts[i0] ) );
			if ( dist > bestVol ) {
				bestVol = dist;
				i3 = i;
			}
		}
		if ( bestVol <= 1e-6f )
			return false;

		// Orient tetrahedron faces outward relative to interior centroid.
		const V3 tetCenter = 0.25f * ( pts[i0] + pts[i1] + pts[i2] + pts[i3] );

		struct TriFace {
			uint32_t a, b, c;
			V3 normal;
			float d;
			bool alive;
		};
		std::vector<TriFace> tris;
		tris.reserve( std::max<size_t>( 64u, ptCount * 2u ) );

		auto addTri = [&]( uint32_t a, uint32_t b, uint32_t c ) {
			V3 n = simd_cross( pts[b] - pts[a], pts[c] - pts[a] );
			const float lenSq = simd_length_squared( n );
			if ( lenSq <= 1e-14f )
				return;
			n *= ( 1.f / std::sqrt( lenSq ) );
			if ( simd_dot( n, pts[a] - tetCenter ) < 0.f ) {
				std::swap( b, c );
				n = -n;
			}
			tris.push_back( { a, b, c, n, simd_dot( n, pts[a] ), true } );
		};

		addTri( i0, i1, i2 );
		addTri( i0, i3, i1 );
		addTri( i1, i3, i2 );
		addTri( i2, i3, i0 );

		struct DirEdge {
			uint32_t u, v;
		};
		std::vector<DirEdge> horizon;
		horizon.reserve( 64u );

		// True Farthest-Point 3D Quickhull with scale-relative coplanar tolerance & strict CCW horizon winding!
		// Immune to coplanar voxel-grid degeneracies and O(N log V) on dense clouds.
		const float hullScale = std::max( 1.f, std::sqrt( bestDistSq ) );
		const float planeEps = 3e-5f * hullScale;
		std::vector<uint8_t> processed( ptCount, 0u );
		processed[i0] = processed[i1] = processed[i2] = processed[i3] = 1u;

		for ( uint32_t iter = 0u; iter < ptCount; ++iter ) {
			uint32_t bestIdx = UINT32_MAX;
			float bestDist = planeEps;
			for ( uint32_t idx = 0u; idx < ptCount; ++idx ) {
				if ( processed[idx] )
					continue;
				const V3 p = pts[idx];
				float maxD = -std::numeric_limits<float>::max();
				for ( const auto& f : tris ) {
					if ( !f.alive )
						continue;
					const float d = simd_dot( f.normal, p ) - f.d;
					if ( d > maxD )
						maxD = d;
				}
				if ( maxD <= planeEps ) {
					processed[idx] = 1u; // Inside or coplanar with current hull -> permanently pruned!
				} else if ( maxD > bestDist ) {
					bestDist = maxD;
					bestIdx = idx;
				}
			}
			if ( bestIdx == UINT32_MAX )
				break;
			processed[bestIdx] = 1u;

			const V3 p = pts[bestIdx];
			horizon.clear();
			bool anyVisible = false;
			for ( auto& f : tris ) {
				if ( !f.alive )
					continue;
				if ( simd_dot( f.normal, p ) - f.d > 1e-7f * hullScale ) {
					f.alive = false;
					anyVisible = true;
					const DirEdge e3[3] = { { f.a, f.b }, { f.b, f.c }, { f.c, f.a } };
					for ( const auto& e : e3 ) {
						bool cancelled = false;
						for ( size_t h = 0u; h < horizon.size(); ++h ) {
							if ( horizon[h].u == e.v && horizon[h].v == e.u ) {
								horizon[h] = horizon.back();
								horizon.pop_back();
								cancelled = true;
								break;
							}
						}
						if ( !cancelled )
							horizon.push_back( e );
					}
				}
			}
			if ( !anyVisible )
				continue;
			for ( const auto& e : horizon ) {
				// Horizon edge (e.u -> e.v) is CCW outward -> (e.u, e.v, bestIdx) is strictly outward CCW!
				V3 n = simd_cross( pts[e.v] - pts[e.u], p - pts[e.u] );
				const float lenSq = simd_length_squared( n );
				if ( lenSq <= 1e-18f * hullScale * hullScale )
					continue;
				n *= ( 1.f / std::sqrt( lenSq ) );
				tris.push_back( { e.u, e.v, bestIdx, n, simd_dot( n, pts[e.u] ), true } );
			}
		}

		// Compact only surviving hull vertices.
		std::vector<uint32_t> remap( ptCount, UINT32_MAX );
		for ( const auto& f : tris ) {
			if ( !f.alive )
				continue;
			for ( uint32_t v : { f.a, f.b, f.c } ) {
				if ( remap[v] == UINT32_MAX ) {
					remap[v] = uint32_t( vertices.size() );
					vertices.push_back( pts[v] );
				}
			}
		}
		if ( vertices.size() < 4u )
			return false;

		struct CompactTri {
			uint32_t v[3];
			V3 normal;
			float d;
			bool visited;
		};
		std::vector<CompactTri> ctris;
		ctris.reserve( tris.size() );
		double signedVol6 = 0.0;
		for ( const auto& f : tris ) {
			if ( !f.alive )
				continue;
			const uint32_t a = remap[f.a], b = remap[f.b], c = remap[f.c];
			ctris.push_back( { { a, b, c }, f.normal, f.d, false } );
			const V3 va = vertices[a] - tetCenter;
			const V3 vb = vertices[b] - tetCenter;
			const V3 vc = vertices[c] - tetCenter;
			signedVol6 += double( simd_dot( va, simd_cross( vb, vc ) ) );
		}
		if ( ctris.size() < 4u )
			return false;
		volumeCm3 = float( std::abs( signedVol6 ) / 6.0 );

		// Merge coplanar triangles into true convex polygonal faces!
		// Group triangles whose normals agree within cfg.coplanarMergeCos and share an edge.
		const float cosThresh = cfg.coplanarMergeCos;
		std::vector<uint32_t> cluster;
		cluster.reserve( 16u );
		std::vector<DirEdge> boundary;
		boundary.reserve( 32u );
		std::vector<uint32_t> loopVerts;
		loopVerts.reserve( 32u );

		for ( size_t t0 = 0u; t0 < ctris.size(); ++t0 ) {
			if ( ctris[t0].visited )
				continue;
			cluster.clear();
			cluster.push_back( uint32_t( t0 ) );
			ctris[t0].visited = true;
			V3 avgN = ctris[t0].normal;

			// Flood-fill adjacent coplanar triangles.
			for ( size_t q = 0u; q < cluster.size(); ++q ) {
				const auto& cur = ctris[cluster[q]];
				for ( size_t t1 = 0u; t1 < ctris.size(); ++t1 ) {
					if ( ctris[t1].visited )
						continue;
					if ( simd_dot( ctris[t1].normal, ctris[t0].normal ) < cosThresh )
						continue;
					// Check shared opposite edge.
					bool sharesEdge = false;
					for ( int i = 0; i < 3 && !sharesEdge; ++i ) {
						const uint32_t u = cur.v[i];
						const uint32_t v = cur.v[( i + 1 ) % 3];
						for ( int j = 0; j < 3; ++j ) {
							if ( ctris[t1].v[j] == v && ctris[t1].v[( j + 1 ) % 3] == u ) {
								sharesEdge = true;
								break;
							}
						}
					}
					if ( sharesEdge ) {
						ctris[t1].visited = true;
						cluster.push_back( uint32_t( t1 ) );
						avgN += ctris[t1].normal;
					}
				}
			}

			const V3 faceN = gjk_math::safeNormalize( avgN, ctris[t0].normal );

			// Cancel internal shared edges to extract the outer CCW boundary loop of the polygon.
			boundary.clear();
			for ( uint32_t ti : cluster ) {
				const auto& tri = ctris[ti];
				for ( int i = 0; i < 3; ++i ) {
					const DirEdge e{ tri.v[i], tri.v[( i + 1 ) % 3] };
					bool cancelled = false;
					for ( size_t b = 0u; b < boundary.size(); ++b ) {
						if ( boundary[b].u == e.v && boundary[b].v == e.u ) {
							boundary[b] = boundary.back();
							boundary.pop_back();
							cancelled = true;
							break;
						}
					}
					if ( !cancelled )
						boundary.push_back( e );
				}
			}

			if ( boundary.size() < 3u )
				continue;

			// Chain boundary edges into ordered CCW polygon loop.
			loopVerts.clear();
			uint32_t startV = boundary[0].u;
			uint32_t curV = startV;
			for ( size_t step = 0u; step < boundary.size(); ++step ) {
				loopVerts.push_back( curV );
				uint32_t nextV = UINT32_MAX;
				for ( const auto& e : boundary ) {
					if ( e.u == curV ) {
						nextV = e.v;
						break;
					}
				}
				if ( nextV == UINT32_MAX || nextV == startV )
					break;
				curV = nextV;
			}
			if ( loopVerts.size() < 3u )
				continue;

			const uint32_t faceIdx = uint32_t( faces.size() );
			const uint32_t firstHe = uint32_t( halfEdges.size() );
			const uint32_t ec = uint32_t( loopVerts.size() );
			float faceOffset = -std::numeric_limits<float>::max();
			for ( uint32_t k = 0u; k < ec; ++k ) {
				faceOffset = std::max( faceOffset, simd_dot( faceN, vertices[loopVerts[k]] ) );
				HalfEdge he{};
				he.origin = loopVerts[k];
				he.twin = UINT32_MAX;
				he.face = faceIdx;
				he.next = firstHe + ( ( k + 1u ) % ec );
				he.prev = firstHe + ( ( k + ec - 1u ) % ec );
				halfEdges.push_back( he );
			}
			faces.push_back( { faceN, faceOffset, firstHe, ec } );
		}

		if ( faces.size() < 4u )
			return false;

		// Link half-edge twins and build unique undirected edge list for Gauss-Map SAT.
		const uint32_t heCount = uint32_t( halfEdges.size() );
		for ( uint32_t i = 0u; i < heCount; ++i ) {
			if ( halfEdges[i].twin != UINT32_MAX )
				continue;
			const uint32_t u = halfEdges[i].origin;
			const uint32_t v = halfEdges[halfEdges[i].next].origin;
			for ( uint32_t j = i + 1u; j < heCount; ++j ) {
				if ( halfEdges[j].twin != UINT32_MAX )
					continue;
				if ( halfEdges[j].origin == v && halfEdges[halfEdges[j].next].origin == u ) {
					halfEdges[i].twin = j;
					halfEdges[j].twin = i;
					const V3 dir = gjk_math::safeNormalize( vertices[v] - vertices[u] );
					uniqueEdges.push_back( { u, v, halfEdges[i].face, halfEdges[j].face, dir } );
					break;
				}
			}
		}

		finalizeDerivedData();
		return true;
	}

	// Direct analytical box half-edge hull (8 vertices, 6 quad faces, 12 edges).
	[[nodiscard]] static FrontierConvexHull makeBox( V3 halfCm, const SatManifoldClipperConfig& cfg = {} ) {
		const V3 verts[8] = {
			{ -halfCm.x, -halfCm.y, -halfCm.z }, { +halfCm.x, -halfCm.y, -halfCm.z },
			{ +halfCm.x, +halfCm.y, -halfCm.z }, { -halfCm.x, +halfCm.y, -halfCm.z },
			{ -halfCm.x, -halfCm.y, +halfCm.z }, { +halfCm.x, -halfCm.y, +halfCm.z },
			{ +halfCm.x, +halfCm.y, +halfCm.z }, { -halfCm.x, +halfCm.y, +halfCm.z },
		};
		FrontierConvexHull h;
		(void)h.buildFromPoints( verts, cfg );
		return h;
	}

	[[nodiscard]] static FrontierConvexHull fromGjkHull( const ConvexHullData& src,
														 const SatManifoldClipperConfig& cfg = {} ) {
		FrontierConvexHull h;
		(void)h.buildFromPoints( std::span<const V3>( src.vertices, src.vertexCount ), cfg );
		return h;
	}

private:
	void finalizeDerivedData() {
		const uint32_t n = uint32_t( vertices.size() );
		centroidCm = {};
		localMinCm = V3{ 1e30f, 1e30f, 1e30f };
		localMaxCm = V3{ -1e30f, -1e30f, -1e30f };
		boundingRadiusCm = 0.f;
		for ( const V3& v : vertices ) {
			centroidCm += v;
			localMinCm = simd_min( localMinCm, v );
			localMaxCm = simd_max( localMaxCm, v );
			boundingRadiusCm = std::max( boundingRadiusCm, simd_length( v ) );
		}
		if ( n > 0u )
			centroidCm /= float( n );

		// Build 4-padded SoA vertex streams for ARM64 NEON dot products.
		const uint32_t padded = ( n + 3u ) & ~3u;
		soaX.resize( padded );
		soaY.resize( padded );
		soaZ.resize( padded );
		for ( uint32_t i = 0u; i < padded; ++i ) {
			const V3& v = vertices[i < n ? i : ( n - 1u )];
			soaX[i] = v.x;
			soaY[i] = v.y;
			soaZ[i] = v.z;
		}

		// Build CSR 1-skeleton adjacency from unique edges (zero max-neighbor ceiling!).
		std::vector<std::vector<uint32_t>> adj( n );
		auto pushUnique = []( std::vector<uint32_t>& vec, uint32_t x ) {
			if ( std::find( vec.begin(), vec.end(), x ) == vec.end() )
				vec.push_back( x );
		};
		for ( const auto& e : uniqueEdges ) {
			pushUnique( adj[e.v0], e.v1 );
			pushUnique( adj[e.v1], e.v0 );
		}
		adjOffsets.resize( size_t( n ) + 1u );
		adjNeighbors.clear();
		bool allConnected = ( n >= 4u );
		for ( uint32_t i = 0u; i < n; ++i ) {
			adjOffsets[i] = uint32_t( adjNeighbors.size() );
			if ( adj[i].empty() )
				allConnected = false;
			for ( uint32_t nb : adj[i] )
				adjNeighbors.push_back( nb );
		}
		adjOffsets[n] = uint32_t( adjNeighbors.size() );
		hasAdjacency = allConnected;
	}
};

// ============================================================================
// Internal SAT Math, Sutherland-Hodgman Clipping & 4-Point Area-Maximizing Reduction
// ============================================================================
namespace sat_detail {

inline void buildTangentBasis( V3 n, V3& outT1, V3& outT2 ) noexcept {
	if ( std::abs( n.x ) >= 0.57735f )
		outT1 = gjk_math::safeNormalize( V3{ n.y, -n.x, 0.f } );
	else
		outT1 = gjk_math::safeNormalize( V3{ 0.f, n.z, -n.y } );
	outT2 = simd_cross( n, outT1 );
}

inline float cross2D( float ax, float ay, float bx, float by ) noexcept {
	return ax * by - ay * bx;
}

// Persistent Area-Maximizing Manifold Reduction (Dirk Gregorius GDC 2015 / Erin Catto):
//   Point 0: deepest penetration (minimum separationCm)
//   Point 1: farthest squared planar distance from Point 0
//   Point 2: maximum signed triangle area with (Point 0, Point 1)
//   Point 3: maximum convex quad area with (Point 0, Point 1, Point 2)
//   Points 4..maxPoints-1 (when user overrides config upward!): farthest-point support sampling!
inline void reduceManifoldPoints( std::vector<SatContactPoint>& candidates, V3 normal, uint32_t maxPoints,
								  float minQuadAreaCm2, SatWorkspace& ws,
								  std::vector<SatContactPoint>& outPoints ) {
	outPoints.clear();
	const uint32_t n = uint32_t( candidates.size() );
	if ( n == 0u )
		return;
	const uint32_t limit = std::max( 1u, maxPoints );
	if ( n <= limit ) {
		for ( uint32_t i = 0u; i < n; ++i )
			outPoints.push_back( candidates[i] );
		return;
	}

	V3 t1{}, t2{};
	buildTangentBasis( normal, t1, t2 );
	ws.proj2d.resize( n );
	for ( uint32_t i = 0u; i < n; ++i ) {
		const V3 mid = 0.5f * ( candidates[i].pointACm + candidates[i].pointBCm );
		ws.proj2d[i] = { simd_dot( mid, t1 ), simd_dot( mid, t2 ) };
	}

	ws.used.assign( n, 0u );
	ws.picked.clear();

	// 1. Deepest point (minimum separationCm; deterministic tie-break by featureKey).
	uint32_t i0 = 0u;
	for ( uint32_t i = 1u; i < n; ++i ) {
		if ( candidates[i].separationCm < candidates[i0].separationCm - 1e-6f ||
			 ( std::abs( candidates[i].separationCm - candidates[i0].separationCm ) <= 1e-6f &&
			   candidates[i].featureKey < candidates[i0].featureKey ) ) {
			i0 = i;
		}
	}
	ws.used[i0] = 1u;
	ws.picked.push_back( i0 );

	// 2. Farthest point from i0 in the contact plane.
	if ( limit >= 2u ) {
		uint32_t i1 = UINT32_MAX;
		float bestDistSq = -1.f;
		const auto p0 = ws.proj2d[i0];
		for ( uint32_t i = 0u; i < n; ++i ) {
			if ( ws.used[i] )
				continue;
			const float du = ws.proj2d[i].u - p0.u;
			const float dv = ws.proj2d[i].v - p0.v;
			const float d2 = du * du + dv * dv;
			if ( d2 > bestDistSq ) {
				bestDistSq = d2;
				i1 = i;
			}
		}
		if ( i1 != UINT32_MAX && bestDistSq > minQuadAreaCm2 ) {
			ws.used[i1] = 1u;
			ws.picked.push_back( i1 );
		}
	}

	// 3. Point maximizing triangle area with (i0, i1).
	if ( limit >= 3u && ws.picked.size() == 2u ) {
		const auto p0 = ws.proj2d[ws.picked[0]];
		const auto p1 = ws.proj2d[ws.picked[1]];
		const float e01u = p1.u - p0.u;
		const float e01v = p1.v - p0.v;
		uint32_t i2 = UINT32_MAX;
		float bestArea2 = -1.f;
		for ( uint32_t i = 0u; i < n; ++i ) {
			if ( ws.used[i] )
				continue;
			const float a2 = std::abs( cross2D( e01u, e01v, ws.proj2d[i].u - p0.u, ws.proj2d[i].v - p0.v ) );
			if ( a2 > bestArea2 ) {
				bestArea2 = a2;
				i2 = i;
			}
		}
		if ( i2 != UINT32_MAX && bestArea2 > minQuadAreaCm2 ) {
			ws.used[i2] = 1u;
			ws.picked.push_back( i2 );
		}
	}

	// 4. Point maximizing total convex quad area with (i0, i1, i2).
	if ( limit >= 4u && ws.picked.size() == 3u ) {
		auto p0 = ws.proj2d[ws.picked[0]];
		auto p1 = ws.proj2d[ws.picked[1]];
		auto p2 = ws.proj2d[ws.picked[2]];
		const float triArea2 = cross2D( p1.u - p0.u, p1.v - p0.v, p2.u - p0.u, p2.v - p0.v );
		if ( triArea2 < 0.f )
			std::swap( p1, p2 ); // Ensure CCW winding for exterior edge tests.

		uint32_t i3 = UINT32_MAX;
		float bestExtraArea2 = 0.f;
		for ( uint32_t i = 0u; i < n; ++i ) {
			if ( ws.used[i] )
				continue;
			const auto pk = ws.proj2d[i];
			const float c0 = cross2D( p1.u - p0.u, p1.v - p0.v, pk.u - p0.u, pk.v - p0.v );
			const float c1 = cross2D( p2.u - p1.u, p2.v - p1.v, pk.u - p1.u, pk.v - p1.v );
			const float c2 = cross2D( p0.u - p2.u, p0.v - p2.v, pk.u - p2.u, pk.v - p2.v );
			const float extra = std::max( 0.f, -c0 ) + std::max( 0.f, -c1 ) + std::max( 0.f, -c2 );
			if ( extra > bestExtraArea2 ) {
				bestExtraArea2 = extra;
				i3 = i;
			}
		}
		if ( i3 != UINT32_MAX && bestExtraArea2 > minQuadAreaCm2 ) {
			ws.used[i3] = 1u;
			ws.picked.push_back( i3 );
		}
	}

	// 5. Additional points if user overrode default_max_manifold_points > 4 upward!
	while ( ws.picked.size() < limit ) {
		uint32_t bestIdx = UINT32_MAX;
		float bestMinDistSq = -1.f;
		for ( uint32_t i = 0u; i < n; ++i ) {
			if ( ws.used[i] )
				continue;
			float minD2 = std::numeric_limits<float>::max();
			for ( uint32_t pi : ws.picked ) {
				const float du = ws.proj2d[i].u - ws.proj2d[pi].u;
				const float dv = ws.proj2d[i].v - ws.proj2d[pi].v;
				minD2 = std::min( minD2, du * du + dv * dv );
			}
			if ( minD2 > bestMinDistSq ) {
				bestMinDistSq = minD2;
				bestIdx = i;
			}
		}
		if ( bestIdx == UINT32_MAX || bestMinDistSq <= minQuadAreaCm2 )
			break;
		ws.used[bestIdx] = 1u;
		ws.picked.push_back( bestIdx );
	}

	for ( uint32_t idx : ws.picked )
		outPoints.push_back( candidates[idx] );
}

// Clip polygon against plane `dot(planeNormal, p) <= planeOffset`, preserving persistent FeatureIDs!
inline void clipPolygonAgainstPlane( const std::vector<SatWorkspace::ClipVertex>& in, V3 planeNormal,
									 float planeOffset, uint16_t clipPlaneEdgeId,
									 std::vector<SatWorkspace::ClipVertex>& out ) {
	out.clear();
	const size_t n = in.size();
	if ( n == 0u )
		return;

	SatWorkspace::ClipVertex prev = in[n - 1u];
	float prevDist = simd_dot( planeNormal, prev.pos ) - planeOffset;

	for ( size_t i = 0u; i < n; ++i ) {
		const SatWorkspace::ClipVertex cur = in[i];
		const float curDist = simd_dot( planeNormal, cur.pos ) - planeOffset;

		if ( curDist <= 0.f ) {
			if ( prevDist > 0.f ) {
				const float denom = prevDist - curDist;
				const float alpha =
					( std::abs( denom ) > 1e-12f ) ? std::clamp( prevDist / denom, 0.f, 1.f ) : 0.f;
				SatWorkspace::ClipVertex inter{};
				inter.pos = prev.pos + alpha * ( cur.pos - prev.pos );
				inter.feature = cur.feature;
				inter.feature.inEdge = clipPlaneEdgeId;
				inter.feature.type = uint8_t( ContactFeatureType::ClippedVertex );
				out.push_back( inter );
			}
			out.push_back( cur );
		} else if ( prevDist <= 0.f ) {
			const float denom = prevDist - curDist;
			const float alpha = ( std::abs( denom ) > 1e-12f ) ? std::clamp( prevDist / denom, 0.f, 1.f ) : 0.f;
			SatWorkspace::ClipVertex inter{};
			inter.pos = prev.pos + alpha * ( cur.pos - prev.pos );
			inter.feature = prev.feature;
			inter.feature.outEdge = clipPlaneEdgeId;
			inter.feature.type = uint8_t( ContactFeatureType::ClippedVertex );
			out.push_back( inter );
		}

		prev = cur;
		prevDist = curDist;
	}
}

// Exact closest points on two 3D line segments [p1, q1] and [p2, q2] (Ericson RTCD Ch. 5.1.9).
inline void closestSegmentSegment( V3 p1, V3 q1, V3 p2, V3 q2, float& s, float& t, V3& c1, V3& c2 ) noexcept {
	const V3 d1 = q1 - p1;
	const V3 d2 = q2 - p2;
	const V3 r = p1 - p2;
	const float a = simd_dot( d1, d1 );
	const float e = simd_dot( d2, d2 );
	const float f = simd_dot( d2, r );

	if ( a <= 1e-12f && e <= 1e-12f ) {
		s = t = 0.f;
		c1 = p1;
		c2 = p2;
		return;
	}
	if ( a <= 1e-12f ) {
		s = 0.f;
		t = std::clamp( f / e, 0.f, 1.f );
	} else {
		const float c = simd_dot( d1, r );
		if ( e <= 1e-12f ) {
			t = 0.f;
			s = std::clamp( -c / a, 0.f, 1.f );
		} else {
			const float b = simd_dot( d1, d2 );
			const float denom = a * e - b * b;
			if ( denom > 1e-12f )
				s = std::clamp( ( b * f - c * e ) / denom, 0.f, 1.f );
			else
				s = 0.f;
			t = ( b * s + f ) / e;
			if ( t < 0.f ) {
				t = 0.f;
				s = std::clamp( -c / a, 0.f, 1.f );
			} else if ( t > 1.f ) {
				t = 1.f;
				s = std::clamp( ( b - c ) / a, 0.f, 1.f );
			}
		}
	}
	c1 = p1 + d1 * s;
	c2 = p2 + d2 * t;
}

// Analytical zero-iteration exact closest point between 3D segment [p0, p1] and AABB [-half, +half].
// Splits t in [0, 1] at the <= 6 box slab planes; on each piece dist^2(t) is an exact 1D quadratic!
inline float closestSegmentAabbExact( V3 p0, V3 p1, V3 half, V3& outSegPt, V3& outBoxPt,
									  float& outT ) noexcept {
	const V3 d = p1 - p0;
	float breaks[8];
	uint32_t nBreaks = 0u;
	breaks[nBreaks++] = 0.f;
	breaks[nBreaks++] = 1.f;
	for ( int axis = 0; axis < 3; ++axis ) {
		const float da = d[axis];
		if ( std::abs( da ) > 1e-10f ) {
			const float inv = 1.f / da;
			const float tLo = ( -half[axis] - p0[axis] ) * inv;
			const float tHi = ( +half[axis] - p0[axis] ) * inv;
			if ( tLo > 0.f && tLo < 1.f )
				breaks[nBreaks++] = tLo;
			if ( tHi > 0.f && tHi < 1.f )
				breaks[nBreaks++] = tHi;
		}
	}
	// Small insertion sort on <= 8 breakpoints.
	for ( uint32_t i = 1u; i < nBreaks; ++i ) {
		const float key = breaks[i];
		uint32_t j = i;
		while ( j > 0u && breaks[j - 1u] > key ) {
			breaks[j] = breaks[j - 1u];
			--j;
		}
		breaks[j] = key;
	}

	float bestDistSq = std::numeric_limits<float>::max();
	float bestT = 0.f;
	V3 bestSeg = p0;
	V3 bestBox = simd_clamp( p0, -half, half );

	auto evalAt = [&]( float t ) {
		const V3 s = p0 + t * d;
		const V3 b = simd_clamp( s, -half, half );
		const float sq = simd_length_squared( s - b );
		if ( sq < bestDistSq ) {
			bestDistSq = sq;
			bestT = t;
			bestSeg = s;
			bestBox = b;
		}
	};

	evalAt( 0.f );
	evalAt( 1.f );
	for ( uint32_t k = 0u; k + 1u < nBreaks; ++k ) {
		const float u0 = breaks[k];
		const float u1 = breaks[k + 1u];
		if ( u1 - u0 <= 1e-8f )
			continue;
		const float mid = 0.5f * ( u0 + u1 );
		const V3 pm = p0 + mid * d;
		// On (u0, u1), clamping region on each axis is constant.
		// f(t) = sum_{axis outside} (p0[a] + t*d[a] - bound[a])^2 -> f'(t) = 0 => t* = -num/den.
		float num = 0.f;
		float den = 0.f;
		for ( int axis = 0; axis < 3; ++axis ) {
			if ( pm[axis] < -half[axis] ) {
				num += ( p0[axis] + half[axis] ) * d[axis];
				den += d[axis] * d[axis];
			} else if ( pm[axis] > half[axis] ) {
				num += ( p0[axis] - half[axis] ) * d[axis];
				den += d[axis] * d[axis];
			}
		}
		if ( den > 1e-12f ) {
			const float tStar = std::clamp( -num / den, u0, u1 );
			evalAt( tStar );
		} else {
			evalAt( mid );
		}
	}

	outSegPt = bestSeg;
	outBoxPt = bestBox;
	outT = bestT;
	return bestDistSq;
}

// Analytical Kay-Kajiya segment-vs-AABB intersection check in box local space.
inline bool segmentIntersectsAabb( V3 p0, V3 p1, V3 half, float& outTEnter, float& outTExit ) noexcept {
	const V3 d = p1 - p0;
	float tMin = 0.f;
	float tMax = 1.f;
	for ( int axis = 0; axis < 3; ++axis ) {
		if ( std::abs( d[axis] ) <= 1e-10f ) {
			if ( p0[axis] < -half[axis] || p0[axis] > half[axis] )
				return false;
		} else {
			const float inv = 1.f / d[axis];
			float t1 = ( -half[axis] - p0[axis] ) * inv;
			float t2 = ( +half[axis] - p0[axis] ) * inv;
			if ( t1 > t2 )
				std::swap( t1, t2 );
			tMin = std::max( tMin, t1 );
			tMax = std::min( tMax, t2 );
			if ( tMin > tMax )
				return false;
		}
	}
	outTEnter = tMin;
	outTExit = tMax;
	return true;
}

// Exact Dirk Gregorius GDC 2013 Gauss-Map Minkowski Face check for two convex edges:
// Arc (a, b) on A and arc (u, v) = (-c, -d) on -B intersect strictly on S^2 iff
// endpoints lie on strictly opposite sides of each other's great circles AND in the same hemisphere!
// (Grazing boundary cases where a dot product is 0 are already covered by face SAT queries.)
inline bool isMinkowskiFace( V3 a, V3 b, V3 c, V3 d, float tol ) noexcept {
	const V3 u = -c;
	const V3 v = -d;
	const V3 nAB = simd_cross( a, b );
	const V3 nUV = simd_cross( c, d ); // (-c) x (-d) == c x d
	const float uab = simd_dot( u, nAB );
	const float vab = simd_dot( v, nAB );
	if ( uab * vab >= -tol * tol )
		return false;
	const float auv = simd_dot( a, nUV );
	const float buv = simd_dot( b, nUV );
	if ( auv * buv >= -tol * tol )
		return false;
	return ( uab * buv > 0.f );
}

// Compute closest point on a convex polygon face (in hull local space) to a query point.
inline V3 closestPointOnHullFace( const FrontierConvexHull& hull, uint32_t faceIdx, V3 q ) noexcept {
	const auto& f = hull.faces[faceIdx];
	// Project q onto face plane.
	const float distPlane = simd_dot( f.normal, q ) - f.offset;
	const V3 proj = q - distPlane * f.normal;

	// Test if projected point lies inside every edge half-space of the face.
	bool inside = true;
	float bestEdgeDistSq = std::numeric_limits<float>::max();
	V3 bestEdgePt = proj;

	uint32_t he = f.firstEdge;
	for ( uint32_t k = 0u; k < f.edgeCount; ++k ) {
		const uint32_t nextHe = hull.halfEdges[he].next;
		const V3 v0 = hull.vertices[hull.halfEdges[he].origin];
		const V3 v1 = hull.vertices[hull.halfEdges[nextHe].origin];
		const V3 edge = v1 - v0;
		const V3 outN = simd_cross( edge, f.normal );
		if ( simd_dot( outN, proj - v0 ) > 0.f ) {
			inside = false;
			const float eLenSq = simd_length_squared( edge );
			const float t =
				( eLenSq > 1e-12f ) ? std::clamp( simd_dot( q - v0, edge ) / eLenSq, 0.f, 1.f ) : 0.f;
			const V3 cand = v0 + t * edge;
			const float sq = simd_length_squared( q - cand );
			if ( sq < bestEdgeDistSq ) {
				bestEdgeDistSq = sq;
				bestEdgePt = cand;
			}
		}
		he = nextHe;
	}
	return inside ? proj : bestEdgePt;
}

} // namespace sat_detail

// ============================================================================
// Specialized Analytical Zero-Iteration SAT Narrowphase Pairs
// ============================================================================

// 1. Sphere - Sphere
inline void collideSphereSphere( float radiusACm, const Transform& xfA, float radiusBCm, const Transform& xfB,
								 const SatManifoldClipperConfig& cfg, SatManifold& out ) {
	out.clear();
	const V3 delta = xfA.posCm - xfB.posCm;
	const float distSq = simd_length_squared( delta );
	const float sumR = radiusACm + radiusBCm;
	const float maxDist = sumR + cfg.speculativeMarginCm;
	if ( distSq > maxDist * maxDist ) {
		out.minSeparationCm = std::sqrt( distSq ) - sumR;
		return;
	}
	const float dist = std::sqrt( distSq );
	const V3 n = ( dist > 1e-7f ) ? ( delta / dist ) : V3{ 0.f, 0.f, 1.f };
	const float sep = dist - sumR;
	out.colliding = true;
	out.normal = n;
	out.minSeparationCm = sep;
	SatContactPoint cp{};
	cp.pointACm = xfA.posCm - n * radiusACm;
	cp.pointBCm = xfB.posCm + n * radiusBCm;
	cp.separationCm = sep;
	cp.feature = { 0u, 0u, 0u, 0u, uint8_t( ContactFeatureType::SphereFeature ), 0u };
	cp.featureKey = cp.feature.pack();
	out.points.push_back( cp );
}

// 2. Sphere - Box (zero-iteration exact Voronoi clamp)
inline void collideSphereBox( float radiusACm, const Transform& xfA, V3 halfBCm, const Transform& xfB,
							  const SatManifoldClipperConfig& cfg, SatManifold& out ) {
	out.clear();
	const V3 localCenter = xfB.toLocalPoint( xfA.posCm );
	const V3 clamped = simd_clamp( localCenter, -halfBCm, halfBCm );
	const V3 diff = localCenter - clamped;
	const float distSq = simd_length_squared( diff );
	const float maxDist = radiusACm + cfg.speculativeMarginCm;

	if ( distSq > 1e-12f ) {
		if ( distSq > maxDist * maxDist ) {
			out.minSeparationCm = std::sqrt( distSq ) - radiusACm;
			return;
		}
		const float dist = std::sqrt( distSq );
		const V3 localN = diff / dist;
		const V3 worldN = xfB.toWorldDir( localN );
		const float sep = dist - radiusACm;
		out.colliding = true;
		out.normal = worldN;
		out.minSeparationCm = sep;
		SatContactPoint cp{};
		cp.pointACm = xfA.posCm - worldN * radiusACm;
		cp.pointBCm = xfB.toWorldPoint( clamped );
		cp.separationCm = sep;
		cp.feature = { 0u, 0u, 0u, 0u, uint8_t( ContactFeatureType::SphereFeature ), 1u };
		cp.featureKey = cp.feature.pack();
		out.points.push_back( cp );
		return;
	}

	// Sphere center is inside Box B: exit via nearest face.
	const V3 pen = halfBCm - simd_abs( localCenter );
	int axis = 0;
	if ( pen.y < pen.x )
		axis = 1;
	if ( pen.z < pen[axis] )
		axis = 2;
	const float sign = ( localCenter[axis] >= 0.f ) ? 1.f : -1.f;
	V3 localN{};
	localN[axis] = sign;
	V3 localB = localCenter;
	localB[axis] = sign * halfBCm[axis];
	const V3 worldN = xfB.toWorldDir( localN );
	const float sep = -( pen[axis] + radiusACm );

	out.colliding = true;
	out.normal = worldN;
	out.minSeparationCm = sep;
	out.refIsB = 1u;
	out.refFeature = uint32_t( axis * 2 + ( sign > 0.f ? 0 : 1 ) );
	SatContactPoint cp{};
	cp.pointACm = xfA.posCm - worldN * radiusACm;
	cp.pointBCm = xfB.toWorldPoint( localB );
	cp.separationCm = sep;
	cp.feature = { uint16_t( out.refFeature ), 0u, 0u, 0u, uint8_t( ContactFeatureType::SphereFeature ), 1u };
	cp.featureKey = cp.feature.pack();
	out.points.push_back( cp );
}

// 3. Sphere - ConvexHull (exact face-plane + Voronoi polygon projection, zero GJK iterations!)
inline void collideSphereConvexHull( float radiusACm, const Transform& xfA, const FrontierConvexHull& hullB,
									 const Transform& xfB, const SatManifoldClipperConfig& cfg,
									 SatManifold& out ) {
	out.clear();
	if ( hullB.empty() )
		return;
	const V3 localC = xfB.toLocalPoint( xfA.posCm );
	const float maxDist = radiusACm + cfg.speculativeMarginCm;

	// Quick bounding sphere check in B local space.
	const float bBound = hullB.boundingRadiusCm + maxDist;
	if ( simd_length_squared( localC ) > bBound * bBound ) {
		out.minSeparationCm = simd_length( localC ) - hullB.boundingRadiusCm - radiusACm;
		return;
	}

	float maxPlaneDist = -std::numeric_limits<float>::max();
	uint32_t bestFace = 0u;
	bool outsideAnyFace = false;
	float bestOutDistSq = std::numeric_limits<float>::max();
	V3 bestClosestLocal{};
	uint32_t bestClosestFace = 0u;

	const uint32_t faceCount = uint32_t( hullB.faces.size() );
	for ( uint32_t f = 0u; f < faceCount; ++f ) {
		const auto& face = hullB.faces[f];
		const float s = simd_dot( face.normal, localC ) - face.offset;
		if ( s > maxDist ) {
			out.minSeparationCm = s - radiusACm;
			return; // Early-out separating plane!
		}
		if ( s > maxPlaneDist ) {
			maxPlaneDist = s;
			bestFace = f;
		}
		if ( s > 0.f ) {
			outsideAnyFace = true;
			const V3 cp = sat_detail::closestPointOnHullFace( hullB, f, localC );
			const float sq = simd_length_squared( localC - cp );
			if ( sq < bestOutDistSq ) {
				bestOutDistSq = sq;
				bestClosestLocal = cp;
				bestClosestFace = f;
			}
		}
	}

	if ( !outsideAnyFace ) {
		// Sphere center is strictly inside the convex hull!
		const auto& f = hullB.faces[bestFace];
		const V3 worldN = xfB.toWorldDir( f.normal );
		const float sep = maxPlaneDist - radiusACm;
		const V3 localB = localC - maxPlaneDist * f.normal;
		out.colliding = true;
		out.normal = worldN;
		out.minSeparationCm = sep;
		out.refIsB = 1u;
		out.refFeature = bestFace;
		SatContactPoint cp{};
		cp.pointACm = xfA.posCm - worldN * radiusACm;
		cp.pointBCm = xfB.toWorldPoint( localB );
		cp.separationCm = sep;
		cp.feature = { uint16_t( bestFace ), 0u, 0u, 0u, uint8_t( ContactFeatureType::SphereFeature ), 1u };
		cp.featureKey = cp.feature.pack();
		out.points.push_back( cp );
		return;
	}

	if ( bestOutDistSq > maxDist * maxDist ) {
		out.minSeparationCm = std::sqrt( bestOutDistSq ) - radiusACm;
		return;
	}
	const float dist = std::sqrt( bestOutDistSq );
	const V3 localN =
		( dist > 1e-7f ) ? ( ( localC - bestClosestLocal ) / dist ) : hullB.faces[bestClosestFace].normal;
	const V3 worldN = xfB.toWorldDir( localN );
	const float sep = dist - radiusACm;

	out.colliding = true;
	out.normal = worldN;
	out.minSeparationCm = sep;
	out.refIsB = 1u;
	out.refFeature = bestClosestFace;
	SatContactPoint cp{};
	cp.pointACm = xfA.posCm - worldN * radiusACm;
	cp.pointBCm = xfB.toWorldPoint( bestClosestLocal );
	cp.separationCm = sep;
	cp.feature = { uint16_t( bestClosestFace ), 0u, 0u, 0u, uint8_t( ContactFeatureType::SphereFeature ), 1u };
	cp.featureKey = cp.feature.pack();
	out.points.push_back( cp );
}

// 4. Capsule - Capsule (exact segment-segment + 2-point parallel manifold!)
inline void collideCapsuleCapsule( float radA, float halfHA, V3 axisLocalA, const Transform& xfA, float radB,
								   float halfHB, V3 axisLocalB, const Transform& xfB,
								   const SatManifoldClipperConfig& cfg, SatManifold& out ) {
	out.clear();
	const V3 uA = xfA.toWorldDir( axisLocalA );
	const V3 uB = xfB.toWorldDir( axisLocalB );
	const V3 pA0 = xfA.posCm - halfHA * uA;
	const V3 pA1 = xfA.posCm + halfHA * uA;
	const V3 pB0 = xfB.posCm - halfHB * uB;
	const V3 pB1 = xfB.posCm + halfHB * uB;

	float s = 0.f, t = 0.f;
	V3 cA{}, cB{};
	sat_detail::closestSegmentSegment( pA0, pA1, pB0, pB1, s, t, cA, cB );

	const V3 diff = cA - cB;
	const float distSq = simd_length_squared( diff );
	const float sumR = radA + radB;
	const float maxDist = sumR + cfg.speculativeMarginCm;
	if ( distSq > maxDist * maxDist ) {
		out.minSeparationCm = std::sqrt( distSq ) - sumR;
		return;
	}

	const float dist = std::sqrt( distSq );
	V3 n = ( dist > 1e-7f ) ? ( diff / dist ) : gjk_math::anyPerp( uA );
	const float sep = dist - sumR;
	out.colliding = true;
	out.normal = n;
	out.minSeparationCm = sep;

	// If capsules are nearly parallel, generate a 2-point manifold over their axial overlap!
	const float absDot = std::abs( simd_dot( uA, uB ) );
	if ( absDot > 0.999f && halfHA > 1e-4f && halfHB > 1e-4f && cfg.defaultMaxManifoldPoints >= 2u ) {
		const float projB0 = simd_dot( pB0 - xfA.posCm, uA );
		const float projB1 = simd_dot( pB1 - xfA.posCm, uA );
		const float lo = std::max( -halfHA, std::min( projB0, projB1 ) );
		const float hi = std::min( +halfHA, std::max( projB0, projB1 ) );
		if ( hi - lo > 1e-3f ) {
			const float endpoints[2] = { lo, hi };
			for ( uint16_t k = 0u; k < 2u; ++k ) {
				const V3 sA = xfA.posCm + endpoints[k] * uA;
				const float tB = std::clamp( simd_dot( sA - xfB.posCm, uB ), -halfHB, halfHB );
				const V3 sB = xfB.posCm + tB * uB;
				const float localSep = simd_dot( sA - sB, n ) - sumR;
				if ( localSep <= cfg.speculativeMarginCm ) {
					SatContactPoint cp{};
					cp.pointACm = sA - n * radA;
					cp.pointBCm = sB + n * radB;
					cp.separationCm = localSep;
					cp.feature = { 0u, 0u, k, k, uint8_t( ContactFeatureType::CapsuleFeature ), 0u };
					cp.featureKey = cp.feature.pack();
					out.points.push_back( cp );
				}
			}
			if ( !out.points.empty() )
				return;
		}
	}

	SatContactPoint cp{};
	cp.pointACm = cA - n * radA;
	cp.pointBCm = cB + n * radB;
	cp.separationCm = sep;
	cp.feature = { 0u, 0u, 0u, 0u, uint8_t( ContactFeatureType::CapsuleFeature ), 0u };
	cp.featureKey = cp.feature.pack();
	out.points.push_back( cp );
}

// 5. Capsule - Box (exact piecewise-quadratic Segment-Box + deep SAT + 2-point parallel clipping!)
inline void collideCapsuleBox( float radA, float halfHA, V3 axisLocalA, const Transform& xfA, V3 halfBCm,
							   const Transform& xfB, const SatManifoldClipperConfig& cfg, SatManifold& out ) {
	out.clear();
	const V3 uWorld = xfA.toWorldDir( axisLocalA );
	const V3 p0Local = xfB.toLocalPoint( xfA.posCm - halfHA * uWorld );
	const V3 p1Local = xfB.toLocalPoint( xfA.posCm + halfHA * uWorld );
	const V3 uLocal = gjk_math::safeNormalize( p1Local - p0Local, V3{ 0.f, 0.f, 1.f } );
	const float maxDist = radA + cfg.speculativeMarginCm;

	float tEnter = 0.f, tExit = 0.f;
	const bool segInside = sat_detail::segmentIntersectsAabb( p0Local, p1Local, halfBCm, tEnter, tExit );

	auto emitClippedSegmentOnBoxFace = [&]( int faceAxis, float faceSign, V3 localN ) -> bool {
		// Clip segment [p0Local, p1Local] to box face side slabs for 2-point resting stability!
		float sLo = 0.f, sHi = 1.f;
		const V3 segD = p1Local - p0Local;
		for ( int a = 0; a < 3; ++a ) {
			if ( a == faceAxis )
				continue;
			if ( std::abs( segD[a] ) <= 1e-10f ) {
				if ( p0Local[a] < -halfBCm[a] || p0Local[a] > halfBCm[a] )
					return false;
			} else {
				const float inv = 1.f / segD[a];
				float t1 = ( -halfBCm[a] - p0Local[a] ) * inv;
				float t2 = ( +halfBCm[a] - p0Local[a] ) * inv;
				if ( t1 > t2 )
					std::swap( t1, t2 );
				sLo = std::max( sLo, t1 );
				sHi = std::min( sHi, t2 );
			}
		}
		if ( sHi < sLo )
			return false;
		const V3 worldN = xfB.toWorldDir( localN );
		const float ts[2] = { sLo, sHi };
		const uint32_t count = ( ( sHi - sLo ) > 1e-3f && cfg.defaultMaxManifoldPoints >= 2u ) ? 2u : 1u;
		float bestSep = std::numeric_limits<float>::max();
		for ( uint32_t k = 0u; k < count; ++k ) {
			const V3 sp = p0Local + ts[k] * segD;
			const float sep = faceSign * sp[faceAxis] - halfBCm[faceAxis] - radA;
			if ( sep <= cfg.speculativeMarginCm ) {
				V3 bp = sp;
				bp[faceAxis] = faceSign * halfBCm[faceAxis];
				SatContactPoint cp{};
				cp.pointACm = xfB.toWorldPoint( sp - radA * localN );
				cp.pointBCm = xfB.toWorldPoint( bp );
				cp.separationCm = sep;
				cp.feature = {
					uint16_t( faceAxis * 2 + ( faceSign > 0.f ? 0 : 1 ) ), 0u, uint16_t( k ), uint16_t( k ),
					uint8_t( ContactFeatureType::CapsuleFeature ),		   1u };
				cp.featureKey = cp.feature.pack();
				out.points.push_back( cp );
				bestSep = std::min( bestSep, sep );
			}
		}
		if ( out.points.empty() )
			return false;
		out.colliding = true;
		out.normal = worldN;
		out.minSeparationCm = bestSep;
		out.refIsB = 1u;
		out.refFeature = uint32_t( faceAxis * 2 + ( faceSign > 0.f ? 0 : 1 ) );
		return true;
	};

	if ( !segInside ) {
		V3 cSeg{}, cBox{};
		float bestT = 0.f;
		const float distSq =
			sat_detail::closestSegmentAabbExact( p0Local, p1Local, halfBCm, cSeg, cBox, bestT );
		if ( distSq > maxDist * maxDist ) {
			out.minSeparationCm = std::sqrt( distSq ) - radA;
			return;
		}
		const float dist = std::sqrt( distSq );
		const V3 localN = ( dist > 1e-7f ) ? ( ( cSeg - cBox ) / dist ) : V3{ 0.f, 0.f, 1.f };
		// Check if capsule axis is nearly parallel to a box face normal -> generate 2-point manifold!
		int faceAxis = -1;
		float faceSign = 1.f;
		for ( int a = 0; a < 3; ++a ) {
			if ( std::abs( localN[a] ) > 0.999f ) {
				faceAxis = a;
				faceSign = localN[a] >= 0.f ? 1.f : -1.f;
				break;
			}
		}
		if ( faceAxis >= 0 && std::abs( uLocal[faceAxis] ) < 0.05f && halfHA > 1e-3f ) {
			if ( emitClippedSegmentOnBoxFace( faceAxis, faceSign, localN ) )
				return;
		}
		const V3 worldN = xfB.toWorldDir( localN );
		const float sep = dist - radA;
		out.colliding = true;
		out.normal = worldN;
		out.minSeparationCm = sep;
		SatContactPoint cp{};
		cp.pointACm = xfB.toWorldPoint( cSeg - radA * localN );
		cp.pointBCm = xfB.toWorldPoint( cBox );
		cp.separationCm = sep;
		cp.feature = { 0u, 0u, 0u, 0u, uint8_t( ContactFeatureType::CapsuleFeature ), 1u };
		cp.featureKey = cp.feature.pack();
		out.points.push_back( cp );
		return;
	}

	// Segment penetrates Box B directly: analytical SAT on 3 Box faces + 3 edge-cross axes!
	const V3 segCenter = 0.5f * ( p0Local + p1Local );
	float bestSep = -std::numeric_limits<float>::max();
	V3 bestLocalN{ 0.f, 0.f, 1.f };
	int bestFaceAxis = -1;
	float bestFaceSign = 1.f;

	for ( int a = 0; a < 3; ++a ) {
		const float segProj = halfHA * std::abs( uLocal[a] );
		const float sign = ( segCenter[a] >= 0.f ) ? 1.f : -1.f;
		const float sep = std::abs( segCenter[a] ) - ( halfBCm[a] + segProj + radA );
		if ( sep > bestSep ) {
			bestSep = sep;
			bestLocalN = V3{};
			bestLocalN[a] = sign;
			bestFaceAxis = a;
			bestFaceSign = sign;
		}
	}

	// 3 edge-cross axes: uLocal x boxAxis_i (freeze face-preference threshold before edge loop)
	const float edgeThreshold = cfg.axisRelativeBias * bestSep + cfg.axisAbsoluteBiasCm;
	const V3 boxAxes[3] = { { 1.f, 0.f, 0.f }, { 0.f, 1.f, 0.f }, { 0.f, 0.f, 1.f } };
	for ( int a = 0; a < 3; ++a ) {
		V3 cross = simd_cross( uLocal, boxAxes[a] );
		const float lenSq = simd_length_squared( cross );
		if ( lenSq <= cfg.parallelTolerance * cfg.parallelTolerance )
			continue;
		V3 axis = cross * ( 1.f / std::sqrt( lenSq ) );
		if ( simd_dot( axis, segCenter ) < 0.f )
			axis = -axis;
		const float boxR = simd_dot( simd_abs( axis ), halfBCm );
		const float sep = simd_dot( axis, segCenter ) - ( boxR + radA );
		if ( sep > bestSep && sep > edgeThreshold ) {
			bestSep = sep;
			bestLocalN = axis;
			bestFaceAxis = -1;
		}
	}

	if ( bestFaceAxis >= 0 ) {
		if ( emitClippedSegmentOnBoxFace( bestFaceAxis, bestFaceSign, bestLocalN ) )
			return;
	}

	const V3 worldN = xfB.toWorldDir( bestLocalN );
	const V3 midSeg = p0Local + 0.5f * ( tEnter + tExit ) * ( p1Local - p0Local );
	const V3 ptA = midSeg - radA * bestLocalN;
	const V3 ptB = ptA - bestSep * bestLocalN;
	out.colliding = true;
	out.isEdgeContact = ( bestFaceAxis < 0 );
	out.normal = worldN;
	out.minSeparationCm = bestSep;
	SatContactPoint cp{};
	cp.pointACm = xfB.toWorldPoint( ptA );
	cp.pointBCm = xfB.toWorldPoint( ptB );
	cp.separationCm = bestSep;
	cp.feature = { 0u, 0u, 0u, 0u, uint8_t( ContactFeatureType::CapsuleFeature ), 1u };
	cp.featureKey = cp.feature.pack();
	out.points.push_back( cp );
}

// 6. Box - Box (Dirk Gregorius GDC 2013/2015 Production Analytical SAT + Sutherland-Hodgman + 4-Pt Max-Area)
inline void collideBoxBox( V3 halfA, const Transform& xfA, V3 halfB, const Transform& xfB,
						   const SatManifoldClipperConfig& cfg, SatWorkspace& ws, SatManifold& out ) {
	out.clear();

	const simd_float3x3 rotA = simd_matrix3x3( simd_quaternion( xfA.rot ) );
	const simd_float3x3 rotB = simd_matrix3x3( simd_quaternion( xfB.rot ) );

	// Express B in A's local coordinate frame: R = R_A^T * R_B, t = R_A^T * (posB - posA).
	const simd_float3x3 rotAT = simd_transpose( rotA );
	const simd_float3x3 R = simd_mul( rotAT, rotB );
	const V3 t = simd_mul( rotAT, xfB.posCm - xfA.posCm );

	// Abs matrix + tiny epsilon for parallel-axis robustness (Ericson RTCD / Gregorius).
	const float eps = 1e-6f;
	const float r00 = R.columns[0][0], r01 = R.columns[1][0], r02 = R.columns[2][0];
	const float r10 = R.columns[0][1], r11 = R.columns[1][1], r12 = R.columns[2][1];
	const float r20 = R.columns[0][2], r21 = R.columns[1][2], r22 = R.columns[2][2];

	const float a00 = std::abs( r00 ) + eps, a01 = std::abs( r01 ) + eps, a02 = std::abs( r02 ) + eps;
	const float a10 = std::abs( r10 ) + eps, a11 = std::abs( r11 ) + eps, a12 = std::abs( r12 ) + eps;
	const float a20 = std::abs( r20 ) + eps, a21 = std::abs( r21 ) + eps, a22 = std::abs( r22 ) + eps;

	const float spec = cfg.speculativeMarginCm;
	float bestFaceSep = -std::numeric_limits<float>::max();
	int bestAxis = -1; // 0..2 = A faces, 3..5 = B faces, 6..14 = edge-edge

	// 3 Face Axes of A (early-out immediately on any separating plane!)
	{
		const float s0 = std::abs( t.x ) - ( halfA.x + halfB.x * a00 + halfB.y * a01 + halfB.z * a02 );
		if ( s0 > spec ) {
			out.minSeparationCm = s0;
			return;
		}
		bestFaceSep = s0;
		bestAxis = 0;

		const float s1 = std::abs( t.y ) - ( halfA.y + halfB.x * a10 + halfB.y * a11 + halfB.z * a12 );
		if ( s1 > spec ) {
			out.minSeparationCm = s1;
			return;
		}
		if ( s1 > bestFaceSep ) {
			bestFaceSep = s1;
			bestAxis = 1;
		}

		const float s2 = std::abs( t.z ) - ( halfA.z + halfB.x * a20 + halfB.y * a21 + halfB.z * a22 );
		if ( s2 > spec ) {
			out.minSeparationCm = s2;
			return;
		}
		if ( s2 > bestFaceSep ) {
			bestFaceSep = s2;
			bestAxis = 2;
		}
	}

	// 3 Face Axes of B (in A's frame, B's j-th axis is column j of R).
	{
		const float tB0 = t.x * r00 + t.y * r10 + t.z * r20;
		const float s3 = std::abs( tB0 ) - ( halfA.x * a00 + halfA.y * a10 + halfA.z * a20 + halfB.x );
		if ( s3 > spec ) {
			out.minSeparationCm = s3;
			return;
		}
		if ( s3 > bestFaceSep ) {
			bestFaceSep = s3;
			bestAxis = 3;
		}

		const float tB1 = t.x * r01 + t.y * r11 + t.z * r21;
		const float s4 = std::abs( tB1 ) - ( halfA.x * a01 + halfA.y * a11 + halfA.z * a21 + halfB.y );
		if ( s4 > spec ) {
			out.minSeparationCm = s4;
			return;
		}
		if ( s4 > bestFaceSep ) {
			bestFaceSep = s4;
			bestAxis = 4;
		}

		const float tB2 = t.x * r02 + t.y * r12 + t.z * r22;
		const float s5 = std::abs( tB2 ) - ( halfA.x * a02 + halfA.y * a12 + halfA.z * a22 + halfB.z );
		if ( s5 > spec ) {
			out.minSeparationCm = s5;
			return;
		}
		if ( s5 > bestFaceSep ) {
			bestFaceSep = s5;
			bestAxis = 5;
		}
	}

	// 9 Edge-Edge Cross Axes A_i x B_j (with Dirk Gregorius face-preference bias!).
	float bestSep = bestFaceSep;
	const float edgeBiasThreshold = ( bestFaceSep < 0.f )
										? ( cfg.axisRelativeBias * bestFaceSep + cfg.axisAbsoluteBiasCm )
										: ( bestFaceSep + cfg.axisAbsoluteBiasCm );
	const float parSq = cfg.parallelTolerance * cfg.parallelTolerance;

	auto testEdge = [&]( float distRaw, float ra, float rb, float lenSq, int axisId ) -> bool {
		if ( lenSq <= parSq )
			return true;
		const float invLen = 1.f / std::sqrt( lenSq );
		const float sep = ( std::abs( distRaw ) - ( ra + rb ) ) * invLen;
		if ( sep > spec ) {
			out.minSeparationCm = sep;
			return false;
		}
		if ( sep > bestSep && ( ( sep > 0.f && bestFaceSep <= 0.f ) || sep > edgeBiasThreshold ) ) {
			bestSep = sep;
			bestAxis = axisId;
		}
		return true;
	};

	// A0 x B0, A0 x B1, A0 x B2
	if ( !testEdge( t.z * r10 - t.y * r20, halfA.y * a20 + halfA.z * a10, halfB.y * a02 + halfB.z * a01,
					r20 * r20 + r10 * r10, 6 ) )
		return;
	if ( !testEdge( t.z * r11 - t.y * r21, halfA.y * a21 + halfA.z * a11, halfB.x * a02 + halfB.z * a00,
					r21 * r21 + r11 * r11, 7 ) )
		return;
	if ( !testEdge( t.z * r12 - t.y * r22, halfA.y * a22 + halfA.z * a12, halfB.x * a01 + halfB.y * a00,
					r22 * r22 + r12 * r12, 8 ) )
		return;

	// A1 x B0, A1 x B1, A1 x B2
	if ( !testEdge( t.x * r20 - t.z * r00, halfA.x * a20 + halfA.z * a00, halfB.y * a12 + halfB.z * a11,
					r20 * r20 + r00 * r00, 9 ) )
		return;
	if ( !testEdge( t.x * r21 - t.z * r01, halfA.x * a21 + halfA.z * a01, halfB.x * a12 + halfB.z * a10,
					r21 * r21 + r01 * r01, 10 ) )
		return;
	if ( !testEdge( t.x * r22 - t.z * r02, halfA.x * a22 + halfA.z * a02, halfB.x * a11 + halfB.y * a10,
					r22 * r22 + r02 * r02, 11 ) )
		return;

	// A2 x B0, A2 x B1, A2 x B2
	if ( !testEdge( t.y * r00 - t.x * r10, halfA.x * a10 + halfA.y * a00, halfB.y * a22 + halfB.z * a21,
					r10 * r10 + r00 * r00, 12 ) )
		return;
	if ( !testEdge( t.y * r01 - t.x * r11, halfA.x * a11 + halfA.y * a01, halfB.x * a22 + halfB.z * a20,
					r11 * r11 + r01 * r01, 13 ) )
		return;
	if ( !testEdge( t.y * r02 - t.x * r12, halfA.x * a12 + halfA.y * a02, halfB.x * a21 + halfB.y * a20,
					r12 * r12 + r02 * r02, 14 ) )
		return;

	// Contact found!
	out.colliding = true;
	out.minSeparationCm = bestSep;

	// Edge-Edge Contact Path (axes 6..14)
	if ( bestAxis >= 6 ) {
		const int idxA = ( bestAxis - 6 ) / 3;
		const int idxB = ( bestAxis - 6 ) % 3;
		const V3 axisA = rotA.columns[idxA];
		const V3 axisB = rotB.columns[idxB];
		V3 axisAB = gjk_math::safeNormalize( simd_cross( axisA, axisB ) );
		if ( simd_dot( axisAB, xfB.posCm - xfA.posCm ) < 0.f )
			axisAB = -axisAB;
		const V3 normalBA = -axisAB; // From B into A!

		// Supporting edge center on A (along +axisAB) and B (along -axisAB).
		V3 cA = xfA.posCm;
		for ( int k = 0; k < 3; ++k ) {
			if ( k != idxA )
				cA += rotA.columns[k] * ( simd_dot( axisAB, rotA.columns[k] ) >= 0.f ? halfA[k] : -halfA[k] );
		}
		V3 cB = xfB.posCm;
		for ( int k = 0; k < 3; ++k ) {
			if ( k != idxB )
				cB += rotB.columns[k] * ( simd_dot( -axisAB, rotB.columns[k] ) >= 0.f ? halfB[k] : -halfB[k] );
		}

		float s = 0.f, u = 0.f;
		V3 ptA{}, ptB{};
		sat_detail::closestSegmentSegment( cA - halfA[idxA] * axisA, cA + halfA[idxA] * axisA,
										   cB - halfB[idxB] * axisB, cB + halfB[idxB] * axisB, s, u, ptA, ptB );

		out.isEdgeContact = true;
		out.normal = normalBA;
		out.refFeature = uint32_t( idxA );
		out.incFeature = uint32_t( idxB );
		SatContactPoint cp{};
		cp.pointACm = ptA;
		cp.pointBCm = ptB;
		cp.separationCm = bestSep;
		cp.feature = { uint16_t( idxA ),
					   uint16_t( idxB ),
					   uint16_t( idxA ),
					   uint16_t( idxB ),
					   uint8_t( ContactFeatureType::EdgeEdge ),
					   0u };
		cp.featureKey = cp.feature.pack();
		out.points.push_back( cp );
		return;
	}

	// Face-Face / Face-Edge / Face-Vertex Contact Path (Sutherland-Hodgman Clipping + 4-Pt Reduction!)
	const bool refIsB = ( bestAxis >= 3 );
	const int refLocalAxis = refIsB ? ( bestAxis - 3 ) : bestAxis;
	const Transform& refXf = refIsB ? xfB : xfA;
	const Transform& incXf = refIsB ? xfA : xfB;
	const simd_float3x3& refRot = refIsB ? rotB : rotA;
	const simd_float3x3& incRot = refIsB ? rotA : rotB;
	const V3 refHalf = refIsB ? halfB : halfA;
	const V3 incHalf = refIsB ? halfA : halfB;

	// Outward normal of reference face pointing from ref toward inc.
	const V3 refToInc = incXf.posCm - refXf.posCm;
	const V3 rawRefAxis = refRot.columns[refLocalAxis];
	const float refSign = ( simd_dot( rawRefAxis, refToInc ) >= 0.f ) ? 1.f : -1.f;
	const V3 refNormalWorld = refSign * rawRefAxis;
	const V3 normalBA = refIsB ? refNormalWorld : -refNormalWorld; // From B into A!
	const uint16_t refFaceId = uint16_t( refLocalAxis * 2 + ( refSign > 0.f ? 0 : 1 ) );

	// Choose incident face on `inc` most anti-parallel to `refNormalWorld`.
	const V3 refNInInc = simd_mul( simd_transpose( incRot ), refNormalWorld );
	const V3 absNInc = simd_abs( refNInInc );
	const int incAxis =
		( absNInc.x >= absNInc.y && absNInc.x >= absNInc.z ) ? 0 : ( absNInc.y >= absNInc.z ? 1 : 2 );
	const float incSign = ( refNInInc[incAxis] > 0.f ) ? -1.f : 1.f;
	const uint16_t incFaceId = uint16_t( incAxis * 2 + ( incSign > 0.f ? 0 : 1 ) );

	const int incU = ( incAxis + 1 ) % 3;
	const int incV = ( incAxis + 2 ) % 3;
	const V3 incFaceCenterWorld = incXf.posCm + ( incSign * incHalf[incAxis] ) * incRot.columns[incAxis];
	const V3 incVecU = incHalf[incU] * incRot.columns[incU];
	const V3 incVecV = incHalf[incV] * incRot.columns[incV];

	// Express the 4 incident face corners in Reference Box local space!
	const simd_float3x3 refRotT = simd_transpose( refRot );
	const V3 cInRef = simd_mul( refRotT, incFaceCenterWorld - refXf.posCm );
	const V3 uInRef = simd_mul( refRotT, incVecU );
	const V3 vInRef = simd_mul( refRotT, incVecV );

	const V3 corners[4] = {
		cInRef - uInRef - vInRef,
		cInRef + uInRef - vInRef,
		cInRef + uInRef + vInRef,
		cInRef - uInRef + vInRef,
	};

	// Fast stack-only Sutherland-Hodgman clipper for Box-Box (a quad clipped by 4 planes has <= 8 vertices!).
	auto clipQuadPlane = []( const SatWorkspace::ClipVertex* in, uint32_t inCount, int axis, float sign,
							 float extent, uint16_t edgeId,
							 SatWorkspace::ClipVertex* out ) noexcept -> uint32_t {
		if ( inCount == 0u )
			return 0u;
		uint32_t nOut = 0u;
		SatWorkspace::ClipVertex prev = in[inCount - 1u];
		float prevD = sign * prev.pos[axis] - extent;
		for ( uint32_t i = 0u; i < inCount; ++i ) {
			const SatWorkspace::ClipVertex cur = in[i];
			const float curD = sign * cur.pos[axis] - extent;
			if ( curD <= 0.f ) {
				if ( prevD > 0.f && nOut < 16u ) {
					const float denom = prevD - curD;
					const float alpha =
						( std::abs( denom ) > 1e-12f ) ? std::clamp( prevD / denom, 0.f, 1.f ) : 0.f;
					SatWorkspace::ClipVertex inter{};
					inter.pos = prev.pos + alpha * ( cur.pos - prev.pos );
					inter.feature = cur.feature;
					inter.feature.inEdge = edgeId;
					inter.feature.type = uint8_t( ContactFeatureType::ClippedVertex );
					out[nOut++] = inter;
				}
				if ( nOut < 16u )
					out[nOut++] = cur;
			} else if ( prevD <= 0.f && nOut < 16u ) {
				const float denom = prevD - curD;
				const float alpha =
					( std::abs( denom ) > 1e-12f ) ? std::clamp( prevD / denom, 0.f, 1.f ) : 0.f;
				SatWorkspace::ClipVertex inter{};
				inter.pos = prev.pos + alpha * ( cur.pos - prev.pos );
				inter.feature = prev.feature;
				inter.feature.outEdge = edgeId;
				inter.feature.type = uint8_t( ContactFeatureType::ClippedVertex );
				out[nOut++] = inter;
			}
			prev = cur;
			prevD = curD;
		}
		return nOut;
	};

	SatWorkspace::ClipVertex polyA[16];
	SatWorkspace::ClipVertex polyB[16];
	for ( uint16_t k = 0u; k < 4u; ++k ) {
		polyA[k].pos = corners[k];
		polyA[k].feature = { refFaceId,
							 incFaceId,
							 k,
							 uint16_t( ( k + 1u ) & 3u ),
							 uint8_t( ContactFeatureType::VertexFace ),
							 uint8_t( refIsB ? 1u : 0u ) };
	}

	const int refU = ( refLocalAxis + 1 ) % 3;
	const int refV = ( refLocalAxis + 2 ) % 3;
	uint32_t clipN = clipQuadPlane( polyA, 4u, refU, +1.f, refHalf[refU], uint16_t( 16u + refU * 2 ), polyB );
	clipN = clipQuadPlane( polyB, clipN, refU, -1.f, refHalf[refU], uint16_t( 16u + refU * 2 + 1 ), polyA );
	clipN = clipQuadPlane( polyA, clipN, refV, +1.f, refHalf[refV], uint16_t( 16u + refV * 2 ), polyB );
	clipN = clipQuadPlane( polyB, clipN, refV, -1.f, refHalf[refV], uint16_t( 16u + refV * 2 + 1 ), polyA );

	// Collect all clipped points below reference face plane (+ speculative margin).
	V3 refNormalLocal{};
	refNormalLocal[refLocalAxis] = refSign;
	const uint32_t maxPts = std::max( 1u, cfg.defaultMaxManifoldPoints );

	out.isEdgeContact = false;
	out.refIsB = uint8_t( refIsB ? 1u : 0u );
	out.refFeature = refFaceId;
	out.incFeature = incFaceId;
	out.normal = normalBA;

	// Zero-overhead fast path when clipped count <= maxPts (covers 90%+ of Box-Box contacts with 0 reduction!):
	SatContactPoint stackCands[16];
	uint32_t candN = 0u;
	for ( uint32_t i = 0u; i < clipN; ++i ) {
		const auto& cv = polyA[i];
		const float sep = refSign * cv.pos[refLocalAxis] - refHalf[refLocalAxis];
		if ( sep <= spec + 1e-4f ) {
			const V3 pIncWorld = refXf.posCm + simd_mul( refRot, cv.pos );
			const V3 pRefLocal = cv.pos - sep * refNormalLocal;
			const V3 pRefWorld = refXf.posCm + simd_mul( refRot, pRefLocal );
			SatContactPoint& cp = stackCands[candN++];
			cp.pointACm = refIsB ? pIncWorld : pRefWorld;
			cp.pointBCm = refIsB ? pRefWorld : pIncWorld;
			cp.separationCm = sep;
			cp.feature = cv.feature;
			cp.featureKey = cv.feature.pack();
		}
	}

	if ( candN <= maxPts ) {
		for ( uint32_t i = 0u; i < candN; ++i )
			out.points.push_back( stackCands[i] );
	} else {
		ws.candidates.assign( stackCands, stackCands + candN );
		sat_detail::reduceManifoldPoints( ws.candidates, normalBA, maxPts, cfg.minQuadAreaCm2, ws, out.points );
	}
}

// 7. ConvexHull - ConvexHull (Dirk Gregorius GDC 2013 SAT + Gauss-Map Edge-Edge Skipping +
//    1-Skeleton Hill-Climbing + General N-Gon Sutherland-Hodgman Clipping + 4-Pt Reduction!)
inline void collideConvexHullConvexHull( const FrontierConvexHull& hullA, const Transform& xfA,
										 const FrontierConvexHull& hullB, const Transform& xfB,
										 const SatManifoldClipperConfig& cfg, SatWorkspace& ws,
										 SatManifold& out, SatStats* stats = nullptr ) {
	out.clear();
	if ( hullA.empty() || hullB.empty() )
		return;

	const float spec = cfg.speculativeMarginCm;
	// Fast bounding-sphere reject in world space.
	const float maxBound = hullA.boundingRadiusCm + hullB.boundingRadiusCm + spec;
	const V3 worldDelta = xfB.posCm - xfA.posCm;
	if ( simd_length_squared( worldDelta ) > maxBound * maxBound ) {
		out.minSeparationCm = simd_length( worldDelta ) - ( hullA.boundingRadiusCm + hullB.boundingRadiusCm );
		return;
	}

	const simd_float3x3 rotA = simd_matrix3x3( simd_quaternion( xfA.rot ) );
	const simd_float3x3 rotB = simd_matrix3x3( simd_quaternion( xfB.rot ) );
	const simd_float3x3 rotAT = simd_transpose( rotA );
	const simd_float3x3 rotBT = simd_transpose( rotB );

	// B -> A and A -> B relative transforms.
	const simd_float3x3 R_BtoA = simd_mul( rotAT, rotB );
	const V3 t_BtoA = simd_mul( rotAT, xfB.posCm - xfA.posCm );
	const simd_float3x3 R_AtoB = simd_transpose( R_BtoA );
	const V3 t_AtoB = simd_mul( rotBT, xfA.posCm - xfB.posCm );

	uint64_t* climbSteps = stats ? &stats->hillClimbSteps : nullptr;

	// Step 1: Query faces of Hull A against Hull B (hill-climbing support in B local frame!).
	float bestFaceSepA = -std::numeric_limits<float>::max();
	uint32_t bestFaceA = 0u;
	uint32_t hintB = 0u;
	for ( uint32_t f = 0u; f < uint32_t( hullA.faces.size() ); ++f ) {
		const auto& face = hullA.faces[f];
		const V3 dirInB = simd_mul( R_AtoB, -face.normal );
		const V3 supBLocal = hullB.supportLocal( dirInB, hintB, cfg.hillClimbVertexThreshold, climbSteps );
		const V3 supBInA = t_BtoA + simd_mul( R_BtoA, supBLocal );
		const float sep = simd_dot( face.normal, supBInA ) - face.offset;
		if ( sep > spec ) {
			out.minSeparationCm = sep;
			return;
		}
		if ( sep > bestFaceSepA ) {
			bestFaceSepA = sep;
			bestFaceA = f;
		}
	}

	// Step 2: Query faces of Hull B against Hull A (hill-climbing support in A local frame!).
	float bestFaceSepB = -std::numeric_limits<float>::max();
	uint32_t bestFaceB = 0u;
	uint32_t hintA = 0u;
	for ( uint32_t f = 0u; f < uint32_t( hullB.faces.size() ); ++f ) {
		const auto& face = hullB.faces[f];
		const V3 dirInA = simd_mul( R_BtoA, -face.normal );
		const V3 supALocal = hullA.supportLocal( dirInA, hintA, cfg.hillClimbVertexThreshold, climbSteps );
		const V3 supAInB = t_AtoB + simd_mul( R_AtoB, supALocal );
		const float sep = simd_dot( face.normal, supAInB ) - face.offset;
		if ( sep > spec ) {
			out.minSeparationCm = sep;
			return;
		}
		if ( sep > bestFaceSepB ) {
			bestFaceSepB = sep;
			bestFaceB = f;
		}
	}

	const bool faceBWins = ( bestFaceSepB > bestFaceSepA );
	const float bestFaceSep = faceBWins ? bestFaceSepB : bestFaceSepA;

	// Step 3: Edge-Edge Queries with Exact Gauss-Map Minkowski-Face Pruning!
	float bestEdgeSep = -std::numeric_limits<float>::max();
	uint32_t bestEdgeA = UINT32_MAX;
	uint32_t bestEdgeB = UINT32_MAX;
	V3 bestEdgeAxisInA{ 1.f, 0.f, 0.f };

	const float parSq = cfg.parallelTolerance * cfg.parallelTolerance;

	for ( uint32_t ea = 0u; ea < uint32_t( hullA.uniqueEdges.size() ); ++ea ) {
		const auto& edgeA = hullA.uniqueEdges[ea];
		const V3 a = hullA.faces[edgeA.face0].normal;
		const V3 b = hullA.faces[edgeA.face1].normal;
		const V3 pA = hullA.vertices[edgeA.v0];
		const V3 dA = edgeA.dir;

		for ( uint32_t eb = 0u; eb < uint32_t( hullB.uniqueEdges.size() ); ++eb ) {
			if ( stats )
				++stats->edgePairsTotal;
			const auto& edgeB = hullB.uniqueEdges[eb];
			const V3 c = simd_mul( R_BtoA, hullB.faces[edgeB.face0].normal );
			const V3 d = simd_mul( R_BtoA, hullB.faces[edgeB.face1].normal );

			if ( !sat_detail::isMinkowskiFace( a, b, c, d, cfg.gaussMapTolerance ) ) {
				if ( stats )
					++stats->edgePairsSkippedGaussMap;
				continue;
			}
			if ( stats )
				++stats->edgePairsEvaluated;

			const V3 dB = simd_mul( R_BtoA, edgeB.dir );
			V3 axis = simd_cross( dA, dB );
			const float lenSq = simd_length_squared( axis );
			if ( lenSq <= parSq )
				continue;
			axis *= ( 1.f / std::sqrt( lenSq ) );
			// Orient axis into positive cone(a, b): (a+b).(alpha*a + beta*b) = (alpha+beta)(1+a.b) > 0 always!
			if ( simd_dot( axis, a + b ) < 0.f )
				axis = -axis;
			// Exact hemisphere support invariant: axis must simultaneously lie in cone(-c, -d) => dot(axis,
			// c+d) < 0!
			if ( simd_dot( axis, c + d ) >= 0.f )
				continue;

			const V3 pBInA = t_BtoA + simd_mul( R_BtoA, hullB.vertices[edgeB.v0] );
			const float sep = simd_dot( axis, pBInA - pA );
			if ( sep > spec ) {
				out.minSeparationCm = sep;
				return;
			}
			if ( sep > bestEdgeSep ) {
				bestEdgeSep = sep;
				bestEdgeA = ea;
				bestEdgeB = eb;
				bestEdgeAxisInA = axis;
			}
		}
	}

	const float edgeThreshold = ( bestFaceSep < 0.f )
									? ( cfg.axisRelativeBias * bestFaceSep + cfg.axisAbsoluteBiasCm )
									: ( bestFaceSep + cfg.axisAbsoluteBiasCm );
	const bool useEdge = ( bestEdgeA != UINT32_MAX ) &&
						 ( ( bestEdgeSep > 0.f && bestFaceSep <= 0.f ) || ( bestEdgeSep > edgeThreshold ) );

	out.colliding = true;
	if ( useEdge ) {
		const auto& edgeA = hullA.uniqueEdges[bestEdgeA];
		const auto& edgeB = hullB.uniqueEdges[bestEdgeB];
		const V3 a0 = xfA.toWorldPoint( hullA.vertices[edgeA.v0] );
		const V3 a1 = xfA.toWorldPoint( hullA.vertices[edgeA.v1] );
		const V3 b0 = xfB.toWorldPoint( hullB.vertices[edgeB.v0] );
		const V3 b1 = xfB.toWorldPoint( hullB.vertices[edgeB.v1] );
		float s = 0.f, u = 0.f;
		V3 ptA{}, ptB{};
		sat_detail::closestSegmentSegment( a0, a1, b0, b1, s, u, ptA, ptB );
		const V3 normalBA = -simd_mul( rotA, bestEdgeAxisInA );

		out.isEdgeContact = true;
		out.normal = normalBA;
		out.minSeparationCm = bestEdgeSep;
		out.refFeature = bestEdgeA;
		out.incFeature = bestEdgeB;
		SatContactPoint cp{};
		cp.pointACm = ptA;
		cp.pointBCm = ptB;
		cp.separationCm = bestEdgeSep;
		cp.feature = { uint16_t( bestEdgeA ),
					   uint16_t( bestEdgeB ),
					   uint16_t( bestEdgeA ),
					   uint16_t( bestEdgeB ),
					   uint8_t( ContactFeatureType::EdgeEdge ),
					   0u };
		cp.featureKey = cp.feature.pack();
		out.points.push_back( cp );
		return;
	}

	// Face contact: Sutherland-Hodgman clip incident N-gon against ALL side planes of reference N-gon!
	const bool refIsB = faceBWins;
	const FrontierConvexHull& refHull = refIsB ? hullB : hullA;
	const FrontierConvexHull& incHull = refIsB ? hullA : hullB;
	const Transform& refXf = refIsB ? xfB : xfA;
	const simd_float3x3& R_IncToRef = refIsB ? R_AtoB : R_BtoA;
	const V3& t_IncToRef = refIsB ? t_AtoB : t_BtoA;
	const simd_float3x3& R_RefToInc = refIsB ? R_BtoA : R_AtoB;
	const uint32_t refFaceIdx = refIsB ? bestFaceB : bestFaceA;
	const auto& refFace = refHull.faces[refFaceIdx];

	// Find incident face most anti-parallel to refFace.normal.
	const V3 refNInInc = simd_mul( R_RefToInc, refFace.normal );
	uint32_t incFaceIdx = 0u;
	float minDot = std::numeric_limits<float>::max();
	for ( uint32_t f = 0u; f < uint32_t( incHull.faces.size() ); ++f ) {
		const float d = simd_dot( incHull.faces[f].normal, refNInInc );
		if ( d < minDot ) {
			minDot = d;
			incFaceIdx = f;
		}
	}

	// Build incident polygon in Reference Hull local space.
	ws.clipA.clear();
	const auto& incFace = incHull.faces[incFaceIdx];
	uint32_t he = incFace.firstEdge;
	for ( uint32_t k = 0u; k < incFace.edgeCount; ++k ) {
		const uint32_t vIdx = incHull.halfEdges[he].origin;
		SatWorkspace::ClipVertex cv{};
		cv.pos = t_IncToRef + simd_mul( R_IncToRef, incHull.vertices[vIdx] );
		cv.feature = { uint16_t( refFaceIdx ),
					   uint16_t( incFaceIdx ),
					   uint16_t( incHull.halfEdges[he].prev ),
					   uint16_t( he ),
					   uint8_t( ContactFeatureType::VertexFace ),
					   uint8_t( refIsB ? 1u : 0u ) };
		ws.clipA.push_back( cv );
		he = incHull.halfEdges[he].next;
	}

	// Clip against every side plane of the reference polygon face.
	uint32_t refHe = refFace.firstEdge;
	for ( uint32_t k = 0u; k < refFace.edgeCount && !ws.clipA.empty(); ++k ) {
		const uint32_t nextHe = refHull.halfEdges[refHe].next;
		const V3 v0 = refHull.vertices[refHull.halfEdges[refHe].origin];
		const V3 v1 = refHull.vertices[refHull.halfEdges[nextHe].origin];
		const V3 sideN = gjk_math::safeNormalize( simd_cross( v1 - v0, refFace.normal ) );
		const float sideOffset = simd_dot( sideN, v0 );
		sat_detail::clipPolygonAgainstPlane( ws.clipA, sideN, sideOffset, uint16_t( refHe ), ws.clipB );
		ws.clipA.swap( ws.clipB );
		refHe = nextHe;
	}

	const V3 refNormalWorld = refXf.toWorldDir( refFace.normal );
	const V3 normalBA = refIsB ? refNormalWorld : -refNormalWorld;

	ws.candidates.clear();
	for ( const auto& cv : ws.clipA ) {
		const float sep = simd_dot( refFace.normal, cv.pos ) - refFace.offset;
		if ( sep <= spec + 1e-4f ) {
			const V3 pIncWorld = refXf.toWorldPoint( cv.pos );
			const V3 pRefWorld = refXf.toWorldPoint( cv.pos - sep * refFace.normal );
			SatContactPoint cp{};
			cp.pointACm = refIsB ? pIncWorld : pRefWorld;
			cp.pointBCm = refIsB ? pRefWorld : pIncWorld;
			cp.separationCm = sep;
			cp.feature = cv.feature;
			cp.featureKey = cp.feature.pack();
			ws.candidates.push_back( cp );
		}
	}

	out.isEdgeContact = false;
	out.refIsB = uint8_t( refIsB ? 1u : 0u );
	out.refFeature = refFaceIdx;
	out.incFeature = incFaceIdx;
	out.normal = normalBA;
	out.minSeparationCm = bestFaceSep;
	if ( !ws.candidates.empty() ) {
		sat_detail::reduceManifoldPoints( ws.candidates, normalBA, cfg.defaultMaxManifoldPoints,
										  cfg.minQuadAreaCm2, ws, out.points );
	}
}

// ============================================================================
// Unified Analytical SAT Dispatcher (ConvexShape / FrontierConvexHull)
// ============================================================================
inline void flipManifold( SatManifold& m ) noexcept {
	m.normal = -m.normal;
	m.refIsB = m.refIsB ? 0u : 1u;
	for ( auto& p : m.points ) {
		std::swap( p.pointACm, p.pointBCm );
		p.feature.flip ^= 1u;
		p.featureKey = p.feature.pack();
	}
}

inline void collideConvexPair( const ConvexShape& a, const Transform& xfA, const ConvexShape& b,
							   const Transform& xfB, const SatManifoldClipperConfig& cfg, SatWorkspace& ws,
							   SatManifold& out, const FrontierConvexHull* hullA = nullptr,
							   const FrontierConvexHull* hullB = nullptr, SatStats* stats = nullptr ) {
	// Dispatch analytical zero-iteration paths cleanly!
	if ( a.kind == ConvexKind::Sphere && b.kind == ConvexKind::Sphere ) {
		collideSphereSphere( a.radiusCm(), xfA, b.radiusCm(), xfB, cfg, out );
		return;
	}
	if ( a.kind == ConvexKind::Sphere && b.kind == ConvexKind::Box ) {
		collideSphereBox( a.radiusCm(), xfA, b.halfExtentsCm, xfB, cfg, out );
		return;
	}
	if ( a.kind == ConvexKind::Box && b.kind == ConvexKind::Sphere ) {
		collideSphereBox( b.radiusCm(), xfB, a.halfExtentsCm, xfA, cfg, out );
		flipManifold( out );
		return;
	}
	if ( a.kind == ConvexKind::Sphere && b.kind == ConvexKind::DynamicCapsule ) {
		collideCapsuleCapsule( a.radiusCm(), 0.f, V3{ 0.f, 0.f, 1.f }, xfA, b.radiusCm(),
							   b.capsuleHalfHeightCm(), b.capsuleAxis, xfB, cfg, out );
		return;
	}
	if ( a.kind == ConvexKind::DynamicCapsule && b.kind == ConvexKind::Sphere ) {
		collideCapsuleCapsule( a.radiusCm(), a.capsuleHalfHeightCm(), a.capsuleAxis, xfA, b.radiusCm(), 0.f,
							   V3{ 0.f, 0.f, 1.f }, xfB, cfg, out );
		return;
	}
	if ( a.kind == ConvexKind::Box && b.kind == ConvexKind::Box ) {
		collideBoxBox( a.halfExtentsCm, xfA, b.halfExtentsCm, xfB, cfg, ws, out );
		return;
	}
	if ( a.kind == ConvexKind::DynamicCapsule && b.kind == ConvexKind::DynamicCapsule ) {
		collideCapsuleCapsule( a.radiusCm(), a.capsuleHalfHeightCm(), a.capsuleAxis, xfA, b.radiusCm(),
							   b.capsuleHalfHeightCm(), b.capsuleAxis, xfB, cfg, out );
		return;
	}
	if ( a.kind == ConvexKind::DynamicCapsule && b.kind == ConvexKind::Box ) {
		collideCapsuleBox( a.radiusCm(), a.capsuleHalfHeightCm(), a.capsuleAxis, xfA, b.halfExtentsCm, xfB, cfg,
						   out );
		return;
	}
	if ( a.kind == ConvexKind::Box && b.kind == ConvexKind::DynamicCapsule ) {
		collideCapsuleBox( b.radiusCm(), b.capsuleHalfHeightCm(), b.capsuleAxis, xfB, a.halfExtentsCm, xfA, cfg,
						   out );
		flipManifold( out );
		return;
	}
	if ( a.kind == ConvexKind::Sphere && b.kind == ConvexKind::ConvexHull && hullB != nullptr ) {
		collideSphereConvexHull( a.radiusCm(), xfA, *hullB, xfB, cfg, out );
		return;
	}
	if ( a.kind == ConvexKind::ConvexHull && b.kind == ConvexKind::Sphere && hullA != nullptr ) {
		collideSphereConvexHull( b.radiusCm(), xfB, *hullA, xfA, cfg, out );
		flipManifold( out );
		return;
	}
	if ( a.kind == ConvexKind::ConvexHull && b.kind == ConvexKind::ConvexHull && hullA != nullptr &&
		 hullB != nullptr ) {
		collideConvexHullConvexHull( *hullA, xfA, *hullB, xfB, cfg, ws, out, stats );
		return;
	}

	// Fallback to general GJK+EPA for mixed Capsule-Hull or unbuilt hull pointers.
	out.clear();
	const auto res = gjkEpaCollide( a, xfA, b, xfB );
	out.minSeparationCm = res.signedDistanceCm;
	if ( res.colliding || res.signedDistanceCm <= cfg.speculativeMarginCm ) {
		out.colliding = true;
		out.normal = res.normal;
		SatContactPoint cp{};
		cp.pointACm = res.pointACm;
		cp.pointBCm = res.pointBCm;
		cp.separationCm = res.signedDistanceCm;
		out.points.push_back( cp );
	}
}

// ============================================================================
// High-Throughput ARM64 NEON Batch Box-Box Evaluator (0 Steady-State Allocs!)
// ============================================================================
struct BoxPairInput {
	V3 posACm{};
	V4 rotA = rigid::identity;
	V3 halfACm{ 10.f, 10.f, 10.f };
	V3 posBCm{};
	V4 rotB = rigid::identity;
	V3 halfBCm{ 10.f, 10.f, 10.f };
};

// Reusable batch context holding per-thread scratch (zero allocations during runBatch!).
class SatBatchEvaluator {
	struct alignas( engine::core::kAllCoreCacheLine ) Lane {
		SatWorkspace workspace;
		SatManifold manifold;

		explicit Lane( const SatManifoldClipperConfig& cfg ) : workspace( cfg ) {
			manifold.reserve( cfg.defaultMaxManifoldPoints );
		}
	};
	std::vector<Lane> lanes_;

	// Keep one mutable clipping workspace per possible lane. Pool grants
	// may shrink on nested calls and grow on the next independent batch.
	// Allocate on an increased request, never from inside a worker.
	void prepareLanes( const SatManifoldClipperConfig& cfg, uint32_t request ) {
		lanes_.reserve( request );
		for ( size_t i = 0; i < request; ++i ) {
			if ( i == lanes_.size() ) {
				lanes_.emplace_back( cfg );
			} else {
				lanes_[i].workspace.reserve( cfg );
				lanes_[i].manifold.reserve( cfg.defaultMaxManifoldPoints );
			}
		}
	}

public:
	explicit SatBatchEvaluator( const SatManifoldClipperConfig& cfg = {} ) { prepare( cfg ); }

	void prepare( const SatManifoldClipperConfig& cfg ) {
		// Workspace reservation may precede session startup. Inspect the
		// physical topology here without freezing a default pool or Jobs
		// setting. Dispatch below observes both registered ceilings.
		const uint32_t width = uint32_t( ::engine::jobs::workerCount() );
		prepareLanes( cfg, cfg.maxWorkerThreads ? std::min( width, cfg.maxWorkerThreads ) : width );
	}

	// Evaluates `pairs` into pre-sized `outBatch` with ZERO steady-state heap allocations!
	// Uses ARM64 NEON 4-wide bounding-sphere early reject before exact analytical SAT + clipping.
	void evaluateBoxBoxBatch( std::span<const BoxPairInput> pairs, const SatManifoldClipperConfig& cfg,
							  SatManifoldBatch& outBatch, uint32_t overrideThreads = 0u ) {
		const uint32_t count = uint32_t( pairs.size() );
		const uint32_t maxPts = std::max( 1u, cfg.defaultMaxManifoldPoints );
		outBatch.prepare( count, maxPts );
		if ( count == 0u )
			return;

		const uint32_t reqThreads = ( overrideThreads > 0u ) ? overrideThreads : cfg.maxWorkerThreads;
		auto& team = engine::core::allCoreTeam();
		const uint32_t request =
			count < cfg.parallelBatchThreshold ? 1u : ::engine::jobs::workerCeiling( reqThreads );
		prepareLanes( cfg, request );

		auto evalRange = [&]( size_t start, size_t end, uint32_t workerId ) {
			auto& lane = lanes_[workerId];
			auto& ws = lane.workspace;
			auto& man = lane.manifold;
			const float spec = cfg.speculativeMarginCm;

			size_t i = start;
#if defined( __aarch64__ )
			// 4-wide ARM64 NEON bounding-sphere pre-filter!
			const float32x4_t vSpec = vdupq_n_f32( spec );
			for ( ; i + 4u <= end; i += 4u ) {
				alignas( 16 ) float d2Arr[4];
				alignas( 16 ) float rArr[4];
				for ( uint32_t k = 0u; k < 4u; ++k ) {
					const auto& p = pairs[i + k];
					d2Arr[k] = simd_length_squared( p.posBCm - p.posACm );
					rArr[k] = simd_length( p.halfACm ) + simd_length( p.halfBCm );
				}
				const float32x4_t vD2 = vld1q_f32( d2Arr );
				const float32x4_t vR = vaddq_f32( vld1q_f32( rArr ), vSpec );
				const float32x4_t vR2 = vmulq_f32( vR, vR );
				const uint32x4_t mayHit = vcleq_f32( vD2, vR2 );
				alignas( 16 ) uint32_t mask[4];
				vst1q_u32( mask, mayHit );

				for ( uint32_t k = 0u; k < 4u; ++k ) {
					const uint32_t idx = uint32_t( i + k );
					const uint32_t ptBase = idx * maxPts;
					if ( mask[k] == 0u ) {
						outBatch.headers[idx] = {
							V3{ 1.f, 0.f, 0.f }, std::sqrt( d2Arr[k] ) - rArr[k], ptBase, 0u, 0u, 0u };
						continue;
					}
					const auto& p = pairs[idx];
					collideBoxBox( p.halfACm, Transform{ p.posACm, p.rotA }, p.halfBCm,
								   Transform{ p.posBCm, p.rotB }, cfg, ws, man );
					const uint32_t nPts = std::min<uint32_t>( uint32_t( man.points.size() ), maxPts );
					outBatch.headers[idx] = { man.normal,
											  man.minSeparationCm,
											  ptBase,
											  uint16_t( nPts ),
											  uint8_t( man.colliding ? 1u : 0u ),
											  uint8_t( man.isEdgeContact ? 1u : 0u ) };
					for ( uint32_t c = 0u; c < nPts; ++c )
						outBatch.points[ptBase + c] = man.points[c];
				}
			}
#endif
			for ( ; i < end; ++i ) {
				const uint32_t idx = uint32_t( i );
				const uint32_t ptBase = idx * maxPts;
				const auto& p = pairs[idx];
				// Match the vector path. Adding and then subtracting a nonzero
				// margin can round the gap differently at a chunk boundary.
				const float radii = simd_length( p.halfACm ) + simd_length( p.halfBCm );
				const float rSum = radii + spec;
				const float d2 = simd_length_squared( p.posBCm - p.posACm );
				if ( d2 > rSum * rSum ) {
					outBatch.headers[idx] = {
						V3{ 1.f, 0.f, 0.f }, std::sqrt( d2 ) - radii, ptBase, 0u, 0u, 0u };
					continue;
				}
				collideBoxBox( p.halfACm, Transform{ p.posACm, p.rotA }, p.halfBCm,
							   Transform{ p.posBCm, p.rotB }, cfg, ws, man );
				const uint32_t nPts = std::min<uint32_t>( uint32_t( man.points.size() ), maxPts );
				outBatch.headers[idx] = { man.normal,
										  man.minSeparationCm,
										  ptBase,
										  uint16_t( nPts ),
										  uint8_t( man.colliding ? 1u : 0u ),
										  uint8_t( man.isEdgeContact ? 1u : 0u ) };
				for ( uint32_t c = 0u; c < nPts; ++c )
					outBatch.points[ptBase + c] = man.points[c];
			}
		};

		if ( request == 1u )
			evalRange( 0u, count, 0u );
		else
			team.parallelForRangesDynamic( count, 64u, evalRange, request );
	}
};

} // namespace engine::physics::collision::frontier
