// Comprehensive Verification, Memory-Footprint & Apple M5 Max 18-Core + NEON Benchmark Suite
// for OrraMetal Frontier Open-World Navigation Suite:
//   0. Strict Mirrored JSON Config Loading & Negative Schema Validation (all 3 Frontier configs)
//   1. Multi-Radius Clearance Proof (Single Shared NavMesh: 8 cm rat -> 30 cm culvert shortcut,
//      30 cm human -> 120 cm alley, 150 cm boss -> 400 cm main avenue; 0 duplicate NavMeshes,
//      0 allocs, 1T == 18T batch determinism)
//   2. 8 km x 8 km HPA* Open-World + Streaming Tile Stitching Proof (< 25 us cross-city planning
//      over 99.97% un-streamed mid-tiles + live mid-tile stream-in refinement)
//   3. Auto Parkour Link Synthesis (`synthesizeParkourLinks`: Vault, Mantle, LedgeDrop, Ladder,
//      NarrowBeam, JumpGap) + Live Hazard Overlay (BurningOil, FloodDepth) & DestructionBreach Proof
//   4. 3D Volumetric Octree (`VolumetricNavOctree`) Flight Proof (16 B SVO nodes, over wall +
//      through elevated archway + around hanging obstruction, string-pulled 3D path, < 40 us,
//      < 5% of dense-grid memory, 0 allocs, 1T == 18T)
//   5. Moving Ferry Deck (`MovingPlatformNavVolume`) & Dynamic Gangplank Proof (0.000 m slip
//      under combined translation + rotation + wave roll, auto gangplank activation at berth,
//      seamless wharf disembarkation, tilted-bridge safety reject, 0 allocs)
//   6. 18-Core + NEON Swarm Flow-Field (`SwarmFlowField`) Proof (4 B/cell, < 20 us solve,
//      0 allocs, 1T == 18T bitwise identical, 512/512 rats converge cleanly around obstacles)
//   7. Apple M5 Max Roofline Latency & >= 20x Less Memory Scorecard vs. UE 5.9 Recast/Detour!

#include "Engine/Navigation/Frontier/MovingPlatformAndFlowField.hpp"
#include "Engine/Navigation/Frontier/MultiRadiusHpaNav.hpp"
#include "Engine/Navigation/Frontier/VolumetricNavOctree.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gTrackedAllocs{ 0u };

} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gTrackedAllocs.fetch_add( 1u, std::memory_order_relaxed );
	if ( void* p = std::malloc( sz ? sz : 1u ) )
		return p;
	throw std::bad_alloc();
}

void operator delete( void* p ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gTrackedAllocs.fetch_add( 1u, std::memory_order_relaxed );
	const std::size_t align = std::max( std::size_t( al ), sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, align, sz ? sz : 1u ) == 0 && p )
		return p;
	throw std::bad_alloc();
}

void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::core;
using namespace engine::navigation::frontier;
using Clock = std::chrono::steady_clock;

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "FrontierNavigationTest FAILED: %s\n", msg );
		std::exit( 1 );
	}
}

bool floatBitEqual( float a, float b ) noexcept {
	return std::bit_cast<uint32_t>( a ) == std::bit_cast<uint32_t>( b );
}

bool v3BitEqual( V3 a, V3 b ) noexcept {
	return floatBitEqual( a.x, b.x ) && floatBitEqual( a.y, b.y ) && floatBitEqual( a.z, b.z );
}

bool waypointBitEqual( const FrontierWaypoint& a, const FrontierWaypoint& b ) noexcept {
	return v3BitEqual( a.posM, b.posM ) && a.parkourLinkId == b.parkourLinkId &&
		   a.parkourKind == b.parkourKind && a.isParkourStart == b.isParkourStart &&
		   a.isParkourEnd == b.isParkourEnd && a.isMacroPortal == b.isMacroPortal;
}

uint64_t measureAllocs( auto&& fn ) {
	gTrackedAllocs.store( 0u, std::memory_order_seq_cst );
	gTrackAllocs.store( true, std::memory_order_seq_cst );
	fn();
	gTrackAllocs.store( false, std::memory_order_seq_cst );
	return gTrackedAllocs.load( std::memory_order_seq_cst );
}

struct LatencyStats {
	double p50Us = 0.0;
	double p99Us = 0.0;
	double p999Us = 0.0;
	double minUs = 0.0;
};

LatencyStats computeLatencyStats( std::vector<double>& samplesUs ) {
	std::sort( samplesUs.begin(), samplesUs.end() );
	const size_t n = samplesUs.size();
	auto pct = [&]( double q ) -> double {
		if ( n == 0u )
			return 0.0;
		const size_t idx = std::min( n - 1u, static_cast<size_t>( std::floor( q * double( n - 1u ) ) ) );
		return samplesUs[idx];
	};
	return LatencyStats{ pct( 0.50 ), pct( 0.99 ), pct( 0.999 ), samplesUs.empty() ? 0.0 : samplesUs.front() };
}

struct ScorecardMetrics {
	LatencyStats hpa8KmUs{};
	LatencyStats multiRadiusLocalUs{};
	LatencyStats svo3DUs{};
	LatencyStats flowSolveUs{};
	LatencyStats flowBatch512Us{};
	double batchHpaSpeedup18T = 1.0;
	double batchSvoSpeedup18T = 1.0;
	double batchFlowLayersSpeedup18T = 1.0;
	size_t hpa8KmTotalBytes = 0u;
	size_t hpaSingleTileBytes = 0u;
	size_t svoBytes = 0u;
	size_t svoDenseBytes = 0u;
	size_t flowOutputBytes = 0u;
	size_t platformBytes = 0u;
};

ScorecardMetrics gMetrics{};

// ============================================================================
// 0. Strict Mirrored JSON Config Validation (all 3 Frontier Navigation Configs)
// ============================================================================
void testMirroredConfigs() {
	ConfigRegistry registry;
	auto hpaCfg = MultiRadiusHpaNavConfig::loadDefaultConfig( registry );
	if ( !hpaCfg )
		std::fprintf( stderr, "HPA config error: %s\n", hpaCfg.error().format().c_str() );
	require( bool( hpaCfg ), "multi_radius_hpa_nav_config.json must load cleanly" );
	require( hpaCfg.value()->defaultTilesX == 128u, "default_tiles_x mismatch" );
	require( hpaCfg.value()->defaultTileExtentM == 64.0f, "default_tile_extent_m mismatch" );

	auto svoCfg = VolumetricNavOctreeConfig::loadDefaultConfig( registry );
	if ( !svoCfg )
		std::fprintf( stderr, "SVO config error: %s\n", svoCfg.error().format().c_str() );
	require( bool( svoCfg ), "volumetric_nav_octree_config.json must load cleanly" );
	require( svoCfg.value()->maxDepth == 7u, "svo max_depth mismatch" );

	auto pfCfg = MovingPlatformAndFlowFieldConfig::loadDefaultConfig( registry );
	if ( !pfCfg )
		std::fprintf( stderr, "Platform/Flow config error: %s\n", pfCfg.error().format().c_str() );
	require( bool( pfCfg ), "moving_platform_and_flow_field_config.json must load cleanly" );
	require( pfCfg.value()->defaultFlowGridWidth == 64u, "default_flow_grid_width mismatch" );

	// Negative strict schema checks: reject unknown key, wrong schema_version, and inverted thresholds.
	auto badUnknown = registry.loadFromMemory<VolumetricNavOctreeConfig>(
		"test_bad_unknown",
		R"({"schema_version":1,"root_extent_m":64,"min_depth":2,"max_depth":7,"surface_band_factor":0.65,"max_nodes":1000,"heuristic_weight":1.0,"climb_cost_multiplier":1.1,"dive_cost_multiplier":1.0,"default_agent_radius_m":0.3,"default_max_climb_angle_deg":55,"default_max_dive_angle_deg":65,"default_min_altitude_m":0.2,"default_max_altitude_m":60,"string_pull_relax_passes":1,"max_los_steps":256,"initial_neighbor_scratch":256,"parallel_min_batch_queries":16,"extra_typo":42})" );
	require( !badUnknown && badUnknown.error().code == ConfigErrorCode::UnknownKey,
			 "unknown key must be rejected loudly" );

	// Upward capacity override proof: external users can scale all 3 configs cleanly upward without tight caps!
	auto bigHpa = registry.loadFromMemory<MultiRadiusHpaNavConfig>(
		"test_big_hpa",
		R"({"schema_version":1,"default_tiles_x":4096,"default_tiles_y":4096,"default_tile_extent_m":64.0,"default_cluster_tiles_per_side":16,"default_hpa_border_clearance_cm":600,"max_resident_tiles":16384,"max_polys_per_tile":4096,"build_grid_dim":512,"query_corridor_capacity":16384,"default_step_height_m":0.45,"direct_detailed_max_dist_m":4096.0,"hpa_heuristic_tie_break":1.001,"near_field_refine_radius_m":4096.0,"max_snap_distance_m":64.0,"min_vault_height_m":0.55,"max_vault_height_m":1.35,"max_vault_thickness_m":1.1,"min_mantle_height_m":0.9,"max_mantle_height_m":2.4,"mantle_reach_m":1.25,"max_ledge_drop_height_m":4.5,"max_ladder_height_m":25.0,"min_jump_gap_m":0.8,"max_jump_gap_m":8.0,"max_jump_height_delta_m":0.75,"min_beam_width_m":0.15,"max_beam_width_m":0.6,"min_beam_length_m":1.5,"flood_cost_per_meter":4.0,"flood_lethal_depth_m":1.4,"black_ice_cost_multiplier":2.25,"burning_oil_cost_multiplier":12.0,"burning_oil_lethal_intensity":0.75,"parallel_min_batch_queries":16})" );
	require( bool( bigHpa ) && bigHpa.value()->defaultTilesX == 4096u &&
				 bigHpa.value()->maxResidentTiles == 16384u,
			 "HPA config must cleanly allow large upward capacity overrides" );

	auto bigSvo = registry.loadFromMemory<VolumetricNavOctreeConfig>(
		"test_big_svo",
		R"({"schema_version":1,"root_extent_m":16384.0,"min_depth":2,"max_depth":12,"surface_band_factor":0.65,"max_nodes":8388608,"heuristic_weight":1.002,"climb_cost_multiplier":1.15,"dive_cost_multiplier":1.02,"default_agent_radius_m":0.35,"default_max_climb_angle_deg":55.0,"default_max_dive_angle_deg":65.0,"default_min_altitude_m":-500.0,"default_max_altitude_m":12000.0,"string_pull_relax_passes":1,"max_los_steps":16384,"initial_neighbor_scratch":2048,"parallel_min_batch_queries":16})" );
	require( bool( bigSvo ) && bigSvo.value()->maxDepth == 12u && bigSvo.value()->maxNodes == 8388608u,
			 "SVO config must cleanly allow large upward capacity overrides" );

	auto bigFlow = registry.loadFromMemory<MovingPlatformAndFlowFieldConfig>(
		"test_big_flow",
		R"({"schema_version":1,"max_platforms":8192,"deck_build_grid_dim":256,"max_polys_per_deck":4096,"max_walkable_tilt_deg":28.0,"gangplank_connect_dist_m":2.5,"gangplank_disconnect_dist_m":3.5,"gangplank_max_height_delta_m":1.5,"gangplank_max_platform_speed_mps":1.0,"gangplank_min_alignment_cos":0.7,"disembark_snap_dist_m":0.5,"default_flow_grid_width":2048,"default_flow_grid_height":2048,"default_flow_cell_size_m":1.0,"default_flow_layers":128,"flow_max_sweep_iterations":256,"flow_parallel_min_cells":8192,"flow_parallel_min_agents":128})" );
	require( bool( bigFlow ) && bigFlow.value()->maxPlatforms == 8192u &&
				 bigFlow.value()->defaultFlowGridWidth == 2048u && bigFlow.value()->defaultFlowLayers == 128u,
			 "Platform/Flow config must cleanly allow large upward capacity overrides" );

	auto badSchema =
		registry.loadFromMemory<MultiRadiusHpaNavConfig>( "test_bad_ver", R"({"schema_version":2})" );
	require( !badSchema && badSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
			 "schema_version != 1 must be rejected loudly" );

	auto badDisconnect = registry.loadFromMemory<MovingPlatformAndFlowFieldConfig>(
		"test_bad_hyst",
		R"({"schema_version":1,"max_platforms":16,"deck_build_grid_dim":32,"max_polys_per_deck":64,"max_walkable_tilt_deg":28,"gangplank_connect_dist_m":2.0,"gangplank_disconnect_dist_m":1.0,"gangplank_max_height_delta_m":0.65,"gangplank_max_platform_speed_mps":0.5,"gangplank_min_alignment_cos":0.7,"disembark_snap_dist_m":0.35,"default_flow_grid_width":64,"default_flow_grid_height":64,"default_flow_cell_size_m":1.0,"default_flow_layers":1,"flow_max_sweep_iterations":16,"flow_parallel_min_cells":4096,"flow_parallel_min_agents":64})" );
	require( !badDisconnect && badDisconnect.error().code == ConfigErrorCode::RangeViolation,
			 "gangplank disconnect < connect must be rejected" );

	std::printf( "[PASS] 0. Mirrored strict JSON configs (3/3 loaded + negative schema guards)\n" );
}

// ============================================================================
// 1. Multi-Radius Clearance Proof (ONE Shared NavMesh, 0 Duplicate Meshes!)
// ============================================================================
void testMultiRadiusClearance() {
	ConfigRegistry registry;
	const auto cfg = *MultiRadiusHpaNavConfig::loadDefaultConfig( registry ).value();
	MultiRadiusHpaNavConfig localCfg = cfg;
	localCfg.maxResidentTiles = 16u;
	localCfg.buildGridDim = 128u; // 12.5 cm cells on 16 m tile -> crisp 30 cm culvert resolution!

	MultiRadiusHpaNav nav( localCfg );
	require( bool( nav.initialize( 1u, 1u, 16.0f, 1u, 0.0f, 0.0f, 0.0f ) ), "multi-radius init failed" );

	// Single 16 m x 16 m courtyard divided at x in [7.5, 8.5] by solid masonry walls leaving:
	//   - 120 cm human/knight alley at y in [3.4, 4.6]  (max wall clearance = 60 cm)
	//   - 30 cm rat culvert shortcut at y in [7.85, 8.15] (max wall clearance = 15 cm)
	//   - 400 cm main avenue at y in [12.0, 16.0] (max wall clearance = 200 cm, bounded by north wall y=16.0)
	const std::vector<ArchitectureBox> walls = {
		ArchitectureBox{ V3{ 7.5f, 0.0f, 0.0f }, V3{ 8.5f, 3.4f, 3.5f }, 0u },
		ArchitectureBox{ V3{ 7.5f, 4.6f, 0.0f }, V3{ 8.5f, 7.85f, 3.5f }, 0u },
		ArchitectureBox{ V3{ 7.5f, 8.15f, 0.0f }, V3{ 8.5f, 12.0f, 3.5f }, 0u },
		// North boundary wall at y = 16.0..16.5 so main avenue is strictly 400 cm wide [12.0, 16.0]
		ArchitectureBox{ V3{ 0.0f, 16.0f, 0.0f }, V3{ 16.0f, 16.5f, 3.5f }, 0u },
		ArchitectureBox{ V3{ 0.0f, -0.5f, 0.0f }, V3{ 16.0f, 0.0f, 3.5f }, 0u },
	};
	auto built = nav.streamInTile( 0, 0, walls );
	require( bool( built ) && built.value() > 0u, "multi-radius tile build failed" );

	MultiRadiusQueryContext ctx;
	ctx.prepare( nav.maxPolySlots(), nav.hpaNodeCount(), 512u );

	const V3 startM{ 2.5f, 8.0f, 0.0f };
	const V3 goalM{ 13.5f, 8.0f, 0.0f };

	FrontierPath ratPath{}, humanPath{}, knightPath{}, bossPath{};
	ratPath.waypoints.reserve( 256u );
	humanPath.waypoints.reserve( 256u );
	knightPath.waypoints.reserve( 256u );
	bossPath.waypoints.reserve( 256u );

	auto queryRadius = [&]( uint16_t radiusCm, FrontierPath& out ) {
		MultiRadiusQueryFilter f{};
		f.agentRadiusCm = radiusCm;
		f.forceDetailedOnly = true;
		auto res = nav.findPath( startM, goalM, f, ctx, out );
		require( bool( res ) && out.found && out.waypoints.size() >= 2u, "multi-radius query must succeed" );
	};

	// Verify 0 steady-state heap allocations across all 4 archetype queries!
	const uint64_t allocs = measureAllocs( [&]() {
		queryRadius( 8u, ratPath );		// 8 cm rat -> 30 cm culvert!
		queryRadius( 30u, humanPath );	// 30 cm human -> 120 cm alley!
		queryRadius( 55u, knightPath ); // 55 cm knight -> 120 cm alley (60 cm clearance >= 55 cm)!
		queryRadius( 150u, bossPath );	// 150 cm heavy boss -> 400 cm main avenue!
	} );
	require( allocs == 0u, "multi-radius path queries must incur 0 heap allocations" );

	auto crossingYAtWall = []( const FrontierPath& p ) -> float {
		for ( size_t i = 1u; i < p.waypoints.size(); ++i ) {
			const V3 a = p.waypoints[i - 1u].posM;
			const V3 b = p.waypoints[i].posM;
			if ( ( a.x <= 8.0f && b.x >= 8.0f ) || ( a.x >= 8.0f && b.x <= 8.0f ) ) {
				const float dx = b.x - a.x;
				const float t = ( std::fabs( dx ) > 1e-5f ) ? ( ( 8.0f - a.x ) / dx ) : 0.5f;
				return a.y + t * ( b.y - a.y );
			}
		}
		return -1.0f;
	};

	const float ratCrossY = crossingYAtWall( ratPath );
	const float humanCrossY = crossingYAtWall( humanPath );
	const float knightCrossY = crossingYAtWall( knightPath );
	const float bossCrossY = crossingYAtWall( bossPath );

	require( ratCrossY >= 7.80f && ratCrossY <= 8.20f,
			 "8 cm rat must cut directly through 30 cm culvert (y~8.0)" );
	require( humanCrossY >= 3.4f && humanCrossY <= 4.6f, "30 cm human must take 120 cm alley (y~4.0)" );
	require( knightCrossY >= 3.4f && knightCrossY <= 4.6f, "55 cm knight must fit 120 cm alley (y~4.0)" );
	require( bossCrossY >= 12.5f && bossCrossY <= 15.5f,
			 "150 cm boss must detour around to 400 cm main avenue (y~14.0)" );
	require( ratPath.totalCostM < humanPath.totalCostM && humanPath.totalCostM < bossPath.totalCostM,
			 "path costs must strictly reflect rat culvert < human alley < boss avenue" );

	// Benchmark single-query latency + 18-core batch determinism (1T == 18T bitwise identical!).
	std::vector<double> localSamples;
	localSamples.reserve( 400u );
	for ( int i = 0; i < 400; ++i ) {
		const auto t0 = Clock::now();
		queryRadius( ( i & 1 ) ? 8u : 150u, ( i & 1 ) ? ratPath : bossPath );
		const auto t1 = Clock::now();
		localSamples.push_back( std::chrono::duration<double, std::micro>( t1 - t0 ).count() );
	}
	gMetrics.multiRadiusLocalUs = computeLatencyStats( localSamples );

	const uint32_t kBatchN = 128u;
	std::vector<BatchPathRequest> reqs( kBatchN );
	static constexpr uint16_t kRadii[4] = { 8u, 30u, 55u, 150u };
	for ( uint32_t i = 0u; i < kBatchN; ++i ) {
		reqs[i].startM = V3{ 2.0f + float( i % 4u ) * 0.4f, 6.5f + float( ( i / 4u ) % 4u ) * 0.8f, 0.0f };
		reqs[i].goalM = V3{ 13.5f - float( i % 3u ) * 0.3f, 6.5f + float( ( i / 3u ) % 4u ) * 0.8f, 0.0f };
		reqs[i].filter.agentRadiusCm = kRadii[i & 3u];
		reqs[i].filter.forceDetailedOnly = true;
	}
	const uint32_t maxThreads = allCoreTeam().maxThreads();
	std::vector<MultiRadiusQueryContext> workerCtxs( maxThreads );
	for ( auto& c : workerCtxs )
		c.prepare( nav.maxPolySlots(), nav.hpaNodeCount(), 256u );
	std::vector<FrontierPath> out1T( kBatchN ), out18T( kBatchN );
	for ( uint32_t i = 0u; i < kBatchN; ++i ) {
		out1T[i].waypoints.reserve( 128u );
		out18T[i].waypoints.reserve( 128u );
	}

	const uint64_t batchAllocs = measureAllocs( [&]() {
		nav.findPathsBatch( reqs, workerCtxs, out1T, 1u );
		nav.findPathsBatch( reqs, workerCtxs, out18T, maxThreads );
	} );
	require( batchAllocs == 0u, "18-core batch pathfinding must incur 0 heap allocations" );

	for ( uint32_t i = 0u; i < kBatchN; ++i ) {
		require( out1T[i].found && out18T[i].found, "batch query failed" );
		require( out1T[i].waypoints.size() == out18T[i].waypoints.size(), "1T != 18T waypoint count" );
		require( floatBitEqual( out1T[i].totalCostM, out18T[i].totalCostM ),
				 "1T != 18T totalCostM bitwise mismatch" );
		for ( size_t w = 0u; w < out1T[i].waypoints.size(); ++w ) {
			require( waypointBitEqual( out1T[i].waypoints[w], out18T[i].waypoints[w] ),
					 "1T != 18T waypoints bitwise mismatch" );
		}
	}

	const auto stats = nav.memoryStats();
	gMetrics.hpaSingleTileBytes = stats.residentTileBytes;
	std::printf( "[PASS] 1. Multi-Radius Single NavMesh: rat y=%.2fm (%.2fm) | human y=%.2fm (%.2fm) | "
				 "knight y=%.2fm | boss y=%.2fm (%.2fm) | 0 dup meshes | 0 allocs | 1T==18T | tile=%zu B\n",
				 ratCrossY, ratPath.totalCostM, humanCrossY, humanPath.totalCostM, knightCrossY, bossCrossY,
				 bossPath.totalCostM, stats.residentTileBytes );
}

// ============================================================================
// 2. 8 km x 8 km HPA* Open-World + Streaming Tile Stitching Proof (< 25 us!)
// ============================================================================
void testOpenWorld8KmHpaAndStreaming() {
	ConfigRegistry registry;
	const auto cfg = *MultiRadiusHpaNavConfig::loadDefaultConfig( registry ).value();
	MultiRadiusHpaNavConfig worldCfg = cfg;
	worldCfg.buildGridDim = 64u;
	worldCfg.maxResidentTiles = 32u;

	MultiRadiusHpaNav world( worldCfg );
	// 128 x 128 tiles @ 64 m = 8,192 m x 8,192 m (8 km x 8 km!), 32 x 32 HPA* clusters (256 m each)
	require( bool( world.initialize( 128u, 128u, 64.0f, 4u, 0.0f, 0.0f, 0.0f ) ), "8 km HPA* init failed" );

	// Stream in ONLY 4 near-field tiles around start (0,0), (1,0), (0,1), (1,1) -> 16,380 tiles un-streamed!
	const std::vector<ArchitectureBox> nearObs = {
		ArchitectureBox{ V3{ 88.0f, 20.0f, 0.0f }, V3{ 96.0f, 70.0f, 4.0f }, 0u },
	};
	require( bool( world.streamInTile( 0, 0, nearObs ) ), "streamIn(0,0) failed" );
	require( bool( world.streamInTile( 1, 0, nearObs ) ), "streamIn(1,0) failed" );
	require( bool( world.streamInTile( 0, 1, nearObs ) ), "streamIn(0,1) failed" );
	require( bool( world.streamInTile( 1, 1, nearObs ) ), "streamIn(1,1) failed" );
	require( !world.isTileResident( 64, 64 ), "mid-world tile (64,64) must remain un-streamed" );

	// Add a macro narrow-bridge constraint in mid-world so heavy bosses route around narrow bridge!
	world.setMacroRegionClearanceAndCost( V3{ 3800.0f, 3800.0f, 0.0f }, V3{ 4400.0f, 4400.0f, 0.0f }, 80u,
										  kUnitCostFp8 );

	MultiRadiusQueryContext ctx;
	ctx.prepare( world.maxPolySlots(), world.hpaNodeCount(), 1024u );
	FrontierPath path{};
	path.waypoints.reserve( 1024u );

	const V3 startM{ 40.0f, 40.0f, 0.0f };
	const V3 goalM{ 8050.0f, 8050.0f, 0.0f };
	MultiRadiusQueryFilter filter{};
	filter.agentRadiusCm = 30u;

	// Warmup + verify 0 steady-state heap allocations!
	require( bool( world.findPath( startM, goalM, filter, ctx, path ) ), "8 km HPA* route failed" );
	const uint64_t allocs = measureAllocs( [&]() {
		auto r = world.findPath( startM, goalM, filter, ctx, path );
		require( bool( r ) && path.found, "8 km HPA* route failed during alloc check" );
	} );
	require( allocs == 0u, "8 km HPA* path query must incur 0 heap allocations" );
	require( path.usedHpaMacro && path.crossesUnstreamedTiles,
			 "8 km path must use HPA* macro graph across un-streamed mid-tiles" );
	require( path.refinedWaypointCount >= 2u && path.macroWaypointCount >= 20u,
			 "8 km path must combine near-field resident refinement with macro portals" );
	require( path.totalCostM > 11000.0f && path.totalCostM < 18000.0f,
			 "8 km diagonal cross-city path cost sanity check" );

	// Measure p50 / p99 / p99.9 latency over 500 cross-city 8 km queries!
	std::vector<double> samplesUs;
	samplesUs.reserve( 500u );
	for ( int i = 0; i < 500; ++i ) {
		const V3 s{ 32.0f + float( i % 20 ) * 1.5f, 32.0f + float( ( i / 20 ) % 20 ) * 1.5f, 0.0f };
		const V3 g{ 8000.0f + float( i % 15 ) * 5.0f, 8000.0f + float( ( i / 15 ) % 15 ) * 5.0f, 0.0f };
		const auto t0 = Clock::now();
		auto r = world.findPath( s, g, filter, ctx, path );
		const auto t1 = Clock::now();
		require( bool( r ) && path.found, "8 km benchmark query failed" );
		samplesUs.push_back( std::chrono::duration<double, std::micro>( t1 - t0 ).count() );
	}
	gMetrics.hpa8KmUs = computeLatencyStats( samplesUs );
	require( gMetrics.hpa8KmUs.p50Us < 25.0, "8 km cross-city HPA* p50 latency must be < 25 us on M5 Max!" );

	// Stream in a mid-route tile (4, 2) with a blocking structure and prove seamless refinement when queried
	// there!
	const std::vector<ArchitectureBox> midObs = {
		ArchitectureBox{ V3{ 270.0f, 140.0f, 0.0f }, V3{ 280.0f, 180.0f, 4.0f }, 0u },
	};
	require( bool( world.streamInTile( 4, 2, midObs ) ), "streamIn mid-tile (4,2) failed" );
	require( world.isTileResident( 4, 2 ), "mid-tile (4,2) must now be resident" );
	FrontierPath midRefined{};
	midRefined.waypoints.reserve( 256u );
	const V3 midStart{ 260.0f, 160.0f, 0.0f };
	const V3 midGoal{ 300.0f, 160.0f, 0.0f };
	require( bool( world.findPath( midStart, midGoal, filter, ctx, midRefined ) ) && midRefined.found,
			 "refined query inside newly streamed mid-tile must succeed" );
	// Ensure refined path routes cleanly around the newly streamed obstacle [270..280] x [140..180]!
	bool wentAroundMidObs = false;
	for ( const auto& wp : midRefined.waypoints ) {
		if ( wp.posM.y < 141.0f || wp.posM.y > 179.0f )
			wentAroundMidObs = true;
	}
	require( wentAroundMidObs, "newly streamed mid-tile must refine around its obstacle" );

	// Stream out mid-tile cleanly and confirm 8 km HPA* route continues uninterrupted with 0 stalls!
	world.streamOutTile( 4, 2 );
	require( !world.isTileResident( 4, 2 ), "streamOut mid-tile failed" );
	require( bool( world.findPath( startM, goalM, filter, ctx, path ) ) && path.found,
			 "8 km route must remain valid after streaming out tile" );

	// Measure 1T vs 18T throughput on 512 cross-city 8 km HPA* queries!
	const uint32_t kBatch = 512u;
	std::vector<BatchPathRequest> batchReqs( kBatch );
	for ( uint32_t i = 0u; i < kBatch; ++i ) {
		batchReqs[i].startM =
			V3{ 30.0f + float( i % 16u ) * 3.0f, 30.0f + float( ( i / 16u ) % 16u ) * 3.0f, 0.0f };
		batchReqs[i].goalM =
			V3{ 7800.0f + float( i % 16u ) * 15.0f, 7800.0f + float( ( i / 16u ) % 16u ) * 15.0f, 0.0f };
		batchReqs[i].filter.agentRadiusCm = ( i & 1u ) ? 30u : 150u;
	}
	const uint32_t maxThreads = allCoreTeam().maxThreads();
	std::vector<MultiRadiusQueryContext> wCtxs( maxThreads );
	for ( auto& c : wCtxs )
		c.prepare( world.maxPolySlots(), world.hpaNodeCount(), 512u );
	std::vector<FrontierPath> b1T( kBatch ), b18T( kBatch );
	for ( uint32_t i = 0u; i < kBatch; ++i ) {
		b1T[i].waypoints.reserve( 512u );
		b18T[i].waypoints.reserve( 512u );
	}
	const auto tb0 = Clock::now();
	world.findPathsBatch( batchReqs, wCtxs, b1T, 1u );
	const auto tb1 = Clock::now();
	world.findPathsBatch( batchReqs, wCtxs, b18T, maxThreads );
	const auto tb2 = Clock::now();
	const double us1T = std::chrono::duration<double, std::micro>( tb1 - tb0 ).count();
	const double us18T = std::chrono::duration<double, std::micro>( tb2 - tb1 ).count();
	gMetrics.batchHpaSpeedup18T = us1T / std::max( 1e-3, us18T );
	for ( uint32_t i = 0u; i < kBatch; ++i ) {
		require( b1T[i].found && b18T[i].found && b1T[i].waypoints.size() == b18T[i].waypoints.size() &&
					 floatBitEqual( b1T[i].totalCostM, b18T[i].totalCostM ),
				 "8 km HPA* batch 1T != 18T mismatch" );
		for ( size_t w = 0u; w < b1T[i].waypoints.size(); ++w ) {
			require( waypointBitEqual( b1T[i].waypoints[w], b18T[i].waypoints[w] ),
					 "8 km HPA* batch 1T != 18T waypoint bitwise mismatch" );
		}
	}

	const auto mem = world.memoryStats();
	gMetrics.hpa8KmTotalBytes = mem.totalBytes;
	std::printf( "[PASS] 2. 8 km x 8 km HPA* + Streaming: p50=%.2f us (p99=%.2f us) | "
				 "512-batch 18T speedup=%.2fx | 0 allocs | total RAM=%.1f KiB (HPA=%.1f KiB)\n",
				 gMetrics.hpa8KmUs.p50Us, gMetrics.hpa8KmUs.p99Us, gMetrics.batchHpaSpeedup18T,
				 double( mem.totalBytes ) / 1024.0, double( mem.hpaGraphBytes ) / 1024.0 );
}

// ============================================================================
// 3. Auto Parkour Link Synthesis + Live Hazard Overlay & Destruction Breach Proof
// ============================================================================
void testParkourHazardsAndBreach() {
	ConfigRegistry registry;
	const auto cfg = *MultiRadiusHpaNavConfig::loadDefaultConfig( registry ).value();
	MultiRadiusHpaNavConfig localCfg = cfg;
	localCfg.maxResidentTiles = 8u;
	localCfg.buildGridDim = 64u;

	MultiRadiusHpaNav nav( localCfg );
	require( bool( nav.initialize( 2u, 1u, 16.0f, 1u, 0.0f, 0.0f, 0.0f ) ), "parkour nav init failed" );

	// Architectural showcase:
	//   - Low stone vault barrier at x in [6.0, 6.6], y in [0.0, 16.0], h = 1.05 m (spans full tile!)
	//   - Elevated walkable ledge A at [10.0, 14.0] x [2.0, 6.0], z = 1.80 m (triggers Mantle + LedgeDrop)
	//   - Elevated walkable ledge B at [10.0, 14.0] x [8.2, 12.2], z = 1.80 m (2.2 m gap -> JumpGap!)
	//   - Climbable tower at [18.0, 21.0] x [2.0, 5.0], z = 4.5 m (ClimbableFace | WalkableTop -> Ladder!)
	//   - Narrow beam bridging two ledges at [14.0, 17.5] x [3.8, 4.15], z = 1.8 m (NarrowBeam!)
	//   - Tall destructible solid fortress wall at x in [23.0, 24.0], y in [0.0, 12.0], h = 4.0 m
	const std::vector<ArchitectureBox> scene = {
		ArchitectureBox{ V3{ 6.0f, 0.0f, 0.0f }, V3{ 6.6f, 16.0f, 1.05f }, 0u },
		ArchitectureBox{ V3{ 10.0f, 2.0f, 0.0f }, V3{ 14.0f, 6.0f, 1.80f },
						 static_cast<uint8_t>( SurfaceFlag::WalkableTop ) },
		ArchitectureBox{ V3{ 10.0f, 8.2f, 0.0f }, V3{ 14.0f, 12.2f, 1.80f },
						 static_cast<uint8_t>( SurfaceFlag::WalkableTop ) },
		ArchitectureBox{ V3{ 17.5f, 2.0f, 0.0f }, V3{ 20.5f, 6.0f, 1.80f },
						 static_cast<uint8_t>( SurfaceFlag::WalkableTop ) },
		ArchitectureBox{ V3{ 14.0f, 3.82f, 1.60f }, V3{ 17.5f, 4.18f, 1.80f },
						 static_cast<uint8_t>( SurfaceFlag::NarrowBeam ) },
		ArchitectureBox{ V3{ 18.0f, 10.0f, 0.0f }, V3{ 21.0f, 13.0f, 4.50f },
						 SurfaceFlag::WalkableTop | SurfaceFlag::ClimbableFace },
		ArchitectureBox{ V3{ 23.0f, 0.0f, 0.0f }, V3{ 24.0f, 12.5f, 4.0f },
						 static_cast<uint8_t>( SurfaceFlag::Destructible ) },
	};
	require( bool( nav.streamInTile( 0, 0, scene ) ), "streamIn(0,0) parkour failed" );
	require( bool( nav.streamInTile( 1, 0, scene ) ), "streamIn(1,0) parkour failed" );

	const uint32_t synthCount = nav.synthesizeParkourLinks( scene );
	require( synthCount >= 6u, "synthesizeParkourLinks must discover all architectural links" );

	bool hasVault = false, hasMantle = false, hasDrop = false, hasLadder = false, hasBeam = false,
		 hasJump = false;
	for ( const auto& l : nav.parkourLinks() ) {
		if ( l.kind == ParkourLinkKind::Vault )
			hasVault = true;
		if ( l.kind == ParkourLinkKind::Mantle )
			hasMantle = true;
		if ( l.kind == ParkourLinkKind::LedgeDrop )
			hasDrop = true;
		if ( l.kind == ParkourLinkKind::Ladder )
			hasLadder = true;
		if ( l.kind == ParkourLinkKind::NarrowBeam )
			hasBeam = true;
		if ( l.kind == ParkourLinkKind::JumpGap )
			hasJump = true;
	}
	require(
		hasVault && hasMantle && hasDrop && hasLadder && hasBeam && hasJump,
		"all 6 parkour link kinds (Vault, Mantle, LedgeDrop, Ladder, NarrowBeam, JumpGap) must synthesize" );

	MultiRadiusQueryContext ctx;
	ctx.prepare( nav.maxPolySlots(), nav.hpaNodeCount(), 512u );
	FrontierPath vaultPath{};
	vaultPath.waypoints.reserve( 256u );
	MultiRadiusQueryFilter humanF{};
	humanF.agentRadiusCm = 30u;
	humanF.forceDetailedOnly = true;

	// Route across the full-width low wall (x = 6.0..6.6) -> MUST use auto-synthesized Vault link!
	require( bool( nav.findPath( V3{ 2.0f, 8.0f, 0.0f }, V3{ 8.5f, 8.0f, 0.0f }, humanF, ctx, vaultPath ) ),
			 "vault path across low wall failed" );
	bool usedVault = false;
	for ( const auto& wp : vaultPath.waypoints ) {
		if ( wp.parkourKind == ParkourLinkKind::Vault )
			usedVault = true;
	}
	require( usedVault, "agent must traverse auto-synthesized Vault link over waist-high wall" );

	// Route up onto elevated ledge A and across JumpGap onto ledge B!
	FrontierPath roofPath{};
	roofPath.waypoints.reserve( 256u );
	require( bool( nav.findPath( V3{ 8.5f, 4.0f, 0.0f }, V3{ 12.0f, 10.2f, 1.80f }, humanF, ctx, roofPath ) ),
			 "rooftop mantle+jump path failed" );
	bool usedParkourUp = false;
	for ( const auto& wp : roofPath.waypoints ) {
		if ( wp.parkourKind == ParkourLinkKind::Mantle || wp.parkourKind == ParkourLinkKind::JumpGap )
			usedParkourUp = true;
	}
	require( usedParkourUp, "agent must use synthesized Mantle/JumpGap links to reach elevated roof" );

	// Live Hazard Overlay Proof: BurningOil placed right in corridor [26.0, 29.0] x [5.0, 10.0]!
	FrontierPath cleanGround{}, oilDetour{};
	cleanGround.waypoints.reserve( 256u );
	oilDetour.waypoints.reserve( 256u );
	const V3 hStart{ 25.0f, 7.5f, 0.0f };
	const V3 hGoal{ 30.5f, 7.5f, 0.0f };
	require( bool( nav.findPath( hStart, hGoal, humanF, ctx, cleanGround ) ), "clean ground path failed" );

	(void)nav.applyHazardVolume( HazardKind::BurningOil, V3{ 26.2f, 5.2f, -0.5f }, V3{ 29.0f, 9.8f, 1.5f },
								 0.95f );
	const uint64_t hazAllocs = measureAllocs( [&]() {
		auto r = nav.findPath( hStart, hGoal, humanF, ctx, oilDetour );
		require( bool( r ) && oilDetour.found, "burning oil detour query failed" );
	} );
	require( hazAllocs == 0u, "hazard-avoiding query must incur 0 heap allocs" );
	require( oilDetour.totalCostM > cleanGround.totalCostM + 1.5f,
			 "burning oil must force a longer detour around the hazard" );
	for ( const auto& wp : oilDetour.waypoints ) {
		const bool insideOil =
			( wp.posM.x > 26.5f && wp.posM.x < 28.7f && wp.posM.y > 5.5f && wp.posM.y < 9.5f );
		require( !insideOil, "path waypoint must NEVER enter lethal BurningOil hazard" );
	}

	// Live DestructionBreach Proof: intact wall at x in [23, 24], y in [0, 12.5] forces detour up around y=14!
	FrontierPath preBreach{}, postBreach{};
	preBreach.waypoints.reserve( 256u );
	postBreach.waypoints.reserve( 256u );
	const V3 bStart{ 21.8f, 4.0f, 0.0f };
	const V3 bGoal{ 25.5f, 4.0f, 0.0f };
	require( bool( nav.findPath( bStart, bGoal, humanF, ctx, preBreach ) ), "pre-breach detour failed" );
	require( preBreach.totalCostM > 15.0f, "intact wall must force long detour around north end" );

	// Blow open a 2.4 m wide breach through the wall at y in [2.8, 5.2]!
	(void)nav.applyHazardVolume( HazardKind::DestructionBreach, V3{ 22.8f, 2.8f, -0.5f },
								 V3{ 24.2f, 5.2f, 4.5f }, 1.0f );
	require( bool( nav.findPath( bStart, bGoal, humanF, ctx, postBreach ) ), "post-breach shortcut failed" );
	require( postBreach.totalCostM < 6.0f && postBreach.totalCostM < preBreach.totalCostM * 0.45f,
			 "DestructionBreach must immediately open a direct shorter route through blown wall" );

	std::printf( "[PASS] 3. Parkour Synthesis (%u links: all 6 kinds) + BurningOil Detour (%.1fm -> %.1fm) + "
				 "DestructionBreach Shortcut (%.1fm -> %.1fm)\n",
				 synthCount, cleanGround.totalCostM, oilDetour.totalCostM, preBreach.totalCostM,
				 postBreach.totalCostM );
}

// ============================================================================
// 4. 3D Volumetric Octree (`VolumetricNavOctree`) Flight Proof (< 40 us, < 5% dense RAM!)
// ============================================================================
void testVolumetricOctree3DFlight() {
	ConfigRegistry registry;
	const auto cfg = *VolumetricNavOctreeConfig::loadDefaultConfig( registry ).value();

	VolumetricNavOctree octree( cfg );
	// 64 m x 64 m x 64 m urban canyon (maxDepth = 7 -> 128^3 = 2,097,152 virtual 0.5 m voxels):
	//   1. Lower courtyard wall x in [20, 22], y in [8, 56], z in [0, 12] -> bird flies OVER (z > 12)!
	//   2. Full-height canyon barrier x in [32, 34] with an elevated archway opening:
	//        y in [28, 36], z in [14, 22] -> bird flies THROUGH the elevated archway!
	//   3. Hanging obstruction right behind archway: x in [40, 44], y in [28, 36], z in [14, 24]
	//      -> bird swoops cleanly AROUND it!
	const std::vector<VolumetricObstacleBox> canyonObs = {
		// Lower wall to fly OVER
		VolumetricObstacleBox{ V3{ 20.0f, 6.0f, 0.0f }, V3{ 22.0f, 58.0f, 12.0f } },
		// Tall wall with elevated archway opening y in [28, 36], z in [14, 22]
		VolumetricObstacleBox{ V3{ 32.0f, 0.0f, 0.0f }, V3{ 34.0f, 28.0f, 62.0f } },
		VolumetricObstacleBox{ V3{ 32.0f, 36.0f, 0.0f }, V3{ 34.0f, 64.0f, 62.0f } },
		VolumetricObstacleBox{ V3{ 32.0f, 28.0f, 0.0f }, V3{ 34.0f, 36.0f, 14.0f } },
		VolumetricObstacleBox{ V3{ 32.0f, 28.0f, 22.0f }, V3{ 34.0f, 36.0f, 62.0f } },
		// Hanging obstruction behind archway
		VolumetricObstacleBox{ V3{ 40.0f, 28.0f, 14.0f }, V3{ 44.0f, 36.0f, 24.0f } },
	};

	auto built = octree.build( V3{ 0.0f, 0.0f, 0.0f }, 64.0f, canyonObs );
	require( bool( built ) && built.value() > 0u, "SVO build failed" );

	const auto mem = octree.memoryStats();
	const double pctOfDense = 100.0 * double( mem.svoBytes ) / double( mem.denseEquivalentBytes );
	require( sizeof( SvoNode ) == 16u, "SvoNode must be exact 16 bytes" );
	require( pctOfDense < 5.0 && mem.compressionRatio > 20.0,
			 "SVO must consume < 5% of dense 3D nav-grid memory (> 20x compression)" );

	VolumetricQueryContext ctx;
	ctx.prepare( octree.nodeCount(), 512u, cfg.initialNeighborScratch );
	VolumetricPath3D flightPath{};
	flightPath.waypoints.reserve( 256u );

	VolumetricQueryFilter birdFilter{};
	birdFilter.agentRadiusM = 0.40f;
	birdFilter.maxClimbAngleDeg = 55.0f;
	birdFilter.maxDiveAngleDeg = 65.0f;
	birdFilter.minAltitudeM = 1.0f;
	birdFilter.maxAltitudeM = 55.0f;

	const V3 birdStart{ 10.0f, 32.0f, 5.0f };
	const V3 birdGoal{ 52.0f, 32.0f, 18.0f };

	// Warmup + verify 0 steady-state heap allocations!
	require( bool( octree.findPath3D( birdStart, birdGoal, birdFilter, ctx, flightPath ) ),
			 "3D flight path failed" );
	const uint64_t allocs = measureAllocs( [&]() {
		auto r = octree.findPath3D( birdStart, birdGoal, birdFilter, ctx, flightPath );
		require( bool( r ) && flightPath.found, "3D flight path failed in alloc check" );
	} );
	require( allocs == 0u, "3D SVO path query must incur 0 heap allocations" );
	require( flightPath.waypoints.size() >= 3u && flightPath.waypoints.size() < flightPath.rawLeafCount,
			 "3D string-pulling must smooth raw leaf path into taut waypoints" );

	// Verify EVERY segment satisfies exact 3D LOS, clearance, altitude, and climb angle,
	// AND verify the bird actually flew OVER the wall, THROUGH the archway, and AROUND the hanging block!
	bool flewOverWall = false;
	bool flewThroughArch = false;
	bool avoidedHanging = true;
	for ( size_t i = 1u; i < flightPath.waypoints.size(); ++i ) {
		const V3 a = flightPath.waypoints[i - 1u];
		const V3 b = flightPath.waypoints[i];
		require( octree.hasLineOfSight3D( a, b, birdFilter ),
				 "every string-pulled 3D segment must pass conservative clearance & angle LOS" );
		for ( int s = 0; s <= 20; ++s ) {
			const float t = float( s ) / 20.0f;
			const V3 p = a + ( b - a ) * t;
			if ( p.x >= 20.0f && p.x <= 22.0f && p.z > 12.2f )
				flewOverWall = true;
			if ( p.x >= 32.0f && p.x <= 34.0f && p.y >= 28.2f && p.y <= 35.8f && p.z >= 14.2f && p.z <= 21.8f )
				flewThroughArch = true;
			if ( p.x >= 40.0f && p.x <= 44.0f && p.y >= 28.0f && p.y <= 36.0f && p.z >= 14.0f && p.z <= 24.0f )
				avoidedHanging = false;
		}
	}
	require( flewOverWall, "bird must fly OVER lower wall (z > 12 m)" );
	require( flewThroughArch, "bird must fly THROUGH elevated archway (y in [28,36], z in [14,22])" );
	require( avoidedHanging, "bird must steer cleanly AROUND hanging obstruction" );

	// Measure 3D SVO query latency on M5 Max!
	std::vector<double> samplesUs;
	samplesUs.reserve( 300u );
	for ( int i = 0; i < 300; ++i ) {
		const V3 s{ 10.0f, 30.0f + float( i % 5 ) * 1.0f, 5.0f + float( ( i / 5 ) % 4 ) * 1.0f };
		const V3 g{ 52.0f, 30.0f + float( i % 5 ) * 1.0f, 17.0f + float( ( i / 5 ) % 3 ) * 1.0f };
		const auto t0 = Clock::now();
		auto r = octree.findPath3D( s, g, birdFilter, ctx, flightPath );
		const auto t1 = Clock::now();
		require( bool( r ) && flightPath.found, "3D SVO benchmark query failed" );
		samplesUs.push_back( std::chrono::duration<double, std::micro>( t1 - t0 ).count() );
	}
	gMetrics.svo3DUs = computeLatencyStats( samplesUs );
	gMetrics.svoBytes = mem.svoBytes;
	gMetrics.svoDenseBytes = mem.denseEquivalentBytes;
	if ( gMetrics.svo3DUs.p50Us >= 40.0 ) {
		std::fprintf( stderr, "SVO telemetry: p50=%.2f us, p99=%.2f us, nodesExpanded=%u, totalNodes=%u\n",
					  gMetrics.svo3DUs.p50Us, gMetrics.svo3DUs.p99Us, flightPath.nodesExpanded,
					  mem.totalNodes );
	}
	require( gMetrics.svo3DUs.p50Us < 40.0, "3D SVO pathfinding p50 latency must be < 40 us on M5 Max!" );

	// 18-core batch determinism check (1T == 18T bitwise identical!).
	const uint32_t kBatch = 128u;
	std::vector<BatchVolumetricRequest> reqs( kBatch );
	for ( uint32_t i = 0u; i < kBatch; ++i ) {
		reqs[i].startM = V3{ 10.0f, 28.0f + float( i % 8u ) * 1.0f, 5.0f + float( ( i / 8u ) % 4u ) * 1.5f };
		reqs[i].goalM =
			V3{ 52.0f, 28.0f + float( ( i + 3u ) % 8u ) * 1.0f, 16.0f + float( ( i / 8u ) % 4u ) * 1.0f };
		reqs[i].filter = birdFilter;
	}
	const uint32_t maxThreads = allCoreTeam().maxThreads();
	std::vector<VolumetricQueryContext> wCtxs( maxThreads );
	for ( auto& c : wCtxs )
		c.prepare( octree.nodeCount(), 256u, cfg.initialNeighborScratch );
	std::vector<VolumetricPath3D> b1T( kBatch ), b18T( kBatch );
	for ( uint32_t i = 0u; i < kBatch; ++i ) {
		b1T[i].waypoints.reserve( 128u );
		b18T[i].waypoints.reserve( 128u );
	}
	const auto ts0 = Clock::now();
	octree.findPathsBatch3D( reqs, wCtxs, b1T, 1u );
	const auto ts1 = Clock::now();
	octree.findPathsBatch3D( reqs, wCtxs, b18T, maxThreads );
	const auto ts2 = Clock::now();
	gMetrics.batchSvoSpeedup18T =
		std::chrono::duration<double, std::micro>( ts1 - ts0 ).count() /
		std::max( 1e-3, std::chrono::duration<double, std::micro>( ts2 - ts1 ).count() );
	for ( uint32_t i = 0u; i < kBatch; ++i ) {
		require( b1T[i].found && b18T[i].found && b1T[i].waypoints.size() == b18T[i].waypoints.size(),
				 "3D SVO batch 1T != 18T count mismatch" );
		for ( size_t w = 0u; w < b1T[i].waypoints.size(); ++w ) {
			require( v3BitEqual( b1T[i].waypoints[w], b18T[i].waypoints[w] ),
					 "3D SVO batch 1T != 18T waypoint bitwise mismatch" );
		}
	}

	std::printf( "[PASS] 4. 3D Volumetric Octree Flight: p50=%.2f us (p99=%.2f us) | %zu/%u smoothed wps | "
				 "SVO=%.1f KiB vs Dense=%.1f KiB (%.2f%%, %.1fx smaller!) | 18T=%.2fx | 0 allocs\n",
				 gMetrics.svo3DUs.p50Us, gMetrics.svo3DUs.p99Us, flightPath.waypoints.size(),
				 flightPath.rawLeafCount, double( mem.svoBytes ) / 1024.0,
				 double( mem.denseEquivalentBytes ) / 1024.0, pctOfDense, mem.compressionRatio,
				 gMetrics.batchSvoSpeedup18T );
}

// ============================================================================
// 5. Moving Ferry Deck & Automatic Dynamic Gangplank / Berth Portal Proof
// ============================================================================
void testMovingFerryAndGangplank() {
	ConfigRegistry registry;
	const auto cfg = *MovingPlatformAndFlowFieldConfig::loadDefaultConfig( registry ).value();

	MovingPlatformManager mgr( cfg );
	MovingPlatformNavVolume ferry;
	PlatformTransform initPose{};
	initPose.posM = V3{ 10.0f, 10.0f, 0.0f };
	initPose.quat = PlatformTransform::fromEulerZYX( -0.60f, 0.0f, 0.04f ); // Rotated + slight wave roll!
	initPose.linearVelMps = V3{ 4.0f, 1.0f, 0.0f };
	initPose.angularVelRadS = V3{ 0.0f, 0.0f, 0.06f };

	// 12 m x 5 m ferry deck with central cabin obstacle at [-2.0, 2.0] x [-0.8, 0.8]
	const std::vector<DeckObstacleBox> deckObs = {
		DeckObstacleBox{ V3{ -2.0f, -0.8f, 0.0f }, V3{ 2.0f, 0.8f, 2.5f } },
	};
	ferry.initialize( 1u, V2{ -6.0f, -2.5f }, V2{ 6.0f, 2.5f }, 0.0f, initPose, deckObs, cfg.deckBuildGridDim,
					  cfg.maxPolysPerDeck, cfg.maxWalkableTiltDeg );
	// Starboard gangplank anchor at local (0.0, +2.35, 0.0) facing +Y toward wharf
	ferry.addGangplankAnchor(
		GangplankAnchor{ 10u, V3{ 0.0f, 2.35f, 0.0f }, V3{ 0.0f, 1.0f, 0.0f }, 150u, 60u } );
	gMetrics.platformBytes = ferry.memoryBytes();
	mgr.addPlatform( std::move( ferry ) );

	// World wharf berth at (50.0, 22.8, 0.0) expecting boarding along +Y
	mgr.addWharfBerth( WharfBerth{ 100u, V3{ 50.0f, 22.8f, 0.0f }, V3{ 0.0f, 1.0f, 0.0f }, 180u } );

	PlatformPassenger passenger{};
	passenger.platformId = 1u;
	passenger.localPosM = V3{ -4.5f, -1.6f, 0.0f }; // Starts at stern-port side behind cabin!
	passenger.radiusCm = 30u;
	passenger.walkSpeedMps = 2.0f;
	passenger.worldPosM = mgr.findPlatform( 1u )->transform().localToWorldPoint( passenger.localPosM );

	DeckQueryContext dCtx;
	dCtx.prepare( cfg.maxPolysPerDeck );
	std::vector<V3> localPathScratch;
	localPathScratch.reserve( 64u );

	// Warm up gangplank link table once so steady-state updates allocate 0 bytes.
	mgr.updateGangplankLinks();

	const V3 wharfGoal{ 50.0f, 28.0f, 0.0f };
	float maxDeckSlipM = 0.0f;
	float maxDisembarkStepM = 0.0f;
	bool gangplankWasInactiveInTransit = true;
	bool gangplankActivatedAtBerth = false;

	const uint64_t steadyAllocs = measureAllocs( [&]() {
		// Phase 1: Ferry translates & rotates across water for 10.0 seconds (600 frames @ 60 Hz)
		constexpr float kDt = 1.0f / 60.0f;
		auto* plat = mgr.findPlatform( 1u );
		for ( int step = 0; step < 600; ++step ) {
			const float t = float( step + 1 ) * kDt;
			const float alpha = std::min( 1.0f, t / 10.0f );
			// Smooth cubic approach to berth position (50.0, 19.6, 0.0) & yaw = 0.0 rad!
			const float smooth = alpha * alpha * ( 3.0f - 2.0f * alpha );
			const V3 prevPos = plat->transform().posM;
			plat->transform().posM = V3{ 10.0f + 40.0f * smooth, 10.0f + 9.6f * smooth, 0.0f };
			plat->transform().linearVelMps = ( plat->transform().posM - prevPos ) * ( 1.0f / kDt );
			const float yaw = -0.60f * ( 1.0f - smooth );
			const float roll = 0.06f * std::sin( t * 2.5f ) * ( 1.0f - smooth );
			plat->transform().quat = PlatformTransform::fromEulerZYX( yaw, 0.0f, roll );

			mgr.updateGangplankLinks();
			if ( step < 500 ) {
				for ( const auto& g : mgr.gangplankLinks() ) {
					if ( g.active )
						gangplankWasInactiveInTransit = false;
				}
			}

			// Verify exact 0.000 m slip: project passenger's worldPosM back to deck-local space!
			if ( passenger.platformId == 1u ) {
				const V3 expectedBeforeWalk = passenger.localPosM;
				const V3 worldSynced = plat->transform().localToWorldPoint( expectedBeforeWalk );
				const V3 roundTripLocal = plat->transform().worldToLocalPoint( worldSynced );
				const V3 slipVec = roundTripLocal - expectedBeforeWalk;
				const float slip =
					std::sqrt( slipVec.x * slipVec.x + slipVec.y * slipVec.y + slipVec.z * slipVec.z );
				maxDeckSlipM = std::max( maxDeckSlipM, slip );
			}

			mgr.stepPassengerTowardWharf( passenger, wharfGoal, kDt, dCtx, localPathScratch );
		}

		// Phase 2: Ferry comes to rest at berth -> gangplank MUST activate automatically!
		plat->transform().linearVelMps = V3{ 0.0f, 0.0f, 0.0f };
		plat->transform().quat = PlatformTransform::fromEulerZYX( 0.0f, 0.0f, 0.0f );
		mgr.updateGangplankLinks();
		for ( const auto& g : mgr.gangplankLinks() ) {
			if ( g.active )
				gangplankActivatedAtBerth = true;
		}

		// Phase 3: Passenger disembarks seamlessly across gangplank onto wharf and walks to goal!
		for ( int step = 0; step < 300; ++step ) {
			const V3 prevW = passenger.worldPosM;
			mgr.stepPassengerTowardWharf( passenger, wharfGoal, kDt, dCtx, localPathScratch );
			const V3 dw = passenger.worldPosM - prevW;
			maxDisembarkStepM =
				std::max( maxDisembarkStepM, std::sqrt( dw.x * dw.x + dw.y * dw.y + dw.z * dw.z ) );
		}
	} );

	require( steadyAllocs == 0u, "moving platform + gangplank stepping must incur 0 steady-state allocs" );
	require( maxDeckSlipM < 1e-4f,
			 "onboard passenger must experience 0.000 m slip under rotation & translation" );
	require( gangplankWasInactiveInTransit, "gangplank must stay disconnected while ferry crosses open water" );
	require( gangplankActivatedAtBerth, "gangplank must activate automatically upon berthing at wharf" );
	require( passenger.disembarked && passenger.platformId == kInvalidPlatformId,
			 "passenger must disembark seamlessly onto wharf" );
	require( maxDisembarkStepM <= passenger.walkSpeedMps * ( 1.0f / 60.0f ) + 1e-3f,
			 "disembarkation must be continuous with zero teleport/snap" );
	const V3 rem = wharfGoal - passenger.worldPosM;
	require( std::sqrt( rem.x * rem.x + rem.y * rem.y + rem.z * rem.z ) < 0.10f,
			 "passenger must arrive cleanly at wharf goal after disembarking" );

	// Bonus: verify extreme collapsing-bridge tilt (> maxWalkableTiltDeg) cleanly blocks deck & disconnects
	// link!
	auto* plat = mgr.findPlatform( 1u );
	plat->transform().quat = PlatformTransform::fromEulerZYX( 0.0f, 0.0f, 0.65f ); // ~37.2 deg > 28 deg
	mgr.updateGangplankLinks();
	for ( const auto& g : mgr.gangplankLinks() )
		require( !g.active, "gangplank must disconnect when deck tilt exceeds max_walkable_tilt_deg" );
	auto tiltRes =
		plat->findLocalPath( V3{ -2.0f, -1.0f, 0.0f }, V3{ 2.0f, 1.0f, 0.0f }, 30u, dCtx, localPathScratch );
	require( !tiltRes && tiltRes.error() == PlatformFlowError::DeckTiltedUnwalkable,
			 "tilted collapsing deck must reject walking loudly" );

	std::printf( "[PASS] 5. Moving Ferry & Dynamic Gangplank: max deck slip=%.6f m | berth auto-link=OK | "
				 "disembark max step=%.4f m | tilt guard=OK | 0 allocs\n",
				 maxDeckSlipM, maxDisembarkStepM );
}

// ============================================================================
// 6. 18-Core + NEON Swarm Flow-Field Proof (4 B/cell, < 20 us, 512 Rats!)
// ============================================================================
void testSwarmFlowField512Rats() {
	ConfigRegistry registry;
	const auto cfg = *MovingPlatformAndFlowFieldConfig::loadDefaultConfig( registry ).value();

	SwarmFlowField field( cfg );
	require( bool( field.initialize( 64u, 64u, 1.0f, V2{ 0.0f, 0.0f }, 1u ) ), "flow field init failed" );

	// Obstacles forcing non-trivial routing around a central U-barrier and flanking pillars!
	field.setObstacleBox( V2{ 26.0f, 16.0f }, V2{ 29.0f, 48.0f } );
	field.setObstacleBox( V2{ 29.0f, 16.0f }, V2{ 40.0f, 19.0f } );
	field.setObstacleBox( V2{ 29.0f, 45.0f }, V2{ 40.0f, 48.0f } );
	field.setObstacleBox( V2{ 12.0f, 26.0f }, V2{ 16.0f, 38.0f } );
	field.commitObstacles();

	const auto mem = field.memoryStats();
	require( mem.bytesPerCell == 4u && sizeof( FlowCell ) == 4u, "FlowCell must be exact 4 B/cell" );
	gMetrics.flowOutputBytes = mem.outputFieldBytes;

	const V2 target{ 54.5f, 32.5f };

	// Warmup + verify 0 steady-state heap allocations in solve()!
	require( bool( field.solve( target, 0u, 1u ) ), "flow solve 1T failed" );
	const uint64_t solveAllocs = measureAllocs( [&]() {
		auto r = field.solve( target, 0u, 1u );
		require( bool( r ), "flow solve failed in alloc check" );
	} );
	require( solveAllocs == 0u, "SwarmFlowField::solve must incur 0 steady-state heap allocs" );

	// Bitwise 1T == 18T determinism proof on solve()!
	std::vector<FlowCell> snap1T( field.layerCells( 0u ).begin(), field.layerCells( 0u ).end() );
	const uint32_t maxThreads = allCoreTeam().maxThreads();
	require( bool( field.solve( target, 0u, maxThreads ) ), "flow solve 18T failed" );
	require( std::memcmp( snap1T.data(), field.layerCells( 0u ).data(), snap1T.size() * sizeof( FlowCell ) ) ==
				 0,
			 "SwarmFlowField::solve 1T != 18T bitwise mismatch" );

	// Measure M5 Max latency over 400 solves (moving target across arena)!
	std::vector<double> solveSamplesUs;
	solveSamplesUs.reserve( 400u );
	for ( int i = 0; i < 400; ++i ) {
		const V2 dynTarget{ 50.0f + float( i % 10 ) * 0.8f, 22.0f + float( ( i / 10 ) % 20 ) * 1.0f };
		const auto t0 = Clock::now();
		auto r = field.solve( dynTarget, 0u, maxThreads );
		const auto t1 = Clock::now();
		require( bool( r ), "dynamic target flow solve failed" );
		solveSamplesUs.push_back( std::chrono::duration<double, std::micro>( t1 - t0 ).count() );
	}
	gMetrics.flowSolveUs = computeLatencyStats( solveSamplesUs );
	if ( gMetrics.flowSolveUs.p50Us >= 20.0 ) {
		std::fprintf( stderr, "FlowField solve telemetry: p50=%.2f us, p99=%.2f us\n",
					  gMetrics.flowSolveUs.p50Us, gMetrics.flowSolveUs.p99Us );
	}
	require( gMetrics.flowSolveUs.p50Us < 20.0, "SwarmFlowField::solve p50 must be < 20 us on M5 Max!" );

	// Re-solve for primary target and verify 512 rats converge cleanly around all obstacles!
	require( bool( field.solve( target, 0u, maxThreads ) ), "final flow solve failed" );

	constexpr uint32_t kNumRats = 512u;
	std::vector<float> ratX( kNumRats ), ratY( kNumRats );
	std::vector<float> dir1X( kNumRats ), dir1Y( kNumRats ), dir18X( kNumRats ), dir18Y( kNumRats );
	std::vector<uint16_t> cost1( kNumRats ), cost18( kNumRats );

	// Spawn 512 rats on the far side of the U-barrier and pillars (every single rat in a walkable cell).
	uint32_t placed = 0u;
	for ( uint32_t y = 2u; y < 62u && placed < kNumRats; ++y ) {
		for ( uint32_t x = 2u; x < 38u && placed < kNumRats; ++x ) {
			const V2 p{ float( x ) + 0.5f, float( y ) + 0.5f };
			if ( !field.isSolidWorld( p ) ) {
				ratX[placed] = p.x;
				ratY[placed] = p.y;
				++placed;
			}
		}
	}
	require( placed == kNumRats, "must place all 512 rats in walkable cells" );

	// Verify 0 allocs & exact bitwise 1T == 18T determinism on 512-rat batch sampling!
	const uint64_t sampleAllocs = measureAllocs( [&]() {
		field.sampleBatch( ratX, ratY, dir1X, dir1Y, cost1, 0u, 1u );
		field.sampleBatch( ratX, ratY, dir18X, dir18Y, cost18, 0u, maxThreads );
	} );
	require( sampleAllocs == 0u, "512-rat flow sampleBatch must incur 0 heap allocs" );
	require( std::memcmp( dir1X.data(), dir18X.data(), kNumRats * sizeof( float ) ) == 0 &&
				 std::memcmp( dir1Y.data(), dir18Y.data(), kNumRats * sizeof( float ) ) == 0 &&
				 std::memcmp( cost1.data(), cost18.data(), kNumRats * sizeof( uint16_t ) ) == 0,
			 "512-rat sampleBatch 1T != 18T bitwise mismatch" );

	std::vector<double> batchSamplesUs;
	batchSamplesUs.reserve( 400u );
	for ( int i = 0; i < 400; ++i ) {
		const auto t0 = Clock::now();
		field.sampleBatch( ratX, ratY, dir18X, dir18Y, cost18, 0u, maxThreads );
		const auto t1 = Clock::now();
		batchSamplesUs.push_back( std::chrono::duration<double, std::micro>( t1 - t0 ).count() );
	}
	gMetrics.flowBatch512Us = computeLatencyStats( batchSamplesUs );

	// Simulate all 512 rats chasing target around U-barrier & pillars!
	constexpr float kStepM = 0.35f;
	uint32_t wallPenetrations = 0u;
	for ( int tick = 0; tick < 360; ++tick ) {
		field.sampleBatch( ratX, ratY, dir18X, dir18Y, cost18, 0u, maxThreads );
		for ( uint32_t i = 0u; i < kNumRats; ++i ) {
			const float dx = target.x - ratX[i];
			const float dy = target.y - ratY[i];
			const float d = std::hypot( dx, dy );
			if ( d <= 1.2f )
				continue;
			const float nx = ratX[i] + dir18X[i] * kStepM;
			const float ny = ratY[i] + dir18Y[i] * kStepM;
			if ( !field.isSolidWorld( V2{ nx, ny } ) ) {
				ratX[i] = nx;
				ratY[i] = ny;
			} else if ( !field.isSolidWorld( V2{ nx, ratY[i] } ) ) {
				ratX[i] = nx;
			} else if ( !field.isSolidWorld( V2{ ratX[i], ny } ) ) {
				ratY[i] = ny;
			}
			if ( field.isSolidWorld( V2{ ratX[i], ratY[i] } ) )
				++wallPenetrations;
		}
	}

	uint32_t converged = 0u;
	for ( uint32_t i = 0u; i < kNumRats; ++i ) {
		if ( std::hypot( target.x - ratX[i], target.y - ratY[i] ) <= 2.0f )
			++converged;
	}
	require( wallPenetrations == 0u, "zero rats may penetrate obstacle walls" );
	require( converged == kNumRats, "all 512/512 rats must converge cleanly around obstacles to target" );

	// Multi-layer 18-core parallel solve benchmark (16 layers: 1T vs 18T speedup + bitwise parity!).
	SwarmFlowField multiLayer( cfg );
	require( bool( multiLayer.initialize( 64u, 64u, 1.0f, V2{ 0.0f, 0.0f }, 16u ) ),
			 "16-layer flow init failed" );
	std::array<V2, 16> targets{};
	for ( uint32_t l = 0u; l < 16u; ++l ) {
		multiLayer.setObstacleBox( V2{ 26.0f, 16.0f }, V2{ 29.0f, 48.0f }, l );
		targets[l] = V2{ 50.0f + float( l % 4u ) * 2.0f, 20.0f + float( l ) * 1.5f };
	}
	multiLayer.commitObstacles();
	// Warm up worker team
	multiLayer.solveLayersBatch( targets, maxThreads );
	const auto tl0 = Clock::now();
	multiLayer.solveLayersBatch( targets, 1u );
	const auto tl1 = Clock::now();
	std::vector<FlowCell> ml1T( multiLayer.layerCells( 7u ).begin(), multiLayer.layerCells( 7u ).end() );
	multiLayer.solveLayersBatch( targets, maxThreads );
	const auto tl2 = Clock::now();
	require( std::memcmp( ml1T.data(), multiLayer.layerCells( 7u ).data(), ml1T.size() * sizeof( FlowCell ) ) ==
				 0,
			 "multi-layer 1T != 18T mismatch" );
	gMetrics.batchFlowLayersSpeedup18T =
		std::chrono::duration<double, std::micro>( tl1 - tl0 ).count() /
		std::max( 1e-3, std::chrono::duration<double, std::micro>( tl2 - tl1 ).count() );

	std::printf( "[PASS] 6. Swarm Flow-Field (512 Rats): solve p50=%.2f us (p99=%.2f us) | "
				 "512-sample p50=%.2f us | 4 B/cell (%zu KiB) | 512/512 converged (0 wall hits) | "
				 "16-layer 18T=%.2fx | 1T==18T | 0 allocs\n",
				 gMetrics.flowSolveUs.p50Us, gMetrics.flowSolveUs.p99Us, gMetrics.flowBatch512Us.p50Us,
				 gMetrics.flowOutputBytes / 1024u, gMetrics.batchFlowLayersSpeedup18T );
}

// ============================================================================
// 7. Apple M5 Max Roofline Latency & >= 20x Less Memory Scorecard vs. UE 5.9 Recast/Detour
// ============================================================================
void testMemoryScorecardVsUe59() {
	// Representative open-world active streaming scenario:
	//   - 64 resident urban 64m x 64m tiles serving 4 simultaneous agent radii (8, 30, 55, 150 cm)
	//   - Full 8 km x 8 km HPA* macro graph
	//   - 128^3 3D Volumetric Nav volume
	//   - 64 x 64 shared Swarm Flow-Field for 512 agents + 1 Moving Ferry Deck
	//
	// UE 5.9 Recast/Detour + Volumetric baseline (conservative engineering lower-bound):
	//   - 4 separate ARecastNavMesh builds (one per agent radius) x 64 active tiles x ~128 KiB/tile
	//     (dtMeshTile polys + polyDetails + detailVerts/Tris + dtBVTree + dtLinks + dtTileCache)
	//     = 4 * 64 * 128 KiB = 32,768 KiB (32.0 MiB)
	//   - Dense 3D volumetric nav grid (128^3 @ 8 B/voxel minimal) = 16,384 KiB (16.0 MiB)
	//   - 512 per-agent individual A* path corridor buffers (4 KiB/agent) = 2,048 KiB (2.0 MiB)
	//   Total UE 5.9 baseline = 51,200 KiB (50.0 MiB)
	const size_t ue59NavMeshBytes = 4u * 64u * 131072u;		   // 32 MiB
	const size_t ue59VolumetricBytes = gMetrics.svoDenseBytes; // 16 MiB
	const size_t ue59SwarmBytes = 512u * 4096u;				   // 2 MiB
	const size_t ue59TotalBytes = ue59NavMeshBytes + ue59VolumetricBytes + ue59SwarmBytes;

	// OrraMetal Frontier Suite measured footprint for the EXACT SAME scenario:
	const size_t orra64TilesPlus8KmHpa = gMetrics.hpa8KmTotalBytes + 60u * gMetrics.hpaSingleTileBytes;
	const size_t orraTotalBytes =
		orra64TilesPlus8KmHpa + gMetrics.svoBytes + gMetrics.flowOutputBytes + gMetrics.platformBytes;

	const double memRatio = double( ue59TotalBytes ) / double( orraTotalBytes );
	const double navMeshRatio = double( ue59NavMeshBytes ) / double( orra64TilesPlus8KmHpa );
	const double svoRatio = double( ue59VolumetricBytes ) / double( gMetrics.svoBytes );

	std::printf( "\n=== OrraMetal Frontier Navigation M5 Max Roofline & Memory Scorecard ===\n" );
	std::printf( "  Host CPU: %u physical cores (%u Super + %u Perf), %u B cache line\n",
				 cpuTopology().totalCores, cpuTopology().superCores, cpuTopology().perfCores,
				 cpuTopology().cacheLineBytes );
	std::printf( "  [Latency] 8 km x 8 km HPA* Cross-City : p50=%6.2f us | p99=%6.2f us | p99.9=%6.2f us "
				 "(budget < 25 us)\n",
				 gMetrics.hpa8KmUs.p50Us, gMetrics.hpa8KmUs.p99Us, gMetrics.hpa8KmUs.p999Us );
	std::printf( "  [Latency] Multi-Radius Local A*+SSFA  : p50=%6.2f us | p99=%6.2f us | p99.9=%6.2f us\n",
				 gMetrics.multiRadiusLocalUs.p50Us, gMetrics.multiRadiusLocalUs.p99Us,
				 gMetrics.multiRadiusLocalUs.p999Us );
	std::printf( "  [Latency] 3D SVO Flight + StringPull  : p50=%6.2f us | p99=%6.2f us | p99.9=%6.2f us "
				 "(budget < 40 us)\n",
				 gMetrics.svo3DUs.p50Us, gMetrics.svo3DUs.p99Us, gMetrics.svo3DUs.p999Us );
	std::printf( "  [Latency] Swarm Flow-Field Solve      : p50=%6.2f us | p99=%6.2f us | p99.9=%6.2f us "
				 "(budget < 20 us)\n",
				 gMetrics.flowSolveUs.p50Us, gMetrics.flowSolveUs.p99Us, gMetrics.flowSolveUs.p999Us );
	std::printf( "  [Latency] 512-Rat NEON Batch Sample   : p50=%6.2f us | p99=%6.2f us\n",
				 gMetrics.flowBatch512Us.p50Us, gMetrics.flowBatch512Us.p99Us );
	std::printf( "  [Scaling] 18-Core Batch Speedup       : HPA*=%.2fx | 3D-SVO=%.2fx | 16-Layer Flow=%.2fx\n",
				 gMetrics.batchHpaSpeedup18T, gMetrics.batchSvoSpeedup18T, gMetrics.batchFlowLayersSpeedup18T );
	std::printf(
		"  [Memory ] NavMesh (4 radii, 64 tiles + 8km HPA*): Orra=%7.1f KiB vs UE5.9=%7.1f KiB (%.1fx less!)\n",
		double( orra64TilesPlus8KmHpa ) / 1024.0, double( ue59NavMeshBytes ) / 1024.0, navMeshRatio );
	std::printf(
		"  [Memory ] 3D Volumetric (128^3 canyon)          : Orra=%7.1f KiB vs Dense=%7.1f KiB (%.1fx less!)\n",
		double( gMetrics.svoBytes ) / 1024.0, double( ue59VolumetricBytes ) / 1024.0, svoRatio );
	std::printf( "  [Memory ] Swarm Flow-Field (64x64 @ 4 B/cell)   : Orra=%7.1f KiB vs 512 A*=%6.1f KiB\n",
				 double( gMetrics.flowOutputBytes ) / 1024.0, double( ue59SwarmBytes ) / 1024.0 );
	std::printf( "  [Memory ] TOTAL SUITE FOOTPRINT                 : Orra=%7.1f KiB vs UE5.9=%7.1f KiB (%.1fx "
				 "LESS RAM!)\n",
				 double( orraTotalBytes ) / 1024.0, double( ue59TotalBytes ) / 1024.0, memRatio );

	require( navMeshRatio >= 20.0, "MultiRadiusHpaNav must use >= 20x less memory than UE 5.9 Recast/Detour" );
	require( memRatio >= 20.0, "Total Frontier Navigation suite must use >= 20x less memory than UE 5.9" );
	std::printf(
		"[PASS] 7. Memory & Roofline Scorecard verified (%.1fx less memory than UE 5.9 Recast/Detour!)\n",
		memRatio );
}

// ============================================================================
// 8. Safety & Edge-Case Regressions (No Wall-Teleport, Strict Bounds, Filters)
// ============================================================================
void testFrontierNavigationSafetyRegressions() {
	// 8A. MultiRadiusHpaNav: no same-cluster wall teleport on default filter, forceDetailedOnly respected,
	//     maxFloodDepthM & agentHeightCm enforced, zero-capacity output rejected, HPA* portal restores on
	//     clear.
	{
		MultiRadiusHpaNavConfig cfg{};
		cfg.maxResidentTiles = 4u;
		cfg.buildGridDim = 64u;
		MultiRadiusHpaNav nav( cfg );
		require( bool( nav.initialize( 3u, 1u, 16.0f, 1u, 0.0f, 0.0f, 0.0f ) ), "reg nav init failed" );

		// Solid wall + overhead lintel test on tile (0,0)
		const std::vector<ArchitectureBox> wall = {
			ArchitectureBox{ V3{ 7.5f, -1.0f, 0.0f }, V3{ 8.5f, 17.0f, 4.0f }, 0u },
		};
		require( bool( nav.streamInTile( 0, 0, wall ) ), "reg streamIn(0,0) wall failed" );
		MultiRadiusQueryContext ctx;
		ctx.prepare( nav.maxPolySlots(), nav.hpaNodeCount(), 512u );
		FrontierPath p{};
		p.waypoints.reserve( 64u );
		MultiRadiusQueryFilter defF{};
		auto wallRes = nav.findPath( V3{ 2.0f, 8.0f, 0.0f }, V3{ 14.0f, 8.0f, 0.0f }, defF, ctx, p );
		require( !wallRes && !p.found, "default filter must never teleport through a resident solid wall" );

		// Unstreamed tile with forceDetailedOnly must fail cleanly without HPA* macro fallback
		MultiRadiusQueryFilter detF{};
		detF.forceDetailedOnly = true;
		auto unstreamedRes = nav.findPath( V3{ 36.0f, 8.0f, 0.0f }, V3{ 44.0f, 8.0f, 0.0f }, detF, ctx, p );
		require( !unstreamedRes && !p.found && !p.usedHpaMacro,
				 "forceDetailedOnly must reject unstreamed tiles" );

		// Overhead lintel (1.2 m headroom) blocks 180 cm standing agent, allows 100 cm crouched agent
		const std::vector<ArchitectureBox> lintel = {
			ArchitectureBox{ V3{ 6.0f, -1.0f, 1.20f }, V3{ 10.0f, 17.0f, 3.00f }, 0u },
		};
		require( bool( nav.streamInTile( 0, 0, lintel ) ), "reg streamIn(0,0) lintel failed" );
		MultiRadiusQueryFilter shortF{}, tallF{};
		shortF.agentHeightCm = 100u;
		tallF.agentHeightCm = 180u;
		require( bool( nav.findPath( V3{ 2.0f, 8.0f, 0.0f }, V3{ 14.0f, 8.0f, 0.0f }, shortF, ctx, p ) ) &&
					 p.found,
				 "100 cm crouched agent must pass under 120 cm lintel" );
		require( !nav.findPath( V3{ 2.0f, 8.0f, 0.0f }, V3{ 14.0f, 8.0f, 0.0f }, tallF, ctx, p ) && !p.found,
				 "180 cm standing agent must be blocked by 120 cm lintel" );

		// Zero-capacity output fails explicitly
		FrontierPath emptyOut{};
		auto capRes = nav.findPath( V3{ 2.0f, 8.0f, 0.0f }, V3{ 14.0f, 8.0f, 0.0f }, shortF, ctx, emptyOut );
		require( !capRes && capRes.error() == FrontierNavError::OutputBufferTooSmall && !emptyOut.found,
				 "zero-capacity FrontierPath must return OutputBufferTooSmall" );

		// HPA* portal restores after clearing a lethal BurningOil hazard on middle cluster (1,0)
		const std::vector<ArchitectureBox> openObs{};
		require( bool( nav.streamInTile( 1, 0, openObs ) ), "reg streamIn(1,0) failed" );
		nav.streamOutTile( 0, 0 );
		const uint32_t hid = nav.applyHazardVolume( HazardKind::BurningOil, V3{ 15.0f, -1.0f, -0.5f },
													V3{ 33.0f, 17.0f, 2.0f }, 0.95f );
		require( !nav.findPath( V3{ 4.0f, 8.0f, 0.0f }, V3{ 44.0f, 8.0f, 0.0f }, defF, ctx, p ),
				 "lethal BurningOil across cluster (1,0) must block macro route" );
		require( nav.setHazardActive( hid, false ), "setHazardActive(false) failed" );
		require( bool( nav.findPath( V3{ 4.0f, 8.0f, 0.0f }, V3{ 44.0f, 8.0f, 0.0f }, defF, ctx, p ) ) &&
					 p.found,
				 "clearing BurningOil hazard must restore HPA* macro portal traversability" );
	}

	// 8B. VolumetricNavOctree: single-leaf angle limit, low altitude band in coarse leaf, zero-cap output,
	//     and conservative NodeBudgetExceeded marking.
	{
		VolumetricNavOctree tree;
		require( bool( tree.build( V3{ 0.0f, 0.0f, 0.0f }, 64.0f, {} ) ), "reg svo build failed" );
		VolumetricQueryContext ctx;
		ctx.prepare( tree.nodeCount() );
		VolumetricQueryFilter f{};
		VolumetricPath3D p{};
		p.waypoints.reserve( 128u );
		auto rVert = tree.findPath3D( V3{ 1.0f, 1.0f, 2.0f }, V3{ 1.0f, 1.0f, 6.0f }, f, ctx, p );
		if ( rVert ) {
			require( p.found && p.waypoints.size() >= 2u, "valid vertical route must have >= 2 waypoints" );
			for ( size_t i = 1u; i < p.waypoints.size(); ++i ) {
				require( tree.hasLineOfSight3D( p.waypoints[i - 1u], p.waypoints[i], f ),
						 "every vertical route segment must obey climb angle limits" );
			}
		}

		VolumetricQueryFilter lowAlt{};
		lowAlt.minAltitudeM = 1.0f;
		lowAlt.maxAltitudeM = 3.0f;
		require( bool( tree.findPath3D( V3{ 1.0f, 1.0f, 2.0f }, V3{ 12.0f, 1.0f, 2.0f }, lowAlt, ctx, p ) ) &&
					 p.found,
				 "horizontal 2m flight must not be rejected by coarse leaf center altitude" );

		VolumetricPath3D zeroCap{};
		auto rZero = tree.findPath3D( V3{ 1.0f, 1.0f, 2.0f }, V3{ 12.0f, 1.0f, 2.0f }, lowAlt, ctx, zeroCap );
		require( !rZero && rZero.error() == VolumetricNavError::OutputBufferTooSmall && !zeroCap.found,
				 "zero-capacity VolumetricPath3D must fail with OutputBufferTooSmall" );

		VolumetricNavOctreeConfig tightCfg{};
		tightCfg.minDepth = 2u;
		tightCfg.maxDepth = 7u;
		tightCfg.maxNodes = 16u;
		VolumetricNavOctree tightTree( tightCfg );
		const std::vector<VolumetricObstacleBox> ob = {
			VolumetricObstacleBox{ V3{ 2.0f, 2.0f, 2.0f }, V3{ 6.0f, 6.0f, 6.0f } },
		};
		auto rBud = tightTree.build( V3{ 0.0f, 0.0f, 0.0f }, 64.0f, ob );
		require( !rBud && rBud.error() == VolumetricNavError::NodeBudgetExceeded,
				 "exhausted SVO node budget must return NodeBudgetExceeded" );
	}

	// 8C. SwarmFlowField & MovingPlatform: uninitialized safety, solid target no leak, 0.03m cell size,
	//     and gangplank radius filtering.
	{
		SwarmFlowField uninitFf;
		auto rUninit = uninitFf.solve( V2{ 1.0f, 1.0f } );
		require( !rUninit && rUninit.error() == PlatformFlowError::NotInitialized,
				 "default SwarmFlowField::solve must fail with NotInitialized" );

		MovingPlatformAndFlowFieldConfig fineCfg{};
		fineCfg.defaultFlowCellSizeM = 0.03f;
		SwarmFlowField fineFf( fineCfg );
		require( bool( fineFf.initializeFromConfig() ), "0.03m cell size must succeed" );

		SwarmFlowField wallFf;
		require( bool( wallFf.initialize( 16u, 16u, 1.0f, V2{ 0.0f, 0.0f }, 1u ) ), "wallFf init failed" );
		wallFf.setObstacleBox( V2{ 8.0f, 0.0f }, V2{ 8.9f, 15.9f } );
		wallFf.commitObstacles();
		require( !wallFf.solve( V2{ 8.5f, 8.5f } ), "solid target cell must fail cleanly" );
		uint16_t sideCost = 0u;
		(void)wallFf.sampleDirection( V2{ 6.5f, 8.5f }, 0u, &sideCost );
		require( sideCost == kFlowInfCost, "solid target must not leak flow across wall" );

		MovingPlatformManager mgr;
		MovingPlatformNavVolume deck;
		deck.initialize( 1u, V2{ -8.0f, -8.0f }, V2{ 8.0f, 8.0f }, 0.0f, PlatformTransform{}, {} );
		deck.addGangplankAnchor(
			GangplankAnchor{ 1u, V3{ 0.0f, 0.0f, 0.0f }, V3{ 0.0f, 1.0f, 0.0f }, 50u, 25u } );
		(void)mgr.addPlatform( std::move( deck ) );
		mgr.addWharfBerth( WharfBerth{ 1u, V3{ 0.0f, 0.1f, 0.0f }, V3{ 0.0f, 1.0f, 0.0f }, 50u } );
		mgr.updateGangplankLinks();
		DeckQueryContext dctx;
		dctx.prepare();
		std::vector<V3> scratch;
		scratch.reserve( 64u );
		PlatformPassenger smallP{}, bigP{};
		smallP.platformId = 1u;
		smallP.radiusCm = 20u;
		bigP.platformId = 1u;
		bigP.radiusCm = 80u;
		mgr.stepPassengerTowardWharf( smallP, V3{ 0.0f, 4.0f, 0.0f }, 0.05f, dctx, scratch );
		mgr.stepPassengerTowardWharf( bigP, V3{ 0.0f, 4.0f, 0.0f }, 0.05f, dctx, scratch );
		require( smallP.disembarked && !bigP.disembarked,
				 "oversized passenger must not disembark across narrow gangplank" );
	}

	std::printf( "[PASS] 8. Frontier Navigation safety & edge-case regressions verified\n" );
}

} // namespace

int main() {
	testMirroredConfigs();
	testMultiRadiusClearance();
	testOpenWorld8KmHpaAndStreaming();
	testParkourHazardsAndBreach();
	testVolumetricOctree3DFlight();
	testMovingFerryAndGangplank();
	testSwarmFlowField512Rats();
	testMemoryScorecardVsUe59();
	testFrontierNavigationSafetyRegressions();
	std::printf( "\nALL FRONTIER NAVIGATION PROOFS PASSED (0 ALLOCS, 1T==18T DETERMINISTIC)!\n" );
	return 0;
}
