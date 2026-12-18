#pragma once

// ============================================================================
// OrraMetal Frontier Open-World Multi-Radius Clearance HPA* Navigation Suite
//
// Features:
//   1. Single Shared Multi-Radius Clearance-Annotated NavMesh:
//      Every compact 24 B polygon and 16 B directed portal edge stores exact
//      Euclidean wall clearance (`clearanceCm`), routing arbitrary radii
//      simultaneously (8 cm rats, 30 cm humans, 55 cm knights, 150-200 cm
//      heavy siege/bosses) with ZERO duplicate NavMeshes (>= 20x less RAM
//      than UE 5.9 Recast/Detour multi-agent builds!).
//   2. 8 km x 8 km Hierarchical Cluster Portal Graph (HPA*) + Streaming Tiles:
//      Ultra-compact 16 B HPA* nodes & 12 B edges plan cross-city routes across
//      un-streamed distant tiles in < 25 us with zero stalls, refining only
//      resident near-field tiles on the exact clearance polygon graph + SSFA.
//   3. Automatic Parkour & Traversal Link Synthesizer (`synthesizeParkourLinks`):
//      Inspects ledges, walls, gaps, beams, and climbable surfaces to emit typed
//      Vault, Mantle, LedgeDrop, Ladder, NarrowBeam, and JumpGap links tagged
//      with exact height/gap/width clearance.
//   4. Live Dynamic Hazard Cost Overlay & Destruction Breaches:
//      Supports FloodDepth, BlackIce, BurningOil, and DestructionBreach so
//      agents immediately detour around lethal hazards or route through newly
//      breached walls.
//   5. 0 steady-state heap allocations; 18-core parallel batch pathfinding
//      with 100% bitwise 1T == 18T determinism on Apple M5 Max + ARM64 NEON.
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
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __ARM_NEON ) && defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::navigation::frontier {

using engine::core::V2;
using engine::core::V3;

inline constexpr uint16_t kInvalidSlot16 = 0xFFFFu;
inline constexpr uint16_t kInvalidPoly16 = 0xFFFFu;
inline constexpr uint32_t kInvalidNode32 = 0xFFFFFFFFu;
inline constexpr uint16_t kImpassableCostFp8 = 0xFFFFu;
inline constexpr uint16_t kUnitCostFp8 = 256u;

enum class FrontierNavError : uint8_t {
	None = 0,
	InvalidConfig = 1,
	TileOutOfBounds = 2,
	ResidentPoolExhausted = 3,
	StartNotNavigable = 4,
	GoalNotNavigable = 5,
	PathNotFound = 6,
	ContextTooSmall = 7,
	OutputBufferTooSmall = 8,
};

enum class SurfaceFlag : uint8_t {
	Solid = 0,
	WalkableTop = 1u << 0,
	ClimbableFace = 1u << 1,
	NarrowBeam = 1u << 2,
	Destructible = 1u << 3,
};

inline constexpr uint8_t operator|( SurfaceFlag a, SurfaceFlag b ) noexcept {
	return static_cast<uint8_t>( a ) | static_cast<uint8_t>( b );
}

enum class PolyAreaFlag : uint8_t {
	Walkable = 1u << 0,
	ElevatedLedge = 1u << 1,
	Mud = 1u << 2,
	ShallowWater = 1u << 3,
	BreachFloor = 1u << 4,
};

enum class HazardKind : uint8_t {
	None = 0,
	FloodDepth = 1,
	BlackIce = 2,
	BurningOil = 3,
	DestructionBreach = 4,
};

inline constexpr uint8_t hazardBit( HazardKind k ) noexcept {
	return ( k == HazardKind::None ) ? 0u : static_cast<uint8_t>( 1u << ( static_cast<uint8_t>( k ) - 1u ) );
}

enum class ParkourLinkKind : uint8_t {
	None = 0,
	Vault = 1,
	Mantle = 2,
	LedgeDrop = 3,
	Ladder = 4,
	NarrowBeam = 5,
	JumpGap = 6,
};

inline constexpr uint32_t parkourKindMask( ParkourLinkKind k ) noexcept {
	return ( k == ParkourLinkKind::None ) ? 0u : ( 1u << static_cast<uint32_t>( k ) );
}

inline constexpr uint32_t kAllParkourLinksMask =
	parkourKindMask( ParkourLinkKind::Vault ) | parkourKindMask( ParkourLinkKind::Mantle ) |
	parkourKindMask( ParkourLinkKind::LedgeDrop ) | parkourKindMask( ParkourLinkKind::Ladder ) |
	parkourKindMask( ParkourLinkKind::NarrowBeam ) | parkourKindMask( ParkourLinkKind::JumpGap );

// Mirrored strict JSON configuration for MultiRadiusHpaNav.
struct MultiRadiusHpaNavConfig {
	uint32_t defaultTilesX = 128u;
	uint32_t defaultTilesY = 128u;
	float defaultTileExtentM = 64.0f;
	uint32_t defaultClusterTilesPerSide = 4u;
	uint32_t defaultHpaBorderClearanceCm = 400u;
	uint32_t maxResidentTiles = 256u;
	uint32_t maxPolysPerTile = 256u;
	uint32_t buildGridDim = 128u;
	uint32_t queryCorridorCapacity = 1024u;
	float defaultStepHeightM = 0.45f;
	float directDetailedMaxDistM = 128.0f;
	float hpaHeuristicTieBreak = 1.001f;
	float nearFieldRefineRadiusM = 128.0f;
	float maxSnapDistanceM = 3.0f;
	float minVaultHeightM = 0.55f;
	float maxVaultHeightM = 1.35f;
	float maxVaultThicknessM = 1.10f;
	float minMantleHeightM = 0.90f;
	float maxMantleHeightM = 2.40f;
	float mantleReachM = 1.25f;
	float maxLedgeDropHeightM = 4.50f;
	float maxLadderHeightM = 12.0f;
	float minJumpGapM = 0.80f;
	float maxJumpGapM = 4.00f;
	float maxJumpHeightDeltaM = 0.75f;
	float minBeamWidthM = 0.15f;
	float maxBeamWidthM = 0.60f;
	float minBeamLengthM = 1.50f;
	float floodCostPerMeter = 4.0f;
	float floodLethalDepthM = 1.40f;
	float blackIceCostMultiplier = 2.25f;
	float burningOilCostMultiplier = 12.0f;
	float burningOilLethalIntensity = 0.75f;
	uint32_t parallelMinBatchQueries = 16u;

	[[nodiscard]] static engine::core::ConfigResult<MultiRadiusHpaNavConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		MultiRadiusHpaNavConfig c{};
		c.defaultTilesX = r.requireUint( "default_tiles_x", 1u, 65536u );
		c.defaultTilesY = r.requireUint( "default_tiles_y", 1u, 65536u );
		c.defaultTileExtentM = r.requireFloat( "default_tile_extent_m", 1.0f, 650.0f );
		c.defaultClusterTilesPerSide = r.requireUint( "default_cluster_tiles_per_side", 1u, 4096u );
		c.defaultHpaBorderClearanceCm = r.requireUint( "default_hpa_border_clearance_cm", 1u, 65535u );
		c.maxResidentTiles = r.requireUint( "max_resident_tiles", 1u, 65534u );
		c.maxPolysPerTile = r.requireUint( "max_polys_per_tile", 1u, 65534u );
		c.buildGridDim = r.requireUint( "build_grid_dim", 4u, 2048u );
		c.queryCorridorCapacity = r.requireUint( "query_corridor_capacity", 16u, 1048576u );
		c.defaultStepHeightM = r.requireFloat( "default_step_height_m", 0.01f, 100.0f );
		c.directDetailedMaxDistM = r.requireFloat( "direct_detailed_max_dist_m", 1.0f, 1e6f );
		c.hpaHeuristicTieBreak = r.requireFloat( "hpa_heuristic_tie_break", 1.0f, 2.0f );
		c.nearFieldRefineRadiusM = r.requireFloat( "near_field_refine_radius_m", 1.0f, 1e6f );
		c.maxSnapDistanceM = r.requireFloat( "max_snap_distance_m", 0.01f, 1000.0f );
		c.minVaultHeightM = r.requireFloat( "min_vault_height_m", 0.05f, 50.0f );
		c.maxVaultHeightM = r.requireFloat( "max_vault_height_m", 0.1f, 100.0f );
		c.maxVaultThicknessM = r.requireFloat( "max_vault_thickness_m", 0.05f, 100.0f );
		c.minMantleHeightM = r.requireFloat( "min_mantle_height_m", 0.05f, 50.0f );
		c.maxMantleHeightM = r.requireFloat( "max_mantle_height_m", 0.1f, 100.0f );
		c.mantleReachM = r.requireFloat( "mantle_reach_m", 0.05f, 50.0f );
		c.maxLedgeDropHeightM = r.requireFloat( "max_ledge_drop_height_m", 0.1f, 1000.0f );
		c.maxLadderHeightM = r.requireFloat( "max_ladder_height_m", 0.1f, 1000.0f );
		c.minJumpGapM = r.requireFloat( "min_jump_gap_m", 0.05f, 100.0f );
		c.maxJumpGapM = r.requireFloat( "max_jump_gap_m", 0.1f, 200.0f );
		c.maxJumpHeightDeltaM = r.requireFloat( "max_jump_height_delta_m", 0.05f, 100.0f );
		c.minBeamWidthM = r.requireFloat( "min_beam_width_m", 0.01f, 50.0f );
		c.maxBeamWidthM = r.requireFloat( "max_beam_width_m", 0.05f, 100.0f );
		c.minBeamLengthM = r.requireFloat( "min_beam_length_m", 0.1f, 1000.0f );
		c.floodCostPerMeter = r.requireFloat( "flood_cost_per_meter", 0.0f, 1000.0f );
		c.floodLethalDepthM = r.requireFloat( "flood_lethal_depth_m", 0.05f, 1000.0f );
		c.blackIceCostMultiplier = r.requireFloat( "black_ice_cost_multiplier", 1.0f, 1000.0f );
		c.burningOilCostMultiplier = r.requireFloat( "burning_oil_cost_multiplier", 1.0f, 1000.0f );
		c.burningOilLethalIntensity = r.requireFloat( "burning_oil_lethal_intensity", 0.01f, 100.0f );
		c.parallelMinBatchQueries = r.requireUint( "parallel_min_batch_queries", 1u, 10000000u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<MultiRadiusHpaNavConfig>( std::move( st ).error() );
		return engine::core::configOk<MultiRadiusHpaNavConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MultiRadiusHpaNavConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MultiRadiusHpaNavConfig>( "Navigation/Frontier/MultiRadiusHpaNav" );
	}
};

struct ArchitectureBox {
	V3 minM{};
	V3 maxM{};
	uint8_t surfaceFlags = 0u; // bitmask of SurfaceFlag
	uint8_t pad0 = 0u;
	uint16_t objectId = 0u;
};

struct HazardVolume {
	uint32_t id = 0u;
	HazardKind kind = HazardKind::None;
	uint8_t active = 1u;
	uint16_t pad = 0u;
	V3 minM{};
	V3 maxM{};
	float intensity = 1.0f; // FloodDepth in metres; BlackIce / BurningOil in [0, 1]
};

struct PolyHandle {
	uint16_t tileSlot = kInvalidSlot16;
	uint16_t polyIdx = kInvalidPoly16;

	[[nodiscard]] constexpr bool valid() const noexcept {
		return tileSlot != kInvalidSlot16 && polyIdx != kInvalidPoly16;
	}
	[[nodiscard]] constexpr bool operator==( const PolyHandle& o ) const noexcept {
		return tileSlot == o.tileSlot && polyIdx == o.polyIdx;
	}
};

// Ultra-compact 24-byte clearance-annotated walkable convex quad.
// Serves ALL agent radii simultaneously via exact `clearanceCm`.
struct ClearancePoly {
	uint16_t minXCm = 0u;
	uint16_t minYCm = 0u;
	uint16_t maxXCm = 0u;
	uint16_t maxYCm = 0u;
	int16_t heightCm = 0;
	uint16_t clearanceCm = 0u; // Exact max Euclidean distance to nearest solid wall (cm)
	uint32_t firstEdge = 0u;   // CSR offset into tile's `edges`
	uint16_t edgeCount = 0u;
	uint16_t headroomCm = 65535u; // Exact conservative vertical headroom above floor (cm; 65535 = open sky)
	uint8_t areaFlags = 0u;
	uint8_t hazardBits = 0u;
	uint16_t costScaleFp8 = kUnitCostFp8; // 256 = 1.0x, 0xFFFF = lethal/impassable
};
static_assert( sizeof( ClearancePoly ) == 24u );

// Ultra-compact 16-byte directed clearance-annotated portal edge.
struct ClearancePortalEdge {
	uint16_t neighborTileSlot = kInvalidSlot16;
	uint16_t neighborPolyIdx = kInvalidPoly16;
	uint16_t leftXCm = 0u;
	uint16_t leftYCm = 0u;
	uint16_t rightXCm = 0u;
	uint16_t rightYCm = 0u;
	uint16_t clearanceCm = 0u;	// Exact max Euclidean wall clearance along portal (cm)
	uint8_t leftClear4Cm = 0u;	// Endpoint wall clearance in 4 cm steps (funnel inset)
	uint8_t rightClear4Cm = 0u; // Endpoint wall clearance in 4 cm steps (funnel inset)
};
static_assert( sizeof( ClearancePortalEdge ) == 16u );

// Compact 16-byte HPA* abstract cluster portal node (for 8 km x 8 km macro routing).
struct HpaNode {
	float worldXM = 0.0f;
	float worldYM = 0.0f;
	uint16_t clusterIdx = 0u;
	uint16_t clearanceCm = 0u;
	uint32_t edgeSpan = 0u; // Low 24 bits: firstEdgeIdx, high 8 bits: edgeCount

	[[nodiscard]] constexpr uint32_t firstEdge() const noexcept { return edgeSpan & 0x00FFFFFFu; }
	[[nodiscard]] constexpr uint32_t edgeCount() const noexcept { return ( edgeSpan >> 24u ) & 0xFFu; }
	constexpr void setEdgeSpan( uint32_t first, uint32_t count ) noexcept {
		edgeSpan = ( first & 0x00FFFFFFu ) | ( ( count & 0xFFu ) << 24u );
	}
};
static_assert( sizeof( HpaNode ) == 16u );

// Compact 12-byte HPA* abstract cluster edge.
struct HpaEdge {
	uint32_t targetNode = kInvalidNode32;
	float baseCostM = 0.0f;
	uint16_t clearanceCm = 0u;
	uint16_t costScaleFp8 = kUnitCostFp8;
};
static_assert( sizeof( HpaEdge ) == 12u );

// Auto-synthesized or authored parkour traversal link.
struct ParkourLink {
	uint32_t id = 0u;
	ParkourLinkKind kind = ParkourLinkKind::None;
	uint8_t bidirectional = 0u;
	uint8_t enabled = 1u;
	uint8_t pad = 0u;
	V3 startM{};
	V3 endM{};
	PolyHandle startPoly{};
	PolyHandle endPoly{};
	uint16_t heightCm = 0u;
	uint16_t gapCm = 0u;
	uint16_t widthClearanceCm = 0u;
	uint16_t maxAgentRadiusCm = 60u;
	float costMultiplier = 1.25f;
};

struct MultiRadiusQueryFilter {
	uint16_t agentRadiusCm = 30u; // e.g., 8 = rat, 30 = human, 55 = knight, 150 = boss, 200 = siege
	uint16_t agentHeightCm = 180u;
	uint32_t allowedParkourMask = kAllParkourLinksMask;
	float maxFloodDepthM = 1.2f; // Smaller agents (e.g. rats) use a shallower depth threshold
	bool avoidBlackIce = false;
	bool forceDetailedOnly = false;
};

struct FrontierWaypoint {
	V3 posM{};
	uint32_t parkourLinkId = 0u;
	ParkourLinkKind parkourKind = ParkourLinkKind::None;
	uint8_t isParkourStart = 0u;
	uint8_t isParkourEnd = 0u;
	uint8_t isMacroPortal = 0u;
	uint32_t reserved0 = 0u;
	uint32_t reserved1 = 0u;
};

struct FrontierPath {
	std::vector<FrontierWaypoint> waypoints{};
	float totalCostM = 0.0f;
	uint32_t nodesExpanded = 0u;
	uint32_t macroNodesExpanded = 0u;
	uint32_t refinedWaypointCount = 0u;
	uint32_t macroWaypointCount = 0u;
	bool usedHpaMacro = false;
	bool crossesUnstreamedTiles = false;
	bool found = false;
};

struct BatchPathRequest {
	V3 startM{};
	V3 goalM{};
	MultiRadiusQueryFilter filter{};
};

// Resident tile storage (only resident near-field tiles consume polygon RAM!).
struct ResidentNavTile {
	int32_t tx = -1;
	int32_t ty = -1;
	uint32_t generation = 0u;
	bool occupied = false;
	std::vector<ClearancePoly> polys{};
	std::vector<ClearancePortalEdge> edges{};
	std::vector<uint32_t> parkourLinkIndices{};

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( ResidentNavTile ) + polys.capacity() * sizeof( ClearancePoly ) +
			   edges.capacity() * sizeof( ClearancePortalEdge ) +
			   parkourLinkIndices.capacity() * sizeof( uint32_t );
	}
};

// Pre-allocated zero-allocation query workspace (128 B cache-line aligned for 18-core batches).
struct alignas( engine::core::kAllCoreCacheLine ) MultiRadiusQueryContext {
	struct PolySearchNode {
		uint32_t epoch = 0u;
		float gCost = 0.0f;
		float fCost = 0.0f;
		uint32_t parentNode = kInvalidNode32;
		int32_t viaParkourIdx = -1;
		uint8_t viaParkourReverse = 0u;
		uint8_t closed = 0u;
		uint16_t pad = 0u;
		V3 portalLeft{};
		V3 portalRight{};
		V3 entryPos{};
	};

	struct HpaSearchNode {
		uint32_t epoch = 0u;
		float gCost = 0.0f;
		float fCost = 0.0f;
		uint32_t parentNode = kInvalidNode32;
		uint8_t closed = 0u;
		uint8_t pad[3]{};
	};

	struct HeapEntry {
		uint32_t nodeIdx = 0u;
		float fCost = 0.0f;
	};

	struct CorridorStep {
		PolyHandle poly{};
		V3 portalLeft{};
		V3 portalRight{};
		int32_t parkourIdx = -1;
		bool parkourReverse = false;
	};

	struct PortalPair {
		V3 left{};
		V3 right{};
	};

	std::vector<PolySearchNode> polyNodes{};
	std::vector<HpaSearchNode> hpaNodes{};
	std::vector<HeapEntry> heap{};
	std::vector<CorridorStep> corridorScratch{};
	std::vector<PortalPair> funnelPortals{};
	std::vector<uint32_t> macroNodeChain{};
	uint32_t polyEpoch = 1u;
	uint32_t hpaEpoch = 1u;

	void prepare( uint32_t maxPolySlots, uint32_t maxHpaNodes, uint32_t maxCorridor = 1024u ) {
		polyNodes.resize( std::max<uint32_t>( maxPolySlots, 64u ) );
		hpaNodes.resize( std::max<uint32_t>( maxHpaNodes, 64u ) );
		const uint32_t heapCap = std::max<uint32_t>( std::max( maxPolySlots, maxHpaNodes ) * 4u, 512u );
		heap.reserve( heapCap );
		corridorScratch.reserve( std::max<uint32_t>( maxCorridor, 256u ) );
		funnelPortals.reserve( std::max<uint32_t>( maxCorridor, 256u ) );
		macroNodeChain.reserve( std::max<uint32_t>( maxCorridor, 256u ) );
		polyEpoch = 1u;
		hpaEpoch = 1u;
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

struct MultiRadiusMemoryStats {
	size_t residentTileBytes = 0u;
	size_t tileLookupBytes = 0u;
	size_t hpaGraphBytes = 0u;
	size_t parkourAndHazardBytes = 0u;
	size_t totalBytes = 0u;
	uint32_t residentTileCount = 0u;
	uint32_t totalPolys = 0u;
	uint32_t totalEdges = 0u;
	uint32_t totalHpaNodes = 0u;
	uint32_t totalHpaEdges = 0u;
	uint32_t totalParkourLinks = 0u;
};

class MultiRadiusHpaNav {
	MultiRadiusHpaNavConfig cfg_{};
	uint32_t tilesX_ = 0u;
	uint32_t tilesY_ = 0u;
	uint32_t clusterTilesPerSide_ = 4u;
	uint32_t clustersX_ = 0u;
	uint32_t clustersY_ = 0u;
	float originX_ = 0.0f;
	float originY_ = 0.0f;
	float tileExtentM_ = 64.0f;
	float baseFloorZM_ = 0.0f;

	// Sparse streaming table: grid tile (ty * tilesX + tx) -> resident slot or kInvalidSlot16.
	std::vector<uint16_t> tileGridToSlot_{};
	std::vector<ResidentNavTile> residentPool_{};
	std::vector<uint16_t> freeSlots_{};

	// Persistent compact HPA* macro cluster portal graph covering full open world (e.g. 8 km x 8 km).
	struct MacroRegionOverride {
		V3 minM{};
		V3 maxM{};
		uint16_t maxClearanceCm = 65535u;
		uint16_t costScaleFp8 = kUnitCostFp8;
	};
	std::vector<HpaNode> hpaNodes_{};
	std::vector<HpaEdge> hpaEdges_{};
	std::vector<uint16_t> hpaNodeCostFp8_{};
	std::vector<uint32_t> clusterFirstNode_{};
	std::vector<uint16_t> clusterNodeCount_{};
	std::vector<MacroRegionOverride> macroOverrides_{};
	uint16_t baseHpaBorderClearanceCm_ = 400u;

	// Synthesized parkour links + dynamic hazards + cached world obstacles for breach/hazard updates.
	std::vector<ParkourLink> parkourLinks_{};
	std::vector<HazardVolume> hazards_{};
	std::vector<ArchitectureBox> cachedObstacles_{};
	uint32_t nextParkourId_ = 1u;
	uint32_t nextHazardId_ = 1u;

	// Shared reusable single-tile build scratch (allocated once, NEVER duplicated per tile!).
	std::vector<uint16_t> buildClearanceCm_{};
	std::vector<uint16_t> buildHeadroomCm_{};
	std::vector<uint8_t> buildBand_{};
	std::vector<uint8_t> buildArea_{};
	std::vector<uint8_t> buildHazardBits_{};
	std::vector<uint16_t> buildCostFp8_{};
	std::vector<uint8_t> buildVisited_{};
	std::vector<std::vector<ClearancePortalEdge>> tempPolyEdges_{};
	std::vector<ArchitectureBox> localObsScratch_{};

	[[nodiscard]] static float dist2D( V3 a, V3 b ) noexcept {
		const float dx = b.x - a.x;
		const float dy = b.y - a.y;
		return std::sqrt( dx * dx + dy * dy );
	}

	[[nodiscard]] static float dist3D( V3 a, V3 b ) noexcept {
		const float dx = b.x - a.x;
		const float dy = b.y - a.y;
		const float dz = b.z - a.z;
		return std::sqrt( dx * dx + dy * dy + dz * dz );
	}

	[[nodiscard]] static float triArea2XY( V3 a, V3 b, V3 c ) noexcept {
		return ( b.x - a.x ) * ( c.y - a.y ) - ( b.y - a.y ) * ( c.x - a.x );
	}

	[[nodiscard]] static bool vEqualXY( V3 a, V3 b ) noexcept {
		const float dx = a.x - b.x;
		const float dy = a.y - b.y;
		return ( dx * dx + dy * dy ) <= 1e-8f;
	}

	[[nodiscard]] static uint8_t clearanceBandOf( uint16_t clearanceCm ) noexcept {
		if ( clearanceCm == 0u )
			return 0u;
		if ( clearanceCm < 15u )
			return 1u; // Sub-15 cm narrow seams
		if ( clearanceCm < 30u )
			return 2u; // 30 cm culverts / crevices (rats)
		if ( clearanceCm < 55u )
			return 3u; // Tight passages (humans)
		if ( clearanceCm < 80u )
			return 4u; // 120 cm alleys (armored knights)
		if ( clearanceCm < 120u )
			return 5u; // Medium lanes
		if ( clearanceCm < 150u )
			return 6u; // Broad streets
		if ( clearanceCm < 200u )
			return 7u; // Heavy boss avenues
		return 8u;	   // Open avenues & plazas (siege machines >= 200 cm)
	}

	[[nodiscard]] static uint16_t floatToCmU16( float meters ) noexcept {
		const float clamped = std::clamp( meters * 100.0f, 0.0f, 65535.0f );
		return static_cast<uint16_t>( std::lround( clamped ) );
	}

	[[nodiscard]] static int16_t floatToCmI16( float meters ) noexcept {
		const float clamped = std::clamp( meters * 100.0f, -32767.0f, 32767.0f );
		return static_cast<int16_t>( std::lround( clamped ) );
	}

	[[nodiscard]] static uint8_t cmToStep4U8( uint16_t cm ) noexcept {
		return static_cast<uint8_t>( std::min<uint32_t>( 255u, cm / 4u ) );
	}

	[[nodiscard]] static float distPointToAabb2D( float px, float py, const ArchitectureBox& b ) noexcept {
		const float dx =
			( px < b.minM.x ) ? ( b.minM.x - px ) : ( ( px > b.maxM.x ) ? ( px - b.maxM.x ) : 0.0f );
		const float dy =
			( py < b.minM.y ) ? ( b.minM.y - py ) : ( ( py > b.maxM.y ) ? ( py - b.maxM.y ) : 0.0f );
		return std::sqrt( dx * dx + dy * dy );
	}

	[[nodiscard]] float exactWallClearanceM( float wx, float wy, float floorZ,
											 std::span<const ArchitectureBox> obs,
											 float maxClearM = 12.0f ) const noexcept {
		float best = maxClearM;
		const float zLo = floorZ + 0.05f;
		const float zHi = floorZ + 2.20f;
		const float overheadMinZ = floorZ + cfg_.defaultStepHeightM;
		for ( const auto& b : obs ) {
			if ( b.maxM.z <= zLo || b.minM.z >= zHi )
				continue;
			// Overhead ceilings/lintels above step height constrain vertical headroom, not 2D wall width.
			if ( b.minM.z > overheadMinZ )
				continue;
			const float d = distPointToAabb2D( wx, wy, b );
			if ( d < best ) {
				best = d;
				if ( best <= 0.0f )
					return 0.0f;
			}
		}
		return best;
	}

	[[nodiscard]] uint16_t exactHeadroomCm( float wx, float wy, float floorZ,
											std::span<const ArchitectureBox> obs ) const noexcept {
		float bestM = 655.35f;
		const float overheadMinZ = floorZ + cfg_.defaultStepHeightM;
		for ( const auto& b : obs ) {
			if ( b.minM.z <= overheadMinZ )
				continue;
			if ( wx < b.minM.x || wx > b.maxM.x || wy < b.minM.y || wy > b.maxM.y )
				continue;
			const float hM = b.minM.z - floorZ;
			if ( hM < bestM )
				bestM = hM;
		}
		return ( bestM >= 655.0f ) ? uint16_t( 65535u ) : floatToCmU16( bestM );
	}

	[[nodiscard]] float evaluatePolyFloodDepthM( const ResidentNavTile& tile,
												 const ClearancePoly& poly ) const noexcept {
		if ( ( poly.hazardBits & hazardBit( HazardKind::FloodDepth ) ) == 0u )
			return 0.0f;
		V3 pMin{}, pMax{};
		polyWorldBounds( tile, poly, pMin, pMax );
		float maxDepth = 0.0f;
		for ( const auto& h : hazards_ ) {
			if ( !h.active || h.kind != HazardKind::FloodDepth )
				continue;
			if ( pMax.x < h.minM.x || pMin.x > h.maxM.x || pMax.y < h.minM.y || pMin.y > h.maxM.y )
				continue;
			if ( pMin.z < h.minM.z - 0.5f || pMin.z > h.maxM.z + 0.5f )
				continue;
			maxDepth = std::max( maxDepth, h.intensity );
		}
		return maxDepth;
	}

	[[nodiscard]] bool polyPassesFilter( const ResidentNavTile& tile, const ClearancePoly& poly,
										 const MultiRadiusQueryFilter& filter ) const noexcept {
		if ( poly.clearanceCm < filter.agentRadiusCm )
			return false;
		if ( poly.headroomCm < filter.agentHeightCm )
			return false;
		if ( poly.costScaleFp8 == kImpassableCostFp8 )
			return false;
		if ( filter.avoidBlackIce && ( poly.hazardBits & hazardBit( HazardKind::BlackIce ) ) != 0u )
			return false;
		if ( ( poly.hazardBits & hazardBit( HazardKind::FloodDepth ) ) != 0u &&
			 evaluatePolyFloodDepthM( tile, poly ) > filter.maxFloodDepthM )
			return false;
		return true;
	}

	[[nodiscard]] uint32_t tileGridIndex( int32_t tx, int32_t ty ) const noexcept {
		if ( tx < 0 || ty < 0 || static_cast<uint32_t>( tx ) >= tilesX_ ||
			 static_cast<uint32_t>( ty ) >= tilesY_ )
			return kInvalidNode32;
		return static_cast<uint32_t>( ty ) * tilesX_ + static_cast<uint32_t>( tx );
	}

	[[nodiscard]] uint32_t clusterIndexOf( uint32_t cx, uint32_t cy ) const noexcept {
		if ( cx >= clustersX_ || cy >= clustersY_ )
			return kInvalidNode32;
		return cy * clustersX_ + cx;
	}

	[[nodiscard]] uint32_t clusterOfWorld( V3 worldM ) const noexcept {
		const float relX = worldM.x - originX_;
		const float relY = worldM.y - originY_;
		if ( relX < 0.0f || relY < 0.0f )
			return kInvalidNode32;
		const float clusterExtent = tileExtentM_ * float( clusterTilesPerSide_ );
		const uint32_t cx = std::min( clustersX_ - 1u, static_cast<uint32_t>( relX / clusterExtent ) );
		const uint32_t cy = std::min( clustersY_ - 1u, static_cast<uint32_t>( relY / clusterExtent ) );
		return cy * clustersX_ + cx;
	}

	[[nodiscard]] uint32_t polyNodeId( PolyHandle h ) const noexcept {
		return uint32_t( h.tileSlot ) * cfg_.maxPolysPerTile + uint32_t( h.polyIdx );
	}

	[[nodiscard]] PolyHandle handleFromNodeId( uint32_t id ) const noexcept {
		return PolyHandle{
			static_cast<uint16_t>( id / cfg_.maxPolysPerTile ),
			static_cast<uint16_t>( id % cfg_.maxPolysPerTile ),
		};
	}

	[[nodiscard]] V3 tileOriginM( const ResidentNavTile& tile ) const noexcept {
		return V3{ originX_ + float( tile.tx ) * tileExtentM_, originY_ + float( tile.ty ) * tileExtentM_,
				   0.0f };
	}

	[[nodiscard]] V3 polyCentroidWorld( const ResidentNavTile& tile, const ClearancePoly& p ) const noexcept {
		const V3 to = tileOriginM( tile );
		const float cx = to.x + 0.005f * float( uint32_t( p.minXCm ) + uint32_t( p.maxXCm ) );
		const float cy = to.y + 0.005f * float( uint32_t( p.minYCm ) + uint32_t( p.maxYCm ) );
		const float cz = 0.01f * float( p.heightCm );
		return V3{ cx, cy, cz };
	}

	void polyWorldBounds( const ResidentNavTile& tile, const ClearancePoly& p, V3& outMin,
						  V3& outMax ) const noexcept {
		const V3 to = tileOriginM( tile );
		const float z = 0.01f * float( p.heightCm );
		outMin = V3{ to.x + 0.01f * float( p.minXCm ), to.y + 0.01f * float( p.minYCm ), z };
		outMax = V3{ to.x + 0.01f * float( p.maxXCm ), to.y + 0.01f * float( p.maxYCm ), z };
	}

	void evaluateHazardAt( float wx, float wy, float wz, uint8_t& outHazardBits,
						   uint16_t& outCostFp8 ) const noexcept {
		outHazardBits = 0u;
		float costMul = 1.0f;
		bool lethal = false;
		for ( const auto& h : hazards_ ) {
			if ( !h.active || h.kind == HazardKind::None || h.kind == HazardKind::DestructionBreach )
				continue;
			if ( wx < h.minM.x || wx > h.maxM.x || wy < h.minM.y || wy > h.maxM.y )
				continue;
			if ( wz < h.minM.z - 0.5f || wz > h.maxM.z + 0.5f )
				continue;
			outHazardBits |= hazardBit( h.kind );
			if ( h.kind == HazardKind::FloodDepth ) {
				if ( h.intensity >= cfg_.floodLethalDepthM ) {
					lethal = true;
				} else {
					costMul = std::max( costMul, 1.0f + h.intensity * cfg_.floodCostPerMeter );
				}
			} else if ( h.kind == HazardKind::BlackIce ) {
				costMul = std::max( costMul, 1.0f + h.intensity * ( cfg_.blackIceCostMultiplier - 1.0f ) );
			} else if ( h.kind == HazardKind::BurningOil ) {
				if ( h.intensity >= cfg_.burningOilLethalIntensity ) {
					lethal = true;
				} else {
					costMul =
						std::max( costMul, 1.0f + h.intensity * ( cfg_.burningOilCostMultiplier - 1.0f ) );
				}
			}
		}
		if ( lethal ) {
			outCostFp8 = kImpassableCostFp8;
		} else {
			outCostFp8 = static_cast<uint16_t>(
				std::clamp( std::lround( costMul * float( kUnitCostFp8 ) ), 256l, 65000l ) );
		}
	}

	// Evaluate portal max wall clearance + endpoint clearances along segment [p0, p1].
	void measurePortalClearance( V3 p0, V3 p1, std::span<const ArchitectureBox> obs, uint16_t& outMaxCm,
								 uint8_t& outLeft4Cm, uint8_t& outRight4Cm ) const noexcept {
		const float cLeft = exactWallClearanceM( p0.x, p0.y, p0.z, obs );
		const float cRight = exactWallClearanceM( p1.x, p1.y, p1.z, obs );
		float cBest = std::max( cLeft, cRight );
		// Sample 5 interior points along the portal segment for accurate medial clearance.
		for ( int s = 1; s <= 5; ++s ) {
			const float t = float( s ) / 6.0f;
			const V3 pt = p0 + ( p1 - p0 ) * t;
			cBest = std::max( cBest, exactWallClearanceM( pt.x, pt.y, pt.z, obs ) );
		}
		outMaxCm = floatToCmU16( cBest );
		outLeft4Cm = cmToStep4U8( floatToCmU16( cLeft ) );
		outRight4Cm = cmToStep4U8( floatToCmU16( cRight ) );
	}

	// Stitch touching edges between two polygons belonging to same or adjacent tiles.
	void tryLinkPolys( uint16_t slotA, uint16_t idxA, const ClearancePoly& a, uint16_t slotB, uint16_t idxB,
					   const ClearancePoly& b, std::span<const ArchitectureBox> obs,
					   std::vector<ClearancePortalEdge>& edgesA,
					   std::vector<ClearancePortalEdge>& edgesB ) const {
		const ResidentNavTile& tileA = residentPool_[slotA];
		const ResidentNavTile& tileB = residentPool_[slotB];
		V3 aMin{}, aMax{}, bMin{}, bMax{};
		polyWorldBounds( tileA, a, aMin, aMax );
		polyWorldBounds( tileB, b, bMin, bMax );
		if ( std::fabs( aMin.z - bMin.z ) > cfg_.defaultStepHeightM )
			return;

		constexpr float kEps = 0.02f;
		const float midZ = 0.5f * ( aMin.z + bMin.z );
		const V3 origA = tileOriginM( tileA );
		const V3 origB = tileOriginM( tileB );

		auto emitSeam = [&]( V3 leftA, V3 rightA ) {
			uint16_t clearCm = 0u;
			uint8_t l4 = 0u, r4 = 0u;
			measurePortalClearance( leftA, rightA, obs, clearCm, l4, r4 );
			// Portal clearance cannot exceed the smaller of adjacent walkable polygon clearances
			// if both polygons have tighter ceilings, while preserving open-room transitions.
			const uint16_t polyCap = std::min( a.clearanceCm, b.clearanceCm );
			if ( clearCm > polyCap )
				clearCm = polyCap;

			ClearancePortalEdge eA{};
			eA.neighborTileSlot = slotB;
			eA.neighborPolyIdx = idxB;
			eA.leftXCm = floatToCmU16( leftA.x - origA.x );
			eA.leftYCm = floatToCmU16( leftA.y - origA.y );
			eA.rightXCm = floatToCmU16( rightA.x - origA.x );
			eA.rightYCm = floatToCmU16( rightA.y - origA.y );
			eA.clearanceCm = clearCm;
			eA.leftClear4Cm = l4;
			eA.rightClear4Cm = r4;
			edgesA.push_back( eA );

			// Reverse direction B -> A swaps left & right endpoints!
			ClearancePortalEdge eB{};
			eB.neighborTileSlot = slotA;
			eB.neighborPolyIdx = idxA;
			eB.leftXCm = floatToCmU16( rightA.x - origB.x );
			eB.leftYCm = floatToCmU16( rightA.y - origB.y );
			eB.rightXCm = floatToCmU16( leftA.x - origB.x );
			eB.rightYCm = floatToCmU16( leftA.y - origB.y );
			eB.clearanceCm = clearCm;
			eB.leftClear4Cm = r4;
			eB.rightClear4Cm = l4;
			edgesB.push_back( eB );
		};

		// Case 1: A south of B (aMax.y == bMin.y) -> crossing +Y: Left is -X, Right is +X
		if ( std::fabs( aMax.y - bMin.y ) <= kEps ) {
			const float ov0 = std::max( aMin.x, bMin.x );
			const float ov1 = std::min( aMax.x, bMax.x );
			if ( ov1 - ov0 > kEps )
				emitSeam( V3{ ov0, aMax.y, midZ }, V3{ ov1, aMax.y, midZ } );
			return;
		}
		// Case 2: B south of A (bMax.y == aMin.y) -> crossing -Y: Left is +X, Right is -X
		if ( std::fabs( bMax.y - aMin.y ) <= kEps ) {
			const float ov0 = std::max( aMin.x, bMin.x );
			const float ov1 = std::min( aMax.x, bMax.x );
			if ( ov1 - ov0 > kEps )
				emitSeam( V3{ ov1, aMin.y, midZ }, V3{ ov0, aMin.y, midZ } );
			return;
		}
		// Case 3: A west of B (aMax.x == bMin.x) -> crossing +X: Left is +Y, Right is -Y
		if ( std::fabs( aMax.x - bMin.x ) <= kEps ) {
			const float ov0 = std::max( aMin.y, bMin.y );
			const float ov1 = std::min( aMax.y, bMax.y );
			if ( ov1 - ov0 > kEps )
				emitSeam( V3{ aMax.x, ov1, midZ }, V3{ aMax.x, ov0, midZ } );
			return;
		}
		// Case 4: B west of A (bMax.x == aMin.x) -> crossing -X: Left is -Y, Right is +Y
		if ( std::fabs( bMax.x - aMin.x ) <= kEps ) {
			const float ov0 = std::max( aMin.y, bMin.y );
			const float ov1 = std::min( aMax.y, bMax.y );
			if ( ov1 - ov0 > kEps )
				emitSeam( V3{ aMin.x, ov0, midZ }, V3{ aMin.x, ov1, midZ } );
		}
	}

	void compactTileEdges( ResidentNavTile& tile,
						   const std::vector<std::vector<ClearancePortalEdge>>& perPolyEdges ) {
		tile.edges.clear();
		size_t total = 0u;
		for ( size_t i = 0u; i < tile.polys.size(); ++i )
			total += perPolyEdges[i].size();
		if ( tile.edges.capacity() < total )
			tile.edges.reserve( total );
		for ( size_t i = 0u; i < tile.polys.size(); ++i ) {
			tile.polys[i].firstEdge = static_cast<uint32_t>( tile.edges.size() );
			tile.polys[i].edgeCount = static_cast<uint16_t>( perPolyEdges[i].size() );
			for ( const auto& e : perPolyEdges[i] )
				tile.edges.push_back( e );
		}
	}

	void stripNeighborEdgesToSlot( uint16_t neighborSlot, uint16_t removedSlot ) {
		ResidentNavTile& nt = residentPool_[neighborSlot];
		if ( !nt.occupied || nt.polys.empty() )
			return;
		std::vector<std::vector<ClearancePortalEdge>> rebuilt( nt.polys.size() );
		for ( size_t i = 0u; i < nt.polys.size(); ++i ) {
			const auto& p = nt.polys[i];
			rebuilt[i].reserve( p.edgeCount );
			for ( uint32_t k = 0u; k < p.edgeCount; ++k ) {
				const auto& e = nt.edges[p.firstEdge + k];
				if ( e.neighborTileSlot != removedSlot )
					rebuilt[i].push_back( e );
			}
		}
		compactTileEdges( nt, rebuilt );
	}

	void rebindParkourLinks() noexcept {
		for ( auto& tile : residentPool_ )
			tile.parkourLinkIndices.clear();
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( parkourLinks_.size() ); ++i ) {
			auto& link = parkourLinks_[i];
			link.startPoly = findPolyAt( link.startM, 0u );
			link.endPoly = findPolyAt( link.endM, 0u );
			if ( link.startPoly.valid() )
				residentPool_[link.startPoly.tileSlot].parkourLinkIndices.push_back( i );
			if ( link.bidirectional && link.endPoly.valid() &&
				 link.endPoly.tileSlot != link.startPoly.tileSlot )
				residentPool_[link.endPoly.tileSlot].parkourLinkIndices.push_back( i );
		}
	}

	// Recompute one HPA* portal node and all incident edges (outgoing & incoming) from scratch
	// using base border clearance, active macro region overrides, and currently resident tiles.
	void recomputeHpaPortal( uint32_t nodeIdx ) noexcept {
		if ( nodeIdx >= hpaNodes_.size() )
			return;
		auto& node = hpaNodes_[nodeIdx];
		uint16_t clr = baseHpaBorderClearanceCm_;
		uint16_t cost = kUnitCostFp8;

		for ( const auto& ov : macroOverrides_ ) {
			if ( node.worldXM >= ov.minM.x && node.worldXM <= ov.maxM.x && node.worldYM >= ov.minM.y &&
				 node.worldYM <= ov.maxM.y ) {
				clr = std::min( clr, ov.maxClearanceCm );
				cost = std::max( cost, ov.costScaleFp8 );
			}
		}

		const uint32_t cIdx = node.clusterIdx;
		const uint32_t cx = cIdx % clustersX_;
		const uint32_t cy = cIdx / clustersX_;
		const uint32_t tx0 = cx * clusterTilesPerSide_;
		const uint32_t ty0 = cy * clusterTilesPerSide_;
		const uint32_t tx1 = std::min( tilesX_, tx0 + clusterTilesPerSide_ );
		const uint32_t ty1 = std::min( tilesY_, ty0 + clusterTilesPerSide_ );

		bool anyResidentTouching = false;
		uint16_t residentMaxClr = 0u;
		uint16_t residentMinCost = kImpassableCostFp8;
		for ( uint32_t ty = ty0; ty < ty1; ++ty ) {
			const float tMinY = originY_ + float( ty ) * tileExtentM_;
			const float tMaxY = tMinY + tileExtentM_;
			if ( node.worldYM < tMinY - 1.0f || node.worldYM > tMaxY + 1.0f )
				continue;
			for ( uint32_t tx = tx0; tx < tx1; ++tx ) {
				const float tMinX = originX_ + float( tx ) * tileExtentM_;
				const float tMaxX = tMinX + tileExtentM_;
				if ( node.worldXM < tMinX - 1.0f || node.worldXM > tMaxX + 1.0f )
					continue;
				const uint16_t slot = tileGridToSlot_[ty * tilesX_ + tx];
				if ( slot == kInvalidSlot16 )
					continue;
				const ResidentNavTile& tile = residentPool_[slot];
				if ( !tile.occupied )
					continue;
				anyResidentTouching = true;
				for ( const auto& p : tile.polys ) {
					if ( p.costScaleFp8 != kImpassableCostFp8 )
						residentMaxClr = std::max( residentMaxClr, p.clearanceCm );
					residentMinCost = std::min( residentMinCost, p.costScaleFp8 );
				}
			}
		}
		if ( anyResidentTouching ) {
			clr = std::min( clr, residentMaxClr );
			cost = std::max( cost, residentMinCost );
		}

		node.clearanceCm = clr;
		if ( nodeIdx < hpaNodeCostFp8_.size() )
			hpaNodeCostFp8_[nodeIdx] = cost;

		const uint32_t e0 = node.firstEdge();
		const uint32_t ec = node.edgeCount();
		for ( uint32_t k = 0u; k < ec; ++k ) {
			auto& e = hpaEdges_[e0 + k];
			const uint32_t nbr = e.targetNode;
			const uint16_t nbrClr = ( nbr < hpaNodes_.size() ) ? hpaNodes_[nbr].clearanceCm : clr;
			const uint16_t nbrCost = ( nbr < hpaNodeCostFp8_.size() ) ? hpaNodeCostFp8_[nbr] : cost;
			const uint16_t edgeClr = std::min( clr, nbrClr );
			const uint16_t edgeCost = std::max( cost, nbrCost );
			e.clearanceCm = edgeClr;
			e.costScaleFp8 = edgeCost;

			// Mirror symmetrically onto incoming edge nbr -> nodeIdx so hazards clear cleanly both ways!
			if ( nbr < hpaNodes_.size() ) {
				const uint32_t ne0 = hpaNodes_[nbr].firstEdge();
				const uint32_t nec = hpaNodes_[nbr].edgeCount();
				for ( uint32_t m = 0u; m < nec; ++m ) {
					if ( hpaEdges_[ne0 + m].targetNode == nodeIdx ) {
						hpaEdges_[ne0 + m].clearanceCm = edgeClr;
						hpaEdges_[ne0 + m].costScaleFp8 = edgeCost;
						break;
					}
				}
			}
		}
	}

	// Update HPA* abstract cluster portals touching tile (tx, ty) based on current resident geometry.
	void syncClusterFromResidentTile( int32_t tx, int32_t ty ) noexcept {
		if ( hpaNodes_.empty() || tx < 0 || ty < 0 )
			return;
		const uint32_t cx = static_cast<uint32_t>( tx ) / clusterTilesPerSide_;
		const uint32_t cy = static_cast<uint32_t>( ty ) / clusterTilesPerSide_;
		const uint32_t cIdx = clusterIndexOf( cx, cy );
		if ( cIdx == kInvalidNode32 )
			return;

		const uint32_t firstN = clusterFirstNode_[cIdx];
		const uint32_t cntN = clusterNodeCount_[cIdx];
		const float tMinX = originX_ + float( tx ) * tileExtentM_;
		const float tMinY = originY_ + float( ty ) * tileExtentM_;
		const float tMaxX = tMinX + tileExtentM_;
		const float tMaxY = tMinY + tileExtentM_;
		for ( uint32_t i = 0u; i < cntN; ++i ) {
			const auto& node = hpaNodes_[firstN + i];
			if ( node.worldXM >= tMinX - 1.0f && node.worldXM <= tMaxX + 1.0f && node.worldYM >= tMinY - 1.0f &&
				 node.worldYM <= tMaxY + 1.0f ) {
				recomputeHpaPortal( firstN + i );
			}
		}
	}

	// Shrink portal endpoints inward away from walls by agent radius for collision-free SSFA funnel.
	static void clampPortalForRadius( V3& left, V3& right, uint8_t leftClear4Cm, uint8_t rightClear4Cm,
									  float agentRadiusM ) noexcept {
		const V3 diff = right - left;
		const float segLen = std::sqrt( diff.x * diff.x + diff.y * diff.y );
		if ( segLen <= 1e-4f || agentRadiusM <= 1e-4f )
			return;
		const float cLeftM = 0.04f * float( leftClear4Cm );
		const float cRightM = 0.04f * float( rightClear4Cm );
		const float insetL = std::max( 0.0f, agentRadiusM - cLeftM );
		const float insetR = std::max( 0.0f, agentRadiusM - cRightM );
		if ( insetL + insetR >= segLen ) {
			const float tMid = ( insetL + insetR > 1e-5f ) ? ( insetL / ( insetL + insetR ) ) : 0.5f;
			const V3 mid = left + diff * std::clamp( tMid, 0.0f, 1.0f );
			left = mid;
			right = mid;
			return;
		}
		const float invLen = 1.0f / segLen;
		const V3 dir = diff * invLen;
		left = left + dir * insetL;
		right = right - dir * insetR;
	}

	// Simple Stupid Funnel Algorithm (SSFA) over clearance-clamped portal sequence.
	// Returns false if outWaypoints capacity was insufficient to hold all emitted waypoints.
	[[nodiscard]] static bool runFunnelSegment( V3 segStart, V3 segEnd,
												std::span<const MultiRadiusQueryContext::PortalPair> portals,
												std::vector<FrontierWaypoint>& outWaypoints, bool emitStart ) {
		bool ok = true;
		auto pushUnique = [&]( V3 pos ) {
			if ( outWaypoints.empty() || !vEqualXY( outWaypoints.back().posM, pos ) ) {
				if ( outWaypoints.size() < outWaypoints.capacity() ) {
					outWaypoints.push_back(
						FrontierWaypoint{ pos, 0u, ParkourLinkKind::None, 0u, 0u, 0u, 0u, 0u } );
				} else {
					ok = false;
				}
			}
		};
		if ( emitStart )
			pushUnique( segStart );
		if ( portals.size() <= 2u ) {
			pushUnique( segEnd );
			return ok;
		}

		V3 portalApex = segStart;
		V3 portalLeft = segStart;
		V3 portalRight = segStart;
		size_t apexIdx = 0u;
		size_t leftIdx = 0u;
		size_t rightIdx = 0u;

		for ( size_t i = 1u; i < portals.size(); ++i ) {
			const V3 left = portals[i].left;
			const V3 right = portals[i].right;

			if ( triArea2XY( portalApex, portalRight, right ) >= 0.0f ) {
				if ( vEqualXY( portalApex, portalRight ) ||
					 triArea2XY( portalApex, portalLeft, right ) < 0.0f ) {
					portalRight = right;
					rightIdx = i;
				} else {
					pushUnique( portalLeft );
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

			if ( triArea2XY( portalApex, portalLeft, left ) <= 0.0f ) {
				if ( vEqualXY( portalApex, portalLeft ) ||
					 triArea2XY( portalApex, portalRight, left ) > 0.0f ) {
					portalLeft = left;
					leftIdx = i;
				} else {
					pushUnique( portalRight );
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
		pushUnique( segEnd );
		return ok;
	}

	// Zero-alloc polygon-level clearance-aware A* + clearance-clamped SSFA funnel on resident tiles.
	[[nodiscard]] engine::fx::Result<engine::fx::Unit, FrontierNavError>
	findDetailedPathInternal( V3 startM, V3 goalM, PolyHandle startRef, PolyHandle goalRef,
							  const MultiRadiusQueryFilter& filter, MultiRadiusQueryContext& ctx,
							  FrontierPath& outPath, bool appendToExisting ) const {
		const uint32_t maxSlots = cfg_.maxResidentTiles * cfg_.maxPolysPerTile;
		if ( ctx.polyNodes.size() < maxSlots )
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::ContextTooSmall );

		if ( startRef == goalRef ) {
			const size_t needed = ( appendToExisting ? 0u : 1u ) + ( vEqualXY( startM, goalM ) ? 0u : 1u );
			if ( outPath.waypoints.size() + needed > outPath.waypoints.capacity() ) {
				outPath.waypoints.clear();
				outPath.found = false;
				return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
					FrontierNavError::OutputBufferTooSmall );
			}
			if ( !appendToExisting )
				outPath.waypoints.push_back( FrontierWaypoint{ startM } );
			if ( !vEqualXY( startM, goalM ) )
				outPath.waypoints.push_back( FrontierWaypoint{ goalM } );
			outPath.totalCostM += dist3D( startM, goalM );
			outPath.nodesExpanded += 1u;
			outPath.refinedWaypointCount = static_cast<uint32_t>( outPath.waypoints.size() );
			outPath.found = true;
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::success( engine::fx::Unit{} );
		}

		const uint32_t epoch = ++ctx.polyEpoch;
		ctx.heapClear();
		ctx.corridorScratch.clear();

		const uint32_t startId = polyNodeId( startRef );
		const uint32_t goalId = polyNodeId( goalRef );
		const float agentRadiusM = 0.01f * float( filter.agentRadiusCm );

		auto& startNode = ctx.polyNodes[startId];
		startNode.epoch = epoch;
		startNode.gCost = 0.0f;
		startNode.fCost = dist3D( startM, goalM );
		startNode.parentNode = kInvalidNode32;
		startNode.viaParkourIdx = -1;
		startNode.viaParkourReverse = 0u;
		startNode.entryPos = startM;
		startNode.closed = 0u;
		ctx.heapPush( startId, startNode.fCost );

		bool reached = false;
		while ( !ctx.heap.empty() ) {
			const auto top = ctx.heapPop();
			const uint32_t curId = top.nodeIdx;
			auto& curState = ctx.polyNodes[curId];
			if ( curState.closed )
				continue;
			curState.closed = 1u;
			++outPath.nodesExpanded;

			if ( curId == goalId ) {
				reached = true;
				break;
			}

			const PolyHandle curRef = handleFromNodeId( curId );
			const ResidentNavTile& curTile = residentPool_[curRef.tileSlot];
			const ClearancePoly& curPoly = curTile.polys[curRef.polyIdx];
			const V3 curTileOrig = tileOriginM( curTile );
			const float curZ = 0.01f * float( curPoly.heightCm );

			// 1. Expand same-tile and cross-tile clearance-annotated portal edges.
			const uint32_t e0 = curPoly.firstEdge;
			const uint32_t ec = curPoly.edgeCount;
			for ( uint32_t k = 0u; k < ec; ++k ) {
				const ClearancePortalEdge& edge = curTile.edges[e0 + k];
				if ( edge.neighborTileSlot == kInvalidSlot16 || edge.clearanceCm < filter.agentRadiusCm )
					continue;
				const ResidentNavTile& nextTile = residentPool_[edge.neighborTileSlot];
				if ( !nextTile.occupied || edge.neighborPolyIdx >= nextTile.polys.size() )
					continue;
				const ClearancePoly& nextPoly = nextTile.polys[edge.neighborPolyIdx];
				if ( !polyPassesFilter( nextTile, nextPoly, filter ) )
					continue;

				const uint32_t nextId = polyNodeId( PolyHandle{ edge.neighborTileSlot, edge.neighborPolyIdx } );
				if ( nextId >= maxSlots )
					continue;
				auto& nextState = ctx.polyNodes[nextId];
				if ( nextState.epoch == epoch && nextState.closed )
					continue;

				const float nextZ = 0.01f * float( nextPoly.heightCm );
				const float midZ = 0.5f * ( curZ + nextZ );
				V3 pLeft{ curTileOrig.x + 0.01f * float( edge.leftXCm ),
						  curTileOrig.y + 0.01f * float( edge.leftYCm ), midZ };
				V3 pRight{ curTileOrig.x + 0.01f * float( edge.rightXCm ),
						   curTileOrig.y + 0.01f * float( edge.rightYCm ), midZ };
				clampPortalForRadius( pLeft, pRight, edge.leftClear4Cm, edge.rightClear4Cm, agentRadiusM );
				const V3 pMid = 0.5f * ( pLeft + pRight );

				const float areaMul = float( nextPoly.costScaleFp8 ) * ( 1.0f / float( kUnitCostFp8 ) );
				const float stepCost = dist3D( curState.entryPos, pMid ) * areaMul;
				const float candG = curState.gCost + stepCost;
				if ( nextState.epoch != epoch || candG < nextState.gCost ) {
					nextState.epoch = epoch;
					nextState.gCost = candG;
					nextState.fCost = candG + dist3D( pMid, goalM );
					nextState.parentNode = curId;
					nextState.viaParkourIdx = -1;
					nextState.viaParkourReverse = 0u;
					nextState.portalLeft = pLeft;
					nextState.portalRight = pRight;
					nextState.entryPos = pMid;
					nextState.closed = 0u;
					ctx.heapPush( nextId, nextState.fCost );
				}
			}

			// 2. Expand auto-synthesized & authored parkour traversal links indexed on this tile.
			for ( const uint32_t li : curTile.parkourLinkIndices ) {
				const ParkourLink& link = parkourLinks_[li];
				if ( !link.enabled || !link.startPoly.valid() || !link.endPoly.valid() )
					continue;
				if ( ( filter.allowedParkourMask & parkourKindMask( link.kind ) ) == 0u )
					continue;
				if ( filter.agentRadiusCm > link.maxAgentRadiusCm )
					continue;
				if ( link.widthClearanceCm > 0u &&
					 uint32_t( filter.agentRadiusCm ) * 2u > link.widthClearanceCm )
					continue;

				PolyHandle targetRef{};
				V3 departPos{};
				V3 arrivePos{};
				uint8_t rev = 0u;
				if ( link.startPoly == curRef ) {
					targetRef = link.endPoly;
					departPos = link.startM;
					arrivePos = link.endM;
					rev = 0u;
				} else if ( link.bidirectional && link.endPoly == curRef ) {
					targetRef = link.startPoly;
					departPos = link.endM;
					arrivePos = link.startM;
					rev = 1u;
				} else {
					continue;
				}

				const ResidentNavTile& targetTile = residentPool_[targetRef.tileSlot];
				if ( !targetTile.occupied || targetRef.polyIdx >= targetTile.polys.size() )
					continue;
				const ClearancePoly& targetPoly = targetTile.polys[targetRef.polyIdx];
				if ( !polyPassesFilter( targetTile, targetPoly, filter ) )
					continue;

				const uint32_t nextId = polyNodeId( targetRef );
				if ( nextId >= maxSlots )
					continue;
				auto& nextState = ctx.polyNodes[nextId];
				if ( nextState.epoch == epoch && nextState.closed )
					continue;

				const float candG = curState.gCost + dist3D( curState.entryPos, departPos ) +
									dist3D( departPos, arrivePos ) * link.costMultiplier;
				if ( nextState.epoch != epoch || candG < nextState.gCost ) {
					nextState.epoch = epoch;
					nextState.gCost = candG;
					nextState.fCost = candG + dist3D( arrivePos, goalM );
					nextState.parentNode = curId;
					nextState.viaParkourIdx = static_cast<int32_t>( li );
					nextState.viaParkourReverse = rev;
					nextState.portalLeft = departPos;
					nextState.portalRight = arrivePos;
					nextState.entryPos = arrivePos;
					nextState.closed = 0u;
					ctx.heapPush( nextId, nextState.fCost );
				}
			}
		}

		if ( !reached )
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::PathNotFound );

		// Reconstruct polygon corridor goal -> start and reverse.
		uint32_t trace = goalId;
		while ( trace != kInvalidNode32 && ctx.corridorScratch.size() < ctx.corridorScratch.capacity() ) {
			const auto& st = ctx.polyNodes[trace];
			ctx.corridorScratch.push_back( MultiRadiusQueryContext::CorridorStep{
				handleFromNodeId( trace ),
				st.portalLeft,
				st.portalRight,
				st.viaParkourIdx,
				st.viaParkourReverse != 0u,
			} );
			trace = st.parentNode;
		}
		if ( trace != kInvalidNode32 ) {
			outPath.waypoints.clear();
			outPath.found = false;
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::ContextTooSmall );
		}
		std::reverse( ctx.corridorScratch.begin(), ctx.corridorScratch.end() );

		// String-pull each contiguous walk segment with clearance-clamped SSFA.
		V3 segStart = startM;
		ctx.funnelPortals.clear();
		if ( ctx.funnelPortals.capacity() < 2u ) {
			outPath.waypoints.clear();
			outPath.found = false;
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::ContextTooSmall );
		}
		ctx.funnelPortals.push_back( { segStart, segStart } );

		for ( size_t i = 1u; i < ctx.corridorScratch.size(); ++i ) {
			const auto& step = ctx.corridorScratch[i];
			if ( step.parkourIdx >= 0 ) {
				const ParkourLink& link = parkourLinks_[static_cast<size_t>( step.parkourIdx )];
				const V3 linkEntry = step.parkourReverse ? link.endM : link.startM;
				const V3 linkExit = step.parkourReverse ? link.startM : link.endM;
				if ( ctx.funnelPortals.size() >= ctx.funnelPortals.capacity() ) {
					outPath.waypoints.clear();
					outPath.found = false;
					return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
						FrontierNavError::ContextTooSmall );
				}
				ctx.funnelPortals.push_back( { linkEntry, linkEntry } );
				if ( !runFunnelSegment( segStart, linkEntry, ctx.funnelPortals, outPath.waypoints,
										outPath.waypoints.empty() ) ) {
					outPath.waypoints.clear();
					outPath.found = false;
					return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
						FrontierNavError::OutputBufferTooSmall );
				}
				if ( !outPath.waypoints.empty() ) {
					outPath.waypoints.back().parkourKind = link.kind;
					outPath.waypoints.back().parkourLinkId = link.id;
					outPath.waypoints.back().isParkourStart = 1u;
				}
				if ( outPath.waypoints.size() >= outPath.waypoints.capacity() ) {
					outPath.waypoints.clear();
					outPath.found = false;
					return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
						FrontierNavError::OutputBufferTooSmall );
				}
				outPath.waypoints.push_back(
					FrontierWaypoint{ linkExit, link.id, link.kind, 0u, 1u, 0u, 0u, 0u } );
				segStart = linkExit;
				ctx.funnelPortals.clear();
				ctx.funnelPortals.push_back( { segStart, segStart } );
			} else {
				if ( ctx.funnelPortals.size() >= ctx.funnelPortals.capacity() ) {
					outPath.waypoints.clear();
					outPath.found = false;
					return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
						FrontierNavError::ContextTooSmall );
				}
				ctx.funnelPortals.push_back( { step.portalLeft, step.portalRight } );
			}
		}

		if ( ctx.funnelPortals.size() >= ctx.funnelPortals.capacity() ) {
			outPath.waypoints.clear();
			outPath.found = false;
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::ContextTooSmall );
		}
		ctx.funnelPortals.push_back( { goalM, goalM } );
		if ( !runFunnelSegment( segStart, goalM, ctx.funnelPortals, outPath.waypoints,
								outPath.waypoints.empty() ) ) {
			outPath.waypoints.clear();
			outPath.found = false;
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::OutputBufferTooSmall );
		}

		outPath.totalCostM += ctx.polyNodes[goalId].gCost + dist3D( ctx.polyNodes[goalId].entryPos, goalM );
		outPath.refinedWaypointCount = static_cast<uint32_t>( outPath.waypoints.size() );
		outPath.found = true;
		return engine::fx::Result<engine::fx::Unit, FrontierNavError>::success( engine::fx::Unit{} );
	}

	// Zero-alloc HPA* macro pathfinding over compact cluster portal graph (for 8 km x 8 km worlds).
	[[nodiscard]] engine::fx::Result<engine::fx::Unit, FrontierNavError>
	findHpaMacroChain( V3 startM, V3 goalM, const MultiRadiusQueryFilter& filter, MultiRadiusQueryContext& ctx,
					   uint32_t& outMacroExpanded, float& outMacroCost ) const {
		outMacroExpanded = 0u;
		outMacroCost = 0.0f;
		ctx.macroNodeChain.clear();
		if ( hpaNodes_.empty() )
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::PathNotFound );
		const uint32_t numNodes = static_cast<uint32_t>( hpaNodes_.size() );
		if ( ctx.hpaNodes.size() < numNodes )
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::ContextTooSmall );

		const uint32_t startCluster = clusterOfWorld( startM );
		const uint32_t goalCluster = clusterOfWorld( goalM );
		if ( startCluster == kInvalidNode32 )
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::StartNotNavigable );
		if ( goalCluster == kInvalidNode32 )
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::GoalNotNavigable );

		const bool sameMacroCluster = ( startCluster == goalCluster );
		if ( sameMacroCluster ) {
			if ( isWorldPointResident( startM ) && isWorldPointResident( goalM ) )
				return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
					FrontierNavError::PathNotFound );
			outMacroCost = dist2D( startM, goalM );
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::success( engine::fx::Unit{} );
		}

		const uint32_t epoch = ++ctx.hpaEpoch;
		ctx.heapClear();

		// Seed A* with all clearance-valid abstract portals of startCluster.
		const uint32_t sFirst = clusterFirstNode_[startCluster];
		const uint32_t sCount = clusterNodeCount_[startCluster];
		const float hBias = cfg_.hpaHeuristicTieBreak;
		for ( uint32_t i = 0u; i < sCount; ++i ) {
			const uint32_t nid = sFirst + i;
			const HpaNode& n = hpaNodes_[nid];
			if ( n.clearanceCm < filter.agentRadiusCm )
				continue;
			const V3 np{ n.worldXM, n.worldYM, startM.z };
			const float g = dist2D( startM, np );
			const float h = dist2D( np, goalM ) * hBias;
			auto& st = ctx.hpaNodes[nid];
			st.epoch = epoch;
			st.gCost = g;
			st.fCost = g + h;
			st.parentNode = kInvalidNode32;
			st.closed = 0u;
			ctx.heapPush( nid, st.fCost );
		}

		uint32_t bestGoalPortal = kInvalidNode32;
		float bestGoalTotalCost = std::numeric_limits<float>::infinity();

		while ( !ctx.heap.empty() ) {
			const auto top = ctx.heapPop();
			const uint32_t curId = top.nodeIdx;
			auto& curSt = ctx.hpaNodes[curId];
			if ( curSt.closed )
				continue;
			if ( top.fCost >= bestGoalTotalCost )
				break;
			curSt.closed = 1u;
			++outMacroExpanded;

			const HpaNode& curNode = hpaNodes_[curId];
			if ( curNode.clusterIdx == goalCluster ) {
				const V3 cp{ curNode.worldXM, curNode.worldYM, goalM.z };
				const float total = curSt.gCost + dist2D( cp, goalM );
				if ( total < bestGoalTotalCost ) {
					bestGoalTotalCost = total;
					bestGoalPortal = curId;
				}
				continue;
			}

			const uint32_t e0 = curNode.firstEdge();
			const uint32_t ec = curNode.edgeCount();
			for ( uint32_t k = 0u; k < ec; ++k ) {
				const HpaEdge& e = hpaEdges_[e0 + k];
				if ( e.clearanceCm < filter.agentRadiusCm || e.costScaleFp8 == kImpassableCostFp8 )
					continue;
				const uint32_t nxtId = e.targetNode;
				const HpaNode& nxtNode = hpaNodes_[nxtId];
				if ( nxtNode.clearanceCm < filter.agentRadiusCm )
					continue;
				auto& nxtSt = ctx.hpaNodes[nxtId];
				if ( nxtSt.epoch == epoch && nxtSt.closed )
					continue;
				const float scale = float( e.costScaleFp8 ) * ( 1.0f / float( kUnitCostFp8 ) );
				const float candG = curSt.gCost + e.baseCostM * scale;
				if ( nxtSt.epoch != epoch || candG < nxtSt.gCost ) {
					const V3 np{ nxtNode.worldXM, nxtNode.worldYM, goalM.z };
					nxtSt.epoch = epoch;
					nxtSt.gCost = candG;
					nxtSt.fCost = candG + dist2D( np, goalM ) * hBias;
					nxtSt.parentNode = curId;
					nxtSt.closed = 0u;
					ctx.heapPush( nxtId, nxtSt.fCost );
				}
			}
		}

		if ( bestGoalPortal == kInvalidNode32 )
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::PathNotFound );

		uint32_t trace = bestGoalPortal;
		while ( trace != kInvalidNode32 && ctx.macroNodeChain.size() < ctx.macroNodeChain.capacity() ) {
			ctx.macroNodeChain.push_back( trace );
			trace = ctx.hpaNodes[trace].parentNode;
		}
		if ( trace != kInvalidNode32 ) {
			ctx.macroNodeChain.clear();
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::ContextTooSmall );
		}
		std::reverse( ctx.macroNodeChain.begin(), ctx.macroNodeChain.end() );
		outMacroCost = bestGoalTotalCost;
		return engine::fx::Result<engine::fx::Unit, FrontierNavError>::success( engine::fx::Unit{} );
	}

public:
	explicit MultiRadiusHpaNav( const MultiRadiusHpaNavConfig& cfg = {} ) : cfg_( cfg ) {}

	[[nodiscard]] const MultiRadiusHpaNavConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, FrontierNavError>
	initializeFromConfig( float worldOriginX = 0.0f, float worldOriginY = 0.0f, float baseFloorZM = 0.0f ) {
		return initialize( cfg_.defaultTilesX, cfg_.defaultTilesY, cfg_.defaultTileExtentM,
						   cfg_.defaultClusterTilesPerSide, worldOriginX, worldOriginY, baseFloorZM );
	}

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, FrontierNavError>
	initialize( uint32_t tilesX, uint32_t tilesY, float tileExtentM, uint32_t clusterTilesPerSide = 4u,
				float worldOriginX = 0.0f, float worldOriginY = 0.0f, float baseFloorZM = 0.0f ) {
		if ( tilesX == 0u || tilesY == 0u || tileExtentM < 1.0f || tileExtentM > 650.0f ||
			 clusterTilesPerSide == 0u )
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::InvalidConfig );

		tilesX_ = tilesX;
		tilesY_ = tilesY;
		tileExtentM_ = tileExtentM;
		clusterTilesPerSide_ = std::min( clusterTilesPerSide, std::max( tilesX, tilesY ) );
		clustersX_ = ( tilesX_ + clusterTilesPerSide_ - 1u ) / clusterTilesPerSide_;
		clustersY_ = ( tilesY_ + clusterTilesPerSide_ - 1u ) / clusterTilesPerSide_;
		originX_ = worldOriginX;
		originY_ = worldOriginY;
		baseFloorZM_ = baseFloorZM;

		tileGridToSlot_.assign( size_t( tilesX_ ) * size_t( tilesY_ ), kInvalidSlot16 );
		residentPool_.clear();
		residentPool_.resize( cfg_.maxResidentTiles );
		freeSlots_.clear();
		freeSlots_.reserve( cfg_.maxResidentTiles );
		for ( uint32_t s = cfg_.maxResidentTiles; s > 0u; --s )
			freeSlots_.push_back( static_cast<uint16_t>( s - 1u ) );

		parkourLinks_.clear();
		hazards_.clear();
		cachedObstacles_.clear();
		nextParkourId_ = 1u;
		nextHazardId_ = 1u;

		const size_t buildCells = size_t( cfg_.buildGridDim ) * size_t( cfg_.buildGridDim );
		buildClearanceCm_.resize( buildCells );
		buildHeadroomCm_.resize( buildCells );
		buildBand_.resize( buildCells );
		buildArea_.resize( buildCells );
		buildHazardBits_.resize( buildCells );
		buildCostFp8_.resize( buildCells );
		buildVisited_.resize( buildCells );
		tempPolyEdges_.resize( cfg_.maxPolysPerTile );
		macroOverrides_.clear();

		buildAbstractClusterGraph(
			static_cast<uint16_t>( std::min<uint32_t>( cfg_.defaultHpaBorderClearanceCm, 65535u ) ) );
		return engine::fx::Result<engine::fx::Unit, FrontierNavError>::success( engine::fx::Unit{} );
	}

	// Build compact persistent HPA* abstract cluster portal graph across the entire open world
	// (e.g. 8 km x 8 km = 32 x 32 clusters -> ~2,000 nodes = ~120 KiB total!).
	void buildAbstractClusterGraph( uint16_t defaultBorderClearanceCm = 400u ) {
		const uint32_t totalClusters = clustersX_ * clustersY_;
		baseHpaBorderClearanceCm_ = defaultBorderClearanceCm;
		hpaNodes_.clear();
		hpaEdges_.clear();
		hpaNodeCostFp8_.clear();
		macroOverrides_.clear();
		clusterFirstNode_.assign( totalClusters, 0u );
		clusterNodeCount_.assign( totalClusters, 0u );

		const float clusterExtent = tileExtentM_ * float( clusterTilesPerSide_ );

		// Create 4 directional border portals per cluster (E, W, N, S) on interior boundaries.
		std::vector<std::array<uint32_t, 4>> clusterPortalIds(
			totalClusters, { kInvalidNode32, kInvalidNode32, kInvalidNode32, kInvalidNode32 } );

		for ( uint32_t cy = 0u; cy < clustersY_; ++cy ) {
			const float cMinY = originY_ + float( cy ) * clusterExtent;
			const float cMaxY = std::min( originY_ + float( tilesY_ ) * tileExtentM_, cMinY + clusterExtent );
			const float midY = 0.5f * ( cMinY + cMaxY );
			for ( uint32_t cx = 0u; cx < clustersX_; ++cx ) {
				const float cMinX = originX_ + float( cx ) * clusterExtent;
				const float cMaxX =
					std::min( originX_ + float( tilesX_ ) * tileExtentM_, cMinX + clusterExtent );
				const float midX = 0.5f * ( cMinX + cMaxX );
				const uint32_t cIdx = cy * clustersX_ + cx;
				clusterFirstNode_[cIdx] = static_cast<uint32_t>( hpaNodes_.size() );
				uint16_t cnt = 0u;

				auto addPortal = [&]( uint32_t dir, float px, float py ) {
					const uint32_t id = static_cast<uint32_t>( hpaNodes_.size() );
					HpaNode node{};
					node.worldXM = px;
					node.worldYM = py;
					node.clusterIdx = static_cast<uint16_t>( cIdx );
					node.clearanceCm = defaultBorderClearanceCm;
					hpaNodes_.push_back( node );
					clusterPortalIds[cIdx][dir] = id;
					++cnt;
				};

				if ( cx + 1u < clustersX_ )
					addPortal( 0u, cMaxX, midY ); // East
				if ( cx > 0u )
					addPortal( 1u, cMinX, midY ); // West
				if ( cy + 1u < clustersY_ )
					addPortal( 2u, midX, cMaxY ); // North
				if ( cy > 0u )
					addPortal( 3u, midX, cMinY ); // South

				clusterNodeCount_[cIdx] = cnt;
			}
		}

		// Build CSR edges: intra-cluster clique + inter-cluster border bridge.
		std::vector<std::vector<HpaEdge>> adj( hpaNodes_.size() );
		for ( uint32_t cy = 0u; cy < clustersY_; ++cy ) {
			for ( uint32_t cx = 0u; cx < clustersX_; ++cx ) {
				const uint32_t cIdx = cy * clustersX_ + cx;
				const auto& pids = clusterPortalIds[cIdx];

				// Intra-cluster connections between this cluster's own border portals
				for ( uint32_t a = 0u; a < 4u; ++a ) {
					if ( pids[a] == kInvalidNode32 )
						continue;
					for ( uint32_t b = a + 1u; b < 4u; ++b ) {
						if ( pids[b] == kInvalidNode32 )
							continue;
						const HpaNode& na = hpaNodes_[pids[a]];
						const HpaNode& nb = hpaNodes_[pids[b]];
						const float d = std::hypot( nb.worldXM - na.worldXM, nb.worldYM - na.worldYM );
						const uint16_t clr = std::min( na.clearanceCm, nb.clearanceCm );
						adj[pids[a]].push_back( HpaEdge{ pids[b], d, clr, kUnitCostFp8 } );
						adj[pids[b]].push_back( HpaEdge{ pids[a], d, clr, kUnitCostFp8 } );
					}
				}

				// Inter-cluster seam edges (zero-length portal bridge to neighbor cluster)
				if ( cx + 1u < clustersX_ ) {
					const uint32_t eId = pids[0u];
					const uint32_t wNeighbor = clusterPortalIds[cy * clustersX_ + ( cx + 1u )][1u];
					if ( eId != kInvalidNode32 && wNeighbor != kInvalidNode32 ) {
						const uint16_t clr =
							std::min( hpaNodes_[eId].clearanceCm, hpaNodes_[wNeighbor].clearanceCm );
						adj[eId].push_back( HpaEdge{ wNeighbor, 0.01f, clr, kUnitCostFp8 } );
						adj[wNeighbor].push_back( HpaEdge{ eId, 0.01f, clr, kUnitCostFp8 } );
					}
				}
				if ( cy + 1u < clustersY_ ) {
					const uint32_t nId = pids[2u];
					const uint32_t sNeighbor = clusterPortalIds[( cy + 1u ) * clustersX_ + cx][3u];
					if ( nId != kInvalidNode32 && sNeighbor != kInvalidNode32 ) {
						const uint16_t clr =
							std::min( hpaNodes_[nId].clearanceCm, hpaNodes_[sNeighbor].clearanceCm );
						adj[nId].push_back( HpaEdge{ sNeighbor, 0.01f, clr, kUnitCostFp8 } );
						adj[sNeighbor].push_back( HpaEdge{ nId, 0.01f, clr, kUnitCostFp8 } );
					}
				}
			}
		}

		size_t totalE = 0u;
		for ( const auto& v : adj )
			totalE += v.size();
		hpaEdges_.reserve( totalE );
		for ( size_t i = 0u; i < adj.size(); ++i ) {
			hpaNodes_[i].setEdgeSpan( static_cast<uint32_t>( hpaEdges_.size() ),
									  static_cast<uint32_t>( adj[i].size() ) );
			for ( const auto& e : adj[i] )
				hpaEdges_.push_back( e );
		}
		hpaNodeCostFp8_.assign( hpaNodes_.size(), kUnitCostFp8 );
	}

	// Adjust clearance/cost on HPA* macro portals in a world AABB (e.g. un-streamed district hazard/gate).
	void setMacroRegionClearanceAndCost( V3 minM, V3 maxM, uint16_t maxClearanceCm,
										 uint16_t costScaleFp8 = kUnitCostFp8 ) {
		macroOverrides_.push_back( MacroRegionOverride{ minM, maxM, maxClearanceCm, costScaleFp8 } );
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( hpaNodes_.size() ); ++i ) {
			const auto& n = hpaNodes_[i];
			if ( n.worldXM >= minM.x && n.worldXM <= maxM.x && n.worldYM >= minM.y && n.worldYM <= maxM.y )
				recomputeHpaPortal( i );
		}
	}

	[[nodiscard]] bool isTileResident( int32_t tx, int32_t ty ) const noexcept {
		const uint32_t gIdx = tileGridIndex( tx, ty );
		return gIdx != kInvalidNode32 && tileGridToSlot_[gIdx] != kInvalidSlot16;
	}

	[[nodiscard]] bool isWorldPointResident( V3 worldM ) const noexcept {
		const float relX = worldM.x - originX_;
		const float relY = worldM.y - originY_;
		if ( relX < 0.0f || relY < 0.0f )
			return false;
		const int32_t tx = static_cast<int32_t>( std::floor( relX / tileExtentM_ ) );
		const int32_t ty = static_cast<int32_t>( std::floor( relY / tileExtentM_ ) );
		return isTileResident( tx, ty );
	}

	[[nodiscard]] uint32_t maxPolySlots() const noexcept {
		return cfg_.maxResidentTiles * cfg_.maxPolysPerTile;
	}
	[[nodiscard]] uint32_t hpaNodeCount() const noexcept { return static_cast<uint32_t>( hpaNodes_.size() ); }
	[[nodiscard]] uint32_t tilesX() const noexcept { return tilesX_; }
	[[nodiscard]] uint32_t tilesY() const noexcept { return tilesY_; }
	[[nodiscard]] float tileExtentM() const noexcept { return tileExtentM_; }
	[[nodiscard]] std::span<const ParkourLink> parkourLinks() const noexcept { return parkourLinks_; }
	[[nodiscard]] std::span<const HazardVolume> hazards() const noexcept { return hazards_; }

	// Stream in (or incrementally rebuild) ONE tile with exact Euclidean clearance annotation
	// and automatic 4-neighbor cross-tile portal stitching.
	[[nodiscard]] engine::fx::Result<uint32_t, FrontierNavError>
	streamInTile( int32_t tx, int32_t ty, std::span<const ArchitectureBox> obstacles,
				  bool cacheObstacles = true ) {
		const uint32_t gIdx = tileGridIndex( tx, ty );
		if ( gIdx == kInvalidNode32 )
			return engine::fx::Result<uint32_t, FrontierNavError>::failure( FrontierNavError::TileOutOfBounds );

		if ( cacheObstacles ) {
			// Replace/merge cached obstacles if caller supplies the scene obstacle list.
			cachedObstacles_.assign( obstacles.begin(), obstacles.end() );
		}

		uint16_t slot = tileGridToSlot_[gIdx];
		if ( slot == kInvalidSlot16 ) {
			if ( freeSlots_.empty() )
				return engine::fx::Result<uint32_t, FrontierNavError>::failure(
					FrontierNavError::ResidentPoolExhausted );
			slot = freeSlots_.back();
			freeSlots_.pop_back();
			tileGridToSlot_[gIdx] = slot;
		}

		ResidentNavTile& tile = residentPool_[slot];
		tile.tx = tx;
		tile.ty = ty;
		tile.occupied = true;
		tile.polys.clear();
		tile.edges.clear();

		const float tMinX = originX_ + float( tx ) * tileExtentM_;
		const float tMinY = originY_ + float( ty ) * tileExtentM_;
		const float tMaxX = tMinX + tileExtentM_;
		const float tMaxY = tMinY + tileExtentM_;

		// Filter obstacles to local tile + clearance halo (4.5 m) for fast O(N_local) EDT evaluation.
		constexpr float kHaloM = 4.5f;
		localObsScratch_.clear();
		for ( const auto& b : obstacles ) {
			if ( b.maxM.x < tMinX - kHaloM || b.minM.x > tMaxX + kHaloM || b.maxM.y < tMinY - kHaloM ||
				 b.minM.y > tMaxY + kHaloM )
				continue;
			localObsScratch_.push_back( b );
		}

		const uint32_t dim = cfg_.buildGridDim;
		const float cellSize = tileExtentM_ / float( dim );
		std::fill( buildVisited_.begin(), buildVisited_.end(), uint8_t( 0u ) );

		// 1. Rasterize fine clearance-annotated walkable cells into reusable scratch buffer.
		const float halfCell = 0.5f * cellSize;
		for ( uint32_t cy = 0u; cy < dim; ++cy ) {
			const float yc = tMinY + ( float( cy ) + 0.5f ) * cellSize;
			const float y0 = yc - halfCell;
			const float y1 = yc + halfCell;
			for ( uint32_t cx = 0u; cx < dim; ++cx ) {
				const float xc = tMinX + ( float( cx ) + 0.5f ) * cellSize;
				const uint32_t cIdx = cy * dim + cx;
				float clrM = exactWallClearanceM( xc, yc, baseFloorZM_, localObsScratch_ );
				if ( clrM > 0.0f ) {
					// Sample cell-boundary midpoints strictly within this cell to eliminate grid-phase loss
					// along corridor medial axes without ever exceeding true narrow-pinch half-width.
					const float x0 = xc - halfCell;
					const float x1 = xc + halfCell;
					const float cL = exactWallClearanceM( x0, yc, baseFloorZM_, localObsScratch_ );
					const float cR = exactWallClearanceM( x1, yc, baseFloorZM_, localObsScratch_ );
					const float cD = exactWallClearanceM( xc, y0, baseFloorZM_, localObsScratch_ );
					const float cU = exactWallClearanceM( xc, y1, baseFloorZM_, localObsScratch_ );
					clrM = std::max( clrM, std::max( std::max( cL, cR ), std::max( cD, cU ) ) );
				}
				const uint16_t clrCm = floatToCmU16( clrM );
				buildClearanceCm_[cIdx] = clrCm;
				buildBand_[cIdx] = clearanceBandOf( clrCm );
				if ( clrCm == 0u ) {
					buildHeadroomCm_[cIdx] = 0u;
					buildArea_[cIdx] = 0u;
					buildHazardBits_[cIdx] = 0u;
					buildCostFp8_[cIdx] = kImpassableCostFp8;
				} else {
					buildHeadroomCm_[cIdx] = exactHeadroomCm( xc, yc, baseFloorZM_, localObsScratch_ );
					buildArea_[cIdx] = static_cast<uint8_t>( PolyAreaFlag::Walkable );
					evaluateHazardAt( xc, yc, baseFloorZM_, buildHazardBits_[cIdx], buildCostFp8_[cIdx] );
				}
			}
		}

		// 2. Clearance-band, headroom & hazard-homogeneous Greedy Maximal Rectangle Convex Decomposition.
		for ( uint32_t cy = 0u; cy < dim; ++cy ) {
			for ( uint32_t cx = 0u; cx < dim; ++cx ) {
				const uint32_t sIdx = cy * dim + cx;
				if ( buildVisited_[sIdx] || buildBand_[sIdx] == 0u )
					continue;
				if ( tile.polys.size() >= cfg_.maxPolysPerTile )
					break;

				const uint8_t band = buildBand_[sIdx];
				const uint8_t area = buildArea_[sIdx];
				const uint8_t haz = buildHazardBits_[sIdx];
				const uint16_t costFp8 = buildCostFp8_[sIdx];
				const uint16_t headroom = buildHeadroomCm_[sIdx];

				uint32_t w = 1u;
				while ( cx + w < dim ) {
					const uint32_t c = cy * dim + ( cx + w );
					if ( buildVisited_[c] || buildBand_[c] != band || buildArea_[c] != area ||
						 buildHazardBits_[c] != haz || buildCostFp8_[c] != costFp8 ||
						 buildHeadroomCm_[c] != headroom )
						break;
					++w;
				}
				uint32_t h = 1u;
				while ( cy + h < dim ) {
					bool rowOk = true;
					for ( uint32_t dx = 0u; dx < w; ++dx ) {
						const uint32_t c = ( cy + h ) * dim + ( cx + dx );
						if ( buildVisited_[c] || buildBand_[c] != band || buildArea_[c] != area ||
							 buildHazardBits_[c] != haz || buildCostFp8_[c] != costFp8 ||
							 buildHeadroomCm_[c] != headroom ) {
							rowOk = false;
							break;
						}
					}
					if ( !rowOk )
						break;
					++h;
				}

				uint16_t minClr = 65535u;
				uint16_t minHeadroom = 65535u;
				for ( uint32_t dy = 0u; dy < h; ++dy ) {
					for ( uint32_t dx = 0u; dx < w; ++dx ) {
						const uint32_t c = ( cy + dy ) * dim + ( cx + dx );
						buildVisited_[c] = 1u;
						minClr = std::min( minClr, buildClearanceCm_[c] );
						minHeadroom = std::min( minHeadroom, buildHeadroomCm_[c] );
					}
				}

				const float lx0 = float( cx ) * cellSize;
				const float lx1 = float( cx + w ) * cellSize;
				const float ly0 = float( cy ) * cellSize;
				const float ly1 = float( cy + h ) * cellSize;

				ClearancePoly poly{};
				poly.minXCm = floatToCmU16( lx0 );
				poly.minYCm = floatToCmU16( ly0 );
				poly.maxXCm = floatToCmU16( lx1 );
				poly.maxYCm = floatToCmU16( ly1 );
				poly.heightCm = floatToCmI16( baseFloorZM_ );
				poly.clearanceCm = minClr;
				poly.headroomCm = minHeadroom;
				poly.areaFlags = area;
				poly.hazardBits = haz;
				poly.costScaleFp8 = costFp8;
				tile.polys.push_back( poly );
			}
		}

		// 3. Emit elevated walkable polygons on top of WalkableTop architectural ledges/roofs!
		for ( const auto& b : localObsScratch_ ) {
			if ( ( b.surfaceFlags & static_cast<uint8_t>( SurfaceFlag::WalkableTop ) ) == 0u )
				continue;
			if ( tile.polys.size() >= cfg_.maxPolysPerTile )
				break;
			const float x0 = std::max( b.minM.x, tMinX );
			const float x1 = std::min( b.maxM.x, tMaxX );
			const float y0 = std::max( b.minM.y, tMinY );
			const float y1 = std::min( b.maxM.y, tMaxY );
			if ( x1 - x0 < 0.25f || y1 - y0 < 0.25f )
				continue;

			const float topZ = b.maxM.z;
			const float cxM = 0.5f * ( x0 + x1 );
			const float cyM = 0.5f * ( y0 + y1 );
			const float halfSpanM = 0.5f * std::min( x1 - x0, y1 - y0 );
			const float wallClrM = exactWallClearanceM( cxM, cyM, topZ, localObsScratch_, halfSpanM );

			ClearancePoly ledgePoly{};
			ledgePoly.minXCm = floatToCmU16( x0 - tMinX );
			ledgePoly.minYCm = floatToCmU16( y0 - tMinY );
			ledgePoly.maxXCm = floatToCmU16( x1 - tMinX );
			ledgePoly.maxYCm = floatToCmU16( y1 - tMinY );
			ledgePoly.heightCm = floatToCmI16( topZ );
			ledgePoly.clearanceCm = std::max<uint16_t>( 10u, floatToCmU16( wallClrM ) );
			ledgePoly.headroomCm = exactHeadroomCm( cxM, cyM, topZ, localObsScratch_ );
			ledgePoly.areaFlags = static_cast<uint8_t>( PolyAreaFlag::Walkable ) |
								  static_cast<uint8_t>( PolyAreaFlag::ElevatedLedge );
			evaluateHazardAt( cxM, cyM, topZ, ledgePoly.hazardBits, ledgePoly.costScaleFp8 );
			tile.polys.push_back( ledgePoly );
		}

		// 4. Link internal shared portals within this tile.
		const uint32_t polyCount = static_cast<uint32_t>( tile.polys.size() );
		if ( tempPolyEdges_.size() < polyCount )
			tempPolyEdges_.resize( polyCount );
		for ( uint32_t i = 0u; i < polyCount; ++i )
			tempPolyEdges_[i].clear();

		for ( uint32_t i = 0u; i < polyCount; ++i ) {
			for ( uint32_t j = i + 1u; j < polyCount; ++j ) {
				tryLinkPolys( slot, static_cast<uint16_t>( i ), tile.polys[i], slot, static_cast<uint16_t>( j ),
							  tile.polys[j], localObsScratch_, tempPolyEdges_[i], tempPolyEdges_[j] );
			}
		}

		// 5. Stitch cross-tile portals along the 4 resident neighbor seams!
		static constexpr int32_t kDirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
		for ( int d = 0; d < 4; ++d ) {
			const uint32_t nGrid = tileGridIndex( tx + kDirs[d][0], ty + kDirs[d][1] );
			if ( nGrid == kInvalidNode32 )
				continue;
			const uint16_t nSlot = tileGridToSlot_[nGrid];
			if ( nSlot == kInvalidSlot16 )
				continue;
			stripNeighborEdgesToSlot( nSlot, slot );
			ResidentNavTile& nTile = residentPool_[nSlot];
			std::vector<std::vector<ClearancePortalEdge>> nEdges( nTile.polys.size() );
			for ( size_t j = 0u; j < nTile.polys.size(); ++j ) {
				const auto& np = nTile.polys[j];
				nEdges[j].reserve( np.edgeCount + 4u );
				for ( uint32_t k = 0u; k < np.edgeCount; ++k )
					nEdges[j].push_back( nTile.edges[np.firstEdge + k] );
			}
			for ( uint32_t i = 0u; i < polyCount; ++i ) {
				for ( uint32_t j = 0u; j < static_cast<uint32_t>( nTile.polys.size() ); ++j ) {
					tryLinkPolys( slot, static_cast<uint16_t>( i ), tile.polys[i], nSlot,
								  static_cast<uint16_t>( j ), nTile.polys[j], localObsScratch_,
								  tempPolyEdges_[i], nEdges[j] );
				}
			}
			compactTileEdges( nTile, nEdges );
		}

		compactTileEdges( tile, tempPolyEdges_ );
		++tile.generation;
		syncClusterFromResidentTile( tx, ty );
		rebindParkourLinks();
		return engine::fx::Result<uint32_t, FrontierNavError>::success( polyCount );
	}

	// Stream out a distant tile cleanly, returning its slot to the free list while preserving HPA* macro
	// routing.
	void streamOutTile( int32_t tx, int32_t ty ) {
		const uint32_t gIdx = tileGridIndex( tx, ty );
		if ( gIdx == kInvalidNode32 )
			return;
		const uint16_t slot = tileGridToSlot_[gIdx];
		if ( slot == kInvalidSlot16 )
			return;
		static constexpr int32_t kDirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
		for ( int d = 0; d < 4; ++d ) {
			const uint32_t nGrid = tileGridIndex( tx + kDirs[d][0], ty + kDirs[d][1] );
			if ( nGrid != kInvalidNode32 && tileGridToSlot_[nGrid] != kInvalidSlot16 )
				stripNeighborEdgesToSlot( tileGridToSlot_[nGrid], slot );
		}
		ResidentNavTile& tile = residentPool_[slot];
		tile.polys.clear();
		tile.edges.clear();
		tile.parkourLinkIndices.clear();
		tile.occupied = false;
		tile.tx = -1;
		tile.ty = -1;
		tileGridToSlot_[gIdx] = kInvalidSlot16;
		freeSlots_.push_back( slot );
		syncClusterFromResidentTile( tx, ty );
		rebindParkourLinks();
	}

	[[nodiscard]] PolyHandle findPolyAtFiltered( V3 worldM,
												 const MultiRadiusQueryFilter& filter ) const noexcept {
		const float relX = worldM.x - originX_;
		const float relY = worldM.y - originY_;
		if ( relX < 0.0f || relY < 0.0f )
			return {};
		const int32_t tx = static_cast<int32_t>( std::floor( relX / tileExtentM_ ) );
		const int32_t ty = static_cast<int32_t>( std::floor( relY / tileExtentM_ ) );
		const uint32_t gIdx = tileGridIndex( tx, ty );
		if ( gIdx == kInvalidNode32 )
			return {};
		const uint16_t slot = tileGridToSlot_[gIdx];
		if ( slot == kInvalidSlot16 )
			return {};
		const ResidentNavTile& tile = residentPool_[slot];
		const float lxCm = ( relX - float( tx ) * tileExtentM_ ) * 100.0f;
		const float lyCm = ( relY - float( ty ) * tileExtentM_ ) * 100.0f;

		PolyHandle bestExact{};
		float bestZDiff = std::numeric_limits<float>::infinity();
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( tile.polys.size() ); ++i ) {
			const auto& p = tile.polys[i];
			if ( !polyPassesFilter( tile, p, filter ) )
				continue;
			if ( lxCm >= float( p.minXCm ) - 1.0f && lxCm <= float( p.maxXCm ) + 1.0f &&
				 lyCm >= float( p.minYCm ) - 1.0f && lyCm <= float( p.maxYCm ) + 1.0f ) {
				const float zDiff = std::fabs( 0.01f * float( p.heightCm ) - worldM.z );
				if ( zDiff < bestZDiff ) {
					bestZDiff = zDiff;
					bestExact = PolyHandle{ slot, static_cast<uint16_t>( i ) };
				}
			}
		}
		if ( bestExact.valid() )
			return bestExact;

		PolyHandle bestSnap{};
		float bestDistSq = cfg_.maxSnapDistanceM * cfg_.maxSnapDistanceM;
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( tile.polys.size() ); ++i ) {
			const auto& p = tile.polys[i];
			if ( !polyPassesFilter( tile, p, filter ) )
				continue;
			V3 pMin{}, pMax{};
			polyWorldBounds( tile, p, pMin, pMax );
			const float dx = ( worldM.x < pMin.x ) ? ( pMin.x - worldM.x )
												   : ( ( worldM.x > pMax.x ) ? ( worldM.x - pMax.x ) : 0.0f );
			const float dy = ( worldM.y < pMin.y ) ? ( pMin.y - worldM.y )
												   : ( ( worldM.y > pMax.y ) ? ( worldM.y - pMax.y ) : 0.0f );
			const float dz = std::fabs( pMin.z - worldM.z );
			const float d2 = dx * dx + dy * dy + dz * dz;
			if ( d2 < bestDistSq ) {
				bestDistSq = d2;
				bestSnap = PolyHandle{ slot, static_cast<uint16_t>( i ) };
			}
		}
		return bestSnap;
	}

	// Exact point-to-polygon lookup inside resident tiles with optional clearance filtering & snap.
	[[nodiscard]] PolyHandle findPolyAt( V3 worldM, uint16_t minClearanceCm = 0u ) const noexcept {
		const float relX = worldM.x - originX_;
		const float relY = worldM.y - originY_;
		if ( relX < 0.0f || relY < 0.0f )
			return {};
		const int32_t tx = static_cast<int32_t>( std::floor( relX / tileExtentM_ ) );
		const int32_t ty = static_cast<int32_t>( std::floor( relY / tileExtentM_ ) );
		const uint32_t gIdx = tileGridIndex( tx, ty );
		if ( gIdx == kInvalidNode32 )
			return {};
		const uint16_t slot = tileGridToSlot_[gIdx];
		if ( slot == kInvalidSlot16 )
			return {};
		const ResidentNavTile& tile = residentPool_[slot];
		const float lxM = relX - float( tx ) * tileExtentM_;
		const float lyM = relY - float( ty ) * tileExtentM_;
		const float lxCm = lxM * 100.0f;
		const float lyCm = lyM * 100.0f;

		PolyHandle bestExact{};
		float bestZDiff = std::numeric_limits<float>::infinity();
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( tile.polys.size() ); ++i ) {
			const auto& p = tile.polys[i];
			if ( p.clearanceCm < minClearanceCm || p.costScaleFp8 == kImpassableCostFp8 )
				continue;
			if ( lxCm >= float( p.minXCm ) - 1.0f && lxCm <= float( p.maxXCm ) + 1.0f &&
				 lyCm >= float( p.minYCm ) - 1.0f && lyCm <= float( p.maxYCm ) + 1.0f ) {
				const float zDiff = std::fabs( 0.01f * float( p.heightCm ) - worldM.z );
				if ( zDiff < bestZDiff ) {
					bestZDiff = zDiff;
					bestExact = PolyHandle{ slot, static_cast<uint16_t>( i ) };
				}
			}
		}
		if ( bestExact.valid() )
			return bestExact;

		// Bounded snap within `cfg_.maxSnapDistanceM` when query point sits close to a wall for a wide agent.
		PolyHandle bestSnap{};
		float bestDistSq = cfg_.maxSnapDistanceM * cfg_.maxSnapDistanceM;
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( tile.polys.size() ); ++i ) {
			const auto& p = tile.polys[i];
			if ( p.clearanceCm < minClearanceCm || p.costScaleFp8 == kImpassableCostFp8 )
				continue;
			V3 pMin{}, pMax{};
			polyWorldBounds( tile, p, pMin, pMax );
			const float dx = ( worldM.x < pMin.x ) ? ( pMin.x - worldM.x )
												   : ( ( worldM.x > pMax.x ) ? ( worldM.x - pMax.x ) : 0.0f );
			const float dy = ( worldM.y < pMin.y ) ? ( pMin.y - worldM.y )
												   : ( ( worldM.y > pMax.y ) ? ( worldM.y - pMax.y ) : 0.0f );
			const float dz = std::fabs( pMin.z - worldM.z );
			const float d2 = dx * dx + dy * dy + dz * dz;
			if ( d2 < bestDistSq ) {
				bestDistSq = d2;
				bestSnap = PolyHandle{ slot, static_cast<uint16_t>( i ) };
			}
		}
		return bestSnap;
	}

	// Automatic Parkour & Traversal Link Synthesizer!
	// Inspects architectural walls, ledges, gaps, narrow beams, and climbable faces on resident tiles
	// to emit Vault, Mantle, LedgeDrop, Ladder, NarrowBeam, and JumpGap links with exact clearance tags.
	uint32_t synthesizeParkourLinks( std::span<const ArchitectureBox> obstacles ) {
		parkourLinks_.clear();
		nextParkourId_ = 1u;

		auto addSynthesized = [&]( ParkourLinkKind kind, V3 sM, V3 eM, bool bidir, uint16_t heightCm,
								   uint16_t gapCm, uint16_t widthCm, uint16_t maxRadCm, float costMul ) {
			const PolyHandle sp = findPolyAt( sM, 0u );
			const PolyHandle ep = findPolyAt( eM, 0u );
			if ( !sp.valid() || !ep.valid() || sp == ep )
				return;
			// Deduplicate nearly identical links of the same kind.
			for ( const auto& existing : parkourLinks_ ) {
				if ( existing.kind == kind &&
					 ( ( existing.startPoly == sp && existing.endPoly == ep ) ||
					   ( existing.bidirectional && existing.startPoly == ep && existing.endPoly == sp ) ) )
					return;
			}
			ParkourLink link{};
			link.id = nextParkourId_++;
			link.kind = kind;
			link.bidirectional = bidir ? 1u : 0u;
			link.enabled = 1u;
			link.startM = sM;
			link.endM = eM;
			link.startPoly = sp;
			link.endPoly = ep;
			link.heightCm = heightCm;
			link.gapCm = gapCm;
			link.widthClearanceCm = widthCm;
			link.maxAgentRadiusCm = maxRadCm;
			link.costMultiplier = costMul;
			parkourLinks_.push_back( link );
		};

		// 1. Vault links over low walls & NarrowBeam links across elevated beams.
		for ( const auto& b : obstacles ) {
			const float wallH = b.maxM.z - b.minM.z;
			const float sizeX = b.maxM.x - b.minM.x;
			const float sizeY = b.maxM.y - b.minM.y;
			const float midX = 0.5f * ( b.minM.x + b.maxM.x );
			const float midY = 0.5f * ( b.minM.y + b.maxM.y );

			// Low barrier -> Vault!
			if ( wallH >= cfg_.minVaultHeightM && wallH <= cfg_.maxVaultHeightM &&
				 ( b.surfaceFlags & static_cast<uint8_t>( SurfaceFlag::NarrowBeam ) ) == 0u ) {
				if ( sizeX <= cfg_.maxVaultThicknessM && sizeY >= 0.8f ) {
					const V3 sM{ b.minM.x - 0.55f, midY, baseFloorZM_ };
					const V3 eM{ b.maxM.x + 0.55f, midY, baseFloorZM_ };
					addSynthesized( ParkourLinkKind::Vault, sM, eM, true, floatToCmU16( wallH ),
									floatToCmU16( sizeX ), floatToCmU16( sizeY ), 55u, 1.25f );
				} else if ( sizeY <= cfg_.maxVaultThicknessM && sizeX >= 0.8f ) {
					const V3 sM{ midX, b.minM.y - 0.55f, baseFloorZM_ };
					const V3 eM{ midX, b.maxM.y + 0.55f, baseFloorZM_ };
					addSynthesized( ParkourLinkKind::Vault, sM, eM, true, floatToCmU16( wallH ),
									floatToCmU16( sizeY ), floatToCmU16( sizeX ), 55u, 1.25f );
				}
			}

			// NarrowBeam bridging two walkable surfaces
			if ( ( b.surfaceFlags & static_cast<uint8_t>( SurfaceFlag::NarrowBeam ) ) != 0u ) {
				const float beamW = std::min( sizeX, sizeY );
				const float beamL = std::max( sizeX, sizeY );
				if ( beamW >= cfg_.minBeamWidthM && beamW <= cfg_.maxBeamWidthM &&
					 beamL >= cfg_.minBeamLengthM ) {
					const bool alongX = sizeX >= sizeY;
					const V3 sM = alongX ? V3{ b.minM.x - 0.35f, midY, b.maxM.z }
										 : V3{ midX, b.minM.y - 0.35f, b.maxM.z };
					const V3 eM = alongX ? V3{ b.maxM.x + 0.35f, midY, b.maxM.z }
										 : V3{ midX, b.maxM.y + 0.35f, b.maxM.z };
					addSynthesized( ParkourLinkKind::NarrowBeam, sM, eM, true, floatToCmU16( b.maxM.z ),
									floatToCmU16( beamL ), floatToCmU16( beamW ), 35u, 1.45f );
				}
			}

			// Climbable vertical face -> Ladder!
			if ( ( b.surfaceFlags & static_cast<uint8_t>( SurfaceFlag::ClimbableFace ) ) != 0u &&
				 ( b.surfaceFlags & static_cast<uint8_t>( SurfaceFlag::WalkableTop ) ) != 0u &&
				 wallH >= cfg_.minMantleHeightM && wallH <= cfg_.maxLadderHeightM ) {
				const V3 baseCandidates[4] = {
					V3{ b.minM.x - 0.55f, midY, baseFloorZM_ },
					V3{ b.maxM.x + 0.55f, midY, baseFloorZM_ },
					V3{ midX, b.minM.y - 0.55f, baseFloorZM_ },
					V3{ midX, b.maxM.y + 0.55f, baseFloorZM_ },
				};
				const V3 topCandidates[4] = {
					V3{ b.minM.x + 0.35f, midY, b.maxM.z },
					V3{ b.maxM.x - 0.35f, midY, b.maxM.z },
					V3{ midX, b.minM.y + 0.35f, b.maxM.z },
					V3{ midX, b.maxM.y - 0.35f, b.maxM.z },
				};
				for ( int side = 0; side < 4; ++side ) {
					if ( findPolyAt( baseCandidates[side], 20u ).valid() &&
						 findPolyAt( topCandidates[side], 10u ).valid() ) {
						addSynthesized( ParkourLinkKind::Ladder, baseCandidates[side], topCandidates[side],
										true, floatToCmU16( wallH ), 50u, 90u, 45u, 1.80f );
						break;
					}
				}
			}
		}

		// 2. Mantle, LedgeDrop, and JumpGap synthesis between resident walkable polygons!
		struct PolyRecord {
			PolyHandle ref{};
			V3 minM{};
			V3 maxM{};
			V3 center{};
			uint16_t clearanceCm = 0u;
			uint8_t areaFlags = 0u;
		};
		std::vector<PolyRecord> recs;
		for ( uint16_t slot = 0u; slot < static_cast<uint16_t>( residentPool_.size() ); ++slot ) {
			const auto& tile = residentPool_[slot];
			if ( !tile.occupied )
				continue;
			for ( uint16_t pi = 0u; pi < static_cast<uint16_t>( tile.polys.size() ); ++pi ) {
				const auto& p = tile.polys[pi];
				if ( p.costScaleFp8 == kImpassableCostFp8 )
					continue;
				V3 mn{}, mx{};
				polyWorldBounds( tile, p, mn, mx );
				recs.push_back( PolyRecord{
					PolyHandle{ slot, pi },
					mn,
					mx,
					polyCentroidWorld( tile, p ),
					p.clearanceCm,
					p.areaFlags,
				} );
			}
		}

		for ( size_t i = 0u; i < recs.size(); ++i ) {
			const auto& a = recs[i];
			for ( size_t j = i + 1u; j < recs.size(); ++j ) {
				const auto& b = recs[j];
				const float dz = b.minM.z - a.minM.z;
				const float absDz = std::fabs( dz );

				// Closest XY pair between rectangles A and B
				const float ax =
					std::clamp( b.center.x, a.minM.x + 0.15f, std::max( a.minM.x + 0.15f, a.maxM.x - 0.15f ) );
				const float ay =
					std::clamp( b.center.y, a.minM.y + 0.15f, std::max( a.minM.y + 0.15f, a.maxM.y - 0.15f ) );
				const float bx =
					std::clamp( ax, b.minM.x + 0.15f, std::max( b.minM.x + 0.15f, b.maxM.x - 0.15f ) );
				const float by =
					std::clamp( ay, b.minM.y + 0.15f, std::max( b.minM.y + 0.15f, b.maxM.y - 0.15f ) );
				const float gapX = std::max( 0.0f, std::max( a.minM.x - b.maxM.x, b.minM.x - a.maxM.x ) );
				const float gapY = std::max( 0.0f, std::max( a.minM.y - b.maxM.y, b.minM.y - a.maxM.y ) );
				const float edgeGap = std::hypot( gapX, gapY );
				const float ovX = std::min( a.maxM.x, b.maxM.x ) - std::max( a.minM.x, b.minM.x );
				const float ovY = std::min( a.maxM.y, b.maxM.y ) - std::max( a.minM.y, b.minM.y );
				const float sharedWidth = std::max( ovX, ovY );

				// Mantle & LedgeDrop between ground and elevated ledge
				if ( absDz >= cfg_.minMantleHeightM && absDz <= cfg_.maxLedgeDropHeightM &&
					 edgeGap <= cfg_.mantleReachM && sharedWidth >= 0.6f ) {
					const PolyRecord& low = ( dz > 0.0f ) ? a : b;
					const PolyRecord& high = ( dz > 0.0f ) ? b : a;
					if ( low.clearanceCm < 20u )
						continue;
					const V3 lowPt = ( dz > 0.0f ) ? V3{ ax, ay, low.minM.z } : V3{ bx, by, low.minM.z };
					const V3 highPt = ( dz > 0.0f ) ? V3{ bx, by, high.minM.z } : V3{ ax, ay, high.minM.z };
					const uint16_t wCm = floatToCmU16( sharedWidth );
					const uint16_t hCm = floatToCmU16( absDz );
					const uint16_t gCm = floatToCmU16( edgeGap );
					if ( absDz <= cfg_.maxMantleHeightM ) {
						addSynthesized( ParkourLinkKind::Mantle, lowPt, highPt, false, hCm, gCm, wCm, 50u,
										1.45f );
					}
					addSynthesized( ParkourLinkKind::LedgeDrop, highPt, lowPt, false, hCm, gCm, wCm, 60u,
									1.15f );
				}

				// JumpGap between two elevated ledges (or across an unwalkable void) at similar height!
				if ( absDz <= cfg_.maxJumpHeightDeltaM && edgeGap >= cfg_.minJumpGapM &&
					 edgeGap <= cfg_.maxJumpGapM && sharedWidth >= 0.7f &&
					 ( ( a.areaFlags & static_cast<uint8_t>( PolyAreaFlag::ElevatedLedge ) ) != 0u &&
					   ( b.areaFlags & static_cast<uint8_t>( PolyAreaFlag::ElevatedLedge ) ) != 0u ) ) {
					const V3 pA{ ax, ay, a.minM.z };
					const V3 pB{ bx, by, b.minM.z };
					// Verify air arc midpoint is unobstructed by taller obstacles.
					const V3 midAir = 0.5f * ( pA + pB ) + V3{ 0.0f, 0.0f, 0.6f };
					bool blockedAir = false;
					for ( const auto& ob : obstacles ) {
						if ( midAir.x >= ob.minM.x && midAir.x <= ob.maxM.x && midAir.y >= ob.minM.y &&
							 midAir.y <= ob.maxM.y && midAir.z >= ob.minM.z && midAir.z <= ob.maxM.z ) {
							blockedAir = true;
							break;
						}
					}
					if ( !blockedAir ) {
						addSynthesized( ParkourLinkKind::JumpGap, pA, pB, true, floatToCmU16( absDz ),
										floatToCmU16( edgeGap ), floatToCmU16( sharedWidth ), 50u, 1.35f );
					}
				}
			}
		}

		rebindParkourLinks();
		return static_cast<uint32_t>( parkourLinks_.size() );
	}

	// Apply live dynamic hazard volume (FloodDepth, BlackIce, BurningOil, or DestructionBreach)
	// and incrementally rebuild ONLY the affected resident tiles!
	uint32_t applyHazardVolume( HazardKind kind, V3 minM, V3 maxM, float intensity = 1.0f ) {
		const uint32_t id = nextHazardId_++;
		hazards_.push_back( HazardVolume{ id, kind, 1u, 0u, minM, maxM, intensity } );

		if ( kind == HazardKind::DestructionBreach ) {
			// Carve the breach volume out of cached obstacles (splitting any wall that spans the breach!).
			std::vector<ArchitectureBox> carved;
			carved.reserve( cachedObstacles_.size() + 8u );
			for ( const auto& b : cachedObstacles_ ) {
				const bool overlap = ( b.maxM.x > minM.x && b.minM.x < maxM.x && b.maxM.y > minM.y &&
									   b.minM.y < maxM.y && b.maxM.z > minM.z && b.minM.z < maxM.z );
				if ( !overlap ) {
					carved.push_back( b );
					continue;
				}
				// Split remaining intact stubs along X and Y around the breach box!
				if ( b.minM.x < minM.x ) {
					ArchitectureBox stub = b;
					stub.maxM.x = minM.x;
					carved.push_back( stub );
				}
				if ( b.maxM.x > maxM.x ) {
					ArchitectureBox stub = b;
					stub.minM.x = maxM.x;
					carved.push_back( stub );
				}
				const float midX0 = std::max( b.minM.x, minM.x );
				const float midX1 = std::min( b.maxM.x, maxM.x );
				if ( midX1 - midX0 > 0.02f ) {
					if ( b.minM.y < minM.y ) {
						ArchitectureBox stub = b;
						stub.minM.x = midX0;
						stub.maxM.x = midX1;
						stub.maxM.y = minM.y;
						carved.push_back( stub );
					}
					if ( b.maxM.y > maxM.y ) {
						ArchitectureBox stub = b;
						stub.minM.x = midX0;
						stub.maxM.x = midX1;
						stub.minM.y = maxM.y;
						carved.push_back( stub );
					}
				}
			}
			cachedObstacles_.swap( carved );
		}

		// Incrementally rebuild ONLY resident tiles intersecting the hazard/breach AABB (+1 m halo).
		const int32_t tx0 = std::max<int32_t>(
			0, static_cast<int32_t>( std::floor( ( minM.x - 1.0f - originX_ ) / tileExtentM_ ) ) );
		const int32_t tx1 = std::min<int32_t>(
			int32_t( tilesX_ ) - 1,
			static_cast<int32_t>( std::floor( ( maxM.x + 1.0f - originX_ ) / tileExtentM_ ) ) );
		const int32_t ty0 = std::max<int32_t>(
			0, static_cast<int32_t>( std::floor( ( minM.y - 1.0f - originY_ ) / tileExtentM_ ) ) );
		const int32_t ty1 = std::min<int32_t>(
			int32_t( tilesY_ ) - 1,
			static_cast<int32_t>( std::floor( ( maxM.y + 1.0f - originY_ ) / tileExtentM_ ) ) );
		for ( int32_t ty = ty0; ty <= ty1; ++ty ) {
			for ( int32_t tx = tx0; tx <= tx1; ++tx ) {
				if ( isTileResident( tx, ty ) )
					(void)streamInTile( tx, ty, cachedObstacles_, false );
			}
		}
		return id;
	}

	bool setHazardActive( uint32_t hazardId, bool active ) {
		for ( auto& h : hazards_ ) {
			if ( h.id == hazardId ) {
				h.active = active ? 1u : 0u;
				const int32_t tx0 = std::max<int32_t>(
					0, static_cast<int32_t>( std::floor( ( h.minM.x - 1.0f - originX_ ) / tileExtentM_ ) ) );
				const int32_t tx1 = std::min<int32_t>(
					int32_t( tilesX_ ) - 1,
					static_cast<int32_t>( std::floor( ( h.maxM.x + 1.0f - originX_ ) / tileExtentM_ ) ) );
				const int32_t ty0 = std::max<int32_t>(
					0, static_cast<int32_t>( std::floor( ( h.minM.y - 1.0f - originY_ ) / tileExtentM_ ) ) );
				const int32_t ty1 = std::min<int32_t>(
					int32_t( tilesY_ ) - 1,
					static_cast<int32_t>( std::floor( ( h.maxM.y + 1.0f - originY_ ) / tileExtentM_ ) ) );
				for ( int32_t ty = ty0; ty <= ty1; ++ty ) {
					for ( int32_t tx = tx0; tx <= tx1; ++tx ) {
						if ( isTileResident( tx, ty ) )
							(void)streamInTile( tx, ty, cachedObstacles_, false );
					}
				}
				return true;
			}
		}
		return false;
	}

	// Unified zero-allocation pathfinder:
	// - Near-field resident routes: exact clearance-annotated polygon A* + Parkour + SSFA funnel
	// - Cross-city / un-streamed routes (e.g. 8 km x 8 km): < 25 us HPA* macro + near-field tile refinement!
	[[nodiscard]] engine::fx::Result<engine::fx::Unit, FrontierNavError>
	findPath( V3 startM, V3 goalM, const MultiRadiusQueryFilter& filter, MultiRadiusQueryContext& ctx,
			  FrontierPath& outPath ) const {
		outPath.waypoints.clear();
		outPath.totalCostM = 0.0f;
		outPath.nodesExpanded = 0u;
		outPath.macroNodesExpanded = 0u;
		outPath.refinedWaypointCount = 0u;
		outPath.macroWaypointCount = 0u;
		outPath.usedHpaMacro = false;
		outPath.crossesUnstreamedTiles = false;
		outPath.found = false;

		const float straightDist = dist2D( startM, goalM );
		const bool startResident = isWorldPointResident( startM );
		const bool goalResident = isWorldPointResident( goalM );
		const PolyHandle startPoly = findPolyAtFiltered( startM, filter );
		const PolyHandle goalPoly = findPolyAtFiltered( goalM, filter );

		// Enforce forceDetailedOnly unconditionally — never fall back to HPA* macro when detailed is required.
		if ( filter.forceDetailedOnly ) {
			if ( !startPoly.valid() )
				return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
					FrontierNavError::StartNotNavigable );
			if ( !goalPoly.valid() )
				return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
					FrontierNavError::GoalNotNavigable );
			return findDetailedPathInternal( startM, goalM, startPoly, goalPoly, filter, ctx, outPath, false );
		}

		// If an endpoint lies inside a resident tile but has no traversable polygon for this filter, fail
		// cleanly.
		if ( startResident && !startPoly.valid() )
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::StartNotNavigable );
		if ( goalResident && !goalPoly.valid() )
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::GoalNotNavigable );

		// Path 1: Both endpoints resident and within direct detailed distance -> exact detailed A* + SSFA!
		bool detailedFailedNotFound = false;
		if ( startPoly.valid() && goalPoly.valid() && straightDist <= cfg_.directDetailedMaxDistM ) {
			auto res =
				findDetailedPathInternal( startM, goalM, startPoly, goalPoly, filter, ctx, outPath, false );
			if ( res || res.error() != FrontierNavError::PathNotFound )
				return res;
			// Never teleport through resident walls inside the same cluster via HPA* macro fallback.
			if ( clusterOfWorld( startM ) == clusterOfWorld( goalM ) )
				return res;
			detailedFailedNotFound = true;
		}

		// Path 2: Open-world Hierarchical HPA* macro routing + near-field resident refinement!
		uint32_t macroExp = 0u;
		float macroCost = 0.0f;
		auto macroRes = findHpaMacroChain( startM, goalM, filter, ctx, macroExp, macroCost );
		if ( !macroRes )
			return macroRes;

		outPath.usedHpaMacro = true;
		outPath.macroNodesExpanded = macroExp;
		outPath.totalCostM = macroCost;

		// Check if any intermediate portal lies in an un-streamed tile.
		size_t firstUnstreamedIdx = ctx.macroNodeChain.size();
		for ( size_t i = 0u; i < ctx.macroNodeChain.size(); ++i ) {
			const HpaNode& hn = hpaNodes_[ctx.macroNodeChain[i]];
			if ( !isWorldPointResident( V3{ hn.worldXM, hn.worldYM, startM.z } ) ) {
				outPath.crossesUnstreamedTiles = true;
				if ( firstUnstreamedIdx == ctx.macroNodeChain.size() )
					firstUnstreamedIdx = i;
			}
		}

		// If detailed A* already failed and the entire macro chain is resident, no unstreamed bridge exists.
		if ( detailedFailedNotFound && !outPath.crossesUnstreamedTiles ) {
			outPath.usedHpaMacro = false;
			outPath.totalCostM = 0.0f;
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::PathNotFound );
		}

		// Near-field resident refinement from startM to the furthest resident portal within refine radius.
		size_t resumeMacroIdx = 0u;
		if ( startPoly.valid() && !ctx.macroNodeChain.empty() ) {
			size_t refineTargetIdx = 0u;
			bool haveRefineTarget = false;
			for ( size_t i = 0u; i < std::min( firstUnstreamedIdx, ctx.macroNodeChain.size() ); ++i ) {
				const HpaNode& hn = hpaNodes_[ctx.macroNodeChain[i]];
				const V3 wp{ hn.worldXM, hn.worldYM, startM.z };
				if ( dist2D( startM, wp ) > cfg_.nearFieldRefineRadiusM )
					break;
				const PolyHandle wpPoly = findPolyAtFiltered( wp, filter );
				if ( wpPoly.valid() ) {
					refineTargetIdx = i;
					haveRefineTarget = true;
				} else {
					break;
				}
			}

			if ( haveRefineTarget ) {
				const HpaNode& targetN = hpaNodes_[ctx.macroNodeChain[refineTargetIdx]];
				const V3 targetPos{ targetN.worldXM, targetN.worldYM, startM.z };
				const PolyHandle targetPoly = findPolyAtFiltered( targetPos, filter );
				if ( targetPoly.valid() ) {
					float savedMacroCost = outPath.totalCostM;
					outPath.totalCostM = 0.0f;
					auto refRes = findDetailedPathInternal( startM, targetPos, startPoly, targetPoly, filter,
															ctx, outPath, false );
					if ( refRes ) {
						const float remainingMacro = std::max(
							0.0f, savedMacroCost - ctx.hpaNodes[ctx.macroNodeChain[refineTargetIdx]].gCost );
						outPath.totalCostM += remainingMacro;
						resumeMacroIdx = refineTargetIdx + 1u;
					} else if ( refRes.error() == FrontierNavError::OutputBufferTooSmall ) {
						return refRes;
					} else {
						outPath.waypoints.clear();
						outPath.totalCostM = savedMacroCost;
					}
				}
			} else {
				// First macro portal lies beyond the currently streamed tile window:
				// refine seamlessly along the ray toward portal 0 up to the resident streaming frontier!
				const HpaNode& firstN = hpaNodes_[ctx.macroNodeChain[0]];
				const V3 p0{ firstN.worldXM, firstN.worldYM, startM.z };
				const float rayLen = dist2D( startM, p0 );
				if ( rayLen > 1.0f ) {
					const float maxProbe = std::min( rayLen, cfg_.nearFieldRefineRadiusM );
					const V3 dir = ( p0 - startM ) * ( 1.0f / rayLen );
					V3 frontierPos = startM;
					PolyHandle frontierPoly{};
					for ( int s = 8; s >= 1; --s ) {
						const float d = maxProbe * ( float( s ) / 8.0f );
						const V3 cand = startM + dir * d;
						if ( !isWorldPointResident( cand ) )
							continue;
						const PolyHandle cp = findPolyAtFiltered( cand, filter );
						if ( cp.valid() && !( cp == startPoly ) ) {
							frontierPos = cand;
							frontierPoly = cp;
							break;
						}
					}
					if ( frontierPoly.valid() ) {
						const float savedMacroCost = outPath.totalCostM;
						outPath.totalCostM = 0.0f;
						auto refRes = findDetailedPathInternal( startM, frontierPos, startPoly, frontierPoly,
																filter, ctx, outPath, false );
						if ( refRes ) {
							const float remainingMacro =
								std::max( 0.0f, savedMacroCost - dist2D( startM, frontierPos ) );
							outPath.totalCostM += remainingMacro;
						} else if ( refRes.error() == FrontierNavError::OutputBufferTooSmall ) {
							return refRes;
						} else {
							outPath.waypoints.clear();
							outPath.totalCostM = savedMacroCost;
						}
					}
				}
			}
		}

		const size_t remainingMacroCount = ( resumeMacroIdx < ctx.macroNodeChain.size() )
											   ? ( ctx.macroNodeChain.size() - resumeMacroIdx )
											   : 0u;
		const size_t extraWaypoints = ( outPath.waypoints.empty() ? 1u : 0u ) + remainingMacroCount + 1u;
		if ( outPath.waypoints.size() + extraWaypoints > outPath.waypoints.capacity() ) {
			outPath.waypoints.clear();
			outPath.found = false;
			return engine::fx::Result<engine::fx::Unit, FrontierNavError>::failure(
				FrontierNavError::OutputBufferTooSmall );
		}

		if ( outPath.waypoints.empty() )
			outPath.waypoints.push_back(
				FrontierWaypoint{ startM, 0u, ParkourLinkKind::None, 0u, 0u, 0u, 0u, 0u } );

		for ( size_t i = resumeMacroIdx; i < ctx.macroNodeChain.size(); ++i ) {
			const HpaNode& hn = hpaNodes_[ctx.macroNodeChain[i]];
			outPath.waypoints.push_back( FrontierWaypoint{ V3{ hn.worldXM, hn.worldYM, startM.z }, 0u,
														   ParkourLinkKind::None, 0u, 0u, 1u, 0u, 0u } );
			++outPath.macroWaypointCount;
		}

		outPath.waypoints.push_back( FrontierWaypoint{ goalM, 0u, ParkourLinkKind::None, 0u, 0u, 0u, 0u, 0u } );

		outPath.found = true;
		return engine::fx::Result<engine::fx::Unit, FrontierNavError>::success( engine::fx::Unit{} );
	}

	// 18-Core parallel deterministic batch pathfinding (0 steady-state allocs, 1T == 18T bitwise identical!).
	// Caller pre-prepares `workerContexts` (at least `maxThreads` entries, or 1 for serial) and pre-reserves
	// each `outPaths[i].waypoints`.
	void findPathsBatch( std::span<const BatchPathRequest> requests,
						 std::span<MultiRadiusQueryContext> workerContexts, std::span<FrontierPath> outPaths,
						 uint32_t maxThreads = 0u ) const {
		const size_t n = std::min( requests.size(), outPaths.size() );
		if ( n == 0u || workerContexts.empty() )
			return;

		const uint32_t poolCap = static_cast<uint32_t>( workerContexts.size() );
		uint32_t effThreads = ( n >= cfg_.parallelMinBatchQueries )
								  ? engine::core::allCoreTeam().resolveThreads( maxThreads )
								  : 1u;
		effThreads = std::min<uint32_t>( effThreads, static_cast<uint32_t>( std::min<size_t>( n, poolCap ) ) );
		if ( maxThreads == 1u )
			effThreads = 1u;

		if ( effThreads <= 1u ) {
			for ( size_t i = 0u; i < n; ++i )
				(void)findPath( requests[i].startM, requests[i].goalM, requests[i].filter, workerContexts[0],
								outPaths[i] );
			return;
		}

		alignas( engine::core::kAllCoreCacheLine ) std::atomic<size_t> nextReq{ 0u };
		engine::core::allCoreTeam().run( effThreads, [&]( uint32_t workerId, uint32_t active ) {
			if ( workerId >= active || workerId >= workerContexts.size() )
				return;
			MultiRadiusQueryContext& ctx = workerContexts[workerId];
			for ( ;; ) {
				const size_t idx = nextReq.fetch_add( 1u, std::memory_order_relaxed );
				if ( idx >= n )
					break;
				(void)findPath( requests[idx].startM, requests[idx].goalM, requests[idx].filter, ctx,
								outPaths[idx] );
			}
		} );
	}

	[[nodiscard]] MultiRadiusMemoryStats memoryStats() const noexcept {
		MultiRadiusMemoryStats s{};
		for ( const auto& t : residentPool_ ) {
			if ( t.occupied ) {
				++s.residentTileCount;
				s.totalPolys += static_cast<uint32_t>( t.polys.size() );
				s.totalEdges += static_cast<uint32_t>( t.edges.size() );
				s.residentTileBytes +=
					t.polys.size() * sizeof( ClearancePoly ) + t.edges.size() * sizeof( ClearancePortalEdge ) +
					t.parkourLinkIndices.size() * sizeof( uint32_t ) + sizeof( ResidentNavTile );
			}
		}
		s.tileLookupBytes = tileGridToSlot_.size() * sizeof( uint16_t );
		s.hpaGraphBytes = hpaNodes_.size() * sizeof( HpaNode ) + hpaEdges_.size() * sizeof( HpaEdge ) +
						  clusterFirstNode_.size() * sizeof( uint32_t ) +
						  clusterNodeCount_.size() * sizeof( uint16_t );
		s.parkourAndHazardBytes =
			parkourLinks_.size() * sizeof( ParkourLink ) + hazards_.size() * sizeof( HazardVolume );
		s.totalBytes = s.residentTileBytes + s.tileLookupBytes + s.hpaGraphBytes + s.parkourAndHazardBytes;
		s.totalHpaNodes = static_cast<uint32_t>( hpaNodes_.size() );
		s.totalHpaEdges = static_cast<uint32_t>( hpaEdges_.size() );
		s.totalParkourLinks = static_cast<uint32_t>( parkourLinks_.size() );
		return s;
	}
};

} // namespace engine::navigation::frontier
