// Live Apple Silicon Metal 3.1 GPU + Pure CPU Verification Suite for Cutting-Edge Pillar 6:
//   - OrraMetal/Engine/World/PCG/WorldPcgAndSplineGraph.h
//   - OrraMetal/Engine/World/PCG/WorldPcgAndSplineGraph.hpp
//   - OrraMetal/Engine/World/PCG/WorldPcgAndSplineGraph.metal
//   - OrraMetal/Engine/Config/World/PCG/world_pcg_and_spline_graph_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/World/PCG/WorldPcgAndSplineGraph.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <new>
#include <pthread.h>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::atomic<pthread_t> gTrackThread{ nullptr };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	const pthread_t target = gTrackThread.load( std::memory_order_relaxed );
	if ( target != nullptr && pthread_equal( pthread_self(), target ) != 0 ) {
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
		gAllocCount.store( 0ull, std::memory_order_relaxed );
		gTrackThread.store( pthread_self(), std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackThread.store( nullptr, std::memory_order_release ); }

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
using namespace engine::world::pcg;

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

std::string readTextFile( const std::filesystem::path& path ) {
	std::ifstream file( path, std::ios::binary );
	if ( !file ) {
		throw std::runtime_error( "Unable to open file: " + path.string() );
	}
	return std::string{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
}

std::string stripPragmaOnce( std::string src ) {
	const std::string tag = "#pragma once";
	size_t pos = src.find( tag );
	while ( pos != std::string::npos ) {
		const size_t eol = src.find( '\n', pos );
		src.erase( pos, ( eol == std::string::npos ) ? ( src.size() - pos ) : ( eol - pos + 1u ) );
		pos = src.find( tag );
	}
	return src;
}

id<MTLLibrary> compilePcgMetalLibraryStrict( id<MTLDevice> gpu ) {
	const std::filesystem::path root = engine::core::detail::discoverConfigRoot( {} );
	const std::string headerSrc =
		stripPragmaOnce( readTextFile( root / "Engine/World/PCG/WorldPcgAndSplineGraph.h" ) );
	std::string metalSrc =
		stripPragmaOnce( readTextFile( root / "Engine/World/PCG/WorldPcgAndSplineGraph.metal" ) );

	const std::string incLiteral = "#include \"WorldPcgAndSplineGraph.h\"";
	const size_t pos = metalSrc.find( incLiteral );
	CHECK( pos != std::string::npos );
	if ( pos != std::string::npos ) {
		metalSrc.replace( pos, incLiteral.size(), headerSrc );
	}

	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;

	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:metalSrc.c_str()]
										   options:opts
											 error:&err];
	if ( lib == nil || err != nil ) {
		std::cerr << "[FAIL] Metal 3.1 compile failed: "
				  << ( err ? err.localizedDescription.UTF8String : "nil library" ) << "\n";
		++gFailures;
		return nil;
	}
	return lib;
}

// ============================================================================
// Suite 0: ABI Static Asserts, Mirrored Config, Upward Overrides, 6 Negative
//          Controls & Zero-Cost Disabled Path
// ============================================================================
WorldPcgAndSplineGraphConfig testSuite0AbiConfigAndDisabled() {
	static_assert( sizeof( SplineSegmentGpu ) == 64u );
	static_assert( sizeof( SplineAnchorPoint ) == 32u );
	static_assert( sizeof( TerrainCarveUniforms ) == 96u );
	static_assert( sizeof( WfcTileRule ) == 48u );
	static_assert( sizeof( CityLotParcel ) == 48u );
	static_assert( sizeof( TerrainSlopeFlowSample ) == 16u );
	static_assert( std::is_trivially_copyable_v<SplineSegmentGpu> );
	static_assert( std::is_trivially_copyable_v<SplineAnchorPoint> );
	static_assert( std::is_trivially_copyable_v<TerrainCarveUniforms> );
	static_assert( std::is_trivially_copyable_v<WfcTileRule> );
	static_assert( std::is_trivially_copyable_v<CityLotParcel> );
	static_assert( std::is_trivially_copyable_v<TerrainSlopeFlowSample> );

	// Verify Engine JSON config file exists and is non-empty.
	const std::filesystem::path root = engine::core::detail::discoverConfigRoot( {} );
	const std::string engineJson =
		readTextFile( root / "Engine/Config/World/PCG/world_pcg_and_spline_graph_config.json" );
	CHECK( !engineJson.empty() );

	// Load default Engine config via ConfigRegistry.
	ConfigRegistry reg{};
	auto baseRes = WorldPcgAndSplineGraphConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( baseRes ) );
	if ( !baseRes ) {
		std::cerr << "[FAIL] Default config load failed: " << baseRes.error().format() << "\n";
		return WorldPcgAndSplineGraphConfig{};
	}
	const WorldPcgAndSplineGraphConfig baseCfg = *baseRes.value();
	CHECK( baseCfg.enabled );
	CHECK_NEAR( baseCfg.gravityMps2, 9.80665, 1e-5 );
	CHECK( baseCfg.splines.maxSplines == 128u );
	CHECK( baseCfg.splines.maxControlPointsPerSpline == 128u );
	CHECK( baseCfg.splines.maxSegments == 4096u );
	CHECK( baseCfg.terrainCarve.defaultGridDimX == 128u );
	CHECK( baseCfg.terrainCarve.maxGridDim == 2048u );
	CHECK( baseCfg.wfc.maxBacktracks == 4096u );
	CHECK( baseCfg.cityBlock.maxRecursionDepth == 10u );
	CHECK_NEAR( baseCfg.cityBlock.minLotAreaM2, 64.0, 1e-5 );
	CHECK_NEAR( baseCfg.cityBlock.maxLotAreaM2, 900.0, 1e-5 );

	// Verify upward overrides on policy caps reach final consumers cleanly!
	{
		ConfigRegistry upReg{};
		upReg.setEngineOverrideJson(
			"World/PCG/WorldPcgAndSplineGraph",
			R"({
				"splines": {
					"max_splines": 1024,
					"max_control_points_per_spline": 512,
					"max_segments": 32768
				},
				"terrain_carve": {
					"default_grid_dim_x": 256,
					"default_grid_dim_y": 256,
					"max_grid_dim": 4096
				},
				"wfc": {
					"max_grid_x": 128,
					"max_grid_y": 128,
					"max_grid_z": 64,
					"max_total_cells": 262144,
					"max_backtracks": 16384
				},
				"city_block": {
					"max_recursion_depth": 14,
					"max_parcels": 8192,
					"min_lot_area_m2": 80.0,
					"max_lot_area_m2": 1600.0
				}
			})" );
		auto upRes = WorldPcgAndSplineGraphConfig::loadDefaultConfig( upReg );
		CHECK( static_cast<bool>( upRes ) );
		if ( upRes ) {
			const auto& u = *upRes.value();
			CHECK( u.splines.maxSplines == 1024u );
			CHECK( u.splines.maxControlPointsPerSpline == 512u );
			CHECK( u.splines.maxSegments == 32768u );
			CHECK( u.terrainCarve.defaultGridDimX == 256u );
			CHECK( u.terrainCarve.maxGridDim == 4096u );
			CHECK( u.wfc.maxGridX == 128u );
			CHECK( u.wfc.maxBacktracks == 16384u );
			CHECK( u.cityBlock.maxRecursionDepth == 14u );
			CHECK( u.cityBlock.maxParcels == 8192u );
			CHECK_NEAR( u.cityBlock.maxLotAreaM2, 1600.0, 1e-5 );

			// Verify consumer enforces upward override (exceeding default 128 splines succeeds under 1024).
			SplineNetworkAndCarver bigNet;
			bigNet.initialize( u );
			SplineSpec tinySpline{};
			tinySpline.controlPoints.push_back( SplineControlPoint{ { 0.0f, 0.0f, 0.0f }, {}, false } );
			tinySpline.controlPoints.push_back( SplineControlPoint{ { 10.0f, 0.0f, 0.0f }, {}, false } );
			for ( uint32_t i = 0u; i < 140u; ++i ) {
				tinySpline.splineId = i;
				CHECK( bigNet.addSpline( tinySpline ) == PcgErrNone );
			}
		}
	}

	// Negative Controls (6 distinct typed rejections + missing required keys).
	const std::string_view kKey = "World/PCG/WorldPcgAndSplineGraph";
	auto expectRejected = [&]( const std::string& patch, ConfigErrorCode expected ) {
		ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( kKey, patch );
		auto r = WorldPcgAndSplineGraphConfig::loadDefaultConfig( badReg );
		CHECK( !r && r.error().code == expected );
	};

	// Negative 1: Schema version mismatch
	expectRejected( R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch );
	// Negative 2: Unknown/misspelled key
	expectRejected( R"({"splines": {"max_roads_typo": 64}})", ConfigErrorCode::UnknownKey );
	// Negative 3: Type mismatch
	expectRejected( R"({"splines": {"max_splines": "infinite"}})", ConfigErrorCode::TypeMismatch );
	// Negative 4: Out-of-range bank angle (> 45 deg rollover limit)
	expectRejected( R"({"splines": {"max_bank_angle_deg": 72.0}})", ConfigErrorCode::RangeViolation );
	// Negative 5: Cross-field min_lot_area_m2 > max_lot_area_m2
	expectRejected( R"({"city_block": {"min_lot_area_m2": 1200.0, "max_lot_area_m2": 800.0}})",
					ConfigErrorCode::RangeViolation );
	// Negative 6: Cross-field grade_deadband_m >= bridge_clearance_thresh_m
	expectRejected( R"({"splines": {"grade_deadband_m": 5.0, "bridge_clearance_thresh_m": 4.5}})",
					ConfigErrorCode::RangeViolation );
	// Negative 7: Missing required keys
	{
		ConfigRegistry missingReg{};
		auto r = missingReg.loadFromMemory<WorldPcgAndSplineGraphConfig>(
			"neg_missing_pcg", R"({"schema_version": 1})" );
		CHECK( !r && r.error().code == ConfigErrorCode::MissingRequiredKey );
	}

	// Zero-cost disabled path (0 B allocated & 0 heap allocations when enabled == false).
	{
		WorldPcgAndSplineGraphConfig disabledCfg = baseCfg;
		disabledCfg.enabled = false;

		SplineNetworkAndCarver net;
		WaveFunctionCollapse3D wfc;
		CityBlockPcgSubdivider sub;

		ScopedZeroAllocProbe probe;
		net.initialize( disabledCfg );
		wfc.initialize( disabledCfg );
		sub.initialize( disabledCfg );

		CHECK( !net.isEnabled() && net.allocatedBytes() == 0u );
		CHECK( !wfc.isEnabled() && wfc.allocatedBytes() == 0u );
		CHECK( !sub.isEnabled() && sub.allocatedBytes() == 0u );

		SplineSpec dummySpec{};
		CHECK( net.addSpline( dummySpec ) == PcgErrDisabled );
		CHECK( net.buildNetwork( nullptr ) == PcgErrDisabled );

		WfcTileRule dummyRule{};
		const std::array<WfcTileRule, 1> rules{ dummyRule };
		const WfcSolveResult wRes = wfc.solve( 2u, 2u, 2u, rules, 42ull );
		CHECK( wRes.error == PcgErrDisabled );

		CityBlockSubdivisionResult cRes{};
		CHECK( sub.subdivide( CityBlockObb::makeAxisAligned( 0.0f, 0.0f, 40.0f, 40.0f ), 42ull, cRes ) ==
			   PcgErrDisabled );
		CHECK( probe.allocations() == 0ull );
	}

	std::cout << "[PASS] Suite 0: ABI static_asserts, mirrored JSON config, upward overrides, 7 negative "
				 "controls, and 0-B disabled path\n";
	return baseCfg;
}

// ============================================================================
// Suite 1: Clothoid-Banked Road, Valley Bridge, Ridge Tunnel, River
//          Monotonicity, Intersections & Anchor Emission
// ============================================================================
void testSuite1SplinesBankingBridgesTunnelsAndRivers( const WorldPcgAndSplineGraphConfig& cfg ) {
	// 1A. Curved Road Clothoid Superelevation Banking Proof: theta = atan(v^2 * kappa / g).
	{
		constexpr float kRadiusM = 80.0f;
		constexpr float kSpeedMps = 12.0f;
		constexpr float kFlatZ = 10.0f;
		const float kExpectedKappa = 1.0f / kRadiusM;
		const float kExpectedBankRad =
			std::atan( ( kSpeedMps * kSpeedMps * kExpectedKappa ) / cfg.gravityMps2 );

		TerrainHeightField flatTerrain;
		flatTerrain.allocate( -10.0f, -10.0f, 110.0f, 110.0f, 111u, 111u, kFlatZ );

		SplineNetworkAndCarver net;
		net.initialize( cfg );

		SplineSpec arcRoad{};
		arcRoad.splineId = 10u;
		arcRoad.kind = kSplineRoad;
		arcRoad.halfWidthM = 4.0f;
		arcRoad.shoulderWidthM = 2.0f;
		arcRoad.designSpeedMps = kSpeedMps;
		// 17 evenly spaced points along a 90-degree CCW (left-turning) circular arc of radius 80 m.
		for ( int i = 0; i <= 16; ++i ) {
			const float phi = ( kPcgPi * 0.5f ) * ( static_cast<float>( i ) / 16.0f );
			SplineControlPoint cp{};
			cp.posM[0] = kRadiusM * std::cos( phi );
			cp.posM[1] = kRadiusM * std::sin( phi );
			cp.posM[2] = kFlatZ;
			arcRoad.controlPoints.push_back( cp );
		}
		CHECK( net.addSpline( arcRoad ) == PcgErrNone );
		CHECK( net.buildNetwork( &flatTerrain ) == PcgErrNone );
		CHECK( !net.segments().empty() );

		// Check interior segments (away from natural zero-curvature clothoid entry/exit spans).
		const size_t segCount = net.segments().size();
		const size_t midStart = segCount / 4u;
		const size_t midEnd = ( 3u * segCount ) / 4u;
		CHECK( midEnd > midStart );
		for ( size_t i = midStart; i < midEnd; ++i ) {
			const auto& seg = net.segments()[i];
			const float segKappa = pcgEvalSegmentCurvatureXY( seg, 0.5f );
			const float exactFormulaBank =
				std::atan( ( kSpeedMps * kSpeedMps * segKappa ) / cfg.gravityMps2 );
			CHECK( seg.bankAngleRad > 0.0f ); // positive banking for CCW left turn
			CHECK_NEAR( seg.bankAngleRad, exactFormulaBank, 1.0e-5 );
			CHECK_NEAR( seg.bankAngleRad, kExpectedBankRad, 0.005 );
		}

		// Carve onto flat terrain & verify inside (left) edge is LOWER and outside (right) edge is HIGHER!
		TerrainHeightField carved;
		std::vector<float> mask;
		const TerrainCarveUniforms u = cfg.makeCarveUniforms(
			flatTerrain.originXY[0], flatTerrain.originXY[1], flatTerrain.spanM[0], flatTerrain.spanM[1],
			flatTerrain.dimX, flatTerrain.dimY, static_cast<uint32_t>( net.segments().size() ) );
		CHECK( net.carveHeightfieldCpu( flatTerrain, carved, mask, u ) == PcgErrNone );

		// At 45 degrees along the arc: radial inward unit vector (= N_left) is (-cos45, -sin45).
		const float invSqrt2 = 1.0f / std::sqrt( 2.0f );
		const float midX = kRadiusM * invSqrt2;
		const float midY = kRadiusM * invSqrt2;
		constexpr float kProbeLatM = 3.0f;
		const float zCenter = carved.sampleBilinear( midX, midY );
		const float zInside =
			carved.sampleBilinear( midX - kProbeLatM * invSqrt2, midY - kProbeLatM * invSqrt2 );
		const float zOutside =
			carved.sampleBilinear( midX + kProbeLatM * invSqrt2, midY + kProbeLatM * invSqrt2 );
		CHECK_NEAR( zCenter, kFlatZ, 0.08 );
		CHECK( zInside < zCenter - 0.45f );
		CHECK( zOutside > zCenter + 0.45f );
		const float expectedBankDelta = kProbeLatM * std::tan( kExpectedBankRad );
		CHECK_NEAR( zCenter - zInside, expectedBankDelta, 0.08 );
		CHECK_NEAR( zOutside - zCenter, expectedBankDelta, 0.08 );

		// High-speed curve must respect max_bank_angle_deg clamp.
		SplineNetworkAndCarver clampNet;
		clampNet.initialize( cfg );
		SplineSpec fastArc = arcRoad;
		fastArc.designSpeedMps = 45.0f;
		CHECK( clampNet.addSpline( fastArc ) == PcgErrNone );
		CHECK( clampNet.buildNetwork( &flatTerrain ) == PcgErrNone );
		const float maxBankRad = cfg.splines.maxBankAngleDeg * kPcgDegToRad;
		for ( const auto& seg : clampNet.segments() ) {
			CHECK( std::fabs( seg.bankAngleRad ) <= maxBankRad + 1.0e-5f );
		}
	}

	// 1B. Deep Valley Bridge + High Ridge Tunnel + River Monotonicity + Culvert + Powerline Poles.
	{
		TerrainHeightField terrain;
		terrain.allocate( 0.0f, 0.0f, 160.0f, 80.0f, 161u, 81u, 10.0f );
		for ( uint32_t gy = 0u; gy < terrain.dimY; ++gy ) {
			for ( uint32_t gx = 0u; gx < terrain.dimX; ++gx ) {
				const float x = static_cast<float>( gx );
				float z = 10.0f;
				// Smooth valley at x in [25, 65], depth 10 m -> floor z = 0 m.
				if ( x > 25.0f && x < 65.0f ) {
					const float t = ( x - 45.0f ) / 20.0f;
					z -= 10.0f * 0.5f * ( 1.0f + std::cos( kPcgPi * t ) );
				}
				// Smooth mountain ridge at x in [95, 135], height +12 m -> crest z = 22 m.
				if ( x > 95.0f && x < 135.0f ) {
					const float t = ( x - 115.0f ) / 20.0f;
					z += 12.0f * 0.5f * ( 1.0f + std::cos( kPcgPi * t ) );
				}
				terrain.set( gx, gy, z );
			}
		}

		SplineNetworkAndCarver net;
		net.initialize( cfg );

		// Highway running horizontally at y = 40 m, z = 10 m across valley & ridge.
		SplineSpec highway{};
		highway.splineId = 100u;
		highway.kind = kSplineRoad;
		highway.halfWidthM = 4.0f;
		highway.shoulderWidthM = 2.0f;
		highway.emitLampPosts = true;
		for ( int i = 0; i <= 6; ++i ) {
			SplineControlPoint cp{};
			cp.posM[0] = 5.0f + 25.0f * static_cast<float>( i );
			cp.posM[1] = 40.0f;
			cp.posM[2] = 10.0f;
			highway.controlPoints.push_back( cp );
		}
		CHECK( net.addSpline( highway ) == PcgErrNone );

		// River crossing near x = 80 m with deliberate uphill bump in raw control points!
		SplineSpec river{};
		river.splineId = 200u;
		river.kind = kSplineRiver;
		river.halfWidthM = 4.5f;
		river.shoulderWidthM = 2.0f;
		river.enforceRiverMonotonicity = true;
		const float riverY[5]{ 5.0f, 22.0f, 40.0f, 58.0f, 75.0f };
		const float riverRawZ[5]{ 14.0f, 11.5f, 16.0f, 9.5f, 7.0f }; // deliberate +4.5 m uphill bump at idx 2!
		for ( int i = 0; i < 5; ++i ) {
			SplineControlPoint cp{};
			cp.posM[0] = 80.0f;
			cp.posM[1] = riverY[i];
			cp.posM[2] = riverRawZ[i];
			river.controlPoints.push_back( cp );
		}
		CHECK( net.addSpline( river ) == PcgErrNone );

		// Aerial powerline along y = 12 m (must NOT carve terrain; must emit utility poles).
		SplineSpec power{};
		power.splineId = 300u;
		power.kind = kSplinePowerline;
		power.controlPoints.push_back( SplineControlPoint{ { 10.0f, 12.0f, 20.0f }, {}, false } );
		power.controlPoints.push_back( SplineControlPoint{ { 140.0f, 12.0f, 20.0f }, {}, false } );
		CHECK( net.addSpline( power ) == PcgErrNone );

		CHECK( net.buildNetwork( &terrain ) == PcgErrNone );

		uint32_t bridgeSegs = 0u;
		uint32_t tunnelSegs = 0u;
		uint32_t riverSegs = 0u;
		uint32_t powerSegs = 0u;
		float prevRiverEndZ = std::numeric_limits<float>::infinity();

		for ( const auto& seg : net.segments() ) {
			if ( ( seg.bridgeOrTunnelFlags & kSplineSegFlagBridge ) != 0u ) {
				++bridgeSegs;
				CHECK( seg.elevationClearanceM >= cfg.splines.bridgeClearanceThreshM );
			}
			if ( ( seg.bridgeOrTunnelFlags & kSplineSegFlagTunnel ) != 0u ) {
				++tunnelSegs;
				CHECK( seg.elevationClearanceM <= -cfg.splines.tunnelCoverThreshM );
			}
			if ( seg.kind == kSplineRiver ) {
				++riverSegs;
				// Strict river monotonicity: every segment descends downhill!
				CHECK( seg.p1[2] < seg.p0[2] );
				CHECK( seg.p0[2] <= prevRiverEndZ + 1.0e-5f );
				prevRiverEndZ = seg.p1[2];
			}
			if ( seg.kind == kSplinePowerline ) {
				++powerSegs;
				CHECK( ( seg.bridgeOrTunnelFlags & kSplineSegFlagNoCarve ) != 0u );
			}
		}
		CHECK( bridgeSegs >= 4u );
		CHECK( tunnelSegs >= 4u );
		CHECK( riverSegs >= 16u );
		CHECK( powerSegs >= 4u );

		// Verify emitted structural & utility anchors.
		uint32_t pierCount = 0u;
		uint32_t portalCount = 0u;
		uint32_t poleCount = 0u;
		uint32_t culvertCount = 0u;
		uint32_t lampCount = 0u;
		for ( const auto& a : net.anchors() ) {
			CHECK( std::isfinite( a.worldPos[0] ) && std::isfinite( a.worldPos[1] ) &&
				   std::isfinite( a.worldPos[2] ) );
			if ( a.anchorKind == kAnchorBridgePier ) {
				++pierCount;
				// Pier footing rests on valley floor terrain.
				const float tz = terrain.sampleBilinear( a.worldPos[0], a.worldPos[1] );
				CHECK_NEAR( a.worldPos[2], tz, 0.2 );
			} else if ( a.anchorKind == kAnchorTunnelPortal ) {
				++portalCount;
			} else if ( a.anchorKind == kAnchorPole ) {
				++poleCount;
			} else if ( a.anchorKind == kAnchorCulvert ) {
				++culvertCount;
			} else if ( a.anchorKind == kAnchorLampPost ) {
				++lampCount;
			}
		}
		CHECK( pierCount >= 1u );
		CHECK( portalCount >= 2u ); // entry & exit portals!
		CHECK( poleCount >= 4u );
		CHECK( culvertCount >= 1u ); // highway x river crossing!
		CHECK( lampCount >= 4u );
		CHECK( net.intersections().size() >= 1u );

		// Carve heightfield and verify bridge valley & tunnel ridge preservation + river bed carving.
		TerrainHeightField carved;
		std::vector<float> mask;
		const TerrainCarveUniforms u = cfg.makeCarveUniforms(
			terrain.originXY[0], terrain.originXY[1], terrain.spanM[0], terrain.spanM[1], terrain.dimX,
			terrain.dimY, static_cast<uint32_t>( net.segments().size() ) );
		CHECK( net.carveHeightfieldCpu( terrain, carved, mask, u ) == PcgErrNone );

		// Valley floor under bridge preserved near z = 0 m!
		CHECK( carved.sampleBilinear( 45.0f, 40.0f ) < 0.5f );
		// Mountain ridge over tunnel preserved near z = 22 m!
		CHECK( carved.sampleBilinear( 115.0f, 40.0f ) > 21.5f );
		// River bed incised strictly below natural terrain (10 m) at (80, 65)!
		CHECK( carved.sampleBilinear( 80.0f, 65.0f ) < terrain.sampleBilinear( 80.0f, 65.0f ) - 1.5f );
		// Powerline leaves terrain completely untouched at (140, 12)!
		CHECK_NEAR( carved.sampleBilinear( 140.0f, 12.0f ), terrain.sampleBilinear( 140.0f, 12.0f ), 1e-5 );

		// In-place aliased terrain carve (&in == &out) must match non-aliased carved output bit-for-bit!
		TerrainHeightField aliasedTerrain = terrain;
		std::vector<float> aliasedMask;
		CHECK( net.carveHeightfieldCpu( aliasedTerrain, aliasedTerrain, aliasedMask, u ) == PcgErrNone );
		CHECK( aliasedTerrain.heightsM == carved.heightsM );
		CHECK( aliasedMask == mask );
	}

	// 1C. Strongly Bowed Curved Road-vs-River Intersection & Culvert Proof (chords miss by > 10 m!).
	{
		WorldPcgAndSplineGraphConfig coarseCfg = cfg;
		coarseCfg.splines.subdivisionsPerSpan = 1u; // single cubic Hermite segment per span!
		TerrainHeightField flat;
		flat.allocate( -10.0f, -10.0f, 40.0f, 35.0f, 41u, 36u, 10.0f );

		SplineNetworkAndCarver curveNet;
		curveNet.initialize( coarseCfg );

		SplineSpec bowedRoad{};
		bowedRoad.splineId = 401u;
		bowedRoad.kind = kSplineRoad;
		bowedRoad.halfWidthM = 2.0f;
		bowedRoad.shoulderWidthM = 1.0f;
		// Straight chord lies on y=0, while explicit cubic tangents bow the road arc up to y=15!
		bowedRoad.controlPoints.push_back( SplineControlPoint{ { 0.0f, 0.0f, 10.0f }, { 0.0f, 60.0f, 0.0f }, true } );
		bowedRoad.controlPoints.push_back(
			SplineControlPoint{ { 20.0f, 0.0f, 10.0f }, { 0.0f, -60.0f, 0.0f }, true } );
		CHECK( curveNet.addSpline( bowedRoad ) == PcgErrNone );

		SplineSpec straightRiver{};
		straightRiver.splineId = 402u;
		straightRiver.kind = kSplineRiver;
		straightRiver.halfWidthM = 2.0f;
		straightRiver.shoulderWidthM = 1.0f;
		straightRiver.enforceRiverMonotonicity = true;
		straightRiver.controlPoints.push_back( SplineControlPoint{ { -5.0f, 10.0f, 10.5f }, {}, false } );
		straightRiver.controlPoints.push_back( SplineControlPoint{ { 25.0f, 10.0f, 9.5f }, {}, false } );
		CHECK( curveNet.addSpline( straightRiver ) == PcgErrNone );

		CHECK( curveNet.buildNetwork( &flat ) == PcgErrNone );
		// Bowed road crosses river TWICE (entering near x~=2.3, exiting near x~=17.7)!
		CHECK( curveNet.intersections().size() == 2u );
		uint32_t curvedCulverts = 0u;
		for ( const auto& a : curveNet.anchors() ) {
			if ( a.anchorKind == kAnchorCulvert ) {
				++curvedCulverts;
				CHECK_NEAR( a.worldPos[1], 10.0f, 0.1 );
			}
		}
		CHECK( curvedCulverts == 2u );
	}

	std::cout << "[PASS] Suite 1: Clothoid banking, valley bridges + piers, ridge tunnels + portals, "
				 "monotonic rivers + culverts, and powerline poles verified\n";
}

// ============================================================================
// Suite 2: Deterministic 3D Wave-Function Collapse (8x8x4 + Backtracking)
// ============================================================================
void testSuite2WaveFunctionCollapse3D( const WorldPcgAndSplineGraphConfig& cfg ) {
	WaveFunctionCollapse3D solver;
	solver.initialize( cfg );

	// 2A. 16-tile 3D Architectural / Dungeon tileset on an 8x8x4 grid (256 cells, 640 neighbor pairs).
	enum SocketH : uint32_t { kHSolid = 1u << 0u, kHOpen = 1u << 1u, kHSky = 1u << 2u };
	enum SocketV : uint32_t {
		kVBaseWall = 1u << 0u,
		kVBaseFloor = 1u << 1u,
		kVWallStack = 1u << 2u,
		kVRoomAir = 1u << 3u,
		kVRoof = 1u << 4u,
	};
	struct TileSpec {
		uint32_t id;
		float weight;
		uint32_t px, nx, py, ny, pz, nz;
		uint32_t minZ, maxZ;
		uint32_t sym;
	};
	const std::array<TileSpec, 16> specs{ {
		// z=0 foundation layer
		{ 0u, 1.5f, kHSolid, kHSolid, kHSolid, kHSolid, kVBaseWall, kVBaseWall, 0u, 0u,
		  kWfcSymBoundaryGround },
		{ 1u, 2.0f, kHSolid, kHSolid, kHSolid, kHSolid, kVBaseFloor, kVBaseFloor, 0u, 0u,
		  kWfcSymBoundaryGround },
		// z=1..2 structural walls, open chambers, corridors, corners, T-junctions (dead-ends forbidden!)
		{ 2u, 2.5f, kHSolid, kHSolid, kHSolid, kHSolid, kVWallStack, kVBaseWall | kVWallStack, 1u, 2u,
		  kWfcSymRotZ90 },
		{ 3u, 1.6f, kHOpen, kHOpen, kHOpen, kHOpen, kVRoomAir, kVBaseFloor | kVRoomAir, 1u, 2u,
		  kWfcSymRotZ90 },
		{ 4u, 1.2f, kHOpen, kHOpen, kHSolid, kHSolid, kVRoomAir, kVBaseFloor | kVRoomAir, 1u, 2u,
		  kWfcSymRotZ180 },
		{ 5u, 1.2f, kHSolid, kHSolid, kHOpen, kHOpen, kVRoomAir, kVBaseFloor | kVRoomAir, 1u, 2u,
		  kWfcSymRotZ180 },
		{ 6u, 1.0f, kHOpen, kHSolid, kHOpen, kHSolid, kVRoomAir, kVBaseFloor | kVRoomAir, 1u, 2u,
		  kWfcSymNone },
		{ 7u, 1.0f, kHSolid, kHOpen, kHOpen, kHSolid, kVRoomAir, kVBaseFloor | kVRoomAir, 1u, 2u,
		  kWfcSymNone },
		{ 8u, 1.0f, kHOpen, kHSolid, kHSolid, kHOpen, kVRoomAir, kVBaseFloor | kVRoomAir, 1u, 2u,
		  kWfcSymNone },
		{ 9u, 1.0f, kHSolid, kHOpen, kHSolid, kHOpen, kVRoomAir, kVBaseFloor | kVRoomAir, 1u, 2u,
		  kWfcSymNone },
		{ 10u, 0.9f, kHOpen, kHOpen, kHOpen, kHSolid, kVRoomAir, kVBaseFloor | kVRoomAir, 1u, 2u,
		  kWfcSymNone },
		{ 11u, 0.9f, kHOpen, kHOpen, kHSolid, kHOpen, kVRoomAir, kVBaseFloor | kVRoomAir, 1u, 2u,
		  kWfcSymNone },
		{ 12u, 0.9f, kHOpen, kHSolid, kHOpen, kHOpen, kVRoomAir, kVBaseFloor | kVRoomAir, 1u, 2u,
		  kWfcSymNone },
		{ 13u, 0.9f, kHSolid, kHOpen, kHOpen, kHOpen, kVRoomAir, kVBaseFloor | kVRoomAir, 1u, 2u,
		  kWfcSymNone },
		// z=3 roof parapet & vaulted ceiling layer
		{ 14u, 1.5f, kHSky, kHSky, kHSky, kHSky, kVRoof, kVWallStack, 3u, 3u, kWfcSymBoundaryAir },
		{ 15u, 1.5f, kHSky, kHSky, kHSky, kHSky, kVRoof, kVRoomAir, 3u, 3u, kWfcSymBoundaryAir },
	} };

	std::array<WfcTileRule, 16> rules{};
	for ( size_t a = 0u; a < specs.size(); ++a ) {
		rules[a].tileId = specs[a].id;
		rules[a].weight = specs[a].weight;
		rules[a].symmetryFlags = specs[a].sym;
		rules[a].minZLayer = specs[a].minZ;
		rules[a].maxZLayer = specs[a].maxZ;
		for ( size_t b = 0u; b < specs.size(); ++b ) {
			if ( ( specs[a].px & specs[b].nx ) != 0u ) {
				rules[a].socketMaskPosX |= ( 1u << b );
			}
			if ( ( specs[a].nx & specs[b].px ) != 0u ) {
				rules[a].socketMaskNegX |= ( 1u << b );
			}
			if ( ( specs[a].py & specs[b].ny ) != 0u ) {
				rules[a].socketMaskPosY |= ( 1u << b );
			}
			if ( ( specs[a].ny & specs[b].py ) != 0u ) {
				rules[a].socketMaskNegY |= ( 1u << b );
			}
			if ( ( specs[a].pz & specs[b].nz ) != 0u ) {
				rules[a].socketMaskPosZ |= ( 1u << b );
			}
			if ( ( specs[a].nz & specs[b].pz ) != 0u ) {
				rules[a].socketMaskNegZ |= ( 1u << b );
			}
		}
	}

	// Pin one wall column and one interior corridor so the dungeon has guaranteed mixed architecture.
	const std::array<WfcPinConstraint, 2> archPins{ {
		{ 0u, 0u, 1u, 1u << 2u }, // WallBlock at (0,0,1)
		{ 4u, 4u, 1u, 1u << 4u }, // CorridorX at (4,4,1)
	} };

	const WfcSolveResult solA = solver.solve( 8u, 8u, 4u, rules, 0x5EED1234ULL, archPins );
	CHECK( solA.error == PcgErrNone );
	CHECK( solA.collapsedCells == 256u );
	uint32_t checkedPairs = 0u;
	CHECK( WaveFunctionCollapse3D::verifySolution( solA, rules, &checkedPairs ) );
	CHECK( checkedPairs == 640u ); // 7*8*4 + 8*7*4 + 8*8*3 = 640 interior 6-neighbor edges!

	// Verify architectural vertical consistency forced by pins:
	// (0,0,1)=WallBlock => (0,0,0)=BaseSolid(0), (0,0,2)=WallBlock(2), (0,0,3)=RoofParapet(14).
	CHECK( solA.tileIdAt( 0u, 0u, 0u ) == 0u );
	CHECK( solA.tileIdAt( 0u, 0u, 1u ) == 2u );
	CHECK( solA.tileIdAt( 0u, 0u, 2u ) == 2u );
	CHECK( solA.tileIdAt( 0u, 0u, 3u ) == 14u );
	// (4,4,1)=CorridorX => (4,4,0)=BaseFloor(1), (4,4,3)=VaultCeiling(15).
	CHECK( solA.tileIdAt( 4u, 4u, 0u ) == 1u );
	CHECK( solA.tileIdAt( 4u, 4u, 3u ) == 15u );

	// Bit-exact deterministic repeat on same seed.
	const WfcSolveResult solRepeat = solver.solve( 8u, 8u, 4u, rules, 0x5EED1234ULL, archPins );
	CHECK( solRepeat.error == PcgErrNone );
	CHECK( solRepeat.gridTileIds == solA.gridTileIds );
	CHECK( solRepeat.gridTileIndices == solA.gridTileIndices );
	CHECK( solRepeat.backtracks == solA.backtracks );

	// Different seed yields a different valid 100%-consistent 3D layout.
	const WfcSolveResult solOther = solver.solve( 8u, 8u, 4u, rules, 0xCAFEBABE99ULL, archPins );
	CHECK( solOther.error == PcgErrNone );
	CHECK( WaveFunctionCollapse3D::verifySolution( solOther, rules ) );
	CHECK( solOther.gridTileIds != solA.gridTileIds );

	// 2B. Provable Cycle Contradiction & Snapshot Backtracking Recovery Proof!
	// 2x2x1 cycle where initial AC-3 leaves all domains >= 2, minimum-entropy cell (0,0) heavily favors
	// trap tile 0 (w=10000), which causes a loop contradiction at (1,1), forcing snapshot backtracking
	// to tile 3 and recovering the unique valid solution {3, 3, 3, 3}!
	{
		std::array<WfcTileRule, 4> trapRules{};
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			trapRules[i].tileId = i;
			trapRules[i].weight = ( i == 0u ) ? 10000.0f : 1.0f;
			trapRules[i].minZLayer = 0u;
			trapRules[i].maxZLayer = 0u;
			trapRules[i].socketMaskPosZ = 0xFu;
			trapRules[i].socketMaskNegZ = 0xFu;
		}
		auto allowX = [&]( uint32_t a, uint32_t b ) {
			trapRules[a].socketMaskPosX |= ( 1u << b );
			trapRules[b].socketMaskNegX |= ( 1u << a );
		};
		auto allowY = [&]( uint32_t a, uint32_t b ) {
			trapRules[a].socketMaskPosY |= ( 1u << b );
			trapRules[b].socketMaskNegY |= ( 1u << a );
		};
		allowX( 0u, 1u );
		allowX( 1u, 3u );
		allowX( 2u, 2u );
		allowX( 3u, 3u );
		allowY( 0u, 1u );
		allowY( 1u, 2u );
		allowY( 3u, 2u );
		allowY( 3u, 3u );

		const std::array<WfcPinConstraint, 4> cyclePins{ {
			{ 0u, 0u, 0u, ( 1u << 0u ) | ( 1u << 3u ) },
			{ 1u, 0u, 0u, ( 1u << 1u ) | ( 1u << 3u ) },
			{ 0u, 1u, 0u, ( 1u << 1u ) | ( 1u << 2u ) | ( 1u << 3u ) },
			{ 1u, 1u, 0u, ( 1u << 2u ) | ( 1u << 3u ) },
		} };

		// With max_backtracks = 0, trap branch must cleanly hit PcgErrBacktrackLimit!
		WorldPcgAndSplineGraphConfig zeroBtCfg = cfg;
		zeroBtCfg.wfc.maxBacktracks = 0u;
		WaveFunctionCollapse3D noBtSolver;
		noBtSolver.initialize( zeroBtCfg );
		const WfcSolveResult failBt = noBtSolver.solve( 2u, 2u, 1u, trapRules, 777ull, cyclePins );
		CHECK( failBt.error == PcgErrBacktrackLimit );

		// With normal backtracking enabled, solver backtracks from trap tile 0 to tile 3 and recovers!
		const WfcSolveResult okBt = solver.solve( 2u, 2u, 1u, trapRules, 777ull, cyclePins );
		CHECK( okBt.error == PcgErrNone );
		CHECK( okBt.backtracks >= 1u );
		CHECK( WaveFunctionCollapse3D::verifySolution( okBt, trapRules ) );
		CHECK( okBt.tileIdAt( 0u, 0u, 0u ) == 3u );
		CHECK( okBt.tileIdAt( 1u, 0u, 0u ) == 3u );
		CHECK( okBt.tileIdAt( 0u, 1u, 0u ) == 2u || okBt.tileIdAt( 0u, 1u, 0u ) == 3u );
		CHECK( okBt.tileIdAt( 1u, 1u, 0u ) == okBt.tileIdAt( 0u, 1u, 0u ) );

		// Truly unsatisfiable pinned neighbors must fail cleanly with PcgErrUnsatisfiable.
		const std::array<WfcPinConstraint, 2> impossiblePins{ {
			{ 0u, 0u, 0u, 1u << 0u },
			{ 1u, 0u, 0u, 1u << 3u }, // 0 cannot touch 3 on +X!
		} };
		const WfcSolveResult unsat = solver.solve( 2u, 2u, 1u, trapRules, 777ull, impossiblePins );
		CHECK( unsat.error == PcgErrUnsatisfiable );
	}

	// 2C. Linear-Memory Undo-Trail Regression Proof on Permissive 4,096-Cell 3D Grid (32x32x4):
	// Every cell pushes a decision frame (depth = 4,096); with compact undo trail, peak memory
	// stays strictly O(cells) (< 256 KiB) instead of O(cells^2) (~64 MiB)!
	{
		std::array<WfcTileRule, 4> permRules{};
		for ( uint32_t t = 0u; t < 4u; ++t ) {
			permRules[t].tileId = 100u + t;
			permRules[t].weight = 1.0f + 0.25f * static_cast<float>( t );
			permRules[t].minZLayer = 0u;
			permRules[t].maxZLayer = 3u;
			permRules[t].socketMaskPosX = 0xFu;
			permRules[t].socketMaskNegX = 0xFu;
			permRules[t].socketMaskPosY = 0xFu;
			permRules[t].socketMaskNegY = 0xFu;
			permRules[t].socketMaskPosZ = 0xFu;
			permRules[t].socketMaskNegZ = 0xFu;
		}
		const WfcSolveResult bigSol = solver.solve( 32u, 32u, 4u, permRules, 0x4096BEEFULL );
		CHECK( bigSol.error == PcgErrNone );
		CHECK( bigSol.collapsedCells == 4096u );
		uint32_t bigPairs = 0u;
		CHECK( WaveFunctionCollapse3D::verifySolution( bigSol, permRules, &bigPairs ) );
		CHECK( bigPairs == 11008u ); // 31*32*4 + 32*31*4 + 32*32*3 = 11,008 interior pairs
		const size_t totalBacktrackBytes = bigSol.peakDecisionStackBytes + bigSol.peakTrailBytes;
		CHECK( totalBacktrackBytes > 0u );
		CHECK( totalBacktrackBytes <= 256u * 1024u ); // Linear ~96 KiB vs old quadratic 64 MiB!

		// Negative control: verifySolution must reject empty 0x0x0 WfcSolveResult!
		const WfcSolveResult emptyResult{};
		CHECK( !WaveFunctionCollapse3D::verifySolution( emptyResult, permRules ) );
	}

	std::cout << "[PASS] Suite 2: Deterministic 3D WFC 8x8x4 (640/640 6-neighbor pairs verified, bit-exact "
				 "determinism, undo-trail backtracking recovery, 4096-cell linear memory proof, and "
				 "unsatisfiable detection)\n";
}

// ============================================================================
// Suite 3: City-Block OBB PCG Subdivision Proof
// ============================================================================
void testSuite3CityBlockPcgSubdivision( const WorldPcgAndSplineGraphConfig& cfg ) {
	CityBlockPcgSubdivider sub;
	sub.initialize( cfg );

	auto verifyBlockSubdivision = [&]( const CityBlockObb& obb, uint64_t seed ) {
		CityBlockSubdivisionResult res{};
		CHECK( sub.subdivide( obb, seed, res ) == PcgErrNone );
		CHECK( res.parcels.size() >= 8u );
		CHECK( res.parcels.size() <= cfg.cityBlock.maxParcels );

		const float uCenter = obb.centerXY[0] * obb.axisU[0] + obb.centerXY[1] * obb.axisU[1];
		const float vCenter = obb.centerXY[0] * obb.axisV[0] + obb.centerXY[1] * obb.axisV[1];
		const float blockU0 = uCenter - obb.halfExtentU;
		const float blockU1 = uCenter + obb.halfExtentU;
		const float blockV0 = vCenter - obb.halfExtentV;
		const float blockV1 = vCenter + obb.halfExtentV;

		double areaSum = 0.0;
		for ( size_t i = 0u; i < res.parcels.size(); ++i ) {
			const auto& p = res.parcels[i];
			const float w = p.maxXY[0] - p.minXY[0];
			const float h = p.maxXY[1] - p.minXY[1];
			CHECK( w > 0.0f && h > 0.0f );
			const float area = w * h;
			areaSum += static_cast<double>( area );

			CHECK( area >= cfg.cityBlock.minLotAreaM2 - 1.0e-2f );
			CHECK( p.subdivisionDepth <= cfg.cityBlock.maxRecursionDepth );
			CHECK( p.zoningKind <= static_cast<uint32_t>( kZonePark ) );
			CHECK( p.buildingHeightLimitM > 0.0f );

			// Every lot borders a street edge directly!
			CHECK( p.streetEdgeMask != kBlockEdgeNone );
			CHECK_NEAR( p.streetDistanceM, 0.0, 1e-6 );
			CHECK_NEAR( std::hypot( p.frontEdgeDir[0], p.frontEdgeDir[1] ), 1.0, 1e-5 );

			const bool touchesBoundary =
				( std::fabs( p.minXY[0] - blockU0 ) < 1e-3f && ( p.streetEdgeMask & kBlockEdgeNegU ) ) ||
				( std::fabs( p.maxXY[0] - blockU1 ) < 1e-3f && ( p.streetEdgeMask & kBlockEdgePosU ) ) ||
				( std::fabs( p.minXY[1] - blockV0 ) < 1e-3f && ( p.streetEdgeMask & kBlockEdgeNegV ) ) ||
				( std::fabs( p.maxXY[1] - blockV1 ) < 1e-3f && ( p.streetEdgeMask & kBlockEdgePosV ) );
			CHECK( touchesBoundary );

			// Verify strictly non-overlapping against every other parcel.
			for ( size_t j = i + 1u; j < res.parcels.size(); ++j ) {
				const auto& q = res.parcels[j];
				const float overlapU =
					std::min( p.maxXY[0], q.maxXY[0] ) - std::max( p.minXY[0], q.minXY[0] );
				const float overlapV =
					std::min( p.maxXY[1], q.maxXY[1] ) - std::max( p.minXY[1], q.minXY[1] );
				CHECK( overlapU <= 1.0e-4f || overlapV <= 1.0e-4f );
			}
		}

		// Exact total area conservation!
		CHECK_NEAR( areaSum, static_cast<double>( obb.totalAreaM2() ), 1.0e-2 );
		CHECK_NEAR( res.totalParcelAreaM2, obb.totalAreaM2(), 1.0e-2 );

		// Bit-exact deterministic repeat on same seed.
		CityBlockSubdivisionResult repeat{};
		CHECK( sub.subdivide( obb, seed, repeat ) == PcgErrNone );
		CHECK( repeat.parcels.size() == res.parcels.size() );
		if ( repeat.parcels.size() == res.parcels.size() ) {
			CHECK( std::memcmp( repeat.parcels.data(), res.parcels.data(),
								res.parcels.size() * sizeof( CityLotParcel ) ) == 0 );
		}

		// Distinct seed produces distinct valid subdivision.
		CityBlockSubdivisionResult other{};
		CHECK( sub.subdivide( obb, seed ^ 0xF00DBAAD12345678ULL, other ) == PcgErrNone );
		CHECK( other.parcels.size() >= 8u );
		const bool differs =
			( other.parcels.size() != res.parcels.size() ) ||
			( std::memcmp( other.parcels.data(), res.parcels.data(),
						   res.parcels.size() * sizeof( CityLotParcel ) ) != 0 );
		CHECK( differs );
	};

	// Axis-aligned city block: 120 m x 80 m (9600 m^2).
	verifyBlockSubdivision( CityBlockObb::makeAxisAligned( 0.0f, 0.0f, 120.0f, 80.0f, kBlockEdgeAll, 1u ),
							0xB10C4001ULL );

	// 37-degree rotated OBB city block: 100 m x 70 m (7000 m^2).
	verifyBlockSubdivision(
		CityBlockObb::makeOriented( 50.0f, -30.0f, 100.0f, 70.0f, 37.0f * kPcgDegToRad, kBlockEdgeAll, 2u ),
		0xB10C4002ULL );

	// Negative control: block with zero street frontage rejected cleanly.
	CityBlockSubdivisionResult badRes{};
	CHECK( sub.subdivide( CityBlockObb::makeAxisAligned( 0.0f, 0.0f, 50.0f, 50.0f, kBlockEdgeNone, 3u ),
						  123ull, badRes ) == PcgErrInvalidInput );

	std::cout << "[PASS] Suite 3: City-block OBB subdivision (non-overlapping, exact area conservation, "
				 "100% street frontage, and bit-exact determinism)\n";
}

// ============================================================================
// Suite 4: Live Metal 3.1 GPU Terrain Carve & Slope/Flow Parity Proof
// ============================================================================
void testSuite4LiveMetalGpuParity( id<MTLDevice> gpu, id<MTLLibrary> lib, id<MTLCommandQueue> queue,
								   const WorldPcgAndSplineGraphConfig& cfg ) {
	// Verify zero-cost disabled GPU carver allocates 0 B VRAM.
	{
		WorldPcgAndSplineGraphConfig disabledCfg = cfg;
		disabledCfg.enabled = false;
		WorldPcgGpuCarver disabledGpu;
		CHECK( disabledGpu.initialize( gpu, lib, disabledCfg ) );
		CHECK( !disabledGpu.isEnabled() );
		CHECK( disabledGpu.gpuAllocatedBytes() == 0u );
	}

	constexpr uint32_t kDimX = 128u;
	constexpr uint32_t kDimY = 128u;
	constexpr float kSpanM = 160.0f;

	// Build non-trivial undulating terrain with a deep valley and a high ridge.
	TerrainHeightField natural;
	natural.allocate( 0.0f, 0.0f, kSpanM, kSpanM, kDimX, kDimY, 10.0f );
	for ( uint32_t gy = 0u; gy < kDimY; ++gy ) {
		for ( uint32_t gx = 0u; gx < kDimX; ++gx ) {
			const float x = static_cast<float>( gx ) * ( kSpanM / static_cast<float>( kDimX - 1u ) );
			const float y = static_cast<float>( gy ) * ( kSpanM / static_cast<float>( kDimY - 1u ) );
			float z = 10.0f + 1.8f * std::sin( x * 0.045f ) * std::cos( y * 0.04f );
			if ( x > 25.0f && x < 65.0f ) {
				const float t = ( x - 45.0f ) / 20.0f;
				z -= 9.5f * 0.5f * ( 1.0f + std::cos( kPcgPi * t ) );
			}
			if ( x > 95.0f && x < 135.0f ) {
				const float t = ( x - 115.0f ) / 20.0f;
				z += 12.0f * 0.5f * ( 1.0f + std::cos( kPcgPi * t ) );
			}
			natural.set( gx, gy, z );
		}
	}

	SplineNetworkAndCarver net;
	net.initialize( cfg );

	// 1. Curved banked highway crossing valley (bridge) & ridge (tunnel).
	SplineSpec road{};
	road.splineId = 1u;
	road.kind = kSplineRoad;
	road.halfWidthM = 4.0f;
	road.shoulderWidthM = 2.0f;
	road.designSpeedMps = 18.0f;
	road.controlPoints = {
		SplineControlPoint{ { 8.0f, 70.0f, 10.0f }, {}, false },
		SplineControlPoint{ { 45.0f, 82.0f, 10.0f }, {}, false },
		SplineControlPoint{ { 80.0f, 88.0f, 10.5f }, {}, false },
		SplineControlPoint{ { 115.0f, 82.0f, 10.0f }, {}, false },
		SplineControlPoint{ { 150.0f, 68.0f, 10.0f }, {}, false },
	};
	CHECK( net.addSpline( road ) == PcgErrNone );

	// 2. Curved railway along south corridor.
	SplineSpec rail{};
	rail.splineId = 2u;
	rail.kind = kSplineRailway;
	rail.halfWidthM = 2.5f;
	rail.shoulderWidthM = 1.5f;
	rail.designSpeedMps = 24.0f;
	rail.controlPoints = {
		SplineControlPoint{ { 12.0f, 32.0f, 11.0f }, {}, false },
		SplineControlPoint{ { 75.0f, 24.0f, 11.0f }, {}, false },
		SplineControlPoint{ { 145.0f, 38.0f, 11.5f }, {}, false },
	};
	CHECK( net.addSpline( rail ) == PcgErrNone );

	// 3. Monotonically descending river curving across the map.
	SplineSpec river{};
	river.splineId = 3u;
	river.kind = kSplineRiver;
	river.halfWidthM = 5.0f;
	river.shoulderWidthM = 2.0f;
	river.enforceRiverMonotonicity = true;
	river.controlPoints = {
		SplineControlPoint{ { 72.0f, 152.0f, 13.0f }, {}, false },
		SplineControlPoint{ { 82.0f, 110.0f, 11.2f }, {}, false },
		SplineControlPoint{ { 78.0f, 65.0f, 10.0f }, {}, false },
		SplineControlPoint{ { 86.0f, 12.0f, 8.2f }, {}, false },
	};
	CHECK( net.addSpline( river ) == PcgErrNone );

	// 4. Aerial powerline (no carve).
	SplineSpec power{};
	power.splineId = 4u;
	power.kind = kSplinePowerline;
	power.controlPoints = {
		SplineControlPoint{ { 10.0f, 132.0f, 24.0f }, {}, false },
		SplineControlPoint{ { 148.0f, 136.0f, 24.0f }, {}, false },
	};
	CHECK( net.addSpline( power ) == PcgErrNone );

	CHECK( net.buildNetwork( &natural ) == PcgErrNone );
	CHECK( !net.segments().empty() );

	const TerrainCarveUniforms uniforms = cfg.makeCarveUniforms(
		natural.originXY[0], natural.originXY[1], natural.spanM[0], natural.spanM[1], kDimX, kDimY,
		static_cast<uint32_t>( net.segments().size() ), kCarveFlagAll );

	// CPU Reference Execution.
	TerrainHeightField cpuCarved;
	std::vector<float> cpuMask;
	std::vector<TerrainSlopeFlowSample> cpuSlopeFlow;
	CHECK( net.carveHeightfieldCpu( natural, cpuCarved, cpuMask, uniforms ) == PcgErrNone );
	CHECK( net.computeSlopeAndFlowMaskCpu( cpuCarved, cpuMask, cpuSlopeFlow, uniforms ) == PcgErrNone );

	// Live Metal 3.1 GPU Execution.
	WorldPcgGpuCarver gpuCarver;
	std::string gpuErr;
	CHECK( gpuCarver.initialize( gpu, lib, cfg, kDimX, kDimY, &gpuErr ) );
	if ( !gpuErr.empty() ) {
		std::cerr << "[FAIL] WorldPcgGpuCarver init error: " << gpuErr << "\n";
	}
	CHECK( gpuCarver.gpuAllocatedBytes() > 0u );
	// Dispatch before upload must fail cleanly.
	{
		id<MTLCommandBuffer> preCmd = [queue commandBuffer];
		CHECK( preCmd != nil );
		CHECK( !gpuCarver.encodeCarvePass( preCmd, uniforms ) );
	}
	CHECK( gpuCarver.uploadInputs( net.segments(), natural.heightsM ) );
	CHECK( gpuCarver.uploadedSegmentCount() == static_cast<uint32_t>( net.segments().size() ) );
	// Requesting segmentCount beyond uploadedSegmentCount must be rejected cleanly!
	{
		TerrainCarveUniforms badSegU = uniforms;
		badSegU.segmentCount = gpuCarver.uploadedSegmentCount() + 1u;
		id<MTLCommandBuffer> badCmd = [queue commandBuffer];
		CHECK( badCmd != nil );
		CHECK( !gpuCarver.encodeCarvePass( badCmd, badSegU ) );
	}

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	CHECK( cmd != nil );
	CHECK( gpuCarver.encodeCarvePass( cmd, uniforms ) );
	CHECK( gpuCarver.encodeSlopeFlowPass( cmd, uniforms ) );
	[cmd commit];
	[cmd waitUntilCompleted];
	CHECK( cmd.status == MTLCommandBufferStatusCompleted );

	const auto gpuCarved = gpuCarver.carvedHeights();
	const auto gpuMask = gpuCarver.corridorMask();
	const auto gpuSlopeFlow = gpuCarver.slopeFlowSamples();
	const size_t totalCells = static_cast<size_t>( kDimX ) * static_cast<size_t>( kDimY );
	CHECK( gpuCarved.size() == totalCells );
	CHECK( gpuMask.size() == totalCells );
	CHECK( gpuSlopeFlow.size() == totalCells );

	double maxHeightErr = 0.0;
	double maxMaskErr = 0.0;
	double maxSlopeErr = 0.0;
	double maxFlowErr = 0.0;
	uint64_t nonFiniteCount = 0ull;
	uint32_t carvedCellCount = 0u;

	for ( size_t i = 0u; i < totalCells; ++i ) {
		const float ch = cpuCarved.heightsM[i];
		const float gh = gpuCarved[i];
		const float cm = cpuMask[i];
		const float gm = gpuMask[i];
		const auto& cs = cpuSlopeFlow[i];
		const auto& gs = gpuSlopeFlow[i];

		if ( !std::isfinite( ch ) || !std::isfinite( gh ) || !std::isfinite( cm ) || !std::isfinite( gm ) ||
			 !std::isfinite( cs.slopeMagnitude ) || !std::isfinite( gs.slopeMagnitude ) ||
			 !std::isfinite( cs.flowDirX ) || !std::isfinite( gs.flowDirX ) ||
			 !std::isfinite( cs.flowDirY ) || !std::isfinite( gs.flowDirY ) ||
			 !std::isfinite( cs.corridorMask01 ) || !std::isfinite( gs.corridorMask01 ) ) {
			++nonFiniteCount;
			continue;
		}
		if ( gm > 0.01f ) {
			++carvedCellCount;
		}

		maxHeightErr = std::max( maxHeightErr, std::fabs( static_cast<double>( ch ) - static_cast<double>( gh ) ) );
		maxMaskErr = std::max( maxMaskErr, std::fabs( static_cast<double>( cm ) - static_cast<double>( gm ) ) );
		maxSlopeErr = std::max( maxSlopeErr, std::fabs( static_cast<double>( cs.slopeMagnitude ) -
														static_cast<double>( gs.slopeMagnitude ) ) );
		maxFlowErr = std::max( maxFlowErr, std::fabs( static_cast<double>( cs.flowDirX ) -
													  static_cast<double>( gs.flowDirX ) ) );
		maxFlowErr = std::max( maxFlowErr, std::fabs( static_cast<double>( cs.flowDirY ) -
													  static_cast<double>( gs.flowDirY ) ) );
	}

	CHECK( nonFiniteCount == 0ull );
	CHECK( carvedCellCount > 1000u );
	CHECK( maxHeightErr < 1.0e-4 );
	CHECK( maxMaskErr < 1.0e-4 );
	CHECK( maxSlopeErr < 1.0e-4 );
	CHECK( maxFlowErr < 1.0e-4 );

	std::cout << std::scientific << std::setprecision( 3 )
			  << "[PASS] Suite 4: Live Metal 3.1 GPU Terrain Carve & Slope/Flow Parity (" << kDimX << "x"
			  << kDimY << ", " << net.segments().size() << " segments, carvedCells=" << carvedCellCount
			  << ", maxHeightErr=" << maxHeightErr << ", maxMaskErr=" << maxMaskErr
			  << ", maxSlopeErr=" << maxSlopeErr << ", maxFlowErr=" << maxFlowErr
			  << ", nonFinite=" << nonFiniteCount << ")\n";

	gpuCarver.shutdown();
}

} // namespace

int main() {
	@autoreleasepool {
		const WorldPcgAndSplineGraphConfig cfg = testSuite0AbiConfigAndDisabled();
		testSuite1SplinesBankingBridgesTunnelsAndRivers( cfg );
		testSuite2WaveFunctionCollapse3D( cfg );
		testSuite3CityBlockPcgSubdivision( cfg );

		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		CHECK( gpu != nil );
		if ( gpu != nil ) {
			std::cout << "[GPU] " << gpu.name.UTF8String << "\n";
			id<MTLLibrary> lib = compilePcgMetalLibraryStrict( gpu );
			CHECK( lib != nil );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			CHECK( queue != nil );
			if ( lib != nil && queue != nil ) {
				testSuite4LiveMetalGpuParity( gpu, lib, queue, cfg );
			}
		}
	}

	if ( gFailures != 0 ) {
		std::cerr << "[SUMMARY] WorldPcgAndSplineGraphTest FAILED with " << gFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "[SUMMARY] WorldPcgAndSplineGraphTest PASSED (Suites 0-4: ABI + mirrored config + "
				 "clothoid/bridge/tunnel/river + 3D WFC + OBB city-block + Metal 3.1 GPU parity).\n";
	return 0;
}
