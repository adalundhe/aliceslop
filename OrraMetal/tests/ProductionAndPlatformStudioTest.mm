#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/API/ProductionAndPlatformStudio.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Units.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unistd.h>
#include <variant>
#include <vector>

// ============================================================================
// Scoped Global Allocation Counter (Proves 0-Alloc Fast Paths & Disabled No-Ops)
// ============================================================================
namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0u, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }
	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	void* p = std::malloc( sz == 0u ? 1u : sz );
	if ( !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	void* p = nullptr;
	const std::size_t align = std::max<std::size_t>( static_cast<std::size_t>( al ), sizeof( void* ) );
	const std::size_t bytes = ( sz == 0u ) ? align : sz;
	if ( posix_memalign( &p, align, bytes ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " CHECK(" #cond ")\n";                    \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _va = static_cast<double>( a );                                                           \
		const double _vb = static_cast<double>( b );                                                           \
		if ( !std::isfinite( _va ) || !std::isfinite( _vb ) || std::fabs( _va - _vb ) > ( eps ) ) {            \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " CHECK_NEAR(" #a "=" << _va << ", " #b   \
					  << "=" << _vb << ", eps=" << ( eps ) << ")\n";                                           \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

struct ScopedTempDir {
	std::filesystem::path path{};

	explicit ScopedTempDir( std::string_view tag ) {
		const auto pid = static_cast<unsigned long long>( ::getpid() );
		static std::atomic<uint64_t> seq{ 0u };
		const uint64_t id = seq.fetch_add( 1u, std::memory_order_relaxed );
		path = std::filesystem::temp_directory_path() /
			   ( "orra_prod_studio_test_" + std::string( tag ) + "_" + std::to_string( pid ) + "_" +
				 std::to_string( id ) );
		std::error_code ec;
		std::filesystem::remove_all( path, ec );
		std::filesystem::create_directories( path, ec );
	}

	~ScopedTempDir() {
		if ( !path.empty() ) {
			std::error_code ec;
			std::filesystem::remove_all( path, ec );
		}
	}

	ScopedTempDir( const ScopedTempDir& ) = delete;
	ScopedTempDir& operator=( const ScopedTempDir& ) = delete;
};

bool writeBytesFile( const std::filesystem::path& p, std::span<const uint8_t> bytes ) {
	std::error_code ec;
	std::filesystem::create_directories( p.parent_path(), ec );
	std::ofstream ofs( p, std::ios::binary | std::ios::trunc );
	if ( !ofs.is_open() ) {
		return false;
	}
	if ( !bytes.empty() ) {
		ofs.write( reinterpret_cast<const char*>( bytes.data() ), static_cast<std::streamsize>( bytes.size() ) );
	}
	return ofs.good();
}

bool writeTextFile( const std::filesystem::path& p, std::string_view text ) {
	return writeBytesFile( p, std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( text.data() ),
														text.size() ) );
}

// ============================================================================
// 1. Strict Engine-Only Config Load, Overrides & Negative Controls
// ============================================================================
void testStrictConfigAndNegativeControls() {
	using namespace engine::api;
	using namespace engine::core;

	// Default load from Engine/Config/API/production_and_platform_studio_config.json
	{
		ConfigRegistry reg;
		auto cfgRes = loadConfig<ProductionAndPlatformStudioConfig>( reg );
		CHECK( static_cast<bool>( cfgRes ) );
		if ( cfgRes ) {
			const auto& cfg = cfgRes.value();
			CHECK( cfg.schemaVersion == 1u );
			CHECK( !cfg.enableOrraDagDaemonOnInit );
			CHECK( !cfg.enableAssetCookerOnInit );
			CHECK( !cfg.enableSceneEditorOnInit );
			CHECK( !cfg.enableMultiDomainGraphsOnInit );
			CHECK( !cfg.enableExtensibilityOnInit );
			CHECK( !cfg.enableDiagnosticsOnInit );
			CHECK( !cfg.enableMultiplayerServicesOnInit );
			CHECK( !cfg.enableRollbackAndCloudOnInit );
			CHECK( !cfg.enableMediaAndPlatformOnInit );
			CHECK( !cfg.enableAccessibilityAndUiOnInit );
			CHECK( !cfg.enableVectorUiOnInit );
			CHECK( !cfg.enableAdaptiveHapticsOnInit );
			CHECK( !cfg.enableInputActionsOnInit );
			CHECK( !cfg.enableUiEngineOnInit );
			CHECK( cfg.defaultEditorPeerId == 1u );
			CHECK( cfg.defaultInitialWorldId == 1u );
			CHECK( cfg.defaultDaemonPollTimeoutMs == 0u );
			CHECK( cfg.defaultHapticsRenderFrames == 16u );
			CHECK_NEAR( cfg.defaultAccessibilityScale, 1.0f, 1e-6 );
			CHECK( cfg.recordStepPerfettoZones );
			CHECK( cfg.publishMemoryCountersEachStep );
		}
	}

	// Positive programmatic override: auto-enabling Diagnostics on init leaves all other 13 slots nullptr
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "API/ProductionAndPlatformStudio",
								   R"({
										"enable_diagnostics_on_init": true,
										"default_editor_peer_id": 42,
										"default_accessibility_scale": 1.25
									})" );
		ProductionAndPlatformStudio studio;
		auto initRes = studio.initialize( reg );
		CHECK( static_cast<bool>( initRes ) );
		CHECK( studio.isInitialized() );
		CHECK( studio.config().defaultEditorPeerId == 42u );
		CHECK_NEAR( studio.config().defaultAccessibilityScale, 1.25f, 1e-6 );
		CHECK( studio.activeSubsystemCount() == 1u );
		CHECK( studio.hasDiagnostics() );
		CHECK( studio.diagnostics() != nullptr );
		CHECK( studio.perfettoDiagnostics() != nullptr );
		CHECK( studio.profiler() != nullptr );
		CHECK( studio.console() != nullptr );
		CHECK( studio.debugDraw() != nullptr );
		CHECK( !studio.hasOrraDagDaemon() );
		CHECK( !studio.hasAssetCooker() );
		CHECK( !studio.hasSceneEditor() );
		CHECK( !studio.hasUiEngine() );
	}

	// Negative control 1: Unknown key rejected strictly
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "API/ProductionAndPlatformStudio", R"({"unknown_rogue_field": true})" );
		auto cfgRes = loadConfig<ProductionAndPlatformStudioConfig>( reg );
		CHECK( !cfgRes );
		if ( !cfgRes ) {
			CHECK( cfgRes.error().code == ConfigErrorCode::UnknownKey );
		}
	}

	// Negative control 2: Range violation rejected strictly & studio.initialize fails cleanly
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "API/ProductionAndPlatformStudio",
								   R"({"default_accessibility_scale": 9.0})" );
		ProductionAndPlatformStudio studio;
		auto initRes = studio.initialize( reg );
		CHECK( !initRes );
		if ( !initRes ) {
			CHECK( initRes.error().code == StudioErrorCode::ConfigFailure );
			CHECK( initRes.error().configError.has_value() );
			if ( initRes.error().configError.has_value() ) {
				CHECK( initRes.error().configError->code == ConfigErrorCode::RangeViolation );
			}
		}
		CHECK( !studio.isInitialized() );
		CHECK( studio.activeSubsystemCount() == 0u );
	}

	// Negative control 3: Schema version mismatch
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "API/ProductionAndPlatformStudio", R"({"schema_version": 99})" );
		auto cfgRes = loadConfig<ProductionAndPlatformStudioConfig>( reg );
		CHECK( !cfgRes );
		if ( !cfgRes ) {
			CHECK( cfgRes.error().code == ConfigErrorCode::SchemaVersionMismatch );
		}
	}

	// Negative control 4: Malformed JSON parse error
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "API/ProductionAndPlatformStudio", "{not_valid_json" );
		auto cfgRes = loadConfig<ProductionAndPlatformStudioConfig>( reg );
		CHECK( !cfgRes );
		if ( !cfgRes ) {
			CHECK( cfgRes.error().code == ConfigErrorCode::ParseError );
		}
	}
}

// ============================================================================
// 2. Typed Error Taxonomy, Uninitialized Guards & Zero-Alloc Disabled No-Ops
// ============================================================================
void testErrorCodesAndDisabledGuards() {
	using namespace engine::api;
	using namespace engine::core;
	using namespace engine::units;

	ScopedTempDir tempDir( "guards" );

	// 2A. Uninitialized studio returns StudioErrorCode::NotInitialized across every entry point
	{
		ProductionAndPlatformStudio studio;
		CHECK( !studio.isInitialized() );
		CHECK( studio.activeSubsystemCount() == 0u );

		{
			ScopedZeroAllocProbe zeroAlloc;
			CHECK( studio.recordDiagnosticBreadcrumb( "render", "disabled_noop" ) == 0ull );
			auto zone = studio.scopedPerfettoZone( "DisabledZone", "studio" );
			CHECK( !zone.isActive() );
			CHECK( zeroAlloc.allocations() == 0ull );
		}

		auto eDiag = studio.enableDiagnostics();
		CHECK( !eDiag && eDiag.error().code == StudioErrorCode::NotInitialized );

		auto eDev = studio.enableDevToolsSuite();
		CHECK( !eDev && eDev.error().code == StudioErrorCode::NotInitialized );

		auto eOnline = studio.enableOnlineServicesSuite();
		CHECK( !eOnline && eOnline.error().code == StudioErrorCode::NotInitialized );

		auto eUi = studio.enablePlayerInterfaceSuite();
		CHECK( !eUi && eUi.error().code == StudioErrorCode::NotInitialized );

		auto rVal = studio.validateAssetPath( tempDir.path / "dummy.json" );
		CHECK( !rVal && rVal.error().code == StudioErrorCode::NotInitialized );

		auto rSnap = studio.exportDiagnosticsSnapshot();
		CHECK( !rSnap && rSnap.error().code == StudioErrorCode::NotInitialized );

		auto rHap = studio.triggerHapticFeedback( 0.5f );
		CHECK( !rHap && rHap.error().code == StudioErrorCode::NotInitialized );

		auto rA11y = studio.applyAccessibilityProfile( AccessibilityProfile::standard() );
		CHECK( !rA11y && rA11y.error().code == StudioErrorCode::NotInitialized );

		auto rEd = studio.applyEditorPropertyEdit( 1u, "mass", 2.0, 100u );
		CHECK( !rEd && rEd.error().code == StudioErrorCode::NotInitialized );

		engine::platform::CloudSaveRecordView emptyRec{};
		auto rCloud = studio.resolveCloudSaveConflict( nullptr, emptyRec, emptyRec );
		CHECK( !rCloud && rCloud.error().code == StudioErrorCode::NotInitialized );

		auto rAch = studio.reportPlatformAchievement( "ach_init", 1.0f );
		CHECK( !rAch && rAch.error().code == StudioErrorCode::NotInitialized );

		const auto s = studio.step( Seconds( 1.0f / 60.0f ) );
		CHECK( s.stepIndex == 0ull );
		CHECK( studio.stepCount() == 0ull );
	}

	// 2B. Initialized studio with all 14 slots disabled returns domain-specific failure codes
	{
		ConfigRegistry reg;
		ProductionAndPlatformStudio studio;
		CHECK( static_cast<bool>( studio.initialize( reg ) ) );
		CHECK( studio.activeSubsystemCount() == 0u );

		{
			ScopedZeroAllocProbe zeroAlloc;
			CHECK( studio.recordDiagnosticBreadcrumb( "physics", "still_disabled" ) == 0ull );
			auto zone = studio.scopedPerfettoZone( "StillDisabled" );
			CHECK( !zone.isActive() );
			CHECK( zeroAlloc.allocations() == 0ull );
		}

		// DiagnosticsFailure
		auto rSnap = studio.exportDiagnosticsSnapshot();
		CHECK( !rSnap && rSnap.error().code == StudioErrorCode::DiagnosticsFailure );

		// EditorFailure
		auto rEd = studio.applyEditorPropertyEdit( 10u, "exposure", 1.5, 1000u );
		CHECK( !rEd && rEd.error().code == StudioErrorCode::EditorFailure );

		// CookerFailure
		auto rVal = studio.validateAssetPath( tempDir.path / "missing.json" );
		CHECK( !rVal && rVal.error().code == StudioErrorCode::CookerFailure );

		// PlatformFailure
		engine::platform::CloudSaveRecordView rec{};
		auto rCloud = studio.resolveCloudSaveConflict( nullptr, rec, rec );
		CHECK( !rCloud && rCloud.error().code == StudioErrorCode::PlatformFailure );
		auto rAch = studio.reportPlatformAchievement( "ach_disabled", 1.0f );
		CHECK( !rAch && rAch.error().code == StudioErrorCode::PlatformFailure );

		// UiFailure
		auto rHap = studio.triggerHapticFeedback( 0.6f );
		CHECK( !rHap && rHap.error().code == StudioErrorCode::UiFailure );
		auto rA11y = studio.applyAccessibilityProfile( AccessibilityProfile::standard() );
		CHECK( !rA11y && rA11y.error().code == StudioErrorCode::UiFailure );

		// InvalidArgument validation checks
		auto badHap = studio.triggerHapticFeedback( std::numeric_limits<float>::quiet_NaN() );
		CHECK( !badHap && badHap.error().code == StudioErrorCode::InvalidArgument );

		AccessibilityProfile badProfile{};
		badProfile.uiScale = -0.5f;
		auto badA11y = studio.applyAccessibilityProfile( badProfile );
		CHECK( !badA11y && badA11y.error().code == StudioErrorCode::InvalidArgument );

		// Cooker enabled: empty path -> InvalidArgument, nonexistent file -> CookerFailure
		CHECK( static_cast<bool>( studio.enableAssetCooker() ) );
		auto emptyPathRes = studio.validateAssetPath( {} );
		CHECK( !emptyPathRes && emptyPathRes.error().code == StudioErrorCode::InvalidArgument );
		auto missingFileRes = studio.validateAssetPath( tempDir.path / "does_not_exist.orck" );
		CHECK( !missingFileRes && missingFileRes.error().code == StudioErrorCode::CookerFailure );
	}
}

// ============================================================================
// 3. Zero-Cost Opt-In, Lazy enable*(), Suite Bundles & CoreStudio Bridge
// ============================================================================
void testZeroCostOptInAndSuiteBundles() {
	using namespace engine::api;
	using namespace engine::core;

	ScopedTempDir tempWorkspace( "bundles" );

	ConfigRegistry reg;
	ProductionAndPlatformStudio studio;
	CHECK( static_cast<bool>( studio.initialize( reg ) ) );

	// Strictly 0 subsystems allocated on default initialize()
	CHECK( studio.activeSubsystemCount() == 0u );
	CHECK( !studio.hasOrraDagDaemon() && studio.orraDagDaemon() == nullptr );
	CHECK( !studio.hasAssetCooker() && studio.assetCooker() == nullptr );
	CHECK( !studio.hasSceneEditor() && studio.sceneEditor() == nullptr );
	CHECK( !studio.hasMultiDomainGraphs() && studio.multiDomainGraphs() == nullptr );
	CHECK( !studio.hasExtensibility() && studio.extensibility() == nullptr );
	CHECK( !studio.hasDiagnostics() && studio.diagnostics() == nullptr );
	CHECK( studio.perfettoDiagnostics() == nullptr && studio.profiler() == nullptr );
	CHECK( studio.console() == nullptr && studio.debugDraw() == nullptr );
	CHECK( !studio.hasMultiplayerServices() && studio.multiplayerServices() == nullptr );
	CHECK( !studio.hasRollbackAndCloud() && studio.rollbackAndCloud() == nullptr );
	CHECK( !studio.hasMediaAndPlatform() && studio.mediaAndPlatform() == nullptr );
	CHECK( !studio.hasAccessibilityAndUi() && studio.accessibilityAndUi() == nullptr );
	CHECK( !studio.hasVectorUi() && studio.vectorUi() == nullptr );
	CHECK( !studio.hasAdaptiveHaptics() && studio.adaptiveHaptics() == nullptr );
	CHECK( !studio.hasInputActions() && studio.inputActions() == nullptr );
	CHECK( !studio.hasUiEngine() && studio.uiEngine() == nullptr );

	// Bundle 1: DevToolsSuite (Diagnostics + SceneEditor + MultiDomainGraphs + OrraDagDaemon)
	auto dev1 = studio.enableDevToolsSuite( tempWorkspace.path, 7u );
	CHECK( static_cast<bool>( dev1 ) );
	CHECK( studio.activeSubsystemCount() == 4u );
	if ( dev1 ) {
		CHECK( dev1.value().diagnostics != nullptr );
		CHECK( dev1.value().sceneEditor != nullptr );
		CHECK( dev1.value().multiDomainGraphs != nullptr );
		CHECK( dev1.value().orraDagDaemon != nullptr );
		CHECK( dev1.value().orraDagDaemon->dagEngineInitialized );
		CHECK( dev1.value().orraDagDaemon->watcherDaemon.isOpen() );
	}
	// Idempotent second call returns identical handles
	auto dev2 = studio.enableDevToolsSuite( tempWorkspace.path, 7u );
	CHECK( static_cast<bool>( dev2 ) );
	if ( dev1 && dev2 ) {
		CHECK( dev1.value().diagnostics == dev2.value().diagnostics );
		CHECK( dev1.value().sceneEditor == dev2.value().sceneEditor );
		CHECK( dev1.value().multiDomainGraphs == dev2.value().multiDomainGraphs );
		CHECK( dev1.value().orraDagDaemon == dev2.value().orraDagDaemon );
	}

	// Bundle 2: OnlineServicesSuite (MultiplayerServices + RollbackAndCloud + MediaAndPlatform)
	auto online1 = studio.enableOnlineServicesSuite( 77u );
	CHECK( static_cast<bool>( online1 ) );
	CHECK( studio.activeSubsystemCount() == 7u );
	if ( online1 ) {
		CHECK( online1.value().multiplayerServices != nullptr );
		CHECK( online1.value().rollbackAndCloud != nullptr );
		CHECK( online1.value().mediaAndPlatform != nullptr );
	}
	auto online2 = studio.enableOnlineServicesSuite( 77u );
	CHECK( static_cast<bool>( online2 ) );
	if ( online1 && online2 ) {
		CHECK( online1.value().multiplayerServices == online2.value().multiplayerServices );
		CHECK( online1.value().rollbackAndCloud == online2.value().rollbackAndCloud );
		CHECK( online1.value().mediaAndPlatform == online2.value().mediaAndPlatform );
	}

	// Bundle 3: PlayerInterfaceSuite (InputActions + AdaptiveHaptics + AccessibilityAndUi + VectorUi + UiEngine)
	auto player1 = studio.enablePlayerInterfaceSuite();
	CHECK( static_cast<bool>( player1 ) );
	CHECK( studio.activeSubsystemCount() == 12u );
	if ( player1 ) {
		CHECK( player1.value().inputActions != nullptr );
		CHECK( player1.value().adaptiveHaptics != nullptr );
		CHECK( player1.value().accessibilityAndUi != nullptr );
		CHECK( player1.value().vectorUi != nullptr );
		CHECK( player1.value().uiEngine != nullptr );
	}
	auto player2 = studio.enablePlayerInterfaceSuite();
	CHECK( static_cast<bool>( player2 ) );
	if ( player1 && player2 ) {
		CHECK( player1.value().inputActions == player2.value().inputActions );
		CHECK( player1.value().adaptiveHaptics == player2.value().adaptiveHaptics );
		CHECK( player1.value().accessibilityAndUi == player2.value().accessibilityAndUi );
		CHECK( player1.value().vectorUi == player2.value().vectorUi );
		CHECK( player1.value().uiEngine == player2.value().uiEngine );
	}

	// Remaining 2 opt-in slots: AssetCooker + Extensibility -> all 14 active!
	auto cookerRes = studio.enableAssetCooker();
	auto extRes = studio.enableExtensibility();
	CHECK( static_cast<bool>( cookerRes ) && cookerRes.value() != nullptr );
	CHECK( static_cast<bool>( extRes ) && extRes.value() != nullptr );
	CHECK( studio.activeSubsystemCount() == 14u );

	// CoreStudio convenience bridge shares CoreStudio::configs()
	{
		CoreStudio core;
		CHECK( static_cast<bool>( core.initialize() ) );
		ProductionAndPlatformStudio viaCore;
		CHECK( static_cast<bool>( viaCore.initialize( core ) ) );
		CHECK( viaCore.isInitialized() );
		CHECK( viaCore.activeSubsystemCount() == 0u );
	}
}

// ============================================================================
// 4. Live End-to-End Cross-Subsystem Integration & Unified `step()`
// ============================================================================
void testLiveCrossSubsystemIntegration() {
	using namespace engine::api;
	using namespace engine::core;
	using namespace engine::units;

	ScopedTempDir tempRoot( "integration" );
	const std::filesystem::path workspaceDir = tempRoot.path / "workspace";
	const std::filesystem::path assetsDir = tempRoot.path / "assets";
	const std::filesystem::path diagExportDir = tempRoot.path / "diag_export";
	std::error_code ec;
	std::filesystem::create_directories( workspaceDir, ec );
	std::filesystem::create_directories( assetsDir, ec );

	ConfigRegistry reg;
	ProductionAndPlatformStudio studio;
	CHECK( static_cast<bool>( studio.initialize( reg ) ) );

	CHECK( static_cast<bool>( studio.enableDevToolsSuite( workspaceDir, 11u ) ) );
	CHECK( static_cast<bool>( studio.enableOnlineServicesSuite( 3u ) ) );
	CHECK( static_cast<bool>( studio.enablePlayerInterfaceSuite() ) );
	CHECK( static_cast<bool>( studio.enableAssetCooker() ) );
	CHECK( static_cast<bool>( studio.enableExtensibility() ) );
	CHECK( studio.activeSubsystemCount() == 14u );

	// ---- 4A. Diagnostics: FlightRecorder, Zero-Alloc Perfetto Spans & MemoryProfiler ----
	{
		auto* diag = studio.perfettoDiagnostics();
		CHECK( diag != nullptr && diag->isEnabled() );
		if ( diag != nullptr ) {
			{
				ScopedZeroAllocProbe zeroAlloc;
				auto zone = studio.scopedPerfettoZone( "IntegrationWork", "render" );
				CHECK( zone.isActive() );
				const uint64_t seq1 = studio.recordDiagnosticBreadcrumb( "render", "frame_begin" );
				const uint64_t seq2 = studio.recordDiagnosticBreadcrumb(
					engine::telemetry::frontier::MemoryDomainTag::kMemPhysics, "broadphase_ok" );
				CHECK( seq1 > 0ull );
				CHECK( seq2 > seq1 );
				CHECK( zeroAlloc.allocations() == 0ull );
			}

			CHECK( diag->memoryProfiler().recordAllocation(
				0x100000ull, 4096ull, 16u, engine::telemetry::frontier::MemoryDomainTag::kMemRender,
				"studio_cpu_buf", 0u, false ) );
			CHECK( diag->memoryProfiler().recordAllocation(
				0x200000ull, 16384ull, 256u, engine::telemetry::frontier::MemoryDomainTag::kMemVramBuffer,
				"studio_gpu_buf", 0u, true ) );

			auto snapRes = studio.exportDiagnosticsSnapshot( diagExportDir );
			CHECK( static_cast<bool>( snapRes ) );
			if ( snapRes ) {
				const auto& snap = snapRes.value();
				CHECK( snap.perfettoChromeTraceJson.find( "traceEvents" ) != std::string::npos );
				CHECK( snap.memoryReport.liveBytes >= 4096ull );
				CHECK( snap.memoryReport.liveAllocationCount >= 2u );
				CHECK( snap.liveVramBytes >= 16384ull );
				CHECK( snap.recentBreadcrumbs.size() >= 2u );
				CHECK( snap.totalPerfettoEvents >= 3ull );
				CHECK( snap.traceBytesWritten > 0u );
				CHECK( snap.crashBundleBytesWritten > 0ull );
				CHECK( std::filesystem::exists( snap.writtenTracePath, ec ) );
				CHECK( std::filesystem::exists( snap.writtenCrashBundlePath, ec ) );
			}
		}
	}

	// ---- 4B. SceneEditor: NestedPrefabs, Collaborative CRDT Convergence & Transactional Undo ----
	{
		auto* ed = studio.sceneEditor();
		CHECK( ed != nullptr );
		if ( ed != nullptr ) {
			using namespace engine::tools::editor;
			CHECK( ed->prefabs.createNode( 10u, "BaseProp", PrefabNodeKind::BasePrefab ) ==
				   PrefabGraphError::None );
			CHECK( ed->prefabs.setProperty( 10u, "mass_kg", PropertyValue{ 12.5 } ) == PrefabGraphError::None );
			CHECK( ed->prefabs.createNode( 11u, "VariantProp", PrefabNodeKind::VariantPrefab, 10u ) ==
				   PrefabGraphError::None );
			const auto resolved = ed->prefabs.resolveProperty( 11u, "mass_kg" );
			CHECK( resolved.has_value() );
			if ( resolved.has_value() ) {
				CHECK( resolved->sourceNodeId == 10u );
				CHECK( !resolved->isOverriddenOnLeaf );
				CHECK( std::holds_alternative<double>( resolved->value ) );
				if ( std::holds_alternative<double>( resolved->value ) ) {
					CHECK_NEAR( std::get<double>( resolved->value ), 12.5, 1e-9 );
				}
			}

			auto op1 = studio.applyEditorPropertyEdit( 101u, "exposure", PropertyValue{ 1.25 }, 1000u,
													   "SetExposure1" );
			auto op2 = studio.applyEditorPropertyEdit( 101u, "exposure", PropertyValue{ 2.50 }, 2000u,
													   "SetExposure2" );
			CHECK( static_cast<bool>( op1 ) && static_cast<bool>( op2 ) );
			CHECK( ed->undoJournal.undoDepth() == 2u );

			// Non-finite property rejected with EditorFailure
			auto badOp = studio.applyEditorPropertyEdit(
				101u, "exposure", PropertyValue{ std::numeric_limits<double>::quiet_NaN() }, 3000u );
			CHECK( !badOp && badOp.error().code == StudioErrorCode::EditorFailure );

			// Replicate both ops into a remote CRDT peer -> bit-exact state digest convergence!
			if ( op1 && op2 ) {
				CollaborativeCrdtSync remotePeer( ed->config, 99u );
				CHECK( remotePeer.applyRemoteOp( op1.value(), 1005u, false ) == CrdtApplyStatus::Applied );
				CHECK( remotePeer.applyRemoteOp( op2.value(), 2005u, false ) == CrdtApplyStatus::Applied );
				CHECK( remotePeer.computeStateDigest64() == ed->crdtSync.computeStateDigest64() );
			}

			// Transactional Undo restores prior value (1.25)
			std::optional<PropertyValue> restoredVal;
			const bool undone = ed->undoJournal.undo(
				[&]( uint64_t entityId, const std::string& field, const std::optional<PropertyValue>& val ) {
					if ( entityId == 101u && field == "exposure" ) {
						restoredVal = val;
					}
				} );
			CHECK( undone );
			CHECK( ed->undoJournal.undoDepth() == 1u );
			CHECK( ed->undoJournal.redoDepth() == 1u );
			CHECK( restoredVal.has_value() && std::holds_alternative<double>( *restoredVal ) );
			if ( restoredVal.has_value() && std::holds_alternative<double>( *restoredVal ) ) {
				CHECK_NEAR( std::get<double>( *restoredVal ), 1.25, 1e-9 );
			}
		}
	}

	// ---- 4C. AssetCooker & AssetValidator (`validateAssetPath`) ----
	{
		auto* cooker = studio.assetCooker();
		CHECK( cooker != nullptr );
		if ( cooker != nullptr ) {
			using namespace engine::cooker;
			Uuid bundleId{};
			bundleId.bytes[0] = 0x5Au;
			bundleId.bytes[15] = 0xA5u;

			const std::array<uint8_t, 64> payloadA = { 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u };
			const std::array<StreamChunkInput, 1> chunks = {
				StreamChunkInput{ std::span<const uint8_t>( payloadA ), 0u, kChunkFlagNone },
			};
			auto packed = packOrckV2StreamBundle( bundleId, chunks, cooker->nativeGpuConfig, kChunkUncompressed );
			CHECK( static_cast<bool>( packed ) );
			if ( packed ) {
				const auto validOrckPath = assetsDir / "valid_stream.orck";
				CHECK( writeBytesFile( validOrckPath, packed.value() ) );
				auto validRep = studio.validateAssetPath( validOrckPath );
				CHECK( static_cast<bool>( validRep ) );
				if ( validRep ) {
					CHECK( validRep.value().passed );
					CHECK( validRep.value().errorCount == 0u );
				}

				// Corrupt final payload byte -> must fail with BundleCrcMismatch
				std::vector<uint8_t> tampered = packed.value();
				tampered.back() ^= 0xFFu;
				const auto corruptOrckPath = assetsDir / "corrupt_stream.orck";
				CHECK( writeBytesFile( corruptOrckPath, tampered ) );
				auto corruptRep = studio.validateAssetPath( corruptOrckPath );
				CHECK( static_cast<bool>( corruptRep ) );
				if ( corruptRep ) {
					CHECK( !corruptRep.value().passed );
					CHECK( corruptRep.value().hasError( ValidationErrorCode::BundleCrcMismatch ) );
				}
			}

			// Nested OSL ShaderNodeScript inside JSON -> must fail with ForbiddenOslShaderNode
			const auto oslJsonPath = assetsDir / "bad_material_graph.json";
			CHECK( writeTextFile( oslJsonPath,
								  R"({"graph":{"nodes":[{"id":1,"type":"ShaderNodeScript"}]}})" ) );
			auto oslRep = studio.validateAssetPath( oslJsonPath );
			CHECK( static_cast<bool>( oslRep ) );
			if ( oslRep ) {
				CHECK( !oslRep.value().passed );
				CHECK( oslRep.value().hasError( ValidationErrorCode::ForbiddenOslShaderNode ) );
			}

			// Malformed JSON -> must fail with BundleHeaderCorrupt
			const auto badJsonPath = assetsDir / "malformed.json";
			CHECK( writeTextFile( badJsonPath, R"({"unclosed": [1, 2)" ) );
			auto badJsonRep = studio.validateAssetPath( badJsonPath );
			CHECK( static_cast<bool>( badJsonRep ) );
			if ( badJsonRep ) {
				CHECK( !badJsonRep.value().passed );
				CHECK( badJsonRep.value().hasError( ValidationErrorCode::BundleHeaderCorrupt ) );
			}
		}
	}

	// ---- 4D. MultiplayerServices (AOI + Lag-Comp Rewind) & RollbackAndCloud (CRDT Save) ----
	{
		auto* mp = studio.multiplayerServices();
		CHECK( mp != nullptr && mp->isEnabled() );
		if ( mp != nullptr ) {
			using namespace engine::network::services;
			AoiEntityState ent{};
			ent.entityId = 501u;
			ent.ownerShardId = 1u;
			ent.position = Vec3f{ 10.0f, 0.0f, 0.0f };
			ent.boundingRadiusM = 0.75f;
			ent.importanceWeight = 2.0f;
			ent.lastUpdatedTick = 1u;
			CHECK( static_cast<bool>( mp->upsertAoiEntity( ent ) ) );

			AoiClientViewer viewer{};
			viewer.clientId = 7u;
			viewer.position = Vec3f{ 0.0f, 0.0f, 0.0f };
			viewer.forwardDir = Vec3f{ 1.0f, 0.0f, 0.0f };
			std::array<AoiSelectedEntity, 16> selected{};
			AoiQueryStats stats{};
			CHECK( static_cast<bool>( mp->queryAoiForClient( viewer, 1u, selected, stats ) ) );
			CHECK( stats.selectedCount == 1u );
			if ( stats.selectedCount >= 1u ) {
				CHECK( selected[0].entityId == 501u );
			}

			// Record 2 lag-compensation hitbox snapshots along +X and verify rewound ray hit
			LagCompSnapshot snap0{};
			snap0.entityId = 501u;
			snap0.tick = 10u;
			snap0.serverTimeMs = 100.0;
			snap0.rootPositionM = Vec3f{ 5.0f, 0.0f, 0.0f };
			snap0.hitboxCount = 1u;
			HitboxPrimitive hb0{};
			hb0.segmentA = Vec3f{ 5.0f, 0.5f, 0.0f };
			hb0.segmentB = Vec3f{ 5.0f, 1.5f, 0.0f };
			hb0.radiusM = 0.35f;
			hb0.zone = HitboxZone::Torso;
			hb0.shape = HitboxShapeKind::Capsule;
			const std::array<HitboxPrimitive, 1> boxes0 = { hb0 };
			CHECK( static_cast<bool>( mp->recordLagCompSnapshot( snap0, boxes0 ) ) );

			LagCompSnapshot snap1{};
			snap1.entityId = 501u;
			snap1.tick = 16u;
			snap1.serverTimeMs = 200.0;
			snap1.rootPositionM = Vec3f{ 15.0f, 0.0f, 0.0f };
			snap1.hitboxCount = 1u;
			HitboxPrimitive hb1 = hb0;
			hb1.segmentA = Vec3f{ 15.0f, 0.5f, 0.0f };
			hb1.segmentB = Vec3f{ 15.0f, 1.5f, 0.0f };
			const std::array<HitboxPrimitive, 1> boxes1 = { hb1 };
			CHECK( static_cast<bool>( mp->recordLagCompSnapshot( snap1, boxes1 ) ) );

			LagCompRayQuery ray{};
			ray.shooterEntityId = 999u;
			ray.targetEntityId = 501u;
			ray.shotServerTimeMs = 200.0;
			ray.clientRttMs = 100.0; // half RTT = 50 ms + interpDelay 50 ms => rewound to t = 100 ms (x = 5 m)
			ray.interpDelayMs = 50.0;
			ray.rayOriginM = Vec3f{ 5.0f, 1.0f, -4.0f };
			ray.rayDir = Vec3f{ 0.0f, 0.0f, 1.0f };
			ray.maxRayDistanceM = 50.0f;
			ray.enableLagCompensation = true;
			LagCompHitResult hit{};
			CHECK( static_cast<bool>( mp->verifyLagCompRayHit( ray, hit ) ) );
			CHECK( hit.hit );
			CHECK( hit.hitEntityId == 501u );
			CHECK( hit.hitZone == HitboxZone::Torso );
		}

		// RollbackAndCloud CRDT Cloud-Save convergence
		auto* rb = studio.rollbackAndCloud();
		CHECK( rb != nullptr );
		if ( rb != nullptr ) {
			CHECK( static_cast<bool>( rb->cloudSaveDoc.setIntRegister( "chapter_index", 4, 100u, 1u ) ) );
			engine::network::frontier::CrdtCloudSaveDocument remoteDoc{};
			remoteDoc.initialize( rb->config );
			CHECK( static_cast<bool>( remoteDoc.setIntRegister( "chapter_index", 5, 200u, 2u ) ) );
			rb->cloudSaveDoc.merge( remoteDoc );
			const auto* regVal = rb->cloudSaveDoc.getIntRegister( "chapter_index" );
			CHECK( regVal != nullptr && regVal->hasValue() && regVal->value() == 5 );
		}
	}

	// ---- 4E. MediaAndPlatform: 3-Way Authenticated Cloud-Save Resolver & Achievement Deduplication ----
	{
		using namespace engine::platform;
		const std::array<uint8_t, 8> baseBytes = { 0x10u, 0x20u, 0x30u, 0x40u, 0x50u, 0x60u, 0x70u, 0x80u };
		const std::array<uint8_t, 8> localBytes = { 0x10u, 0x21u, 0x30u, 0x40u, 0x50u, 0x60u, 0x70u, 0x80u };
		const std::array<uint8_t, 8> remoteBytes = { 0x10u, 0x22u, 0x33u, 0x40u, 0x50u, 0x60u, 0x70u, 0x80u };

		CloudSaveRecordView base{};
		base.slotId = 1u;
		base.authorPeerId = 1u;
		base.timestampUnixSec = 1000u;
		base.progressScore = 10u;
		CHECK( vectorClockIncrement( base.clock, 1u ) );
		base.payload = baseBytes;
		base.sealIntegrity();

		CloudSaveRecordView local = base;
		local.timestampUnixSec = 1100u;
		local.progressScore = 15u;
		CHECK( vectorClockIncrement( local.clock, 1u ) );
		local.payload = localBytes;
		local.sealIntegrity();

		CloudSaveRecordView remote = local;
		remote.authorPeerId = 2u;
		remote.timestampUnixSec = 1200u;
		remote.progressScore = 25u;
		CHECK( vectorClockIncrement( remote.clock, 2u ) );
		remote.payload = remoteBytes;
		remote.sealIntegrity();

		auto resolved = studio.resolveCloudSaveConflict( &base, local, remote );
		CHECK( static_cast<bool>( resolved ) );
		if ( resolved ) {
			CHECK( resolved.value().status == CloudSaveResolutionStatus::ResolvedRemote );
			CHECK( resolved.value().winningPeerId == 2u );
			CHECK( resolved.value().localIntegrityOk );
			CHECK( resolved.value().remoteIntegrityOk );
		}

		// Tampered remote payload (SHA-256 mismatch) -> StudioErrorCode::PlatformFailure
		std::array<uint8_t, 8> tamperedBytes = remoteBytes;
		tamperedBytes[0] ^= 0xAAu;
		CloudSaveRecordView tamperedRemote = remote;
		tamperedRemote.payload = tamperedBytes; // intentionally NOT re-sealed
		auto tamperedRes = studio.resolveCloudSaveConflict( &base, local, tamperedRemote );
		CHECK( !tamperedRes && tamperedRes.error().code == StudioErrorCode::PlatformFailure );

		// Idempotent achievement queue
		auto ach1 = studio.reportPlatformAchievement( "studio_verify_milestone", 1.0f, 1000000ull );
		CHECK( static_cast<bool>( ach1 ) && ach1.value() == AchievementEnqueueStatus::Enqueued );
		auto ach2 = studio.reportPlatformAchievement( "studio_verify_milestone", 1.0f, 2000000ull );
		CHECK( static_cast<bool>( ach2 ) && ach2.value() == AchievementEnqueueStatus::Deduplicated );
		auto badAch = studio.reportPlatformAchievement( "", 1.0f, 3000000ull );
		CHECK( !badAch && badAch.error().code == StudioErrorCode::PlatformFailure );
	}

	// ---- 4F. Accessibility Profile Sync, Multi-Sink Haptics, Retained UI & Extensibility ----
	engine::ui::UiNodeId uiRoot{};
	engine::ui::UiNodeId uiChild{};
	{
		AccessibilityProfile hiVis = AccessibilityProfile::highVisibility();
		hiVis.locale = "en-US";
		auto a11yRes = studio.applyAccessibilityProfile( hiVis );
		CHECK( static_cast<bool>( a11yRes ) );
		if ( a11yRes ) {
			CHECK( a11yRes.value().appliedToAccessibilityEngine );
			CHECK( a11yRes.value().appliedToVectorUi );
			CHECK( a11yRes.value().appliedToUiEngine );
			CHECK_NEAR( a11yRes.value().effectiveUiScale, 1.35f, 1e-4 );
		}
		CHECK_NEAR( studio.accessibilityAndUi()->accessibility().buildMetricsSnapshot().uiScale, 1.35f, 1e-4 );
		CHECK( studio.vectorUi()->accessibilityTree.colorVisionMode() ==
			   engine::ui::frontier::kColorVisionHighContrast );
		CHECK_NEAR( studio.vectorUi()->accessibilityTree.highContrastGain(), 1.65f, 1e-4 );
		CHECK_NEAR( studio.uiEngine()->layout.accessibilityScale(), 1.35f, 1e-4 );

		// Trigger unified haptic feedback across all 3 haptic sinks
		auto hapRes = studio.triggerHapticFeedback( 0.85f, 0.6f, Seconds( 0.08f ), 0.0f );
		CHECK( static_cast<bool>( hapRes ) );
		if ( hapRes ) {
			CHECK( hapRes.value().dispatchedToAdaptiveHaptics );
			CHECK( hapRes.value().dispatchedToAccessibilityHaptics );
			CHECK( hapRes.value().dispatchedToInputHaptics );
			CHECK( hapRes.value().sinkCount == 3u );
		}
		CHECK( studio.accessibilityAndUi()->haptics().eventCount() >= 1u );

		// Configure an adaptive right-trigger bow-tension profile so step() produces real force
		engine::input::frontier::AdaptiveTriggerProfile bow{};
		bow.mode = engine::input::frontier::AdaptiveTriggerMode::BowTensionCurve;
		bow.startPosition01 = 0.1f;
		bow.endPosition01 = 0.95f;
		bow.peakForce01 = 0.9f;
		studio.adaptiveHaptics()->triggers.setProfile( engine::input::frontier::TriggerSide::Right, bow );

		// Build retained Flexbox UI hierarchy for step()
		engine::ui::FlexStyle rootStyle{};
		rootStyle.direction = engine::ui::FlexDirection::Column;
		rootStyle.widthMode = engine::ui::SizeMode::FixedPx;
		rootStyle.heightMode = engine::ui::SizeMode::FixedPx;
		rootStyle.width = 1280.0f;
		rootStyle.height = 720.0f;
		uiRoot = studio.uiEngine()->layout.createNode( rootStyle );

		engine::ui::FlexStyle childStyle{};
		childStyle.widthMode = engine::ui::SizeMode::FixedPx;
		childStyle.heightMode = engine::ui::SizeMode::FixedPx;
		childStyle.width = 320.0f;
		childStyle.height = 64.0f;
		uiChild = studio.uiEngine()->layout.createNode( childStyle );
		CHECK( studio.uiEngine()->layout.appendChild( uiRoot, uiChild ) );

		// Extensibility: i18n lookup + binary delta patch roundtrip
		auto* ext = studio.extensibility();
		CHECK( ext != nullptr );
		if ( ext != nullptr ) {
			CHECK( static_cast<bool>(
				ext->localization.addTranslation( "en-US", "studio.ready", "Production Ready" ) ) );
			const auto match = ext->localization.translate( "en-US", "studio.ready" );
			CHECK( match.found && match.text == "Production Ready" );

			const std::string baseStr =
				"OrraMetal ProductionAndPlatformStudio deterministic patch baseline payload v1.";
			const std::string targetStr =
				"OrraMetal ProductionAndPlatformStudio deterministic patch UPDATED payload v2!";
			const std::span<const uint8_t> baseSpan( reinterpret_cast<const uint8_t*>( baseStr.data() ),
													 baseStr.size() );
			const std::span<const uint8_t> targetSpan( reinterpret_cast<const uint8_t*>( targetStr.data() ),
													   targetStr.size() );
			auto genRes = ext->patchEngine.generatePatch( baseSpan, targetSpan );
			CHECK( static_cast<bool>( genRes ) );
			if ( genRes ) {
				auto applyRes = ext->patchEngine.applyPatch( baseSpan, genRes.value().patchBytes );
				CHECK( static_cast<bool>( applyRes ) );
				if ( applyRes ) {
					CHECK( applyRes.value().size() == targetSpan.size() );
					CHECK( std::equal( applyRes.value().begin(), applyRes.value().end(), targetSpan.begin() ) );
				}
			}
		}
	}

	// ---- 4G. Unified `step()` Orchestrating ALL Enabled Production & Platform Subsystems ----
	{
		// Write a fresh file inside workspaceDir so the daemon watcher has live state to poll
		CHECK( writeTextFile( workspaceDir / "watched_shader_stub.txt", "studio_watch_probe\n" ) );

		engine::input::RawInputSnapshot rawInput{};
		rawInput.setKey( engine::input::KeyCode::W, true );

		ProductionStepInput stepIn{};
		stepIn.rawInput = rawInput;
		stepIn.telemetryWorldPosM = Pos3Meters( Meters( 4.0f ), Meters( 1.5f ), Meters( -2.0f ) );
		stepIn.frameDrawCalls = 42u;
		stepIn.thermalState = engine::platform::kThermalFair;
		stepIn.onBattery = false;
		stepIn.rightTriggerPull01 = 0.70f;
		stepIn.uiRootNode = uiRoot;
		stepIn.uiViewportWidthPx = 1280.0f;
		stepIn.uiViewportHeightPx = 720.0f;

		const auto summary = studio.step( Seconds( 1.0f / 60.0f ), stepIn );
		CHECK( summary.stepIndex == 1ull );
		CHECK_NEAR( summary.simTimeSec, 1.0 / 60.0, 1e-5 );
		CHECK( summary.diagnosticsStepped );
		CHECK( summary.daemonPolled );
		CHECK( summary.multiDomainTelemetryRecorded );
		CHECK( summary.multiplayerClockStepped );
		CHECK( summary.multiplayerTick == 1ull );
		CHECK( summary.multiplayerClockMs > 0.0 );
		CHECK( summary.multiplayerAoiEntities >= 1u );
		CHECK( summary.multiplayerRewindTracks >= 1u );
		CHECK( summary.platformThermalStepped );
		CHECK( summary.activePlatformBudget.thermalState == engine::platform::kThermalFair );
		CHECK( summary.accessibilityAndUiStepped );
		CHECK( summary.inputActionsStepped );
		CHECK( summary.dualMotorHaptics.lowFreqMotor > 0.0f || summary.dualMotorHaptics.highFreqMotor > 0.0f );
		CHECK( summary.adaptiveHapticsStepped );
		CHECK( summary.adaptiveHapticsPeakL > 0.0f || summary.adaptiveHapticsPeakR > 0.0f );
		CHECK( summary.rightTriggerForceN > 0.0f );
		CHECK( summary.uiLayoutSolved );
		CHECK( summary.perfettoEventsTotal > 0ull );
		CHECK( summary.flightRecorderBreadcrumbsTotal > 0ull );
		CHECK( summary.trackedLiveBytes >= 4096ull );
		CHECK( summary.trackedLiveVramBytes >= 16384ull );

		const auto& childRect = studio.uiEngine()->layout.rect( uiChild );
		CHECK( childRect.w > 0.0f && childRect.h > 0.0f );

		// Guard: non-positive or NaN dt returns empty summary and does not advance stepCount()
		const auto badStep0 = studio.step( Seconds( 0.0f ), stepIn );
		const auto badStepNan = studio.step( Seconds( std::numeric_limits<float>::quiet_NaN() ), stepIn );
		CHECK( badStep0.stepIndex == 0ull );
		CHECK( badStepNan.stepIndex == 0ull );
		CHECK( studio.stepCount() == 1ull );
	}
}

} // namespace

int main() {
	@autoreleasepool {
		testStrictConfigAndNegativeControls();
		testErrorCodesAndDisabledGuards();
		testZeroCostOptInAndSuiteBundles();
		testLiveCrossSubsystemIntegration();
	}

	if ( gFailures != 0 ) {
		std::cerr << "ProductionAndPlatformStudioTest FAILED with " << gFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "ProductionAndPlatformStudioTest PASSED (all strict config, opt-in bundle, error-code & "
				 "live cross-subsystem integration checks green).\n";
	return 0;
}
