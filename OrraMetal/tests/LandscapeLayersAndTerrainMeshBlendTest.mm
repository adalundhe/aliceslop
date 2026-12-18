// Live M5 Max Verification Suite for Decima Open-World Crafting Lane 1:
//   Non-Destructive Layered Landscape & Stamp Stack +
//   Decima Seamless Mesh-to-Terrain Contact Skirt Blending & Hierarchical SVT World Decals
//   - OrraMetal/Engine/World/OpenWorld/LandscapeLayersAndTerrainMeshBlend.h
//   - OrraMetal/Engine/World/OpenWorld/LandscapeLayersAndTerrainMeshBlend.hpp
//   - OrraMetal/Engine/World/OpenWorld/LandscapeLayersAndTerrainMeshBlend.metal
//   - OrraMetal/Engine/Config/World/OpenWorld/landscape_layers_and_terrain_mesh_blend_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/World/OpenWorld/LandscapeLayersAndTerrainMeshBlend.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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
//          6 Strict Negative Controls, Zero-Cost Disabled Path & VRAM Audit
// ============================================================================
void suite0AbiConfigOverridesAndDisabled( LandscapeLayersAndTerrainMeshBlendConfig& outBaseCfg ) {
	static_assert( sizeof( LandscapeLayerGpu ) == 32u );
	static_assert( sizeof( LandscapeStampGpu ) == 64u );
	static_assert( sizeof( WorldSvtDecalGpu ) == 64u );
	static_assert( sizeof( TerrainMeshSkirtInput ) == 48u );
	static_assert( sizeof( TerrainMeshSkirtOutput ) == 48u );
	static_assert( sizeof( DirtyTileDispatchGpu ) == 16u );
	static_assert( sizeof( BakedTileTexelGpu ) == 32u );
	static_assert( sizeof( SvtDecalTileTexelGpu ) == 32u );
	static_assert( sizeof( LandscapeBakeUniforms ) == 128u );

	// Verify SVT 16-bit page-table bit-packing parity with TerrainSvtAndErosion.
	const uint16_t packedPage = packOpenWorldSvtPageEntry( 9u, 5u, 3u, true );
	CHECK( openWorldSvtPageValid( packedPage ) );
	CHECK( openWorldSvtPagePhysX( packedPage ) == 9u );
	CHECK( openWorldSvtPagePhysY( packedPage ) == 5u );
	CHECK( openWorldSvtPageMip( packedPage ) == 3u );

	const auto root = engine::core::detail::discoverConfigRoot( {} );
	const auto engCfgPath =
		root / "Engine" / "Config" / "World" / "OpenWorld" / "landscape_layers_and_terrain_mesh_blend_config.json";

	const std::string engBytes = readTextFile( engCfgPath );
	CHECK( !engBytes.empty() );

	ConfigRegistry reg( root );
	auto rEng = LandscapeLayersAndTerrainMeshBlendConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( rEng ) );
	if ( !rEng ) {
		std::cerr << "[FAIL] Engine config load error: " << rEng.error().format() << "\n";
		return;
	}
	outBaseCfg = *rEng.value();
	CHECK( outBaseCfg.isValid() );
	CHECK( outBaseCfg.enabled );
	CHECK( outBaseCfg.budgets.maxEditLayers == 16u );
	CHECK( outBaseCfg.budgets.maxStamps == 512u );
	CHECK( outBaseCfg.budgets.maxSvtWorldDecals == 512u );
	CHECK( outBaseCfg.budgets.tileRes == 64u );
	CHECK( outBaseCfg.budgets.dirtyTileBatchSize == 16u );
	CHECK_NEAR( outBaseCfg.worldLayout.sdfNarrowBandM, 4.0f, 1e-6f );
	CHECK_NEAR( outBaseCfg.meshSkirtBlend.defaultBlendHeightM, 0.55f, 1e-6f );

	// VRAM budget audit: default allocation strictly < 10 MiB!
	const uint64_t defaultVramBytes = outBaseCfg.estimateGpuVramBytes();
	CHECK( defaultVramBytes > 0ull );
	CHECK( defaultVramBytes < 10ull * 1024ull * 1024ull );
	CHECK( defaultVramBytes <= uint64_t( outBaseCfg.budgets.maxVramBudgetBytes ) );

	// Upward override proof: raise caps & tuning params via ConfigRegistry without hitting hard-coded limits!
	{
		ConfigRegistry ovReg( root );
		ovReg.setEngineOverrideJson(
			"World/OpenWorld/LandscapeLayersAndTerrainMeshBlend",
			R"({
				"budgets": {
					"max_edit_layers": 32,
					"max_stamps": 1024,
					"max_svt_world_decals": 1024,
					"dirty_tile_batch_size": 24,
					"max_skirt_batch": 8192,
					"max_vram_budget_bytes": 16777216
				},
				"world_layout": {
					"sdf_narrow_band_m": 6.5
				},
				"mesh_skirt_blend": {
					"default_blend_height_m": 0.85,
					"normal_falloff_exp": 2.0
				}
			})" );
		auto ovRes = LandscapeLayersAndTerrainMeshBlendConfig::loadDefaultConfig( ovReg );
		CHECK( static_cast<bool>( ovRes ) );
		if ( ovRes ) {
			const auto& ov = *ovRes.value();
			CHECK( ov.budgets.maxEditLayers == 32u );
			CHECK( ov.budgets.maxStamps == 1024u );
			CHECK( ov.budgets.maxSvtWorldDecals == 1024u );
			CHECK( ov.budgets.dirtyTileBatchSize == 24u );
			CHECK( ov.budgets.maxSkirtBatch == 8192u );
			CHECK_NEAR( ov.worldLayout.sdfNarrowBandM, 6.5f, 1e-6f );
			CHECK_NEAR( ov.meshSkirtBlend.defaultBlendHeightM, 0.85f, 1e-6f );
			CHECK_NEAR( ov.meshSkirtBlend.normalFalloffExp, 2.0f, 1e-6f );
			CHECK( ov.estimateGpuVramBytes() <= uint64_t( ov.budgets.maxVramBudgetBytes ) );

			LandscapeLayerStackEngine ovEng( ov );
			const LandscapeBakeUniforms uOv = ovEng.buildUniforms();
			CHECK_NEAR( uOv.sdfNarrowBandM, 6.5f, 1e-6f );
			CHECK_NEAR( uOv.skirtDefaultBlendHeightM, 0.85f, 1e-6f );
			CHECK_NEAR( uOv.skirtNormalFalloffExp, 2.0f, 1e-6f );
		}
	}

	// 6 Strict Negative Controls (all MUST fail loudly with typed ConfigErrorCode).
	{
		// Neg 1: Unknown key rejected.
		const std::string badUnknown = replaceFirst(
			engBytes, "\"deterministic_seed\": 20260417,",
			"\"deterministic_seed\": 20260417, \"bogus_extra_cap\": 42," );
		auto doc1 = parseConfigJson( badUnknown, "neg1_unknown.json" );
		CHECK( static_cast<bool>( doc1 ) );
		auto res1 = LandscapeLayersAndTerrainMeshBlendConfig::fromConfig( doc1.value().asObject(),
																		  "neg1_unknown.json" );
		CHECK( !res1 && res1.error().code == ConfigErrorCode::UnknownKey );

		// Neg 2: Wrong schema_version rejected.
		const std::string badVer = replaceFirst( engBytes, "\"schema_version\": 1", "\"schema_version\": 2" );
		auto doc2 = parseConfigJson( badVer, "neg2_schema.json" );
		CHECK( static_cast<bool>( doc2 ) );
		auto res2 = LandscapeLayersAndTerrainMeshBlendConfig::fromConfig( doc2.value().asObject(),
																		  "neg2_schema.json" );
		CHECK( !res2 && res2.error().code == ConfigErrorCode::SchemaVersionMismatch );

		// Neg 3: Non-power-of-two tile_res rejected.
		const std::string badRes = replaceFirst( engBytes, "\"tile_res\": 64", "\"tile_res\": 48" );
		auto doc3 = parseConfigJson( badRes, "neg3_tileres.json" );
		CHECK( static_cast<bool>( doc3 ) );
		auto res3 = LandscapeLayersAndTerrainMeshBlendConfig::fromConfig( doc3.value().asObject(),
																		  "neg3_tileres.json" );
		CHECK( !res3 && res3.error().code == ConfigErrorCode::RangeViolation );

		// Neg 4: Cross-field decal fade violation (start >= end).
		const std::string badFade =
			replaceFirst( engBytes, "\"default_fade_start_dist_m\": 45.0", "\"default_fade_start_dist_m\": 150.0" );
		auto doc4 = parseConfigJson( badFade, "neg4_fade.json" );
		CHECK( static_cast<bool>( doc4 ) );
		auto res4 = LandscapeLayersAndTerrainMeshBlendConfig::fromConfig( doc4.value().asObject(),
																		  "neg4_fade.json" );
		CHECK( !res4 && res4.error().code == ConfigErrorCode::RangeViolation );

		// Neg 5: Zero SDF narrow-band thickness rejected.
		const std::string badSdf =
			replaceFirst( engBytes, "\"sdf_narrow_band_m\": 4.0", "\"sdf_narrow_band_m\": 0.0" );
		auto doc5 = parseConfigJson( badSdf, "neg5_sdf.json" );
		CHECK( static_cast<bool>( doc5 ) );
		auto res5 = LandscapeLayersAndTerrainMeshBlendConfig::fromConfig( doc5.value().asObject(),
																		  "neg5_sdf.json" );
		CHECK( !res5 && res5.error().code == ConfigErrorCode::RangeViolation );

		// Neg 6: Zero skirt blend height rejected.
		const std::string badSkirt = replaceFirst(
			engBytes, "\"default_blend_height_m\": 0.55", "\"default_blend_height_m\": 0.0" );
		auto doc6 = parseConfigJson( badSkirt, "neg6_skirt.json" );
		CHECK( static_cast<bool>( doc6 ) );
		auto res6 = LandscapeLayersAndTerrainMeshBlendConfig::fromConfig( doc6.value().asObject(),
																		  "neg6_skirt.json" );
		CHECK( !res6 && res6.error().code == ConfigErrorCode::RangeViolation );
	}

	// Zero-cost disabled path proof on host.
	{
		LandscapeLayersAndTerrainMeshBlendConfig disCfg = outBaseCfg;
		disCfg.enabled = false;
		CHECK( disCfg.estimateGpuVramBytes() == 0ull );
		LandscapeLayerStackEngine disEng( disCfg );
		CHECK( !disEng.isEnabled() );
		CHECK( disEng.dirtyTileCount() == 0u );
		CHECK( disEng.addLayer( kLayerStamps, 0u ) == kInvalidLandscapeId );
		LandscapeStampGpu st{};
		CHECK( disEng.addStamp( st ) == kInvalidLandscapeId );
		WorldSvtDecalGpu dc{};
		CHECK( disEng.addDecal( dc ) == kInvalidLandscapeId );
	}

	std::printf( "[PASS] Suite 0: ABI exact | Engine config OK | default VRAM=%.2f MiB (< 10 MiB) | "
				 "upward overrides OK | 6/6 negative controls rejected | disabled=0 B\n",
				 double( defaultVramBytes ) / ( 1024.0 * 1024.0 ) );
}

// ============================================================================
// SUITE 1: Non-Destructive Layer Stack, SDF Sign Convention &
//          Exact AABB Dirty-Tile Localization Proof
// ============================================================================
void suite1NonDestructiveStackAndDirtyTiles( const LandscapeLayersAndTerrainMeshBlendConfig& baseCfg ) {
	LandscapeLayerStackEngine eng( baseCfg );
	const DefaultLandscapeLayerIds layers = eng.initDefaultOrderedStack();
	CHECK( layers.macroLayerId != kInvalidLandscapeId );
	CHECK( layers.erosionLayerId != kInvalidLandscapeId );
	CHECK( layers.stampsLayerId != kInvalidLandscapeId );
	CHECK( layers.splineFlattenLayerId != kInvalidLandscapeId );

	// Add Mesa terrace stamp on Stamps layer.
	LandscapeStampGpu mesa{};
	mesa.worldCenterX = 24.0f;
	mesa.worldCenterY = 24.0f;
	mesa.radiusM = 10.0f;
	mesa.falloffWidthM = 6.0f;
	mesa.heightDeltaM = 14.0f;
	mesa.layerIndex = layers.stampsLayerId;
	mesa.blendOp = kBlendAdd;
	mesa.shapeKind = kShapeMesaTerrace;
	mesa.shapeParam = 3.0f; // 3 stepped terraces
	mesa.weight01 = 1.0f;
	mesa.enabled = 1u;
	const uint32_t mesaId = eng.addStamp( mesa );
	CHECK( mesaId != kInvalidLandscapeId );

	// Add Road SplineFlatten stamp on SplineFlatten layer (runs AFTER Stamps layer).
	LandscapeStampGpu road{};
	road.worldCenterX = 50.0f;
	road.worldCenterY = 24.0f;
	road.radiusM = 4.0f;
	road.falloffWidthM = 3.0f;
	road.heightDeltaM = 6.5f; // target elevation 6.5 m
	road.rotationRad = 0.0f;
	road.layerIndex = layers.splineFlattenLayerId;
	road.blendOp = kBlendFlatten;
	road.shapeKind = kShapeSplineStrip;
	road.shapeParam = 14.0f; // half-length 14 m -> flat core X in [32, 68], outer [29, 71]
	road.materialId = 2u;
	road.weight01 = 1.0f;
	road.enabled = 1u;
	road.flags = kStampFlagOverrideMaterial;
	const uint32_t roadId = eng.addStamp( road );
	CHECK( roadId != kInvalidLandscapeId );

	// Verify road flattens centerline cleanly to 6.5 m and overrides materialId = 2.
	const LandscapePointSample roadPt = eng.samplePointHeightAndSdfCpu( 50.0f, 24.0f, 6.5f );
	CHECK_NEAR( roadPt.heightM, 6.5f, 1e-4f );
	CHECK( roadPt.materialId == 2u );
	CHECK( ( roadPt.flags & kTexelFlagFlattened ) != 0u );

	// Snapshot full tile containing (24, 24) BEFORE adding Crater & SDF Carve.
	uint32_t mesaTx = 0u;
	uint32_t mesaTy = 0u;
	CHECK( eng.worldPointToTile( 24.0f, 24.0f, mesaTx, mesaTy ) );
	const size_t tileTexels = size_t( baseCfg.budgets.tileRes ) * size_t( baseCfg.budgets.tileRes );
	std::vector<BakedTileTexelGpu> preCraterTile( tileTexels );
	eng.bakeDirtyTileCpu( mesaTx, mesaTy, preCraterTile );
	const float preCenterH = eng.samplePointHeightAndSdfCpu( 24.0f, 24.0f, 0.0f ).heightM;
	const float preRimH = eng.samplePointHeightAndSdfCpu( 16.0f, 24.0f, 0.0f ).heightM;

	// Add Crater stamp + SDF Carve stamp directly over the Mesa.
	LandscapeStampGpu crater{};
	crater.worldCenterX = 24.0f;
	crater.worldCenterY = 24.0f;
	crater.radiusM = 6.5f;
	crater.falloffWidthM = 5.0f;
	crater.heightDeltaM = -8.5f; // excavate 8.5 m bowl + raised ejecta rim
	crater.layerIndex = layers.stampsLayerId;
	crater.blendOp = kBlendAdd;
	crater.shapeKind = kShapeCraterRim;
	crater.shapeParam = 0.30f;
	crater.materialId = 3u;
	crater.weight01 = 1.0f;
	crater.enabled = 1u;
	crater.flags = kStampFlagOverrideMaterial;
	const uint32_t craterId = eng.addStamp( crater );
	CHECK( craterId != kInvalidLandscapeId );

	LandscapeStampGpu sdfCarve{};
	sdfCarve.worldCenterX = 24.0f;
	sdfCarve.worldCenterY = 24.0f;
	sdfCarve.radiusM = 3.5f;
	sdfCarve.falloffWidthM = 2.0f;
	sdfCarve.heightDeltaM = 0.0f;
	sdfCarve.sdfCarveDepthM = 2.8f; // carve 2.8 m air pocket into solid ground!
	sdfCarve.layerIndex = layers.stampsLayerId;
	sdfCarve.blendOp = kBlendCarveSdf;
	sdfCarve.shapeKind = kShapeGaussian;
	sdfCarve.weight01 = 1.0f;
	sdfCarve.enabled = 1u;
	const uint32_t carveId = eng.addStamp( sdfCarve );
	CHECK( carveId != kInvalidLandscapeId );

	const LandscapePointSample withCraterCenter = eng.samplePointHeightAndSdfCpu( 24.0f, 24.0f, 0.0f );
	const LandscapePointSample withCraterRim = eng.samplePointHeightAndSdfCpu( 16.0f, 24.0f, 0.0f );
	CHECK( withCraterCenter.heightM < preCenterH - 7.5f ); // deep bowl excavated
	CHECK( withCraterRim.heightM > preRimH + 1.0f );       // ejecta rim raised!
	CHECK( withCraterCenter.sdfCarveM > 2.5f );
	CHECK( ( withCraterCenter.flags & kTexelFlagSdfCarved ) != 0u );

	// Verify VolumetricTerrainSdf sign convention (< 0 = SOLID, > 0 = AIR).
	const float uncarvedH = eng.samplePointHeightAndSdfCpu( 200.0f, 200.0f, 0.0f ).heightM;
	const float solidBelow = eng.samplePointHeightAndSdfCpu( 200.0f, 200.0f, uncarvedH - 1.2f ).sdf3DM;
	const float airAbove = eng.samplePointHeightAndSdfCpu( 200.0f, 200.0f, uncarvedH + 1.2f ).sdf3DM;
	CHECK_NEAR( solidBelow, -1.2f, 1e-5f );
	CHECK_NEAR( airAbove, +1.2f, 1e-5f );
	// Inside carved cavity 1.0 m below crater surface: sdf = (-1.0) + 2.8 = +1.8 > 0 (AIR!)
	const float carvedPocket =
		eng.samplePointHeightAndSdfCpu( 24.0f, 24.0f, withCraterCenter.heightM - 1.0f ).sdf3DM;
	CHECK( carvedPocket > 1.0f );

	// Non-destructive MUTE proof: mute Crater & SDF Carve -> tile reverts BIT-EXACTLY to pre-crater!
	CHECK( eng.setStampEnabled( craterId, false ) );
	CHECK( eng.setStampEnabled( carveId, false ) );
	std::vector<BakedTileTexelGpu> postMuteTile( tileTexels );
	eng.bakeDirtyTileCpu( mesaTx, mesaTy, postMuteTile );
	CHECK( std::memcmp( postMuteTile.data(), preCraterTile.data(),
						tileTexels * sizeof( BakedTileTexelGpu ) ) == 0 );

	// Layer reordering proof: move SplineFlatten BELOW Stamps -> road edge overlapping mesa changes,
	// then restore order -> reverts bit-exactly!
	const float roadEdgeBeforeReorder = eng.samplePointHeightAndSdfCpu( 33.0f, 24.0f, 0.0f ).heightM;
	CHECK( eng.reorderLayer( layers.splineFlattenLayerId, 1u ) );
	CHECK( eng.reorderLayer( layers.stampsLayerId, 3u ) );
	const float roadEdgeReordered = eng.samplePointHeightAndSdfCpu( 33.0f, 24.0f, 0.0f ).heightM;
	CHECK( std::fabs( roadEdgeReordered - roadEdgeBeforeReorder ) > 1.0f );
	CHECK( eng.reorderLayer( layers.stampsLayerId, 2u ) );
	CHECK( eng.reorderLayer( layers.splineFlattenLayerId, 3u ) );
	const float roadEdgeRestored = eng.samplePointHeightAndSdfCpu( 33.0f, 24.0f, 0.0f ).heightM;
	CHECK( roadEdgeRestored == roadEdgeBeforeReorder );

	// Exact AABB Dirty-Tile Localization proof: move 1 small stamp -> ONLY overlapping tiles dirty!
	eng.clearAllDirtyTiles();
	CHECK( eng.dirtyTileCount() == 0u );

	// Place small stamp centered inside tile (16, 16): world X in [0, 64), Y in [0, 64) -> center (32, 32).
	LandscapeStampGpu mover{};
	mover.worldCenterX = 32.0f;
	mover.worldCenterY = 32.0f;
	mover.radiusM = 5.0f;
	mover.falloffWidthM = 3.0f;
	mover.heightDeltaM = 4.0f;
	mover.layerIndex = layers.stampsLayerId;
	mover.blendOp = kBlendAdd;
	mover.shapeKind = kShapeGaussian;
	mover.weight01 = 1.0f;
	mover.enabled = 1u;
	const uint32_t moverId = eng.addStamp( mover );
	CHECK( moverId != kInvalidLandscapeId );
	CHECK( eng.dirtyTileCount() == 1u );
	CHECK( eng.isTileDirty( 16u, 16u ) );
	CHECK( !eng.isTileDirty( 15u, 16u ) );
	CHECK( !eng.isTileDirty( 17u, 16u ) );

	// Clear dirty bits, then move the stamp into tile (17, 16) at center (96, 32).
	eng.clearAllDirtyTiles();
	CHECK( eng.dirtyTileCount() == 0u );
	CHECK( eng.moveStamp( moverId, 96.0f, 32.0f ) );

	// ONLY the old tile (16, 16) and new tile (17, 16) must be dirty out of 1,024 total tiles!
	CHECK( eng.dirtyTileCount() == 2u );
	CHECK( eng.isTileDirty( 16u, 16u ) );
	CHECK( eng.isTileDirty( 17u, 16u ) );
	CHECK( !eng.isTileDirty( 0u, 0u ) );
	CHECK( !eng.isTileDirty( 15u, 16u ) );
	CHECK( !eng.isTileDirty( 18u, 16u ) );
	CHECK( !eng.isTileDirty( 16u, 15u ) );
	CHECK( !eng.isTileDirty( 16u, 17u ) );
	CHECK( !eng.isTileDirty( 31u, 31u ) );

	std::vector<DirtyTileDispatchGpu> batch( baseCfg.budgets.dirtyTileBatchSize );
	const uint32_t collected = eng.collectDirtyTileBatch( batch, /*consumeDirtyBits=*/true );
	CHECK( collected == 2u );
	CHECK( eng.dirtyTileCount() == 0u );
	CHECK( batch[0].tileX == 16u && batch[0].tileY == 16u );
	CHECK( batch[1].tileX == 17u && batch[1].tileY == 16u );

	// Regression (v1_codex #6): Adding the first explicit layer after baking an implicit-layer stamp
	// MUST mark all tiles dirty because explicit evaluation replaces implicit Macro+Erosion+AllStamps!
	{
		LandscapeLayerStackEngine impEng( baseCfg );
		LandscapeStampGpu impStamp{};
		impStamp.worldCenterX = 32.0f;
		impStamp.worldCenterY = 32.0f;
		impStamp.radiusM = 8.0f;
		impStamp.falloffWidthM = 4.0f;
		impStamp.heightDeltaM = 6.0f;
		impStamp.blendOp = kBlendAdd;
		impStamp.shapeKind = kShapeGaussian;
		impStamp.flags = kLandscapeStampFlagNone;
		CHECK( impEng.addStamp( impStamp ) != kInvalidLandscapeId );
		impEng.clearAllDirtyTiles();
		CHECK( impEng.dirtyTileCount() == 0u );
		const uint32_t firstExplicit = impEng.addLayer( kLayerStamps, 0u, 1.0f, 1.0f, true );
		CHECK( firstExplicit != kInvalidLandscapeId );
		CHECK( impEng.dirtyTileCount() == baseCfg.budgets.worldTilesX * baseCfg.budgets.worldTilesY );
	}

	std::printf( "[PASS] Suite 1: Non-destructive mute=BIT-EXACT (0 B diff across %zu texels) | "
				 "Crater bowl=%.2fm->%.2fm rim=%.2fm->%.2fm | SDF solid=%.2f air=%.2f carved=+%.2f | "
				 "Dirty-tile move=2/1024 tiles (1022 skipped)\n",
				 tileTexels, preCenterH, withCraterCenter.heightM, preRimH, withCraterRim.heightM, solidBelow,
				 airAbove, carvedPocket );
}

// ============================================================================
// SUITE 2: Decima Mesh-to-Terrain Contact Skirt Blend Proof
// ============================================================================
void suite2MeshToTerrainContactSkirtBlend( const LandscapeLayersAndTerrainMeshBlendConfig& baseCfg ) {
	LandscapeLayerStackEngine eng( baseCfg );
	const LandscapeBakeUniforms u = eng.buildUniforms();

	// Sloped grassy-loam terrain vs protruding granite cliff rock mesh.
	const float tLen = std::sqrt( 0.30f * 0.30f + 0.25f * 0.25f + 0.92f * 0.92f );
	const float tNx = 0.30f / tLen, tNy = -0.25f / tLen, tNz = 0.92f / tLen;
	const float mLen = std::sqrt( 0.60f * 0.60f + 0.45f * 0.45f + 0.66f * 0.66f );
	const float mNx = -0.60f / mLen, mNy = 0.45f / mLen, mNz = 0.66f / mLen;

	const float meshAlbR = 0.48f, meshAlbG = 0.45f, meshAlbB = 0.42f, meshRough = 0.72f;
	const float terrAlbR = 0.22f, terrAlbG = 0.30f, terrAlbB = 0.14f, terrRough = 0.85f;
	const float terrWet = 0.65f;
	const float terrHeight = 12.0f;
	const float skirtH = 0.50f;

	// Case A: Exact terrain contact seam (heightAboveTerrain == 0.0 m, no snow).
	const TerrainMeshSkirtInput seamIn = makeTerrainMeshSkirtInput(
		18.5f, -7.25f, terrHeight + 0.0f, mNx, mNy, mNz, meshAlbR, meshAlbG, meshAlbB, meshRough, terrHeight,
		tNx, tNy, tNz, terrAlbR, terrAlbG, terrAlbB, terrRough, terrWet, 0.0f, skirtH, kSkirtInFlagAll );
	const TerrainMeshSkirtOutput seamOut = evalTerrainMeshSkirtBlend( seamIn, u );
	CHECK_NEAR( seamOut.blendFactor01, 1.0f, 1e-6f );
	CHECK_NEAR( seamOut.blendedNormalX, tNx, 1e-4f );
	CHECK_NEAR( seamOut.blendedNormalY, tNy, 1e-4f );
	CHECK_NEAR( seamOut.blendedNormalZ, tNz, 1e-4f );
	CHECK_NEAR( seamOut.blendedAlbedoR, terrAlbR, 1e-4f );
	CHECK_NEAR( seamOut.blendedAlbedoG, terrAlbG, 1e-4f );
	CHECK_NEAR( seamOut.blendedAlbedoB, terrAlbB, 1e-4f );
	CHECK_NEAR( seamOut.blendedRoughness, terrRough, 1e-4f );
	CHECK_NEAR( seamOut.blendedWetness01, terrWet, 1e-4f );
	CHECK_NEAR( seamOut.snowLipThicknessM, 0.0f, 1e-6f );
	CHECK( ( seamOut.flags & kSkirtOutFlagFullyTerrain ) != 0u );

	// Case B: Above skirt blend band (heightAboveTerrain = 0.65 m > 0.50 m) -> original rock 100% preserved!
	const TerrainMeshSkirtInput rockIn = makeTerrainMeshSkirtInput(
		18.5f, -7.25f, terrHeight + 0.65f, mNx, mNy, mNz, meshAlbR, meshAlbG, meshAlbB, meshRough, terrHeight,
		tNx, tNy, tNz, terrAlbR, terrAlbG, terrAlbB, terrRough, terrWet, 0.0f, skirtH, kSkirtInFlagAll );
	const TerrainMeshSkirtOutput rockOut = evalTerrainMeshSkirtBlend( rockIn, u );
	CHECK_NEAR( rockOut.blendFactor01, 0.0f, 1e-6f );
	CHECK_NEAR( rockOut.blendedNormalX, mNx, 1e-4f );
	CHECK_NEAR( rockOut.blendedNormalY, mNy, 1e-4f );
	CHECK_NEAR( rockOut.blendedNormalZ, mNz, 1e-4f );
	CHECK_NEAR( rockOut.blendedAlbedoR, meshAlbR, 1e-4f );
	CHECK_NEAR( rockOut.blendedAlbedoG, meshAlbG, 1e-4f );
	CHECK_NEAR( rockOut.blendedAlbedoB, meshAlbB, 1e-4f );
	CHECK_NEAR( rockOut.blendedRoughness, meshRough, 1e-4f );
	CHECK_NEAR( rockOut.blendedWetness01, 0.0f, 1e-6f );
	CHECK( ( rockOut.flags & kSkirtOutFlagFullyMesh ) != 0u );

	// Case C: Mid-skirt stochastic noise break-up & unit-length RNM normals across 16 XY positions.
	float minMidBlend = 1.0f;
	float maxMidBlend = 0.0f;
	for ( int i = 0; i < 16; ++i ) {
		const float px = 10.0f + float( i ) * 0.73f;
		const float py = -5.0f + float( i ) * 1.19f;
		const TerrainMeshSkirtInput midIn = makeTerrainMeshSkirtInput(
			px, py, terrHeight + 0.25f, mNx, mNy, mNz, meshAlbR, meshAlbG, meshAlbB, meshRough, terrHeight, tNx,
			tNy, tNz, terrAlbR, terrAlbG, terrAlbB, terrRough, terrWet, 0.0f, skirtH, kSkirtInFlagAll );
		const TerrainMeshSkirtOutput midOut = evalTerrainMeshSkirtBlend( midIn, u );
		CHECK( midOut.blendFactor01 > 0.01f && midOut.blendFactor01 < 0.99f );
		const float nLen = std::sqrt( midOut.blendedNormalX * midOut.blendedNormalX +
									  midOut.blendedNormalY * midOut.blendedNormalY +
									  midOut.blendedNormalZ * midOut.blendedNormalZ );
		CHECK_NEAR( nLen, 1.0f, 1e-5f );
		minMidBlend = std::min( minMidBlend, midOut.blendFactor01 );
		maxMidBlend = std::max( maxMidBlend, midOut.blendFactor01 );
	}
	CHECK( maxMidBlend - minMidBlend > 0.05f ); // Organic stochastic noise break-up verified!

	// Case D: Drifted snow-lip rises cleanly and monotonically when terrain carries snow!
	const TerrainMeshSkirtInput snow0In = makeTerrainMeshSkirtInput(
		18.5f, -7.25f, terrHeight + 0.08f, mNx, mNy, mNz, meshAlbR, meshAlbG, meshAlbB, meshRough, terrHeight,
		tNx, tNy, tNz, 0.88f, 0.91f, 0.95f, 0.56f, 0.15f, 0.0f, skirtH, kSkirtInFlagAll );
	const TerrainMeshSkirtInput snow12In = makeTerrainMeshSkirtInput(
		18.5f, -7.25f, terrHeight + 0.08f, mNx, mNy, mNz, meshAlbR, meshAlbG, meshAlbB, meshRough, terrHeight,
		tNx, tNy, tNz, 0.88f, 0.91f, 0.95f, 0.56f, 0.15f, 0.12f, skirtH, kSkirtInFlagAll );
	const TerrainMeshSkirtInput snow30In = makeTerrainMeshSkirtInput(
		18.5f, -7.25f, terrHeight + 0.08f, mNx, mNy, mNz, meshAlbR, meshAlbG, meshAlbB, meshRough, terrHeight,
		tNx, tNy, tNz, 0.88f, 0.91f, 0.95f, 0.56f, 0.15f, 0.30f, skirtH, kSkirtInFlagAll );
	const TerrainMeshSkirtInput snowAboveIn = makeTerrainMeshSkirtInput(
		18.5f, -7.25f, terrHeight + 0.85f, mNx, mNy, mNz, meshAlbR, meshAlbG, meshAlbB, meshRough, terrHeight,
		tNx, tNy, tNz, 0.88f, 0.91f, 0.95f, 0.56f, 0.15f, 0.30f, skirtH, kSkirtInFlagAll );

	const TerrainMeshSkirtOutput snow0Out = evalTerrainMeshSkirtBlend( snow0In, u );
	const TerrainMeshSkirtOutput snow12Out = evalTerrainMeshSkirtBlend( snow12In, u );
	const TerrainMeshSkirtOutput snow30Out = evalTerrainMeshSkirtBlend( snow30In, u );
	const TerrainMeshSkirtOutput snowAboveOut = evalTerrainMeshSkirtBlend( snowAboveIn, u );

	CHECK_NEAR( snow0Out.snowLipThicknessM, 0.0f, 1e-6f );
	CHECK( ( snow0Out.flags & kSkirtOutFlagSnowLipActive ) == 0u );
	CHECK( snow12Out.snowLipThicknessM > 0.05f );
	CHECK( ( snow12Out.flags & kSkirtOutFlagSnowLipActive ) != 0u );
	CHECK( snow30Out.snowLipThicknessM > snow12Out.snowLipThicknessM * 2.0f );
	CHECK_NEAR( snowAboveOut.snowLipThicknessM, 0.0f, 1e-6f );
	CHECK_NEAR( snowAboveOut.blendedAlbedoR, meshAlbR, 1e-4f );
	CHECK( ( snowAboveOut.flags & kSkirtOutFlagFullyMesh ) != 0u );

	// Regression: Deep snow drift extending above skirt blendH (terrSnowM * snowGain > blendH)
	// tints albedo above blendH, so kSkirtOutFlagFullyMesh MUST be cleared and kSkirtOutFlagBlended set!
	const TerrainMeshSkirtInput deepSnowAboveIn = makeTerrainMeshSkirtInput(
		18.5f, -7.25f, terrHeight + 0.65f, mNx, mNy, mNz, meshAlbR, meshAlbG, meshAlbB, meshRough, terrHeight,
		tNx, tNy, tNz, 0.88f, 0.91f, 0.95f, 0.56f, 0.15f, 1.20f, skirtH, kSkirtInFlagAll );
	const TerrainMeshSkirtOutput deepSnowAboveOut = evalTerrainMeshSkirtBlend( deepSnowAboveIn, u );
	CHECK_NEAR( deepSnowAboveOut.blendFactor01, 0.0f, 1e-6f );
	CHECK( deepSnowAboveOut.snowLipThicknessM > 0.06f );
	CHECK( deepSnowAboveOut.blendedAlbedoR > meshAlbR + 0.15f );
	CHECK( ( deepSnowAboveOut.flags & kSkirtOutFlagSnowLipActive ) != 0u );
	CHECK( ( deepSnowAboveOut.flags & kSkirtOutFlagBlended ) != 0u );
	CHECK( ( deepSnowAboveOut.flags & kSkirtOutFlagFullyMesh ) == 0u );

	std::printf( "[PASS] Suite 2: Contact seam h=0m exact terrain match | h>skirtH 100%% mesh preserved | "
				 "noise breakup span=[%.3f..%.3f] | snowLip: 0->%.3fm->%.3fm (above=%.3fm)\n",
				 minMidBlend, maxMidBlend, snow12Out.snowLipThicknessM, snow30Out.snowLipThicknessM,
				 snowAboveOut.snowLipThicknessM );
}

// ============================================================================
// SUITE 3: Hierarchical SVT World Decal Priority & Distance-Fade Proof
// ============================================================================
void suite3SvtWorldDecalPriorityAndFade( const LandscapeLayersAndTerrainMeshBlendConfig& baseCfg ) {
	LandscapeLayerStackEngine eng( baseCfg );
	(void)eng.initDefaultOrderedStack();

	// Deliberately insert higher-priority Scorch BEFORE lower-priority Tire Rut
	// to prove ascending priority sorting overrides regardless of insertion order!
	WorldSvtDecalGpu scorch{};
	scorch.worldPosX = 32.5f;
	scorch.worldPosY = 32.5f;
	scorch.halfExtentX = 8.0f;
	scorch.halfExtentY = 8.0f;
	scorch.rotationRad = 0.25f;
	scorch.priority = 50u;
	scorch.decalKind = kDecalBlastScorch;
	scorch.albedoR = 0.05f;
	scorch.albedoG = 0.05f;
	scorch.albedoB = 0.05f;
	scorch.roughness = 0.94f;
	scorch.wetness01 = 0.02f;
	scorch.fadeStartDistM = 45.0f;
	scorch.fadeEndDistM = 120.0f;
	scorch.opacity01 = 1.0f;
	scorch.enabled = 1u;
	const uint32_t scorchId = eng.addDecal( scorch );
	CHECK( scorchId != kInvalidLandscapeId );

	WorldSvtDecalGpu rut{};
	rut.worldPosX = 32.5f;
	rut.worldPosY = 32.5f;
	rut.halfExtentX = 12.0f;
	rut.halfExtentY = 5.0f;
	rut.rotationRad = 0.0f;
	rut.priority = 10u;
	rut.decalKind = kDecalTireRut;
	rut.albedoR = 0.34f;
	rut.albedoG = 0.25f;
	rut.albedoB = 0.16f;
	rut.roughness = 0.62f;
	rut.wetness01 = 0.58f;
	rut.fadeStartDistM = 45.0f;
	rut.fadeEndDistM = 120.0f;
	rut.opacity01 = 1.0f;
	rut.enabled = 1u;
	const uint32_t rutId = eng.addDecal( rut );
	CHECK( rutId != kInvalidLandscapeId );

	// Add Snow Drift decal nearby to confirm snowDepthM accumulation.
	WorldSvtDecalGpu snowDecal{};
	snowDecal.worldPosX = 16.5f;
	snowDecal.worldPosY = 16.5f;
	snowDecal.halfExtentX = 6.0f;
	snowDecal.halfExtentY = 4.0f;
	snowDecal.priority = 25u;
	snowDecal.decalKind = kDecalSnowDrift;
	snowDecal.albedoR = 0.90f;
	snowDecal.albedoG = 0.92f;
	snowDecal.albedoB = 0.96f;
	snowDecal.roughness = 0.55f;
	snowDecal.wetness01 = 0.10f;
	snowDecal.fadeStartDistM = 45.0f;
	snowDecal.fadeEndDistM = 120.0f;
	snowDecal.opacity01 = 1.0f;
	snowDecal.enabled = 1u;
	CHECK( eng.addDecal( snowDecal ) != kInvalidLandscapeId );

	// Tile (16, 16) spans world [0, 64) x [0, 64), texel (32, 32) is at world (32.5, 32.5)!
	const DirtyTileDispatchGpu tile16{ 16u, 16u, 0u, 1u };
	const size_t tileTexels = size_t( baseCfg.budgets.tileRes ) * size_t( baseCfg.budgets.tileRes );
	std::vector<BakedTileTexelGpu> bakedTile( tileTexels );
	std::vector<SvtDecalTileTexelGpu> decalNear( tileTexels );
	std::vector<SvtDecalTileTexelGpu> decalMuted( tileTexels );
	std::vector<SvtDecalTileTexelGpu> decalMid( tileTexels );
	std::vector<SvtDecalTileTexelGpu> decalFar( tileTexels );

	eng.bakeDirtyTileBatchCpu( std::span<const DirtyTileDispatchGpu>( &tile16, 1u ), bakedTile );
	const size_t centerIdx = 32u * size_t( baseCfg.budgets.tileRes ) + 32u;
	const size_t snowIdx = 16u * size_t( baseCfg.budgets.tileRes ) + 16u;
	const float centerH = bakedTile[centerIdx].heightM;

	// Near camera (10 m away < 45 m fade start): scorch (priority 50) MUST override tire rut (priority 10)!
	eng.compositeSvtDecalsBatchCpu( std::span<const DirtyTileDispatchGpu>( &tile16, 1u ), bakedTile, decalNear,
									32.5f, 32.5f, centerH + 10.0f );
	const auto& cNear = decalNear[centerIdx];
	CHECK( svtDecalMetaApplied( cNear.decalMeta ) );
	CHECK( svtDecalMetaTopKind( cNear.decalMeta ) == kDecalBlastScorch );
	CHECK( svtDecalMetaCount( cNear.decalMeta ) == 2u );
	CHECK_NEAR( cNear.albedoR, 0.05f, 1e-4f );
	CHECK_NEAR( cNear.roughness, 0.94f, 1e-4f );
	CHECK_NEAR( cNear.totalDecalWeight01, 1.0f, 1e-4f );
	CHECK( decalNear[snowIdx].snowDepthM > 0.20f );

	// Mute scorch -> underlying tire rut cleanly revealed!
	CHECK( eng.setDecalEnabled( scorchId, false ) );
	eng.compositeSvtDecalsBatchCpu( std::span<const DirtyTileDispatchGpu>( &tile16, 1u ), bakedTile, decalMuted,
									32.5f, 32.5f, centerH + 10.0f );
	const auto& cMuted = decalMuted[centerIdx];
	CHECK( svtDecalMetaApplied( cMuted.decalMeta ) );
	CHECK( svtDecalMetaTopKind( cMuted.decalMeta ) == kDecalTireRut );
	CHECK( svtDecalMetaCount( cMuted.decalMeta ) == 1u );
	CHECK_NEAR( cMuted.albedoR, 0.34f, 1e-4f );
	CHECK_NEAR( cMuted.wetness01, 0.58f, 1e-4f );

	// Re-enable scorch & prove smooth distance fade attenuation: near (10m) -> mid (82.5m) -> far (150m).
	CHECK( eng.setDecalEnabled( scorchId, true ) );
	eng.compositeSvtDecalsBatchCpu( std::span<const DirtyTileDispatchGpu>( &tile16, 1u ), bakedTile, decalMid,
									32.5f + 82.5f, 32.5f, centerH );
	eng.compositeSvtDecalsBatchCpu( std::span<const DirtyTileDispatchGpu>( &tile16, 1u ), bakedTile, decalFar,
									32.5f + 150.0f, 32.5f, centerH );

	const float wNear = cNear.totalDecalWeight01;
	const float wMid = decalMid[centerIdx].totalDecalWeight01;
	const float wFar = decalFar[centerIdx].totalDecalWeight01;
	CHECK( wNear > 0.99f );
	CHECK( wMid > 0.15f && wMid < 0.85f );
	CHECK( wNear > wMid && wMid > wFar );
	CHECK_NEAR( wFar, 0.0f, 1e-6f );
	CHECK( !svtDecalMetaApplied( decalFar[centerIdx].decalMeta ) );

	std::printf( "[PASS] Suite 3: Priority override Scorch(50)>TireRut(10) verified | mute reveals rut | "
				 "fade near(10m)=%.3f -> mid(82.5m)=%.3f -> far(150m)=%.3f | snowDrift=%.3fm\n",
				 wNear, wMid, wFar, decalNear[snowIdx].snowDepthM );
}

// ============================================================================
// SUITE 4: Live Metal 3.1 GPU Compute + Exact CPU <-> GPU Parity (< 1e-4) +
//          VRAM < 10 MiB Audit + Regional Bake < 2 ms + 0 Steady-State Allocs
// ============================================================================
void suite4MetalGpuParityAndZeroAlloc( const LandscapeLayersAndTerrainMeshBlendConfig& baseCfg ) {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		CHECK( gpu != nil );
		if ( gpu == nil ) {
			return;
		}
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		CHECK( queue != nil );

		const auto root = engine::core::detail::discoverConfigRoot( {} );
		const auto headerPath =
			root / "Engine" / "World" / "OpenWorld" / "LandscapeLayersAndTerrainMeshBlend.h";
		const auto metalPath =
			root / "Engine" / "World" / "OpenWorld" / "LandscapeLayersAndTerrainMeshBlend.metal";
		const std::string mergedSrc = loadMergedMetalSource(
			headerPath, metalPath, "#include \"LandscapeLayersAndTerrainMeshBlend.h\"" );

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

		// Disabled GPU engine allocates strictly 0 bytes VRAM!
		{
			LandscapeLayersAndTerrainMeshBlendConfig disCfg = baseCfg;
			disCfg.enabled = false;
			LandscapeLayersGpuEngine disGpu;
			disGpu.init( gpu, queue, lib, disCfg );
			CHECK( !disGpu.isEnabled() );
			CHECK( disGpu.vramBytesAllocated() == 0ull );
		}

		// Enabled GPU engine VRAM audit (< 10 MiB!).
		LandscapeLayersGpuEngine gpuEng;
		gpuEng.init( gpu, queue, lib, baseCfg );
		CHECK( gpuEng.isEnabled() );
		CHECK( gpuEng.vramBytesAllocated() > 0ull );
		CHECK( gpuEng.vramBytesAllocated() < 10ull * 1024ull * 1024ull );
		CHECK( gpuEng.vramBytesAllocated() == baseCfg.estimateGpuVramBytes() );

		// Build representative open-world terrain + stamps + decals + mesh skirts on host.
		LandscapeLayerStackEngine host( baseCfg );
		const DefaultLandscapeLayerIds layers = host.initDefaultOrderedStack();
		// Baseline macro/erosion world is baked; clear dirty bits so only regional edit tiles are queued!
		host.clearAllDirtyTiles();

		// Exercise ALL 5 stamp shapes and ALL 7 blend ops.
		LandscapeStampGpu s0{};
		s0.worldCenterX = 28.0f;
		s0.worldCenterY = 26.0f;
		s0.radiusM = 12.0f;
		s0.falloffWidthM = 6.0f;
		s0.heightDeltaM = 16.0f;
		s0.layerIndex = layers.stampsLayerId;
		s0.blendOp = kBlendAdd;
		s0.shapeKind = kShapeMesaTerrace;
		s0.shapeParam = 4.0f;
		s0.materialId = 1u;
		s0.flags = kStampFlagOverrideMaterial;
		const uint32_t idMesa = host.addStamp( s0 );

		LandscapeStampGpu s1{};
		s1.worldCenterX = 76.0f;
		s1.worldCenterY = 34.0f;
		s1.radiusM = 10.0f;
		s1.falloffWidthM = 5.0f;
		s1.heightDeltaM = -7.0f;
		s1.layerIndex = layers.stampsLayerId;
		s1.blendOp = kBlendAdd;
		s1.shapeKind = kShapeCraterRim;
		s1.shapeParam = 0.32f;
		s1.materialId = 3u;
		s1.flags = kStampFlagOverrideMaterial;
		const uint32_t idCrater = host.addStamp( s1 );

		LandscapeStampGpu s2{};
		s2.worldCenterX = 48.0f;
		s2.worldCenterY = 52.0f;
		s2.radiusM = 14.0f;
		s2.falloffWidthM = 4.0f;
		s2.heightDeltaM = 11.0f;
		s2.rotationRad = 0.65f;
		s2.layerIndex = layers.stampsLayerId;
		s2.blendOp = kBlendMax;
		s2.shapeKind = kShapeCliffEscarpment;
		s2.shapeParam = 4.5f;
		(void)host.addStamp( s2 );

		LandscapeStampGpu s3{};
		s3.worldCenterX = 64.0f;
		s3.worldCenterY = 24.0f;
		s3.radiusM = 4.5f;
		s3.falloffWidthM = 3.5f;
		s3.heightDeltaM = 5.0f;
		s3.rotationRad = 0.2f;
		s3.layerIndex = layers.splineFlattenLayerId;
		s3.blendOp = kBlendFlatten;
		s3.shapeKind = kShapeSplineStrip;
		s3.shapeParam = 22.0f;
		s3.materialId = 2u;
		s3.flags = kStampFlagOverrideMaterial;
		(void)host.addStamp( s3 );

		LandscapeStampGpu s4{};
		s4.worldCenterX = 76.0f;
		s4.worldCenterY = 34.0f;
		s4.radiusM = 5.0f;
		s4.falloffWidthM = 2.5f;
		s4.sdfCarveDepthM = 2.6f;
		s4.layerIndex = layers.stampsLayerId;
		s4.blendOp = kBlendCarveSdf;
		s4.shapeKind = kShapeGaussian;
		(void)host.addStamp( s4 );

		LandscapeStampGpu s5{};
		s5.worldCenterX = 18.0f;
		s5.worldCenterY = 50.0f;
		s5.radiusM = 9.0f;
		s5.falloffWidthM = 4.0f;
		s5.layerIndex = layers.stampsLayerId;
		s5.blendOp = kBlendMaterialOverride;
		s5.shapeKind = kShapeGaussian;
		s5.materialId = 5u; // Alpine snowpack
		(void)host.addStamp( s5 );

		LandscapeStampGpu s6{};
		s6.worldCenterX = 14.0f;
		s6.worldCenterY = 18.0f;
		s6.radiusM = 6.0f;
		s6.falloffWidthM = 3.0f;
		s6.heightDeltaM = -3.0f;
		s6.layerIndex = layers.stampsLayerId;
		s6.blendOp = kBlendMin;
		s6.shapeKind = kShapeGaussian;
		(void)host.addStamp( s6 );

		LandscapeStampGpu s7{};
		s7.worldCenterX = 42.0f;
		s7.worldCenterY = 12.0f;
		s7.radiusM = 7.0f;
		s7.falloffWidthM = 3.5f;
		s7.heightDeltaM = 9.0f;
		s7.layerIndex = layers.stampsLayerId;
		s7.blendOp = kBlendAlpha;
		s7.shapeKind = kShapeGaussian;
		s7.weight01 = 0.75f;
		(void)host.addStamp( s7 );

		// Exercise ALL 6 SVT world decal kinds with distinct priorities.
		for ( uint32_t k = 0u; k < 6u; ++k ) {
			WorldSvtDecalGpu d{};
			d.worldPosX = 24.0f + float( k ) * 11.0f;
			d.worldPosY = 26.0f + float( k % 3u ) * 12.0f;
			d.halfExtentX = 8.0f;
			d.halfExtentY = 5.0f;
			d.rotationRad = float( k ) * 0.42f;
			d.priority = ( 6u - k ) * 10u; // Reverse insertion order to test sorting!
			d.decalKind = k;
			d.albedoR = 0.12f + 0.13f * float( k );
			d.albedoG = 0.18f + 0.10f * float( k );
			d.albedoB = 0.14f + 0.12f * float( k );
			d.roughness = 0.45f + 0.08f * float( k );
			d.wetness01 = 0.15f * float( k % 4u );
			d.fadeStartDistM = 45.0f;
			d.fadeEndDistM = 120.0f;
			d.opacity01 = 0.90f;
			d.enabled = 1u;
			(void)host.addDecal( d );
		}

		// Build 256 mesh-to-terrain contact skirt inputs spanning seams, mid-skirts, rock tops & snow.
		std::vector<TerrainMeshSkirtInput> skirtInputs( 256u );
		for ( uint32_t i = 0u; i < 256u; ++i ) {
			const float frac = float( i % 32u ) / 24.0f; // spans [0.0 .. 1.29] of blend height!
			const float terrH = 10.0f + float( i % 7u ) * 1.3f;
			const float blendH = 0.40f + 0.05f * float( i % 5u );
			const float snowM = ( ( i % 3u ) == 0u ) ? ( 0.08f * float( ( i / 3u ) % 5u ) ) : 0.0f;
			const float wx = 12.0f + float( i ) * 0.61f;
			const float wy = -18.0f + float( i ) * 0.89f;
			skirtInputs[i] = makeTerrainMeshSkirtInput(
				wx, wy, terrH + frac * blendH, -0.55f + 0.03f * float( i % 10u ), 0.35f, 0.75f, 0.46f, 0.43f,
				0.40f, 0.72f, terrH, 0.22f, -0.18f, 0.95f, 0.20f, 0.28f, 0.13f, 0.86f,
				0.10f * float( i % 8u ), snowM, blendH, kSkirtInFlagAll );
		}

		// Pre-allocate ALL CPU scratch & parity buffers BEFORE the zero-alloc probe!
		const size_t tileTexels = size_t( baseCfg.budgets.tileRes ) * size_t( baseCfg.budgets.tileRes );
		std::vector<DirtyTileDispatchGpu> batch( baseCfg.budgets.dirtyTileBatchSize );
		std::vector<BakedTileTexelGpu> cpuBaked( baseCfg.budgets.dirtyTileBatchSize * tileTexels );
		std::vector<SvtDecalTileTexelGpu> cpuDecals( baseCfg.budgets.dirtyTileBatchSize * tileTexels );
		std::vector<TerrainMeshSkirtOutput> cpuSkirts( skirtInputs.size() );

		// Zero steady-state heap allocations proof on CPU!
		uint64_t steadyAllocs = 0ull;
		uint32_t dirtyCount = 0u;
		const float camX = 48.0f, camY = 36.0f, camZ = 18.0f;
		{
			ScopedZeroAllocProbe probe;
			CHECK( host.moveStamp( idCrater, 78.0f, 36.0f ) );
			CHECK( host.setStampEnabled( idMesa, false ) );
			CHECK( host.setStampEnabled( idMesa, true ) );
			dirtyCount = host.collectDirtyTileBatch( batch, /*consumeDirtyBits=*/false );
			const auto activeBatch = std::span<const DirtyTileDispatchGpu>( batch.data(), dirtyCount );
			host.bakeDirtyTileBatchCpu( activeBatch, cpuBaked, -0.5f );
			host.compositeSvtDecalsBatchCpu( activeBatch, cpuBaked, cpuDecals, camX, camY, camZ );
			host.evaluateMeshSkirtBatchCpu( skirtInputs, cpuSkirts );
			steadyAllocs = probe.allocations();
		}
		CHECK( steadyAllocs == 0ull );
		CHECK( dirtyCount > 0u && dirtyCount <= baseCfg.budgets.dirtyTileBatchSize );

		// Run identical batch on live M5 Max Metal 3.1 GPU!
		const auto activeBatch = std::span<const DirtyTileDispatchGpu>( batch.data(), dirtyCount );
		const LandscapeBakeUniforms uBake =
			host.buildUniforms( camX, camY, camZ, -0.5f, dirtyCount, uint32_t( skirtInputs.size() ) );

		gpuEng.uploadFromHost( host );
		const double msBake = gpuEng.dispatchBakeDirtyTiles( uBake, activeBatch );
		const double msDecal = gpuEng.dispatchCompositeSvtDecals( uBake, activeBatch );
		const double msSkirt = gpuEng.dispatchMeshSkirtBlendBatch( uBake, skirtInputs );

		// Regional GPU rebake performance target: < 2.0 ms!
		CHECK( msBake < 2.0 );
		CHECK( msDecal < 2.0 );
		CHECK( msSkirt < 2.0 );

		// 1. Verify Baked Tile Height, Normal & Narrow-Band SDF CPU <-> GPU parity (< 1e-4) & 0 NaN/Inf.
		const auto gpuBaked = gpuEng.bakedTexelsSpan();
		const size_t activeTexels = size_t( dirtyCount ) * tileTexels;
		CHECK( gpuBaked.size() == activeTexels );
		float maxBakeErr = 0.0f;
		uint32_t carvedCount = 0u;
		for ( size_t i = 0u; i < activeTexels; ++i ) {
			const auto& c = cpuBaked[i];
			const auto& g = gpuBaked[i];
			CHECK( std::isfinite( g.heightM ) && std::isfinite( g.sdfNarrowBandM ) &&
				   std::isfinite( g.normalX ) && std::isfinite( g.normalY ) && std::isfinite( g.normalZ ) &&
				   std::isfinite( g.slope01 ) );
			CHECK( c.materialId == g.materialId );
			CHECK( c.flags == g.flags );
			if ( ( g.flags & kTexelFlagSdfCarved ) != 0u ) {
				++carvedCount;
			}
			maxBakeErr = std::max( maxBakeErr, relDiff( c.heightM, g.heightM ) );
			maxBakeErr = std::max( maxBakeErr, relDiff( c.sdfNarrowBandM, g.sdfNarrowBandM ) );
			maxBakeErr = std::max( maxBakeErr, std::fabs( c.normalX - g.normalX ) );
			maxBakeErr = std::max( maxBakeErr, std::fabs( c.normalY - g.normalY ) );
			maxBakeErr = std::max( maxBakeErr, std::fabs( c.normalZ - g.normalZ ) );
			maxBakeErr = std::max( maxBakeErr, std::fabs( c.slope01 - g.slope01 ) );
		}
		CHECK( carvedCount > 0u );
		CHECK( maxBakeErr < 1.0e-4f );

		// 2. Verify SVT World Decal Composite CPU <-> GPU parity (< 1e-4) & 0 NaN/Inf.
		const auto gpuDecals = gpuEng.svtDecalTexelsSpan();
		CHECK( gpuDecals.size() == activeTexels );
		float maxDecalErr = 0.0f;
		uint32_t decaledTexels = 0u;
		for ( size_t i = 0u; i < activeTexels; ++i ) {
			const auto& c = cpuDecals[i];
			const auto& g = gpuDecals[i];
			CHECK( std::isfinite( g.albedoR ) && std::isfinite( g.albedoG ) && std::isfinite( g.albedoB ) &&
				   std::isfinite( g.roughness ) && std::isfinite( g.wetness01 ) &&
				   std::isfinite( g.snowDepthM ) && std::isfinite( g.totalDecalWeight01 ) );
			CHECK( c.decalMeta == g.decalMeta );
			if ( svtDecalMetaApplied( g.decalMeta ) ) {
				++decaledTexels;
			}
			maxDecalErr = std::max( maxDecalErr, std::fabs( c.albedoR - g.albedoR ) );
			maxDecalErr = std::max( maxDecalErr, std::fabs( c.albedoG - g.albedoG ) );
			maxDecalErr = std::max( maxDecalErr, std::fabs( c.albedoB - g.albedoB ) );
			maxDecalErr = std::max( maxDecalErr, std::fabs( c.roughness - g.roughness ) );
			maxDecalErr = std::max( maxDecalErr, std::fabs( c.wetness01 - g.wetness01 ) );
			maxDecalErr = std::max( maxDecalErr, std::fabs( c.snowDepthM - g.snowDepthM ) );
			maxDecalErr = std::max( maxDecalErr, std::fabs( c.totalDecalWeight01 - g.totalDecalWeight01 ) );
		}
		CHECK( decaledTexels > 50u );
		CHECK( maxDecalErr < 1.0e-4f );

		// 3. Verify Mesh-to-Terrain Contact Skirt Blend CPU <-> GPU parity (< 1e-4) & 0 NaN/Inf.
		const auto gpuSkirts = gpuEng.skirtOutputsSpan();
		CHECK( gpuSkirts.size() == skirtInputs.size() );
		float maxSkirtErr = 0.0f;
		uint32_t snowLipCount = 0u;
		for ( size_t i = 0u; i < skirtInputs.size(); ++i ) {
			const auto& c = cpuSkirts[i];
			const auto& g = gpuSkirts[i];
			CHECK( std::isfinite( g.blendedAlbedoR ) && std::isfinite( g.blendedAlbedoG ) &&
				   std::isfinite( g.blendedAlbedoB ) && std::isfinite( g.blendedNormalX ) &&
				   std::isfinite( g.blendedNormalY ) && std::isfinite( g.blendedNormalZ ) &&
				   std::isfinite( g.blendedRoughness ) && std::isfinite( g.blendedWetness01 ) &&
				   std::isfinite( g.snowLipThicknessM ) && std::isfinite( g.blendFactor01 ) &&
				   std::isfinite( g.noiseBreakup01 ) );
			CHECK( c.flags == g.flags );
			if ( ( g.flags & kSkirtOutFlagSnowLipActive ) != 0u ) {
				++snowLipCount;
			}
			maxSkirtErr = std::max( maxSkirtErr, std::fabs( c.blendedAlbedoR - g.blendedAlbedoR ) );
			maxSkirtErr = std::max( maxSkirtErr, std::fabs( c.blendedAlbedoG - g.blendedAlbedoG ) );
			maxSkirtErr = std::max( maxSkirtErr, std::fabs( c.blendedAlbedoB - g.blendedAlbedoB ) );
			maxSkirtErr = std::max( maxSkirtErr, std::fabs( c.blendedNormalX - g.blendedNormalX ) );
			maxSkirtErr = std::max( maxSkirtErr, std::fabs( c.blendedNormalY - g.blendedNormalY ) );
			maxSkirtErr = std::max( maxSkirtErr, std::fabs( c.blendedNormalZ - g.blendedNormalZ ) );
			maxSkirtErr = std::max( maxSkirtErr, std::fabs( c.blendedRoughness - g.blendedRoughness ) );
			maxSkirtErr = std::max( maxSkirtErr, std::fabs( c.blendedWetness01 - g.blendedWetness01 ) );
			maxSkirtErr = std::max( maxSkirtErr, std::fabs( c.snowLipThicknessM - g.snowLipThicknessM ) );
			maxSkirtErr = std::max( maxSkirtErr, std::fabs( c.blendFactor01 - g.blendFactor01 ) );
			maxSkirtErr = std::max( maxSkirtErr, std::fabs( c.noiseBreakup01 - g.noiseBreakup01 ) );
		}
		CHECK( snowLipCount > 10u );
		CHECK( maxSkirtErr < 1.0e-4f );

		std::printf( "[PASS] Suite 4: Metal 3.1 GPU (%s) VRAM=%.2f MiB (< 10 MiB) | 0 steady-state allocs | "
					 "%u dirty tiles | parity maxErr: bake=%.2e (%.3fms), decal=%.2e (%.3fms), "
					 "skirt=%.2e (%.3fms)\n",
					 gpu.name.UTF8String, double( gpuEng.vramBytesAllocated() ) / ( 1024.0 * 1024.0 ),
					 dirtyCount, maxBakeErr, msBake, maxDecalErr, msDecal, maxSkirtErr, msSkirt );
	}
}

} // namespace

int main() {
	try {
		LandscapeLayersAndTerrainMeshBlendConfig baseCfg{};
		suite0AbiConfigOverridesAndDisabled( baseCfg );
		suite1NonDestructiveStackAndDirtyTiles( baseCfg );
		suite2MeshToTerrainContactSkirtBlend( baseCfg );
		suite3SvtWorldDecalPriorityAndFade( baseCfg );
		suite4MetalGpuParityAndZeroAlloc( baseCfg );
	} catch ( const std::exception& ex ) {
		std::cerr << "[EXCEPTION] " << ex.what() << "\n";
		return 1;
	}

	if ( gFailures != 0 ) {
		std::cerr << "[FAIL] LandscapeLayersAndTerrainMeshBlendTest failed with " << gFailures
				  << " failure(s).\n";
		return 1;
	}
	std::cout << "[ALL PASS] LandscapeLayersAndTerrainMeshBlendTest (Suites 0-4) passed with 0 failures!\n";
	return 0;
}
