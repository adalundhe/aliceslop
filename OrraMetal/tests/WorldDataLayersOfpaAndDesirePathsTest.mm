// Live M5 Max Verification Suite for Decima Open-World Crafting Lane 2:
//   One-File-Per-Actor (OFPA) Conflict-Free World Collaboration +
//   Runtime Composable World Data Layers / World-State Phases +
//   Persistent Multi-Resolution Desire-Path Traversal Wear / Regrowth Field +
//   Dynamic Camp / Settlement / Ruin Evolution
//
// Files verified:
//   - OrraMetal/Engine/World/OpenWorld/WorldDataLayersOfpaAndDesirePaths.h
//   - OrraMetal/Engine/World/OpenWorld/WorldDataLayersOfpaAndDesirePaths.hpp
//   - OrraMetal/Engine/World/OpenWorld/WorldDataLayersOfpaAndDesirePaths.metal
//   - OrraMetal/Engine/Config/World/OpenWorld/world_data_layers_ofpa_and_desire_paths_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/World/OpenWorld/WorldDataLayersOfpaAndDesirePaths.hpp"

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
#include <set>
#include <string>
#include <string_view>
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

// ============================================================================
// SUITE 0: Exact ABI static_asserts, Mirrored JSON Config, Upward Overrides,
//          6 Strict Negative Controls, Zero-Cost Disabled Path & VRAM Audit
// ============================================================================
void suite0AbiConfigOverridesAndDisabled( WorldDataLayersOfpaConfig& outBaseCfg ) {
	// Exact ABI static_asserts on every shared GPU POD struct.
	static_assert( sizeof( DesirePathCellGpu ) == 32u );
	static_assert( sizeof( TraversalStampGpu ) == 32u );
	static_assert( sizeof( DesirePathUniforms ) == 96u );
	static_assert( sizeof( DesirePathPhysicsParams ) == 64u );
	static_assert( sizeof( DynamicSettlementNode ) == 64u );

	const auto root = engine::core::detail::discoverConfigRoot( {} );
	const auto engCfgPath = root / "Engine" / "Config" / "World" / "OpenWorld" /
							"world_data_layers_ofpa_and_desire_paths_config.json";

	const std::string engBytes = readTextFile( engCfgPath );
	CHECK( !engBytes.empty() );

	ConfigRegistry reg( root );
	auto rEng = WorldDataLayersOfpaConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( rEng ) );
	if ( !rEng ) {
		std::cerr << "[FAIL] Engine config load error: " << rEng.error().format() << "\n";
		return;
	}
	outBaseCfg = *rEng.value();
	CHECK( outBaseCfg.isValid() );
	CHECK( outBaseCfg.enabled );
	CHECK( outBaseCfg.ofpa.maxActorRecords == 65536u );
	CHECK( outBaseCfg.ofpa.maxDataLayers == 64u );
	CHECK( outBaseCfg.desirePath.gridDim == 128u );
	CHECK( outBaseCfg.desirePath.worldSpanM == 512.0f );
	CHECK( outBaseCfg.settlements.maxSettlements == 256u );

	// Default VRAM budget audit: strictly < 8 MiB!
	const uint64_t defaultVramBytes = outBaseCfg.estimateGpuVramBytes();
	CHECK( defaultVramBytes > 0ull );
	CHECK( defaultVramBytes < 8ull * 1024ull * 1024ull );
	CHECK( defaultVramBytes <= uint64_t( outBaseCfg.desirePath.maxVramBudgetBytes ) );

	// Upward override proof: raise caps across OFPA, Data Layers, Desire Path, and Settlements!
	{
		ConfigRegistry ovReg( root );
		ovReg.setEngineOverrideJson(
			"World/OpenWorld/WorldDataLayersOfpaAndDesirePaths",
			R"({
				"ofpa": {
					"max_actor_records": 131072,
					"max_data_layers": 128,
					"max_exclusive_groups": 32,
					"max_artists_per_merge": 128
				},
				"desire_path": {
					"grid_dim": 256,
					"world_span_m": 1024.0,
					"max_stamps_per_step": 4096,
					"rut_max_depth_m": 0.40
				},
				"settlements": {
					"max_settlements": 512
				}
			})" );
		auto ovRes = WorldDataLayersOfpaConfig::loadDefaultConfig( ovReg );
		CHECK( static_cast<bool>( ovRes ) );
		if ( ovRes ) {
			const auto& ov = *ovRes.value();
			CHECK( ov.ofpa.maxActorRecords == 131072u );
			CHECK( ov.ofpa.maxDataLayers == 128u );
			CHECK( ov.ofpa.maxExclusiveGroups == 32u );
			CHECK( ov.ofpa.maxArtistsPerMerge == 128u );
			CHECK( ov.desirePath.gridDim == 256u );
			CHECK( ov.desirePath.worldSpanM == 1024.0f );
			CHECK( ov.desirePath.maxStampsPerStep == 4096u );
			CHECK( ov.desirePath.rutMaxDepthM == 0.40f );
			CHECK( ov.settlements.maxSettlements == 512u );
			CHECK( ov.estimateGpuVramBytes() < 8ull * 1024ull * 1024ull );

			LivingWorldDesirePathAndCampEngine ovEng( ov );
			const DesirePathUniforms u = ovEng.buildUniforms( 1.0f, 0.0f );
			CHECK( u.gridDim == 256u );
			CHECK( u.worldSpanM == 1024.0f );
			CHECK( u.rutMaxDepthM == 0.40f );
		}
	}

	// 6 Strict Negative Controls (all MUST fail loudly with typed ConfigErrorCode).
	{
		// Neg 1: Unknown key rejected.
		const std::string badUnknown =
			replaceFirst( engBytes, "\"deterministic_seed\": 20260417,",
						  "\"deterministic_seed\": 20260417, \"rogue_policy_cap\": 42," );
		auto doc1 = parseConfigJson( badUnknown, "neg1_unknown.json" );
		CHECK( static_cast<bool>( doc1 ) );
		auto res1 = WorldDataLayersOfpaConfig::fromConfig( doc1.value().asObject(), "neg1_unknown.json" );
		CHECK( !res1 && res1.error().code == ConfigErrorCode::UnknownKey );

		// Neg 2: Wrong schema_version rejected.
		const std::string badVer = replaceFirst( engBytes, "\"schema_version\": 1", "\"schema_version\": 2" );
		auto doc2 = parseConfigJson( badVer, "neg2_schema.json" );
		CHECK( static_cast<bool>( doc2 ) );
		auto res2 = WorldDataLayersOfpaConfig::fromConfig( doc2.value().asObject(), "neg2_schema.json" );
		CHECK( !res2 && res2.error().code == ConfigErrorCode::SchemaVersionMismatch );

		// Neg 3: Non-power-of-two desire_path.grid_dim rejected.
		const std::string badGrid = replaceFirst( engBytes, "\"grid_dim\": 128", "\"grid_dim\": 100" );
		auto doc3 = parseConfigJson( badGrid, "neg3_grid_dim.json" );
		CHECK( static_cast<bool>( doc3 ) );
		auto res3 = WorldDataLayersOfpaConfig::fromConfig( doc3.value().asObject(), "neg3_grid_dim.json" );
		CHECK( !res3 && res3.error().code == ConfigErrorCode::RangeViolation );

		// Neg 4: Inverted desire-path wear thresholds rejected.
		const std::string badWear = replaceFirst( engBytes, "\"wear_threshold_flattened\": 0.35",
												  "\"wear_threshold_flattened\": 0.80" );
		auto doc4 = parseConfigJson( badWear, "neg4_wear_thresholds.json" );
		CHECK( static_cast<bool>( doc4 ) );
		auto res4 = WorldDataLayersOfpaConfig::fromConfig( doc4.value().asObject(), "neg4_wear_thresholds.json" );
		CHECK( !res4 && res4.error().code == ConfigErrorCode::RangeViolation );

		// Neg 5: Zero max_actor_records rejected.
		const std::string badZeroActors =
			replaceFirst( engBytes, "\"max_actor_records\": 65536", "\"max_actor_records\": 0" );
		auto doc5 = parseConfigJson( badZeroActors, "neg5_zero_actors.json" );
		CHECK( static_cast<bool>( doc5 ) );
		auto res5 =
			WorldDataLayersOfpaConfig::fromConfig( doc5.value().asObject(), "neg5_zero_actors.json" );
		CHECK( !res5 && res5.error().code == ConfigErrorCode::RangeViolation );

		// Neg 6: Inverted camp evolution stage thresholds rejected.
		const std::string badCamp = replaceFirst( engBytes, "\"outpost_prosperity_threshold\": 0.45",
												  "\"outpost_prosperity_threshold\": 0.90" );
		auto doc6 = parseConfigJson( badCamp, "neg6_camp_thresholds.json" );
		CHECK( static_cast<bool>( doc6 ) );
		auto res6 = WorldDataLayersOfpaConfig::fromConfig( doc6.value().asObject(), "neg6_camp_thresholds.json" );
		CHECK( !res6 && res6.error().code == ConfigErrorCode::RangeViolation );

		// Neg 7 (v1_codex #1): max_delta_fields_per_actor < 6 rejected (v1 delta schema writes 6 fields!).
		const std::string badFields = replaceFirst( engBytes, "\"max_delta_fields_per_actor\": 64",
													"\"max_delta_fields_per_actor\": 4" );
		auto doc7 = parseConfigJson( badFields, "neg7_min_delta_fields.json" );
		CHECK( static_cast<bool>( doc7 ) );
		auto res7 =
			WorldDataLayersOfpaConfig::fromConfig( doc7.value().asObject(), "neg7_min_delta_fields.json" );
		CHECK( !res7 && res7.error().code == ConfigErrorCode::RangeViolation );
	}

	// Zero-cost disabled path proof: 0 heap allocations, 0 VRAM, 0 active state.
	{
		WorldDataLayersOfpaConfig disCfg = outBaseCfg;
		disCfg.enabled = false;
		CHECK( disCfg.estimateGpuVramBytes() == 0ull );

		LivingWorldDesirePathAndCampEngine disEng;
		OfpaActorStoreAndDataLayerManager disOfpa;
		uint64_t disAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			disEng.init( disCfg );
			disOfpa.init( disCfg );
			const bool stamped =
				disEng.enqueueTraversalStamp( makeTraversalStamp( 0.0f, 0.0f, 1.0f, 75.0f, 2.5f ) );
			(void)disEng.applyPendingTraversalsCpu();
			(void)disEng.stepRegrowthCpu( 5.0f, 2.0f );
			const uint32_t sid = disEng.registerSettlement(
				makeSettlementNode( 1u, 0.0f, 0.0f, 0.0f, 20.0f, kCampScoutFire, 0.2f, 0.9f ) );
			disEng.stepSettlements( 3.0f );
			disAllocs = probe.allocations();
			if ( stamped || sid != kInvalidSettlementIndex ) {
				disAllocs += 1000ull;
			}
		}
		CHECK( !disEng.isEnabled() );
		CHECK( !disOfpa.isEnabled() );
		CHECK( disEng.cells().empty() );
		CHECK( disEng.settlements().empty() );
		CHECK( disAllocs == 0ull );
	}

	std::printf( "[PASS] Suite 0: ABI exact (32/32/96/64/64 B), Engine config OK, upward overrides + "
				 "7 negative controls, disabled zero-alloc, est VRAM = %.2f KiB (< 8 MiB)\n",
				 double( defaultVramBytes ) / 1024.0 );
}

// ============================================================================
// SUITE 1: OFPA Multi-Artist Conflict-Free Merge, Composable Runtime Data-Layer
//          World-State Phase Switch & Deterministic Sector Delta Serialization
// ============================================================================
void suite1OfpaConflictFreeMergeAndDataLayers( const WorldDataLayersOfpaConfig& baseCfg ) {
	constexpr uint32_t kLayerBaseWorld = 0u;
	constexpr uint32_t kLayerPreCataclysm = 1u;
	constexpr uint32_t kLayerFlooded = 2u;
	constexpr uint32_t kLayerWinterSeasonal = 3u;
	constexpr uint32_t kLayerFestivalAdditive = 4u;
	constexpr uint32_t kCataclysmPhaseGroup = 1u;

	const SectorCoord targetSector{ 2, -1, 0 };

	OfpaActorStoreAndDataLayerManager store( baseCfg );
	CHECK( store.registerDataLayer( kLayerBaseWorld, "BaseWorld", kLayerBase, 0u, true ) );
	CHECK( store.registerDataLayer( kLayerPreCataclysm, "PreCataclysm", kLayerExclusivePhase,
									kCataclysmPhaseGroup, true ) );
	CHECK( store.registerDataLayer( kLayerFlooded, "Flooded", kLayerExclusivePhase, kCataclysmPhaseGroup,
									false ) );
	CHECK( store.registerDataLayer( kLayerWinterSeasonal, "WinterOverlay", kLayerSeasonalOverlay, 0u, false ) );
	CHECK( store.registerDataLayer( kLayerFestivalAdditive, "FestivalProps", kLayerAdditive, 0u, false ) );

	// Seed BaseWorld + PreCataclysm actors in sector (2, -1, 0).
	std::vector<ActorGuid> baseGuids;
	std::vector<ActorGuid> preGuids;
	std::vector<ActorGuid> floodedGuids;
	std::set<std::string> uniqueSeedPaths;

	for ( uint32_t i = 0u; i < 6u; ++i ) {
		OfpaActorRecord rec{};
		rec.guid = ActorGuid::fromName( "sector_2_-1/base_masonry_" + std::to_string( i ) );
		rec.dataLayerId = kLayerBaseWorld;
		rec.archetypeId = 100u + i;
		rec.sector = targetSector;
		rec.posX = 520.0f + float( i ) * 8.0f;
		rec.posY = -120.0f + float( i ) * 4.0f;
		rec.posZ = 0.0f;
		rec.yawRad = float( i ) * 0.25f;
		rec.scale = 1.0f;
		rec.tag = "base_structure_" + std::to_string( i );
		rec.authorId = "world_seed";
		CHECK( store.upsertActor( rec ) );
		baseGuids.push_back( rec.guid );

		const OfpaActorRecord* saved = store.findActor( rec.guid );
		CHECK( saved != nullptr );
		if ( saved != nullptr ) {
			CHECK( saved->ofpaRelativePath.rfind( "actors/", 0u ) == 0u );
			CHECK( saved->ofpaRelativePath.size() == 7u + 2u + 1u + 2u + 1u + 32u + 10u );
			CHECK( saved->ofpaRelativePath.substr( saved->ofpaRelativePath.size() - 10u ) == ".ofpa.json" );
			uniqueSeedPaths.insert( saved->ofpaRelativePath );

			// Every per-actor OFPA JSON file must be strict valid RFC 8259 JSON!
			const std::string jsonTxt = OfpaActorStoreAndDataLayerManager::serializeOfpaActorJson( *saved );
			auto parsed = parseConfigJson( jsonTxt, saved->ofpaRelativePath );
			CHECK( static_cast<bool>( parsed ) );
		}
	}
	CHECK( uniqueSeedPaths.size() == 6u );

	for ( uint32_t i = 0u; i < 4u; ++i ) {
		OfpaActorRecord rec{};
		rec.guid = ActorGuid::fromName( "sector_2_-1/pre_cataclysm_stall_" + std::to_string( i ) );
		rec.dataLayerId = kLayerPreCataclysm;
		rec.archetypeId = 200u + i;
		rec.sector = targetSector;
		rec.posX = 560.0f + float( i ) * 6.0f;
		rec.posY = -80.0f;
		rec.posZ = 0.0f;
		rec.tag = "pre_stall_" + std::to_string( i );
		rec.authorId = "world_seed";
		CHECK( store.upsertActor( rec ) );
		preGuids.push_back( rec.guid );
	}

	// Snapshot immutable baseline before multi-artist edits for later deterministic sector diff!
	const OfpaActorStoreAndDataLayerManager baselineStore = store;

	// 1. Multi-Artist Conflict-Free Merge Proof:
	//    24 simultaneous artists add, modify, and delete disjoint actors inside the EXACT same sector!
	std::vector<ArtistChangelist> artistBatch;
	artistBatch.reserve( 24u );

	// Artist 0 edits base actor #0 and adds 1 Flooded actor.
	{
		ArtistChangelist cl{};
		cl.artistId = "artist_00_env";
		OfpaActorRecord edited = *store.findActor( baseGuids[0] );
		edited.posZ += 1.25f;
		edited.yawRad = 1.57f;
		edited.authorId = cl.artistId;
		cl.entries.push_back( OfpaChangelistEntry{ OfpaOpKind::Upsert, edited.guid, edited, 1ull } );

		OfpaActorRecord flooded0{};
		flooded0.guid = ActorGuid::fromName( "sector_2_-1/flooded_pier_0" );
		flooded0.dataLayerId = kLayerFlooded;
		flooded0.archetypeId = 300u;
		flooded0.sector = targetSector;
		flooded0.posX = 540.0f;
		flooded0.posY = -95.0f;
		flooded0.posZ = 2.0f;
		flooded0.tag = "flooded_pier_0";
		flooded0.authorId = cl.artistId;
		floodedGuids.push_back( flooded0.guid );
		cl.entries.push_back( OfpaChangelistEntry{ OfpaOpKind::Upsert, flooded0.guid, flooded0, 0ull } );
		artistBatch.push_back( std::move( cl ) );
	}

	// Artist 1 edits disjoint base actor #1, deletes pre-cataclysm actor #3, and adds 1 Flooded actor.
	{
		ArtistChangelist cl{};
		cl.artistId = "artist_01_lighting";
		OfpaActorRecord edited = *store.findActor( baseGuids[1] );
		edited.scale = 1.15f;
		edited.authorId = cl.artistId;
		cl.entries.push_back( OfpaChangelistEntry{ OfpaOpKind::Upsert, edited.guid, edited, 1ull } );

		cl.entries.push_back( OfpaChangelistEntry{ OfpaOpKind::Delete, preGuids[3], OfpaActorRecord{}, 1ull } );

		OfpaActorRecord flooded1{};
		flooded1.guid = ActorGuid::fromName( "sector_2_-1/flooded_buoy_1" );
		flooded1.dataLayerId = kLayerFlooded;
		flooded1.archetypeId = 301u;
		flooded1.sector = targetSector;
		flooded1.posX = 552.0f;
		flooded1.posY = -92.0f;
		flooded1.posZ = 2.5f;
		flooded1.tag = "flooded_buoy_1";
		flooded1.authorId = cl.artistId;
		floodedGuids.push_back( flooded1.guid );
		cl.entries.push_back( OfpaChangelistEntry{ OfpaOpKind::Upsert, flooded1.guid, flooded1, 0ull } );
		artistBatch.push_back( std::move( cl ) );
	}

	// Artists 2..23 (22 more simultaneous artists) each add a disjoint actor inside the EXACT same sector!
	for ( uint32_t a = 2u; a < 24u; ++a ) {
		ArtistChangelist cl{};
		cl.artistId = "artist_" + std::to_string( a );
		OfpaActorRecord rec{};
		rec.guid = ActorGuid::fromName( "sector_2_-1/parallel_prop_" + std::to_string( a ) );
		rec.dataLayerId = ( a < 5u ) ? kLayerFlooded : kLayerBaseWorld;
		rec.archetypeId = 400u + a;
		rec.sector = targetSector;
		rec.posX = 515.0f + float( a ) * 3.0f;
		rec.posY = -110.0f + float( a ) * 2.0f;
		rec.posZ = 0.0f;
		rec.tag = "parallel_prop_" + std::to_string( a );
		rec.authorId = cl.artistId;
		if ( rec.dataLayerId == kLayerFlooded ) {
			floodedGuids.push_back( rec.guid );
		} else {
			baseGuids.push_back( rec.guid );
		}
		cl.entries.push_back( OfpaChangelistEntry{ OfpaOpKind::Upsert, rec.guid, rec, 0ull } );
		artistBatch.push_back( std::move( cl ) );
	}

	const OfpaMergeReport mergeRep = store.mergeArtistChangelists( artistBatch );
	CHECK( mergeRep.clean );
	CHECK( mergeRep.conflicts.empty() );
	CHECK( mergeRep.actorsAdded == 24u );    // 2 flooded from A0/A1 + 22 from A2..A23
	CHECK( mergeRep.actorsModified == 2u );  // baseGuids[0] + baseGuids[1]
	CHECK( mergeRep.actorsDeleted == 1u );   // preGuids[3]
	CHECK( mergeRep.uniqueFilesTouched == 27u );

	// Verify both primary artists' edits landed cleanly without conflict.
	CHECK( store.findActor( baseGuids[0] )->posZ == 1.25f );
	CHECK( store.findActor( baseGuids[1] )->scale == 1.15f );
	CHECK( !store.findActor( preGuids[3] )->isAlive() );

	// Negative Control: Concurrent modification of the EXACT SAME actor MUST report a clean conflict and abort!
	{
		std::vector<ArtistChangelist> colliding( 2u );
		colliding[0].artistId = "artist_alpha";
		colliding[1].artistId = "artist_beta";
		OfpaActorRecord recA = *store.findActor( baseGuids[2] );
		recA.posZ = 9.0f;
		OfpaActorRecord recB = *store.findActor( baseGuids[2] );
		recB.posZ = 15.0f;
		colliding[0].entries.push_back( OfpaChangelistEntry{ OfpaOpKind::Upsert, recA.guid, recA, recA.revision } );
		colliding[1].entries.push_back( OfpaChangelistEntry{ OfpaOpKind::Upsert, recB.guid, recB, recB.revision } );

		const OfpaMergeReport badMerge = store.mergeArtistChangelists( colliding );
		CHECK( !badMerge.clean );
		CHECK( badMerge.conflicts.size() == 1u );
		CHECK( badMerge.conflicts[0].guid == baseGuids[2] );
		CHECK( badMerge.conflicts[0].ofpaPath == store.computeOfpaRelativePath( baseGuids[2] ) );
		// Atomic abort: original actor untouched!
		CHECK( store.findActor( baseGuids[2] )->posZ == 0.0f );
	}

	// Regression: Mixed valid + invalid (NaN / non-positive scale) changelist MUST abort atomically!
	{
		std::vector<ArtistChangelist> mixed( 2u );
		mixed[0].artistId = "artist_valid";
		mixed[1].artistId = "artist_bad_transform";

		OfpaActorRecord validRec{};
		validRec.guid = ActorGuid::fromName( "sector_2_-1/atomic_should_not_commit" );
		validRec.dataLayerId = kLayerBaseWorld;
		validRec.archetypeId = 777u;
		validRec.sector = targetSector;
		validRec.posX = 512.0f;
		validRec.posY = -100.0f;
		validRec.posZ = 1.0f;
		validRec.scale = 1.0f;
		mixed[0].entries.push_back( OfpaChangelistEntry{ OfpaOpKind::Upsert, validRec.guid, validRec, 0ull } );

		OfpaActorRecord badRec = validRec;
		badRec.guid = ActorGuid::fromName( "sector_2_-1/atomic_nan_scale" );
		badRec.posX = std::numeric_limits<float>::quiet_NaN();
		badRec.scale = 0.0f;
		mixed[1].entries.push_back( OfpaChangelistEntry{ OfpaOpKind::Upsert, badRec.guid, badRec, 0ull } );

		const size_t actorCountBefore = store.actorCount();
		const OfpaMergeReport mixedRep = store.mergeArtistChangelists( mixed );
		CHECK( !mixedRep.clean );
		CHECK( !mixedRep.conflicts.empty() );
		CHECK( mixedRep.actorsAdded == 0u );
		CHECK( store.actorCount() == actorCountBefore );
		CHECK( store.findActor( validRec.guid ) == nullptr );
		CHECK( store.findActor( badRec.guid ) == nullptr );
	}

	// 2. Composable Runtime Data Layers & Exclusive World-State Phase Switch (`PreCataclysm -> Flooded`):
	//    Before switch: BaseWorld (25 actors) + PreCataclysm (3 surviving actors) visible; Flooded (5) hidden.
	const auto visBefore = store.queryVisibleActorsInSector( targetSector );
	CHECK( visBefore.size() == baseGuids.size() + 3u );
	CHECK( store.isDataLayerActive( kLayerBaseWorld ) );
	CHECK( store.isDataLayerActive( kLayerPreCataclysm ) );
	CHECK( !store.isDataLayerActive( kLayerFlooded ) );

	const LayerTransitionDelta phaseDelta = store.switchExclusivePhase( kLayerFlooded );
	CHECK( phaseDelta.previousPhaseLayerId == kLayerPreCataclysm );
	CHECK( phaseDelta.activePhaseLayerId == kLayerFlooded );
	CHECK( phaseDelta.streamedOutActors.size() == 3u );
	CHECK( phaseDelta.streamedInActors.size() == floodedGuids.size() );
	CHECK( phaseDelta.preservedBaseActors == baseGuids.size() ); // Zero BaseWorld duplication!
	CHECK( store.isDataLayerActive( kLayerBaseWorld ) );
	CHECK( !store.isDataLayerActive( kLayerPreCataclysm ) );
	CHECK( store.isDataLayerActive( kLayerFlooded ) );

	const auto visAfter = store.queryVisibleActorsInSector( targetSector );
	CHECK( visAfter.size() == baseGuids.size() + floodedGuids.size() );
	for ( const OfpaActorRecord* rec : visAfter ) {
		CHECK( rec->dataLayerId != kLayerPreCataclysm );
	}

	// Additive seasonal overlay toggles independently without affecting BaseWorld or Flooded!
	OfpaActorRecord snowDrift{};
	snowDrift.guid = ActorGuid::fromName( "sector_2_-1/winter_snow_drift_0" );
	snowDrift.dataLayerId = kLayerWinterSeasonal;
	snowDrift.archetypeId = 900u;
	snowDrift.sector = targetSector;
	snowDrift.posX = 530.0f;
	snowDrift.posY = -100.0f;
	snowDrift.tag = "winter_snow_drift";
	CHECK( store.upsertActor( snowDrift ) );
	CHECK( store.queryVisibleActorsInSector( targetSector ).size() == visAfter.size() );
	CHECK( store.setDataLayerActive( kLayerWinterSeasonal, true ) );
	CHECK( store.queryVisibleActorsInSector( targetSector ).size() == visAfter.size() + 1u );

	// 3. Deterministic Sector Diff & Compact Binary Delta Serialization (ready for StreamingWorldDeltaStore):
	const SectorDiffSnapshot diffA = store.diffSectorAgainstBaseline( targetSector, baselineStore );
	const SectorDiffSnapshot diffB = store.diffSectorAgainstBaseline( targetSector, baselineStore );
	CHECK( diffA == diffB );
	CHECK( diffA.deltas.size() == 28u ); // 24 added + 1 snowDrift added + 2 modified + 1 deleted = 28

	const std::vector<uint8_t> encodedA = store.serializeSectorDiff( diffA );
	const std::vector<uint8_t> encodedB = store.serializeSectorDiff( diffB );
	CHECK( !encodedA.empty() );
	CHECK( encodedA == encodedB ); // 100% deterministic wire bytes!

	SectorDiffSnapshot decoded{};
	CHECK( store.deserializeSectorDiff( encodedA, decoded ) );
	CHECK( decoded == diffA );

	// Corrupt-byte checksum negative control MUST fail cleanly.
	std::vector<uint8_t> corrupted = encodedA;
	corrupted[corrupted.size() / 2u] ^= 0x5Au;
	SectorDiffSnapshot badDecoded{};
	CHECK( !store.deserializeSectorDiff( corrupted, badDecoded ) );

	// Regression: Malformed huge recordCount in tiny packet (with valid CRC32) & invalid flags bits MUST fail cleanly!
	{
		std::vector<uint8_t> bogus( 24u, 0u );
		ofpa_codec::storeLe32( bogus.data() + 0u, ofpa_codec::kSectorDiffMagic );
		ofpa_codec::storeLe16( bogus.data() + 4u, ofpa_codec::kSectorDiffVersion );
		ofpa_codec::appendVarUint( bogus, 60000ull ); // impossible for 27-byte body!
		const uint32_t crc = ofpa_codec::computeCrc32( bogus );
		const size_t off = bogus.size();
		bogus.resize( off + 4u );
		ofpa_codec::storeLe32( bogus.data() + off, crc );
		SectorDiffSnapshot outBad{};
		CHECK( !store.deserializeSectorDiff( bogus, outBad ) );
	}
	{
		std::vector<uint8_t> badFlagsPkt = encodedA;
		// Header is 24 bytes, recordCount varint for 28 is 1 byte (offset 24), first GUID is 16 bytes (25..40), flags at 41.
		badFlagsPkt[41u] = 0x80u; // undefined upper flag bit
		const size_t payLen = badFlagsPkt.size() - 4u;
		const uint32_t newCrc = ofpa_codec::computeCrc32( std::span<const uint8_t>( badFlagsPkt.data(), payLen ) );
		ofpa_codec::storeLe32( badFlagsPkt.data() + payLen, newCrc );
		SectorDiffSnapshot outBad{};
		CHECK( !store.deserializeSectorDiff( badFlagsPkt, outBad ) );
	}

	// Regression: Cross-sector actor move MUST emit RemovedFromBaseline in old sector & SpawnedDynamic in new sector!
	{
		OfpaActorStoreAndDataLayerManager moveStore = baselineStore;
		const SectorCoord destSector{ 3, -1, 0 };
		OfpaActorRecord moved = *moveStore.findActor( baseGuids[3] );
		moved.sector = destSector;
		moved.posX += baseCfg.ofpa.sectorSizeM;
		CHECK( moveStore.upsertActor( moved ) );

		const SectorDiffSnapshot oldDiff = moveStore.diffSectorAgainstBaseline( targetSector, baselineStore );
		const SectorDiffSnapshot newDiff = moveStore.diffSectorAgainstBaseline( destSector, baselineStore );
		CHECK( oldDiff.deltas.size() == 1u );
		CHECK( oldDiff.deltas[0].guid == baseGuids[3] );
		CHECK( oldDiff.deltas[0].flags == kSectorDeltaRemovedFromBaseline );
		CHECK( newDiff.deltas.size() == 1u );
		CHECK( newDiff.deltas[0].guid == baseGuids[3] );
		CHECK( newDiff.deltas[0].flags == kSectorDeltaSpawnedDynamic );
	}

	std::printf( "[PASS] Suite 1: 24-artist OFPA merge (0 conflicts, %u unique .ofpa.json files) | "
				 "PreCataclysm->Flooded swap (-%zu/+%zu, %u BaseWorld preserved) | "
				 "sector diff %zu deltas -> %zu B CRC32-verified\n",
				 mergeRep.uniqueFilesTouched, phaseDelta.streamedOutActors.size(),
				 phaseDelta.streamedInActors.size(), phaseDelta.preservedBaseActors, diffA.deltas.size(),
				 encodedA.size() );
}

// ============================================================================
// SUITE 2: Death-Stranding / RDR2 Desire-Path Wear Progression, Wet Mud Rut
//          Amplification, Vehicle/Cart Carving & Organic Regrowth
// ============================================================================
void suite2DesirePathProgressionAndRegrowth( const WorldDataLayersOfpaConfig& baseCfg ) {
	LivingWorldDesirePathAndCampEngine eng( baseCfg );
	CHECK( eng.isEnabled() );

	// 1. Pristine start state check at cell (64, 64) -> world center (2.0, 2.0).
	const DesirePathCellGpu pristine = eng.sampleAtWorldXY( 2.0f, 2.0f );
	CHECK( pristine.traversalWear01 == 0.0f );
	CHECK( pristine.rutDepthM == 0.0f );
	CHECK( pristine.vegetationRecovery01 == 1.0f );
	CHECK( pristine.footstepSurfaceTag == kSurfGrass );
	CHECK( std::fabs( pristine.tractionMultiplier - baseCfg.desirePath.grassTraction ) < 1.0e-5f );

	// 2. Dry footpath progression: Grass -> Flattened Grass -> Bare Packed Dirt -> Compacted Worn Path!
	for ( int i = 0; i < 7; ++i ) {
		CHECK( eng.enqueueTraversalStamp(
			makeTraversalStamp( 2.0f, 2.0f, 2.5f, 75.0f, 2.5f, 0.0f, kStampFoot, kStampFlagActive ) ) );
	}
	(void)eng.applyPendingTraversalsCpu();
	const DesirePathCellGpu after7 = eng.sampleAtWorldXY( 2.0f, 2.0f );
	CHECK( after7.traversalWear01 >= baseCfg.desirePath.wearThresholdFlattened );
	CHECK( after7.traversalWear01 < baseCfg.desirePath.wearThresholdPackedDirt );
	CHECK( after7.footstepSurfaceTag == kSurfGrass );
	CHECK( after7.vegetationRecovery01 < 0.70f );
	CHECK( after7.cumulativeSteps == 7u );

	for ( int i = 0; i < 8; ++i ) { // 15 total steps
		CHECK( eng.enqueueTraversalStamp(
			makeTraversalStamp( 2.0f, 2.0f, 2.5f, 75.0f, 2.5f, 0.0f, kStampFoot, kStampFlagActive ) ) );
	}
	(void)eng.applyPendingTraversalsCpu();
	const DesirePathCellGpu after15 = eng.sampleAtWorldXY( 2.0f, 2.0f );
	CHECK( after15.traversalWear01 >= baseCfg.desirePath.wearThresholdPackedDirt );
	CHECK( after15.traversalWear01 < baseCfg.desirePath.wearThresholdWornPath );
	CHECK( after15.footstepSurfaceTag == kSurfPackedDirt );
	CHECK( after15.tractionMultiplier > pristine.tractionMultiplier );
	CHECK( after15.rutDepthM > 0.02f );

	for ( int i = 0; i < 10; ++i ) { // 25 total steps
		CHECK( eng.enqueueTraversalStamp(
			makeTraversalStamp( 2.0f, 2.0f, 2.5f, 75.0f, 2.5f, 0.0f, kStampFoot, kStampFlagActive ) ) );
	}
	(void)eng.applyPendingTraversalsCpu();
	const DesirePathCellGpu after25 = eng.sampleAtWorldXY( 2.0f, 2.0f );
	CHECK( after25.traversalWear01 >= baseCfg.desirePath.wearThresholdWornPath );
	CHECK( after25.footstepSurfaceTag == kSurfWornPath );
	CHECK( after25.tractionMultiplier > after15.tractionMultiplier );
	CHECK( after25.rutDepthM > after15.rutDepthM );
	CHECK( after25.rutDepthM <= baseCfg.desirePath.rutMaxDepthM );

	// 3. Wet mud carves significantly deeper ruts than dry ground and degrades traction!
	uint32_t wetGx = 0u, wetGy = 0u;
	CHECK( eng.worldXYToCellCoord( 66.0f, 2.0f, wetGx, wetGy ) );
	eng.setCellMoisture( wetGx, wetGy, 0.80f );

	for ( int i = 0; i < 10; ++i ) {
		CHECK( eng.enqueueTraversalStamp(
			makeTraversalStamp( 34.0f, 2.0f, 2.5f, 75.0f, 2.5f, 0.0f, kStampFoot, kStampFlagActive ) ) );
		CHECK( eng.enqueueTraversalStamp(
			makeTraversalStamp( 66.0f, 2.0f, 2.5f, 75.0f, 2.5f, 0.85f, kStampFoot, kStampFlagActive ) ) );
	}
	(void)eng.applyPendingTraversalsCpu();
	const DesirePathCellGpu dry10 = eng.sampleAtWorldXY( 34.0f, 2.0f );
	const DesirePathCellGpu wet10 = eng.sampleAtWorldXY( 66.0f, 2.0f );
	CHECK( wet10.footstepSurfaceTag == kSurfMud );
	CHECK( wet10.rutDepthM > dry10.rutDepthM * 2.5f );
	CHECK( wet10.tractionMultiplier < pristine.tractionMultiplier );
	CHECK( wet10.tractionMultiplier < dry10.tractionMultiplier );

	// 4. Heavy cart carves deeper wear and ruts than an identical number of footsteps.
	for ( int i = 0; i < 5; ++i ) {
		CHECK( eng.enqueueTraversalStamp(
			makeTraversalStamp( -10.0f, 2.0f, 2.5f, 75.0f, 2.5f, 0.0f, kStampFoot, kStampFlagActive ) ) );
		CHECK( eng.enqueueTraversalStamp(
			makeTraversalStamp( -10.0f, 34.0f, 2.5f, 260.0f, 2.5f, 0.0f, kStampCart, kStampFlagHeavyLoad | kStampFlagActive ) ) );
	}
	(void)eng.applyPendingTraversalsCpu();
	const DesirePathCellGpu foot5 = eng.sampleAtWorldXY( -10.0f, 2.0f );
	const DesirePathCellGpu cart5 = eng.sampleAtWorldXY( -10.0f, 34.0f );
	CHECK( cart5.traversalWear01 > foot5.traversalWear01 * 2.0f );
	CHECK( cart5.rutDepthM > foot5.rutDepthM * 4.0f );

	// 5. Organic multi-day regrowth: light trail regrows smoothly to grass while deep compacted trail persists!
	for ( int i = 0; i < 5; ++i ) {
		CHECK( eng.enqueueTraversalStamp(
			makeTraversalStamp( -42.0f, 2.0f, 2.5f, 75.0f, 2.5f, 0.0f, kStampFoot, kStampFlagActive ) ) );
	}
	for ( int i = 0; i < 25; ++i ) {
		CHECK( eng.enqueueTraversalStamp(
			makeTraversalStamp( -74.0f, 2.0f, 2.5f, 75.0f, 2.5f, 0.0f, kStampFoot, kStampFlagActive ) ) );
	}
	(void)eng.applyPendingTraversalsCpu();
	const DesirePathCellGpu lightBefore = eng.sampleAtWorldXY( -42.0f, 2.0f );
	const DesirePathCellGpu heavyBefore = eng.sampleAtWorldXY( -74.0f, 2.0f );
	CHECK( lightBefore.traversalWear01 > 0.20f && lightBefore.traversalWear01 < 0.40f );
	CHECK( heavyBefore.traversalWear01 >= 0.95f );

	for ( int day = 0; day < 10; ++day ) {
		(void)eng.stepRegrowthCpu( 1.0f, 1.5f );
	}
	const DesirePathCellGpu lightAfter = eng.sampleAtWorldXY( -42.0f, 2.0f );
	const DesirePathCellGpu heavyAfter = eng.sampleAtWorldXY( -74.0f, 2.0f );

	CHECK( lightAfter.traversalWear01 < 0.02f );
	CHECK( lightAfter.vegetationRecovery01 > 0.95f );
	CHECK( lightAfter.footstepSurfaceTag == kSurfGrass );
	CHECK( heavyAfter.traversalWear01 < heavyBefore.traversalWear01 );
	CHECK( heavyAfter.traversalWear01 > 0.60f ); // Deep compacted trail persists far longer!
	CHECK( heavyAfter.traversalWear01 > lightAfter.traversalWear01 + 0.55f );

	// 6. Regression (v1_codex #2): Sub-cell 0.2 m footsteps landing at off-center / corner coordinates
	//    on the 4.0 m grid MUST reliably register wear & step count instead of missing cell centers!
	{
		LivingWorldDesirePathAndCampEngine footEng( baseCfg );
		// Cell (64, 64) covers [0, 4) x [0, 4) with center (2, 2); corner (0.05, 0.05) is worst-case distance 2.76 m!
		CHECK( footEng.enqueueTraversalStamp(
			makeTraversalStamp( 0.05f, 0.05f, 0.20f, 75.0f, 2.0f, 0.0f, kStampFoot, kStampFlagActive ) ) );
		// Also test edge midpoint (80.0, 82.0) and arbitrary interior point (121.3, -118.7).
		CHECK( footEng.enqueueTraversalStamp(
			makeTraversalStamp( 80.0f, 82.0f, 0.20f, 75.0f, 2.0f, 0.0f, kStampFoot, kStampFlagActive ) ) );
		CHECK( footEng.enqueueTraversalStamp(
			makeTraversalStamp( 121.3f, -118.7f, 0.20f, 75.0f, 2.0f, 0.0f, kStampFoot, kStampFlagActive ) ) );
		// Unused kTraversalStampFlagNone symbol check (disambiguated from LandscapeLayers).
		CHECK( kTraversalStampFlagNone == 0u );
		(void)footEng.applyPendingTraversalsCpu();

		const DesirePathCellGpu cCorner = footEng.sampleAtWorldXY( 0.05f, 0.05f );
		const DesirePathCellGpu cEdge = footEng.sampleAtWorldXY( 80.0f, 82.0f );
		const DesirePathCellGpu cInterior = footEng.sampleAtWorldXY( 121.3f, -118.7f );
		CHECK( cCorner.traversalWear01 > 0.005f );
		CHECK( cCorner.cumulativeSteps == 1u );
		CHECK( cEdge.traversalWear01 > 0.01f );
		CHECK( cEdge.cumulativeSteps == 1u );
		CHECK( cInterior.traversalWear01 > 0.01f );
		CHECK( cInterior.cumulativeSteps == 1u );
	}

	std::printf( "[PASS] Suite 2: Dry progression Grass(%.2f)->Dirt(%.2f,t=%.2f)->Path(%.2f,t=%.2f) | "
				 "Wet mud rut=%.3fm vs dry=%.3fm (t=%.2f) | 10d regrowth: light=%.3f->%.3f, compacted=%.3f->%.3f\n",
				 pristine.tractionMultiplier, after15.traversalWear01, after15.tractionMultiplier,
				 after25.traversalWear01, after25.tractionMultiplier, wet10.rutDepthM, dry10.rutDepthM,
				 wet10.tractionMultiplier, lightBefore.traversalWear01, lightAfter.traversalWear01,
				 heavyBefore.traversalWear01, heavyAfter.traversalWear01 );
}

// ============================================================================
// SUITE 3: Dynamic Settlement Evolution & Ruin Reclamation State Machine
// ============================================================================
void suite3DynamicSettlementEvolutionAndReclamation( const WorldDataLayersOfpaConfig& baseCfg ) {
	LivingWorldDesirePathAndCampEngine eng( baseCfg );

	// Stamp active caravan traffic leading into Camp A at (10, 10).
	for ( int i = 0; i < 20; ++i ) {
		CHECK( eng.enqueueTraversalStamp(
			makeTraversalStamp( 10.0f, 10.0f, 6.0f, 180.0f, 3.0f, 0.0f, kStampCart, kStampFlagActive ) ) );
	}
	(void)eng.applyPendingTraversalsCpu();

	// Register Camp A (supplied ScoutFire) and Camp B (supplied Outpost to be cut off immediately).
	const uint32_t campA = eng.registerSettlement(
		makeSettlementNode( 101u, 10.0f, 10.0f, 0.0f, 24.0f, kCampScoutFire, 0.20f, 0.92f, 1u ) );
	const uint32_t campB = eng.registerSettlement(
		makeSettlementNode( 102u, -80.0f, -80.0f, 0.0f, 24.0f, kCampOutpost, 0.65f, 0.0f, 2u ) );
	CHECK( campA != kInvalidSettlementIndex );
	CHECK( campB != kInvalidSettlementIndex );

	bool sawScoutFire = ( eng.settlements()[campA].stage == kCampScoutFire );
	bool sawOutpost = false;
	bool sawFortified = false;
	float prevProsperityA = eng.settlements()[campA].prosperity01;

	for ( int day = 0; day < 8; ++day ) {
		eng.stepSettlements( 1.0f );
		const auto& a = eng.settlements()[campA];
		CHECK( a.prosperity01 >= prevProsperityA - 1.0e-5f );
		prevProsperityA = a.prosperity01;
		if ( a.stage == kCampOutpost ) {
			sawOutpost = true;
			CHECK( a.activePropBudget == baseCfg.settlements.propBudgetOutpost );
		}
		if ( a.stage == kCampFortifiedSettlement ) {
			sawFortified = true;
			CHECK( a.activePropBudget == baseCfg.settlements.propBudgetFortified );
		}
	}
	CHECK( sawScoutFire );
	CHECK( sawOutpost );
	CHECK( sawFortified );
	CHECK( eng.settlements()[campA].stage == kCampFortifiedSettlement );
	CHECK( eng.settlements()[campA].trafficScore01 > 0.10f );
	CHECK( eng.settlements()[campA].decayWeathering01 == 0.0f );

	// Camp B (cut off from day 0) MUST decay into OvergrownDecay with high decayWeathering01!
	{
		const auto& b = eng.settlements()[campB];
		CHECK( b.stage == kCampOvergrownDecay );
		CHECK( ( b.flags & kSettlementFlagAbandoned ) != 0u );
		CHECK( ( b.flags & kSettlementFlagReclaimed ) != 0u );
		CHECK( b.decayWeathering01 >= baseCfg.settlements.overgrownDecayWeatheringThreshold );
		CHECK( b.activePropBudget == baseCfg.settlements.propBudgetOvergrown );
	}

	// Cut off Camp A and verify fortified settlement decays into OvergrownDecay over 12 days!
	CHECK( eng.setSettlementSupply( campA, 0.0f, false ) );
	for ( int day = 0; day < 12; ++day ) {
		eng.stepSettlements( 1.0f );
	}
	const auto& aDecayed = eng.settlements()[campA];
	CHECK( aDecayed.stage == kCampOvergrownDecay );
	CHECK( aDecayed.decayWeathering01 >= baseCfg.settlements.overgrownDecayWeatheringThreshold );
	CHECK( aDecayed.prosperity01 < baseCfg.settlements.scoutFireProsperityThreshold );
	CHECK( ( aDecayed.flags & kSettlementFlagReclaimed ) != 0u );

	// Restore supply to Camp A and verify weathering repairs & prosperity rebounds!
	const float decayedWeathering = aDecayed.decayWeathering01;
	CHECK( eng.setSettlementSupply( campA, 0.85f, false ) );
	for ( int day = 0; day < 6; ++day ) {
		eng.stepSettlements( 1.0f );
	}
	const auto& aRebuilt = eng.settlements()[campA];
	CHECK( aRebuilt.decayWeathering01 < decayedWeathering );
	CHECK( aRebuilt.prosperity01 >= baseCfg.settlements.outpostProsperityThreshold );
	CHECK( aRebuilt.stage == kCampOutpost || aRebuilt.stage == kCampFortifiedSettlement );

	std::printf( "[PASS] Suite 3: Camp A evolved ScoutFire->Outpost->Fortified (traffic=%.2f), "
				 "abandoned->OvergrownDecay (weathering=%.2f), rebuilt->stage=%u (prosperity=%.2f) | "
				 "Camp B reclaimed (weathering=%.2f)\n",
				 eng.settlements()[campA].trafficScore01, decayedWeathering, aRebuilt.stage,
				 aRebuilt.prosperity01, eng.settlements()[campB].decayWeathering01 );
}

// ============================================================================
// SUITE 4: Live Metal 3.1 GPU Compute + CPU <-> GPU Parity (< 1e-4) +
//          0 Steady-State Allocations + VRAM < 8 MiB Audit + 0 NaN/Inf
// ============================================================================
void suite4MetalGpuParityAndZeroAlloc( const WorldDataLayersOfpaConfig& baseCfg ) {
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
			root / "Engine" / "World" / "OpenWorld" / "WorldDataLayersOfpaAndDesirePaths.h";
		const auto metalPath =
			root / "Engine" / "World" / "OpenWorld" / "WorldDataLayersOfpaAndDesirePaths.metal";
		const std::string mergedSrc = loadMergedMetalSource(
			headerPath, metalPath, "#include \"WorldDataLayersOfpaAndDesirePaths.h\"" );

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
			WorldDataLayersOfpaConfig disCfg = baseCfg;
			disCfg.enabled = false;
			DesirePathGpuEngine disGpu;
			disGpu.init( gpu, queue, lib, disCfg );
			CHECK( !disGpu.isEnabled() );
			CHECK( disGpu.vramBytesAllocated() == 0ull );
		}

		// Enabled GPU engine VRAM audit (< 8 MiB).
		DesirePathGpuEngine gpuEng;
		gpuEng.init( gpu, queue, lib, baseCfg );
		CHECK( gpuEng.isEnabled() );
		CHECK( gpuEng.vramBytesAllocated() > 0ull );
		CHECK( gpuEng.vramBytesAllocated() < 8ull * 1024ull * 1024ull );
		CHECK( gpuEng.vramBytesAllocated() <= uint64_t( baseCfg.desirePath.maxVramBudgetBytes ) );

		// 1. Strict Zero Steady-State Heap Allocation Proof on Host CPU!
		LivingWorldDesirePathAndCampEngine steadyHost( baseCfg );
		(void)steadyHost.registerSettlement(
			makeSettlementNode( 1u, 12.0f, -12.0f, 0.0f, 24.0f, kCampScoutFire, 0.25f, 0.85f ) );
		uint64_t steadyAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			for ( uint32_t i = 0u; i < 16u; ++i ) {
				const float x = -40.0f + float( i ) * 5.0f;
				const float y = -20.0f + float( i % 4u ) * 6.0f;
				const TraversalStampKind kind = static_cast<TraversalStampKind>( i % 4u );
				(void)steadyHost.enqueueTraversalStamp(
					makeTraversalStamp( x, y, 3.0f, 75.0f + float( i ) * 12.0f, 2.0f + float( i % 3u ),
										( i % 2u == 0u ) ? 0.0f : 0.75f, kind, kStampFlagActive ) );
			}
			(void)steadyHost.applyPendingTraversalsCpu();
			(void)steadyHost.stepRegrowthCpu( 1.0f, 2.5f );
			steadyHost.stepSettlements( 1.0f );
			const DesirePathCellGpu sample = steadyHost.sampleAtWorldXY( 10.0f, -10.0f );
			steadyAllocs = probe.allocations();
			if ( !std::isfinite( sample.tractionMultiplier ) ) {
				steadyAllocs += 1000ull;
			}
		}
		CHECK( steadyAllocs == 0ull );

		// 2. Exact CPU <-> Live Metal 3.1 GPU Parity Across Both Compute Kernels!
		LivingWorldDesirePathAndCampEngine cpuHost( baseCfg );
		// Pre-wet a wet corridor on both CPU & GPU initial grid.
		for ( uint32_t gy = 56u; gy < 72u; ++gy ) {
			for ( uint32_t gx = 72u; gx < 88u; ++gx ) {
				cpuHost.setCellMoisture( gx, gy, 0.72f );
			}
		}
		gpuEng.uploadCellsFromHost( cpuHost );

		// Build diverse 48-stamp traversal batch covering all 4 stamp kinds, dry + wet, sprinting + heavy load.
		std::vector<TraversalStampGpu> batch;
		batch.reserve( 48u );
		for ( uint32_t i = 0u; i < 48u; ++i ) {
			const float ang = float( i ) * 0.31f;
			const float rad = 8.0f + float( i ) * 2.2f;
			const float wx = rad * std::cos( ang );
			const float wy = rad * std::sin( ang );
			const TraversalStampKind kind = static_cast<TraversalStampKind>( i % 4u );
			uint32_t flags = kStampFlagActive;
			if ( ( i % 3u ) == 0u ) {
				flags |= kStampFlagSprinting;
			}
			if ( ( i % 5u ) == 0u ) {
				flags |= kStampFlagHeavyLoad;
			}
			const TraversalStampGpu st =
				makeTraversalStamp( wx, wy, 3.5f + float( i % 3u ) * 1.5f, 65.0f + float( i % 7u ) * 35.0f,
									1.8f + float( i % 4u ) * 1.2f, ( i % 4u == 1u ) ? 0.85f : 0.05f, kind,
									flags );
			batch.push_back( st );
			CHECK( cpuHost.enqueueTraversalStamp( st ) );
		}

		const DesirePathPhysicsParams physParams = cpuHost.buildPhysicsParams();
		const DesirePathUniforms uPass0 = cpuHost.applyPendingTraversalsCpu( true );
		const double msApply = gpuEng.dispatchApplyTraversals( uPass0, physParams, batch );

		// Verify Pass 0 parity (desirePathApplyTraversals).
		auto compareCpuGpu = [&]( float& outMaxErr, uint32_t& outTouchedCells, uint32_t& outTagMismatches,
								  uint32_t& outStepMismatches, uint32_t& outNonFinite ) {
			outMaxErr = 0.0f;
			outTouchedCells = 0u;
			outTagMismatches = 0u;
			outStepMismatches = 0u;
			outNonFinite = 0u;
			const auto cpuCells = cpuHost.cells();
			const auto gpuCells = gpuEng.cellsSpan();
			CHECK( cpuCells.size() == gpuCells.size() );
			for ( size_t i = 0u; i < cpuCells.size(); ++i ) {
				const auto& c = cpuCells[i];
				const auto& g = gpuCells[i];
				if ( !std::isfinite( g.traversalWear01 ) || !std::isfinite( g.rutDepthM ) ||
					 !std::isfinite( g.mudMoisture01 ) || !std::isfinite( g.vegetationRecovery01 ) ||
					 !std::isfinite( g.tractionMultiplier ) || !std::isfinite( g.lastTouchedDay ) ) {
					++outNonFinite;
				}
				if ( g.cumulativeSteps > 0u ) {
					++outTouchedCells;
				}
				if ( c.cumulativeSteps != g.cumulativeSteps ) {
					++outStepMismatches;
				}
				if ( c.footstepSurfaceTag != g.footstepSurfaceTag ) {
					++outTagMismatches;
				}
				outMaxErr = std::max( outMaxErr, std::fabs( c.traversalWear01 - g.traversalWear01 ) );
				outMaxErr = std::max( outMaxErr, std::fabs( c.rutDepthM - g.rutDepthM ) );
				outMaxErr = std::max( outMaxErr, std::fabs( c.mudMoisture01 - g.mudMoisture01 ) );
				outMaxErr = std::max( outMaxErr, std::fabs( c.vegetationRecovery01 - g.vegetationRecovery01 ) );
				outMaxErr = std::max( outMaxErr, std::fabs( c.tractionMultiplier - g.tractionMultiplier ) );
				outMaxErr = std::max( outMaxErr, std::fabs( c.lastTouchedDay - g.lastTouchedDay ) );
			}
		};

		float maxErrApply = 0.0f;
		uint32_t touchedApply = 0u, tagMisApply = 0u, stepMisApply = 0u, nonFinApply = 0u;
		compareCpuGpu( maxErrApply, touchedApply, tagMisApply, stepMisApply, nonFinApply );
		CHECK( touchedApply > 50u );
		CHECK( nonFinApply == 0u );
		CHECK( stepMisApply == 0u );
		CHECK( tagMisApply == 0u );
		CHECK( maxErrApply < 1.0e-4f );

		// Chain Pass 1 (desirePathStepRegrowthAndTraction) across 3 rainy days + 2 dry days!
		double msRegrowTotal = 0.0;
		for ( int s = 0; s < 3; ++s ) {
			const DesirePathUniforms uReg = cpuHost.stepRegrowthCpu( 1.5f, 3.5f );
			msRegrowTotal += gpuEng.dispatchStepRegrowthAndTraction( uReg, physParams );
		}
		for ( int s = 0; s < 2; ++s ) {
			const DesirePathUniforms uReg = cpuHost.stepRegrowthCpu( 2.0f, 0.0f );
			msRegrowTotal += gpuEng.dispatchStepRegrowthAndTraction( uReg, physParams );
		}

		float maxErrRegrow = 0.0f;
		uint32_t touchedRegrow = 0u, tagMisRegrow = 0u, stepMisRegrow = 0u, nonFinRegrow = 0u;
		compareCpuGpu( maxErrRegrow, touchedRegrow, tagMisRegrow, stepMisRegrow, nonFinRegrow );
		CHECK( touchedRegrow == touchedApply );
		CHECK( nonFinRegrow == 0u );
		CHECK( stepMisRegrow == 0u );
		CHECK( tagMisRegrow == 0u );
		CHECK( maxErrRegrow < 1.0e-4f );

		std::printf( "[PASS] Suite 4: Metal 3.1 GPU (%s) VRAM=%.2f KiB (< 8 MiB) | 0 steady-state allocs | "
					 "0 NaN/Inf | parity maxErr: apply=%.2e (%.3fms), regrowth=%.2e (%.3fms) across %zu cells\n",
					 gpu.name.UTF8String, double( gpuEng.vramBytesAllocated() ) / 1024.0, maxErrApply, msApply,
					 maxErrRegrow, msRegrowTotal, cpuHost.cells().size() );
	}
}

} // namespace

int main() {
	try {
		WorldDataLayersOfpaConfig baseCfg{};
		suite0AbiConfigOverridesAndDisabled( baseCfg );
		suite1OfpaConflictFreeMergeAndDataLayers( baseCfg );
		suite2DesirePathProgressionAndRegrowth( baseCfg );
		suite3DynamicSettlementEvolutionAndReclamation( baseCfg );
		suite4MetalGpuParityAndZeroAlloc( baseCfg );
	} catch ( const std::exception& ex ) {
		std::cerr << "[EXCEPTION] " << ex.what() << "\n";
		return 1;
	}

	if ( gFailures != 0 ) {
		std::cerr << "[FAIL] WorldDataLayersOfpaAndDesirePathsTest failed with " << gFailures
				  << " failure(s).\n";
		return 1;
	}
	std::cout << "[ALL PASS] WorldDataLayersOfpaAndDesirePathsTest (Suites 0-4) passed with 0 failures!\n";
	return 0;
}
