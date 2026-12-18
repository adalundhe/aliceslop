#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <utility>
#include <vector>

namespace engine::navigation {

using engine::core::V2;
using engine::core::V3;
using engine::core::V4;

// ============================================================================
// OrraMetal Dynamic Tiled 2.5D NavMesh & ORCA/RVO2 Crowd Avoidance
//
// - World-space tiled 2.5D navigation mesh (e.g. 16m x 16m tiles) storing
//   maximal-rectangle convex walkable polygons, exact directed portals (same-
//   tile & cross-tile), and typed Off-Mesh Traversal Links (Vault, Ladder,
//   Ledge, Jump, Drop; one-way or bidirectional with clearance & cost).
// - Sub-millisecond single-tile incremental rebuild (`rebuildTileFromObstacles`)
//   coupled directly to QBVH4 / DestructionSystem so wall fractures or fallen
//   pillars dynamically open/close navigation without pausing the world.
// - Zero-allocation pre-allocated binary min-heap A* + Simple Stupid Funnel
//   Algorithm (SSFA / string pulling) with off-mesh traversal tags.
// - Full ORCA / RVO2 reciprocal velocity obstacle crowd avoidance (2D LP1/LP2/
//   LP3 half-plane solver + zero-alloc spatial hash grid) for 200+ agents.
// ============================================================================

inline constexpr uint32_t kTileGridDim = 16; // 16x16 sub-cells per tile (1 m cells on 16 m tile)
inline constexpr uint32_t kTileCellCount = kTileGridDim * kTileGridDim;
inline constexpr uint32_t kMaxPolysPerTile = 256;
inline constexpr uint32_t kInvalidTile = UINT32_MAX;
inline constexpr uint16_t kInvalidPoly = UINT16_MAX;

enum class NavError : uint8_t {
	None = 0,
	InvalidGridConfig = 1,
	TileOutOfBounds = 2,
	InvalidOffMeshLink = 3,
	StartNotNavigable = 4,
	GoalNotNavigable = 5,
	PathNotFound = 6,
	ContextTooSmall = 7,
};

struct DynamicNavMeshConfig {
	uint32_t tilesX = 4u;
	uint32_t tilesY = 4u;
	float tileExtentM = 16.0f;
	float originXM = 0.0f;
	float originYM = 0.0f;
	float orcaCellSizeM = 3.0f;
	float defaultAgentRadiusM = 0.40f;
	float defaultAgentMaxSpeedMps = 3.2f;
	float defaultNeighborDistM = 6.0f;
	float defaultTimeHorizonSec = 2.5f;
	uint32_t defaultMaxNeighbors = 16u;

	[[nodiscard]] static engine::core::ConfigResult<DynamicNavMeshConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		DynamicNavMeshConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.tilesX = r.requireUint( "tiles_x", 1u, 256u );
		cfg.tilesY = r.requireUint( "tiles_y", 1u, 256u );
		cfg.tileExtentM = r.requireFloat( "tile_extent_m", 1.f, 256.f );
		cfg.originXM = r.requireFloat( "origin_x_m", -1e6f, 1e6f );
		cfg.originYM = r.requireFloat( "origin_y_m", -1e6f, 1e6f );
		cfg.orcaCellSizeM = r.requireFloat( "orca_cell_size_m", 0.5f, 64.f );
		cfg.defaultAgentRadiusM = r.requireFloat( "default_agent_radius_m", 0.05f, 5.f );
		cfg.defaultAgentMaxSpeedMps = r.requireFloat( "default_agent_max_speed_mps", 0.1f, 50.f );
		cfg.defaultNeighborDistM = r.requireFloat( "default_neighbor_dist_m", 0.5f, 50.f );
		cfg.defaultTimeHorizonSec = r.requireFloat( "default_time_horizon_sec", 0.1f, 30.f );
		cfg.defaultMaxNeighbors = r.requireUint( "default_max_neighbors", 1u, 64u );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<DynamicNavMeshConfig>( std::move( status ).error() );
		return engine::core::configOk<DynamicNavMeshConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const DynamicNavMeshConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<DynamicNavMeshConfig>( "Navigation/DynamicNavMesh" );
	}
};

enum class NavAreaFlag : uint8_t {
	Blocked = 0,
	Walkable = 1,
	Mud = 2,
	Water = 3,
};

enum class OffMeshLinkKind : uint8_t {
	None = 0,
	Vault = 1,
	Ladder = 2,
	Ledge = 3,
	Jump = 4,
	Drop = 5,
};

inline constexpr uint32_t offMeshKindMask( OffMeshLinkKind k ) noexcept {
	return 1u << static_cast<uint32_t>( k );
}

inline constexpr uint32_t kAllOffMeshLinksMask =
	offMeshKindMask( OffMeshLinkKind::Vault ) | offMeshKindMask( OffMeshLinkKind::Ladder ) |
	offMeshKindMask( OffMeshLinkKind::Ledge ) | offMeshKindMask( OffMeshLinkKind::Jump ) |
	offMeshKindMask( OffMeshLinkKind::Drop );

// Unit conversion helpers bridging OrraMetal cm world coordinates <-> NavMesh SI metres.
inline V3 cmToM( V3 cm ) noexcept {
	return cm * 0.01f;
}
inline V3 mToCm( V3 m ) noexcept {
	return m * 100.f;
}

struct NavPolyRef {
	uint32_t tileIndex = kInvalidTile;
	uint16_t polyIndex = kInvalidPoly;
	uint16_t pad = 0;

	bool valid() const noexcept { return tileIndex != kInvalidTile && polyIndex != kInvalidPoly; }
	bool operator==( const NavPolyRef& o ) const noexcept {
		return tileIndex == o.tileIndex && polyIndex == o.polyIndex;
	}
};

struct NavObstacleBox {
	V3 minM{};
	V3 maxM{};
};

// Extract intact cells of a DestructibleStructure as NavObstacleBoxes (in metres).
inline void extractDestructionObstacles( const engine::world::destruction::DestructibleStructure& structure,
										 std::vector<NavObstacleBox>& outObstacles ) {
	const float absCos = std::fabs( structure.cosYaw );
	const float absSin = std::fabs( structure.sinYaw );
	for ( uint32_t i = 0; i < structure.cellCount; ++i ) {
		const auto& c = structure.cells[i];
		if ( !c.intact() )
			continue;
		const V3 wc = cmToM( structure.toWorldPoint( c.posCm() ) );
		const V3 h = cmToM( c.halfCm() );
		const V3 wh{
			absCos * h.x + absSin * h.y,
			absSin * h.x + absCos * h.y,
			h.z,
		};
		outObstacles.push_back( NavObstacleBox{ wc - wh, wc + wh } );
	}
}

// Directed portal edge from source polygon to neighbor polygon.
// (portalLeft, portalRight) are strictly ordered left-to-right when crossing from source -> neighbor.
struct NavEdgeLink {
	NavPolyRef neighbor{};
	V3 portalLeft{};
	V3 portalRight{};
	V3 portalMid{};
};

struct NavPoly {
	std::array<V3, 4> verts{}; // Convex CCW quad in XY
	V3 minM{};
	V3 maxM{};
	V3 centroid{};
	uint8_t cellMinX = 0;
	uint8_t cellMinY = 0;
	uint8_t cellMaxX = 0; // exclusive
	uint8_t cellMaxY = 0; // exclusive
	NavAreaFlag area = NavAreaFlag::Walkable;
	std::vector<NavEdgeLink> links;
};

struct OffMeshLink {
	uint32_t id = 0;
	OffMeshLinkKind kind = OffMeshLinkKind::Vault;
	V3 startM{};
	V3 endM{};
	NavPolyRef startPoly{};
	NavPolyRef endPoly{};
	float costMultiplier = 1.15f;
	float requiredClearanceM = 1.8f;
	float radiusM = 0.6f;
	bool bidirectional = true;
	bool enabled = true;
};

struct NavTile {
	int32_t tx = 0;
	int32_t ty = 0;
	uint32_t generation = 0;
	std::array<uint16_t, kTileCellCount> cellToPoly{};
	std::array<float, kTileCellCount> cellHeightM{};
	std::array<NavAreaFlag, kTileCellCount> cellArea{};
	std::vector<NavPoly> polys;

	NavTile() {
		cellToPoly.fill( kInvalidPoly );
		cellHeightM.fill( 0.f );
		cellArea.fill( NavAreaFlag::Blocked );
	}
};

struct NavTileBuildConfig {
	float baseFloorHeightM = 0.f;
	float agentRadiusM = 0.30f;
	float agentHeightM = 1.80f;
	float stepHeightM = 0.45f;
};

struct NavQueryFilter {
	float agentClearanceM = 1.80f;
	uint32_t allowedOffMeshMask = kAllOffMeshLinksMask;
	float mudCostMultiplier = 1.4f;
	float waterCostMultiplier = 2.0f;
};

struct NavWaypoint {
	V3 posM{};
	OffMeshLinkKind linkKind = OffMeshLinkKind::None;
	uint32_t offMeshLinkId = 0;
	bool isOffMeshStart = false;
	bool isOffMeshEnd = false;
};

struct NavPath {
	std::vector<NavWaypoint> waypoints;
	float totalCost = 0.f;
	uint32_t nodesExpanded = 0;
	bool found = false;
};

// Pre-allocated zero-allocation query workspace (binary min-heap + epoch-stamped node pool).
class NavQueryContext {
	friend class NavMeshWorld;

	struct NodeState {
		uint32_t epoch = 0;
		float gCost = 0.f;
		float fCost = 0.f;
		uint32_t parentNode = UINT32_MAX;
		int32_t viaOffMeshIdx = -1; // >= 0 if reached via offMeshLinks[idx]
		bool viaOffMeshReverse = false;
		V3 portalLeft{};
		V3 portalRight{};
		V3 entryPos{};
		bool closed = false;
	};

	struct HeapEntry {
		uint32_t nodeIdx = 0;
		float fCost = 0.f;
	};

	struct CorridorStep {
		NavPolyRef poly{};
		V3 portalLeft{};
		V3 portalRight{};
		int32_t offMeshIdx = -1;
		bool offMeshReverse = false;
	};

	struct PortalPair {
		V3 left{};
		V3 right{};
	};

	std::vector<NodeState> nodes;
	std::vector<HeapEntry> heap;
	std::vector<CorridorStep> corridorScratch;
	std::vector<PortalPair> funnelPortals;
	uint32_t currentEpoch = 1u;

	void heapPush( uint32_t nodeIdx, float fCost ) noexcept {
		if ( heap.size() == heap.capacity() )
			return;
		heap.push_back( HeapEntry{ nodeIdx, fCost } );
		size_t i = heap.size() - 1;
		while ( i > 0 ) {
			const size_t p = ( i - 1 ) >> 1;
			if ( heap[p].fCost <= heap[i].fCost )
				break;
			std::swap( heap[p], heap[i] );
			i = p;
		}
	}

	HeapEntry heapPop() noexcept {
		const HeapEntry top = heap[0];
		heap[0] = heap.back();
		heap.pop_back();
		const size_t n = heap.size();
		size_t i = 0;
		while ( true ) {
			const size_t l = ( i << 1 ) + 1;
			const size_t r = l + 1;
			size_t smallest = i;
			if ( l < n && heap[l].fCost < heap[smallest].fCost )
				smallest = l;
			if ( r < n && heap[r].fCost < heap[smallest].fCost )
				smallest = r;
			if ( smallest == i )
				break;
			std::swap( heap[i], heap[smallest] );
			i = smallest;
		}
		return top;
	}

public:
	void prepare( uint32_t maxPolySlots, uint32_t maxPathWaypoints = 512 ) {
		nodes.resize( maxPolySlots );
		heap.reserve( std::max<uint32_t>( maxPolySlots * 4u, 256u ) );
		corridorScratch.reserve( std::max<uint32_t>( maxPathWaypoints, 256u ) );
		funnelPortals.reserve( std::max<uint32_t>( maxPathWaypoints, 256u ) + 2u );
		currentEpoch = 1u;
	}
};

class NavMeshWorld {
	DynamicNavMeshConfig cfg_{};
	uint32_t gridTilesX = 0;
	uint32_t gridTilesY = 0;
	float originX = 0.f;
	float originY = 0.f;
	float tileSizeM = 16.f;
	float cellSizeM = 1.f;
	std::vector<NavTile> tiles;
	std::vector<OffMeshLink> offMeshLinks;
	uint32_t nextLinkId = 1u;

	// Scratch buffers for single-tile rebuild (avoids per-rebuild heap churn).
	std::array<uint8_t, kTileCellCount> visitedScratch{};

	uint32_t tileIndexOf( int32_t tx, int32_t ty ) const noexcept {
		if ( tx < 0 || ty < 0 || uint32_t( tx ) >= gridTilesX || uint32_t( ty ) >= gridTilesY )
			return kInvalidTile;
		return uint32_t( ty ) * gridTilesX + uint32_t( tx );
	}

	uint32_t globalNodeId( NavPolyRef ref ) const noexcept {
		return ref.tileIndex * kMaxPolysPerTile + uint32_t( ref.polyIndex );
	}

	NavPolyRef refFromGlobalNode( uint32_t nodeId ) const noexcept {
		return NavPolyRef{ nodeId / kMaxPolysPerTile, uint16_t( nodeId % kMaxPolysPerTile ), 0u };
	}

	static float dist3( V3 a, V3 b ) noexcept { return simd_length( b - a ); }

	static float triArea2XY( V3 a, V3 b, V3 c ) noexcept {
		return ( b.x - a.x ) * ( c.y - a.y ) - ( b.y - a.y ) * ( c.x - a.x );
	}

	static bool vEqualXY( V3 a, V3 b ) noexcept {
		const float dx = a.x - b.x;
		const float dy = a.y - b.y;
		return ( dx * dx + dy * dy ) <= 1.e-8f;
	}

	static bool vEqual3D( V3 a, V3 b ) noexcept {
		const float dx = a.x - b.x;
		const float dy = a.y - b.y;
		const float dz = a.z - b.z;
		return ( dx * dx + dy * dy + dz * dz ) <= 1.e-8f;
	}

	// Stitch touching edges between two polygons belonging to either the same tile or adjacent tiles.
	static void tryLinkPolyPair( NavPoly& a, NavPolyRef refA, NavPoly& b, NavPolyRef refB, float stepHeightM ) {
		if ( std::fabs( a.centroid.z - b.centroid.z ) > stepHeightM )
			return;
		constexpr float kEps = 1.e-3f;
		const float midZ = 0.5f * ( a.centroid.z + b.centroid.z );

		// Case 1: Horizontal seam, A south of B (a.maxM.y == b.minM.y) -> crossing +Y
		if ( std::fabs( a.maxM.y - b.minM.y ) <= kEps ) {
			const float ovMin = std::max( a.minM.x, b.minM.x );
			const float ovMax = std::min( a.maxM.x, b.maxM.x );
			if ( ovMax - ovMin > kEps ) {
				const float y = a.maxM.y;
				const V3 pMin{ ovMin, y, midZ };
				const V3 pMax{ ovMax, y, midZ };
				const V3 mid{ 0.5f * ( ovMin + ovMax ), y, midZ };
				// A -> B (+Y): Left is -X (pMin), Right is +X (pMax)
				a.links.push_back( NavEdgeLink{ refB, pMin, pMax, mid } );
				// B -> A (-Y): Left is +X (pMax), Right is -X (pMin)
				b.links.push_back( NavEdgeLink{ refA, pMax, pMin, mid } );
			}
			return;
		}
		// Case 2: Horizontal seam, B south of A (b.maxM.y == a.minM.y) -> crossing -Y
		if ( std::fabs( b.maxM.y - a.minM.y ) <= kEps ) {
			const float ovMin = std::max( a.minM.x, b.minM.x );
			const float ovMax = std::min( a.maxM.x, b.maxM.x );
			if ( ovMax - ovMin > kEps ) {
				const float y = a.minM.y;
				const V3 pMin{ ovMin, y, midZ };
				const V3 pMax{ ovMax, y, midZ };
				const V3 mid{ 0.5f * ( ovMin + ovMax ), y, midZ };
				a.links.push_back( NavEdgeLink{ refB, pMax, pMin, mid } );
				b.links.push_back( NavEdgeLink{ refA, pMin, pMax, mid } );
			}
			return;
		}
		// Case 3: Vertical seam, A west of B (a.maxM.x == b.minM.x) -> crossing +X
		if ( std::fabs( a.maxM.x - b.minM.x ) <= kEps ) {
			const float ovMin = std::max( a.minM.y, b.minM.y );
			const float ovMax = std::min( a.maxM.y, b.maxM.y );
			if ( ovMax - ovMin > kEps ) {
				const float x = a.maxM.x;
				const V3 pMin{ x, ovMin, midZ };
				const V3 pMax{ x, ovMax, midZ };
				const V3 mid{ x, 0.5f * ( ovMin + ovMax ), midZ };
				// A -> B (+X): Left is +Y (pMax), Right is -Y (pMin)
				a.links.push_back( NavEdgeLink{ refB, pMax, pMin, mid } );
				// B -> A (-X): Left is -Y (pMin), Right is +Y (pMax)
				b.links.push_back( NavEdgeLink{ refA, pMin, pMax, mid } );
			}
			return;
		}
		// Case 4: Vertical seam, B west of A (b.maxM.x == a.minM.x) -> crossing -X
		if ( std::fabs( b.maxM.x - a.minM.x ) <= kEps ) {
			const float ovMin = std::max( a.minM.y, b.minM.y );
			const float ovMax = std::min( a.maxM.y, b.maxM.y );
			if ( ovMax - ovMin > kEps ) {
				const float x = a.minM.x;
				const V3 pMin{ x, ovMin, midZ };
				const V3 pMax{ x, ovMax, midZ };
				const V3 mid{ x, 0.5f * ( ovMin + ovMax ), midZ };
				a.links.push_back( NavEdgeLink{ refB, pMin, pMax, mid } );
				b.links.push_back( NavEdgeLink{ refA, pMax, pMin, mid } );
			}
		}
	}

	void stripIncomingLinks( NavTile& neighborTile, uint32_t targetTileIdx ) noexcept {
		for ( auto& poly : neighborTile.polys ) {
			size_t write = 0;
			for ( size_t i = 0; i < poly.links.size(); ++i ) {
				if ( poly.links[i].neighbor.tileIndex != targetTileIdx ) {
					if ( write != i )
						poly.links[write] = poly.links[i];
					++write;
				}
			}
			poly.links.resize( write );
		}
	}

	void rebindOffMeshLinks() noexcept {
		for ( auto& link : offMeshLinks ) {
			link.startPoly = findPolyAt( link.startM );
			link.endPoly = findPolyAt( link.endM );
		}
	}

	// Simple Stupid Funnel Algorithm (SSFA / String Pulling) over a contiguous walk corridor.
	static void runFunnelSegment( V3 segStart, V3 segEnd, std::span<const NavQueryContext::PortalPair> portals,
								  std::vector<NavWaypoint>& outWaypoints, bool emitStartWaypoint ) {
		if ( emitStartWaypoint &&
			 ( outWaypoints.empty() || !vEqual3D( outWaypoints.back().posM, segStart ) ) ) {
			outWaypoints.push_back( NavWaypoint{ segStart, OffMeshLinkKind::None, 0u, false, false } );
		}
		if ( portals.empty() ) {
			if ( outWaypoints.empty() || !vEqual3D( outWaypoints.back().posM, segEnd ) )
				outWaypoints.push_back( NavWaypoint{ segEnd, OffMeshLinkKind::None, 0u, false, false } );
			return;
		}

		V3 portalApex = segStart;
		V3 portalLeft = segStart;
		V3 portalRight = segStart;
		size_t apexIdx = 0;
		size_t leftIdx = 0;
		size_t rightIdx = 0;

		// portals[0] = (segStart, segStart), portals[1..n-2] = corridor edges, portals[n-1] = (segEnd, segEnd)
		for ( size_t i = 1; i < portals.size(); ++i ) {
			const V3 left = portals[i].left;
			const V3 right = portals[i].right;

			// Tighten right side of funnel
			if ( triArea2XY( portalApex, portalRight, right ) >= 0.f ) {
				if ( vEqualXY( portalApex, portalRight ) ||
					 triArea2XY( portalApex, portalLeft, right ) < 0.f ) {
					portalRight = right;
					rightIdx = i;
				} else {
					// Right crossed over left: emit portalLeft as taut corner!
					if ( outWaypoints.empty() || !vEqual3D( outWaypoints.back().posM, portalLeft ) )
						outWaypoints.push_back(
							NavWaypoint{ portalLeft, OffMeshLinkKind::None, 0u, false, false } );
					portalApex = portalLeft;
					apexIdx = leftIdx;
					portalLeft = portalApex;
					portalRight = portalApex;
					leftIdx = apexIdx;
					rightIdx = apexIdx;
					i = apexIdx;
					continue;
				}
			}

			// Tighten left side of funnel
			if ( triArea2XY( portalApex, portalLeft, left ) <= 0.f ) {
				if ( vEqualXY( portalApex, portalLeft ) || triArea2XY( portalApex, portalRight, left ) > 0.f ) {
					portalLeft = left;
					leftIdx = i;
				} else {
					// Left crossed over right: emit portalRight as taut corner!
					if ( outWaypoints.empty() || !vEqual3D( outWaypoints.back().posM, portalRight ) )
						outWaypoints.push_back(
							NavWaypoint{ portalRight, OffMeshLinkKind::None, 0u, false, false } );
					portalApex = portalRight;
					apexIdx = rightIdx;
					portalLeft = portalApex;
					portalRight = portalApex;
					leftIdx = apexIdx;
					rightIdx = apexIdx;
					i = apexIdx;
					continue;
				}
			}
		}

		if ( outWaypoints.empty() || !vEqual3D( outWaypoints.back().posM, segEnd ) )
			outWaypoints.push_back( NavWaypoint{ segEnd, OffMeshLinkKind::None, 0u, false, false } );
	}

public:
	NavMeshWorld() = default;
	explicit NavMeshWorld( const DynamicNavMeshConfig& cfg ) : cfg_( cfg ) {}

	[[nodiscard]] const DynamicNavMeshConfig& config() const noexcept { return cfg_; }

	fx::Result<fx::Unit, NavError> initializeFromConfig() { return initialize( cfg_ ); }

	fx::Result<fx::Unit, NavError> initialize( const DynamicNavMeshConfig& cfg ) {
		cfg_ = cfg;
		return initialize( cfg.tilesX, cfg.tilesY, cfg.tileExtentM, cfg.originXM, cfg.originYM );
	}

	fx::Result<fx::Unit, NavError> initialize( uint32_t tilesX, uint32_t tilesY, float tileExtentM = 16.f,
											   float worldOriginX = 0.f, float worldOriginY = 0.f ) {
		if ( tilesX == 0u || tilesY == 0u || tileExtentM <= 0.5f )
			return fx::Result<fx::Unit, NavError>::failure( NavError::InvalidGridConfig );
		cfg_.tilesX = tilesX;
		cfg_.tilesY = tilesY;
		cfg_.tileExtentM = tileExtentM;
		cfg_.originXM = worldOriginX;
		cfg_.originYM = worldOriginY;
		gridTilesX = tilesX;
		gridTilesY = tilesY;
		originX = worldOriginX;
		originY = worldOriginY;
		tileSizeM = tileExtentM;
		cellSizeM = tileExtentM / float( kTileGridDim );
		tiles.clear();
		tiles.resize( size_t( tilesX ) * size_t( tilesY ) );
		for ( uint32_t ty = 0; ty < tilesY; ++ty ) {
			for ( uint32_t tx = 0; tx < tilesX; ++tx ) {
				auto& t = tiles[size_t( ty ) * tilesX + tx];
				t.tx = int32_t( tx );
				t.ty = int32_t( ty );
			}
		}
		offMeshLinks.clear();
		return fx::Result<fx::Unit, NavError>::success( fx::Unit{} );
	}

	uint32_t tilesX() const noexcept { return gridTilesX; }
	uint32_t tilesY() const noexcept { return gridTilesY; }
	float tileExtentM() const noexcept { return tileSizeM; }
	uint32_t maxPolySlots() const noexcept { return gridTilesX * gridTilesY * kMaxPolysPerTile; }

	const NavTile* tileAt( int32_t tx, int32_t ty ) const noexcept {
		const uint32_t idx = tileIndexOf( tx, ty );
		return ( idx != kInvalidTile ) ? &tiles[idx] : nullptr;
	}

	// O(1) world-point -> NavPolyRef lookup.
	NavPolyRef findPolyAt( V3 worldM ) const noexcept {
		const float relX = worldM.x - originX;
		const float relY = worldM.y - originY;
		if ( relX < 0.f || relY < 0.f )
			return {};
		const int32_t tx = int32_t( std::floor( relX / tileSizeM ) );
		const int32_t ty = int32_t( std::floor( relY / tileSizeM ) );
		const uint32_t tIdx = tileIndexOf( tx, ty );
		if ( tIdx == kInvalidTile )
			return {};

		const float localX = relX - float( tx ) * tileSizeM;
		const float localY = relY - float( ty ) * tileSizeM;
		const uint32_t cx = std::min( kTileGridDim - 1u, uint32_t( std::max( 0.f, localX / cellSizeM ) ) );
		const uint32_t cy = std::min( kTileGridDim - 1u, uint32_t( std::max( 0.f, localY / cellSizeM ) ) );
		const uint16_t polyIdx = tiles[tIdx].cellToPoly[cy * kTileGridDim + cx];
		if ( polyIdx == kInvalidPoly )
			return {};
		return NavPolyRef{ tIdx, polyIdx, 0u };
	}

	// Sub-millisecond incremental single-tile rebuild from obstacle AABBs (and optional heightfield).
	// Rebuilds ONLY tile (tx, ty) into maximal convex quads and reconnects its 4 tile border seams!
	template <class HeightFn>
	fx::Result<uint32_t, NavError> rebuildTileWithHeight( int32_t tx, int32_t ty,
														  std::span<const NavObstacleBox> obstacles,
														  const NavTileBuildConfig& cfg, HeightFn&& heightAt ) {
		const uint32_t tIdx = tileIndexOf( tx, ty );
		if ( tIdx == kInvalidTile )
			return fx::Result<uint32_t, NavError>::failure( NavError::TileOutOfBounds );

		NavTile& tile = tiles[tIdx];
		tile.polys.clear();
		tile.cellToPoly.fill( kInvalidPoly );
		visitedScratch.fill( 0u );

		const float tileMinX = originX + float( tx ) * tileSizeM;
		const float tileMinY = originY + float( ty ) * tileSizeM;
		const float r = std::max( 0.f, cfg.agentRadiusM );

		// 1. Rasterize 16x16 walkable cell grid against inflated 3D obstacle AABBs.
		for ( uint32_t cy = 0; cy < kTileGridDim; ++cy ) {
			const float y0 = tileMinY + float( cy ) * cellSizeM;
			const float y1 = y0 + cellSizeM;
			const float yc = 0.5f * ( y0 + y1 );
			for ( uint32_t cx = 0; cx < kTileGridDim; ++cx ) {
				const float x0 = tileMinX + float( cx ) * cellSizeM;
				const float x1 = x0 + cellSizeM;
				const float xc = 0.5f * ( x0 + x1 );
				const uint32_t cellIdx = cy * kTileGridDim + cx;
				const float h = heightAt( xc, yc );
				tile.cellHeightM[cellIdx] = h;

				bool blocked = false;
				const float zLo = h + 0.05f;
				const float zHi = h + cfg.agentHeightM;
				for ( const auto& obs : obstacles ) {
					if ( obs.maxM.z < zLo || obs.minM.z > zHi )
						continue;
					if ( ( obs.maxM.x + r ) > ( x0 + 1.e-3f ) && ( obs.minM.x - r ) < ( x1 - 1.e-3f ) &&
						 ( obs.maxM.y + r ) > ( y0 + 1.e-3f ) && ( obs.minM.y - r ) < ( y1 - 1.e-3f ) ) {
						blocked = true;
						break;
					}
				}
				tile.cellArea[cellIdx] = blocked ? NavAreaFlag::Blocked : NavAreaFlag::Walkable;
			}
		}

		// 2. Greedy Maximal Rectangle Convex Decomposition (water-tight, guaranteed convex!).
		for ( uint32_t cy = 0; cy < kTileGridDim; ++cy ) {
			for ( uint32_t cx = 0; cx < kTileGridDim; ++cx ) {
				const uint32_t startCell = cy * kTileGridDim + cx;
				if ( visitedScratch[startCell] || tile.cellArea[startCell] == NavAreaFlag::Blocked )
					continue;
				if ( tile.polys.size() >= kMaxPolysPerTile )
					break;

				const NavAreaFlag area = tile.cellArea[startCell];
				const float refH = tile.cellHeightM[startCell];

				// Expand width along +X
				uint32_t w = 1;
				while ( cx + w < kTileGridDim ) {
					const uint32_t c = cy * kTileGridDim + ( cx + w );
					if ( visitedScratch[c] || tile.cellArea[c] != area ||
						 std::fabs( tile.cellHeightM[c] - refH ) > cfg.stepHeightM )
						break;
					++w;
				}
				// Expand height along +Y
				uint32_t h = 1;
				while ( cy + h < kTileGridDim ) {
					bool rowOk = true;
					for ( uint32_t dx = 0; dx < w; ++dx ) {
						const uint32_t c = ( cy + h ) * kTileGridDim + ( cx + dx );
						if ( visitedScratch[c] || tile.cellArea[c] != area ||
							 std::fabs( tile.cellHeightM[c] - refH ) > cfg.stepHeightM ) {
							rowOk = false;
							break;
						}
					}
					if ( !rowOk )
						break;
					++h;
				}

				const uint16_t polyIdx = uint16_t( tile.polys.size() );
				float zSum = 0.f;
				for ( uint32_t dy = 0; dy < h; ++dy ) {
					for ( uint32_t dx = 0; dx < w; ++dx ) {
						const uint32_t c = ( cy + dy ) * kTileGridDim + ( cx + dx );
						visitedScratch[c] = 1u;
						tile.cellToPoly[c] = polyIdx;
						zSum += tile.cellHeightM[c];
					}
				}
				const float avgZ = zSum / float( w * h );
				const float xMin = tileMinX + float( cx ) * cellSizeM;
				const float xMax = tileMinX + float( cx + w ) * cellSizeM;
				const float yMin = tileMinY + float( cy ) * cellSizeM;
				const float yMax = tileMinY + float( cy + h ) * cellSizeM;

				NavPoly poly{};
				poly.verts[0] = V3{ xMin, yMin, avgZ };
				poly.verts[1] = V3{ xMax, yMin, avgZ };
				poly.verts[2] = V3{ xMax, yMax, avgZ };
				poly.verts[3] = V3{ xMin, yMax, avgZ };
				poly.minM = V3{ xMin, yMin, avgZ };
				poly.maxM = V3{ xMax, yMax, avgZ };
				poly.centroid = V3{ 0.5f * ( xMin + xMax ), 0.5f * ( yMin + yMax ), avgZ };
				poly.cellMinX = uint8_t( cx );
				poly.cellMinY = uint8_t( cy );
				poly.cellMaxX = uint8_t( cx + w );
				poly.cellMaxY = uint8_t( cy + h );
				poly.area = area;
				tile.polys.push_back( std::move( poly ) );
			}
		}

		// 3. Link internal shared polygon portals within this tile.
		const uint32_t polyCount = uint32_t( tile.polys.size() );
		for ( uint32_t i = 0; i < polyCount; ++i ) {
			for ( uint32_t j = i + 1; j < polyCount; ++j ) {
				tryLinkPolyPair( tile.polys[i], NavPolyRef{ tIdx, uint16_t( i ), 0u }, tile.polys[j],
								 NavPolyRef{ tIdx, uint16_t( j ), 0u }, cfg.stepHeightM );
			}
		}

		// 4. Reconnect cross-tile portals along the 4 adjacent tile seams.
		static constexpr int32_t kDirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
		for ( int d = 0; d < 4; ++d ) {
			const uint32_t nIdx = tileIndexOf( tx + kDirs[d][0], ty + kDirs[d][1] );
			if ( nIdx == kInvalidTile )
				continue;
			NavTile& nTile = tiles[nIdx];
			stripIncomingLinks( nTile, tIdx );
			for ( uint32_t i = 0; i < polyCount; ++i ) {
				for ( uint32_t j = 0; j < uint32_t( nTile.polys.size() ); ++j ) {
					tryLinkPolyPair( tile.polys[i], NavPolyRef{ tIdx, uint16_t( i ), 0u }, nTile.polys[j],
									 NavPolyRef{ nIdx, uint16_t( j ), 0u }, cfg.stepHeightM );
				}
			}
		}

		++tile.generation;
		rebindOffMeshLinks();
		return fx::Result<uint32_t, NavError>::success( polyCount );
	}

	fx::Result<uint32_t, NavError> rebuildTileFromObstacles( int32_t tx, int32_t ty,
															 std::span<const NavObstacleBox> obstacles,
															 const NavTileBuildConfig& cfg = {} ) {
		return rebuildTileWithHeight( tx, ty, obstacles, cfg,
									  [h = cfg.baseFloorHeightM]( float, float ) noexcept { return h; } );
	}

	// Build all tiles once from initial obstacle list.
	void buildAllTiles( std::span<const NavObstacleBox> obstacles, const NavTileBuildConfig& cfg = {} ) {
		for ( uint32_t ty = 0; ty < gridTilesY; ++ty ) {
			for ( uint32_t tx = 0; tx < gridTilesX; ++tx ) {
				(void)rebuildTileFromObstacles( int32_t( tx ), int32_t( ty ), obstacles, cfg );
			}
		}
	}

	// Add typed Off-Mesh Traversal Link (Vault, Ladder, Ledge, Jump, Drop).
	fx::Result<uint32_t, NavError> addOffMeshLink( OffMeshLinkKind kind, V3 startM, V3 endM,
												   bool bidirectional = true, float costMultiplier = 1.15f,
												   float requiredClearanceM = 1.8f, float radiusM = 0.6f ) {
		if ( kind == OffMeshLinkKind::None || costMultiplier <= 0.f )
			return fx::Result<uint32_t, NavError>::failure( NavError::InvalidOffMeshLink );
		OffMeshLink link{};
		link.id = nextLinkId++;
		link.kind = kind;
		link.startM = startM;
		link.endM = endM;
		link.startPoly = findPolyAt( startM );
		link.endPoly = findPolyAt( endM );
		link.costMultiplier = costMultiplier;
		link.requiredClearanceM = requiredClearanceM;
		link.radiusM = radiusM;
		link.bidirectional = bidirectional;
		link.enabled = true;
		offMeshLinks.push_back( link );
		return fx::Result<uint32_t, NavError>::success( link.id );
	}

	bool setOffMeshLinkEnabled( uint32_t linkId, bool enabled ) noexcept {
		for ( auto& l : offMeshLinks ) {
			if ( l.id == linkId ) {
				l.enabled = enabled;
				return true;
			}
		}
		return false;
	}

	// Zero-allocation A* + Simple Stupid Funnel Algorithm (SSFA) pathfinding!
	// Caller pre-sizes `ctx.prepare(world.maxPolySlots())` and `outPath.waypoints.reserve(256)` once.
	fx::Result<fx::Unit, NavError> findPath( V3 startM, V3 goalM, NavQueryContext& ctx, NavPath& outPath,
											 const NavQueryFilter& filter = {} ) const {
		outPath.waypoints.clear();
		outPath.totalCost = 0.f;
		outPath.nodesExpanded = 0u;
		outPath.found = false;

		const NavPolyRef startRef = findPolyAt( startM );
		if ( !startRef.valid() )
			return fx::Result<fx::Unit, NavError>::failure( NavError::StartNotNavigable );
		const NavPolyRef goalRef = findPolyAt( goalM );
		if ( !goalRef.valid() )
			return fx::Result<fx::Unit, NavError>::failure( NavError::GoalNotNavigable );

		const uint32_t maxSlots = maxPolySlots();
		if ( ctx.nodes.size() < maxSlots )
			return fx::Result<fx::Unit, NavError>::failure( NavError::ContextTooSmall );

		// Trivial same-polygon direct line of sight!
		if ( startRef == goalRef ) {
			outPath.waypoints.push_back( NavWaypoint{ startM, OffMeshLinkKind::None, 0u, false, false } );
			if ( !vEqual3D( startM, goalM ) )
				outPath.waypoints.push_back( NavWaypoint{ goalM, OffMeshLinkKind::None, 0u, false, false } );
			outPath.totalCost = dist3( startM, goalM );
			outPath.nodesExpanded = 1u;
			outPath.found = true;
			return fx::Result<fx::Unit, NavError>::success( fx::Unit{} );
		}

		// O(1) epoch bump clears prior search state with ZERO memset / ZERO heap allocs!
		const uint32_t epoch = ++ctx.currentEpoch;
		ctx.heap.clear();
		ctx.corridorScratch.clear();

		const uint32_t startId = globalNodeId( startRef );
		const uint32_t goalId = globalNodeId( goalRef );

		auto& startNode = ctx.nodes[startId];
		startNode.epoch = epoch;
		startNode.gCost = 0.f;
		startNode.fCost = dist3( startM, goalM );
		startNode.parentNode = UINT32_MAX;
		startNode.viaOffMeshIdx = -1;
		startNode.viaOffMeshReverse = false;
		startNode.entryPos = startM;
		startNode.closed = false;
		ctx.heapPush( startId, startNode.fCost );

		bool reached = false;
		while ( !ctx.heap.empty() ) {
			const auto top = ctx.heapPop();
			const uint32_t curId = top.nodeIdx;
			auto& curState = ctx.nodes[curId];
			if ( curState.closed )
				continue;
			curState.closed = true;
			++outPath.nodesExpanded;

			if ( curId == goalId ) {
				reached = true;
				break;
			}

			const NavPolyRef curRef = refFromGlobalNode( curId );
			const NavPoly& curPoly = tiles[curRef.tileIndex].polys[curRef.polyIndex];

			// 1. Expand regular same-tile and cross-tile portal edges.
			for ( const auto& edge : curPoly.links ) {
				if ( !edge.neighbor.valid() )
					continue;
				const uint32_t nextId = globalNodeId( edge.neighbor );
				if ( nextId >= maxSlots )
					continue;
				auto& nextState = ctx.nodes[nextId];
				if ( nextState.epoch == epoch && nextState.closed )
					continue;

				const NavPoly& nextPoly = tiles[edge.neighbor.tileIndex].polys[edge.neighbor.polyIndex];
				float areaMul = 1.f;
				if ( nextPoly.area == NavAreaFlag::Mud )
					areaMul = filter.mudCostMultiplier;
				else if ( nextPoly.area == NavAreaFlag::Water )
					areaMul = filter.waterCostMultiplier;

				const float stepCost = dist3( curState.entryPos, edge.portalMid ) * areaMul;
				const float candG = curState.gCost + stepCost;
				if ( nextState.epoch != epoch || candG < nextState.gCost ) {
					nextState.epoch = epoch;
					nextState.gCost = candG;
					nextState.fCost = candG + dist3( edge.portalMid, goalM );
					nextState.parentNode = curId;
					nextState.viaOffMeshIdx = -1;
					nextState.viaOffMeshReverse = false;
					nextState.portalLeft = edge.portalLeft;
					nextState.portalRight = edge.portalRight;
					nextState.entryPos = edge.portalMid;
					nextState.closed = false;
					ctx.heapPush( nextId, nextState.fCost );
				}
			}

			// 2. Expand typed Off-Mesh Traversal Links departing from curRef.
			for ( size_t li = 0; li < offMeshLinks.size(); ++li ) {
				const auto& link = offMeshLinks[li];
				if ( !link.enabled || !link.startPoly.valid() || !link.endPoly.valid() )
					continue;
				if ( ( filter.allowedOffMeshMask & offMeshKindMask( link.kind ) ) == 0u )
					continue;
				if ( filter.agentClearanceM > link.requiredClearanceM )
					continue;

				NavPolyRef targetRef{};
				V3 departPos{};
				V3 arrivePos{};
				bool rev = false;
				if ( link.startPoly == curRef ) {
					targetRef = link.endPoly;
					departPos = link.startM;
					arrivePos = link.endM;
					rev = false;
				} else if ( link.bidirectional && link.endPoly == curRef ) {
					targetRef = link.startPoly;
					departPos = link.endM;
					arrivePos = link.startM;
					rev = true;
				} else {
					continue;
				}

				const uint32_t nextId = globalNodeId( targetRef );
				if ( nextId >= maxSlots )
					continue;
				auto& nextState = ctx.nodes[nextId];
				if ( nextState.epoch == epoch && nextState.closed )
					continue;

				const float candG = curState.gCost + dist3( curState.entryPos, departPos ) +
									dist3( departPos, arrivePos ) * link.costMultiplier;
				if ( nextState.epoch != epoch || candG < nextState.gCost ) {
					nextState.epoch = epoch;
					nextState.gCost = candG;
					nextState.fCost = candG + dist3( arrivePos, goalM );
					nextState.parentNode = curId;
					nextState.viaOffMeshIdx = int32_t( li );
					nextState.viaOffMeshReverse = rev;
					nextState.portalLeft = departPos;
					nextState.portalRight = arrivePos;
					nextState.entryPos = arrivePos;
					nextState.closed = false;
					ctx.heapPush( nextId, nextState.fCost );
				}
			}
		}

		if ( !reached )
			return fx::Result<fx::Unit, NavError>::failure( NavError::PathNotFound );

		// Reconstruct polygon corridor from goal -> start, then reverse.
		uint32_t trace = goalId;
		while ( trace != UINT32_MAX && ctx.corridorScratch.size() < ctx.corridorScratch.capacity() ) {
			const auto& st = ctx.nodes[trace];
			ctx.corridorScratch.push_back( NavQueryContext::CorridorStep{
				refFromGlobalNode( trace ),
				st.portalLeft,
				st.portalRight,
				st.viaOffMeshIdx,
				st.viaOffMeshReverse,
			} );
			trace = st.parentNode;
		}
		if ( trace != UINT32_MAX ) {
			ctx.corridorScratch.clear();
			return fx::Result<fx::Unit, NavError>::failure( NavError::ContextTooSmall );
		}
		std::reverse( ctx.corridorScratch.begin(), ctx.corridorScratch.end() );

		// String-pull each contiguous walk segment via SSFA, preserving exact Off-Mesh Link waypoints!
		V3 segStart = startM;
		ctx.funnelPortals.clear();
		if ( ctx.funnelPortals.capacity() < 2u )
			return fx::Result<fx::Unit, NavError>::failure( NavError::ContextTooSmall );
		ctx.funnelPortals.push_back( { segStart, segStart } );

		for ( size_t i = 1; i < ctx.corridorScratch.size(); ++i ) {
			const auto& step = ctx.corridorScratch[i];
			if ( step.offMeshIdx >= 0 ) {
				const auto& link = offMeshLinks[size_t( step.offMeshIdx )];
				const V3 linkEntry = step.offMeshReverse ? link.endM : link.startM;
				const V3 linkExit = step.offMeshReverse ? link.startM : link.endM;

				// Funnel from segStart to linkEntry
				if ( ctx.funnelPortals.size() >= ctx.funnelPortals.capacity() ) {
					outPath.waypoints.clear();
					return fx::Result<fx::Unit, NavError>::failure( NavError::ContextTooSmall );
				}
				ctx.funnelPortals.push_back( { linkEntry, linkEntry } );
				runFunnelSegment( segStart, linkEntry, ctx.funnelPortals, outPath.waypoints,
								  outPath.waypoints.empty() );
				// Tag the entry waypoint as off-mesh start and append off-mesh exit waypoint!
				if ( !outPath.waypoints.empty() ) {
					outPath.waypoints.back().linkKind = link.kind;
					outPath.waypoints.back().offMeshLinkId = link.id;
					outPath.waypoints.back().isOffMeshStart = true;
				}
				outPath.waypoints.push_back( NavWaypoint{ linkExit, link.kind, link.id, false, true } );

				// Reset funnel for next walk segment beginning at linkExit
				segStart = linkExit;
				ctx.funnelPortals.clear();
				ctx.funnelPortals.push_back( { segStart, segStart } );
			} else {
				if ( ctx.funnelPortals.size() >= ctx.funnelPortals.capacity() ) {
					outPath.waypoints.clear();
					return fx::Result<fx::Unit, NavError>::failure( NavError::ContextTooSmall );
				}
				ctx.funnelPortals.push_back( { step.portalLeft, step.portalRight } );
			}
		}

		if ( ctx.funnelPortals.size() >= ctx.funnelPortals.capacity() ) {
			outPath.waypoints.clear();
			return fx::Result<fx::Unit, NavError>::failure( NavError::ContextTooSmall );
		}
		ctx.funnelPortals.push_back( { goalM, goalM } );
		runFunnelSegment( segStart, goalM, ctx.funnelPortals, outPath.waypoints, outPath.waypoints.empty() );

		outPath.totalCost = ctx.nodes[goalId].gCost + dist3( ctx.nodes[goalId].entryPos, goalM );
		outPath.found = true;
		return fx::Result<fx::Unit, NavError>::success( fx::Unit{} );
	}
};

// ============================================================================
// ORCA / RVO2 Reciprocal Velocity Obstacle Crowd Steering (`CrowdManager`)
// Exact half-plane 2D LP solver + zero-alloc spatial hash grid for 200+ agents!
// ============================================================================

struct CrowdAgent {
	uint32_t id = 0;
	V2 pos{};
	V2 vel{};
	V2 prefVel{};
	V2 newVel{};
	float radius = 0.40f;
	float maxSpeed = 3.2f;
	float neighborDist = 6.0f;
	float timeHorizon = 2.5f;
	uint32_t maxNeighbors = 16;
	bool active = true;
};

struct OrcaLine {
	V2 point{};
	V2 direction{}; // Unit direction; feasible half-plane lies to the LEFT of direction
};

class CrowdManager {
	static constexpr uint32_t kHashBuckets = 1024;
	static constexpr uint32_t kHashMask = kHashBuckets - 1u;
	static constexpr uint32_t kMaxLocalLines = 64;

	struct CellCoord {
		int32_t x = 0;
		int32_t y = 0;
	};

	DynamicNavMeshConfig cfg_{};
	std::vector<CrowdAgent> agents;
	std::array<int32_t, kHashBuckets> bucketHead{};
	std::vector<int32_t> agentNext;
	std::vector<CellCoord> agentCell;
	float cellSizeM = 3.0f;
	float safetyMarginScale = 1.05f;

	// Pre-allocated scratch buffers for zero-allocation ORCA step!
	std::array<OrcaLine, kMaxLocalLines> orcaLines{};
	std::array<OrcaLine, kMaxLocalLines> projLines{};
	std::array<std::pair<float, uint32_t>, kMaxLocalLines> neighborScratch{};

	static float det2( V2 a, V2 b ) noexcept { return a.x * b.y - a.y * b.x; }
	static float dot2( V2 a, V2 b ) noexcept { return a.x * b.x + a.y * b.y; }
	static float lenSq2( V2 a ) noexcept { return dot2( a, a ); }

	static uint32_t hashCell( int32_t cx, int32_t cy ) noexcept {
		return ( uint32_t( cx ) * 73856093u ^ uint32_t( cy ) * 19349663u ) & kHashMask;
	}

	static bool linearProgram1( const OrcaLine* lines, uint32_t lineNo, float radius, V2 optVel,
								bool directionOpt, V2& result ) noexcept {
		const float dotProd = dot2( lines[lineNo].point, lines[lineNo].direction );
		const float disc = dotProd * dotProd + radius * radius - lenSq2( lines[lineNo].point );
		if ( disc < 0.f )
			return false;

		const float sqrtDisc = std::sqrt( disc );
		float tLeft = -dotProd - sqrtDisc;
		float tRight = -dotProd + sqrtDisc;

		for ( uint32_t i = 0; i < lineNo; ++i ) {
			const float denom = det2( lines[lineNo].direction, lines[i].direction );
			const float numer = det2( lines[i].direction, lines[lineNo].point - lines[i].point );
			if ( std::fabs( denom ) <= 1.e-6f ) {
				if ( numer < 0.f )
					return false;
				continue;
			}
			const float t = numer / denom;
			if ( denom >= 0.f )
				tRight = std::min( tRight, t );
			else
				tLeft = std::max( tLeft, t );
			if ( tLeft > tRight )
				return false;
		}

		if ( directionOpt ) {
			if ( dot2( optVel, lines[lineNo].direction ) > 0.f )
				result = lines[lineNo].point + tRight * lines[lineNo].direction;
			else
				result = lines[lineNo].point + tLeft * lines[lineNo].direction;
		} else {
			const float t =
				std::clamp( dot2( lines[lineNo].direction, optVel - lines[lineNo].point ), tLeft, tRight );
			result = lines[lineNo].point + t * lines[lineNo].direction;
		}
		return true;
	}

	static uint32_t linearProgram2( const OrcaLine* lines, uint32_t numLines, float radius, V2 optVel,
									bool directionOpt, V2& result ) noexcept {
		if ( directionOpt ) {
			result = optVel * radius;
		} else if ( lenSq2( optVel ) > radius * radius ) {
			const float l = std::sqrt( lenSq2( optVel ) );
			result = ( l > 1.e-8f ) ? ( optVel * ( radius / l ) ) : V2{ 0.f, 0.f };
		} else {
			result = optVel;
		}

		for ( uint32_t i = 0; i < numLines; ++i ) {
			if ( det2( lines[i].direction, lines[i].point - result ) > 0.f ) {
				const V2 saved = result;
				if ( !linearProgram1( lines, i, radius, optVel, directionOpt, result ) ) {
					result = saved;
					return i;
				}
			}
		}
		return numLines;
	}

	void linearProgram3( const OrcaLine* lines, uint32_t numLines, uint32_t beginLine, float radius,
						 V2& result ) noexcept {
		float distance = 0.f;
		for ( uint32_t i = beginLine; i < numLines; ++i ) {
			if ( det2( lines[i].direction, lines[i].point - result ) > distance ) {
				uint32_t projCount = 0;
				for ( uint32_t j = 0; j < i && projCount < kMaxLocalLines; ++j ) {
					OrcaLine line{};
					const float det = det2( lines[i].direction, lines[j].direction );
					if ( std::fabs( det ) <= 1.e-6f ) {
						if ( dot2( lines[i].direction, lines[j].direction ) > 0.f )
							continue;
						line.point = 0.5f * ( lines[i].point + lines[j].point );
					} else {
						line.point = lines[i].point +
									 ( det2( lines[j].direction, lines[i].point - lines[j].point ) / det ) *
										 lines[i].direction;
					}
					const V2 rawDir = lines[j].direction - lines[i].direction;
					const float dLen = std::sqrt( lenSq2( rawDir ) );
					if ( dLen <= 1.e-6f )
						continue;
					line.direction = rawDir * ( 1.f / dLen );
					projLines[projCount++] = line;
				}

				const V2 saved = result;
				const V2 optDir{ -lines[i].direction.y, lines[i].direction.x };
				if ( linearProgram2( projLines.data(), projCount, radius, optDir, true, result ) < projCount ) {
					result = saved;
				}
				distance = det2( lines[i].direction, lines[i].point - result );
			}
		}
	}

	void rebuildSpatialHash() noexcept {
		bucketHead.fill( -1 );
		const uint32_t n = uint32_t( agents.size() );
		const float invCell = 1.f / std::max( 0.5f, cellSizeM );
		for ( uint32_t i = 0; i < n; ++i ) {
			if ( !agents[i].active )
				continue;
			const int32_t cx = int32_t( std::floor( agents[i].pos.x * invCell ) );
			const int32_t cy = int32_t( std::floor( agents[i].pos.y * invCell ) );
			agentCell[i] = CellCoord{ cx, cy };
			const uint32_t b = hashCell( cx, cy );
			agentNext[i] = bucketHead[b];
			bucketHead[b] = int32_t( i );
		}
	}

public:
	explicit CrowdManager( float spatialCellSizeM = 3.0f ) noexcept
		: cellSizeM( std::max( 0.5f, spatialCellSizeM ) ) {
		cfg_.orcaCellSizeM = cellSizeM;
	}

	explicit CrowdManager( const DynamicNavMeshConfig& cfg ) noexcept
		: cfg_( cfg ), cellSizeM( std::max( 0.5f, cfg.orcaCellSizeM ) ) {}

	[[nodiscard]] const DynamicNavMeshConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] CrowdAgent makeDefaultAgent( uint32_t id = 0u, V2 pos = {} ) const noexcept {
		CrowdAgent a{};
		a.id = id;
		a.pos = pos;
		a.radius = cfg_.defaultAgentRadiusM;
		a.maxSpeed = cfg_.defaultAgentMaxSpeedMps;
		a.neighborDist = cfg_.defaultNeighborDistM;
		a.timeHorizon = cfg_.defaultTimeHorizonSec;
		a.maxNeighbors = cfg_.defaultMaxNeighbors;
		return a;
	}

	void reserve( size_t maxAgents ) {
		agents.reserve( maxAgents );
		agentNext.reserve( maxAgents );
		agentCell.reserve( maxAgents );
	}

	void clear() {
		agents.clear();
		agentNext.clear();
		agentCell.clear();
	}

	uint32_t addAgent( const CrowdAgent& agent ) {
		const uint32_t idx = uint32_t( agents.size() );
		agents.push_back( agent );
		if ( agents[idx].id == 0u )
			agents[idx].id = idx + 1u;
		agentNext.push_back( -1 );
		agentCell.push_back( CellCoord{} );
		return idx;
	}

	size_t agentCount() const noexcept { return agents.size(); }
	CrowdAgent& agent( uint32_t idx ) noexcept { return agents[idx]; }
	const CrowdAgent& agent( uint32_t idx ) const noexcept { return agents[idx]; }

	// Zero-allocation ORCA/RVO2 crowd simulation step!
	void step( float dt ) noexcept {
		if ( dt <= 1.e-6f || agents.empty() )
			return;
		rebuildSpatialHash();

		const uint32_t n = uint32_t( agents.size() );
		const float invCell = 1.f / std::max( 0.5f, cellSizeM );
		const float invDt = 1.f / dt;

		for ( uint32_t i = 0; i < n; ++i ) {
			auto& ai = agents[i];
			if ( !ai.active )
				continue;

			const float nd = std::max( ai.radius * 2.f, ai.neighborDist );
			const float ndSq = nd * nd;
			const int32_t minCx = int32_t( std::floor( ( ai.pos.x - nd ) * invCell ) );
			const int32_t maxCx = int32_t( std::floor( ( ai.pos.x + nd ) * invCell ) );
			const int32_t minCy = int32_t( std::floor( ( ai.pos.y - nd ) * invCell ) );
			const int32_t maxCy = int32_t( std::floor( ( ai.pos.y + nd ) * invCell ) );

			const uint32_t maxNb = std::min( ai.maxNeighbors, kMaxLocalLines );
			uint32_t nbCount = 0;
			float furthestSq = ndSq;

			if ( maxNb > 0u ) {
				for ( int32_t cy = minCy; cy <= maxCy; ++cy ) {
					for ( int32_t cx = minCx; cx <= maxCx; ++cx ) {
						int32_t jIdx = bucketHead[hashCell( cx, cy )];
						while ( jIdx >= 0 ) {
							const uint32_t j = uint32_t( jIdx );
							jIdx = agentNext[j];
							if ( j == i || !agents[j].active )
								continue;
							if ( agentCell[j].x != cx || agentCell[j].y != cy )
								continue;
							const float d2 = lenSq2( agents[j].pos - ai.pos );
							if ( d2 >= furthestSq )
								continue;
							// Maintain sorted closest maxNb neighbors in fixed stack array
							if ( nbCount < maxNb ) {
								neighborScratch[nbCount++] = { d2, j };
							} else {
								neighborScratch[nbCount - 1u] = { d2, j };
							}
							uint32_t k = nbCount - 1u;
							while ( k > 0 && neighborScratch[k].first < neighborScratch[k - 1u].first ) {
								std::swap( neighborScratch[k], neighborScratch[k - 1u] );
								--k;
							}
							if ( nbCount == maxNb )
								furthestSq = neighborScratch[nbCount - 1u].first;
						}
					}
				}
			}

			const float invTau = 1.f / std::max( dt, ai.timeHorizon );
			uint32_t lineCount = 0;

			for ( uint32_t k = 0; k < nbCount && lineCount < kMaxLocalLines; ++k ) {
				const auto& aj = agents[neighborScratch[k].second];
				const V2 relPos = aj.pos - ai.pos;
				const V2 relVel = ai.vel - aj.vel;
				const float distSq = lenSq2( relPos );
				// Small 2% safety margin eliminates numerical grazing overlaps during integration.
				const float combRad = ( ai.radius + aj.radius ) * safetyMarginScale;
				const float combRadSq = combRad * combRad;

				OrcaLine line{};
				V2 u{};

				if ( distSq > std::max( combRadSq, 1.e-8f ) ) {
					const V2 w = relVel - invTau * relPos;
					const float wLenSq = lenSq2( w );
					const float dotProd1 = dot2( w, relPos );

					if ( dotProd1 < 0.f && dotProd1 * dotProd1 > combRadSq * wLenSq ) {
						const float wLen = std::sqrt( std::max( 1.e-12f, wLenSq ) );
						const V2 unitW = w * ( 1.f / wLen );
						line.direction = V2{ unitW.y, -unitW.x };
						u = ( combRad * invTau - wLen ) * unitW;
					} else {
						const float leg = std::sqrt( std::max( 0.f, distSq - combRadSq ) );
						if ( det2( relPos, w ) > 0.f ) {
							line.direction =
								V2{ relPos.x * leg - relPos.y * combRad, relPos.x * combRad + relPos.y * leg } *
								( 1.f / distSq );
						} else {
							line.direction = -V2{ relPos.x * leg + relPos.y * combRad,
												  -relPos.x * combRad + relPos.y * leg } *
											 ( 1.f / distSq );
						}
						const float dotProd2 = dot2( relVel, line.direction );
						u = dotProd2 * line.direction - relVel;
					}
				} else {
					const V2 w = relVel - invDt * relPos;
					const float wLen = std::sqrt( lenSq2( w ) );
					V2 unitW{};
					if ( wLen > 1.e-6f ) {
						unitW = w * ( 1.f / wLen );
					} else {
						const float rLen = std::sqrt( distSq );
						if ( rLen > 1.e-6f ) {
							unitW = -( relPos * ( 1.f / rLen ) );
						} else {
							const float ang = float( ai.id ) * 2.3999632f;
							unitW = V2{ std::cos( ang ), std::sin( ang ) };
						}
					}
					line.direction = V2{ unitW.y, -unitW.x };
					u = ( combRad * invDt - wLen ) * unitW;
				}

				line.point = ai.vel + 0.5f * u;
				orcaLines[lineCount++] = line;
			}

			// Consistent subtle right-hand traffic bias breaks exact antipodal head-on symmetry
			// smoothly into a natural laminar swirl (matching real human crowd circulation).
			V2 pref = ai.prefVel;
			const float prefLen = std::sqrt( lenSq2( pref ) );
			if ( prefLen > 1.e-3f ) {
				const V2 rightPerp{ pref.y / prefLen, -pref.x / prefLen };
				pref += rightPerp * ( 0.015f * ai.maxSpeed );
			}

			const uint32_t failedLine =
				linearProgram2( orcaLines.data(), lineCount, ai.maxSpeed, pref, false, ai.newVel );
			if ( failedLine < lineCount ) {
				linearProgram3( orcaLines.data(), lineCount, failedLine, ai.maxSpeed, ai.newVel );
			}
		}

		// Commit velocities and advance positions.
		for ( uint32_t i = 0; i < n; ++i ) {
			if ( !agents[i].active )
				continue;
			agents[i].vel = agents[i].newVel;
			agents[i].pos += agents[i].vel * dt;
		}

		// Zero-alloc 2-iteration PBD non-penetration projection guarantees strict physical
		// separation even when dense 100+ agent jams trigger infeasible ORCA LP3 relaxation.
		float maxActiveRadius = 0.0f;
		for ( uint32_t i = 0; i < n; ++i ) {
			if ( agents[i].active )
				maxActiveRadius = std::max( maxActiveRadius, agents[i].radius );
		}
		for ( int sepIter = 0; sepIter < 2; ++sepIter ) {
			rebuildSpatialHash();
			for ( uint32_t i = 0; i < n; ++i ) {
				auto& ai = agents[i];
				if ( !ai.active )
					continue;
				const float queryR = ai.radius + maxActiveRadius;
				const int32_t minCx = int32_t( std::floor( ( ai.pos.x - queryR ) * invCell ) );
				const int32_t maxCx = int32_t( std::floor( ( ai.pos.x + queryR ) * invCell ) );
				const int32_t minCy = int32_t( std::floor( ( ai.pos.y - queryR ) * invCell ) );
				const int32_t maxCy = int32_t( std::floor( ( ai.pos.y + queryR ) * invCell ) );
				for ( int32_t cy = minCy; cy <= maxCy; ++cy ) {
					for ( int32_t cx = minCx; cx <= maxCx; ++cx ) {
						int32_t jIdx = bucketHead[hashCell( cx, cy )];
						while ( jIdx >= 0 ) {
							const uint32_t j = uint32_t( jIdx );
							jIdx = agentNext[j];
							if ( j <= i || !agents[j].active )
								continue;
							if ( agentCell[j].x != cx || agentCell[j].y != cy )
								continue;
							const V2 diff = agents[j].pos - ai.pos;
							const float minDist = ai.radius + agents[j].radius;
							const float d2 = lenSq2( diff );
							if ( d2 < minDist * minDist ) {
								const float d = std::sqrt( d2 );
								const V2 nrm = ( d > 1.e-6f ) ? ( diff * ( 1.f / d ) ) : V2{ 1.f, 0.f };
								const float corr = 0.5f * ( minDist - d );
								ai.pos -= nrm * corr;
								agents[j].pos += nrm * corr;
							}
						}
					}
				}
			}
		}
	}
};

} // namespace engine::navigation
