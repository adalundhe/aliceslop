// Live M5 Max Verification Suite for OrraMetal Decima Open-World Crafting Lane 4:
//   Artist-Facing Ecological Biome Composer & Micro-Story Vignettes
//   + Sightline / Vista / Landmark ("Weenie") & Organic Wayfinding Director
//   + Spatial Priority-Blended Environment Zone Volumes
//   - OrraMetal/Engine/World/OpenWorld/BiomeComposerVistaDirectorAndZoneVolumes.h
//   - OrraMetal/Engine/World/OpenWorld/BiomeComposerVistaDirectorAndZoneVolumes.hpp
//   - OrraMetal/Engine/World/OpenWorld/BiomeComposerVistaDirectorAndZoneVolumes.metal
//   - OrraMetal/Engine/Config/World/OpenWorld/biome_composer_vista_director_and_zone_volumes_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

// Multi-header OpenWorld ODR & symbol-collision check: include ALL 4 OpenWorld headers in one TU!
#include "Engine/Core/Config.hpp"
#include "Engine/World/OpenWorld/LandscapeLayersAndTerrainMeshBlend.hpp"
#include "Engine/World/OpenWorld/WorldDataLayersOfpaAndDesirePaths.hpp"
#include "Engine/World/OpenWorld/HydrologicalWaterBodiesEngine.hpp"
#include "Engine/World/OpenWorld/BiomeComposerVistaDirectorAndZoneVolumes.hpp"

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

constexpr uint32_t kTestBiomeAlpine = 1u;
constexpr uint32_t kTestBiomeMontaneForest = 2u;
constexpr uint32_t kTestBiomeRiparian = 3u;
constexpr uint32_t kTestBiomeMeadow = 4u;

void registerStandardBiomes( OpenWorldCraftingDirector& dir ) {
	// Alpine peak: high elevation, cold, tolerates steep rock and thin soil.
	CHECK( dir.registerBiomeRule( makeBiomeRule( kTestBiomeAlpine, 1250.0f, 4500.0f, 1.28f, 246.0f, 278.0f,
												 300.0f, 2400.0f, 0.0f, 0.0f, 1.0f, 1.15f,
												 kBiomeFlagActive | kBiomeFlagColdAdapted ) ) != kOwInvalidIndex );
	// Montane coniferous/temperate forest: mid elevation, moderate rainfall, deep soil.
	CHECK( dir.registerBiomeRule( makeBiomeRule( kTestBiomeMontaneForest, 220.0f, 1450.0f, 0.85f, 271.0f, 295.0f,
												 700.0f, 2600.0f, 0.25f, 0.0f, 1.0f, 1.0f,
												 kBiomeFlagActive ) ) != kOwInvalidIndex );
	// Lowland Riparian valley: low altitude, warm/wet, tightly bound to water proximity with elevated priority.
	CHECK( dir.registerBiomeRule( makeBiomeRule( kTestBiomeRiparian, -10.0f, 340.0f, 0.55f, 276.0f, 306.0f,
												 500.0f, 3200.0f, 0.30f, 60.0f, 1.0f, 1.65f,
												 kBiomeFlagActive | kBiomeFlagRequireWater ) ) != kOwInvalidIndex );
	// Lowland/Foothill Meadow: gentle slopes, drier than forest, unconstrained by rivers.
	CHECK( dir.registerBiomeRule( makeBiomeRule( kTestBiomeMeadow, 0.0f, 950.0f, 0.65f, 275.0f, 303.0f, 320.0f,
												 1150.0f, 0.15f, 0.0f, 1.0f, 0.90f,
												 kBiomeFlagActive ) ) != kOwInvalidIndex );
}

// ============================================================================
// SUITE 0: Exact ABI static_asserts, Mirrored Config + Upward Overrides +
//          6 Strict Negative Controls, Zero-Cost Disabled Path, VRAM Audit
// ============================================================================
void suite0AbiConfigOverridesAndDisabled( OpenWorldCraftingConfig& outBaseCfg ) {
	// Exact ABI static_asserts on every shared GPU POD struct.
	static_assert( sizeof( OpenWorldVec3 ) == 12u );
	static_assert( sizeof( BiomeRuleProfileGpu ) == 64u );
	static_assert( sizeof( BiomeResolveResultGpu ) == 32u );
	static_assert( sizeof( EcologicalAssemblageChild ) == 32u );
	static_assert( sizeof( MicroStoryVignette ) == 48u );
	static_assert( sizeof( LandmarkWeenieRecord ) == 48u );
	static_assert( sizeof( VistaSightlineResultGpu ) == 32u );
	static_assert( sizeof( WayfindingCue ) == 48u );
	static_assert( sizeof( EnvironmentZoneVolumeGpu ) == 96u );
	static_assert( sizeof( ResolvedEnvironmentZoneState ) == 64u );
	static_assert( sizeof( BiomeTerrainSampleGpu ) == 48u );
	static_assert( sizeof( BiomeGridDispatchUniforms ) == 48u );
	static_assert( sizeof( VistaObserverQueryGpu ) == 48u );
	static_assert( sizeof( VistaHeightfieldUniforms ) == 64u );
	static_assert( sizeof( EnvironmentZoneQueryGpu ) == 32u );
	static_assert( sizeof( EnvironmentZoneDispatchUniforms ) == 64u );
	static_assert( sizeof( ParentCanopyNode ) == 32u );
	static_assert( sizeof( AssemblageSpawnInstance ) == 32u );
	static_assert( sizeof( VignetteTerrainSite ) == 48u );
	static_assert( sizeof( EncounterBeatRecord ) == 32u );
	static_assert( sizeof( EncounterPacingAuditResult ) == 48u );

	// Multi-header OpenWorld namespace & enum disambiguation proof across all 4 modules in one TU!
	static_assert( kLandscapeStampFlagNone == 0u );
	static_assert( kTraversalStampFlagNone == 0u );
	CHECK( landscape_detail::owMin( 1.0f, 2.0f ) == 1.0f );
	CHECK( desire_detail::desirePathCellIndex( 1u, 2u, 8u ) == 17u );
	CHECK( hw_detail::hwCellIndex( 1u, 2u, 8u ) == 17u );
	CHECK( biome_detail::owMin( 1.0f, 2.0f ) == 1.0f );

	const auto root = engine::core::detail::discoverConfigRoot( {} );
	const auto engCfgPath = root / "Engine" / "Config" / "World" / "OpenWorld" /
							"biome_composer_vista_director_and_zone_volumes_config.json";

	const std::string engBytes = readTextFile( engCfgPath );
	CHECK( !engBytes.empty() );

	ConfigRegistry reg( root );
	auto rEng = OpenWorldCraftingConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( rEng ) );
	if ( !rEng ) {
		std::cerr << "[FAIL] Engine config load error: " << rEng.error().format() << "\n";
		return;
	}
	outBaseCfg = *rEng.value();
	CHECK( outBaseCfg.isValid() );
	CHECK( outBaseCfg.enabled );
	CHECK( outBaseCfg.budgets.maxBiomeDefinitions == 64u );
	CHECK( outBaseCfg.budgets.maxAssemblageRules == 128u );
	CHECK( outBaseCfg.budgets.maxVignettes == 256u );
	CHECK( outBaseCfg.budgets.maxLandmarks == 128u );
	CHECK( outBaseCfg.budgets.maxSightlineRaymarchSteps == 64u );
	CHECK( outBaseCfg.budgets.maxEncounterPacingBeats == 512u );
	CHECK( outBaseCfg.budgets.maxEnvironmentZoneVolumes == 256u );
	CHECK_NEAR( outBaseCfg.zoneVolumes.portalAttenuationSlope, 1.6f, 1.0e-5f );

	// Default VRAM budget audit: strictly < 8 MiB!
	const uint64_t defaultVramBytes = outBaseCfg.estimateGpuVramBytes();
	CHECK( defaultVramBytes > 0ull );
	CHECK( defaultVramBytes < 8ull * 1024ull * 1024ull );
	CHECK( defaultVramBytes <= uint64_t( outBaseCfg.budgets.maxVramBudgetBytes ) );

	// Upward override proof: raise ALL policy caps & portal slope via ConfigRegistry and verify consumer!
	{
		ConfigRegistry ovReg( root );
		ovReg.setEngineOverrideJson(
			"World/OpenWorld/BiomeComposerVistaDirectorAndZoneVolumes",
			R"({
				"budgets": {
					"max_biome_definitions": 128,
					"max_assemblage_rules": 256,
					"max_vignettes": 512,
					"max_landmarks": 256,
					"max_sightline_raymarch_steps": 128,
					"max_encounter_pacing_beats": 1024,
					"max_environment_zone_volumes": 512
				},
				"zone_volumes": {
					"portal_attenuation_slope": 2.4
				}
			})" );
		auto ovRes = OpenWorldCraftingConfig::loadDefaultConfig( ovReg );
		CHECK( static_cast<bool>( ovRes ) );
		if ( ovRes ) {
			const auto& ov = *ovRes.value();
			CHECK( ov.budgets.maxBiomeDefinitions == 128u );
			CHECK( ov.budgets.maxAssemblageRules == 256u );
			CHECK( ov.budgets.maxVignettes == 512u );
			CHECK( ov.budgets.maxLandmarks == 256u );
			CHECK( ov.budgets.maxSightlineRaymarchSteps == 128u );
			CHECK( ov.budgets.maxEncounterPacingBeats == 1024u );
			CHECK( ov.budgets.maxEnvironmentZoneVolumes == 512u );
			CHECK_NEAR( ov.zoneVolumes.portalAttenuationSlope, 2.4f, 1.0e-5f );
			CHECK( ov.estimateGpuVramBytes() < 8ull * 1024ull * 1024ull );

			// Verify the live director actually accepts > default cap (e.g. 72 biome rules > default 64).
			OpenWorldCraftingDirector ovDir( ov );
			uint32_t registered = 0u;
			for ( uint32_t i = 0u; i < 72u; ++i ) {
				if ( ovDir.registerBiomeRule( makeBiomeRule( i + 1u, 0.0f, 1000.0f, 1.0f, 270.0f, 300.0f,
															 200.0f, 1500.0f, 0.0f ) ) != kOwInvalidIndex ) {
					++registered;
				}
			}
			CHECK( registered == 72u );
			CHECK( ovDir.buildVistaUniforms( 1u ).raymarchSteps == 128u );
			CHECK_NEAR( ovDir.buildZoneUniforms( 1u ).portalAttenuationSlope, 2.4f, 1.0e-5f );
		}
	}

	// 6 Strict Negative Controls (all MUST fail loudly with typed ConfigErrorCode).
	{
		// Neg 1: Unknown key rejected.
		const std::string badUnknown =
			replaceFirst( engBytes, "\"deterministic_seed\": 4207913,",
						  "\"deterministic_seed\": 4207913, \"bogus_extra_key\": 7," );
		auto doc1 = parseConfigJson( badUnknown, "neg1_unknown.json" );
		CHECK( static_cast<bool>( doc1 ) );
		auto res1 = OpenWorldCraftingConfig::fromConfig( doc1.value().asObject(), "neg1_unknown.json" );
		CHECK( !res1 && res1.error().code == ConfigErrorCode::UnknownKey );

		// Neg 2: Wrong schema_version rejected.
		const std::string badVer = replaceFirst( engBytes, "\"schema_version\": 1", "\"schema_version\": 2" );
		auto doc2 = parseConfigJson( badVer, "neg2_schema.json" );
		CHECK( static_cast<bool>( doc2 ) );
		auto res2 = OpenWorldCraftingConfig::fromConfig( doc2.value().asObject(), "neg2_schema.json" );
		CHECK( !res2 && res2.error().code == ConfigErrorCode::SchemaVersionMismatch );

		// Neg 3: Zero biome definitions budget rejected.
		const std::string badZero =
			replaceFirst( engBytes, "\"max_biome_definitions\": 64", "\"max_biome_definitions\": 0" );
		auto doc3 = parseConfigJson( badZero, "neg3_zero_biomes.json" );
		CHECK( static_cast<bool>( doc3 ) );
		auto res3 = OpenWorldCraftingConfig::fromConfig( doc3.value().asObject(), "neg3_zero_biomes.json" );
		CHECK( !res3 && res3.error().code == ConfigErrorCode::RangeViolation );

		// Neg 4: Cross-field vignette invariant (log_bridge_min_span_m >= log_bridge_max_span_m).
		const std::string badSpan =
			replaceFirst( engBytes, "\"log_bridge_min_span_m\": 4.0", "\"log_bridge_min_span_m\": 30.0" );
		auto doc4 = parseConfigJson( badSpan, "neg4_log_span.json" );
		CHECK( static_cast<bool>( doc4 ) );
		auto res4 = OpenWorldCraftingConfig::fromConfig( doc4.value().asObject(), "neg4_log_span.json" );
		CHECK( !res4 && res4.error().code == ConfigErrorCode::RangeViolation );

		// Neg 5: Cross-field pacing invariant (min_encounter_spacing_m >= max_dead_zone_spacing_m).
		const std::string badPacing = replaceFirst( engBytes, "\"min_encounter_spacing_m\": 60.0",
													"\"min_encounter_spacing_m\": 400.0" );
		auto doc5 = parseConfigJson( badPacing, "neg5_pacing.json" );
		CHECK( static_cast<bool>( doc5 ) );
		auto res5 = OpenWorldCraftingConfig::fromConfig( doc5.value().asObject(), "neg5_pacing.json" );
		CHECK( !res5 && res5.error().code == ConfigErrorCode::RangeViolation );

		// Neg 6: Invalid portal attenuation slope (<= 0.0).
		const std::string badSlope = replaceFirst( engBytes, "\"portal_attenuation_slope\": 1.6",
												   "\"portal_attenuation_slope\": 0.0" );
		auto doc6 = parseConfigJson( badSlope, "neg6_portal_slope.json" );
		CHECK( static_cast<bool>( doc6 ) );
		auto res6 = OpenWorldCraftingConfig::fromConfig( doc6.value().asObject(), "neg6_portal_slope.json" );
		CHECK( !res6 && res6.error().code == ConfigErrorCode::RangeViolation );
	}

	// Zero-cost disabled path proof: 0 allocations, 0 VRAM, 0 registered/produced outputs.
	{
		OpenWorldCraftingConfig disCfg = outBaseCfg;
		disCfg.enabled = false;
		CHECK( disCfg.estimateGpuVramBytes() == 0ull );

		OpenWorldCraftingDirector disDir;
		uint64_t disAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			disDir.init( disCfg );
			const uint32_t br = disDir.registerBiomeRule( makeBiomeRule( 1u, 0.0f, 1000.0f, 1.0f, 270.0f, 300.0f,
																		 300.0f, 1500.0f, 0.0f ) );
			const uint32_t lm = disDir.registerLandmark( makeLandmarkWeenie( 1u, 100.0f, 0.0f, 0.0f, 50.0f, 15.0f ) );
			const uint32_t zv = disDir.registerEnvironmentZone( makeEnvironmentZone(
				1u, kZoneSphere, biome_detail::makeVec3( 0.0f, 0.0f, 0.0f ),
				biome_detail::makeVec3( 20.0f, 20.0f, 20.0f ), 5.0f, 10, 2u, 1.0f, 0.5f,
				biome_detail::makeVec3( 0.5f, 0.5f, 0.5f ) ) );
			const BiomeResolveResultGpu bRes = disDir.resolveBiomeSingleCpu( BiomeTerrainSampleGpu{} );
			const ResolvedEnvironmentZoneState zRes =
				disDir.resolveEnvironmentZoneSingleCpu( EnvironmentZoneQueryGpu{} );
			const EncounterPacingAuditResult pRes = disDir.auditRegisteredEncounterPacingCpu();
			disAllocs = probe.allocations();
			if ( br != kOwInvalidIndex || lm != kOwInvalidIndex || zv != kOwInvalidIndex ||
				 bRes.ecotoneBlend01 != 0.0f || zRes.activeZoneCount != 0u || pRes.totalBeats != 0u ) {
				disAllocs += 1000ull;
			}
		}
		CHECK( !disDir.isEnabled() );
		CHECK( disDir.biomeRules().empty() );
		CHECK( disDir.landmarks().empty() );
		CHECK( disDir.environmentZones().empty() );
		CHECK( disAllocs == 0ull );

		// Re-initializing an active director with enabled=false releases its pools via shrink_to_fit().
		OpenWorldCraftingDirector toggleDir( outBaseCfg );
		CHECK( toggleDir.isEnabled() );
		toggleDir.init( disCfg );
		CHECK( !toggleDir.isEnabled() );
		CHECK( toggleDir.biomeRules().empty() );
	}

	std::printf( "[PASS] Suite 0: ABI exact, all 4 OpenWorld headers coexist cleanly, Engine config OK, upward overrides + "
				 "6 negative controls, disabled zero-alloc, est VRAM = %.2f KiB (< 8 MiB)\n",
				 double( defaultVramBytes ) / 1024.0 );
}

// ============================================================================
// SUITE 1: Whittaker/Terrain Biome Composition & Soft Ecotone +
//          Hierarchical Ecological Assemblages + Micro-Story Vignettes
// ============================================================================
void suite1BiomeEcotonesAssemblagesAndVignettes( const OpenWorldCraftingConfig& baseCfg ) {
	OpenWorldCraftingDirector dir( baseCfg );
	registerStandardBiomes( dir );

	// 1A. Alpine peak resolves Alpine cleanly.
	BiomeTerrainSampleGpu alpineSample{};
	alpineSample.worldPosM = biome_detail::makeVec3( 400.0f, 500.0f, 2350.0f );
	alpineSample.slopeRad = 0.58f;
	alpineSample.temperatureK = 262.0f;
	alpineSample.precipMmYr = 950.0f;
	alpineSample.soilDepthM = 0.06f;
	alpineSample.waterDistM = 600.0f;
	alpineSample.roadDistM = 400.0f;
	const BiomeResolveResultGpu alpineRes = dir.resolveBiomeSingleCpu( alpineSample );
	CHECK( alpineRes.primaryBiomeId == kTestBiomeAlpine );
	CHECK( alpineRes.primaryWeight01 > 0.90f );
	CHECK( alpineRes.ecotoneBlend01 < 0.10f );
	CHECK( alpineRes.roadExclusionMask01 == 0.0f );

	// 1B. Lowland wet valley near stream resolves Riparian with rich fertile soil.
	BiomeTerrainSampleGpu riparianSample{};
	riparianSample.worldPosM = biome_detail::makeVec3( 50.0f, 80.0f, 45.0f );
	riparianSample.slopeRad = 0.09f;
	riparianSample.temperatureK = 289.0f;
	riparianSample.precipMmYr = 1350.0f;
	riparianSample.soilDepthM = 0.95f;
	riparianSample.waterDistM = 12.0f;
	riparianSample.roadDistM = 200.0f;
	const BiomeResolveResultGpu riparianRes = dir.resolveBiomeSingleCpu( riparianSample );
	CHECK( riparianRes.primaryBiomeId == kTestBiomeRiparian );
	CHECK( riparianRes.soilFertility01 > 0.65f );

	// 1C. Smooth ecotone transect from Montane Forest (700m, 284K) up to Alpine (2000m, 266K):
	//     Must smoothly cross through ecotoneBlend01 in (0.1, 0.9) with zero hard border jump!
	constexpr uint32_t kTransectN = 25u;
	bool sawSmoothEcotone = false;
	float peakEcotone = 0.0f;
	float prevAlpineW = 0.0f;
	float maxStepJump = 0.0f;
	for ( uint32_t i = 0u; i < kTransectN; ++i ) {
		const float t = float( i ) / float( kTransectN - 1u );
		BiomeTerrainSampleGpu s{};
		s.worldPosM = biome_detail::makeVec3( float( i ) * 50.0f, 0.0f, 700.0f + 1300.0f * t );
		s.slopeRad = 0.30f + 0.25f * t;
		s.temperatureK = 284.0f - 18.0f * t;
		s.precipMmYr = 1250.0f - 250.0f * t;
		s.soilDepthM = 0.65f - 0.55f * t;
		s.waterDistM = 350.0f;
		s.roadDistM = 300.0f;
		const BiomeResolveResultGpu r = dir.resolveBiomeSingleCpu( s );
		CHECK_NEAR( r.primaryWeight01 + r.secondaryWeight01, 1.0f, 1.0e-5f );

		if ( i == 0u ) {
			CHECK( r.primaryBiomeId == kTestBiomeMontaneForest );
		} else if ( i == kTransectN - 1u ) {
			CHECK( r.primaryBiomeId == kTestBiomeAlpine );
		}

		const bool isAlpineForestPair =
			( ( r.primaryBiomeId == kTestBiomeAlpine && r.secondaryBiomeId == kTestBiomeMontaneForest ) ||
			  ( r.primaryBiomeId == kTestBiomeMontaneForest && r.secondaryBiomeId == kTestBiomeAlpine ) );
		if ( isAlpineForestPair && r.ecotoneBlend01 > 0.1f && r.ecotoneBlend01 < 0.9f ) {
			sawSmoothEcotone = true;
			CHECK( dir.isInEcotone( r ) );
		}
		peakEcotone = std::max( peakEcotone, r.ecotoneBlend01 );

		float alpineW = 0.0f;
		if ( r.primaryBiomeId == kTestBiomeAlpine ) {
			alpineW = r.primaryWeight01;
		} else if ( r.secondaryBiomeId == kTestBiomeAlpine ) {
			alpineW = r.secondaryWeight01;
		}
		if ( i > 0u ) {
			maxStepJump = std::max( maxStepJump, std::fabs( alpineW - prevAlpineW ) );
		}
		prevAlpineW = alpineW;
	}
	CHECK( sawSmoothEcotone );
	CHECK( peakEcotone > 0.45f );
	CHECK( maxStepJump < 0.30f ); // Smooth C1 transition, zero hard cell snap!

	// Regression: ecotone_blend_threshold_01 MUST drive kBiomeResultInEcotone identically in .h and .hpp!
	{
		OpenWorldCraftingConfig strictEcoCfg = baseCfg;
		strictEcoCfg.biomeComposer.ecotoneBlendThreshold01 = 0.60f;
		OpenWorldCraftingDirector strictDir( strictEcoCfg );
		registerStandardBiomes( strictDir );
		CHECK_NEAR( strictDir.buildBiomeUniforms( 1u ).ecotoneBlendThreshold01, 0.60f, 1.0e-6f );

		bool sawBelowStrictButAboveDefault = false;
		for ( uint32_t i = 0u; i < kTransectN; ++i ) {
			const float t = float( i ) / float( kTransectN - 1u );
			BiomeTerrainSampleGpu s{};
			s.worldPosM = biome_detail::makeVec3( float( i ) * 50.0f, 0.0f, 700.0f + 1300.0f * t );
			s.slopeRad = 0.30f + 0.25f * t;
			s.temperatureK = 284.0f - 18.0f * t;
			s.precipMmYr = 1250.0f - 250.0f * t;
			s.soilDepthM = 0.65f - 0.55f * t;
			s.waterDistM = 350.0f;
			s.roadDistM = 300.0f;
			const BiomeResolveResultGpu r = strictDir.resolveBiomeSingleCpu( s );
			const bool flagSet = ( ( r.flags & kBiomeResultInEcotone ) != 0u );
			CHECK( flagSet == strictDir.isInEcotone( r ) );
			if ( r.ecotoneBlend01 > 0.10f && r.ecotoneBlend01 < 0.55f ) {
				CHECK( !flagSet );
				sawBelowStrictButAboveDefault = true;
			}
		}
		CHECK( sawBelowStrictButAboveDefault );
	}

	// 1D. Road exclusion mask suppresses soil/vegetation along corridor and clears off-road.
	BiomeTerrainSampleGpu onRoad = riparianSample;
	onRoad.roadDistM = 0.5f;
	const BiomeResolveResultGpu onRoadRes = dir.resolveBiomeSingleCpu( onRoad );
	CHECK( onRoadRes.roadExclusionMask01 > 0.95f );
	CHECK( ( onRoadRes.flags & kBiomeResultRoadExcluded ) != 0u );
	CHECK( onRoadRes.soilFertility01 < riparianRes.soilFertility01 * 0.25f );

	// 1E. Hierarchical Ecological Assemblages around parent canopy trees.
	CHECK( dir.registerAssemblageRule(
			   makeAssemblageChild( kAssetUnderstory, 1.5f, 4.5f, 0.70f, 0.65f, 0.92f, 5u ) ) != kOwInvalidIndex );
	CHECK( dir.registerAssemblageRule(
			   makeAssemblageChild( kAssetFungi, 0.6f, 2.2f, 0.88f, 0.85f, 0.90f, 4u ) ) != kOwInvalidIndex );
	CHECK( dir.registerAssemblageRule(
			   makeAssemblageChild( kAssetMossRock, 1.0f, 3.8f, 0.75f, 0.75f, 0.80f, 3u ) ) != kOwInvalidIndex );
	CHECK( dir.registerAssemblageRule(
			   makeAssemblageChild( kAssetDeadfall, 2.0f, 5.5f, 0.60f, 0.55f, 0.75f, 2u ) ) != kOwInvalidIndex );
	CHECK( dir.registerAssemblageRule(
			   makeAssemblageChild( kAssetLeafLitter, 0.5f, 4.0f, 0.65f, 0.60f, 0.95f, 4u ) ) != kOwInvalidIndex );

	std::vector<ParentCanopyNode> trees( 6u );
	for ( uint32_t t = 0u; t < 6u; ++t ) {
		trees[t].worldPosM = biome_detail::makeVec3( 100.0f + float( t ) * 18.0f, 40.0f + float( t % 2u ) * 12.0f, 320.0f );
		trees[t].canopyRadiusM = 4.8f;
		trees[t].shadeStrength01 = 0.82f;
		trees[t].soilMoisture01 = 0.78f;
		trees[t].biomeId = kTestBiomeMontaneForest;
		trees[t].stableSeed = 1001u + t * 37u;
	}
	const auto spawns = dir.generateAssemblagesCpu( trees );
	CHECK( spawns.size() >= 30u );
	uint32_t understoryCount = 0u;
	uint32_t fungiCount = 0u;
	for ( const AssemblageSpawnInstance& inst : spawns ) {
		CHECK( inst.parentIndex < trees.size() );
		const ParentCanopyNode& parent = trees[inst.parentIndex];
		const float dx = inst.worldPosM.x - parent.worldPosM.x;
		const float dy = inst.worldPosM.y - parent.worldPosM.y;
		const float dist = std::sqrt( dx * dx + dy * dy );
		CHECK( std::isfinite( dist ) && std::isfinite( inst.yawRad ) && std::isfinite( inst.scale ) );
		if ( inst.childAssetKind == kAssetUnderstory ) {
			++understoryCount;
			CHECK( dist >= 1.5f - 1.0e-3f && dist <= 4.5f + 1.0e-3f );
		} else if ( inst.childAssetKind == kAssetFungi ) {
			++fungiCount;
			CHECK( dist >= 0.6f - 1.0e-3f && dist <= 2.2f + 1.0e-3f );
		}
	}
	CHECK( understoryCount > 0u );
	CHECK( fungiCount > 0u );

	// 1F. Micro-Story Vignette contextual scoring & Poisson-like spacing enforcement.
	std::vector<VignetteTerrainSite> sites( 6u );
	// Site 0: Water + shelter + flat -> Campsite
	sites[0].worldPosM = biome_detail::makeVec3( 100.0f, 100.0f, 50.0f );
	sites[0].slopeRad = 0.06f;
	sites[0].curvature = 0.0f;
	sites[0].waterDistM = 14.0f;
	sites[0].roadDistM = 80.0f;
	sites[0].shelter01 = 0.84f;
	sites[0].ravineWidthM = 0.0f;
	sites[0].prominenceM = 2.0f;
	sites[0].biomeId = kTestBiomeRiparian;

	// Site 1: Narrow concave ravine near stream -> Fallen Log Bridge
	sites[1].worldPosM = biome_detail::makeVec3( 260.0f, 120.0f, 75.0f );
	sites[1].slopeRad = 0.25f;
	sites[1].curvature = -0.58f;
	sites[1].waterDistM = 2.5f;
	sites[1].roadDistM = 110.0f;
	sites[1].shelter01 = 0.30f;
	sites[1].ravineWidthM = 10.5f;
	sites[1].prominenceM = 0.0f;
	sites[1].biomeId = kTestBiomeMontaneForest;

	// Site 2: High prominent convex ridge away from roads -> Ridge Shrine
	sites[2].worldPosM = biome_detail::makeVec3( 450.0f, 340.0f, 1380.0f );
	sites[2].slopeRad = 0.12f;
	sites[2].curvature = 0.48f;
	sites[2].waterDistM = 350.0f;
	sites[2].roadDistM = 190.0f;
	sites[2].shelter01 = 0.15f;
	sites[2].ravineWidthM = 0.0f;
	sites[2].prominenceM = 62.0f;
	sites[2].biomeId = kTestBiomeAlpine;

	// Site 3: Remote open flat sunlit meadow -> Wildlife Clearing
	sites[3].worldPosM = biome_detail::makeVec3( 620.0f, 160.0f, 240.0f );
	sites[3].slopeRad = 0.04f;
	sites[3].curvature = 0.02f;
	sites[3].waterDistM = 48.0f;
	sites[3].roadDistM = 195.0f;
	sites[3].shelter01 = 0.08f;
	sites[3].ravineWidthM = 0.0f;
	sites[3].prominenceM = 2.0f;
	sites[3].biomeId = kTestBiomeMeadow;

	// Site 4: Prominent ridge overlooking road corridor -> Ruined Watchtower
	sites[4].worldPosM = biome_detail::makeVec3( 820.0f, 410.0f, 490.0f );
	sites[4].slopeRad = 0.09f;
	sites[4].curvature = 0.12f;
	sites[4].waterDistM = 220.0f;
	sites[4].roadDistM = 68.0f;
	sites[4].shelter01 = 0.10f;
	sites[4].ravineWidthM = 0.0f;
	sites[4].prominenceM = 68.0f;
	sites[4].biomeId = kTestBiomeMontaneForest;

	// Site 5: Duplicate candidate only 12m from Site 0 (must be suppressed by minVignetteSpacingM = 45m!)
	sites[5] = sites[0];
	sites[5].worldPosM = biome_detail::makeVec3( 112.0f, 100.0f, 50.0f );
	sites[5].shelter01 = 0.72f;

	const auto vigs = dir.placeVignettesCpu( sites );
	CHECK( vigs.size() == 5u );
	bool hasCamp = false;
	bool hasBridge = false;
	bool hasShrine = false;
	bool hasClearing = false;
	bool hasTower = false;
	for ( size_t i = 0u; i < vigs.size(); ++i ) {
		CHECK( vigs[i].suitabilityScore01 >= baseCfg.vignettes.minSuitabilityScore01 );
		if ( vigs[i].vignetteKind == kVigCampsite ) {
			hasCamp = true;
		} else if ( vigs[i].vignetteKind == kVigFallenLogBridge ) {
			hasBridge = true;
		} else if ( vigs[i].vignetteKind == kVigRidgeShrine ) {
			hasShrine = true;
		} else if ( vigs[i].vignetteKind == kVigWildlifeClearing ) {
			hasClearing = true;
		} else if ( vigs[i].vignetteKind == kVigRuinedWatchtower ) {
			hasTower = true;
		}
		for ( size_t j = i + 1u; j < vigs.size(); ++j ) {
			const float dx = vigs[i].worldPosM.x - vigs[j].worldPosM.x;
			const float dy = vigs[i].worldPosM.y - vigs[j].worldPosM.y;
			CHECK( std::sqrt( dx * dx + dy * dy ) >= baseCfg.vignettes.minVignetteSpacingM - 1.0e-3f );
		}
	}
	CHECK( hasCamp && hasBridge && hasShrine && hasClearing && hasTower );

	std::printf( "[PASS] Suite 1: Alpine/Riparian resolved | ecotone peak=%.2f (maxStepJump=%.3f) | "
				 "assemblages=%zu (understory=%u, fungi=%u) | vignettes=%zu (all 5 archetypes)\n",
				 peakEcotone, maxStepJump, spawns.size(), understoryCount, fungiCount, vigs.size() );
}

// ============================================================================
// SUITE 2: Vista & Landmark ("Weenie") Sightlines + Organic Wayfinding +
//          Encounter Pacing Auditor
// ============================================================================
void suite2VistaSightlinesWayfindingAndPacing( const OpenWorldCraftingConfig& baseCfg ) {
	OpenWorldCraftingDirector dir( baseCfg );

	// Build 64x64 heightfield (cell = 20m -> 0..1260m):
	// Flat valley at z=100m, with a steep blocking mountain ridge at x in [440..620m], y in [560..920m] (z=340m).
	constexpr uint32_t kHfW = 64u;
	constexpr uint32_t kHfH = 64u;
	constexpr float kCellM = 20.0f;
	std::vector<float> hf( size_t( kHfW ) * size_t( kHfH ), 100.0f );
	for ( uint32_t y = 0u; y < kHfH; ++y ) {
		const float wy = float( y ) * kCellM;
		for ( uint32_t x = 0u; x < kHfW; ++x ) {
			const float wx = float( x ) * kCellM;
			if ( wy >= 540.0f && wy <= 940.0f ) {
				const float dx = ( wx - 530.0f ) / 65.0f;
				const float dy = ( wy - 740.0f ) / 180.0f;
				const float ridge = 240.0f * std::exp( -0.5f * dx * dx ) * std::exp( -0.5f * dy * dy );
				hf[y * kHfW + x] = 100.0f + ridge;
			}
		}
	}
	CHECK( dir.setHeightfield( 0.0f, 0.0f, kCellM, kHfW, kHfH, hf ) );

	// Landmark 101: Hero Citadel Tower on open southern corridor (unobstructed vista).
	CHECK( dir.registerLandmark( makeLandmarkWeenie(
			   101u, 760.0f, 220.0f, 100.0f, 120.0f, 40.0f, 0.96f,
			   kLandmarkFlagActive | kLandmarkFlagHeroWeenie | kLandmarkFlagEmitsSmoke, 0.92f ) ) !=
		   kOwInvalidIndex );
	// Landmark 102: Abbey Spire behind the 340m northern mountain ridge (completely blocked!).
	CHECK( dir.registerLandmark( makeLandmarkWeenie(
			   102u, 860.0f, 740.0f, 100.0f, 95.0f, 32.0f, 0.90f,
			   kLandmarkFlagActive | kLandmarkFlagHeroWeenie, 0.88f ) ) != kOwInvalidIndex );

	std::vector<VistaObserverQueryGpu> observers( 2u );
	// Observer 0: Clear ridge overlook aimed along +X toward Landmark 101.
	observers[0].observerPosM = biome_detail::makeVec3( 200.0f, 220.0f, 125.0f );
	observers[0].viewForward = biome_detail::makeVec3( 1.0f, 0.0f, 0.0f );
	observers[0].vFovRad = 60.0f * kOwDegToRad;
	observers[0].aspectRatio = 16.0f / 9.0f;
	observers[0].observerId = 0u;
	observers[0].atmosphericVisRangeM = 3500.0f;

	// Observer 1: Blocked approach aimed along +X toward Landmark 102 behind the mountain ridge.
	observers[1].observerPosM = biome_detail::makeVec3( 200.0f, 740.0f, 125.0f );
	observers[1].viewForward = biome_detail::makeVec3( 1.0f, 0.0f, 0.0f );
	observers[1].vFovRad = 60.0f * kOwDegToRad;
	observers[1].aspectRatio = 16.0f / 9.0f;
	observers[1].observerId = 1u;
	observers[1].atmosphericVisRangeM = 3500.0f;

	std::vector<VistaSightlineResultGpu> vistaOut( observers.size() * dir.landmarks().size() );
	dir.evalVistaSightlinesCpu( observers, vistaOut );

	// Observer 0 -> Landmark 101 (clear overlook): unobstructed = 1.0, strong silhouette & golden-ratio score!
	const VistaSightlineResultGpu& clearRes = vistaOut[0u];
	CHECK( clearRes.landmarkId == 101u );
	CHECK_NEAR( clearRes.unobstructed01, 1.0f, 1.0e-5f );
	CHECK( clearRes.skySilhouetteContrast01 > 0.60f );
	CHECK( clearRes.goldenRatioFramingScore01 > 0.65f );
	CHECK( clearRes.angularHeightDeg > 10.0f && clearRes.angularHeightDeg < 15.0f );
	CHECK( ( clearRes.flags & kVistaFlagVisible ) != 0u );
	CHECK( ( clearRes.flags & kVistaFlagSkySilhouette ) != 0u );
	CHECK( ( clearRes.flags & kVistaFlagInFrustum ) != 0u );

	// Observer 1 -> Landmark 102 (blocked by mountain ridge): unobstructed = 0.0!
	const VistaSightlineResultGpu& blockedRes = vistaOut[1u * 2u + 1u];
	CHECK( blockedRes.landmarkId == 102u );
	CHECK_NEAR( blockedRes.unobstructed01, 0.0f, 1.0e-5f );
	CHECK_NEAR( blockedRes.skySilhouetteContrast01, 0.0f, 1.0e-5f );
	CHECK_NEAR( blockedRes.goldenRatioFramingScore01, 0.0f, 1.0e-5f );
	CHECK( blockedRes.occlusionHeightM > 100.0f );

	// Organic diegetic wayfinding cues: smoke plume for visible tower, wind petals for occluded abbey!
	const auto cuesClear = dir.generateWayfindingCuesCpu(
		observers[0], std::span<const VistaSightlineResultGpu>( vistaOut.data(), 2u ) );
	bool foundSmoke = false;
	for ( const WayfindingCue& c : cuesClear ) {
		if ( c.targetLandmarkId == 101u && c.cueKind == kCueDistantSmoke ) {
			foundSmoke = true;
			CHECK( c.intensity01 > 0.5f );
		}
	}
	CHECK( foundSmoke );

	const auto cuesBlocked = dir.generateWayfindingCuesCpu(
		observers[1], std::span<const VistaSightlineResultGpu>( vistaOut.data() + 2u, 2u ) );
	bool foundWindPetals = false;
	for ( const WayfindingCue& c : cuesBlocked ) {
		if ( c.targetLandmarkId == 102u && c.cueKind == kCueGuidingWindPetals ) {
			foundWindPetals = true;
			CHECK( ( c.flags & kWayfindingFlagOccludedTarget ) != 0u );
			CHECK( c.targetDir.x > 0.95f );
		}
	}
	CHECK( foundWindPetals );

	// Encounter pacing audit: well-spaced beats pass cleanly; stacked ambushes & dead zones trigger warnings!
	std::vector<EncounterBeatRecord> goodBeats( 5u );
	for ( uint32_t i = 0u; i < 5u; ++i ) {
		goodBeats[i].worldPosM = biome_detail::makeVec3( float( i ) * 140.0f, 0.0f, 100.0f );
		goodBeats[i].threatIntensity01 = ( i % 2u == 0u ) ? 0.45f : 0.78f;
		goodBeats[i].engagementRadiusM = 22.0f;
		goodBeats[i].encounterId = 10u + i;
	}
	const EncounterPacingAuditResult goodAudit = dir.auditEncounterPacingCpu( goodBeats );
	CHECK( goodAudit.totalBeats == 5u );
	CHECK( goodAudit.stackedAmbushPairs == 0u );
	CHECK( goodAudit.deadZoneGapCount == 0u );
	CHECK( goodAudit.highIntensityClusters == 0u );
	CHECK( goodAudit.warningFlags == kPacingWarnNone );
	CHECK_NEAR( goodAudit.pacingHealthScore01, 1.0f, 1.0e-5f );

	std::vector<EncounterBeatRecord> badBeats = goodBeats;
	// Stack beat 2 right on top of beat 1 (18m apart, both high threat) + huge 520m dead zone to beat 4!
	badBeats[2].worldPosM = biome_detail::makeVec3( 158.0f, 0.0f, 100.0f );
	badBeats[2].threatIntensity01 = 0.85f;
	badBeats[4].worldPosM = biome_detail::makeVec3( 980.0f, 0.0f, 100.0f );
	const EncounterPacingAuditResult badAudit = dir.auditEncounterPacingCpu( badBeats );
	CHECK( badAudit.stackedAmbushPairs >= 1u );
	CHECK( badAudit.highIntensityClusters >= 1u );
	CHECK( badAudit.deadZoneGapCount >= 1u );
	CHECK( ( badAudit.warningFlags & kPacingWarnStackedAmbush ) != 0u );
	CHECK( ( badAudit.warningFlags & kPacingWarnIntensitySpike ) != 0u );
	CHECK( ( badAudit.warningFlags & kPacingWarnDeadZone ) != 0u );
	CHECK( badAudit.pacingHealthScore01 < 0.60f );

	std::printf( "[PASS] Suite 2: Clear vista unobstructed=%.1f (silhouette=%.2f, golden=%.2f, %.1f deg) | "
				 "Blocked ridge unobstructed=%.1f (occ=%.1fm) | Pacing good=%.2f vs bad=%.2f\n",
				 clearRes.unobstructed01, clearRes.skySilhouetteContrast01, clearRes.goldenRatioFramingScore01,
				 clearRes.angularHeightDeg, blockedRes.unobstructed01, blockedRes.occlusionHeightM,
				 goodAudit.pacingHealthScore01, badAudit.pacingHealthScore01 );
}

// ============================================================================
// SUITE 3: Spatial Priority-Blended SDF Environment Zone Volumes
//          (Zero-Pop Blend Across Margin + Priority Override + Portal Occlusion)
// ============================================================================
void suite3PriorityBlendedEnvironmentZoneVolumes( const OpenWorldCraftingConfig& baseCfg ) {
	OpenWorldCraftingDirector dir( baseCfg );

	constexpr uint32_t kSoundForest = 100u;
	constexpr uint32_t kSoundCavern = 200u;
	constexpr uint32_t kSoundBog = 105u;
	constexpr uint32_t kSoundShrine = 150u;

	// Zone 0: Exterior Forest Box (priority 10).
	const uint32_t forestIdx = dir.registerEnvironmentZone( makeEnvironmentZone(
		1u, kZoneBox, biome_detail::makeVec3( 0.0f, 0.0f, 0.0f ), biome_detail::makeVec3( 200.0f, 200.0f, 80.0f ),
		10.0f, 10, kSoundForest, 0.65f, 0.20f, biome_detail::makeVec3( 0.50f, 0.72f, 0.54f ), 0.10f, 1.08f, 150.0f,
		1.0f, kZoneFlagActive, 0.0f ) );
	// Zone 1: Interior Cavern Box (priority 20 > Forest, blendMarginM = 8.0m -> x in [17..25m]).
	const uint32_t cavernIdx = dir.registerEnvironmentZone( makeEnvironmentZone(
		2u, kZoneBox, biome_detail::makeVec3( 40.0f, 0.0f, 0.0f ), biome_detail::makeVec3( 15.0f, 15.0f, 12.0f ),
		8.0f, 20, kSoundCavern, 3.40f, 0.84f, biome_detail::makeVec3( 0.14f, 0.20f, 0.34f ), -1.20f, 0.78f,
		-900.0f, 1.0f, kZoneFlagActive | kZoneFlagInteriorPortal | kZoneFlagWeatherSheltered, 0.95f ) );
	// Zone 2: Adjacent Bog Cylinder (equal priority 10 overlapping Forest west edge).
	const uint32_t bogIdx = dir.registerEnvironmentZone( makeEnvironmentZone(
		3u, kZoneCylinder, biome_detail::makeVec3( -195.0f, 0.0f, 0.0f ),
		biome_detail::makeVec3( 18.0f, 18.0f, 25.0f ), 12.0f, 10, kSoundBog, 1.25f, 0.42f,
		biome_detail::makeVec3( 0.44f, 0.56f, 0.42f ), -0.15f, 0.90f, -120.0f, 1.0f, kZoneFlagActive, 0.0f ) );
	// Zone 3: Sacred Shrine Sphere (priority 15 > Forest).
	const uint32_t shrineIdx = dir.registerEnvironmentZone( makeEnvironmentZone(
		4u, kZoneSphere, biome_detail::makeVec3( 0.0f, 120.0f, 0.0f ), biome_detail::makeVec3( 12.0f, 12.0f, 12.0f ),
		6.0f, 15, kSoundShrine, 1.85f, 0.55f, biome_detail::makeVec3( 0.82f, 0.76f, 0.58f ), 0.35f, 1.15f, 350.0f,
		1.0f, kZoneFlagActive, 0.10f ) );
	CHECK( forestIdx != kOwInvalidIndex && cavernIdx != kOwInvalidIndex && bogIdx != kOwInvalidIndex &&
		   shrineIdx != kOwInvalidIndex );

	auto makeNoonDryQuery = []( float x, float y, float z ) noexcept {
		EnvironmentZoneQueryGpu q{};
		q.worldPosM = biome_detail::makeVec3( x, y, z );
		q.timeOfDay01 = 0.5f; // Noon -> nightFactor = 0.0 (exact clean comparison)
		q.weatherIntensity01 = 0.0f;
		q.exteriorAmbientGain01 = 1.0f;
		return q;
	};

	// 3A. Outside cavern (pure Forest).
	const ResolvedEnvironmentZoneState stForest = dir.resolveEnvironmentZoneSingleCpu( makeNoonDryQuery( 10.0f, 0.0f, 0.0f ) );
	CHECK( stForest.primarySoundscapeId == kSoundForest );
	CHECK_NEAR( stForest.reverbRt60Sec, 0.65f, 1.0e-4f );
	CHECK_NEAR( stForest.fogTintRgb.y, 0.72f, 1.0e-4f );
	CHECK_NEAR( stForest.portalOcclusion01, 0.0f, 1.0e-4f );
	CHECK( stForest.activeZoneCount == 1u );

	// 3B. Inside cavern core (higher priority 20 completely overrides priority 10 Forest!).
	const ResolvedEnvironmentZoneState stCavern = dir.resolveEnvironmentZoneSingleCpu( makeNoonDryQuery( 40.0f, 0.0f, 0.0f ) );
	CHECK( stCavern.primarySoundscapeId == kSoundCavern );
	CHECK_NEAR( stCavern.reverbRt60Sec, 3.40f, 1.0e-4f );
	CHECK_NEAR( stCavern.reverbWet01, 0.84f, 1.0e-4f );
	CHECK_NEAR( stCavern.fogTintRgb.x, 0.14f, 1.0e-4f );
	CHECK_NEAR( stCavern.fogTintRgb.y, 0.20f, 1.0e-4f );
	CHECK_NEAR( stCavern.fogTintRgb.z, 0.34f, 1.0e-4f );
	CHECK_NEAR( stCavern.exposureBiasEv, -1.20f, 1.0e-4f );
	CHECK( ( stCavern.flags & kResolvedZoneFlagInteriorDominant ) != 0u );

	// 3C. Dense 81-point smoothness proof walking into cavern across blendMarginM = 8.0m (x in [15..27m]):
	//     Monotonic C1 Hermite transition with ZERO pops!
	float prevRt60 = stForest.reverbRt60Sec;
	float prevFogG = stForest.fogTintRgb.y;
	float maxRt60Step = 0.0f;
	float maxFogStep = 0.0f;
	for ( int i = 0; i <= 80; ++i ) {
		const float x = 15.0f + float( i ) * 0.15f;
		const ResolvedEnvironmentZoneState st = dir.resolveEnvironmentZoneSingleCpu( makeNoonDryQuery( x, 0.0f, 0.0f ) );
		CHECK( st.reverbRt60Sec >= prevRt60 - 1.0e-5f );
		CHECK( st.fogTintRgb.y <= prevFogG + 1.0e-5f );
		maxRt60Step = std::max( maxRt60Step, std::fabs( st.reverbRt60Sec - prevRt60 ) );
		maxFogStep = std::max( maxFogStep, std::fabs( st.fogTintRgb.y - prevFogG ) );
		prevRt60 = st.reverbRt60Sec;
		prevFogG = st.fogTintRgb.y;
	}
	CHECK( maxRt60Step < 0.12f ); // Analytical Hermite step <= 0.078s (zero pop!)
	CHECK( maxFogStep < 0.03f );

	// Exact midpoint of blendMarginM (x = 21.0m -> sdf = 4.0m -> w = 0.5).
	const ResolvedEnvironmentZoneState stMid = dir.resolveEnvironmentZoneSingleCpu( makeNoonDryQuery( 21.0f, 0.0f, 0.0f ) );
	CHECK_NEAR( stMid.reverbRt60Sec, 0.5f * ( 0.65f + 3.40f ), 1.0e-3f );
	CHECK_NEAR( stMid.fogTintRgb.y, 0.5f * ( 0.72f + 0.20f ), 1.0e-3f );
	CHECK_NEAR( stMid.soundscapeBlend01, 0.5f, 1.0e-3f );

	// 3D. Portal openness attenuation: closing cavern doorway attenuates exterior soundscape cleanly!
	const float opennessSteps[4] = { 1.0f, 0.5f, 0.1f, 0.0f };
	float prevExtGain = 2.0f;
	float prevOcclusion = -1.0f;
	for ( float open01 : opennessSteps ) {
		CHECK( dir.setEnvironmentZonePortalOpenness( cavernIdx, open01 ) );
		const ResolvedEnvironmentZoneState st = dir.resolveEnvironmentZoneSingleCpu( makeNoonDryQuery( 40.0f, 0.0f, 0.0f ) );
		const float expectedEffOpen = ( open01 <= 0.0f ) ? 0.0f : std::pow( open01, baseCfg.zoneVolumes.portalAttenuationSlope );
		CHECK_NEAR( st.portalOcclusion01, 1.0f - expectedEffOpen, 1.0e-4f );
		CHECK_NEAR( st.exteriorSoundscapeGain01, expectedEffOpen, 1.0e-4f );
		CHECK( st.exteriorSoundscapeGain01 < prevExtGain );
		CHECK( st.portalOcclusion01 > prevOcclusion );
		prevExtGain = st.exteriorSoundscapeGain01;
		prevOcclusion = st.portalOcclusion01;
	}
	CHECK_NEAR( prevExtGain, 0.0f, 1.0e-5f );
	CHECK_NEAR( prevOcclusion, 1.0f, 1.0e-5f );

	// 3E. Sphere & Cylinder SDF shapes + equal-priority Forest/Bog blend.
	const ResolvedEnvironmentZoneState stShrine = dir.resolveEnvironmentZoneSingleCpu( makeNoonDryQuery( 0.0f, 120.0f, 0.0f ) );
	CHECK( stShrine.primarySoundscapeId == kSoundShrine );
	CHECK_NEAR( stShrine.reverbRt60Sec, 1.85f, 1.0e-4f );

	const ResolvedEnvironmentZoneState stBogOverlap = dir.resolveEnvironmentZoneSingleCpu( makeNoonDryQuery( -195.0f, 0.0f, 0.0f ) );
	CHECK( stBogOverlap.activeZoneCount == 2u );
	CHECK_NEAR( stBogOverlap.reverbRt60Sec, 0.5f * ( 0.65f + 1.25f ), 1.0e-3f );
	CHECK( stBogOverlap.soundscapeBlend01 > 0.4f );

	// 3F. Regression (v1_codex #10): Equal-priority soundscape aggregation MUST sum by soundscapeId
	//     BEFORE picking top two, independent of insertion order ([1,2,3,3] vs [3,3,1,2] -> always (3,1))!
	{
		const uint32_t orders[3][4] = {
			{ 1u, 2u, 3u, 3u },
			{ 3u, 3u, 1u, 2u },
			{ 2u, 3u, 1u, 3u },
		};
		for ( uint32_t perm = 0u; perm < 3u; ++perm ) {
			OpenWorldCraftingDirector ordDir( baseCfg );
			for ( uint32_t k = 0u; k < 4u; ++k ) {
				CHECK( ordDir.registerEnvironmentZone( makeEnvironmentZone(
						   100u + k, kZoneSphere, biome_detail::makeVec3( 0.0f, 0.0f, 0.0f ),
						   biome_detail::makeVec3( 30.0f, 30.0f, 30.0f ), 5.0f, 10, orders[perm][k], 1.0f, 0.3f,
						   biome_detail::makeVec3( 0.5f, 0.5f, 0.5f ) ) ) != kOwInvalidIndex );
			}
			const ResolvedEnvironmentZoneState st =
				ordDir.resolveEnvironmentZoneSingleCpu( makeNoonDryQuery( 0.0f, 0.0f, 0.0f ) );
			CHECK( st.activeZoneCount == 4u );
			CHECK( st.primarySoundscapeId == 3u );
			CHECK( st.secondarySoundscapeId == 1u );
			CHECK_NEAR( st.primaryWeight01, 2.0f / 3.0f, 1.0e-4f );
			CHECK_NEAR( st.soundscapeBlend01, 1.0f / 3.0f, 1.0e-4f );
		}
	}

	std::printf( "[PASS] Suite 3: Cavern priority override RT60 %.2f->%.2fs (mid=%.2fs, maxStep=%.4fs zero-pop) | "
				 "Portal 1.0->0.0 extGain 1.0->%.3f | Sphere+Cylinder SDF verified\n",
				 stForest.reverbRt60Sec, stCavern.reverbRt60Sec, stMid.reverbRt60Sec, maxRt60Step, prevExtGain );
}

// ============================================================================
// SUITE 4: Live Metal 3.1 GPU Compute + CPU <-> GPU Parity (< 1e-4) +
//          VRAM < 8 MiB Audit + 0 Steady-State Allocations + 0 NaN/Inf
// ============================================================================
void suite4MetalGpuParityZeroAllocAndNaNAudit( const OpenWorldCraftingConfig& baseCfg ) {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		CHECK( gpu != nil );
		if ( gpu == nil ) {
			return;
		}
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		CHECK( queue != nil );

		const auto root = engine::core::detail::discoverConfigRoot( {} );
		const auto headerPath = root / "Engine" / "World" / "OpenWorld" /
								"BiomeComposerVistaDirectorAndZoneVolumes.h";
		const auto metalPath = root / "Engine" / "World" / "OpenWorld" /
							   "BiomeComposerVistaDirectorAndZoneVolumes.metal";
		const std::string mergedSrc = loadMergedMetalSource(
			headerPath, metalPath, "#include \"BiomeComposerVistaDirectorAndZoneVolumes.h\"" );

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
			OpenWorldCraftingConfig disCfg = baseCfg;
			disCfg.enabled = false;
			OpenWorldCraftingGpuEngine disGpu;
			disGpu.init( gpu, queue, lib, disCfg );
			CHECK( !disGpu.isEnabled() );
			CHECK( disGpu.vramBytesAllocated() == 0ull );
		}

		// Enabled GPU engine VRAM audit (< 8 MiB).
		OpenWorldCraftingGpuEngine gpuEng;
		gpuEng.init( gpu, queue, lib, baseCfg );
		CHECK( gpuEng.isEnabled() );
		CHECK( gpuEng.vramBytesAllocated() > 0ull );
		CHECK( gpuEng.vramBytesAllocated() < 8ull * 1024ull * 1024ull );

		// Build representative open-world scene on host.
		OpenWorldCraftingDirector host( baseCfg );
		registerStandardBiomes( host );
		CHECK( host.registerAssemblageRule(
				   makeAssemblageChild( kAssetUnderstory, 1.2f, 4.0f, 0.7f, 0.6f, 0.9f, 4u ) ) != kOwInvalidIndex );
		CHECK( host.registerAssemblageRule(
				   makeAssemblageChild( kAssetFungi, 0.5f, 2.0f, 0.85f, 0.85f, 0.85f, 3u ) ) != kOwInvalidIndex );

		// Mountainous 64x64 heightfield.
		constexpr uint32_t kHfW = 64u;
		constexpr uint32_t kHfH = 64u;
		std::vector<float> hf( size_t( kHfW ) * size_t( kHfH ), 0.0f );
		for ( uint32_t y = 0u; y < kHfH; ++y ) {
			for ( uint32_t x = 0u; x < kHfW; ++x ) {
				const float fx = float( x ) * 0.14f;
				const float fy = float( y ) * 0.11f;
				hf[y * kHfW + x] = 110.0f + 85.0f * std::sin( fx ) * std::cos( fy ) +
								   40.0f * std::sin( 0.5f * fx + 0.7f * fy );
			}
		}
		CHECK( host.setHeightfield( 0.0f, 0.0f, 25.0f, kHfW, kHfH, hf ) );

		// 8 landmarks across the world.
		for ( uint32_t l = 0u; l < 8u; ++l ) {
			const float lx = 320.0f + float( l ) * 145.0f;
			const float ly = 210.0f + float( ( l * 3u ) % 7u ) * 175.0f;
			CHECK( host.registerLandmark( makeLandmarkWeenie( 500u + l, lx, ly, 120.0f, 55.0f + float( l ) * 12.0f,
															  18.0f + float( l ) * 3.0f, 0.85f ) ) != kOwInvalidIndex );
		}

		// 6 overlapping environment zones (box, sphere, cylinder across priorities 5, 10, 20).
		CHECK( host.registerEnvironmentZone( makeEnvironmentZone(
				   1u, kZoneBox, biome_detail::makeVec3( 500.0f, 500.0f, 100.0f ),
				   biome_detail::makeVec3( 600.0f, 600.0f, 250.0f ), 40.0f, 5, 10u, 0.55f, 0.18f,
				   biome_detail::makeVec3( 0.62f, 0.76f, 0.84f ), 0.05f, 1.02f, 80.0f, 1.0f ) ) != kOwInvalidIndex );
		CHECK( host.registerEnvironmentZone( makeEnvironmentZone(
				   2u, kZoneSphere, biome_detail::makeVec3( 420.0f, 380.0f, 120.0f ),
				   biome_detail::makeVec3( 95.0f, 95.0f, 95.0f ), 25.0f, 10, 20u, 1.35f, 0.45f,
				   biome_detail::makeVec3( 0.45f, 0.65f, 0.50f ), -0.25f, 1.12f, -150.0f, 0.85f ) ) != kOwInvalidIndex );
		CHECK( host.registerEnvironmentZone( makeEnvironmentZone(
				   3u, kZoneBox, biome_detail::makeVec3( 440.0f, 400.0f, 115.0f ),
				   biome_detail::makeVec3( 35.0f, 25.0f, 20.0f ), 12.0f, 20, 30u, 3.60f, 0.86f,
				   biome_detail::makeVec3( 0.15f, 0.21f, 0.35f ), -1.35f, 0.75f, -950.0f, 0.22f,
				   kZoneFlagActive | kZoneFlagInteriorPortal | kZoneFlagWeatherSheltered, 0.92f, 0.35f ) ) !=
			   kOwInvalidIndex );
		CHECK( host.registerEnvironmentZone( makeEnvironmentZone(
				   4u, kZoneCylinder, biome_detail::makeVec3( 640.0f, 520.0f, 110.0f ),
				   biome_detail::makeVec3( 65.0f, 65.0f, 45.0f ), 18.0f, 10, 25u, 1.65f, 0.50f,
				   biome_detail::makeVec3( 0.52f, 0.58f, 0.46f ), -0.10f, 0.92f, -220.0f, 0.90f ) ) != kOwInvalidIndex );

		// Register encounter beats for zero-alloc audit check.
		for ( uint32_t b = 0u; b < 6u; ++b ) {
			EncounterBeatRecord beat{};
			beat.worldPosM = biome_detail::makeVec3( float( b ) * 130.0f, 100.0f, 100.0f );
			beat.threatIntensity01 = 0.55f;
			beat.engagementRadiusM = 20.0f;
			beat.encounterId = b + 1u;
			CHECK( host.registerEncounterBeat( beat ) != kOwInvalidIndex );
		}

		// Prepare input batches & pre-allocate CPU parity buffers BEFORE zero-alloc steady-state probe.
		constexpr uint32_t kBiomeN = 1024u;
		std::vector<BiomeTerrainSampleGpu> biomeSamples( kBiomeN );
		for ( uint32_t i = 0u; i < kBiomeN; ++i ) {
			const float u = float( i ) / float( kBiomeN - 1u );
			biomeSamples[i].worldPosM = biome_detail::makeVec3( float( i % 32u ) * 37.3f, float( i / 32u ) * 39.1f,
															 20.0f + 2450.0f * u );
			biomeSamples[i].slopeRad = 0.04f + 0.95f * std::fabs( std::sin( float( i ) * 0.31f ) );
			biomeSamples[i].aspectRad = float( i ) * 0.19f;
			biomeSamples[i].curvature = 0.6f * std::cos( float( i ) * 0.23f );
			biomeSamples[i].temperatureK = 294.0f - 34.0f * u;
			biomeSamples[i].precipMmYr = 420.0f + 1650.0f * ( 0.5f + 0.5f * std::sin( float( i ) * 0.17f ) );
			biomeSamples[i].soilDepthM = 0.04f + 1.15f * ( 1.0f - u );
			biomeSamples[i].waterDistM = ( i % 5u == 0u ) ? ( 5.0f + float( i % 37u ) ) : ( 90.0f + float( i % 250u ) );
			biomeSamples[i].roadDistM = ( i % 11u == 0u ) ? ( 1.0f + float( i % 7u ) ) : ( 45.0f + float( i % 120u ) );
		}

		constexpr uint32_t kObsN = 16u;
		std::vector<VistaObserverQueryGpu> vistaObs( kObsN );
		for ( uint32_t o = 0u; o < kObsN; ++o ) {
			const float ang = float( o ) * 0.39f;
			vistaObs[o].observerPosM = biome_detail::makeVec3( 140.0f + float( o ) * 55.0f, 180.0f + float( o % 4u ) * 210.0f,
															135.0f + float( o % 3u ) * 30.0f );
			vistaObs[o].viewForward = biome_detail::makeVec3( std::cos( ang ), std::sin( ang ), 0.04f );
			vistaObs[o].vFovRad = 60.0f * kOwDegToRad;
			vistaObs[o].aspectRatio = 16.0f / 9.0f;
			vistaObs[o].observerId = o;
			vistaObs[o].atmosphericVisRangeM = 3200.0f;
		}

		constexpr uint32_t kZoneQueryN = 512u;
		std::vector<EnvironmentZoneQueryGpu> zoneQueries( kZoneQueryN );
		for ( uint32_t q = 0u; q < kZoneQueryN; ++q ) {
			const float fq = float( q ) / float( kZoneQueryN - 1u );
			zoneQueries[q].worldPosM =
				biome_detail::makeVec3( 260.0f + 460.0f * fq, 310.0f + 260.0f * std::sin( fq * 7.3f ),
									 105.0f + 25.0f * std::cos( fq * 5.1f ) );
			zoneQueries[q].timeOfDay01 = 0.1f + 0.8f * fq;
			zoneQueries[q].weatherIntensity01 = 0.5f + 0.5f * std::sin( fq * 11.0f );
			zoneQueries[q].exteriorAmbientGain01 = 1.0f;
			zoneQueries[q].listenerId = q;
		}

		std::vector<ParentCanopyNode> canopy( 4u );
		for ( uint32_t t = 0u; t < 4u; ++t ) {
			canopy[t].worldPosM = biome_detail::makeVec3( 50.0f + float( t ) * 25.0f, 50.0f, 200.0f );
			canopy[t].stableSeed = 501u + t;
		}
		std::vector<VignetteTerrainSite> vigSites( 4u );
		for ( uint32_t v = 0u; v < 4u; ++v ) {
			vigSites[v].worldPosM = biome_detail::makeVec3( 100.0f + float( v ) * 120.0f, 100.0f, 80.0f );
			vigSites[v].waterDistM = 12.0f;
			vigSites[v].shelter01 = 0.80f;
			vigSites[v].slopeRad = 0.08f;
		}

		std::vector<BiomeResolveResultGpu> cpuBiomes( kBiomeN );
		std::vector<VistaSightlineResultGpu> cpuVistas( kObsN * host.landmarks().size() );
		std::vector<ResolvedEnvironmentZoneState> cpuZones( kZoneQueryN );

		// Zero steady-state heap allocation proof across ALL host solvers!
		uint64_t steadyAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			host.resolveBiomeGridCpu( biomeSamples, cpuBiomes );
			(void)host.generateAssemblagesCpu( canopy );
			(void)host.placeVignettesCpu( vigSites );
			host.evalVistaSightlinesCpu( vistaObs, cpuVistas );
			(void)host.generateWayfindingCuesCpu(
				vistaObs[0], std::span<const VistaSightlineResultGpu>( cpuVistas.data(), host.landmarks().size() ) );
			(void)host.auditRegisteredEncounterPacingCpu();
			host.resolveEnvironmentZonesCpu( zoneQueries, cpuZones );
			steadyAllocs = probe.allocations();
		}
		CHECK( steadyAllocs == 0ull );

		// Upload host state & dispatch all 3 live Metal 3.1 compute kernels!
		gpuEng.uploadFromHost( host );
		const double msBiome = gpuEng.dispatchBiomeGrid( host.buildBiomeUniforms( kBiomeN ), biomeSamples );
		const double msVista = gpuEng.dispatchVistaSightlines( host.buildVistaUniforms( kObsN ), vistaObs );
		const double msZones =
			gpuEng.dispatchEnvironmentZonesBatch( host.buildZoneUniforms( kZoneQueryN ), zoneQueries );

		// 1. Verify openWorldResolveBiomeGrid CPU <-> GPU parity & 0 NaN/Inf.
		const auto gpuBiomes = gpuEng.biomeResultsSpan();
		CHECK( gpuBiomes.size() == cpuBiomes.size() );
		float maxBiomeErr = 0.0f;
		for ( size_t i = 0u; i < cpuBiomes.size(); ++i ) {
			const auto& c = cpuBiomes[i];
			const auto& g = gpuBiomes[i];
			CHECK( std::isfinite( g.primaryWeight01 ) && std::isfinite( g.secondaryWeight01 ) &&
				   std::isfinite( g.ecotoneBlend01 ) && std::isfinite( g.soilFertility01 ) &&
				   std::isfinite( g.roadExclusionMask01 ) );
			if ( std::fabs( c.primaryWeight01 - c.secondaryWeight01 ) > 1.0e-3f ) {
				CHECK( c.primaryBiomeId == g.primaryBiomeId );
				CHECK( c.secondaryBiomeId == g.secondaryBiomeId );
			}
			if ( std::fabs( c.ecotoneBlend01 - baseCfg.biomeComposer.ecotoneBlendThreshold01 ) > 1.0e-3f &&
				 std::fabs( c.roadExclusionMask01 - 0.05f ) > 1.0e-3f ) {
				CHECK( c.flags == g.flags );
			}
			maxBiomeErr = std::max( maxBiomeErr, std::fabs( c.primaryWeight01 - g.primaryWeight01 ) );
			maxBiomeErr = std::max( maxBiomeErr, std::fabs( c.secondaryWeight01 - g.secondaryWeight01 ) );
			maxBiomeErr = std::max( maxBiomeErr, std::fabs( c.ecotoneBlend01 - g.ecotoneBlend01 ) );
			maxBiomeErr = std::max( maxBiomeErr, std::fabs( c.soilFertility01 - g.soilFertility01 ) );
			maxBiomeErr = std::max( maxBiomeErr, std::fabs( c.roadExclusionMask01 - g.roadExclusionMask01 ) );
		}
		CHECK( maxBiomeErr < 1.0e-4f );

		// 2. Verify openWorldEvalVistaSightlines CPU <-> GPU parity & 0 NaN/Inf.
		const auto gpuVistas = gpuEng.vistaResultsSpan();
		CHECK( gpuVistas.size() == cpuVistas.size() );
		float maxVistaErr = 0.0f;
		uint32_t visiblePairs = 0u;
		for ( size_t i = 0u; i < cpuVistas.size(); ++i ) {
			const auto& c = cpuVistas[i];
			const auto& g = gpuVistas[i];
			CHECK( std::isfinite( g.unobstructed01 ) && std::isfinite( g.skySilhouetteContrast01 ) &&
				   std::isfinite( g.goldenRatioFramingScore01 ) && std::isfinite( g.angularHeightDeg ) &&
				   std::isfinite( g.distanceM ) && std::isfinite( g.occlusionHeightM ) );
			CHECK( c.landmarkId == g.landmarkId );
			if ( std::fabs( c.unobstructed01 ) > 1.0e-3f &&
				 std::fabs( c.skySilhouetteContrast01 - 0.5f ) > 2.0e-2f ) {
				CHECK( ( c.flags & ( kVistaFlagVisible | kVistaFlagInFrustum | kVistaFlagOutOfRange ) ) ==
					   ( g.flags & ( kVistaFlagVisible | kVistaFlagInFrustum | kVistaFlagOutOfRange ) ) );
			}
			if ( g.unobstructed01 > 0.5f ) {
				++visiblePairs;
			}
			maxVistaErr = std::max( maxVistaErr, std::fabs( c.unobstructed01 - g.unobstructed01 ) );
			maxVistaErr =
				std::max( maxVistaErr, std::fabs( c.skySilhouetteContrast01 - g.skySilhouetteContrast01 ) );
			maxVistaErr =
				std::max( maxVistaErr, std::fabs( c.goldenRatioFramingScore01 - g.goldenRatioFramingScore01 ) );
			maxVistaErr = std::max( maxVistaErr, relDiff( c.angularHeightDeg, g.angularHeightDeg ) );
			maxVistaErr = std::max( maxVistaErr, relDiff( c.distanceM, g.distanceM ) );
			maxVistaErr = std::max( maxVistaErr, relDiff( c.occlusionHeightM, g.occlusionHeightM ) );
		}
		CHECK( visiblePairs > 0u );
		CHECK( maxVistaErr < 1.0e-4f );

		// 3. Verify openWorldResolveEnvironmentZonesBatch CPU <-> GPU parity & 0 NaN/Inf.
		const auto gpuZones = gpuEng.zoneStatesSpan();
		CHECK( gpuZones.size() == cpuZones.size() );
		float maxZoneErr = 0.0f;
		for ( size_t i = 0u; i < cpuZones.size(); ++i ) {
			const auto& c = cpuZones[i];
			const auto& g = gpuZones[i];
			CHECK( std::isfinite( g.soundscapeBlend01 ) && std::isfinite( g.reverbRt60Sec ) &&
				   std::isfinite( g.reverbWet01 ) && std::isfinite( g.fogTintRgb.x ) &&
				   std::isfinite( g.fogTintRgb.y ) && std::isfinite( g.fogTintRgb.z ) &&
				   std::isfinite( g.exposureBiasEv ) && std::isfinite( g.saturationScale ) &&
				   std::isfinite( g.temperatureShiftK ) && std::isfinite( g.portalOcclusion01 ) &&
				   std::isfinite( g.exteriorSoundscapeGain01 ) && std::isfinite( g.primaryWeight01 ) );
			CHECK( c.activeZoneCount == g.activeZoneCount );
			if ( std::fabs( c.primaryWeight01 - c.soundscapeBlend01 ) > 1.0e-3f ) {
				CHECK( c.primarySoundscapeId == g.primarySoundscapeId );
				CHECK( c.secondarySoundscapeId == g.secondarySoundscapeId );
			}
			if ( std::fabs( c.portalOcclusion01 - 0.05f ) > 1.0e-3f ) {
				CHECK( c.flags == g.flags );
			}
			maxZoneErr = std::max( maxZoneErr, std::fabs( c.soundscapeBlend01 - g.soundscapeBlend01 ) );
			maxZoneErr = std::max( maxZoneErr, relDiff( c.reverbRt60Sec, g.reverbRt60Sec ) );
			maxZoneErr = std::max( maxZoneErr, std::fabs( c.reverbWet01 - g.reverbWet01 ) );
			maxZoneErr = std::max( maxZoneErr, std::fabs( c.fogTintRgb.x - g.fogTintRgb.x ) );
			maxZoneErr = std::max( maxZoneErr, std::fabs( c.fogTintRgb.y - g.fogTintRgb.y ) );
			maxZoneErr = std::max( maxZoneErr, std::fabs( c.fogTintRgb.z - g.fogTintRgb.z ) );
			maxZoneErr = std::max( maxZoneErr, std::fabs( c.exposureBiasEv - g.exposureBiasEv ) );
			maxZoneErr = std::max( maxZoneErr, std::fabs( c.saturationScale - g.saturationScale ) );
			maxZoneErr = std::max( maxZoneErr, relDiff( c.temperatureShiftK, g.temperatureShiftK ) );
			maxZoneErr = std::max( maxZoneErr, std::fabs( c.portalOcclusion01 - g.portalOcclusion01 ) );
			maxZoneErr = std::max( maxZoneErr,
								   std::fabs( c.exteriorSoundscapeGain01 - g.exteriorSoundscapeGain01 ) );
			maxZoneErr = std::max( maxZoneErr, std::fabs( c.primaryWeight01 - g.primaryWeight01 ) );
		}
		CHECK( maxZoneErr < 1.0e-4f );

		std::printf( "[PASS] Suite 4: Metal 3.1 GPU (%s) VRAM=%.2f KiB (< 8 MiB) | 0 steady-state allocs | "
					 "parity maxErr: biome=%.2e (%.3fms), vista=%.2e (%.3fms), zones=%.2e (%.3fms)\n",
					 gpu.name.UTF8String, double( gpuEng.vramBytesAllocated() ) / 1024.0, maxBiomeErr, msBiome,
					 maxVistaErr, msVista, maxZoneErr, msZones );
	}
}

} // namespace

int main() {
	try {
		OpenWorldCraftingConfig baseCfg{};
		suite0AbiConfigOverridesAndDisabled( baseCfg );
		suite1BiomeEcotonesAssemblagesAndVignettes( baseCfg );
		suite2VistaSightlinesWayfindingAndPacing( baseCfg );
		suite3PriorityBlendedEnvironmentZoneVolumes( baseCfg );
		suite4MetalGpuParityZeroAllocAndNaNAudit( baseCfg );
	} catch ( const std::exception& ex ) {
		std::cerr << "[EXCEPTION] " << ex.what() << "\n";
		return 1;
	}

	if ( gFailures != 0 ) {
		std::cerr << "[FAIL] BiomeComposerVistaDirectorAndZoneVolumesTest failed with " << gFailures
				  << " failure(s).\n";
		return 1;
	}
	std::cout << "[ALL PASS] BiomeComposerVistaDirectorAndZoneVolumesTest (Suites 0-4) passed with 0 failures!\n";
	return 0;
}
