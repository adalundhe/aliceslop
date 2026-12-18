// Comprehensive Verification Suite for DX Lane 3 (Pillars #5 & #6):
//   - OrraMetal/Engine/Core/Diagnostics/ConfigProvenanceAndWiringAuditor.h
//   - OrraMetal/Engine/Core/Diagnostics/ConfigProvenanceAndWiringAuditor.hpp
//   - OrraMetal/Engine/Config/Core/Diagnostics/config_provenance_and_wiring_auditor_config.json
//
// Verifies:
//   Suite 0: POD ABI, strict Engine-only config load, upward overrides, negative controls,
//            and zero-allocation disabled fast paths.
//   Suite 1: 6-layer config provenance precedence ladder, explainKey() human/JSON output,
//            zero-alloc markKeyConsumed(), unread-key canary detection, and capacity limits.
//   Suite 2: TransactionalConfigReloader<T> staging, exact ConfigFieldDiff, fail-loudly
//            rejection with file:line:col (unknown key, range violation, NaN, syntax error,
//            custom invariant) leaving live snapshot & ConfigRegistry untouched, and bit-exact
//            generation rollback + history eviction.
//   Suite 3: LiveWiringAuditor planting ALL 6 silent-disconnect defect classes (OrphanedProducer,
//            StarvedConsumer, UnarbitratedWriteConflict, SiUnitMismatch, UndampedFeedbackCycle
//            with loop gain 1.35 & exact ordered cycle path, UnreadConfigKey), clean acyclic +
//            damped-cycle negative control (0 false positives), and live PhysicalFieldBus ingestion.
//   Suite 4: WiringGraphExporter Mermaid flowchart LR (strictly quoted labels, 0 HTML tags,
//            0 semicolons), Graphviz DOT, and strict RFC 8259 JSON export validation.

#import <Foundation/Foundation.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Diagnostics/ConfigProvenanceAndWiringAuditor.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <new>
#include <optional>
#include <simd/simd.h>
#include <sstream>
#include <string>
#include <string_view>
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
	if ( posix_memalign( &p, effAlign, req ) != 0 || p == nullptr ) {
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
using namespace engine::core::diagnostics;
using namespace engine::core::fields;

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

// Compile-time ABI / POD & 6-layer precedence invariants
static_assert( std::is_trivially_copyable_v<ProvenanceStatsPod> );
static_assert( std::is_trivially_copyable_v<WiringAuditSummaryPod> );
static_assert( std::is_trivially_copyable_v<PhysicalFieldBusIngestionSummaryPod> );
static_assert( configProvenanceLayerRank( ConfigProvenanceLayer::EngineBase ) <
			   configProvenanceLayerRank( ConfigProvenanceLayer::PresetStack ) );
static_assert( configProvenanceLayerRank( ConfigProvenanceLayer::PresetStack ) <
			   configProvenanceLayerRank( ConfigProvenanceLayer::Environment ) );
static_assert( configProvenanceLayerRank( ConfigProvenanceLayer::Environment ) <
			   configProvenanceLayerRank( ConfigProvenanceLayer::RegisteredSearchRoot ) );
static_assert( configProvenanceLayerRank( ConfigProvenanceLayer::RegisteredSearchRoot ) <
			   configProvenanceLayerRank( ConfigProvenanceLayer::GameSparseOverride ) );
static_assert( configProvenanceLayerRank( ConfigProvenanceLayer::GameSparseOverride ) <
			   configProvenanceLayerRank( ConfigProvenanceLayer::ProgrammaticRuntimeOverride ) );
static_assert( BootstrappableConfig<ConfigProvenanceAndWiringAuditorConfig> );

// Trivially-copyable synthetic engine subsystem schema for transactional hot-reload tests.
struct SyntheticDenoiserConfig {
	uint32_t schemaVersion = 1u;
	uint32_t vramBudgetMib = 16u;
	uint32_t minBudgetMib = 8u;
	uint32_t maxBudgetMib = 64u;
	double gainScale = 0.75;
	bool temporalClamp = true;
	uint8_t pad[7]{};

	[[nodiscard]] bool operator==( const SyntheticDenoiserConfig& ) const noexcept = default;

	[[nodiscard]] static ConfigResult<SyntheticDenoiserConfig> fromConfig( const ConfigObject& obj,
																		   std::string_view filePath ) {
		ConfigReader r( obj, filePath );
		SyntheticDenoiserConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.vramBudgetMib = r.requireUint( "vram_budget_mib", 1u, 1024u );
		cfg.minBudgetMib = r.requireUint( "min_budget_mib", 1u, 512u );
		cfg.maxBudgetMib = r.requireUint( "max_budget_mib", 2u, 2048u );
		cfg.gainScale = r.requireDouble( "gain_scale", 0.01, 10.0 );
		cfg.temporalClamp = r.requireBool( "temporal_clamp" );
		if ( auto st = r.finishStrict(); !st ) {
			return configErr<SyntheticDenoiserConfig>( std::move( st ).error() );
		}
		return configOk<SyntheticDenoiserConfig>( cfg );
	}
};
static_assert( std::is_trivially_copyable_v<SyntheticDenoiserConfig> );
static_assert( sizeof( SyntheticDenoiserConfig ) == 32u );

bool dummyVelocityProducer( void*, simd_float3, VelocityPressureSample& outSample ) noexcept {
	outSample.velX = 2.0f;
	outSample.mediumFlags = kMediumGas;
	return true;
}

bool dummySurfaceLiquidProducer( void*, simd_float3, SurfaceLiquidSample& outSample ) noexcept {
	outSample.filmThicknessMm = 0.25f;
	outSample.poreSaturation01 = 0.35f;
	outSample.primarySpeciesId = kLiquidSpeciesFreshWater;
	return true;
}

bool dummyThermalProducer( void*, simd_float3, ThermalSample& outSample ) noexcept {
	outSample.temperatureK = 295.0f;
	return true;
}

// ============================================================================
// Suite 0: Strict Engine Config Load + Negative Controls + Zero-Cost Disabled Path
// ============================================================================
ConfigProvenanceAndWiringAuditorConfig testSuite0StrictConfigAndDisabledPath() {
	constexpr std::string_view kModulePath = "Core/Diagnostics/ConfigProvenanceAndWiringAuditor";

	ConfigRegistry reg{};
	const auto loadedPtr = ConfigProvenanceAndWiringAuditorConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( loadedPtr ) );
	if ( !loadedPtr ) {
		std::cerr << "Engine config load failed: " << loadedPtr.error().format() << "\n";
		return ConfigProvenanceAndWiringAuditorConfig{};
	}
	const ConfigProvenanceAndWiringAuditorConfig cfg = *loadedPtr.value();
	CHECK( cfg.isValid() );
	CHECK( cfg.schemaVersion == 1u );
	CHECK( cfg.enabled );
	CHECK( cfg.maxProvenanceEntries == 16384u );
	CHECK( cfg.maxHistoryGenerations == 64u );
	CHECK( cfg.maxWiringNodes == 4096u );
	CHECK( cfg.maxWiringEdges == 16384u );
	CHECK( cfg.flagOrphanedProducers );
	CHECK( cfg.flagStarvedConsumers );
	CHECK( cfg.flagUnreadConfigKeys );
	CHECK( cfg.flagUnitMismatches );
	CHECK( cfg.flagUndampedCycles );
	CHECK_NEAR( cfg.maxAllowedCycleGain, 1.0, 1e-9 );

	// Also verify universal ConfigBootstrap.hpp 1-line loader works seamlessly.
	{
		ConfigRegistry bootReg{};
		const auto bootCfg = engine::core::loadConfig<ConfigProvenanceAndWiringAuditorConfig>( bootReg );
		CHECK( static_cast<bool>( bootCfg ) );
		if ( bootCfg ) {
			CHECK( bootCfg.value() == cfg );
		}
	}

	// Upward override check (no hidden ceilings blocking higher configured budgets).
	{
		ConfigRegistry ovReg{};
		ovReg.setEngineOverrideJson(
			kModulePath,
			R"({
				"max_provenance_entries": 65536,
				"max_history_generations": 256,
				"max_wiring_nodes": 16384,
				"max_wiring_edges": 65536,
				"max_allowed_cycle_gain": 0.95
			})" );
		const auto ovRes = ConfigProvenanceAndWiringAuditorConfig::loadDefaultConfig( ovReg );
		CHECK( static_cast<bool>( ovRes ) );
		if ( ovRes ) {
			CHECK( ovRes.value()->maxProvenanceEntries == 65536u );
			CHECK( ovRes.value()->maxHistoryGenerations == 256u );
			CHECK( ovRes.value()->maxWiringNodes == 16384u );
			CHECK( ovRes.value()->maxWiringEdges == 65536u );
			CHECK_NEAR( ovRes.value()->maxAllowedCycleGain, 0.95, 1e-9 );
		}
	}

	// Negative controls: strict schema rejection.
	auto expectRejected = [&]( std::string_view patch, ConfigErrorCode expectedCode ) {
		ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( kModulePath, std::string( patch ) );
		const auto res = ConfigProvenanceAndWiringAuditorConfig::loadDefaultConfig( badReg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == expectedCode );
		}
	};

	expectRejected( R"({"unknown_auditor_field": true})", ConfigErrorCode::UnknownKey );
	expectRejected( R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch );
	expectRejected( R"({"max_provenance_entries": 0})", ConfigErrorCode::RangeViolation );
	expectRejected( R"({"max_history_generations": 0})", ConfigErrorCode::RangeViolation );
	expectRejected( R"({"max_wiring_nodes": 0})", ConfigErrorCode::RangeViolation );
	expectRejected( R"({"max_wiring_edges": 0})", ConfigErrorCode::RangeViolation );
	expectRejected( R"({"max_allowed_cycle_gain": 0.0})", ConfigErrorCode::RangeViolation );
	expectRejected( R"({"max_allowed_cycle_gain": -1.0})", ConfigErrorCode::RangeViolation );
	expectRejected( R"({"max_allowed_cycle_gain": NaN})", ConfigErrorCode::ParseError );
	expectRejected( R"({"enabled": "yes"})", ConfigErrorCode::TypeMismatch );

	// Missing required key negative control via loadFromMemory.
	{
		ConfigRegistry missReg{};
		const auto res = missReg.loadFromMemory<ConfigProvenanceAndWiringAuditorConfig>(
			"Engine/Core/Diagnostics/MissingKeyTest",
			R"({"schema_version": 1, "enabled": true})",
			"missing_key_test.json" );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}

	// Zero-cost disabled path verification (strict 0 heap allocations).
	{
		ConfigProvenanceAndWiringAuditorConfig disabledCfg = cfg;
		disabledCfg.enabled = false;

		ConfigProvenanceTracker tracker( disabledCfg );
		LiveWiringAuditor auditor( disabledCfg );
		auditor.attachProvenanceTracker( &tracker );
		PhysicalFieldBus bus{};
		const WiringEdgeDesc disabledEdge{
			"sim.fluid", "pfb.velocity_pressure", "vel", "m/s", "m/s", 0, 1.0, 60.0, true, false,
		};

		{
			ScopedZeroAllocProbe probe{};
			CHECK( !tracker.recordOverride( "Render/Denoiser", "vram_budget_mib",
											ConfigProvenanceLayer::EngineBase, "base.json", 3u, "16", 1u ) );
			CHECK( !tracker.markKeyConsumed( "Render/Denoiser", "vram_budget_mib" ) );
			CHECK( !auditor.registerNode( "sim.fluid", "Fluid", WiringNodeKind::Subsystem ) );
			CHECK( !auditor.registerEdge( disabledEdge ) );
			const PhysicalFieldBusIngestionSummaryPod pfbSum = auditor.ingestFromPhysicalFieldBus( bus, true );
			CHECK( pfbSum.auditorEnabled == 0u );
			CHECK( pfbSum.portNodesRegistered == 0u );
			const WiringAuditReport rep = auditor.audit();
			CHECK( rep.summary.auditorEnabled == 0u );
			CHECK( rep.healthy() );
			CHECK( rep.defects.empty() );
			CHECK( probe.allocations() == 0ull );
		}
	}

	std::cout << "[PASS] Suite 0: Strict Engine config load, upward overrides, 11 negative controls, and "
				 "0-alloc disabled path\n";
	return cfg;
}

// ============================================================================
// Suite 1: 6-Layer Config Provenance Precedence + explainKey() + Unread Canary
// ============================================================================
void testSuite1ProvenanceSixLayersAndUnreadCanary( const ConfigProvenanceAndWiringAuditorConfig& cfg ) {
	ConfigProvenanceTracker tracker( cfg );

	// 1A: Exact prompt cascade example:
	// "Render/Denoiser.vram_budget_mib = 12 (winner: ProgrammaticRuntimeOverride @ rev 4;
	//  overrode PresetStack=24, EngineBase=16)"
	CHECK( tracker.recordOverride( "Render/Denoiser", "vram_budget_mib", ConfigProvenanceLayer::EngineBase,
								   "Engine/Config/Render/denoiser_config.json", 4u, "16", 1ull ) );
	CHECK( tracker.recordOverride( "Render/Denoiser", "vram_budget_mib", ConfigProvenanceLayer::PresetStack,
								   "Presets/HighQuality/denoiser_config.json", 2u, "24", 2ull ) );
	CHECK( tracker.recordOverride( "Render/Denoiser", "vram_budget_mib",
								   ConfigProvenanceLayer::ProgrammaticRuntimeOverride,
								   "<runtime:console>", 1u, "12", 4ull ) );

	const KeyProvenanceExplanation denoiserExp = tracker.explainKey( "Render/Denoiser", "vram_budget_mib" );
	CHECK( denoiserExp.found );
	CHECK( denoiserExp.winner.layer == ConfigProvenanceLayer::ProgrammaticRuntimeOverride );
	CHECK( denoiserExp.winner.rawValue == "12" );
	CHECK( denoiserExp.winner.revision == 4ull );
	CHECK( denoiserExp.overrideChain.size() == 3u );
	CHECK( denoiserExp.overriddenEntries.size() == 2u );
	CHECK( denoiserExp.overriddenEntries[0].layer == ConfigProvenanceLayer::PresetStack );
	CHECK( denoiserExp.overriddenEntries[1].layer == ConfigProvenanceLayer::EngineBase );
	CHECK( denoiserExp.humanSummary ==
		   "Render/Denoiser.vram_budget_mib = 12 (winner: ProgrammaticRuntimeOverride @ rev 4; overrode "
		   "PresetStack=24, EngineBase=16)" );

	// Validate explanation JSON via Config.hpp's strict RFC 8259 parser.
	const auto parsedJson = parseConfigJson( denoiserExp.json, "<explain_key_json>" );
	CHECK( static_cast<bool>( parsedJson ) );
	if ( parsedJson ) {
		CHECK( parsedJson.value().isObject() );
		const ConfigObject& root = parsedJson.value().asObject();
		CHECK( root.find( "found" ) != nullptr && root.find( "found" )->asBool() );
		CHECK( root.find( "value" ) != nullptr && root.find( "value" )->asString() == "12" );
		CHECK( root.find( "winner" ) != nullptr && root.find( "winner" )->isObject() );
		const ConfigObject& winObj = root.find( "winner" )->asObject();
		CHECK( winObj.find( "layer" )->asString() == "ProgrammaticRuntimeOverride" );
		CHECK( winObj.find( "revision" )->asInt() == 4 );
		CHECK( root.find( "chain" ) != nullptr && root.find( "chain" )->asArray().size() == 3u );
	}

	// 1B: Full 6-layer precedence proof inserted DELIBERATELY OUT OF ORDER with inverted revisions!
	// Even when Environment has a higher revision (rev 99) and is inserted AFTER RegisteredSearchRoot (rev 3),
	// RegisteredSearchRoot MUST still beat Environment!
	CHECK( tracker.recordOverride( "Render/Shadows", "cascade_count",
								   ConfigProvenanceLayer::RegisteredSearchRoot, "roots/studio/shadows.json",
								   5u, "4", 3ull ) );
	CHECK( tracker.recordOverride( "Render/Shadows", "cascade_count", ConfigProvenanceLayer::Environment,
								   "ENV:ORRA_CONFIG_OVERRIDES/shadows.json", 7u, "3", 99ull ) );
	CHECK( tracker.recordOverride( "Render/Shadows", "cascade_count", ConfigProvenanceLayer::EngineBase,
								   "Engine/Config/Render/shadows_config.json", 3u, "2", 50ull ) );
	CHECK( tracker.recordOverride( "Render/Shadows", "cascade_count", ConfigProvenanceLayer::PresetStack,
								   "Presets/Cinema/shadows_config.json", 3u, "3", 60ull ) );

	{
		const KeyProvenanceExplanation midExp = tracker.explainKey( "Render/Shadows", "cascade_count" );
		CHECK( midExp.found );
		CHECK( midExp.winner.layer == ConfigProvenanceLayer::RegisteredSearchRoot );
		CHECK( midExp.winner.rawValue == "4" );
		CHECK( midExp.overrideChain.size() == 4u );
		CHECK( midExp.overrideChain[0].layer == ConfigProvenanceLayer::EngineBase );
		CHECK( midExp.overrideChain[1].layer == ConfigProvenanceLayer::PresetStack );
		CHECK( midExp.overrideChain[2].layer == ConfigProvenanceLayer::Environment );
		CHECK( midExp.overrideChain[3].layer == ConfigProvenanceLayer::RegisteredSearchRoot );
	}

	// Add GameSparseOverride (beats RegisteredSearchRoot) and then ProgrammaticRuntimeOverride (highest of all 6).
	CHECK( tracker.recordOverride( "Render/Shadows", "cascade_count", ConfigProvenanceLayer::GameSparseOverride,
								   "project_sparse/shadows_config.json", 2u, "5", 1ull ) );
	CHECK( tracker.explainKey( "Render/Shadows", "cascade_count" ).winner.layer ==
		   ConfigProvenanceLayer::GameSparseOverride );
	CHECK( tracker.explainKey( "Render/Shadows", "cascade_count" ).winner.rawValue == "5" );

	CHECK( tracker.recordOverride( "Render/Shadows", "cascade_count",
								   ConfigProvenanceLayer::ProgrammaticRuntimeOverride,
								   "<runtime:api>", 1u, "6", 1ull ) );
	{
		const KeyProvenanceExplanation fullExp = tracker.explainKey( "Render/Shadows", "cascade_count" );
		CHECK( fullExp.winner.layer == ConfigProvenanceLayer::ProgrammaticRuntimeOverride );
		CHECK( fullExp.winner.rawValue == "6" );
		CHECK( fullExp.overrideChain.size() == 6u );
		CHECK( fullExp.overrideChain[0].layer == ConfigProvenanceLayer::EngineBase );
		CHECK( fullExp.overrideChain[1].layer == ConfigProvenanceLayer::PresetStack );
		CHECK( fullExp.overrideChain[2].layer == ConfigProvenanceLayer::Environment );
		CHECK( fullExp.overrideChain[3].layer == ConfigProvenanceLayer::RegisteredSearchRoot );
		CHECK( fullExp.overrideChain[4].layer == ConfigProvenanceLayer::GameSparseOverride );
		CHECK( fullExp.overrideChain[5].layer == ConfigProvenanceLayer::ProgrammaticRuntimeOverride );
	}

	// 1C: Unread-key canary detection ("pyramid_levels"-style dead config key) + 0-alloc markKeyConsumed().
	const auto jsonRecRes = tracker.recordLayerJson(
		"Render/HiZ",
		R"({
			"schema_version": 1,
			"active_tile_size": 16,
			"pyramid_levels": 7
		})",
		ConfigProvenanceLayer::EngineBase, "Engine/Config/Render/hiz_config.json", 10ull );
	CHECK( static_cast<bool>( jsonRecRes ) );
	CHECK( jsonRecRes.value() == 2u );

	{
		ScopedZeroAllocProbe probe{};
		CHECK( tracker.markKeyConsumed( "Render/Denoiser", "vram_budget_mib" ) );
		CHECK( tracker.markKeyConsumed( "Render/Shadows", "cascade_count" ) );
		CHECK( tracker.markKeyConsumed( "Render/HiZ", "active_tile_size" ) );
		CHECK( tracker.markKeyConsumed( "Render/HiZ", "active_tile_size" ) );
		CHECK( tracker.keyReadCount( "Render/HiZ", "active_tile_size" ) == 2ull );
		CHECK( tracker.keyReadCount( "Render/HiZ", "pyramid_levels" ) == 0ull );
		CHECK( probe.allocations() == 0ull );
	}

	const auto unread = tracker.findUnreadKeys();
	CHECK( unread.size() == 1u );
	if ( unread.size() == 1u ) {
		CHECK( unread[0].modulePath == "Render/HiZ" );
		CHECK( unread[0].leafKey == "pyramid_levels" );
		CHECK( unread[0].winner.rawValue == "7" );
	}

	// Verify exportAllJson() produces strict RFC 8259 JSON.
	const auto allJsonParsed = parseConfigJson( tracker.exportAllJson(), "<provenance_export_all>" );
	CHECK( static_cast<bool>( allJsonParsed ) );

	// 1D: Capacity cap enforcement (max_provenance_entries).
	{
		ConfigProvenanceAndWiringAuditorConfig tinyCfg = cfg;
		tinyCfg.maxProvenanceEntries = 2u;
		ConfigProvenanceTracker tiny( tinyCfg );
		CHECK( tiny.recordOverride( "Mod", "k1", ConfigProvenanceLayer::EngineBase, "a", 1u, "1", 1ull ) );
		CHECK( tiny.recordOverride( "Mod", "k2", ConfigProvenanceLayer::EngineBase, "a", 2u, "2", 1ull ) );
		// Updating existing key succeeds even at cap.
		CHECK( tiny.recordOverride( "Mod", "k2", ConfigProvenanceLayer::PresetStack, "b", 2u, "20", 2ull ) );
		// Third unique key is cleanly dropped.
		CHECK( !tiny.recordOverride( "Mod", "k3", ConfigProvenanceLayer::EngineBase, "a", 3u, "3", 1ull ) );
		CHECK( tiny.stats().trackedKeyCount == 2u );
		CHECK( tiny.stats().droppedKeyCount == 1u );
	}

	std::cout << "[PASS] Suite 1: 6-layer config provenance precedence, explainKey() human/JSON, "
				 "0-alloc markKeyConsumed(), unread-key canary, and capacity cap\n";
}

// ============================================================================
// Suite 2: TransactionalConfigReloader<T> Hot-Reload, Exact Diff & Bit-Exact Rollback
// ============================================================================
void testSuite2TransactionalHotReloadAndRollback( const ConfigProvenanceAndWiringAuditorConfig& cfg ) {
	ConfigRegistry registry{};
	ConfigProvenanceTracker provenance( cfg );

	TransactionalConfigReloader<SyntheticDenoiserConfig> reloader( cfg );
	reloader.attachProvenanceTracker( &provenance, "Render/SyntheticDenoiser" );
	reloader.setInvariantValidator(
		[]( const SyntheticDenoiserConfig& cand ) -> std::optional<TransactionalInvariantFailure> {
			if ( cand.minBudgetMib >= cand.maxBudgetMib ) {
				return TransactionalInvariantFailure{
					"min_budget_mib",
					"min_budget_mib must be strictly less than max_budget_mib",
				};
			}
			if ( cand.vramBudgetMib < cand.minBudgetMib || cand.vramBudgetMib > cand.maxBudgetMib ) {
				return TransactionalInvariantFailure{
					"vram_budget_mib",
					"vram_budget_mib must lie within [min_budget_mib, max_budget_mib]",
				};
			}
			return std::nullopt;
		} );

	const std::string baseJson = R"({
  "schema_version": 1,
  "vram_budget_mib": 16,
  "min_budget_mib": 8,
  "max_budget_mib": 64,
  "gain_scale": 0.75,
  "temporal_clamp": true
})";

	const auto initRes = reloader.initializeFromJson( registry, "Engine/Render/SyntheticDenoiser", baseJson,
													  "denoiser_base.json" );
	CHECK( initRes.committed );
	CHECK( initRes.rollbackStatus == RollbackStatus::Committed );
	CHECK( initRes.activeGeneration == 1ull );
	CHECK( reloader.isInitialized() );

	const SyntheticDenoiserConfig gen1Copy = reloader.current();
	CHECK( gen1Copy.vramBudgetMib == 16u );
	CHECK_NEAR( gen1Copy.gainScale, 0.75, 1e-12 );
	CHECK( registry.tryGet<SyntheticDenoiserConfig>( "Engine/Render/SyntheticDenoiser" ) != nullptr );
	CHECK( *registry.tryGet<SyntheticDenoiserConfig>( "Engine/Render/SyntheticDenoiser" ) == gen1Copy );

	// 2A: Valid transactional hot-reload patch -> Gen 2 + exact ConfigFieldDiff.
	const auto gen2Res = reloader.stageAndCommitPatch(
		R"({
  "vram_budget_mib": 32,
  "gain_scale": 1.25
})",
		"hot_patch_gen2.json" );
	CHECK( gen2Res.committed );
	CHECK( gen2Res.rollbackStatus == RollbackStatus::Committed );
	CHECK( gen2Res.previousGeneration == 1ull );
	CHECK( gen2Res.activeGeneration == 2ull );
	CHECK( gen2Res.diff.size() == 2u );
	if ( gen2Res.diff.size() == 2u ) {
		CHECK( gen2Res.diff.changes[0].keyPath == "gain_scale" );
		CHECK( gen2Res.diff.changes[0].oldValue == "0.75" );
		CHECK( gen2Res.diff.changes[0].newValue == "1.25" );
		CHECK( gen2Res.diff.changes[1].keyPath == "vram_budget_mib" );
		CHECK( gen2Res.diff.changes[1].oldValue == "16" );
		CHECK( gen2Res.diff.changes[1].newValue == "32" );
	}
	CHECK( static_cast<bool>( parseConfigJson( gen2Res.toJson(), "<reload_result_json>" ) ) );

	const SyntheticDenoiserConfig gen2Copy = reloader.current();
	CHECK( gen2Copy.vramBudgetMib == 32u );
	CHECK_NEAR( gen2Copy.gainScale, 1.25, 1e-12 );
	CHECK( *registry.tryGet<SyntheticDenoiserConfig>( "Engine/Render/SyntheticDenoiser" ) == gen2Copy );
	const uint64_t liveRegKeyGenBeforeFaults = registry.keyGeneration( "Engine/Render/SyntheticDenoiser" );

	// 2B: Invalid patches MUST fail loudly with exact file:line:col and preserve Gen 2 bit-identically!
	auto verifyFaultPreservesGen2 = [&]( std::string_view badPatch, std::string_view badFile,
										 ConfigErrorCode expectedCode, uint32_t expectedLine ) {
		const auto res = reloader.stageAndCommitPatch( badPatch, badFile );
		CHECK( !res.committed );
		CHECK( res.rollbackStatus == RollbackStatus::PreservedLiveSnapshot );
		CHECK( res.errorCode == expectedCode );
		CHECK( res.file == badFile );
		CHECK( res.line == expectedLine );
		CHECK( res.column >= 1u );
		CHECK( !res.message.empty() );
		CHECK( res.activeGeneration == 2ull );
		CHECK( reloader.activeGeneration() == 2ull );
		CHECK( std::memcmp( &reloader.current(), &gen2Copy, sizeof( SyntheticDenoiserConfig ) ) == 0 );
		const SyntheticDenoiserConfig* livePtr =
			registry.tryGet<SyntheticDenoiserConfig>( "Engine/Render/SyntheticDenoiser" );
		CHECK( livePtr != nullptr );
		if ( livePtr != nullptr ) {
			CHECK( std::memcmp( livePtr, &gen2Copy, sizeof( SyntheticDenoiserConfig ) ) == 0 );
		}
		CHECK( registry.keyGeneration( "Engine/Render/SyntheticDenoiser" ) == liveRegKeyGenBeforeFaults );
		CHECK( static_cast<bool>( parseConfigJson( res.toJson(), "<reload_fail_json>" ) ) );
	};

	// (i) Unknown key on line 2
	verifyFaultPreservesGen2( "{\n  \"typo_budget_mib\": 48\n}", "bad_unknown.json",
							  ConfigErrorCode::UnknownKey, 2u );
	// (ii) Range violation on line 3
	verifyFaultPreservesGen2( "{\n  \"temporal_clamp\": false,\n  \"vram_budget_mib\": -5\n}",
							  "bad_range.json", ConfigErrorCode::RangeViolation, 3u );
	// (iii) Non-finite NaN on line 2
	verifyFaultPreservesGen2( "{\n  \"gain_scale\": NaN\n}", "bad_nan.json", ConfigErrorCode::ParseError, 2u );
	// (iv) Trailing comma JSON parse error on line 2
	verifyFaultPreservesGen2( "{\n  \"vram_budget_mib\": 24,\n}", "bad_syntax.json",
							  ConfigErrorCode::ParseError, 3u );
	// (v) Custom cross-field invariant violation (vram_budget_mib > max_budget_mib) on line 2
	verifyFaultPreservesGen2( "{\n  \"vram_budget_mib\": 128\n}", "bad_invariant.json",
							  ConfigErrorCode::RangeViolation, 2u );

	// 2C: Commit Gen 3, then rollbackToGeneration(1) and verify bit-identical restoration!
	const auto gen3Res = reloader.stageAndCommitPatch(
		R"({"vram_budget_mib": 48, "temporal_clamp": false})", "hot_patch_gen3.json" );
	CHECK( gen3Res.committed );
	CHECK( gen3Res.activeGeneration == 3ull );
	CHECK( reloader.current().vramBudgetMib == 48u );
	CHECK( !reloader.current().temporalClamp );

	const auto rbRes = reloader.rollbackToGeneration( 1ull );
	CHECK( rbRes.committed );
	CHECK( rbRes.rollbackStatus == RollbackStatus::RolledBack );
	CHECK( rbRes.previousGeneration == 3ull );
	CHECK( rbRes.activeGeneration == 1ull );
	CHECK( reloader.activeGeneration() == 1ull );
	CHECK( !rbRes.diff.empty() );
	CHECK( std::memcmp( &reloader.current(), &gen1Copy, sizeof( SyntheticDenoiserConfig ) ) == 0 );
	const SyntheticDenoiserConfig* restoredLivePtr =
		registry.tryGet<SyntheticDenoiserConfig>( "Engine/Render/SyntheticDenoiser" );
	CHECK( restoredLivePtr != nullptr );
	if ( restoredLivePtr != nullptr ) {
		CHECK( std::memcmp( restoredLivePtr, &gen1Copy, sizeof( SyntheticDenoiserConfig ) ) == 0 );
	}

	// Nonexistent generation rollback fails cleanly without disturbing live Gen 1.
	const auto missingRb = reloader.rollbackToGeneration( 999ull );
	CHECK( !missingRb.committed );
	CHECK( missingRb.rollbackStatus == RollbackStatus::GenerationNotFound );
	CHECK( std::memcmp( &reloader.current(), &gen1Copy, sizeof( SyntheticDenoiserConfig ) ) == 0 );

	// 2D: History capacity cap eviction test (max_history_generations = 2).
	{
		ConfigProvenanceAndWiringAuditorConfig histCfg = cfg;
		histCfg.maxHistoryGenerations = 2u;
		ConfigRegistry hReg{};
		TransactionalConfigReloader<SyntheticDenoiserConfig> hReloader( histCfg );
		CHECK( hReloader.initializeFromJson( hReg, "Engine/Render/HistCap", baseJson, "base.json" ).committed );
		CHECK( hReloader.stageAndCommitPatch( R"({"vram_budget_mib": 20})", "p2.json" ).committed );
		CHECK( hReloader.stageAndCommitPatch( R"({"vram_budget_mib": 24})", "p3.json" ).committed );
		CHECK( hReloader.historySize() == 2u );
		// Generation 1 was evicted; generation 2 and 3 remain.
		CHECK( !hReloader.rollbackToGeneration( 1ull ).committed );
		CHECK( hReloader.rollbackToGeneration( 2ull ).committed );
		CHECK( hReloader.current().vramBudgetMib == 20u );
	}

	std::cout << "[PASS] Suite 2: TransactionalConfigReloader<T> staging, exact diff, 5 fault rejections "
				 "with file:line:col, bit-exact rollback, and history eviction\n";
}

// ============================================================================
// Suite 3: LiveWiringAuditor All 6 Defect Classes + Clean Negative Control +
//          Real PhysicalFieldBus Live Ingestion
// ============================================================================
struct AuditorFixture {
	LiveWiringAuditor cleanAuditor;
	LiveWiringAuditor defectiveAuditor;
	ConfigProvenanceTracker cleanProvenance;
	ConfigProvenanceTracker defectiveProvenance;
	WiringAuditReport cleanReport;
	WiringAuditReport defectiveReport;

	explicit AuditorFixture( const ConfigProvenanceAndWiringAuditorConfig& cfg )
		: cleanAuditor( cfg ),
		  defectiveAuditor( cfg ),
		  cleanProvenance( cfg ),
		  defectiveProvenance( cfg ) {}
};

void testSuite3LiveWiringAuditorAllSixDefectsAndCleanControl(
	const ConfigProvenanceAndWiringAuditorConfig& cfg, AuditorFixture& fixture ) {
	// 3A: Clean multi-kind acyclic + damped-cycle negative control (MUST produce 0 false positives!).
	auto& cleanProv = fixture.cleanProvenance;
	CHECK( cleanProv.recordOverride( "Core/Physics", "solver_iterations", ConfigProvenanceLayer::EngineBase,
									 "physics_config.json", 4u, "8", 1ull ) );
	CHECK( cleanProv.markKeyConsumed( "Core/Physics", "solver_iterations" ) );

	auto& clean = fixture.cleanAuditor;
	clean.attachProvenanceTracker( &cleanProv );
	CHECK( clean.registerNode( "studio.physics", "PhysicsStudio", WiringNodeKind::Studio ) );
	CHECK( clean.registerNode( "cfg.physics", "PhysicsConfig", WiringNodeKind::ConfigModule ) );
	CHECK( clean.registerNode( "sim.fluid", "FluidSolver", WiringNodeKind::Subsystem ) );
	CHECK( clean.registerNode( "sim.wind", "WindField", WiringNodeKind::Subsystem ) );
	CHECK( clean.registerNode( "pfb.wind_port", "WindFieldPort", WiringNodeKind::PhysicalFieldBusPort, true,
							   /*hasExplicitArbiter=*/true ) );
	CHECK( clean.registerNode( "topic.impact", "ImpactTopic", WiringNodeKind::EventBusTopic ) );
	CHECK( clean.registerNode( "auto.exposure", "ExposureChannel", WiringNodeKind::AutomationChannel ) );
	CHECK( clean.registerNode( "render.cloth", "ClothRenderStage", WiringNodeKind::RenderStage ) );
	CHECK( clean.registerNode( "sim.damped_a", "DampedLoopA", WiringNodeKind::Subsystem ) );
	CHECK( clean.registerNode( "sim.damped_b", "DampedLoopB", WiringNodeKind::Subsystem ) );

	// Clean edges across all 7 node kinds, matching SI units, explicit arbiter on equal-priority writers.
	CHECK( clean.registerEdge(
		WiringEdgeDesc{ "cfg.physics", "studio.physics", "solver_cfg", "", "", 0, 1.0, 0.0, true, false } ) );
	CHECK( clean.registerEdge(
		WiringEdgeDesc{ "studio.physics", "sim.fluid", "step_dt", "s", "s", 0, 1.0, 60.0, true, false } ) );
	CHECK( clean.registerEdge(
		WiringEdgeDesc{ "sim.fluid", "pfb.wind_port", "wind_vel", "m/s", "", 10, 1.0, 60.0, true, false } ) );
	CHECK( clean.registerEdge(
		WiringEdgeDesc{ "sim.wind", "pfb.wind_port", "wind_vel", "m/s", "", 10, 1.0, 60.0, true, false } ) );
	CHECK( clean.registerEdge( WiringEdgeDesc{
		"pfb.wind_port", "render.cloth", "wind_vel", "m/s", "m/s", 0, 1.0, 60.0, true, false } ) );
	CHECK( clean.registerEdge(
		WiringEdgeDesc{ "sim.fluid", "topic.impact", "impact_force", "N", "", 1, 1.0, 60.0, true, false } ) );
	CHECK( clean.registerEdge(
		WiringEdgeDesc{ "topic.impact", "render.cloth", "impact_force", "N", "N", 0, 1.0, 60.0, true, false } ) );
	CHECK( clean.registerEdge(
		WiringEdgeDesc{ "studio.physics", "auto.exposure", "ev_bias", "EV", "", 0, 1.0, 60.0, true, false } ) );
	CHECK( clean.registerEdge(
		WiringEdgeDesc{ "auto.exposure", "render.cloth", "ev_bias", "EV", "EV", 0, 1.0, 60.0, true, false } ) );
	// Damped feedback cycle (gain = 0.5 * 0.5 = 0.25 < 1.0 -> MUST NOT be flagged as undamped!).
	CHECK( clean.registerEdge(
		WiringEdgeDesc{ "sim.damped_a", "sim.damped_b", "damped_ab", "N", "N", 0, 0.5, 60.0, true, false } ) );
	CHECK( clean.registerEdge(
		WiringEdgeDesc{ "sim.damped_b", "sim.damped_a", "damped_ba", "N", "N", 0, 0.5, 60.0, true, false } ) );

	fixture.cleanReport = clean.audit();
	CHECK( fixture.cleanReport.healthy() );
	CHECK( fixture.cleanReport.defects.empty() );
	CHECK( fixture.cleanReport.summary.totalDefectCount == 0u );
	CHECK( fixture.cleanReport.summary.dampedCycleCount == 1u );
	CHECK( static_cast<bool>( parseConfigJson( fixture.cleanReport.toJson(), "<clean_audit_json>" ) ) );

	// 3B: Plant EVERY SINGLE ONE of the 6 silent-disconnect defect classes!
	auto& bad = fixture.defectiveAuditor;
	auto& badProv = fixture.defectiveProvenance;

	// Defect #1: OrphanedProducer (producer writing to EventBusTopic with 0 consumers)
	CHECK( bad.registerNode( "sim.orphan_pub", "OrphanPublisher", WiringNodeKind::Subsystem ) );
	CHECK( bad.registerNode( "topic.orphan", "OrphanTopic", WiringNodeKind::EventBusTopic ) );
	CHECK( bad.registerEdge(
		WiringEdgeDesc{ "sim.orphan_pub", "topic.orphan", "unused_signal", "Pa", "", 0, 1.0, 60.0, true, false } ) );

	// Defect #2: StarvedConsumer (consumer reading PhysicalFieldBusPort with 0 active producers)
	CHECK( bad.registerNode( "pfb.starved", "StarvedThermalPort", WiringNodeKind::PhysicalFieldBusPort ) );
	CHECK( bad.registerNode( "render.starved_reader", "StarvedShader", WiringNodeKind::RenderStage ) );
	CHECK( bad.registerEdge( WiringEdgeDesc{
		"pfb.starved", "render.starved_reader", "thermal_k", "K", "K", 0, 1.0, 60.0, true, false } ) );

	// Defect #3: UnarbitratedWriteConflict (>= 2 active producers at equal priority 5, no arbiter)
	CHECK( bad.registerNode( "sim.writer_a", "CameraShakeA", WiringNodeKind::Subsystem ) );
	CHECK( bad.registerNode( "sim.writer_b", "CameraShakeB", WiringNodeKind::Subsystem ) );
	CHECK( bad.registerNode( "auto.cam_fov", "CameraFovChannel", WiringNodeKind::AutomationChannel, true,
							 /*hasExplicitArbiter=*/false ) );
	CHECK( bad.registerNode( "render.camera", "CameraStage", WiringNodeKind::RenderStage ) );
	CHECK( bad.registerEdge(
		WiringEdgeDesc{ "sim.writer_a", "auto.cam_fov", "cam_fov", "rad", "", 5, 1.0, 60.0, true, false } ) );
	CHECK( bad.registerEdge(
		WiringEdgeDesc{ "sim.writer_b", "auto.cam_fov", "cam_fov", "rad", "", 5, 1.0, 60.0, true, false } ) );
	CHECK( bad.registerEdge(
		WiringEdgeDesc{ "auto.cam_fov", "render.camera", "cam_fov", "rad", "rad", 0, 1.0, 60.0, true, false } ) );

	// Defect #4: SiUnitMismatch (producer emits "cm", consumer expects "m")
	CHECK( bad.registerNode( "sim.height_cm", "HeightCmProducer", WiringNodeKind::Subsystem ) );
	CHECK( bad.registerNode( "topic.elevation", "ElevationTopic", WiringNodeKind::EventBusTopic ) );
	CHECK( bad.registerNode( "sim.nav_m", "NavMetersConsumer", WiringNodeKind::Subsystem ) );
	CHECK( bad.registerEdge(
		WiringEdgeDesc{ "sim.height_cm", "topic.elevation", "elevation", "cm", "", 0, 1.0, 30.0, true, false } ) );
	CHECK( bad.registerEdge(
		WiringEdgeDesc{ "topic.elevation", "sim.nav_m", "elevation", "m", "m", 0, 1.0, 30.0, true, false } ) );

	// Defect #5: UndampedFeedbackCycle (3-node cycle A -> B -> C -> A with loop gain 1.5 * 0.9 * 1.0 = 1.35)
	CHECK( bad.registerNode( "cycle.a", "CycleNodeA", WiringNodeKind::Subsystem ) );
	CHECK( bad.registerNode( "cycle.b", "CycleNodeB", WiringNodeKind::Subsystem ) );
	CHECK( bad.registerNode( "cycle.c", "CycleNodeC", WiringNodeKind::Subsystem ) );
	CHECK( bad.registerEdge(
		WiringEdgeDesc{ "cycle.a", "cycle.b", "loop_ab", "m", "m", 0, 1.5, 60.0, true, false } ) );
	CHECK( bad.registerEdge(
		WiringEdgeDesc{ "cycle.b", "cycle.c", "loop_bc", "m", "m", 0, 0.9, 60.0, true, false } ) );
	CHECK( bad.registerEdge(
		WiringEdgeDesc{ "cycle.c", "cycle.a", "loop_ca", "m", "m", 0, 1.0, 60.0, true, false } ) );

	// Defect #6: UnreadConfigKey ("Render/Shadows.pyramid_levels" loaded with 0 consumers)
	CHECK( bad.registerNode( "Render/Shadows", "ShadowsConfig", WiringNodeKind::ConfigModule ) );
	CHECK( badProv.recordOverride( "Render/Shadows", "pyramid_levels", ConfigProvenanceLayer::EngineBase,
								   "Engine/Config/Render/shadows_config.json", 9u, "6", 1ull ) );
	CHECK( badProv.recordOverride( "Render/Shadows", "soft_radius_m", ConfigProvenanceLayer::EngineBase,
								   "Engine/Config/Render/shadows_config.json", 10u, "0.02", 1ull ) );
	CHECK( badProv.markKeyConsumed( "Render/Shadows", "soft_radius_m" ) );
	bad.attachProvenanceTracker( &badProv );

	fixture.defectiveReport = bad.audit();
	const auto& rep = fixture.defectiveReport;
	CHECK( !rep.healthy() );
	CHECK( rep.summary.totalDefectCount == 6u );
	CHECK( rep.summary.orphanedProducerCount == 1u );
	CHECK( rep.summary.starvedConsumerCount == 1u );
	CHECK( rep.summary.unarbitratedWriteConflictCount == 1u );
	CHECK( rep.summary.siUnitMismatchCount == 1u );
	CHECK( rep.summary.undampedFeedbackCycleCount == 1u );
	CHECK( rep.summary.unreadConfigKeyCount == 1u );

	CHECK( rep.hasDefectKind( WiringDefectKind::OrphanedProducer ) );
	CHECK( rep.hasDefectKind( WiringDefectKind::StarvedConsumer ) );
	CHECK( rep.hasDefectKind( WiringDefectKind::UnarbitratedWriteConflict ) );
	CHECK( rep.hasDefectKind( WiringDefectKind::SiUnitMismatch ) );
	CHECK( rep.hasDefectKind( WiringDefectKind::UndampedFeedbackCycle ) );
	CHECK( rep.hasDefectKind( WiringDefectKind::UnreadConfigKey ) );

	// Inspect exact SI unit mismatch & exact 3-node cycle path + 1.35 loop gain.
	bool checkedUnitDefect = false;
	bool checkedCycleDefect = false;
	bool checkedUnreadDefect = false;
	for ( const WiringDefect& d : rep.defects ) {
		if ( d.kind == WiringDefectKind::SiUnitMismatch ) {
			CHECK( d.producerUnit == "cm" );
			CHECK( d.consumerUnit == "m" );
			CHECK( d.channelName == "elevation" );
			checkedUnitDefect = true;
		} else if ( d.kind == WiringDefectKind::UndampedFeedbackCycle ) {
			CHECK_NEAR( d.measuredLoopGain, 1.35, 1e-9 );
			CHECK( d.cyclePath.size() == 4u );
			if ( d.cyclePath.size() == 4u ) {
				CHECK( d.cyclePath[0] == "cycle.a" );
				CHECK( d.cyclePath[1] == "cycle.b" );
				CHECK( d.cyclePath[2] == "cycle.c" );
				CHECK( d.cyclePath[3] == "cycle.a" );
			}
			checkedCycleDefect = true;
		} else if ( d.kind == WiringDefectKind::UnreadConfigKey ) {
			CHECK( d.channelName == "Render/Shadows.pyramid_levels" );
			checkedUnreadDefect = true;
		}
	}
	CHECK( checkedUnitDefect );
	CHECK( checkedCycleDefect );
	CHECK( checkedUnreadDefect );
	CHECK( rep.formatHumanSummary().find( "DEFECTIVE" ) != std::string::npos );
	CHECK( static_cast<bool>( parseConfigJson( rep.toJson(), "<defective_audit_json>" ) ) );

	// 3C: Direct live PhysicalFieldBus ingestion test!
	{
		ConfigRegistry pfbReg{};
		const auto pfbCfgRes = PhysicalFieldBusConfig::loadDefaultConfig( pfbReg );
		CHECK( static_cast<bool>( pfbCfgRes ) );
		if ( pfbCfgRes ) {
			PhysicalFieldBus bus{};
			bus.initialize( *pfbCfgRes.value() );
			const ProducerHandle velH = bus.velocityPressure().registerProducer( &dummyVelocityProducer, nullptr );
			const ProducerHandle surfH = bus.surfaceLiquid().registerProducer( &dummySurfaceLiquidProducer, nullptr );
			CHECK( velH != kInvalidProducerHandle );
			CHECK( surfH != kInvalidProducerHandle );

			LiveWiringAuditor pfbAuditor( cfg );
			const PhysicalFieldBusIngestionSummaryPod ingested =
				pfbAuditor.ingestFromPhysicalFieldBus( bus, /*includeBuiltInSynergyConsumers=*/true );
			CHECK( ingested.busInitialized == 1u );
			CHECK( ingested.auditorEnabled == 1u );
			CHECK( ingested.portNodesRegistered == 6u );
			CHECK( ingested.activePortCount == 6u );
			CHECK( ingested.activeProducerBindings == 2u );
			CHECK( ingested.synergyConsumerBindings == 2u );

			// Attach a consumer to thermalPhase (which currently has 0 producers -> StarvedConsumer!)
			// while velocityPressure has 1 producer & 0 consumers (-> OrphanedProducer!),
			// and surfaceLiquid has 1 producer & 2 built-in synergy consumers (-> healthy!).
			CHECK( pfbAuditor.registerChannelConsumer( "ai.weather_observer", kChannelPfbThermalPhase, "K" ) );
			const WiringAuditReport pfbRep1 = pfbAuditor.audit();
			CHECK( !pfbRep1.healthy() );
			CHECK( pfbRep1.summary.orphanedProducerCount == 1u );
			CHECK( pfbRep1.summary.starvedConsumerCount == 1u );

			// Now resolve BOTH: attach a thermal producer on the real bus & wire a velocity consumer.
			const ProducerHandle thermH = bus.thermalPhase().registerProducer( &dummyThermalProducer, nullptr );
			CHECK( thermH != kInvalidProducerHandle );

			LiveWiringAuditor pfbAuditorClean( cfg );
			(void)pfbAuditorClean.ingestFromPhysicalFieldBus( bus, /*includeBuiltInSynergyConsumers=*/true );
			CHECK( pfbAuditorClean.registerChannelConsumer( "ai.weather_observer", kChannelPfbThermalPhase, "K" ) );
			CHECK( pfbAuditorClean.registerChannelConsumer( "vfx.wind_particles", kChannelPfbVelocityPressure,
															"m/s" ) );
			const WiringAuditReport pfbRep2 = pfbAuditorClean.audit();
			CHECK( pfbRep2.healthy() );
			CHECK( pfbRep2.summary.totalDefectCount == 0u );
		}
	}

	std::cout << "[PASS] Suite 3: LiveWiringAuditor all 6 defect classes, clean acyclic + damped-cycle "
				 "negative control (0 false positives), and live PhysicalFieldBus ingestion\n";
}

// ============================================================================
// Suite 4: WiringGraphExporter Mermaid / Graphviz DOT / RFC 8259 JSON Validation
// ============================================================================
void testSuite4GraphExportersValidation( const AuditorFixture& fixture ) {
	WiringGraphExporter cleanExporter( fixture.cleanAuditor, fixture.cleanReport );
	WiringGraphExporter badExporter( fixture.defectiveAuditor, fixture.defectiveReport );

	// 4A: Mermaid flowchart LR strict syntax validation (quoted labels, 0 HTML tags, 0 semicolons).
	auto validateMermaid = [&]( const std::string& mermaid, bool expectDefects ) {
		CHECK( mermaid.rfind( "flowchart LR\n", 0u ) == 0u );
		CHECK( mermaid.find( ';' ) == std::string::npos );
		CHECK( mermaid.find( '<' ) == std::string::npos );
		CHECK( mermaid.find( "<br" ) == std::string::npos );
		CHECK( mermaid.find( "<b>" ) == std::string::npos );
		CHECK( mermaid.find( "[\"" ) != std::string::npos );
		CHECK( mermaid.find( "\"]" ) != std::string::npos );
		CHECK( mermaid.find( "classDef healthy " ) != std::string::npos );
		CHECK( mermaid.find( "classDef defect " ) != std::string::npos );
		if ( expectDefects ) {
			CHECK( mermaid.find( "DEFECT:" ) != std::string::npos );
			CHECK( mermaid.find( "-.->|\"" ) != std::string::npos );
			CHECK( mermaid.find( " defect\n" ) != std::string::npos );
		} else {
			CHECK( mermaid.find( "DEFECT:" ) == std::string::npos );
			CHECK( mermaid.find( "-->|\"" ) != std::string::npos );
			CHECK( mermaid.find( " healthy\n" ) != std::string::npos );
		}

		// Verify every node declaration line uses strictly double-quoted labels id["..."].
		std::istringstream iss( mermaid );
		std::string line;
		while ( std::getline( iss, line ) ) {
			const size_t openBracket = line.find( '[' );
			if ( openBracket != std::string::npos && line.find( "-->" ) == std::string::npos &&
				 line.find( "-.->" ) == std::string::npos ) {
				CHECK( openBracket + 1u < line.size() && line[openBracket + 1u] == '"' );
				CHECK( line.size() >= 2u && line[line.size() - 2u] == '"' && line.back() == ']' );
			}
		}
	};

	const std::string cleanMermaid = cleanExporter.exportMermaidFlowchart();
	const std::string badMermaid = badExporter.exportMermaidFlowchart();
	validateMermaid( cleanMermaid, false );
	validateMermaid( badMermaid, true );

	// 4B: Graphviz DOT validation (balanced braces, rankdir=LR, valid edges & color annotations).
	auto validateDot = [&]( const std::string& dot, bool expectDefects ) {
		CHECK( dot.rfind( "digraph OrraWiringTopology {\n", 0u ) == 0u );
		CHECK( dot.find( "rankdir=LR;" ) != std::string::npos );
		CHECK( dot.find( " -> " ) != std::string::npos );
		CHECK( dot.size() >= 2u && dot.substr( dot.size() - 2u ) == "}\n" );
		int braceBalance = 0;
		for ( const char ch : dot ) {
			if ( ch == '{' ) {
				++braceBalance;
			} else if ( ch == '}' ) {
				--braceBalance;
			}
			CHECK( braceBalance >= 0 );
		}
		CHECK( braceBalance == 0 );
		if ( expectDefects ) {
			CHECK( dot.find( "DEFECT:" ) != std::string::npos );
			CHECK( dot.find( "style=\"dashed\"" ) != std::string::npos );
		} else {
			CHECK( dot.find( "DEFECT:" ) == std::string::npos );
			CHECK( dot.find( "style=\"solid\"" ) != std::string::npos );
		}
	};

	validateDot( cleanExporter.exportGraphvizDot(), false );
	validateDot( badExporter.exportGraphvizDot(), true );

	// 4C: JSON export validation through strict RFC 8259 parser.
	const std::string cleanJson = cleanExporter.exportJson();
	const std::string badJson = badExporter.exportJson();
	const auto parsedClean = parseConfigJson( cleanJson, "<clean_graph_json>" );
	const auto parsedBad = parseConfigJson( badJson, "<bad_graph_json>" );
	CHECK( static_cast<bool>( parsedClean ) );
	CHECK( static_cast<bool>( parsedBad ) );
	if ( parsedClean && parsedClean.value().isObject() ) {
		const ConfigObject& root = parsedClean.value().asObject();
		CHECK( root.find( "schema_version" )->asInt() == 1 );
		CHECK( root.find( "healthy" )->asBool() );
		CHECK( root.find( "nodes" )->asArray().size() == fixture.cleanAuditor.nodes().size() );
		CHECK( root.find( "edges" )->asArray().size() == fixture.cleanAuditor.edges().size() );
		CHECK( root.find( "defects" )->asArray().empty() );
	}
	if ( parsedBad && parsedBad.value().isObject() ) {
		const ConfigObject& root = parsedBad.value().asObject();
		CHECK( root.find( "schema_version" )->asInt() == 1 );
		CHECK( !root.find( "healthy" )->asBool() );
		CHECK( root.find( "nodes" )->asArray().size() == fixture.defectiveAuditor.nodes().size() );
		CHECK( root.find( "edges" )->asArray().size() == fixture.defectiveAuditor.edges().size() );
		CHECK( root.find( "defects" )->asArray().size() == 6u );
	}

	// Verify static convenience overloads match instance output identically.
	CHECK( WiringGraphExporter::exportMermaidFlowchart( fixture.defectiveAuditor ) == badMermaid );
	CHECK( WiringGraphExporter::exportGraphvizDot( fixture.defectiveAuditor ) ==
		   badExporter.exportGraphvizDot() );
	CHECK( WiringGraphExporter::exportJson( fixture.defectiveAuditor ) == badJson );

	std::cout << "[PASS] Suite 4: WiringGraphExporter Mermaid (flowchart LR, quoted labels, 0 HTML/semicolons), "
				 "Graphviz DOT, and strict RFC 8259 JSON validated\n";
}

} // namespace

int main() {
	@autoreleasepool {
		const ConfigProvenanceAndWiringAuditorConfig cfg = testSuite0StrictConfigAndDisabledPath();
		testSuite1ProvenanceSixLayersAndUnreadCanary( cfg );
		testSuite2TransactionalHotReloadAndRollback( cfg );
		AuditorFixture fixture( cfg );
		testSuite3LiveWiringAuditorAllSixDefectsAndCleanControl( cfg, fixture );
		testSuite4GraphExportersValidation( fixture );

		if ( gFailures != 0 ) {
			std::cerr << "\nConfigProvenanceAndWiringAuditorTest FAILED with " << gFailures
					  << " failure(s).\n";
			return 1;
		}
		std::cout << "\nALL 5 ConfigProvenanceAndWiringAuditorTest SUITES PASSED (0 failures).\n";
		return 0;
	}
}
