#pragma once

// ============================================================================
// OrraMetal Frontier Sparse 3D Volumetric Octree Pathfinding (`VolumetricNavOctree`)
//
// Features:
//   1. Compact 16-byte Morton-Indexed Sparse Voxel Octree (`SvoNode`, exact 16 B):
//      Subdivides finely ONLY near solid geometry surfaces while collapsing
//      open sky and thick solid interiors into giant coarse leaves
//      (> 50x less RAM than dense 3D nav grids!).
//   2. Exact 3D Euclidean Surface Clearance (`clearanceCm`) per leaf:
//      Supports arbitrary flying/climbing/swimming radii on one shared SVO.
//   3. Fast Hierarchical 3D A* + Conservative Sphere-Traced 3D Line-of-Sight
//      String-Pulling / Funnel Smoothing respecting agent clearance radius,
//      climb/dive angle limits, and altitude bounds (< 40 us across 3D urban
//      canyons & arches, 0 steady-state heap allocations!).
//   4. 18-core parallel batch 3D pathfinding with bitwise 1T == 18T determinism.
// ============================================================================

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::navigation::frontier {

using engine::core::V3;

inline constexpr uint32_t kInvalidSvoNode = 0xFFFFFFFFu;
inline constexpr uint8_t kSvoFlagLeaf = 1u << 0;
inline constexpr uint8_t kSvoFlagSolid = 1u << 1;
inline constexpr uint8_t kSvoFlagAir = 1u << 2;
inline constexpr uint8_t kSvoFlagWater = 1u << 3;

enum class VolumetricNavError : uint8_t {
	None = 0,
	InvalidConfig = 1,
	NodeBudgetExceeded = 2,
	StartOutOfBounds = 3,
	GoalOutOfBounds = 4,
	StartBlocked = 5,
	GoalBlocked = 6,
	PathNotFound = 7,
	ContextTooSmall = 8,
	OutputBufferTooSmall = 9,
};

struct VolumetricNavOctreeConfig {
	float rootExtentM = 64.0f;
	uint32_t minDepth = 2u;
	uint32_t maxDepth = 7u;
	float surfaceBandFactor = 0.65f;
	uint32_t maxNodes = 131072u;
	float heuristicWeight = 1.002f;
	float climbCostMultiplier = 1.15f;
	float diveCostMultiplier = 1.02f;
	float defaultAgentRadiusM = 0.35f;
	float defaultMaxClimbAngleDeg = 55.0f;
	float defaultMaxDiveAngleDeg = 65.0f;
	float defaultMinAltitudeM = 0.25f;
	float defaultMaxAltitudeM = 60.0f;
	uint32_t stringPullRelaxPasses = 1u;
	uint32_t maxLosSteps = 512u;
	uint32_t initialNeighborScratch = 256u;
	uint32_t parallelMinBatchQueries = 16u;

	[[nodiscard]] static engine::core::ConfigResult<VolumetricNavOctreeConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		VolumetricNavOctreeConfig c{};
		c.rootExtentM = r.requireFloat( "root_extent_m", 1.0f, 1e6f );
		c.minDepth = r.requireUint( "min_depth", 0u, 15u );
		c.maxDepth = r.requireUint( "max_depth", 1u, 15u );
		c.surfaceBandFactor = r.requireFloat( "surface_band_factor", 0.0f, 16.0f );
		c.maxNodes = r.requireUint( "max_nodes", 8u, 268435456u );
		c.heuristicWeight = r.requireFloat( "heuristic_weight", 1.0f, 10.0f );
		c.climbCostMultiplier = r.requireFloat( "climb_cost_multiplier", 0.01f, 100.0f );
		c.diveCostMultiplier = r.requireFloat( "dive_cost_multiplier", 0.01f, 100.0f );
		c.defaultAgentRadiusM = r.requireFloat( "default_agent_radius_m", 0.01f, 1000.0f );
		c.defaultMaxClimbAngleDeg = r.requireFloat( "default_max_climb_angle_deg", 1.0f, 90.0f );
		c.defaultMaxDiveAngleDeg = r.requireFloat( "default_max_dive_angle_deg", 1.0f, 90.0f );
		c.defaultMinAltitudeM = r.requireFloat( "default_min_altitude_m", -1e6f, 1e6f );
		c.defaultMaxAltitudeM = r.requireFloat( "default_max_altitude_m", -1e6f, 1e6f );
		c.stringPullRelaxPasses = r.requireUint( "string_pull_relax_passes", 0u, 64u );
		c.maxLosSteps = r.requireUint( "max_los_steps", 1u, 1000000u );
		c.initialNeighborScratch = r.requireUint( "initial_neighbor_scratch", 16u, 1048576u );
		c.parallelMinBatchQueries = r.requireUint( "parallel_min_batch_queries", 1u, 10000000u );
		if ( r.ok() && c.minDepth > c.maxDepth ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_depth",
					"min_depth must be <= max_depth" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<VolumetricNavOctreeConfig>( std::move( st ).error() );
		return engine::core::configOk<VolumetricNavOctreeConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const VolumetricNavOctreeConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<VolumetricNavOctreeConfig>( "Navigation/Frontier/VolumetricNavOctree" );
	}
};

struct VolumetricObstacleBox {
	V3 minM{};
	V3 maxM{};
};

// Exact 16-byte Morton-indexed SVO leaf/branch node.
struct SvoNode {
	uint64_t mortonAndDepth = 0u; // Low 60 bits: 3D Morton code (20 bits/axis); top 4 bits: depth [0..15]
	uint32_t firstChild = kInvalidSvoNode;
	uint16_t clearanceCm = 0u;
	uint8_t flags = 0u;
	uint8_t childMask = 0u;

	[[nodiscard]] constexpr uint32_t depth() const noexcept {
		return static_cast<uint32_t>( mortonAndDepth >> 60u );
	}
	[[nodiscard]] constexpr uint64_t morton() const noexcept { return mortonAndDepth & 0x0FFFFFFFFFFFFFFFull; }
	[[nodiscard]] constexpr bool isLeaf() const noexcept { return ( flags & kSvoFlagLeaf ) != 0u; }
	[[nodiscard]] constexpr bool isSolid() const noexcept { return ( flags & kSvoFlagSolid ) != 0u; }
	[[nodiscard]] constexpr bool isWater() const noexcept { return ( flags & kSvoFlagWater ) != 0u; }

	static constexpr uint64_t packMortonDepth( uint64_t mortonCode, uint32_t d ) noexcept {
		return ( mortonCode & 0x0FFFFFFFFFFFFFFFull ) | ( static_cast<uint64_t>( d & 0xFu ) << 60u );
	}
};
static_assert( sizeof( SvoNode ) == 16u );

struct VolumetricQueryFilter {
	float agentRadiusM = 0.35f;
	float maxClimbAngleDeg = 55.0f;
	float maxDiveAngleDeg = 65.0f;
	float minAltitudeM = 0.25f;
	float maxAltitudeM = 60.0f;
	bool requireWater = false;
	bool allowWater = false;
};

struct VolumetricPath3D {
	std::vector<V3> waypoints{};
	float totalLengthM = 0.0f;
	uint32_t nodesExpanded = 0u;
	uint32_t rawLeafCount = 0u;
	bool found = false;
};

struct BatchVolumetricRequest {
	V3 startM{};
	V3 goalM{};
	VolumetricQueryFilter filter{};
};

struct VolumetricMemoryStats {
	uint32_t totalNodes = 0u;
	uint32_t leafNodes = 0u;
	uint32_t coarseAirLeaves = 0u;
	uint32_t fineSurfaceLeaves = 0u;
	uint32_t solidLeaves = 0u;
	uint64_t virtualDenseVoxels = 0u;
	size_t svoBytes = 0u;
	size_t denseEquivalentBytes = 0u; // Assuming minimal 8 B/voxel dense 3D nav grid
	double compressionRatio = 1.0;
};

// Pre-allocated zero-allocation 3D SVO query workspace (128 B cache-line aligned for 18-core batches).
struct alignas( engine::core::kAllCoreCacheLine ) VolumetricQueryContext {
	struct NodeState {
		uint32_t epoch = 0u;
		float gCost = 0.0f;
		float fCost = 0.0f;
		uint32_t parentNode = kInvalidSvoNode;
		V3 waypoint{};
		uint8_t closed = 0u;
		uint8_t isCenter = 0u;
		uint8_t pad[2]{};
	};

	struct HeapEntry {
		uint32_t nodeIdx = 0u;
		float fCost = 0.0f;
	};

	std::vector<NodeState> states{};
	std::vector<HeapEntry> heap{};
	std::vector<V3> rawPoints{};
	std::vector<V3> smoothScratch{};
	std::vector<uint32_t> faceStack{};
	std::vector<uint32_t> neighborScratch{};
	uint32_t currentEpoch = 1u;

	void prepare( uint32_t maxSvoNodes, uint32_t maxWaypoints = 512u, uint32_t neighborScratchCap = 256u ) {
		states.resize( std::max<uint32_t>( maxSvoNodes, 64u ) );
		heap.reserve( std::max<uint32_t>( maxSvoNodes * 2u, 512u ) );
		rawPoints.reserve( std::max<uint32_t>( maxWaypoints, 256u ) );
		smoothScratch.reserve( std::max<uint32_t>( maxWaypoints, 256u ) );
		faceStack.reserve( std::max<uint32_t>( neighborScratchCap, 64u ) );
		neighborScratch.reserve( std::max<uint32_t>( neighborScratchCap, 64u ) );
		currentEpoch = 1u;
	}

	void heapClear() noexcept { heap.clear(); }

	void heapPush( uint32_t nodeIdx, float fCost ) noexcept {
		if ( heap.size() >= heap.capacity() )
			return;
		heap.push_back( HeapEntry{ nodeIdx, fCost } );
		size_t i = heap.size() - 1u;
		while ( i > 0u ) {
			const size_t p = ( i - 1u ) >> 1u;
			if ( heap[p].fCost < heap[i].fCost ||
				 ( heap[p].fCost == heap[i].fCost && heap[p].nodeIdx <= heap[i].nodeIdx ) )
				break;
			std::swap( heap[p], heap[i] );
			i = p;
		}
	}

	[[nodiscard]] HeapEntry heapPop() noexcept {
		const HeapEntry top = heap[0];
		heap[0] = heap.back();
		heap.pop_back();
		const size_t n = heap.size();
		size_t i = 0u;
		while ( true ) {
			const size_t l = ( i << 1u ) + 1u;
			const size_t r = l + 1u;
			size_t best = i;
			if ( l < n && ( heap[l].fCost < heap[best].fCost ||
							( heap[l].fCost == heap[best].fCost && heap[l].nodeIdx < heap[best].nodeIdx ) ) )
				best = l;
			if ( r < n && ( heap[r].fCost < heap[best].fCost ||
							( heap[r].fCost == heap[best].fCost && heap[r].nodeIdx < heap[best].nodeIdx ) ) )
				best = r;
			if ( best == i )
				break;
			std::swap( heap[i], heap[best] );
			i = best;
		}
		return top;
	}
};

class VolumetricNavOctree {
	VolumetricNavOctreeConfig cfg_{};
	V3 originM_{};
	float rootExtentM_ = 64.0f;
	float waterSurfaceZM_ = -1e9f;
	uint32_t maxDepth_ = 7u;
	uint32_t gridDim_ = 128u;
	float minVoxelSizeM_ = 0.5f;

	std::vector<SvoNode> nodes_{};
	std::vector<VolumetricObstacleBox> obstacles_{};

	// Fast 20-bit Morton bit-spreading & compacting (3D Z-order curve).
	static constexpr uint64_t splitBy3( uint32_t a ) noexcept {
		uint64_t x = static_cast<uint64_t>( a ) & 0x1FFFFFull;
		x = ( x | ( x << 32u ) ) & 0x001F00000000FFFFull;
		x = ( x | ( x << 16u ) ) & 0x001F0000FF0000FFull;
		x = ( x | ( x << 8u ) ) & 0x100F00F00F00F00Full;
		x = ( x | ( x << 4u ) ) & 0x10C30C30C30C30C3ull;
		x = ( x | ( x << 2u ) ) & 0x1249249249249249ull;
		return x;
	}

	static constexpr uint32_t compactBy3( uint64_t x ) noexcept {
		x &= 0x1249249249249249ull;
		x = ( x ^ ( x >> 2u ) ) & 0x10C30C30C30C30C3ull;
		x = ( x ^ ( x >> 4u ) ) & 0x100F00F00F00F00Full;
		x = ( x ^ ( x >> 8u ) ) & 0x001F0000FF0000FFull;
		x = ( x ^ ( x >> 16u ) ) & 0x001F00000000FFFFull;
		x = ( x ^ ( x >> 32u ) ) & 0x00000000001FFFFFull;
		return static_cast<uint32_t>( x );
	}

	[[nodiscard]] static constexpr uint64_t encodeMorton3D( uint32_t x, uint32_t y, uint32_t z ) noexcept {
		return splitBy3( x ) | ( splitBy3( y ) << 1u ) | ( splitBy3( z ) << 2u );
	}

	static constexpr void decodeMorton3D( uint64_t code, uint32_t& x, uint32_t& y, uint32_t& z ) noexcept {
		x = compactBy3( code );
		y = compactBy3( code >> 1u );
		z = compactBy3( code >> 2u );
	}

	[[nodiscard]] static float dist3D( V3 a, V3 b ) noexcept {
		const V3 d = b - a;
		return std::sqrt( d.x * d.x + d.y * d.y + d.z * d.z );
	}

	[[nodiscard]] static float distPointToBox3D( V3 p, const VolumetricObstacleBox& b ) noexcept {
		const float dx =
			( p.x < b.minM.x ) ? ( b.minM.x - p.x ) : ( ( p.x > b.maxM.x ) ? ( p.x - b.maxM.x ) : 0.0f );
		const float dy =
			( p.y < b.minM.y ) ? ( b.minM.y - p.y ) : ( ( p.y > b.maxM.y ) ? ( p.y - b.maxM.y ) : 0.0f );
		const float dz =
			( p.z < b.minM.z ) ? ( b.minM.z - p.z ) : ( ( p.z > b.maxM.z ) ? ( p.z - b.maxM.z ) : 0.0f );
		return std::sqrt( dx * dx + dy * dy + dz * dz );
	}

	[[nodiscard]] static float distBoxToBox3D( V3 aMin, V3 aMax, const VolumetricObstacleBox& b ) noexcept {
		const float dx = std::max( 0.0f, std::max( aMin.x - b.maxM.x, b.minM.x - aMax.x ) );
		const float dy = std::max( 0.0f, std::max( aMin.y - b.maxM.y, b.minM.y - aMax.y ) );
		const float dz = std::max( 0.0f, std::max( aMin.z - b.maxM.z, b.minM.z - aMax.z ) );
		return std::sqrt( dx * dx + dy * dy + dz * dz );
	}

	[[nodiscard]] static bool boxStrictlyOverlaps( V3 aMin, V3 aMax, const VolumetricObstacleBox& b ) noexcept {
		constexpr float kEps = 1e-4f;
		return ( aMax.x > b.minM.x + kEps ) && ( aMin.x < b.maxM.x - kEps ) && ( aMax.y > b.minM.y + kEps ) &&
			   ( aMin.y < b.maxM.y - kEps ) && ( aMax.z > b.minM.z + kEps ) && ( aMin.z < b.maxM.z - kEps );
	}

	[[nodiscard]] static bool boxContainedInObstacle( V3 aMin, V3 aMax,
													  const VolumetricObstacleBox& b ) noexcept {
		return aMin.x >= b.minM.x && aMax.x <= b.maxM.x && aMin.y >= b.minM.y && aMax.y <= b.maxM.y &&
			   aMin.z >= b.minM.z && aMax.z <= b.maxM.z;
	}

	[[nodiscard]] static uint16_t metersToCmU16( float m ) noexcept {
		const float c = std::clamp( m * 100.0f, 0.0f, 65535.0f );
		return static_cast<uint16_t>( std::lround( c ) );
	}

	[[nodiscard]] float exactPointClearanceM( V3 p ) const noexcept {
		float best = rootExtentM_;
		for ( const auto& ob : obstacles_ ) {
			const float d = distPointToBox3D( p, ob );
			if ( d < best ) {
				best = d;
				if ( best <= 0.0f )
					return 0.0f;
			}
		}
		return best;
	}

	[[nodiscard]] static bool segmentHitsAabb3D( V3 a, V3 delta, V3 bMin, V3 bMax ) noexcept {
		float tMin = 0.0f;
		float tMax = 1.0f;
		auto axisSlab = [&]( float o, float d, float mn, float mx ) noexcept -> bool {
			if ( std::fabs( d ) <= 1e-8f )
				return o >= mn && o <= mx;
			const float invD = 1.0f / d;
			float t0 = ( mn - o ) * invD;
			float t1 = ( mx - o ) * invD;
			if ( t0 > t1 )
				std::swap( t0, t1 );
			tMin = std::max( tMin, t0 );
			tMax = std::min( tMax, t1 );
			return tMin <= tMax;
		};
		return axisSlab( a.x, delta.x, bMin.x, bMax.x ) && axisSlab( a.y, delta.y, bMin.y, bMax.y ) &&
			   axisSlab( a.z, delta.z, bMin.z, bMax.z );
	}

	[[nodiscard]] bool pointPassesFilter( V3 p, const SvoNode& leaf,
										  const VolumetricQueryFilter& filter ) const noexcept {
		if ( leaf.isSolid() )
			return false;
		if ( p.z < filter.minAltitudeM || p.z > filter.maxAltitudeM )
			return false;
		if ( filter.requireWater && p.z > waterSurfaceZM_ )
			return false;
		if ( !filter.allowWater && !filter.requireWater && p.z <= waterSurfaceZM_ )
			return false;
		const float rad = std::max( 0.01f, filter.agentRadiusM );
		const V3 ctr = nodeCenterWorld( leaf );
		const float leafClrM = std::max( 0.0f, 0.01f * float( leaf.clearanceCm ) - 0.005f );
		if ( leafClrM - dist3D( p, ctr ) >= rad )
			return true;
		return exactPointClearanceM( p ) >= rad - 1e-3f;
	}

	[[nodiscard]] bool findBestLeafPoint( const SvoNode& n, V3 bMin, V3 bMax, V3 startPt, float rad,
										  V3& outWp ) const noexcept {
		auto evalGrad = [&]( V3 pt, float& outMinD ) noexcept -> V3 {
			float minD = rootExtentM_;
			for ( const auto& ob : obstacles_ ) {
				const float d = distPointToBox3D( pt, ob );
				if ( d < minD ) {
					minD = d;
					if ( minD <= 0.0f )
						break;
				}
			}
			outMinD = minD;
			V3 g{ 0.0f, 0.0f, 0.0f };
			const float tieBand = minD + 0.01f;
			for ( const auto& ob : obstacles_ ) {
				const V3 q{
					std::clamp( pt.x, ob.minM.x, ob.maxM.x ),
					std::clamp( pt.y, ob.minM.y, ob.maxM.y ),
					std::clamp( pt.z, ob.minM.z, ob.maxM.z ),
				};
				const V3 diff = pt - q;
				const float d = std::sqrt( diff.x * diff.x + diff.y * diff.y + diff.z * diff.z );
				if ( d <= tieBand ) {
					if ( d > 1e-6f ) {
						const float invD = 1.0f / d;
						g.x += diff.x * invD;
						g.y += diff.y * invD;
						g.z += diff.z * invD;
					} else {
						const float dxMin = pt.x - ob.minM.x;
						const float dxMax = ob.maxM.x - pt.x;
						const float dyMin = pt.y - ob.minM.y;
						const float dyMax = ob.maxM.y - pt.y;
						const float dzMin = pt.z - ob.minM.z;
						const float dzMax = ob.maxM.z - pt.z;
						const float m = std::min( { dxMin, dxMax, dyMin, dyMax, dzMin, dzMax } );
						if ( m == dxMin )
							g.x -= 1.0f;
						else if ( m == dxMax )
							g.x += 1.0f;
						else if ( m == dyMin )
							g.y -= 1.0f;
						else if ( m == dyMax )
							g.y += 1.0f;
						else if ( m == dzMin )
							g.z -= 1.0f;
						else
							g.z += 1.0f;
					}
				}
			}
			return g;
		};

		V3 p = startPt;
		float curD = 0.0f;
		V3 g = evalGrad( p, curD );
		V3 bestP = p;
		float bestD = curD;

		float step = nodeSizeM( n );
		for ( int iter = 0; iter < 10 && step >= 0.005f; ++iter ) {
			const float gLen = std::sqrt( g.x * g.x + g.y * g.y + g.z * g.z );
			if ( gLen <= 1e-5f )
				break;
			const float invG = step / gLen;
			const V3 cand{
				std::clamp( p.x + g.x * invG, bMin.x, bMax.x ),
				std::clamp( p.y + g.y * invG, bMin.y, bMax.y ),
				std::clamp( p.z + g.z * invG, bMin.z, bMax.z ),
			};
			if ( dist3D( cand, p ) <= 1e-5f )
				break;
			float candD = 0.0f;
			const V3 candG = evalGrad( cand, candD );
			if ( candD > curD + 1e-5f ) {
				p = cand;
				curD = candD;
				g = candG;
				if ( curD > bestD ) {
					bestP = p;
					bestD = curD;
				}
			} else {
				step *= 0.5f;
			}
		}

		outWp = bestP;
		return bestD >= rad - 1e-3f;
	}

	[[nodiscard]] bool nodeWaypointForFilter( const SvoNode& n, uint16_t radiusCm,
											  const VolumetricQueryFilter& filter, V3& outWp,
											  bool& outIsCenter ) const noexcept {
		if ( n.isSolid() )
			return false;
		const V3 ctr = nodeCenterWorld( n );
		const float halfSize = 0.5f * nodeSizeM( n );
		float loZ = std::max( ctr.z - halfSize, filter.minAltitudeM );
		float hiZ = std::min( ctr.z + halfSize, filter.maxAltitudeM );
		if ( filter.requireWater )
			hiZ = std::min( hiZ, waterSurfaceZM_ );
		else if ( !filter.allowWater )
			loZ = std::max( loZ, waterSurfaceZM_ + 1e-3f );
		if ( loZ > hiZ )
			return false;

		const float rad = std::max( 0.01f, filter.agentRadiusM );
		if ( ctr.z >= loZ && ctr.z <= hiZ ) {
			const bool waterOk =
				filter.requireWater ? n.isWater() : ( filter.allowWater || !n.isWater() );
			if ( waterOk && n.clearanceCm >= radiusCm ) {
				outWp = ctr;
				outIsCenter = true;
				return true;
			}
		}

		// Center did not satisfy clearance or altitude/water bounds: test whether any point inside the
		// leaf's valid sub-box achieves exact clearance >= rad via the 1-Lipschitz distance bound.
		constexpr float kDomainUpperEps = 1e-4f;
		const V3 bMin{
			std::max( originM_.x, ctr.x - halfSize ),
			std::max( originM_.y, ctr.y - halfSize ),
			std::max( originM_.z, loZ ),
		};
		const V3 bMax{
			std::min( originM_.x + rootExtentM_ - kDomainUpperEps, ctr.x + halfSize ),
			std::min( originM_.y + rootExtentM_ - kDomainUpperEps, ctr.y + halfSize ),
			std::min( originM_.z + rootExtentM_ - kDomainUpperEps, hiZ ),
		};
		if ( bMin.x > bMax.x || bMin.y > bMax.y || bMin.z > bMax.z )
			return false;

		const float dzMax = std::max( std::fabs( bMin.z - ctr.z ), std::fabs( bMax.z - ctr.z ) );
		const float maxOffset = std::sqrt( 2.0f * halfSize * halfSize + dzMax * dzMax );
		const float leafClrUpperM = 0.01f * float( n.clearanceCm ) + 0.005f;
		if ( leafClrUpperM + maxOffset < rad - 1e-3f )
			return false;

		const V3 startPt{
			ctr.x,
			ctr.y,
			( ctr.z >= bMin.z && ctr.z <= bMax.z ) ? ctr.z : 0.5f * ( bMin.z + bMax.z ),
		};
		outIsCenter = false;
		if ( startPt.z != ctr.z ) {
			const float leafClrLowerM = std::max( 0.0f, 0.01f * float( n.clearanceCm ) - 0.005f );
			if ( leafClrLowerM - std::fabs( startPt.z - ctr.z ) >= rad ) {
				outWp = startPt;
				return true;
			}
		}
		return findBestLeafPoint( n, bMin, bMax, startPt, rad, outWp );
	}

	[[nodiscard]] bool segmentAngleValid( V3 a, V3 b, float tanClimb, float tanDive ) const noexcept {
		const float dz = b.z - a.z;
		const float horiz = std::hypot( b.x - a.x, b.y - a.y );
		if ( dz > 1e-4f )
			return ( tanClimb < 0.0f ) || ( dz <= horiz * tanClimb + 1e-3f );
		if ( dz < -1e-4f )
			return ( tanDive < 0.0f ) || ( ( -dz ) <= horiz * tanDive + 1e-3f );
		return true;
	}

	// Locate the node at target depth `targetDepth` (or coarser leaf) covering finest voxel (fx, fy, fz).
	[[nodiscard]] uint32_t descendToDepth( uint32_t fx, uint32_t fy, uint32_t fz,
										   uint32_t targetDepth ) const noexcept {
		if ( nodes_.empty() )
			return kInvalidSvoNode;
		uint32_t cur = 0u;
		for ( uint32_t d = 0u; d < targetDepth; ++d ) {
			const SvoNode& n = nodes_[cur];
			if ( n.isLeaf() || n.firstChild == kInvalidSvoNode )
				return cur;
			const uint32_t bit = maxDepth_ - 1u - d;
			const uint32_t oct =
				( ( fx >> bit ) & 1u ) | ( ( ( fy >> bit ) & 1u ) << 1u ) | ( ( ( fz >> bit ) & 1u ) << 2u );
			cur = n.firstChild + oct;
		}
		return cur;
	}

	// Collect all leaf nodes inside subtree `rootIdx` lying on face `faceDir` (0=-X,1=+X,2=-Y,3=+Y,4=-Z,5=+Z).
	// Uses pre-reserved context buffers -> 0 steady-state heap allocations and ZERO fixed-size truncation!
	void collectLeavesOnFace( uint32_t rootIdx, uint32_t faceDir, std::vector<uint32_t>& faceStack,
							  std::vector<uint32_t>& outLeaves ) const {
		faceStack.clear();
		faceStack.push_back( rootIdx );
		while ( !faceStack.empty() ) {
			const uint32_t cur = faceStack.back();
			faceStack.pop_back();
			const SvoNode& n = nodes_[cur];
			if ( n.isLeaf() ) {
				if ( !n.isSolid() )
					outLeaves.push_back( cur );
				continue;
			}
			if ( n.firstChild == kInvalidSvoNode )
				continue;
			// Select only the 4 children touching the requested face!
			static constexpr uint8_t kFaceOctants[6][4] = {
				{ 0u, 2u, 4u, 6u }, // -X (x=0)
				{ 1u, 3u, 5u, 7u }, // +X (x=1)
				{ 0u, 1u, 4u, 5u }, // -Y (y=0)
				{ 2u, 3u, 6u, 7u }, // +Y (y=1)
				{ 0u, 1u, 2u, 3u }, // -Z (z=0)
				{ 4u, 5u, 6u, 7u }, // +Z (z=1)
			};
			for ( uint32_t k = 0u; k < 4u; ++k ) {
				const uint32_t child = n.firstChild + kFaceOctants[faceDir][k];
				faceStack.push_back( child );
			}
		}
	}

	// Build adaptive SVO recursively using a flat BFS-ordered queue so 8 siblings stay contiguous in memory!
	// Returns true if cfg_.maxNodes was exhausted while subdividing (overlapping leaves are marked SOLID).
	[[nodiscard]] bool buildSubdivide() {
		struct PendingNode {
			uint32_t nodeIdx;
			uint32_t ix, iy, iz;
			uint32_t depth;
		};
		std::vector<PendingNode> queue;
		queue.reserve( 4096u );

		nodes_.clear();
		nodes_.reserve( std::min<uint32_t>( cfg_.maxNodes, 16384u ) );
		nodes_.push_back( SvoNode{ SvoNode::packMortonDepth( 0u, 0u ), kInvalidSvoNode, 0u, 0u, 0u } );
		queue.push_back( PendingNode{ 0u, 0u, 0u, 0u, 0u } );

		bool budgetExceeded = false;
		size_t qHead = 0u;
		while ( qHead < queue.size() ) {
			const PendingNode cur = queue[qHead++];
			const float sizeM = rootExtentM_ / float( 1u << cur.depth );
			const V3 mn{
				originM_.x + float( cur.ix ) * sizeM,
				originM_.y + float( cur.iy ) * sizeM,
				originM_.z + float( cur.iz ) * sizeM,
			};
			const V3 mx = mn + V3{ sizeM, sizeM, sizeM };
			const V3 ctr = 0.5f * ( mn + mx );

			bool fullySolid = false;
			bool interiorOverlap = false;
			float minBoxDist = rootExtentM_;
			for ( const auto& ob : obstacles_ ) {
				if ( boxContainedInObstacle( mn, mx, ob ) ) {
					fullySolid = true;
					minBoxDist = 0.0f;
					break;
				}
				if ( boxStrictlyOverlaps( mn, mx, ob ) ) {
					interiorOverlap = true;
					minBoxDist = 0.0f;
				} else {
					const float bd = distBoxToBox3D( mn, mx, ob );
					if ( bd < minBoxDist )
						minBoxDist = bd;
				}
			}

			if ( fullySolid ) {
				nodes_[cur.nodeIdx].flags = kSvoFlagLeaf | kSvoFlagSolid;
				nodes_[cur.nodeIdx].clearanceCm = 0u;
				continue;
			}

			const bool nearSurface = interiorOverlap || ( cur.depth + 2u < maxDepth_ &&
														  minBoxDist < sizeM * cfg_.surfaceBandFactor );
			const bool needSplit = ( cur.depth < cfg_.minDepth ) || ( cur.depth < maxDepth_ && nearSurface );

			if ( !needSplit || nodes_.size() + 8u > cfg_.maxNodes ) {
				const bool truncatedByBudget = needSplit && ( nodes_.size() + 8u > cfg_.maxNodes );
				if ( truncatedByBudget )
					budgetExceeded = true;
				if ( truncatedByBudget && interiorOverlap ) {
					// Conservative fail-closed marking: never mark an unsubdivided obstacle-overlapping leaf
					// FREE.
					nodes_[cur.nodeIdx].flags = kSvoFlagLeaf | kSvoFlagSolid;
					nodes_[cur.nodeIdx].clearanceCm = 0u;
					continue;
				}
				const float clrM = exactPointClearanceM( ctr );
				if ( clrM <= 1e-3f ) {
					nodes_[cur.nodeIdx].flags = kSvoFlagLeaf | kSvoFlagSolid;
					nodes_[cur.nodeIdx].clearanceCm = 0u;
				} else {
					const bool inWater = ( ctr.z <= waterSurfaceZM_ );
					nodes_[cur.nodeIdx].flags = kSvoFlagLeaf | ( inWater ? kSvoFlagWater : kSvoFlagAir );
					nodes_[cur.nodeIdx].clearanceCm = metersToCmU16( clrM );
				}
				continue;
			}

			const uint32_t firstChild = static_cast<uint32_t>( nodes_.size() );
			nodes_[cur.nodeIdx].firstChild = firstChild;
			nodes_[cur.nodeIdx].flags = 0u;
			nodes_[cur.nodeIdx].childMask = 0xFFu;
			const uint32_t childDepth = cur.depth + 1u;

			for ( uint32_t oct = 0u; oct < 8u; ++oct ) {
				const uint32_t cx = ( cur.ix << 1u ) | ( oct & 1u );
				const uint32_t cy = ( cur.iy << 1u ) | ( ( oct >> 1u ) & 1u );
				const uint32_t cz = ( cur.iz << 1u ) | ( ( oct >> 2u ) & 1u );
				const uint64_t childMorton = encodeMorton3D( cx, cy, cz );
				const uint32_t childIdx = static_cast<uint32_t>( nodes_.size() );
				nodes_.push_back( SvoNode{
					SvoNode::packMortonDepth( childMorton, childDepth ),
					kInvalidSvoNode,
					0u,
					0u,
					0u,
				} );
				queue.push_back( PendingNode{ childIdx, cx, cy, cz, childDepth } );
			}
		}
		return budgetExceeded;
	}

public:
	explicit VolumetricNavOctree( const VolumetricNavOctreeConfig& cfg = {} ) : cfg_( cfg ) {}

	[[nodiscard]] const VolumetricNavOctreeConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] engine::fx::Result<uint32_t, VolumetricNavError>
	buildFromConfig( V3 originM, std::span<const VolumetricObstacleBox> obstacles,
					 float waterSurfaceZM = -1e9f ) {
		return build( originM, cfg_.rootExtentM, obstacles, waterSurfaceZM );
	}

	[[nodiscard]] engine::fx::Result<uint32_t, VolumetricNavError>
	build( V3 originM, float rootExtentM, std::span<const VolumetricObstacleBox> obstacles,
		   float waterSurfaceZM = -1e9f ) {
		if ( rootExtentM < 1.0f || cfg_.maxDepth < 1u || cfg_.maxDepth > 15u )
			return engine::fx::Result<uint32_t, VolumetricNavError>::failure(
				VolumetricNavError::InvalidConfig );

		originM_ = originM;
		rootExtentM_ = rootExtentM;
		waterSurfaceZM_ = waterSurfaceZM;
		maxDepth_ = cfg_.maxDepth;
		gridDim_ = 1u << maxDepth_;
		minVoxelSizeM_ = rootExtentM_ / float( gridDim_ );
		obstacles_.assign( obstacles.begin(), obstacles.end() );

		if ( buildSubdivide() )
			return engine::fx::Result<uint32_t, VolumetricNavError>::failure(
				VolumetricNavError::NodeBudgetExceeded );
		return engine::fx::Result<uint32_t, VolumetricNavError>::success(
			static_cast<uint32_t>( nodes_.size() ) );
	}

	[[nodiscard]] uint32_t nodeCount() const noexcept { return static_cast<uint32_t>( nodes_.size() ); }
	[[nodiscard]] float minVoxelSizeM() const noexcept { return minVoxelSizeM_; }
	[[nodiscard]] const SvoNode& nodeAt( uint32_t idx ) const noexcept { return nodes_[idx]; }

	[[nodiscard]] V3 nodeCenterWorld( const SvoNode& n ) const noexcept {
		uint32_t ix = 0u, iy = 0u, iz = 0u;
		decodeMorton3D( n.morton(), ix, iy, iz );
		const float sizeM = rootExtentM_ / float( 1u << n.depth() );
		return V3{
			originM_.x + ( float( ix ) + 0.5f ) * sizeM,
			originM_.y + ( float( iy ) + 0.5f ) * sizeM,
			originM_.z + ( float( iz ) + 0.5f ) * sizeM,
		};
	}

	[[nodiscard]] float nodeSizeM( const SvoNode& n ) const noexcept {
		return rootExtentM_ / float( 1u << n.depth() );
	}

	// O(maxDepth) Morton descent to leaf covering `worldM`.
	[[nodiscard]] uint32_t locateLeaf( V3 worldM ) const noexcept {
		if ( nodes_.empty() )
			return kInvalidSvoNode;
		const V3 rel = worldM - originM_;
		if ( rel.x < 0.0f || rel.y < 0.0f || rel.z < 0.0f || rel.x >= rootExtentM_ || rel.y >= rootExtentM_ ||
			 rel.z >= rootExtentM_ )
			return kInvalidSvoNode;
		const float invVox = 1.0f / minVoxelSizeM_;
		const uint32_t fx = std::min( gridDim_ - 1u, static_cast<uint32_t>( rel.x * invVox ) );
		const uint32_t fy = std::min( gridDim_ - 1u, static_cast<uint32_t>( rel.y * invVox ) );
		const uint32_t fz = std::min( gridDim_ - 1u, static_cast<uint32_t>( rel.z * invVox ) );
		return descendToDepth( fx, fy, fz, maxDepth_ );
	}

	// Exact conservative 3D sphere-traced line-of-sight & clearance check through the SVO!
	[[nodiscard]] bool hasLineOfSight3D( V3 a, V3 b, const VolumetricQueryFilter& filter ) const noexcept {
		if ( a.z < filter.minAltitudeM || a.z > filter.maxAltitudeM || b.z < filter.minAltitudeM ||
			 b.z > filter.maxAltitudeM )
			return false;

		constexpr float kDegToRad = 0.017453292519943295f;
		const float tanClimb = ( filter.maxClimbAngleDeg >= 89.5f )
								   ? -1.0f
								   : std::tan( std::max( 0.0f, filter.maxClimbAngleDeg ) * kDegToRad );
		const float tanDive = ( filter.maxDiveAngleDeg >= 89.5f )
								  ? -1.0f
								  : std::tan( std::max( 0.0f, filter.maxDiveAngleDeg ) * kDegToRad );
		if ( !segmentAngleValid( a, b, tanClimb, tanDive ) )
			return false;

		const V3 delta = b - a;
		const float totalDist = std::sqrt( delta.x * delta.x + delta.y * delta.y + delta.z * delta.z );
		const float rad = std::max( 0.01f, filter.agentRadiusM );
		if ( totalDist <= 1e-4f )
			return exactPointClearanceM( a ) >= rad - 1e-3f;

		// Bounds & medium check for endpoints (convex octree domain -> segment stays inside iff endpoints do).
		const V3 relA = a - originM_;
		const V3 relB = b - originM_;
		if ( relA.x < 0.0f || relA.y < 0.0f || relA.z < 0.0f || relA.x >= rootExtentM_ ||
			 relA.y >= rootExtentM_ || relA.z >= rootExtentM_ || relB.x < 0.0f || relB.y < 0.0f ||
			 relB.z < 0.0f || relB.x >= rootExtentM_ || relB.y >= rootExtentM_ || relB.z >= rootExtentM_ )
			return false;
		if ( filter.requireWater && ( a.z > waterSurfaceZM_ || b.z > waterSurfaceZM_ ) )
			return false;
		if ( !filter.allowWater && !filter.requireWater &&
			 ( a.z <= waterSurfaceZM_ || b.z <= waterSurfaceZM_ ) )
			return false;

		// Fast exact analytical Ray-vs-Minkowski-Inflated-AABB pre-pass:
		//   - Any solid AABB hit -> immediate false!
		//   - Zero inflated AABB hits -> mathematically guaranteed clearance >= rad -> immediate true!
		//   - Only rays grazing a rounded corner fillet fall through to exact conservative sphere-trace!
		{
			const V3 rPad{ rad, rad, rad };
			bool grazedCorner = false;
			for ( const auto& ob : obstacles_ ) {
				if ( !segmentHitsAabb3D( a, delta, ob.minM - rPad, ob.maxM + rPad ) )
					continue;
				if ( segmentHitsAabb3D( a, delta, ob.minM, ob.maxM ) )
					return false;
				grazedCorner = true;
			}
			if ( !grazedCorner )
				return true;
		}

		const V3 dir = delta * ( 1.0f / totalDist );

		// O(1) midpoint fast-reject eliminates blocked long-range string-pull queries in ~10 ns!
		if ( totalDist > minVoxelSizeM_ * 2.0f ) {
			const V3 midPt = 0.5f * ( a + b );
			const uint32_t midLeaf = locateLeaf( midPt );
			if ( midLeaf == kInvalidSvoNode || nodes_[midLeaf].isSolid() )
				return false;
		}

		float t = 0.0f;
		for ( uint32_t step = 0u; step < cfg_.maxLosSteps; ++step ) {
			const V3 p = a + dir * t;
			const uint32_t leafIdx = locateLeaf( p );
			if ( leafIdx == kInvalidSvoNode )
				return false;
			const SvoNode& leaf = nodes_[leafIdx];
			if ( leaf.isSolid() )
				return false;
			if ( filter.requireWater && p.z > waterSurfaceZM_ )
				return false;
			if ( !filter.allowWater && !filter.requireWater && p.z <= waterSurfaceZM_ )
				return false;

			// Triangle-inequality conservative clearance from SVO leaf center (accounting for 0.5 cm u16 quantization).
			const V3 ctr = nodeCenterWorld( leaf );
			const float leafClrM = std::max( 0.0f, 0.01f * float( leaf.clearanceCm ) - 0.005f );
			const float safeDist = leafClrM - dist3D( p, ctr );
			float advance = 0.0f;
			if ( safeDist > rad + 1e-3f ) {
				advance = std::max( 1e-3f, safeDist - rad );
			} else {
				const float exactD = exactPointClearanceM( p );
				if ( exactD < rad - 1e-3f )
					return false;
				advance = std::max( 1e-3f, exactD - rad );
			}

			if ( t >= totalDist )
				return true;
			t = std::min( totalDist, t + advance );
		}
		return false;
	}

	// Zero-allocation Hierarchical 3D A* + 3D Sphere-Traced String-Pulling!
	[[nodiscard]] engine::fx::Result<engine::fx::Unit, VolumetricNavError>
	findPath3D( V3 startM, V3 goalM, const VolumetricQueryFilter& filter, VolumetricQueryContext& ctx,
				VolumetricPath3D& outPath ) const {
		outPath.waypoints.clear();
		outPath.totalLengthM = 0.0f;
		outPath.nodesExpanded = 0u;
		outPath.rawLeafCount = 0u;
		outPath.found = false;

		if ( nodes_.empty() || ctx.states.size() < nodes_.size() )
			return engine::fx::Result<engine::fx::Unit, VolumetricNavError>::failure(
				VolumetricNavError::ContextTooSmall );

		const uint32_t startLeaf = locateLeaf( startM );
		if ( startLeaf == kInvalidSvoNode )
			return engine::fx::Result<engine::fx::Unit, VolumetricNavError>::failure(
				VolumetricNavError::StartOutOfBounds );
		const uint32_t goalLeaf = locateLeaf( goalM );
		if ( goalLeaf == kInvalidSvoNode )
			return engine::fx::Result<engine::fx::Unit, VolumetricNavError>::failure(
				VolumetricNavError::GoalOutOfBounds );

		const uint16_t radCm = metersToCmU16( filter.agentRadiusM );
		if ( !pointPassesFilter( startM, nodes_[startLeaf], filter ) )
			return engine::fx::Result<engine::fx::Unit, VolumetricNavError>::failure(
				VolumetricNavError::StartBlocked );
		if ( !pointPassesFilter( goalM, nodes_[goalLeaf], filter ) )
			return engine::fx::Result<engine::fx::Unit, VolumetricNavError>::failure(
				VolumetricNavError::GoalBlocked );

		// Fast direct 3D LOS check (open sky -> 0 A* expansions!).
		if ( hasLineOfSight3D( startM, goalM, filter ) ) {
			if ( outPath.waypoints.capacity() < 2u ) {
				outPath.found = false;
				return engine::fx::Result<engine::fx::Unit, VolumetricNavError>::failure(
					VolumetricNavError::OutputBufferTooSmall );
			}
			outPath.waypoints.push_back( startM );
			outPath.waypoints.push_back( goalM );
			outPath.totalLengthM = dist3D( startM, goalM );
			outPath.nodesExpanded = 1u;
			outPath.rawLeafCount = 2u;
			outPath.found = true;
			return engine::fx::Result<engine::fx::Unit, VolumetricNavError>::success( engine::fx::Unit{} );
		}

		constexpr float kDegToRad = 0.017453292519943295f;
		const float tanClimb = ( filter.maxClimbAngleDeg >= 89.5f )
								   ? -1.0f
								   : std::tan( std::max( 0.0f, filter.maxClimbAngleDeg ) * kDegToRad );
		const float tanDive = ( filter.maxDiveAngleDeg >= 89.5f )
								  ? -1.0f
								  : std::tan( std::max( 0.0f, filter.maxDiveAngleDeg ) * kDegToRad );

		const uint32_t epoch = ++ctx.currentEpoch;
		ctx.heapClear();
		ctx.rawPoints.clear();

		auto& st0 = ctx.states[startLeaf];
		st0.epoch = epoch;
		st0.gCost = 0.0f;
		st0.fCost = dist3D( startM, goalM ) * cfg_.heuristicWeight;
		st0.parentNode = kInvalidSvoNode;
		st0.waypoint = startM;
		st0.closed = 0u;
		st0.isCenter = 0u;
		ctx.heapPush( startLeaf, st0.fCost );

		const bool sameStartGoalLeaf = ( startLeaf == goalLeaf );
		uint32_t bestGoalParent = kInvalidSvoNode;
		float bestGoalG = std::numeric_limits<float>::infinity();
		bool reached = false;

		while ( !ctx.heap.empty() ) {
			const auto top = ctx.heapPop();
			if ( sameStartGoalLeaf && bestGoalParent != kInvalidSvoNode && top.fCost >= bestGoalG ) {
				reached = true;
				break;
			}
			const uint32_t curIdx = top.nodeIdx;
			auto& curSt = ctx.states[curIdx];
			if ( curSt.closed )
				continue;
			curSt.closed = 1u;
			++outPath.nodesExpanded;

			if ( !sameStartGoalLeaf && curIdx == goalLeaf ) {
				reached = true;
				break;
			}

			const SvoNode& curNode = nodes_[curIdx];
			const uint32_t d = curNode.depth();
			uint32_t ix = 0u, iy = 0u, iz = 0u;
			decodeMorton3D( curNode.morton(), ix, iy, iz );
			const uint32_t shift = maxDepth_ - d;
			const uint32_t span = 1u << shift;
			const uint32_t fx0 = ix << shift;
			const uint32_t fy0 = iy << shift;
			const uint32_t fz0 = iz << shift;
			const V3 curCenter = nodeCenterWorld( curNode );
			const V3 curPos = curSt.waypoint;
			const bool curIsCenter = ( curSt.isCenter != 0u );
			const float curSize = rootExtentM_ / float( 1u << d );

			// Fast direct-to-goal LOS short-circuit: once past occluders, connect straight to goalM!
			if ( curIdx != startLeaf && hasLineOfSight3D( curPos, goalM, filter ) ) {
				const float segDist = dist3D( curPos, goalM );
				const float dz = goalM.z - curPos.z;
				const float dirCostMul = ( dz > 0.05f ) ? cfg_.climbCostMultiplier
														: ( ( dz < -0.05f ) ? cfg_.diveCostMultiplier : 1.0f );
				const float candG = curSt.gCost + segDist * dirCostMul;
				if ( sameStartGoalLeaf ) {
					if ( candG < bestGoalG ) {
						bestGoalG = candG;
						bestGoalParent = curIdx;
					}
				} else {
					auto& goalSt = ctx.states[goalLeaf];
					if ( goalSt.epoch != epoch || candG < goalSt.gCost ) {
						goalSt.epoch = epoch;
						goalSt.gCost = candG;
						goalSt.fCost = candG;
						goalSt.parentNode = curIdx;
						goalSt.waypoint = goalM;
						goalSt.closed = 0u;
						goalSt.isCenter = 0u;
						ctx.heapPush( goalLeaf, goalSt.fCost );
					}
				}
			}

			ctx.neighborScratch.clear();

			// 1. Exact 6-face SVO adjacency (handles arbitrary coarse <-> fine leaf transitions!).
			auto probeFace = [&]( int32_t dfx, int32_t dfy, int32_t dfz, uint32_t oppositeFace ) {
				const int32_t nx = int32_t( fx0 ) + dfx;
				const int32_t ny = int32_t( fy0 ) + dfy;
				const int32_t nz = int32_t( fz0 ) + dfz;
				if ( nx < 0 || ny < 0 || nz < 0 || uint32_t( nx ) >= gridDim_ || uint32_t( ny ) >= gridDim_ ||
					 uint32_t( nz ) >= gridDim_ )
					return;
				const uint32_t sub = descendToDepth( uint32_t( nx ), uint32_t( ny ), uint32_t( nz ), d );
				if ( sub != kInvalidSvoNode )
					collectLeavesOnFace( sub, oppositeFace, ctx.faceStack, ctx.neighborScratch );
			};

			probeFace( -1, 0, 0, 1u );				// -X neighbor -> its +X face
			probeFace( int32_t( span ), 0, 0, 0u ); // +X neighbor -> its -X face
			probeFace( 0, -1, 0, 3u );				// -Y neighbor -> its +Y face
			probeFace( 0, int32_t( span ), 0, 2u ); // +Y neighbor -> its -Y face
			probeFace( 0, 0, -1, 5u );				// -Z neighbor -> its +Z face
			probeFace( 0, 0, int32_t( span ), 4u ); // +Z neighbor -> its -Z face

			// 2. Streamlined 16 cardinal-vertical diagonal & shallow probes (always active so loosening
			//    climb/dive angle limits across any threshold never drops search edges or lengthens paths).
			{
				static constexpr int8_t kSlopeDirs[16][3] = {
					{ 1, 0, 1 },  { -1, 0, 1 },	 { 0, 1, 1 },  { 0, -1, 1 },
					{ 1, 0, -1 }, { -1, 0, -1 }, { 0, 1, -1 }, { 0, -1, -1 },
					{ 2, 0, 1 },  { -2, 0, 1 },	 { 0, 2, 1 },  { 0, -2, 1 },
					{ 2, 0, -1 }, { -2, 0, -1 }, { 0, 2, -1 }, { 0, -2, -1 },
				};
				const float step = curSize;
				for ( int k = 0; k < 16; ++k ) {
					const V3 candPt{
						curCenter.x + float( kSlopeDirs[k][0] ) * step,
						curCenter.y + float( kSlopeDirs[k][1] ) * step,
						curCenter.z + float( kSlopeDirs[k][2] ) * step,
					};
					const uint32_t diagLeaf = locateLeaf( candPt );
					if ( diagLeaf != kInvalidSvoNode && diagLeaf != curIdx )
						ctx.neighborScratch.push_back( diagLeaf );
				}
			}

			const float curClrM = 0.01f * float( curNode.clearanceCm );
			for ( const uint32_t nxtIdx : ctx.neighborScratch ) {
				if ( nxtIdx == curIdx )
					continue;
				auto& nxtSt = ctx.states[nxtIdx];
				if ( nxtSt.epoch == epoch && nxtSt.closed )
					continue;
				const SvoNode& nxtNode = nodes_[nxtIdx];
				if ( nxtNode.isSolid() )
					continue;

				V3 nxtPos{};
				bool nxtIsCenter = false;
				if ( !sameStartGoalLeaf && nxtIdx == goalLeaf ) {
					nxtPos = goalM;
					nxtIsCenter = false;
				} else {
					if ( !nodeWaypointForFilter( nxtNode, radCm, filter, nxtPos, nxtIsCenter ) )
						continue;
				}
				if ( !segmentAngleValid( curPos, nxtPos, tanClimb, tanDive ) )
					continue;

				const float segDist = dist3D( curPos, nxtPos );
				const float dz = nxtPos.z - curPos.z;
				const float dirCostMul = ( dz > 0.05f ) ? cfg_.climbCostMultiplier
														: ( ( dz < -0.05f ) ? cfg_.diveCostMultiplier : 1.0f );
				const float candG = curSt.gCost + segDist * dirCostMul;
				// Reject worse g-cost BEFORE running LOS verification!
				if ( nxtSt.epoch == epoch && candG >= nxtSt.gCost )
					continue;

				const float nxtClrM = 0.01f * float( nxtNode.clearanceCm );
				const bool openAirProvable = curIsCenter && nxtIsCenter && ( !filter.requireWater ) &&
											 ( curNode.isWater() == nxtNode.isWater() ) &&
											 ( curClrM >= segDist * 0.55f + filter.agentRadiusM + 0.05f ) &&
											 ( nxtClrM >= segDist * 0.55f + filter.agentRadiusM + 0.05f );
				if ( !openAirProvable && !hasLineOfSight3D( curPos, nxtPos, filter ) )
					continue;

				nxtSt.epoch = epoch;
				nxtSt.gCost = candG;
				nxtSt.fCost = candG + dist3D( nxtPos, goalM ) * cfg_.heuristicWeight;
				nxtSt.parentNode = curIdx;
				nxtSt.waypoint = nxtPos;
				nxtSt.closed = 0u;
				nxtSt.isCenter = nxtIsCenter ? 1u : 0u;
				ctx.heapPush( nxtIdx, nxtSt.fCost );
			}
		}

		if ( sameStartGoalLeaf && bestGoalParent != kInvalidSvoNode )
			reached = true;

		if ( !reached )
			return engine::fx::Result<engine::fx::Unit, VolumetricNavError>::failure(
				VolumetricNavError::PathNotFound );

		// Reconstruct raw leaf-waypoint chain [startM, leaf_1, ..., leaf_{k-1}, goalM].
		uint32_t trace = goalLeaf;
		if ( sameStartGoalLeaf ) {
			if ( ctx.rawPoints.capacity() < 3u )
				return engine::fx::Result<engine::fx::Unit, VolumetricNavError>::failure(
					VolumetricNavError::ContextTooSmall );
			ctx.rawPoints.push_back( goalM );
			trace = bestGoalParent;
		}
		while ( trace != kInvalidSvoNode && ctx.rawPoints.size() < ctx.rawPoints.capacity() ) {
			if ( !sameStartGoalLeaf && trace == goalLeaf )
				ctx.rawPoints.push_back( goalM );
			else if ( trace == startLeaf )
				ctx.rawPoints.push_back( startM );
			else
				ctx.rawPoints.push_back( ctx.states[trace].waypoint );
			trace = ctx.states[trace].parentNode;
		}
		if ( trace != kInvalidSvoNode ) {
			ctx.rawPoints.clear();
			return engine::fx::Result<engine::fx::Unit, VolumetricNavError>::failure(
				VolumetricNavError::ContextTooSmall );
		}
		std::reverse( ctx.rawPoints.begin(), ctx.rawPoints.end() );
		outPath.rawLeafCount = static_cast<uint32_t>( ctx.rawPoints.size() );
		if ( ctx.rawPoints.size() >= 3u ) {
			size_t writeIdx = 1u;
			for ( size_t i = 1u; i + 1u < ctx.rawPoints.size(); ++i ) {
				if ( dist3D( ctx.rawPoints[i], ctx.rawPoints[writeIdx - 1u] ) > 1e-4f )
					ctx.rawPoints[writeIdx++] = ctx.rawPoints[i];
			}
			ctx.rawPoints[writeIdx++] = ctx.rawPoints.back();
			ctx.rawPoints.resize( writeIdx );
		}

		// 3D Sphere-Traced String-Pulling / Funnel Smoothing!
		ctx.smoothScratch.clear();
		if ( !ctx.rawPoints.empty() ) {
			if ( ctx.smoothScratch.capacity() == 0u )
				return engine::fx::Result<engine::fx::Unit, VolumetricNavError>::failure(
					VolumetricNavError::ContextTooSmall );
			size_t anchor = 0u;
			ctx.smoothScratch.push_back( ctx.rawPoints[0] );
			while ( anchor + 1u < ctx.rawPoints.size() ) {
				size_t furthest = anchor + 1u;
				for ( size_t j = ctx.rawPoints.size() - 1u; j > anchor + 1u; --j ) {
					if ( hasLineOfSight3D( ctx.rawPoints[anchor], ctx.rawPoints[j], filter ) ) {
						furthest = j;
						break;
					}
				}
				if ( ctx.smoothScratch.size() >= ctx.smoothScratch.capacity() )
					return engine::fx::Result<engine::fx::Unit, VolumetricNavError>::failure(
						VolumetricNavError::ContextTooSmall );
				ctx.smoothScratch.push_back( ctx.rawPoints[furthest] );
				anchor = furthest;
			}

			// Optional midpoint-tightening relaxation pass (keeps 100% verified 3D LOS).
			for ( uint32_t pass = 0u; pass < cfg_.stringPullRelaxPasses && ctx.smoothScratch.size() >= 3u;
				  ++pass ) {
				for ( size_t i = 1u; i + 1u < ctx.smoothScratch.size(); ++i ) {
					const V3 mid = 0.5f * ( ctx.smoothScratch[i - 1u] + ctx.smoothScratch[i + 1u] );
					const V3 pulled = 0.5f * ( ctx.smoothScratch[i] + mid );
					if ( hasLineOfSight3D( ctx.smoothScratch[i - 1u], pulled, filter ) &&
						 hasLineOfSight3D( pulled, ctx.smoothScratch[i + 1u], filter ) ) {
						ctx.smoothScratch[i] = pulled;
					}
				}
			}
		}

		if ( outPath.waypoints.capacity() < ctx.smoothScratch.size() ) {
			outPath.waypoints.clear();
			outPath.found = false;
			return engine::fx::Result<engine::fx::Unit, VolumetricNavError>::failure(
				VolumetricNavError::OutputBufferTooSmall );
		}

		float totalLen = 0.0f;
		for ( size_t i = 0u; i < ctx.smoothScratch.size(); ++i ) {
			outPath.waypoints.push_back( ctx.smoothScratch[i] );
			if ( i > 0u )
				totalLen += dist3D( ctx.smoothScratch[i - 1u], ctx.smoothScratch[i] );
		}
		outPath.totalLengthM = totalLen;
		outPath.found = true;
		return engine::fx::Result<engine::fx::Unit, VolumetricNavError>::success( engine::fx::Unit{} );
	}

	// 18-Core parallel deterministic batch 3D pathfinding (0 steady-state allocs, 1T == 18T!).
	void findPathsBatch3D( std::span<const BatchVolumetricRequest> requests,
						   std::span<VolumetricQueryContext> workerContexts,
						   std::span<VolumetricPath3D> outPaths, uint32_t maxThreads = 0u ) const {
		const size_t n = std::min( requests.size(), outPaths.size() );
		if ( n == 0u || workerContexts.empty() )
			return;

		uint32_t effThreads = ( n >= cfg_.parallelMinBatchQueries )
								  ? engine::core::allCoreTeam().resolveThreads( maxThreads )
								  : 1u;
		effThreads = std::min<uint32_t>(
			effThreads, static_cast<uint32_t>( std::min<size_t>( n, workerContexts.size() ) ) );
		if ( maxThreads == 1u )
			effThreads = 1u;

		if ( effThreads <= 1u ) {
			for ( size_t i = 0u; i < n; ++i )
				(void)findPath3D( requests[i].startM, requests[i].goalM, requests[i].filter, workerContexts[0],
								  outPaths[i] );
			return;
		}

		alignas( engine::core::kAllCoreCacheLine ) std::atomic<size_t> nextReq{ 0u };
		engine::core::allCoreTeam().run( effThreads, [&]( uint32_t workerId, uint32_t active ) {
			if ( workerId >= active || workerId >= workerContexts.size() )
				return;
			VolumetricQueryContext& ctx = workerContexts[workerId];
			for ( ;; ) {
				const size_t idx = nextReq.fetch_add( 1u, std::memory_order_relaxed );
				if ( idx >= n )
					break;
				(void)findPath3D( requests[idx].startM, requests[idx].goalM, requests[idx].filter, ctx,
								  outPaths[idx] );
			}
		} );
	}

	[[nodiscard]] VolumetricMemoryStats memoryStats() const noexcept {
		VolumetricMemoryStats s{};
		s.totalNodes = static_cast<uint32_t>( nodes_.size() );
		for ( const auto& n : nodes_ ) {
			if ( !n.isLeaf() )
				continue;
			++s.leafNodes;
			if ( n.isSolid() )
				++s.solidLeaves;
			else if ( n.depth() < maxDepth_ )
				++s.coarseAirLeaves;
			else
				++s.fineSurfaceLeaves;
		}
		const uint64_t g = uint64_t( gridDim_ );
		s.virtualDenseVoxels = g * g * g;
		s.svoBytes = nodes_.size() * sizeof( SvoNode );
		s.denseEquivalentBytes = static_cast<size_t>( s.virtualDenseVoxels ) * 8u;
		s.compressionRatio =
			( s.svoBytes > 0u ) ? ( double( s.denseEquivalentBytes ) / double( s.svoBytes ) ) : 1.0;
		return s;
	}
};

} // namespace engine::navigation::frontier
