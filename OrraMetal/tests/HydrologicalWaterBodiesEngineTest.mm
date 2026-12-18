// Live M5 Max Verification Suite for OrraMetal Open-World Crafting Lane 3:
//   HydrologicalWaterBodiesEngine
//   - OrraMetal/Engine/World/OpenWorld/HydrologicalWaterBodiesEngine.h
//   - OrraMetal/Engine/World/OpenWorld/HydrologicalWaterBodiesEngine.hpp
//   - OrraMetal/Engine/World/OpenWorld/HydrologicalWaterBodiesEngine.metal
//   - OrraMetal/Engine/Config/World/OpenWorld/hydrological_water_bodies_engine_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/World/OpenWorld/HydrologicalWaterBodiesEngine.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <new>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::core;
using namespace engine::core::fields;
using namespace engine::physics::fluids::frontier;
using namespace engine::world::openworld;

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( !std::isfinite( _a ) || !std::isfinite( _b ) || std::fabs( _a - _b ) > _e ) {                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

[[nodiscard]] std::string readTextFile( const std::filesystem::path& path ) {
	std::ifstream f( path, std::ios::binary );
	if ( !f.good() ) {
		throw std::runtime_error( "Failed to read file: " + path.string() );
	}
	return std::string( ( std::istreambuf_iterator<char>( f ) ), std::istreambuf_iterator<char>() );
}

[[nodiscard]] std::string replaceFirst( std::string text, std::string_view from, std::string_view to ) {
	const size_t pos = text.find( from );
	CHECK( pos != std::string::npos );
	if ( pos != std::string::npos ) {
		text.replace( pos, from.size(), to );
	}
	return text;
}

[[nodiscard]] std::string loadMergedMetalSource( const std::filesystem::path& headerPath,
												 const std::filesystem::path& metalPath,
												 std::string_view stripInclude ) {
	auto readLines = []( const std::filesystem::path& p, std::string_view stripInc ) {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error( "Missing shader/header file: " + p.string() );
		}
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
				continue;
			}
			if ( !stripInc.empty() && line.find( stripInc ) != std::string::npos ) {
				continue;
			}
			out += line;
			out += '\n';
		}
		return out;
	};
	return readLines( headerPath, {} ) + "\n" + readLines( metalPath, stripInclude );
}

[[nodiscard]] float relDiff( float a, float b ) noexcept {
	const float denom = std::max( 1.0f, std::max( std::fabs( a ), std::fabs( b ) ) );
	return std::fabs( a - b ) / denom;
}

// ============================================================================
// SUITE 0: Exact ABI static_asserts, Mirrored JSON Config, Upward Overrides,
//          6 Strict Negative Controls, Zero-Cost Disabled Path, VRAM Audit
// ============================================================================
void suite0AbiConfigOverridesAndDisabled( HydrologicalWaterConfig& outBaseCfg ) {
	static_assert( sizeof( HydroVec2 ) == 8u );
	static_assert( sizeof( HydroVec3 ) == 12u );
	static_assert( sizeof( RiverNodeGpu ) == 48u );
	static_assert( sizeof( LakeBasinGpu ) == 48u );
	static_assert( sizeof( FlowObstacleGpu ) == 32u );
	static_assert( sizeof( WaterfallSpillwayRecord ) == 64u );
	static_assert( sizeof( WaterFlowCellGpu ) == 32u );
	static_assert( sizeof( HydrologyUniforms ) == 144u );

	const auto root = engine::core::detail::discoverConfigRoot( {} );
	const auto engCfgPath =
		root / "Engine" / "Config" / "World" / "OpenWorld" / "hydrological_water_bodies_engine_config.json";

	const std::string engBytes = readTextFile( engCfgPath );
	CHECK( !engBytes.empty() );

	ConfigRegistry reg( root );
	auto rEng = HydrologicalWaterConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( rEng ) );
	if ( !rEng ) {
		std::cerr << "[FAIL] Engine config load error: " << rEng.error().format() << "\n";
		return;
	}
	outBaseCfg = *rEng.value();
	CHECK( outBaseCfg.isValid() );
	CHECK( outBaseCfg.enabled );
	CHECK( outBaseCfg.budgets.flowmapGridDim == 256u );
	CHECK( outBaseCfg.budgets.maxRiverSplines == 128u );
	CHECK( outBaseCfg.budgets.maxRiverNodes == 2048u );
	CHECK( outBaseCfg.budgets.maxLakes == 128u );
	CHECK( outBaseCfg.budgets.maxObstacles == 512u );
	CHECK( outBaseCfg.budgets.maxWaterfalls == 128u );

	// Default VRAM budget audit: strictly < 10 MiB and >= 10x leaner than UE 5.9 Water Plugin (100 MiB)!
	const uint64_t defaultVramBytes = outBaseCfg.estimateGpuVramBytes();
	CHECK( defaultVramBytes > 0ull );
	CHECK( defaultVramBytes < 10ull * 1024ull * 1024ull );
	CHECK( defaultVramBytes * 10ull <= kUeWaterPluginBaselineVramBytes );
	CHECK( defaultVramBytes <= uint64_t( outBaseCfg.budgets.maxVramBudgetBytes ) );

	// Upward override proof: raise grid dim, splines, nodes, lakes, obstacles, and waterfalls via ConfigRegistry!
	{
		ConfigRegistry ovReg( root );
		ovReg.setEngineOverrideJson( "World/OpenWorld/HydrologicalWaterBodiesEngine",
									 R"({
				"budgets": {
					"max_river_splines": 256,
					"max_river_nodes": 4096,
					"max_lakes": 256,
					"max_obstacles": 1024,
					"max_waterfalls": 256,
					"flowmap_grid_dim": 320
				}
			})" );
		auto ovRes = HydrologicalWaterConfig::loadDefaultConfig( ovReg );
		CHECK( static_cast<bool>( ovRes ) );
		if ( ovRes ) {
			const auto& ov = *ovRes.value();
			CHECK( ov.budgets.maxRiverSplines == 256u );
			CHECK( ov.budgets.maxRiverNodes == 4096u );
			CHECK( ov.budgets.maxLakes == 256u );
			CHECK( ov.budgets.maxObstacles == 1024u );
			CHECK( ov.budgets.maxWaterfalls == 256u );
			CHECK( ov.budgets.flowmapGridDim == 320u );
			CHECK( ov.estimateGpuVramBytes() < 10ull * 1024ull * 1024ull );

			HydrologicalWaterSystem ovSys( ov );
			CHECK( ovSys.buildUniforms().gridDim == 320u );
		}
	}

	// 6 Strict Negative Controls (all MUST fail loudly with typed ConfigErrorCode).
	{
		// Neg 1: Unknown key rejected.
		const std::string badUnknown =
			replaceFirst( engBytes, "\"enabled\": true,", "\"enabled\": true, \"illegal_policy_cap\": 42," );
		auto doc1 = parseConfigJson( badUnknown, "neg1_unknown.json" );
		CHECK( static_cast<bool>( doc1 ) );
		auto res1 = HydrologicalWaterConfig::fromConfig( doc1.value().asObject(), "neg1_unknown.json" );
		CHECK( !res1 && res1.error().code == ConfigErrorCode::UnknownKey );

		// Neg 2: Wrong schema_version rejected.
		const std::string badVer = replaceFirst( engBytes, "\"schema_version\": 1", "\"schema_version\": 2" );
		auto doc2 = parseConfigJson( badVer, "neg2_schema.json" );
		CHECK( static_cast<bool>( doc2 ) );
		auto res2 = HydrologicalWaterConfig::fromConfig( doc2.value().asObject(), "neg2_schema.json" );
		CHECK( !res2 && res2.error().code == ConfigErrorCode::SchemaVersionMismatch );

		// Neg 3: Cross-field Froude threshold violation (onset >= full).
		const std::string badFroude =
			replaceFirst( engBytes, "\"froude_rapids_onset\": 0.45", "\"froude_rapids_onset\": 1.50" );
		auto doc3 = parseConfigJson( badFroude, "neg3_froude.json" );
		CHECK( static_cast<bool>( doc3 ) );
		auto res3 = HydrologicalWaterConfig::fromConfig( doc3.value().asObject(), "neg3_froude.json" );
		CHECK( !res3 && res3.error().code == ConfigErrorCode::RangeViolation );

		// Neg 4: Negative tidal amplitude rejected.
		const std::string badTide =
			replaceFirst( engBytes, "\"tidal_amplitude_m\": 1.4", "\"tidal_amplitude_m\": -1.4" );
		auto doc4 = parseConfigJson( badTide, "neg4_tide.json" );
		CHECK( static_cast<bool>( doc4 ) );
		auto res4 = HydrologicalWaterConfig::fromConfig( doc4.value().asObject(), "neg4_tide.json" );
		CHECK( !res4 && res4.error().code == ConfigErrorCode::RangeViolation );

		// Neg 5: Zero waterfall minimum drop rejected.
		const std::string badDrop =
			replaceFirst( engBytes, "\"waterfall_min_drop_m\": 2.0", "\"waterfall_min_drop_m\": 0.0" );
		auto doc5 = parseConfigJson( badDrop, "neg5_drop.json" );
		CHECK( static_cast<bool>( doc5 ) );
		auto res5 = HydrologicalWaterConfig::fromConfig( doc5.value().asObject(), "neg5_drop.json" );
		CHECK( !res5 && res5.error().code == ConfigErrorCode::RangeViolation );

		// Neg 6: Zero wave direction vector rejected.
		const std::string badDir =
			replaceFirst( engBytes, "\"ocean_wave_dir_xy\": [1.0, 0.0]", "\"ocean_wave_dir_xy\": [0.0, 0.0]" );
		auto doc6 = parseConfigJson( badDir, "neg6_dir.json" );
		CHECK( static_cast<bool>( doc6 ) );
		auto res6 = HydrologicalWaterConfig::fromConfig( doc6.value().asObject(), "neg6_dir.json" );
		CHECK( !res6 && res6.error().code == ConfigErrorCode::RangeViolation );
	}

	// Zero-cost disabled path proof: 0 host bytes, 0 VRAM bytes, no-op step & dry queries.
	{
		HydrologicalWaterConfig disCfg = outBaseCfg;
		disCfg.enabled = false;
		CHECK( disCfg.estimateGpuVramBytes() == 0ull );
		HydrologicalWaterSystem disSys( disCfg );
		CHECK( !disSys.isEnabled() );
		CHECK( disSys.allocatedHostBytes() == 0u );
		CHECK( disSys.beginRiverSpline() == kHydroInvalidIndex );
		disSys.solveNetwork();
		disSys.step( 0.016f );
		const WaterFlowCellGpu dry = disSys.sampleFlowAtWorldXY( 0.0f, 0.0f );
		CHECK( dry.waterDepthM == 0.0f );
		CHECK( dry.wetShoreline01 == 0.0f );
	}

	std::printf( "[PASS] Suite 0: ABI sizes verified | Engine config OK | upward override dim=320 | "
				 "6/6 negative controls rejected | VRAM=%.2f MiB (%.1fx leaner than UE 5.9 100 MiB)\n",
				 double( defaultVramBytes ) / ( 1024.0 * 1024.0 ),
				 double( kUeWaterPluginBaselineVramBytes ) / double( defaultVramBytes ) );
}

// ============================================================================
// SUITE 1: River Manning Hydraulics, Rapids Constriction Continuity,
//          Monotonic Elevation Enforcement & Confluence Conservation
// ============================================================================
void suite1ManningHydraulicsAndRapidsContinuity( const HydrologicalWaterConfig& baseCfg ) {
	HydrologicalWaterConfig cfg = baseCfg;
	cfg.worldBounds.enableOceanCoast = false;
	HydrologicalWaterSystem sys( cfg );

	// Verify pure Manning scaling: smoother lined canal flows strictly faster than rough rocky river.
	const float vCanal = computeChannelFlowSpeedMps( 25.0f, 10.0f, 2.0f, cfg.hydraulics.defaultManningRoughnessCanal,
													 0.004f, cfg.hydraulics.minHydraulicDepthM,
													 cfg.hydraulics.maxRiverSpeedMps );
	const float vRough = computeChannelFlowSpeedMps( 25.0f, 10.0f, 2.0f, cfg.hydraulics.defaultManningRoughnessStream,
													 0.004f, cfg.hydraulics.minHydraulicDepthM,
													 cfg.hydraulics.maxRiverSpeedMps );
	CHECK( vCanal > vRough * 1.25f );

	// Build a wide-to-narrow-gorge-to-wide mainstem river + tributary confluence.
	const uint32_t mainSpline = sys.beginRiverSpline();
	CHECK( mainSpline != kHydroInvalidIndex );

	const uint32_t n0 = sys.addRiverNode(
		makeRiverNode( -240.0f, 0.0f, 22.0f, 32.0f, 2.5f, 40.0f, 0.035f, mainSpline, kWaterRiver ) );
	const uint32_t n1 = sys.addRiverNode(
		makeRiverNode( -80.0f, 0.0f, 21.8f, 32.0f, 2.5f, 40.0f, 0.035f, mainSpline, kWaterRiver ) );
	const uint32_t n2 = sys.addRiverNode(
		makeRiverNode( -40.0f, 0.0f, 20.6f, 8.0f, 1.2f, 40.0f, 0.038f, mainSpline, kWaterRiver ) );
	const uint32_t n3 = sys.addRiverNode(
		makeRiverNode( 40.0f, 0.0f, 18.6f, 8.0f, 1.2f, 40.0f, 0.038f, mainSpline, kWaterRiver ) );
	// Intentionally authored ABOVE n3 (19.4 > 18.6) to prove solver enforces monotonic descent!
	const uint32_t n4 = sys.addRiverNode(
		makeRiverNode( 100.0f, 0.0f, 19.4f, 30.0f, 2.4f, 40.0f, 0.035f, mainSpline, kWaterRiver ) );
	const uint32_t n5 = sys.addRiverNode(
		makeRiverNode( 240.0f, 0.0f, 18.0f, 30.0f, 2.4f, 40.0f, 0.035f, mainSpline, kWaterRiver ) );

	CHECK( sys.connectRiverNodes( n0, n1 ) );
	CHECK( sys.connectRiverNodes( n1, n2 ) );
	CHECK( sys.connectRiverNodes( n2, n3 ) );
	CHECK( sys.connectRiverNodes( n3, n4 ) );
	CHECK( sys.connectRiverNodes( n4, n5 ) );

	// Add tributary stream merging at n3 (+16 m^3/s).
	const uint32_t tribSpline = sys.beginRiverSpline();
	const uint32_t t0 = sys.addRiverNode(
		makeRiverNode( 10.0f, 90.0f, 23.0f, 6.0f, 0.9f, 16.0f, 0.045f, tribSpline, kWaterStream ) );
	CHECK( sys.connectRiverNodes( t0, n3 ) );

	sys.solveNetwork();
	sys.bakeAllCpu();

	// 1. Verify strictly monotonic downstream water surface elevation along entire mainstem!
	const auto nodes = sys.riverNodes();
	const uint32_t chain[6] = { n0, n1, n2, n3, n4, n5 };
	for ( uint32_t k = 0u; k < 5u; ++k ) {
		CHECK( nodes[chain[k]].worldPosM.z > nodes[chain[k + 1u]].worldPosM.z );
	}
	// 2. Verify confluence discharge continuity: Q(n3) >= 40 + 16 = 56 m^3/s, propagating to n4, n5!
	CHECK( nodes[n3].dischargeM3S >= 55.99f );
	CHECK( nodes[n4].dischargeM3S >= 55.99f );
	CHECK( nodes[n5].dischargeM3S >= 55.99f );

	// 3. Compare wide calm upstream reach (-160, 0) vs narrow rapids gorge (0, 0) on baked flowmap!
	const WaterFlowCellGpu calmBaked = sys.sampleFlowAtWorldXY( -160.0f, 0.0f );
	const WaterFlowCellGpu gorgeBaked = sys.sampleFlowAtWorldXY( 0.0f, 0.0f );
	const float calmSpeed = std::hypot( calmBaked.velocityXY.x, calmBaked.velocityXY.y );
	const float gorgeSpeed = std::hypot( gorgeBaked.velocityXY.x, gorgeBaked.velocityXY.y );
	const float calmFroude = computeFroudeNumber( calmSpeed, calmBaked.waterDepthM, cfg.hydraulics.minHydraulicDepthM );
	const float gorgeFroude =
		computeFroudeNumber( gorgeSpeed, gorgeBaked.waterDepthM, cfg.hydraulics.minHydraulicDepthM );

	CHECK( calmBaked.waterDepthM > 1.5f );
	CHECK( gorgeBaked.waterDepthM > 0.4f );
	CHECK( gorgeSpeed > calmSpeed * 2.5f );
	CHECK( gorgeFroude > calmFroude * 2.5f );
	CHECK( gorgeBaked.foamWhitewater01 > calmBaked.foamWhitewater01 + 0.50f );
	CHECK( ( unpackWaterCellFlags( gorgeBaked.bodyKindAndFlags ) & kCellFlagRapids ) != 0u );

	// Verify river water surface also descends monotonically in the baked flowmap from upstream to downstream!
	const WaterFlowCellGpu downBaked = sys.sampleFlowAtWorldXY( 170.0f, 0.0f );
	CHECK( calmBaked.waterSurfaceZ > gorgeBaked.waterSurfaceZ );
	CHECK( gorgeBaked.waterSurfaceZ > downBaked.waterSurfaceZ );

	// Regression (v1_codex #3): Rerouting tributary t0 to a second river MUST clear its old +16 m^3/s
	// discharge from the original river instead of keeping stale derived inflow baked in!
	{
		const uint32_t altSpline = sys.beginRiverSpline();
		const uint32_t b0 = sys.addRiverNode(
			makeRiverNode( -40.0f, -120.0f, 22.0f, 12.0f, 1.5f, 10.0f, 0.035f, altSpline, kWaterRiver ) );
		const uint32_t b1 = sys.addRiverNode(
			makeRiverNode( 80.0f, -120.0f, 20.0f, 12.0f, 1.5f, 10.0f, 0.035f, altSpline, kWaterRiver ) );
		CHECK( sys.connectRiverNodes( b0, b1 ) );
		CHECK( sys.connectRiverNodes( t0, b1 ) );
		sys.solveNetwork();
		const auto rerouted = sys.riverNodes();
		CHECK_NEAR( rerouted[n3].dischargeM3S, 40.0f, 1.0e-3f );
		CHECK_NEAR( rerouted[n4].dischargeM3S, 40.0f, 1.0e-3f );
		CHECK_NEAR( rerouted[n5].dischargeM3S, 40.0f, 1.0e-3f );
		CHECK_NEAR( rerouted[b1].dischargeM3S, 26.0f, 1.0e-3f );
	}

	std::printf( "[PASS] Suite 1: calm=%.2f m/s (Fr=%.2f, foam=%.2f) -> gorge=%.2f m/s (Fr=%.2f, foam=%.2f) | "
				 "canal=%.2f > stream=%.2f m/s | confluence Q=%.1f m^3/s | monotonic Z verified\n",
				 calmSpeed, calmFroude, calmBaked.foamWhitewater01, gorgeSpeed, gorgeFroude,
				 gorgeBaked.foamWhitewater01, vCanal, vRough, nodes[n3].dischargeM3S );
}

// ============================================================================
// SUITE 2: Potential-Flow Obstacle Deflection (Bridge Pier, Boulder & Island)
//          Zero Normal Penetration + Smooth Tangential Flow + Downstream Wake
// ============================================================================
void suite2PotentialFlowObstacleDeflection( const HydrologicalWaterConfig& baseCfg ) {
	HydrologicalWaterConfig cfg = baseCfg;
	cfg.worldBounds.enableOceanCoast = false;
	HydrologicalWaterSystem sys( cfg );

	const uint32_t sId = sys.beginRiverSpline();
	const uint32_t n0 = sys.addRiverNode(
		makeRiverNode( -220.0f, 0.0f, 12.0f, 64.0f, 2.5f, 320.0f, 0.030f, sId, kWaterRiver ) );
	const uint32_t n1 = sys.addRiverNode(
		makeRiverNode( 220.0f, 0.0f, 9.8f, 64.0f, 2.5f, 320.0f, 0.030f, sId, kWaterRiver ) );
	CHECK( sys.connectRiverNodes( n0, n1 ) );

	// Circular bridge pier in mid-channel + streamlined elliptical river island downstream.
	const float pierR = 6.0f;
	(void)sys.addFlowObstacle( makeFlowObstacle( 0.0f, 0.0f, pierR, 8.0f, 0.85f, kObsBridgePier, 1.0f, true ) );
	const float islA = 12.0f;
	const float islRatio = 0.50f;
	const float islB = islA * islRatio;
	(void)sys.addFlowObstacle(
		makeFlowObstacle( 100.0f, 0.0f, islA, 6.0f, 0.65f, kObsIsland, islRatio, true ) );

	sys.solveNetwork();
	sys.setTimeSec( 1.25f );
	sys.bakeAllCpu();

	// 1. Clean ambient upstream flow reference.
	const WaterFlowCellGpu upFlow = sys.evaluateAnalyticalFlowAtWorldXY( -70.0f, 0.0f );
	const float uAmbient = upFlow.velocityXY.x;
	CHECK( uAmbient > 2.0f );
	CHECK( std::fabs( upFlow.velocityXY.y ) < 0.05f );

	// 2. Emergent pier & island interiors are dry zero-velocity footprints.
	const WaterFlowCellGpu pierInside = sys.evaluateAnalyticalFlowAtWorldXY( 0.0f, 0.0f );
	const WaterFlowCellGpu islInside = sys.evaluateAnalyticalFlowAtWorldXY( 100.0f, 0.0f );
	CHECK( pierInside.waterDepthM == 0.0f );
	CHECK( pierInside.velocityXY.x == 0.0f && pierInside.velocityXY.y == 0.0f );
	CHECK( islInside.waterDepthM == 0.0f );

	// 3. Exact zero normal penetration around the full circular pier perimeter (r = R + 1e-4)!
	float maxCircleNormalPen = 0.0f;
	for ( uint32_t k = 0u; k < 16u; ++k ) {
		const float theta = ( kHwTwoPi * float( k ) ) / 16.0f;
		const float rProbe = pierR + 1.0e-4f;
		const float px = rProbe * std::cos( theta );
		const float py = rProbe * std::sin( theta );
		const WaterFlowCellGpu c = sys.evaluateAnalyticalFlowAtWorldXY( px, py );
		CHECK( c.waterDepthM > 0.5f );
		const float vDotN = c.velocityXY.x * std::cos( theta ) + c.velocityXY.y * std::sin( theta );
		maxCircleNormalPen = std::max( maxCircleNormalPen, std::fabs( vDotN ) );
	}
	CHECK( maxCircleNormalPen < 1.0e-3f );

	// 4. Exact zero normal penetration around streamlined elliptical island boundary (Joukowski potential)!
	float maxEllipNormalPen = 0.0f;
	for ( uint32_t k = 0u; k < 16u; ++k ) {
		const float theta = ( kHwTwoPi * float( k ) ) / 16.0f;
		const float scale = 1.0002f;
		const float lx = scale * islA * std::cos( theta );
		const float ly = scale * islB * std::sin( theta );
		// Exact unit outward normal to ellipse (x/a)^2 + (y/b)^2 = 1.
		const float gx = std::cos( theta ) / islA;
		const float gy = std::sin( theta ) / islB;
		const float gLen = std::hypot( gx, gy );
		const float nx = gx / gLen;
		const float ny = gy / gLen;
		const WaterFlowCellGpu c = sys.evaluateAnalyticalFlowAtWorldXY( 100.0f + lx, ly );
		CHECK( c.waterDepthM > 0.5f );
		const float vDotN = c.velocityXY.x * nx + c.velocityXY.y * ny;
		maxEllipNormalPen = std::max( maxEllipNormalPen, std::fabs( vDotN ) );
	}
	CHECK( maxEllipNormalPen < 5.0e-3f );

	// 5. Smooth tangential deflection: upstream shoulders bend outward, flanks accelerate (~2x)!
	const WaterFlowCellGpu shoulderPos = sys.evaluateAnalyticalFlowAtWorldXY( -5.0f, 5.0f );
	const WaterFlowCellGpu shoulderNeg = sys.evaluateAnalyticalFlowAtWorldXY( -5.0f, -5.0f );
	const WaterFlowCellGpu flankTop = sys.evaluateAnalyticalFlowAtWorldXY( 0.0f, pierR + 0.05f );
	CHECK( shoulderPos.velocityXY.y > 0.40f );
	CHECK( shoulderNeg.velocityXY.y < -0.40f );
	CHECK( flankTop.velocityXY.x > uAmbient * 1.65f );

	// 6. Downstream von Karman wake: elevated foam trail, non-zero curl & obstacle-wake flag!
	const WaterFlowCellGpu wakePoint = sys.evaluateAnalyticalFlowAtWorldXY( 16.0f, 1.5f );
	const WaterFlowCellGpu wakeBaked = sys.sampleFlowAtWorldXY( 16.0f, 1.5f );
	CHECK( wakePoint.foamWhitewater01 > upFlow.foamWhitewater01 + 0.15f );
	CHECK( std::fabs( wakePoint.turbulenceCurl ) > 0.05f );
	CHECK( ( unpackWaterCellFlags( wakePoint.bodyKindAndFlags ) & kCellFlagObstacleWake ) != 0u );
	CHECK( wakeBaked.foamWhitewater01 > upFlow.foamWhitewater01 + 0.10f );

	std::printf( "[PASS] Suite 2: pier max|v.n|=%.2e | island max|v.n|=%.2e | flank=%.2f vs ambient=%.2f m/s | "
				 "wake foam=%.3f > up=%.3f, curl=%.3f/s\n",
				 maxCircleNormalPen, maxEllipNormalPen, flankTop.velocityXY.x, uAmbient,
				 wakePoint.foamWhitewater01, upFlow.foamWhitewater01, wakePoint.turbulenceCurl );
}

// ============================================================================
// SUITE 3: Elevation-Consistent Lake Basin Solver & Automatic Waterfall
//          Spillway Detection, Ballistic Sheet Trajectory & Plunge Emitters
// ============================================================================
void suite3LakeBasinAndAutomaticWaterfallSpillway( const HydrologicalWaterConfig& baseCfg ) {
	HydrologicalWaterConfig cfg = baseCfg;
	cfg.worldBounds.enableOceanCoast = false;
	HydrologicalWaterSystem sys( cfg );

	// Sculpted terrain:
	//  - Mountain plateau (x <= -2) at 28.0 m containing a circular lake crater centered at (-140, 0),
	//    radius 60 m, floor dipping smoothly to 18.0 m (exact rim height = 28.0 m).
	//  - River gorge incised to 23.0 m leading to a sheer cliff at x = 0 dropping 14.0 m to canyon at 12.0 m.
	sys.setTerrainFromHeightFunc( []( float wx, float wy ) noexcept -> float {
		// Lower canyon east of cliff (x >= 4).
		float baseZ = 28.0f;
		if ( wx > -2.0f ) {
			const float tCliff = std::clamp( ( wx + 2.0f ) / 6.0f, 0.0f, 1.0f );
			baseZ = 28.0f - 16.0f * tCliff; // 28 m -> 12 m cliff drop
		}
		// Lake crater depression on plateau.
		const float rLake = std::hypot( wx + 140.0f, wy );
		if ( rLake < 60.0f ) {
			const float u = rLake / 60.0f;
			baseZ = std::min( baseZ, 18.0f + 10.0f * u * u );
		}
		// Carved outflow river channel & lower canyon bed along y = 0.
		if ( wx > -75.0f && wx < 160.0f && std::fabs( wy ) < 16.0f ) {
			const float bedTarget = ( wx <= 0.0f ) ? 23.0f : 9.0f;
			baseZ = std::min( baseZ, bedTarget + 0.12f * wy * wy );
		}
		return baseZ;
	} );

	// Author mountain lake intentionally OVER-ELEVATED (35.0 m > 28.0 m crater rim!).
	const uint32_t lakeIdx =
		sys.addLakeBasin( makeLakeBasin( -140.0f, 0.0f, 60.0f, 60.0f, 35.0f, 16.0f, 4.0f, 1u, kWaterLake ) );
	CHECK( lakeIdx == 0u );

	// Author outflow river plunging over the sheer cliff (drop = 14.0 m over 4.0 m horizontal run!).
	const uint32_t sOut = sys.beginRiverSpline();
	const uint32_t r0 =
		sys.addRiverNode( makeRiverNode( -60.0f, 0.0f, 26.2f, 10.0f, 1.6f, 18.0f, 0.035f, sOut, kWaterRiver ) );
	const uint32_t r1 =
		sys.addRiverNode( makeRiverNode( 0.0f, 0.0f, 26.0f, 10.0f, 1.6f, 18.0f, 0.035f, sOut, kWaterRiver ) );
	const uint32_t r2 =
		sys.addRiverNode( makeRiverNode( 4.0f, 0.0f, 12.0f, 12.0f, 2.4f, 18.0f, 0.035f, sOut, kWaterRiver ) );
	const uint32_t r3 =
		sys.addRiverNode( makeRiverNode( 120.0f, 0.0f, 11.4f, 12.0f, 2.0f, 18.0f, 0.035f, sOut, kWaterRiver ) );
	CHECK( sys.connectRiverNodes( r0, r1 ) );
	CHECK( sys.connectRiverNodes( r1, r2 ) );
	CHECK( sys.connectRiverNodes( r2, r3 ) );

	// Negative-control gentle stream on lower plain (must NOT falsely trigger a waterfall!).
	const uint32_t sGentle = sys.beginRiverSpline();
	const uint32_t g0 = sys.addRiverNode(
		makeRiverNode( 40.0f, 160.0f, 12.0f, 5.0f, 0.7f, 4.0f, 0.045f, sGentle, kWaterStream ) );
	const uint32_t g1 = sys.addRiverNode(
		makeRiverNode( 160.0f, 160.0f, 11.0f, 5.0f, 0.7f, 4.0f, 0.045f, sGentle, kWaterStream ) );
	CHECK( sys.connectRiverNodes( g0, g1 ) );

	sys.solveNetwork();
	sys.bakeAllCpu();

	// 1. Verify Lake Basin rim clamping & strictly horizontal non-floating plane!
	const LakeBasinGpu& lake = sys.lakes()[lakeIdx];
	CHECK( ( lake.flags & kLakeFlagRimClamped ) != 0u );
	CHECK( lake.waterElevationM <= 28.0f - cfg.lakeBasin.rimFreeboardM + 0.05f );
	CHECK( lake.maxDepthM > 8.5f );

	const auto cells = sys.flowCells();
	const auto terrain = sys.terrainHeights();
	const HydrologyUniforms u = sys.buildUniforms();
	uint32_t lakeCellCount = 0u;
	uint32_t floatingViolations = 0u;
	float maxLakePlaneDev = 0.0f;
	for ( uint32_t y = 0u; y < u.gridDim; ++y ) {
		for ( uint32_t x = 0u; x < u.gridDim; ++x ) {
			const uint32_t idx = hw_detail::hwCellIndex( x, y, u.gridDim );
			const WaterFlowCellGpu& c = cells[idx];
			const HydroVec2 p = hw_detail::hwCellCenterXY( x, y, u );
			if ( ( unpackWaterCellFlags( c.bodyKindAndFlags ) & kCellFlagLakeBasin ) != 0u ) {
				++lakeCellCount;
				maxLakePlaneDev = std::max( maxLakePlaneDev, std::fabs( c.waterSurfaceZ - lake.waterElevationM ) );
				if ( terrain[idx] >= lake.waterElevationM + 1.0e-3f && c.waterDepthM > 1.0e-4f ) {
					++floatingViolations;
				}
			}
			// Check rim exterior around crater has zero floating lake water!
			const float rLake = std::hypot( p.x + 140.0f, p.y );
			if ( rLake > 62.0f && rLake < 80.0f && p.y > 25.0f && c.waterDepthM > 1.0e-4f ) {
				++floatingViolations;
			}
		}
	}
	CHECK( lakeCellCount > 400u );
	CHECK( maxLakePlaneDev < 1.0e-5f );
	CHECK( floatingViolations == 0u );

	// 2. Verify Automatic Waterfall Spillway Detection & Exact Ballistic Plunge Trajectory!
	const auto waterfalls = sys.waterfalls();
	CHECK( waterfalls.size() == 1u );
	if ( !waterfalls.empty() ) {
		const WaterfallSpillwayRecord& wf = waterfalls[0];
		CHECK( wf.sourceNodeIndex == r1 );
		CHECK_NEAR( wf.dropHeightM, 14.0f, 1.0e-3f );
		CHECK( wf.launchSpeedMps > 1.0f );

		const float expectedFallTime = std::sqrt( 2.0f * wf.dropHeightM / kHwGravityMps2 );
		const float expectedThrowDist = wf.launchSpeedMps * expectedFallTime;
		const float actualThrowDist =
			std::hypot( wf.plungePosM.x - wf.crestPosM.x, wf.plungePosM.y - wf.crestPosM.y );

		CHECK_NEAR( wf.freeFallTimeSec, expectedFallTime, 1.0e-4f );
		CHECK_NEAR( actualThrowDist, expectedThrowDist, 1.0e-4f );
		CHECK_NEAR( wf.plungePosM.z, wf.crestPosM.z - wf.dropHeightM, 1.0e-4f );

		// Verify mid-flight ballistic sheet parabola z(t) = z_0 - 0.5 * g * t^2.
		const float tMid = 0.5f * expectedFallTime;
		const HydroVec3 midPt = evalWaterfallBallisticPoint( wf, tMid );
		CHECK_NEAR( midPt.z, wf.crestPosM.z - 0.5f * kHwGravityMps2 * tMid * tMid, 1.0e-4f );
		CHECK_NEAR( std::hypot( midPt.x - wf.crestPosM.x, midPt.y - wf.crestPosM.y ), 0.5f * expectedThrowDist,
					1.0e-4f );

		// Verify physical plunge-pool emitters (foam, mist, acoustic roar dB, wet splash zone).
		CHECK( wf.foamIntensity01 > 0.50f );
		CHECK( wf.mistRadiusM > 10.0f );
		CHECK( wf.acousticRoarDb > 70.0f && wf.acousticRoarDb <= cfg.waterfalls.acousticRoarMaxDb );
		CHECK( wf.wetSplashRadiusM > wf.mistRadiusM );

		// Verify plunge-pool baked cell carries foam, wetness & plunge flag!
		const WaterFlowCellGpu plungeCell = sys.sampleFlowAtWorldXY( wf.plungePosM.x, wf.plungePosM.y );
		CHECK( plungeCell.foamWhitewater01 > 0.50f );
		CHECK( plungeCell.wetShoreline01 > 0.50f );
		CHECK( ( unpackWaterCellFlags( plungeCell.bodyKindAndFlags ) & kCellFlagWaterfallPlunge ) != 0u );

		std::printf( "[PASS] Suite 3: lake Z=%.2fm (clamped<28m, %u cells, dev=%.1e, 0 floating) | "
					 "waterfall H=%.1fm, v0=%.2fm/s, throw=%.2fm, mist=%.1fm, roar=%.1fdB, splash=%.1fm\n",
					 lake.waterElevationM, lakeCellCount, maxLakePlaneDev, wf.dropHeightM, wf.launchSpeedMps,
					 actualThrowDist, wf.mistRadiusM, wf.acousticRoarDb, wf.wetSplashRadiusM );
	}

	// Regression: Elevated mountain lake (+150 m) & sunken canyon lake (-80 m) shoreline bilinear sampling
	// MUST NOT blend waterSurfaceZ toward 0.0 m dry cells, and lake_circulation_speed_scale MUST scale flow!
	{
		HydrologicalWaterConfig shoreCfg = baseCfg;
		shoreCfg.worldBounds.enableOceanCoast = false;
		shoreCfg.lakeBasin.lakeCirculationSpeedScale = 0.25f;
		HydrologicalWaterSystem shoreSys( shoreCfg );
		shoreSys.setTerrainFromHeightFunc( []( float wx, float wy ) noexcept -> float {
			const float rHi = std::hypot( wx + 160.0f, wy );
			if ( rHi < 40.0f ) {
				return 140.0f + 20.0f * ( rHi / 40.0f ) * ( rHi / 40.0f ); // floor 140 m, rim 160 m
			}
			const float rLo = std::hypot( wx - 160.0f, wy );
			if ( rLo < 40.0f ) {
				return -90.0f + 20.0f * ( rLo / 40.0f ) * ( rLo / 40.0f ); // floor -90 m, rim -70 m
			}
			return ( wx < 0.0f ) ? 160.0f : -70.0f;
		} );
		(void)shoreSys.addLakeBasin(
			makeLakeBasin( -160.0f, 0.0f, 40.0f, 40.0f, 150.0f, 10.0f, 3.0f, 10u, kWaterLake ) );
		(void)shoreSys.addLakeBasin(
			makeLakeBasin( 160.0f, 0.0f, 40.0f, 40.0f, -80.0f, 10.0f, 3.0f, 11u, kWaterLake ) );
		// Add inflow river into elevated lake so circulation speed is non-zero.
		const uint32_t sIn = shoreSys.beginRiverSpline();
		const uint32_t in0 = shoreSys.addRiverNode(
			makeRiverNode( -240.0f, 0.0f, 154.0f, 8.0f, 1.5f, 45.0f, 0.035f, sIn, kWaterRiver ) );
		const uint32_t in1 = shoreSys.addRiverNode(
			makeRiverNode( -180.0f, 0.0f, 150.0f, 8.0f, 1.5f, 45.0f, 0.035f, sIn, kWaterRiver ) );
		CHECK( shoreSys.connectRiverNodes( in0, in1 ) );

		shoreSys.solveNetwork();
		shoreSys.bakeAllCpu();

		// Probe right across the shoreline transition (where 1-3 bilinear corners are wet and others dry).
		// Elevated lake terrain crosses 150 m at r = 40 * sqrt(0.5) = 28.28 m -> wx = -160 + 28 = -132 m.
		bool sawElevatedShore = false;
		for ( float ox = 20.0f; ox <= 32.0f; ox += 1.0f ) {
			const WaterFlowCellGpu c = shoreSys.sampleFlowAtWorldXY( -160.0f + ox, 0.0f );
			if ( c.waterDepthM > 1.0e-4f ) {
				CHECK_NEAR( c.waterSurfaceZ, 150.0f, 0.10f );
				sawElevatedShore = true;
			}
		}
		CHECK( sawElevatedShore );

		bool sawSunkenShore = false;
		for ( float ox = 20.0f; ox <= 32.0f; ox += 1.0f ) {
			const WaterFlowCellGpu c = shoreSys.sampleFlowAtWorldXY( 160.0f + ox, 0.0f );
			if ( c.waterDepthM > 1.0e-4f ) {
				CHECK_NEAR( c.waterSurfaceZ, -80.0f, 0.10f );
				sawSunkenShore = true;
			}
		}
		CHECK( sawSunkenShore );

		// Verify lake_circulation_speed_scale is plumbed into HydrologyUniforms & controls lake flow speed!
		const float speedScale025 = shoreSys.sampleFlowAtWorldXY( -160.0f, 0.0f ).velocityXY.x;
		CHECK( speedScale025 > 0.005f );
		CHECK_NEAR( shoreSys.buildUniforms().lakeCirculationSpeedScale, 0.25f, 1.0e-6f );

		shoreCfg.lakeBasin.lakeCirculationSpeedScale = 1.0f;
		HydrologicalWaterSystem shoreSysFast( shoreCfg );
		shoreSysFast.setTerrainFromHeightFunc( []( float wx, float wy ) noexcept -> float {
			const float rHi = std::hypot( wx + 160.0f, wy );
			if ( rHi < 40.0f ) {
				return 140.0f + 20.0f * ( rHi / 40.0f ) * ( rHi / 40.0f );
			}
			return 160.0f;
		} );
		(void)shoreSysFast.addLakeBasin(
			makeLakeBasin( -160.0f, 0.0f, 40.0f, 40.0f, 150.0f, 10.0f, 3.0f, 10u, kWaterLake ) );
		const uint32_t sInF = shoreSysFast.beginRiverSpline();
		const uint32_t in0F = shoreSysFast.addRiverNode(
			makeRiverNode( -240.0f, 0.0f, 154.0f, 8.0f, 1.5f, 45.0f, 0.035f, sInF, kWaterRiver ) );
		const uint32_t in1F = shoreSysFast.addRiverNode(
			makeRiverNode( -180.0f, 0.0f, 150.0f, 8.0f, 1.5f, 45.0f, 0.035f, sInF, kWaterRiver ) );
		CHECK( shoreSysFast.connectRiverNodes( in0F, in1F ) );
		shoreSysFast.solveNetwork();
		shoreSysFast.bakeAllCpu();
		const float speedScale100 = shoreSysFast.sampleFlowAtWorldXY( -160.0f, 0.0f ).velocityXY.x;
		CHECK( speedScale100 > speedScale025 * 3.0f );
	}
}

// ============================================================================
// SUITE 4: Dynamic Intertidal & Swash Wet-Shoreline Margin + Cross-System
//          Coupling (PhysicalFieldBus, SurfaceLiquidField, OceanSpectrumCoupler)
// ============================================================================
void suite4IntertidalSwashAndCrossSystemCoupling( const HydrologicalWaterConfig& baseCfg ) {
	HydrologicalWaterConfig cfg = baseCfg;
	cfg.worldBounds.enableOceanCoast = true;
	cfg.intertidal.enableIntertidalSwash = true;
	HydrologicalWaterSystem sys( cfg );
	sys.setAutoAdvanceTide( false );

	// Smooth coastal beach sloping linearly inland along +X: terrainZ(x) = 0.025 * x.
	// At x = -200 -> -5.0 m (ocean); x = 0 -> 0.0 m (MSL); x = +200 -> +5.0 m (dry dunes).
	sys.setTerrainFromHeightFunc( []( float wx, float ) noexcept -> float { return 0.025f * wx; } );

	auto measureTideBand = [&]( float phaseRad, uint32_t& outSubmerged, float& outMaxWetX ) {
		sys.setTidalPhaseRad( phaseRad );
		sys.setTimeSec( 0.0f );
		sys.bakeAllCpu();
		const auto cells = sys.flowCells();
		const HydrologyUniforms u = sys.buildUniforms();
		outSubmerged = 0u;
		outMaxWetX = -1.0e9f;
		for ( uint32_t y = 0u; y < u.gridDim; ++y ) {
			for ( uint32_t x = 0u; x < u.gridDim; ++x ) {
				const WaterFlowCellGpu& c = cells[hw_detail::hwCellIndex( x, y, u.gridDim )];
				const HydroVec2 p = hw_detail::hwCellCenterXY( x, y, u );
				if ( c.waterDepthM > 1.0e-4f && unpackWaterCellKind( c.bodyKindAndFlags ) == kWaterOceanCoast ) {
					++outSubmerged;
				}
				if ( c.wetShoreline01 > 0.15f ) {
					outMaxWetX = std::max( outMaxWetX, p.x );
				}
			}
		}
	};

	// 1. Low tide (-pi/2 -> Z = -1.4 m) vs High tide (+pi/2 -> Z = +1.4 m).
	uint32_t lowSub = 0u;
	float lowMaxWetX = 0.0f;
	measureTideBand( -kHwHalfPi, lowSub, lowMaxWetX );

	uint32_t highSub = 0u;
	float highMaxWetX = 0.0f;
	measureTideBand( +kHwHalfPi, highSub, highMaxWetX );

	// High tide strictly expands submerged coastline & wet shoreline band outward/inland!
	CHECK( highSub > lowSub );
	CHECK( highMaxWetX > lowMaxWetX + 90.0f );

	// 2. Swash zone strictly ABOVE high-tide waterline stays damp across the entire wave cycle!
	// High tide waterline is at Z = +1.40 m (x = +56 m). Probe x = +68 m -> Z = +1.70 m (+0.30 m above waterline).
	float minSwashWetAcrossCycle = 1.0f;
	for ( uint32_t k = 0u; k < 8u; ++k ) {
		sys.setTimeSec( ( float( k ) / 8.0f ) * cfg.intertidal.swashPeriodSec );
		sys.bakeAllCpu();
		const WaterFlowCellGpu swashCell = sys.sampleFlowAtWorldXY( 68.0f, 0.0f );
		CHECK( swashCell.waterDepthM == 0.0f );
		CHECK( ( unpackWaterCellFlags( swashCell.bodyKindAndFlags ) & kCellFlagIntertidalSwash ) != 0u );
		minSwashWetAcrossCycle = std::min( minSwashWetAcrossCycle, swashCell.wetShoreline01 );
	}
	CHECK( minSwashWetAcrossCycle >= 0.25f );

	// High inland dunes remain completely dry.
	const WaterFlowCellGpu dryDune = sys.sampleFlowAtWorldXY( 220.0f, 0.0f );
	CHECK( dryDune.waterDepthM == 0.0f );
	CHECK( dryDune.wetShoreline01 == 0.0f );

	// 3. Seamless Coupling: PhysicalFieldBus + SurfaceLiquidField + OceanSpectrumCoupler!
	PhysicalFieldBus bus;
	PhysicalFieldBusConfig busCfg{};
	bus.initialize( busCfg );
	bus.beginFrame();
	CHECK( sys.attachToPhysicalFieldBus( bus ) );

	const VelocityPressureSample vpOcean =
		bus.velocityPressure().sampleVelocityPressure( simd_float3{ -100.0f, 0.0f, -0.5f } );
	CHECK( ( vpOcean.mediumFlags & kMediumLiquid ) != 0u );
	CHECK_NEAR( vpOcean.densityKgM3, kHwSeawaterDensityKgM3, 1.0e-2f );
	CHECK( vpOcean.overpressurePa > 1000.0f );

	// Regression (v1_codex #5): Points strictly BELOW the seabed/riverbed (z = -100 m under bed at -2.5 m)
	// MUST NOT return submerged liquid water!
	const VelocityPressureSample vpBelowBed =
		bus.velocityPressure().sampleVelocityPressure( simd_float3{ -100.0f, 0.0f, -100.0f } );
	CHECK( ( vpBelowBed.mediumFlags & kMediumLiquid ) == 0u );
	CHECK( vpBelowBed.overpressurePa == 0.0f );

	const SurfaceLiquidSample slSwash =
		bus.surfaceLiquid().sampleSurfaceLiquid( simd_float3{ 68.0f, 0.0f, 1.7f } );
	CHECK( slSwash.poreSaturation01 >= 0.25f );
	CHECK( slSwash.primarySpeciesId == kLiquidSpeciesSaltBrine );

	const uint32_t pushedDeposits = sys.exportWetShorelineToPhysicalFieldBus( bus );
	CHECK( pushedDeposits > 0u );
	const auto drainedDeposits = bus.surfaceLiquid().drainSurfaceDeposits();
	CHECK( drainedDeposits.size() == pushedDeposits );
	CHECK( unpackDepositSpeciesId( drainedDeposits[0].speciesAndFlags ) == kLiquidSpeciesSaltBrine );

	// Direct SurfaceLiquidField cell patch handoff across shoreline (x in [52..116]).
	std::vector<SurfaceLiquidCell> slfPatch( 16u * 16u, makeEmptySurfaceLiquidCell() );
	const uint32_t wettedSlf =
		sys.exportWetShorelineToSurfaceLiquidCells( slfPatch, 16u, 16u, 52.0f, -32.0f, 4.0f, 0.05f );
	CHECK( wettedSlf > 0u );
	const SurfaceLiquidCell& swashSlf = slfPatch[8u * 16u + 4u]; // x = 52 + 4.5*4 = 70 m (swash band!)
	const SurfaceLiquidCell& drySlf = slfPatch[8u * 16u + 15u];  // x = 52 + 15.5*4 = 114 m (dry dune!)
	CHECK( swashSlf.hFilmM > 0.0f && swashSlf.hSubM > 0.0f );
	CHECK( cellPrimarySpecies( swashSlf ) == engine::physics::thermo::kLiquidSpeciesSeawaterBrine );
	CHECK( drySlf.hFilmM == 0.0f && drySlf.hSubM == 0.0f );

	// OceanSpectrumCoupler coastal wave superposition handoff.
	OceanSurfaceSample oceanWave{};
	oceanWave.displacementM = OceanVec3{ 0.1f, 0.0f, 0.45f };
	oceanWave.orbitalVelMps = OceanVec2{ 0.85f, 0.20f };
	oceanWave.foam01 = 0.78f;
	const WaterFlowCellGpu baseCoast = sys.sampleFlowAtWorldXY( -100.0f, 0.0f );
	const WaterFlowCellGpu coupledCoast = sys.coupleOceanSurfaceSample( -100.0f, 0.0f, oceanWave );
	CHECK_NEAR( coupledCoast.waterSurfaceZ, baseCoast.waterSurfaceZ + 0.45f, 1.0e-4f );
	CHECK_NEAR( coupledCoast.velocityXY.x, baseCoast.velocityXY.x + 0.85f, 1.0e-4f );
	CHECK( coupledCoast.foamWhitewater01 >= 0.78f - 1.0e-4f );

	sys.detachFromPhysicalFieldBus( bus );

	// Regression (v1_codex #4 & UAF safety): Rebinding attachToPhysicalFieldBus(bus2) MUST detach from
	// bus1 (NEVER remove an unrelated producer on bus2!), and ~HydrologicalWaterSystem() MUST auto-detach!
	{
		PhysicalFieldBus bus1;
		PhysicalFieldBus bus2;
		bus1.initialize( busCfg );
		bus2.initialize( busCfg );
		bus1.beginFrame();
		bus2.beginFrame();

		auto sentinelCb = []( void*, simd_float3, VelocityPressureSample& out ) noexcept -> bool {
			out.velX = 7.77f;
			out.densityKgM3 = 1.225f;
			out.mediumFlags = kMediumGas;
			return true;
		};
		const ProducerHandle sentinelH = bus2.velocityPressure().registerProducer( sentinelCb, nullptr );
		CHECK( sentinelH != kInvalidProducerHandle );

		{
			HydrologicalWaterSystem scopedSys( cfg );
			scopedSys.setAutoAdvanceTide( false );
			scopedSys.setTerrainFromHeightFunc( []( float wx, float ) noexcept -> float { return 0.025f * wx; } );
			scopedSys.setTidalPhaseRad( +kHwHalfPi );
			scopedSys.bakeAllCpu();

			CHECK( scopedSys.attachToPhysicalFieldBus( bus1 ) );
			CHECK( ( bus1.velocityPressure().sampleVelocityPressure( simd_float3{ -100.0f, 0.0f, -0.5f } ).mediumFlags &
					 kMediumLiquid ) != 0u );

			// Rebind to bus2: bus1 loses scopedSys, bus2 keeps sentinel AND gains scopedSys!
			CHECK( scopedSys.attachToPhysicalFieldBus( bus2 ) );
			CHECK( ( bus1.velocityPressure().sampleVelocityPressure( simd_float3{ -100.0f, 0.0f, -0.5f } ).mediumFlags &
					 kMediumLiquid ) == 0u );
			const VelocityPressureSample dryProbeBus2 =
				bus2.velocityPressure().sampleVelocityPressure( simd_float3{ 220.0f, 0.0f, 10.0f } );
			CHECK_NEAR( dryProbeBus2.velX, 7.77f, 1.0e-4f );
			CHECK( ( bus2.velocityPressure().sampleVelocityPressure( simd_float3{ -100.0f, 0.0f, -0.5f } ).mediumFlags &
					 kMediumLiquid ) != 0u );
		}
		// After scopedSys destruction, bus2 MUST be cleanly detached (no UAF!) while sentinel still works!
		const VelocityPressureSample postDtorBus2 =
			bus2.velocityPressure().sampleVelocityPressure( simd_float3{ -100.0f, 0.0f, -0.5f } );
		CHECK( ( postDtorBus2.mediumFlags & kMediumLiquid ) == 0u );
		CHECK_NEAR( postDtorBus2.velX, 7.77f, 1.0e-4f );
		(void)bus2.velocityPressure().unregisterProducer( sentinelH );
	}

	std::printf( "[PASS] Suite 4: lowTide maxWetX=%.1fm (%u sub) -> highTide maxWetX=%.1fm (%u sub) | "
				 "above-waterline swash minWet=%.2f | Bus deposits=%u, SLF wetted=%u\n",
				 lowMaxWetX, lowSub, highMaxWetX, highSub, minSwashWetAcrossCycle, pushedDeposits, wettedSlf );
}

// ============================================================================
// SUITE 5: Live Metal 3.1 GPU Compute + CPU <-> GPU Parity (maxErr < 1e-4) +
//          VRAM < 10 MiB Audit + 0 Steady-State Allocs + 0 NaN/Inf
// ============================================================================
void suite5MetalGpuParityAndZeroAlloc( const HydrologicalWaterConfig& baseCfg ) {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		CHECK( gpu != nil );
		if ( gpu == nil ) {
			return;
		}
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		CHECK( queue != nil );

		const auto root = engine::core::detail::discoverConfigRoot( {} );
		const auto headerPath = root / "Engine" / "World" / "OpenWorld" / "HydrologicalWaterBodiesEngine.h";
		const auto metalPath = root / "Engine" / "World" / "OpenWorld" / "HydrologicalWaterBodiesEngine.metal";
		const std::string mergedSrc =
			loadMergedMetalSource( headerPath, metalPath, "#include \"HydrologicalWaterBodiesEngine.h\"" );

		MTLCompileOptions* opts = [MTLCompileOptions new];
		opts.languageVersion = MTLLanguageVersion3_1;
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
		NSError* err = nil;
		id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:mergedSrc.c_str()]
											   options:opts
												 error:&err];
		CHECK( err == nil );
		if ( lib == nil ) {
			std::cerr << "[FAIL] Metal 3.1 compile error: "
					  << ( err ? err.localizedDescription.UTF8String : "unknown" ) << "\n";
			++gFailures;
			return;
		}

		// Disabled GPU engine allocates 0 VRAM bytes.
		{
			HydrologicalWaterConfig disCfg = baseCfg;
			disCfg.enabled = false;
			HydrologyGpuEngine disGpu;
			disGpu.init( gpu, queue, lib, disCfg );
			CHECK( !disGpu.isEnabled() );
			CHECK( disGpu.vramBytesAllocated() == 0ull );
		}

		// Enabled GPU engine VRAM audit (< 10 MiB and >= 10x leaner than UE 5.9 Water Plugin).
		HydrologyGpuEngine gpuEng;
		gpuEng.init( gpu, queue, lib, baseCfg );
		CHECK( gpuEng.isEnabled() );
		CHECK( gpuEng.vramBytesAllocated() > 0ull );
		CHECK( gpuEng.vramBytesAllocated() < 10ull * 1024ull * 1024ull );
		CHECK( gpuEng.vramBytesAllocated() * 10ull <= kUeWaterPluginBaselineVramBytes );

		// Build a comprehensive open-world scene combining ALL hydrological features simultaneously:
		//  - Coastal beach (west) with intertidal swash
		//  - Mountain crater lake (east plateau)
		//  - Meandering river with narrow rapids gorge, bridge pier & boulder obstacles, and cliff waterfall!
		HydrologicalWaterSystem host( baseCfg );
		host.setTerrainFromHeightFunc( []( float wx, float wy ) noexcept -> float {
			// West ocean coast sloping up to inland canyon, then cliff up to east mountain plateau.
			float z = 0.0f;
			if ( wx < -160.0f ) {
				z = ( wx + 220.0f ) * 0.03f; // -8.7 m .. +1.8 m coastal beach
			} else if ( wx < 60.0f ) {
				z = 1.8f + ( wx + 160.0f ) * 0.045f; // gentle valley up to 11.7 m
			} else if ( wx < 72.0f ) {
				const float t = ( wx - 60.0f ) / 12.0f;
				z = 11.7f + 16.3f * t; // sheer cliff to 28.0 m plateau
			} else {
				z = 28.0f;
			}
			// Mountain crater lake at (+220, 0), radius 65 m.
			const float rLake = std::hypot( wx - 220.0f, wy );
			if ( rLake < 65.0f ) {
				const float u = rLake / 65.0f;
				z = std::min( z, 18.0f + 10.0f * u * u );
			}
			// River valley cut along y = 20 * sin(x * 0.01).
			const float riverY = 20.0f * std::sin( wx * 0.01f );
			const float dRiv = std::fabs( wy - riverY );
			if ( wx > -220.0f && wx < 180.0f && dRiv < 20.0f ) {
				const float bedZ = ( wx >= 66.0f ) ? 23.0f : std::max( -1.0f, z - 3.5f );
				z = std::min( z, bedZ + 0.06f * dRiv * dRiv );
			}
			return z;
		} );

		// Crater lake on east plateau (rim-clamped automatically by solver).
		(void)host.addLakeBasin( makeLakeBasin( 220.0f, 0.0f, 65.0f, 65.0f, 33.0f, 12.0f, 4.0f, 1u, kWaterLake ) );

		// River flowing west from plateau -> waterfall cliff -> gorge rapids -> coastal estuary.
		const uint32_t sMain = host.beginRiverSpline();
		const uint32_t n0 = host.addRiverNode(
			makeRiverNode( 150.0f, 20.0f, 26.4f, 14.0f, 1.8f, 28.0f, 0.035f, sMain, kWaterRiver ) );
		const uint32_t n1 = host.addRiverNode(
			makeRiverNode( 70.0f, 12.0f, 26.0f, 12.0f, 1.6f, 28.0f, 0.035f, sMain, kWaterRiver ) );
		const uint32_t n2 = host.addRiverNode(
			makeRiverNode( 64.0f, 11.0f, 12.5f, 14.0f, 2.2f, 28.0f, 0.035f, sMain, kWaterRiver ) );
		const uint32_t n3 = host.addRiverNode(
			makeRiverNode( -20.0f, -4.0f, 8.5f, 7.5f, 1.2f, 28.0f, 0.040f, sMain, kWaterRiver ) );
		const uint32_t n4 = host.addRiverNode(
			makeRiverNode( -120.0f, -18.0f, 3.8f, 22.0f, 2.2f, 28.0f, 0.032f, sMain, kWaterRiver ) );
		const uint32_t n5 = host.addRiverNode(
			makeRiverNode( -210.0f, -17.0f, 0.6f, 30.0f, 2.4f, 28.0f, 0.030f, sMain, kWaterRiver ) );
		CHECK( host.connectRiverNodes( n0, n1 ) );
		CHECK( host.connectRiverNodes( n1, n2 ) );
		CHECK( host.connectRiverNodes( n2, n3 ) );
		CHECK( host.connectRiverNodes( n3, n4 ) );
		CHECK( host.connectRiverNodes( n4, n5 ) );

		// Bridge pier & boulder obstacles inside river.
		(void)host.addFlowObstacle(
			makeFlowObstacle( -120.0f, -18.0f, 4.5f, 6.0f, 0.80f, kObsBridgePier, 0.65f, true ) );
		(void)host.addFlowObstacle(
			makeFlowObstacle( -70.0f, -11.0f, 3.0f, 4.0f, 0.95f, kObsBoulder, 1.0f, true ) );

		// Pre-allocate bus & SLF patch BEFORE zero-alloc steady-state probe.
		PhysicalFieldBus bus;
		PhysicalFieldBusConfig busCfg{};
		bus.initialize( busCfg );
		std::vector<SurfaceLiquidCell> slfPatch( 16u * 16u, makeEmptySurfaceLiquidCell() );

		// Warm one frame then verify 0 steady-state heap allocations across the full CPU pipeline!
		host.setTidalPhaseRad( 0.85f );
		host.solveNetwork();
		host.step( 0.016f );

		uint64_t steadyAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			bus.beginFrame();
			host.solveNetwork();
			host.step( 0.016f );
			(void)host.sampleFlowAtWorldXY( -70.0f, -11.0f );
			(void)host.exportWetShorelineToPhysicalFieldBus( bus );
			(void)host.exportWaterfallAcousticImpulsesToBus( bus );
			(void)host.exportWetShorelineToSurfaceLiquidCells( slfPatch, 16u, 16u, -240.0f, -32.0f, 4.0f, 0.016f );
			steadyAllocs = probe.allocations();
		}
		CHECK( steadyAllocs == 0ull );
		CHECK( host.waterfalls().size() == 1u );

		// Upload live host state & execute BOTH Metal 3.1 compute kernels on M5 Max GPU!
		const HydrologyUniforms u = host.buildUniforms();
		gpuEng.uploadFromHost( host );
		const double gpuMs = gpuEng.dispatchBakeAndSwash( u );

		// Compare EVERY cell across BOTH Pass 1 (bake) and Pass 2 (tide/swash) for < 1e-4 parity & 0 NaN/Inf!
		const auto cpuPass1 = host.flowCellsIntermediate();
		const auto gpuPass1 = gpuEng.flowCellsIntermediateSpan();
		const auto cpuFinal = host.flowCells();
		const auto gpuFinal = gpuEng.flowCellsSpan();
		CHECK( cpuPass1.size() == gpuPass1.size() );
		CHECK( cpuFinal.size() == gpuFinal.size() );

		float maxPass1Err = 0.0f;
		float maxFinalErr = 0.0f;
		uint32_t nonFiniteCount = 0u;
		uint32_t flagMismatchCount = 0u;
		uint32_t activeSubmerged = 0u;
		uint32_t activeSwash = 0u;
		uint32_t activePlunge = 0u;
		uint32_t activeWake = 0u;

		auto accumParity = [&]( const WaterFlowCellGpu& c, const WaterFlowCellGpu& g, float& maxErr ) {
			if ( !std::isfinite( g.waterSurfaceZ ) || !std::isfinite( g.waterDepthM ) ||
				 !std::isfinite( g.velocityXY.x ) || !std::isfinite( g.velocityXY.y ) ||
				 !std::isfinite( g.foamWhitewater01 ) || !std::isfinite( g.wetShoreline01 ) ||
				 !std::isfinite( g.turbulenceCurl ) ) {
				++nonFiniteCount;
				return;
			}
			maxErr = std::max( maxErr, relDiff( c.waterSurfaceZ, g.waterSurfaceZ ) );
			maxErr = std::max( maxErr, relDiff( c.waterDepthM, g.waterDepthM ) );
			maxErr = std::max( maxErr, relDiff( c.velocityXY.x, g.velocityXY.x ) );
			maxErr = std::max( maxErr, relDiff( c.velocityXY.y, g.velocityXY.y ) );
			maxErr = std::max( maxErr, std::fabs( c.foamWhitewater01 - g.foamWhitewater01 ) );
			maxErr = std::max( maxErr, std::fabs( c.wetShoreline01 - g.wetShoreline01 ) );
			maxErr = std::max( maxErr, relDiff( c.turbulenceCurl, g.turbulenceCurl ) );
		};

		for ( size_t i = 0u; i < cpuFinal.size(); ++i ) {
			accumParity( cpuPass1[i], gpuPass1[i], maxPass1Err );
			accumParity( cpuFinal[i], gpuFinal[i], maxFinalErr );
			if ( cpuFinal[i].bodyKindAndFlags != gpuFinal[i].bodyKindAndFlags ) {
				++flagMismatchCount;
			}
			const uint32_t fl = unpackWaterCellFlags( gpuFinal[i].bodyKindAndFlags );
			if ( ( fl & kCellFlagSubmerged ) != 0u ) {
				++activeSubmerged;
			}
			if ( ( fl & kCellFlagIntertidalSwash ) != 0u ) {
				++activeSwash;
			}
			if ( ( fl & kCellFlagWaterfallPlunge ) != 0u ) {
				++activePlunge;
			}
			if ( ( fl & kCellFlagObstacleWake ) != 0u ) {
				++activeWake;
			}
		}

		CHECK( nonFiniteCount == 0u );
		CHECK( maxPass1Err < 1.0e-4f );
		CHECK( maxFinalErr < 1.0e-4f );
		CHECK( flagMismatchCount <= 4u ); // Safe tolerance for exact-float boundary tie-breakers
		CHECK( activeSubmerged > 5000u );
		CHECK( activeSwash > 500u );
		CHECK( activePlunge > 50u );
		CHECK( activeWake > 10u );

		std::printf( "[PASS] Suite 5: Metal 3.1 GPU (%s) VRAM=%.2f MiB (< 10 MiB) | 0 steady-state allocs | "
					 "0 NaN/Inf | parity maxErr: pass1=%.2e, final=%.2e (%.3fms) | "
					 "cells(sub=%u, swash=%u, plunge=%u, wake=%u, flagDiff=%u)\n",
					 gpu.name.UTF8String, double( gpuEng.vramBytesAllocated() ) / ( 1024.0 * 1024.0 ),
					 maxPass1Err, maxFinalErr, gpuMs, activeSubmerged, activeSwash, activePlunge, activeWake,
					 flagMismatchCount );
	}
}

} // namespace

int main() {
	try {
		HydrologicalWaterConfig baseCfg{};
		suite0AbiConfigOverridesAndDisabled( baseCfg );
		suite1ManningHydraulicsAndRapidsContinuity( baseCfg );
		suite2PotentialFlowObstacleDeflection( baseCfg );
		suite3LakeBasinAndAutomaticWaterfallSpillway( baseCfg );
		suite4IntertidalSwashAndCrossSystemCoupling( baseCfg );
		suite5MetalGpuParityAndZeroAlloc( baseCfg );
	} catch ( const std::exception& ex ) {
		std::cerr << "[EXCEPTION] " << ex.what() << "\n";
		return 1;
	}

	if ( gFailures != 0 ) {
		std::cerr << "[FAIL] HydrologicalWaterBodiesEngineTest failed with " << gFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "[ALL PASS] HydrologicalWaterBodiesEngineTest (Suites 0-5) passed with 0 failures!\n";
	return 0;
}
