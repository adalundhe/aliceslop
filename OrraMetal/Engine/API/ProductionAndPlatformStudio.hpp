#pragma once

#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/Build/OrraDag.hpp"
#include "Engine/Build/OrraDagDaemonHotReloadRemoteCasAndBisect.hpp"
#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Cooker/AssetValidator.hpp"
#include "Engine/Cooker/NativeGpuAssetCooker.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Extensibility/CrossPlatformI18nReflectionAndScripting.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/Input/Frontier/AdaptiveHapticsAndSubframeInput.hpp"
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.hpp"
#include "Engine/Network/Services/MultiplayerVoipAoiAndLagComp.hpp"
#include "Engine/Platform/MediaCodecAndPlatformServices.hpp"
#include "Engine/Telemetry/Console.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"
#include "Engine/Telemetry/Frontier/CrashMemoryAndPerfettoDiagnostics.hpp"
#include "Engine/Telemetry/Profiler.hpp"
#include "Engine/Tools/Editor/SceneEditorAndPrefabCore.hpp"
#include "Engine/Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry.hpp"
#include "Engine/UI/Frontier/AccessibilityHapticsInputAndDiegeticUi.hpp"
#include "Engine/UI/Frontier/VectorSdfAndBidiUi.hpp"
#include "Engine/UI/UiEngine.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Metal/Metal.h>
#endif

namespace engine::api {

// ============================================================================
// Strict Engine-Only Mirrored Config Schema
// Mirrors: `OrraMetal/Engine/Config/API/production_and_platform_studio_config.json`
// ============================================================================
struct ProductionAndPlatformStudioConfig {
	uint32_t schemaVersion = 1u;

	bool enableOrraDagDaemonOnInit = false;
	bool enableAssetCookerOnInit = false;
	bool enableSceneEditorOnInit = false;
	bool enableMultiDomainGraphsOnInit = false;
	bool enableExtensibilityOnInit = false;
	bool enableDiagnosticsOnInit = false;
	bool enableMultiplayerServicesOnInit = false;
	bool enableRollbackAndCloudOnInit = false;
	bool enableMediaAndPlatformOnInit = false;
	bool enableAccessibilityAndUiOnInit = false;
	bool enableVectorUiOnInit = false;
	bool enableAdaptiveHapticsOnInit = false;
	bool enableInputActionsOnInit = false;
	bool enableUiEngineOnInit = false;

	uint32_t defaultEditorPeerId = 1u;
	uint32_t defaultInitialWorldId = 1u;
	uint32_t defaultDaemonPollTimeoutMs = 0u;
	uint32_t defaultHapticsRenderFrames = 16u;
	float defaultAccessibilityScale = 1.0f;
	bool recordStepPerfettoZones = true;
	bool publishMemoryCountersEachStep = true;

	[[nodiscard]] bool operator==( const ProductionAndPlatformStudioConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<ProductionAndPlatformStudioConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		ProductionAndPlatformStudioConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );

		cfg.enableOrraDagDaemonOnInit = r.requireBool( "enable_orra_dag_daemon_on_init" );
		cfg.enableAssetCookerOnInit = r.requireBool( "enable_asset_cooker_on_init" );
		cfg.enableSceneEditorOnInit = r.requireBool( "enable_scene_editor_on_init" );
		cfg.enableMultiDomainGraphsOnInit = r.requireBool( "enable_multi_domain_graphs_on_init" );
		cfg.enableExtensibilityOnInit = r.requireBool( "enable_extensibility_on_init" );
		cfg.enableDiagnosticsOnInit = r.requireBool( "enable_diagnostics_on_init" );
		cfg.enableMultiplayerServicesOnInit = r.requireBool( "enable_multiplayer_services_on_init" );
		cfg.enableRollbackAndCloudOnInit = r.requireBool( "enable_rollback_and_cloud_on_init" );
		cfg.enableMediaAndPlatformOnInit = r.requireBool( "enable_media_and_platform_on_init" );
		cfg.enableAccessibilityAndUiOnInit = r.requireBool( "enable_accessibility_and_ui_on_init" );
		cfg.enableVectorUiOnInit = r.requireBool( "enable_vector_ui_on_init" );
		cfg.enableAdaptiveHapticsOnInit = r.requireBool( "enable_adaptive_haptics_on_init" );
		cfg.enableInputActionsOnInit = r.requireBool( "enable_input_actions_on_init" );
		cfg.enableUiEngineOnInit = r.requireBool( "enable_ui_engine_on_init" );

		cfg.defaultEditorPeerId = r.requireUint( "default_editor_peer_id", 1u, 1048576u );
		cfg.defaultInitialWorldId = r.requireUint( "default_initial_world_id", 1u, 1048576u );
		cfg.defaultDaemonPollTimeoutMs = r.requireUint( "default_daemon_poll_timeout_ms", 0u, 1000u );
		cfg.defaultHapticsRenderFrames = r.requireUint( "default_haptics_render_frames", 1u, 256u );
		cfg.defaultAccessibilityScale = r.requireFloat( "default_accessibility_scale", 0.75f, 2.5f );
		cfg.recordStepPerfettoZones = r.requireBool( "record_step_perfetto_zones" );
		cfg.publishMemoryCountersEachStep = r.requireBool( "publish_memory_counters_each_step" );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<ProductionAndPlatformStudioConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<ProductionAndPlatformStudioConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ProductionAndPlatformStudioConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ProductionAndPlatformStudioConfig>( "API/ProductionAndPlatformStudio" );
	}
};

// ============================================================================
// Zero-Cost Opt-In Domain Subsystem Slots (Owned via `std::unique_ptr<T>`)
// ============================================================================

struct OrraDagDaemonSlot {
	engine::build::OrraDagConfig dagConfig{};
	engine::build::OrraDagFrontierConfig frontierConfig{};
	engine::build::OrraDagEngine dagEngine{};
	engine::build::ResidentKqueueMerkleDaemon watcherDaemon{};
	engine::build::ClangModuleAndThinLtoPlanner modulePlanner{};
	engine::build::ZeroRestartHotReloadManager hotReload{};
	engine::build::SharedRemoteCasClient remoteCas{};
	engine::build::OrraDagBisectEngine bisect{};
	bool dagEngineInitialized = false;

	OrraDagDaemonSlot() = default;
	OrraDagDaemonSlot( const OrraDagDaemonSlot& ) = delete;
	OrraDagDaemonSlot& operator=( const OrraDagDaemonSlot& ) = delete;
	OrraDagDaemonSlot( OrraDagDaemonSlot&& ) = delete;
	OrraDagDaemonSlot& operator=( OrraDagDaemonSlot&& ) = delete;

	[[nodiscard]] StudioResult<engine::fx::Unit>
	configure( const engine::build::OrraDagConfig& dCfg, const engine::build::OrraDagFrontierConfig& fCfg,
			   std::filesystem::path workspaceRoot = {} ) {
		dagConfig = dCfg;
		frontierConfig = fCfg;
		watcherDaemon.configure( frontierConfig );
		modulePlanner.configure( frontierConfig );
		hotReload.configure( frontierConfig, workspaceRoot );
		remoteCas.configure( frontierConfig, nullptr, nullptr );
		bisect.configure( frontierConfig );
		dagEngineInitialized = false;

		if ( !workspaceRoot.empty() ) {
			auto dagInit = dagEngine.initialize( workspaceRoot, dagConfig );
			if ( !dagInit ) {
				return studioErr<engine::fx::Unit>( StudioError{
					StudioErrorCode::CookerFailure,
					"ProductionAndPlatformStudio.OrraDagDaemon",
					"OrraDagEngine::initialize failed: " + dagInit.error().message,
				} );
			}
			dagEngineInitialized = true;

			if ( frontierConfig.enabled ) {
				auto watchRes = watcherDaemon.watchWorkspace( workspaceRoot );
				if ( !watchRes ) {
					return studioErr<engine::fx::Unit>( StudioError{
						StudioErrorCode::CookerFailure,
						"ProductionAndPlatformStudio.OrraDagDaemon",
						"ResidentKqueueMerkleDaemon::watchWorkspace failed: " + watchRes.error().message,
					} );
				}
			}
		}
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}
};

struct AssetCookerSlot {
	engine::cooker::AssetCookerConfig cookerConfig{};
	engine::cooker::NativeGpuAssetCookerConfig nativeGpuConfig{};
	engine::cooker::AssetValidatorConfig validatorConfig{};
	engine::cooker::AssetValidator validator;
#ifdef __OBJC__
	engine::cooker::NativeGpuAssetCookerMetal metalCooker{};
#endif

	AssetCookerSlot( const engine::cooker::AssetCookerConfig& cCfg,
					 const engine::cooker::NativeGpuAssetCookerConfig& ngCfg,
					 const engine::cooker::AssetValidatorConfig& vCfg )
		: cookerConfig( cCfg ), nativeGpuConfig( ngCfg ), validatorConfig( vCfg ), validator( vCfg ) {}
};

struct SceneEditorSlot {
	engine::tools::editor::SceneEditorAndPrefabCoreConfig config{};
	engine::tools::editor::NestedPrefabGraph prefabs;
	engine::tools::editor::TransactionalUndoJournal undoJournal;
	engine::tools::editor::CollaborativeCrdtSync crdtSync;
	engine::tools::editor::ViewportGizmoSolver gizmoSolver;
	engine::tools::editor::DataDrivenInspectorRegistry inspector;
#if defined( __OBJC__ ) && defined( __APPLE__ )
	engine::tools::editor::ViewportIdPickGpuEngine idPickGpu{};
#endif

	SceneEditorSlot( const engine::tools::editor::SceneEditorAndPrefabCoreConfig& cfg, uint32_t localPeerId )
		: config( cfg ), prefabs( cfg ), undoJournal( cfg ), crdtSync( cfg, localPeerId ), gizmoSolver( cfg ),
		  inspector( cfg ) {}
};

struct MultiDomainGraphsSlot {
	engine::tools::frontier::MultiDomainGraphsOpenAssetsAndTelemetryConfig config{};
	engine::tools::frontier::AudioDspVm audioDspVm{};
	engine::tools::frontier::HdrLatencyHistogram latencyHistogram{};
	engine::tools::frontier::SpatialHeatmapAggregator spatialHeatmap{};

	explicit MultiDomainGraphsSlot(
		const engine::tools::frontier::MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg )
		: config( cfg ) {
		latencyHistogram.configure( cfg.telemetry.hdrMinUs, cfg.telemetry.hdrMaxUs,
									cfg.telemetry.hdrSubBucketBits );
		spatialHeatmap.init( cfg, false );
	}
};

struct ExtensibilitySlot {
	engine::core::extensibility::CrossPlatformI18nReflectionAndScriptingConfig config{};
	engine::core::extensibility::OrraPatchEngine patchEngine;
	engine::core::extensibility::LocalizationEngine localization;
	engine::core::extensibility::SandboxedScriptVm scriptVm;

	ExtensibilitySlot( const engine::core::extensibility::CrossPlatformI18nReflectionAndScriptingConfig& cfg,
					   uint32_t grantedScriptCapabilities = 0u )
		: config( cfg ), patchEngine( cfg.effectivePatcherConfig() ), localization( cfg.effectiveI18nConfig() ),
		  scriptVm( cfg.effectiveScriptingVmConfig(), grantedScriptCapabilities ) {}
};

struct DiagnosticsSlot {
	engine::telemetry::frontier::CrashMemoryAndPerfettoDiagnosticsConfig diagnosticsConfig{};
	engine::telemetry::ProfilerConfig profilerConfig{};
	engine::telemetry::ConsoleConfig consoleConfig{};
	engine::telemetry::DebugDrawConfig debugDrawConfig{};
	engine::telemetry::frontier::CrashMemoryAndPerfettoDiagnostics crashAndPerfetto;
	engine::telemetry::Profiler profiler;
	engine::telemetry::Console console;
	engine::telemetry::DebugDraw debugDraw;

	DiagnosticsSlot( const engine::telemetry::frontier::CrashMemoryAndPerfettoDiagnosticsConfig& dCfg,
					 const engine::telemetry::ProfilerConfig& pCfg, const engine::telemetry::ConsoleConfig& cCfg,
					 const engine::telemetry::DebugDrawConfig& ddCfg )
		: diagnosticsConfig( dCfg ), profilerConfig( pCfg ), consoleConfig( cCfg ), debugDrawConfig( ddCfg ),
		  crashAndPerfetto( dCfg ), profiler( pCfg ), console( cCfg ), debugDraw( ddCfg ) {}

	DiagnosticsSlot( const DiagnosticsSlot& ) = delete;
	DiagnosticsSlot& operator=( const DiagnosticsSlot& ) = delete;
	DiagnosticsSlot( DiagnosticsSlot&& ) = delete;
	DiagnosticsSlot& operator=( DiagnosticsSlot&& ) = delete;
};

struct RollbackAndCloudSlot {
	engine::network::frontier::RollbackNetcodeCloudAndPortalStreamingConfig config{};
	engine::network::frontier::MmoSpatialAoiGrid aoiGrid{};
	engine::network::frontier::LagCompensatedRewindHistory rewindHistory{};
	engine::network::frontier::CrdtCloudSaveDocument cloudSaveDoc{};
	engine::network::frontier::UgcModManifestVerifier ugcVerifier{};
	engine::network::frontier::CdnPortalWorldStreamer portalStreamer{};

	RollbackAndCloudSlot() = default;
	RollbackAndCloudSlot( const RollbackAndCloudSlot& ) = delete;
	RollbackAndCloudSlot& operator=( const RollbackAndCloudSlot& ) = delete;
	RollbackAndCloudSlot( RollbackAndCloudSlot&& ) = delete;
	RollbackAndCloudSlot& operator=( RollbackAndCloudSlot&& ) = delete;

	[[nodiscard]] StudioResult<engine::fx::Unit>
	initialize( const engine::network::frontier::RollbackNetcodeCloudAndPortalStreamingConfig& cfg,
				uint32_t initialWorldId ) {
		config = cfg;
		if ( auto res = aoiGrid.initialize( cfg ); !res ) {
			return studioErr<engine::fx::Unit>( StudioError{
				StudioErrorCode::NetworkFailure,
				"ProductionAndPlatformStudio.RollbackAndCloud",
				"MmoSpatialAoiGrid::initialize failed",
			} );
		}
		if ( auto res = rewindHistory.initialize( cfg ); !res ) {
			return studioErr<engine::fx::Unit>( StudioError{
				StudioErrorCode::NetworkFailure,
				"ProductionAndPlatformStudio.RollbackAndCloud",
				"LagCompensatedRewindHistory::initialize failed",
			} );
		}
		cloudSaveDoc.initialize( cfg );
		ugcVerifier.initialize( cfg );
		if ( auto res = portalStreamer.initialize( cfg, initialWorldId ); !res ) {
			return studioErr<engine::fx::Unit>( StudioError{
				StudioErrorCode::NetworkFailure,
				"ProductionAndPlatformStudio.RollbackAndCloud",
				"CdnPortalWorldStreamer::initialize failed",
			} );
		}
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}
};

struct MediaAndPlatformSlot {
	engine::platform::MediaCodecAndPlatformServicesConfig config{};
	engine::platform::ThermalAndProMotionGovernor thermalGovernor;
	engine::platform::UnifiedGamepadRouter gamepadRouter;
	engine::platform::CloudSaveConflictResolver cloudSaveResolver;
	engine::platform::PlatformAchievementQueue achievementQueue;
#ifdef __OBJC__
	engine::platform::VideoToolboxHardwareCodec videoCodec{};
#endif

	explicit MediaAndPlatformSlot( const engine::platform::MediaCodecAndPlatformServicesConfig& cfg )
		: config( cfg ), thermalGovernor( cfg ), gamepadRouter( cfg ), cloudSaveResolver( cfg ),
		  achievementQueue( cfg ) {}

	MediaAndPlatformSlot( const MediaAndPlatformSlot& ) = delete;
	MediaAndPlatformSlot& operator=( const MediaAndPlatformSlot& ) = delete;
	MediaAndPlatformSlot( MediaAndPlatformSlot&& ) = delete;
	MediaAndPlatformSlot& operator=( MediaAndPlatformSlot&& ) = delete;
};

struct VectorUiSlot {
	engine::ui::frontier::VectorSdfAndBidiUiConfig config{};
	engine::ui::frontier::BidiTextShaper bidiShaper;
	engine::ui::frontier::SkylineGlyphAtlas glyphAtlas;
	engine::ui::frontier::AccessibilityTree accessibilityTree;
	engine::ui::frontier::VectorSdfBatch sdfBatch;

	explicit VectorUiSlot( const engine::ui::frontier::VectorSdfAndBidiUiConfig& cfg )
		: config( cfg ), bidiShaper( cfg ), glyphAtlas( cfg ), accessibilityTree( cfg ), sdfBatch( cfg ) {}
};

struct InputActionsSlot {
	engine::input::InputActionSystemConfig config{};
	engine::input::InputActionSystem actions;
	engine::input::HapticsSynthesizer haptics;

	explicit InputActionsSlot( const engine::input::InputActionSystemConfig& cfg )
		: config( cfg ), actions( cfg ), haptics( cfg ) {}
};

struct UiEngineSlot {
	engine::ui::UiEngineConfig config{};
	engine::ui::UiLayoutEngine layout;
#ifdef __OBJC__
	engine::ui::UiMetalRenderer metalRenderer{};
#endif

	explicit UiEngineSlot( const engine::ui::UiEngineConfig& cfg ) : config( cfg ), layout( cfg ) {}
};

// ============================================================================
// Ergonomic Suite Bundle Handle Structs
// ============================================================================

struct DevToolsSuiteHandles {
	DiagnosticsSlot* diagnostics = nullptr;
	SceneEditorSlot* sceneEditor = nullptr;
	MultiDomainGraphsSlot* multiDomainGraphs = nullptr;
	OrraDagDaemonSlot* orraDagDaemon = nullptr;
};

struct OnlineServicesSuiteHandles {
	engine::network::services::MultiplayerLiveOpsEngine* multiplayerServices = nullptr;
	RollbackAndCloudSlot* rollbackAndCloud = nullptr;
	MediaAndPlatformSlot* mediaAndPlatform = nullptr;
};

struct PlayerInterfaceSuiteHandles {
	InputActionsSlot* inputActions = nullptr;
	engine::input::frontier::FrontierInputAndHapticsRuntime* adaptiveHaptics = nullptr;
	engine::ui::frontier::AccessibilityHapticsInputAndDiegeticUiEngine* accessibilityAndUi = nullptr;
	VectorUiSlot* vectorUi = nullptr;
	UiEngineSlot* uiEngine = nullptr;
};

// ============================================================================
// Zero-Alloc RAII Perfetto Zone Guard (Safe No-Op When Diagnostics Is Disabled)
// ============================================================================

class StudioPerfettoZone {
	engine::telemetry::frontier::UnifiedPerfettoTimeline* timeline_ = nullptr;
	uint64_t startNs_ = 0ull;
	uint32_t categoryHash_ = 0u;
	uint32_t threadId_ = 0u;
	char nameBuf_[engine::telemetry::frontier::kTraceEventNameBytes]{};

public:
	StudioPerfettoZone() noexcept = default;

	StudioPerfettoZone( engine::telemetry::frontier::UnifiedPerfettoTimeline* timeline, std::string_view name,
						uint32_t categoryHash = 0u ) noexcept
		: timeline_( ( timeline != nullptr && timeline->isEnabled() ) ? timeline : nullptr ),
		  startNs_( timeline_ != nullptr ? timeline_->nowNs() : 0ull ), categoryHash_( categoryHash ),
		  threadId_( timeline_ != nullptr
						 ? engine::telemetry::frontier::UnifiedPerfettoTimeline::currentThreadId()
						 : 0u ) {
		if ( timeline_ != nullptr ) {
			(void)engine::telemetry::frontier::copyFixedCString(
				nameBuf_, name.empty() ? std::string_view( "Scope" ) : name );
		}
	}

	StudioPerfettoZone( StudioPerfettoZone&& other ) noexcept
		: timeline_( other.timeline_ ), startNs_( other.startNs_ ), categoryHash_( other.categoryHash_ ),
		  threadId_( other.threadId_ ) {
		std::memcpy( nameBuf_, other.nameBuf_, sizeof( nameBuf_ ) );
		other.timeline_ = nullptr;
	}

	StudioPerfettoZone( const StudioPerfettoZone& ) = delete;
	StudioPerfettoZone& operator=( const StudioPerfettoZone& ) = delete;
	StudioPerfettoZone& operator=( StudioPerfettoZone&& ) = delete;

	~StudioPerfettoZone() noexcept {
		if ( timeline_ != nullptr ) {
			const uint64_t endNs = timeline_->nowNs();
			const uint64_t durNs = ( endNs >= startNs_ ) ? ( endNs - startNs_ ) : 0ull;
			timeline_->recordComplete( engine::telemetry::frontier::viewFixedCString( nameBuf_ ), startNs_, durNs,
									   categoryHash_, threadId_ );
		}
	}

	[[nodiscard]] bool isActive() const noexcept { return timeline_ != nullptr; }
};

// ============================================================================
// Step Inputs, Summary & Fluent Recipe Data Contracts
// ============================================================================

struct ProductionStepInput {
	std::optional<engine::input::RawInputSnapshot> rawInput{};
	std::optional<engine::units::Pos3Meters> telemetryWorldPosM{};
	uint32_t frameDrawCalls = 0u;
	engine::platform::ThermalStateLevel thermalState = engine::platform::kThermalNominal;
	bool onBattery = false;
	float measuredFrameTimeMs = 0.0f; // <= 0 => derived directly from dt
	std::optional<uint32_t> daemonPollTimeoutMs{};
	float leftTriggerPull01 = 0.0f;
	float rightTriggerPull01 = 0.0f;
	float uiViewportWidthPx = 0.0f;
	float uiViewportHeightPx = 0.0f;
	std::optional<engine::ui::UiNodeId> uiRootNode{};
};

struct ProductionStepSummary {
	uint64_t stepIndex = 0ull;
	double simTimeSec = 0.0;
	double multiplayerClockMs = 0.0;
	uint64_t multiplayerTick = 0ull;
	bool diagnosticsStepped = false;
	bool daemonPolled = false;
	uint32_t daemonDirtyEventCount = 0u;
	uint32_t daemonAffectedNodeCount = 0u;
	bool multiplayerClockStepped = false;
	uint32_t multiplayerAoiEntities = 0u;
	uint32_t multiplayerRewindTracks = 0u;
	uint32_t multiplayerAntiCheatClients = 0u;
	bool multiDomainTelemetryRecorded = false;
	bool platformThermalStepped = false;
	engine::platform::PlatformQualityBudget activePlatformBudget{};
	bool accessibilityAndUiStepped = false;
	bool inputActionsStepped = false;
	engine::input::HapticOutput dualMotorHaptics{};
	bool adaptiveHapticsStepped = false;
	float adaptiveHapticsPeakL = 0.0f;
	float adaptiveHapticsPeakR = 0.0f;
	float leftTriggerForceN = 0.0f;
	float rightTriggerForceN = 0.0f;
	bool uiLayoutSolved = false;
	uint64_t perfettoEventsTotal = 0ull;
	uint64_t flightRecorderBreadcrumbsTotal = 0ull;
	uint64_t trackedLiveBytes = 0ull;
	uint64_t trackedLiveVramBytes = 0ull;
};

struct DiagnosticsSnapshotExport {
	std::string perfettoChromeTraceJson{};
	engine::telemetry::frontier::MemoryFragmentationReport memoryReport{};
	uint64_t liveVramBytes = 0ull;
	std::vector<engine::telemetry::frontier::FlightBreadcrumb> recentBreadcrumbs{};
	uint64_t totalPerfettoEvents = 0ull;
	uint64_t totalBreadcrumbs = 0ull;
	std::filesystem::path writtenTracePath{};
	std::filesystem::path writtenCrashBundlePath{};
	size_t traceBytesWritten = 0u;
	uint64_t crashBundleBytesWritten = 0ull;
};

struct HapticFeedbackRequest {
	float intensity01 = 0.75f;
	float sharpness01 = 0.5f;
	engine::units::Seconds duration{ 0.08f };
	float panLR = 0.0f; // -1 = full left, 0 = center, +1 = full right
	float startFreqHz = 220.0f;
	float endFreqHz = 120.0f;
	float decayRate = 28.0f;
	float leftTriggerResistance01 = 0.0f;
	float rightTriggerResistance01 = 0.0f;
	float priority = 1.0f;
};

struct HapticFeedbackDispatchSummary {
	bool dispatchedToAdaptiveHaptics = false;
	bool dispatchedToAccessibilityHaptics = false;
	bool dispatchedToInputHaptics = false;
	uint32_t sinkCount = 0u;
};

struct AccessibilityProfile {
	float uiScale = 1.0f;
	bool dyslexiaFriendlySpacing = false;
	bool reducedMotion = false;
	bool highContrast = false;
	bool screenReaderActive = false;
	bool closedCaptionsEnabled = false;
	bool soundRadarEnabled = false;
	engine::ui::frontier::WcagConformanceLevel wcagLevel = engine::ui::frontier::kWcagLevelAA;
	engine::ui::frontier::OneHandedPreset oneHandedPreset = engine::ui::frontier::kOneHandedOff;
	engine::ui::frontier::ColorVisionMode colorVisionMode = engine::ui::frontier::kColorVisionNormal;
	float highContrastGain = 1.35f;
	std::string locale{};

	[[nodiscard]] static AccessibilityProfile standard() noexcept { return AccessibilityProfile{}; }

	[[nodiscard]] static AccessibilityProfile highVisibility() {
		AccessibilityProfile p{};
		p.uiScale = 1.35f;
		p.dyslexiaFriendlySpacing = true;
		p.reducedMotion = true;
		p.highContrast = true;
		p.closedCaptionsEnabled = true;
		p.soundRadarEnabled = true;
		p.wcagLevel = engine::ui::frontier::kWcagLevelAAA;
		p.colorVisionMode = engine::ui::frontier::kColorVisionHighContrast;
		p.highContrastGain = 1.65f;
		return p;
	}

	[[nodiscard]] static AccessibilityProfile colorblindDeuteranopia() {
		AccessibilityProfile p{};
		p.uiScale = 1.15f;
		p.highContrast = true;
		p.wcagLevel = engine::ui::frontier::kWcagLevelAA;
		p.colorVisionMode = engine::ui::frontier::kColorVisionDeuteranopia;
		p.highContrastGain = 1.45f;
		return p;
	}

	[[nodiscard]] static AccessibilityProfile motorAssistLeft() {
		AccessibilityProfile p{};
		p.uiScale = 1.10f;
		p.reducedMotion = true;
		p.oneHandedPreset = engine::ui::frontier::kOneHandedLeft;
		return p;
	}
};

struct AccessibilityApplySummary {
	bool appliedToAccessibilityEngine = false;
	bool appliedToVectorUi = false;
	bool appliedToUiEngine = false;
	float effectiveUiScale = 1.0f;
	engine::ui::frontier::AccessibilityMetricsSnapshot snapshot{};
};

// ============================================================================
// ProductionAndPlatformStudio (Studio #9 of the Unified 10-Studio OrraMetal API)
//
// Strictly Zero-Cost Opt-In:
//   - All 14 subsystem slots start `nullptr` (0 B allocated, 0 tick cycles)
//   - Share ONE `engine::core::ConfigRegistry&` across every enabled slot
//   - Compiles cleanly in both pure C++20 and Objective-C++ (`#ifdef __OBJC__`)
// ============================================================================
class ProductionAndPlatformStudio {
	engine::core::ConfigRegistry* configRegistry_ = nullptr;
	ProductionAndPlatformStudioConfig studioCfg_{};
	bool initialized_ = false;

	uint64_t stepIndex_ = 0ull;
	double simTimeSec_ = 0.0;
	uint64_t multiplayerTick_ = 0ull;
	double multiplayerClockMs_ = 0.0;

	// Strictly opt-in runtime subsystem slots (nullptr = 0 B allocated, 0 tick cycles)
	std::unique_ptr<OrraDagDaemonSlot> orraDagDaemon_{};
	std::unique_ptr<AssetCookerSlot> assetCooker_{};
	std::unique_ptr<SceneEditorSlot> sceneEditor_{};
	std::unique_ptr<MultiDomainGraphsSlot> multiDomainGraphs_{};
	std::unique_ptr<ExtensibilitySlot> extensibility_{};
	std::unique_ptr<DiagnosticsSlot> diagnostics_{};
	std::unique_ptr<engine::network::services::MultiplayerLiveOpsEngine> multiplayerServices_{};
	std::unique_ptr<RollbackAndCloudSlot> rollbackAndCloud_{};
	std::unique_ptr<MediaAndPlatformSlot> mediaAndPlatform_{};
	std::unique_ptr<engine::ui::frontier::AccessibilityHapticsInputAndDiegeticUiEngine> accessibilityAndUi_{};
	std::unique_ptr<VectorUiSlot> vectorUi_{};
	std::unique_ptr<engine::input::frontier::FrontierInputAndHapticsRuntime> adaptiveHaptics_{};
	std::unique_ptr<InputActionsSlot> inputActions_{};
	std::unique_ptr<UiEngineSlot> uiEngine_{};

	void resetAllSlots() noexcept {
		orraDagDaemon_.reset();
		assetCooker_.reset();
		sceneEditor_.reset();
		multiDomainGraphs_.reset();
		extensibility_.reset();
		diagnostics_.reset();
		multiplayerServices_.reset();
		rollbackAndCloud_.reset();
		mediaAndPlatform_.reset();
		accessibilityAndUi_.reset();
		vectorUi_.reset();
		adaptiveHaptics_.reset();
		inputActions_.reset();
		uiEngine_.reset();
		stepIndex_ = 0ull;
		simTimeSec_ = 0.0;
		multiplayerTick_ = 0ull;
		multiplayerClockMs_ = 0.0;
	}

	template <class T> [[nodiscard]] StudioResult<T> notInitializedErr( std::string_view sub ) const {
		return studioErr<T>( StudioError{
			StudioErrorCode::NotInitialized,
			std::string( sub ),
			"ProductionAndPlatformStudio must be initialized before use",
		} );
	}

	[[nodiscard]] static bool asciiEqualIgnoreCase( std::string_view a, std::string_view b ) noexcept {
		if ( a.size() != b.size() ) {
			return false;
		}
		for ( size_t i = 0u; i < a.size(); ++i ) {
			const auto ca = static_cast<unsigned char>( a[i] );
			const auto cb = static_cast<unsigned char>( b[i] );
			if ( std::tolower( ca ) != std::tolower( cb ) ) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] static engine::telemetry::frontier::MemoryDomainTag
	categoryToMemoryDomain( std::string_view category ) noexcept {
		using engine::telemetry::frontier::MemoryDomainTag;
		if ( asciiEqualIgnoreCase( category, "render" ) || asciiEqualIgnoreCase( category, "gpu" ) ) {
			return MemoryDomainTag::kMemRender;
		}
		if ( asciiEqualIgnoreCase( category, "physics" ) ) {
			return MemoryDomainTag::kMemPhysics;
		}
		if ( asciiEqualIgnoreCase( category, "audio" ) ) {
			return MemoryDomainTag::kMemAudio;
		}
		if ( asciiEqualIgnoreCase( category, "streaming" ) || asciiEqualIgnoreCase( category, "portal" ) ) {
			return MemoryDomainTag::kMemStreaming;
		}
		if ( asciiEqualIgnoreCase( category, "animation" ) ) {
			return MemoryDomainTag::kMemAnimation;
		}
		if ( asciiEqualIgnoreCase( category, "weather" ) ) {
			return MemoryDomainTag::kMemWeather;
		}
		if ( asciiEqualIgnoreCase( category, "vram_texture" ) || asciiEqualIgnoreCase( category, "texture" ) ) {
			return MemoryDomainTag::kMemVramTexture;
		}
		if ( asciiEqualIgnoreCase( category, "vram_buffer" ) || asciiEqualIgnoreCase( category, "buffer" ) ) {
			return MemoryDomainTag::kMemVramBuffer;
		}
		return MemoryDomainTag::kMemGeneral;
	}

	static void scanJsonForForbiddenOsl( const engine::core::ConfigValue& val, const std::string& assetName,
										 const std::string& keyPath, engine::cooker::ValidationReport& report ) {
		if ( val.isString() ) {
			const std::string& s = val.asString();
			if ( s == "ShaderNodeScript" || s == "OSL" || s == "OslScriptNode" ) {
				report.addIssue( engine::cooker::ValidationErrorCode::ForbiddenOslShaderNode,
								 engine::cooker::ValidationSeverity::Error, assetName,
								 "Forbidden OSL shader node '" + s + "' detected at JSON path '" + keyPath + "'" );
			}
			return;
		}
		if ( val.isObject() ) {
			const engine::core::ConfigObject& obj = val.asObject();
			for ( size_t i = 0u; i < obj.size(); ++i ) {
				const engine::core::ConfigMember& m = obj.memberAt( i );
				const std::string childPath = keyPath.empty() ? m.key : ( keyPath + "." + m.key );
				scanJsonForForbiddenOsl( m.value, assetName, childPath, report );
			}
			return;
		}
		if ( val.isArray() ) {
			const engine::core::ConfigArray& arr = val.asArray();
			for ( size_t i = 0u; i < arr.size(); ++i ) {
				const std::string childPath = keyPath + "[" + std::to_string( i ) + "]";
				scanJsonForForbiddenOsl( arr[i], assetName, childPath, report );
			}
		}
	}

	[[nodiscard]] static std::string lowercaseExtension( const std::filesystem::path& p ) {
		std::string ext = p.extension().string();
		for ( char& ch : ext ) {
			ch = static_cast<char>( std::tolower( static_cast<unsigned char>( ch ) ) );
		}
		return ext;
	}

public:
	ProductionAndPlatformStudio() = default;
	ProductionAndPlatformStudio( const ProductionAndPlatformStudio& ) = delete;
	ProductionAndPlatformStudio& operator=( const ProductionAndPlatformStudio& ) = delete;
	ProductionAndPlatformStudio( ProductionAndPlatformStudio&& ) = delete;
	ProductionAndPlatformStudio& operator=( ProductionAndPlatformStudio&& ) = delete;

	// ---- Lifecycle ----

	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( engine::core::ConfigRegistry& registry ) {
		initialized_ = false;
		resetAllSlots();
		configRegistry_ = &registry;

		auto cfgRes = engine::core::loadConfig<ProductionAndPlatformStudioConfig>( registry );
		if ( !cfgRes ) {
			configRegistry_ = nullptr;
			return studioConfigErr<engine::fx::Unit>( "ProductionAndPlatformStudio", std::move( cfgRes ).error() );
		}
		studioCfg_ = cfgRes.value();
		initialized_ = true;

		auto rollbackAndFail = [&]( StudioError err ) -> StudioResult<engine::fx::Unit> {
			initialized_ = false;
			resetAllSlots();
			configRegistry_ = nullptr;
			return studioErr<engine::fx::Unit>( std::move( err ) );
		};

		if ( studioCfg_.enableOrraDagDaemonOnInit ) {
			if ( auto res = enableOrraDagDaemon(); !res ) {
				return rollbackAndFail( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableAssetCookerOnInit ) {
			if ( auto res = enableAssetCooker(); !res ) {
				return rollbackAndFail( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableSceneEditorOnInit ) {
			if ( auto res = enableSceneEditor(); !res ) {
				return rollbackAndFail( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableMultiDomainGraphsOnInit ) {
			if ( auto res = enableMultiDomainGraphs(); !res ) {
				return rollbackAndFail( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableExtensibilityOnInit ) {
			if ( auto res = enableExtensibility(); !res ) {
				return rollbackAndFail( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableDiagnosticsOnInit ) {
			if ( auto res = enableDiagnostics(); !res ) {
				return rollbackAndFail( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableMultiplayerServicesOnInit ) {
			if ( auto res = enableMultiplayerServices(); !res ) {
				return rollbackAndFail( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableRollbackAndCloudOnInit ) {
			if ( auto res = enableRollbackAndCloud(); !res ) {
				return rollbackAndFail( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableMediaAndPlatformOnInit ) {
			if ( auto res = enableMediaAndPlatform(); !res ) {
				return rollbackAndFail( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableAccessibilityAndUiOnInit ) {
			if ( auto res = enableAccessibilityAndUi(); !res ) {
				return rollbackAndFail( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableVectorUiOnInit ) {
			if ( auto res = enableVectorUi(); !res ) {
				return rollbackAndFail( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableAdaptiveHapticsOnInit ) {
			if ( auto res = enableAdaptiveHaptics(); !res ) {
				return rollbackAndFail( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableInputActionsOnInit ) {
			if ( auto res = enableInputActions(); !res ) {
				return rollbackAndFail( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableUiEngineOnInit ) {
			if ( auto res = enableUiEngine(); !res ) {
				return rollbackAndFail( std::move( res ).error() );
			}
		}

		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( CoreStudio& core ) {
		return initialize( core.configs() );
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] const ProductionAndPlatformStudioConfig& config() const noexcept { return studioCfg_; }

	[[nodiscard]] uint32_t activeSubsystemCount() const noexcept {
		uint32_t count = 0u;
		count += orraDagDaemon_ != nullptr ? 1u : 0u;
		count += assetCooker_ != nullptr ? 1u : 0u;
		count += sceneEditor_ != nullptr ? 1u : 0u;
		count += multiDomainGraphs_ != nullptr ? 1u : 0u;
		count += extensibility_ != nullptr ? 1u : 0u;
		count += diagnostics_ != nullptr ? 1u : 0u;
		count += multiplayerServices_ != nullptr ? 1u : 0u;
		count += rollbackAndCloud_ != nullptr ? 1u : 0u;
		count += mediaAndPlatform_ != nullptr ? 1u : 0u;
		count += accessibilityAndUi_ != nullptr ? 1u : 0u;
		count += vectorUi_ != nullptr ? 1u : 0u;
		count += adaptiveHaptics_ != nullptr ? 1u : 0u;
		count += inputActions_ != nullptr ? 1u : 0u;
		count += uiEngine_ != nullptr ? 1u : 0u;
		return count;
	}

	// ========================================================================
	// Consistent Zero-Cost Lazy Opt-In `enable*()` API (All Share One Registry)
	// ========================================================================

	// 1. OrraDag Incremental Daemon, Hot-Reload, Remote CAS & Bisect
	[[nodiscard]] StudioResult<OrraDagDaemonSlot*>
	enableOrraDagDaemon( std::filesystem::path workspaceRoot = {} ) {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return notInitializedErr<OrraDagDaemonSlot*>( "ProductionAndPlatformStudio.OrraDagDaemon" );
		}
		if ( orraDagDaemon_ == nullptr ) {
			auto bundle = engine::core::loadConfigBundle<engine::build::OrraDagConfig,
														 engine::build::OrraDagFrontierConfig>( *configRegistry_ );
			if ( !bundle ) {
				return studioConfigErr<OrraDagDaemonSlot*>( "ProductionAndPlatformStudio.OrraDagDaemon",
															std::move( bundle ).error() );
			}
			auto slot = std::make_unique<OrraDagDaemonSlot>();
			auto cfgSt = slot->configure( std::get<engine::build::OrraDagConfig>( bundle.value() ),
										  std::get<engine::build::OrraDagFrontierConfig>( bundle.value() ),
										  std::move( workspaceRoot ) );
			if ( !cfgSt ) {
				return studioErr<OrraDagDaemonSlot*>( std::move( cfgSt ).error() );
			}
			orraDagDaemon_ = std::move( slot );
		} else if ( !workspaceRoot.empty() && !orraDagDaemon_->watcherDaemon.isOpen() ) {
			auto cfgSt = orraDagDaemon_->configure( orraDagDaemon_->dagConfig, orraDagDaemon_->frontierConfig,
													std::move( workspaceRoot ) );
			if ( !cfgSt ) {
				return studioErr<OrraDagDaemonSlot*>( std::move( cfgSt ).error() );
			}
		}
		return studioOk<OrraDagDaemonSlot*>( orraDagDaemon_.get() );
	}

	// 2. Native GPU Asset Cooker & Asset Integrity Validator
	[[nodiscard]] StudioResult<AssetCookerSlot*> enableAssetCooker() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return notInitializedErr<AssetCookerSlot*>( "ProductionAndPlatformStudio.AssetCooker" );
		}
		if ( assetCooker_ == nullptr ) {
			auto bundle = engine::core::loadConfigBundle<engine::cooker::AssetCookerConfig,
														 engine::cooker::NativeGpuAssetCookerConfig,
														 engine::cooker::AssetValidatorConfig>( *configRegistry_ );
			if ( !bundle ) {
				return studioConfigErr<AssetCookerSlot*>( "ProductionAndPlatformStudio.AssetCooker",
														  std::move( bundle ).error() );
			}
			assetCooker_ = std::make_unique<AssetCookerSlot>(
				std::get<engine::cooker::AssetCookerConfig>( bundle.value() ),
				std::get<engine::cooker::NativeGpuAssetCookerConfig>( bundle.value() ),
				std::get<engine::cooker::AssetValidatorConfig>( bundle.value() ) );
		}
		return studioOk<AssetCookerSlot*>( assetCooker_.get() );
	}

	// 3. Scene Editor, Nested Prefabs, Transactional Undo & Collaborative CRDT
	[[nodiscard]] StudioResult<SceneEditorSlot*> enableSceneEditor( uint32_t localPeerId = 0u ) {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return notInitializedErr<SceneEditorSlot*>( "ProductionAndPlatformStudio.SceneEditor" );
		}
		if ( sceneEditor_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::tools::editor::SceneEditorAndPrefabCoreConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<SceneEditorSlot*>( "ProductionAndPlatformStudio.SceneEditor",
														  std::move( cfg ).error() );
			}
			const uint32_t effectivePeerId =
				( localPeerId != 0u ) ? localPeerId : studioCfg_.defaultEditorPeerId;
			sceneEditor_ = std::make_unique<SceneEditorSlot>( cfg.value(), effectivePeerId );
		}
		return studioOk<SceneEditorSlot*>( sceneEditor_.get() );
	}

	// 4. Multi-Domain Graphs, Open Assets (USD/glTF/VDB) & Telemetry Histograms/Heatmaps
	[[nodiscard]] StudioResult<MultiDomainGraphsSlot*> enableMultiDomainGraphs() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return notInitializedErr<MultiDomainGraphsSlot*>( "ProductionAndPlatformStudio.MultiDomainGraphs" );
		}
		if ( multiDomainGraphs_ == nullptr ) {
			auto cfg =
				engine::core::loadConfig<engine::tools::frontier::MultiDomainGraphsOpenAssetsAndTelemetryConfig>(
					*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<MultiDomainGraphsSlot*>( "ProductionAndPlatformStudio.MultiDomainGraphs",
																std::move( cfg ).error() );
			}
			multiDomainGraphs_ = std::make_unique<MultiDomainGraphsSlot>( cfg.value() );
		}
		return studioOk<MultiDomainGraphsSlot*>( multiDomainGraphs_.get() );
	}

	// 5. Cross-Platform Patching, I18n, Reflection & Sandboxed Scripting VM
	[[nodiscard]] StudioResult<ExtensibilitySlot*> enableExtensibility( uint32_t scriptCapabilities = 0u ) {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return notInitializedErr<ExtensibilitySlot*>( "ProductionAndPlatformStudio.Extensibility" );
		}
		if ( extensibility_ == nullptr ) {
			auto cfg =
				engine::core::loadConfig<engine::core::extensibility::CrossPlatformI18nReflectionAndScriptingConfig>(
					*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<ExtensibilitySlot*>( "ProductionAndPlatformStudio.Extensibility",
															std::move( cfg ).error() );
			}
			extensibility_ = std::make_unique<ExtensibilitySlot>( cfg.value(), scriptCapabilities );
		}
		return studioOk<ExtensibilitySlot*>( extensibility_.get() );
	}

	// 6. Crash, Memory/VRAM Leak & Perfetto Diagnostics + Profiler, Console & DebugDraw
	[[nodiscard]] StudioResult<DiagnosticsSlot*> enableDiagnostics() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return notInitializedErr<DiagnosticsSlot*>( "ProductionAndPlatformStudio.Diagnostics" );
		}
		if ( diagnostics_ == nullptr ) {
			auto bundle = engine::core::loadConfigBundle<
				engine::telemetry::frontier::CrashMemoryAndPerfettoDiagnosticsConfig,
				engine::telemetry::ProfilerConfig, engine::telemetry::ConsoleConfig,
				engine::telemetry::DebugDrawConfig>( *configRegistry_ );
			if ( !bundle ) {
				return studioConfigErr<DiagnosticsSlot*>( "ProductionAndPlatformStudio.Diagnostics",
														  std::move( bundle ).error() );
			}
			diagnostics_ = std::make_unique<DiagnosticsSlot>(
				std::get<engine::telemetry::frontier::CrashMemoryAndPerfettoDiagnosticsConfig>( bundle.value() ),
				std::get<engine::telemetry::ProfilerConfig>( bundle.value() ),
				std::get<engine::telemetry::ConsoleConfig>( bundle.value() ),
				std::get<engine::telemetry::DebugDrawConfig>( bundle.value() ) );
		}
		return studioOk<DiagnosticsSlot*>( diagnostics_.get() );
	}

	// 7. Multiplayer Services (Proximity VoIP, Spatial AOI, Server Meshing, Lag-Comp & Anti-Cheat)
	[[nodiscard]] StudioResult<engine::network::services::MultiplayerLiveOpsEngine*>
	enableMultiplayerServices() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return notInitializedErr<engine::network::services::MultiplayerLiveOpsEngine*>(
				"ProductionAndPlatformStudio.MultiplayerServices" );
		}
		if ( multiplayerServices_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::network::services::MultiplayerVoipAoiAndLagCompConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::network::services::MultiplayerLiveOpsEngine*>(
					"ProductionAndPlatformStudio.MultiplayerServices", std::move( cfg ).error() );
			}
			auto eng = std::make_unique<engine::network::services::MultiplayerLiveOpsEngine>();
			auto initRes = eng->initialize( cfg.value() );
			if ( !initRes ) {
				return studioErr<engine::network::services::MultiplayerLiveOpsEngine*>( StudioError{
					StudioErrorCode::NetworkFailure,
					"ProductionAndPlatformStudio.MultiplayerServices",
					std::string( "MultiplayerLiveOpsEngine::initialize failed: " ) +
						std::string( engine::network::services::multiplayerServiceErrorName( initRes.error() ) ),
				} );
			}
			multiplayerServices_ = std::move( eng );
		}
		return studioOk<engine::network::services::MultiplayerLiveOpsEngine*>( multiplayerServices_.get() );
	}

	// 8. Rollback Netcode, MMO AOI, CRDT Cloud Saves, UGC Verifier & Portal Streaming
	[[nodiscard]] StudioResult<RollbackAndCloudSlot*> enableRollbackAndCloud( uint32_t initialWorldId = 0u ) {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return notInitializedErr<RollbackAndCloudSlot*>( "ProductionAndPlatformStudio.RollbackAndCloud" );
		}
		if ( rollbackAndCloud_ == nullptr ) {
			auto cfg =
				engine::core::loadConfig<engine::network::frontier::RollbackNetcodeCloudAndPortalStreamingConfig>(
					*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<RollbackAndCloudSlot*>( "ProductionAndPlatformStudio.RollbackAndCloud",
															   std::move( cfg ).error() );
			}
			const uint32_t effectiveWorldId =
				( initialWorldId != 0u ) ? initialWorldId : studioCfg_.defaultInitialWorldId;
			auto slot = std::make_unique<RollbackAndCloudSlot>();
			if ( auto res = slot->initialize( cfg.value(), effectiveWorldId ); !res ) {
				return studioErr<RollbackAndCloudSlot*>( std::move( res ).error() );
			}
			rollbackAndCloud_ = std::move( slot );
		}
		return studioOk<RollbackAndCloudSlot*>( rollbackAndCloud_.get() );
	}

	// 9. Media Codecs, Apple Silicon Thermal/ProMotion Governor, Gamepad Router, Cloud-Save & Achievements
	[[nodiscard]] StudioResult<MediaAndPlatformSlot*> enableMediaAndPlatform() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return notInitializedErr<MediaAndPlatformSlot*>( "ProductionAndPlatformStudio.MediaAndPlatform" );
		}
		if ( mediaAndPlatform_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::platform::MediaCodecAndPlatformServicesConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<MediaAndPlatformSlot*>( "ProductionAndPlatformStudio.MediaAndPlatform",
															   std::move( cfg ).error() );
			}
			mediaAndPlatform_ = std::make_unique<MediaAndPlatformSlot>( cfg.value() );
		}
		return studioOk<MediaAndPlatformSlot*>( mediaAndPlatform_.get() );
	}

	// 10. Frontier Accessibility, AHAP Haptics, Multi-Modal Input & Diegetic/Immediate UI
	[[nodiscard]] StudioResult<engine::ui::frontier::AccessibilityHapticsInputAndDiegeticUiEngine*>
	enableAccessibilityAndUi() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return notInitializedErr<engine::ui::frontier::AccessibilityHapticsInputAndDiegeticUiEngine*>(
				"ProductionAndPlatformStudio.AccessibilityAndUi" );
		}
		if ( accessibilityAndUi_ == nullptr ) {
			auto cfg =
				engine::core::loadConfig<engine::ui::frontier::AccessibilityHapticsInputAndDiegeticUiConfig>(
					*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::ui::frontier::AccessibilityHapticsInputAndDiegeticUiEngine*>(
					"ProductionAndPlatformStudio.AccessibilityAndUi", std::move( cfg ).error() );
			}
			auto eng = std::make_unique<engine::ui::frontier::AccessibilityHapticsInputAndDiegeticUiEngine>();
			eng->configure( cfg.value() );
			eng->accessibility().setUiScale( studioCfg_.defaultAccessibilityScale );
			accessibilityAndUi_ = std::move( eng );
		}
		return studioOk<engine::ui::frontier::AccessibilityHapticsInputAndDiegeticUiEngine*>(
			accessibilityAndUi_.get() );
	}

	// 11. Resolution-Independent Vector SDF UI, BiDi Text Shaping, Skyline Atlas & Accessibility Tree
	[[nodiscard]] StudioResult<VectorUiSlot*> enableVectorUi() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return notInitializedErr<VectorUiSlot*>( "ProductionAndPlatformStudio.VectorUi" );
		}
		if ( vectorUi_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::ui::frontier::VectorSdfAndBidiUiConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<VectorUiSlot*>( "ProductionAndPlatformStudio.VectorUi",
													   std::move( cfg ).error() );
			}
			vectorUi_ = std::make_unique<VectorUiSlot>( cfg.value() );
		}
		return studioOk<VectorUiSlot*>( vectorUi_.get() );
	}

	// 12. Subframe Input Stream, Adaptive Triggers, HD Voice-Coil Haptics & Multi-Device Remapper
	[[nodiscard]] StudioResult<engine::input::frontier::FrontierInputAndHapticsRuntime*>
	enableAdaptiveHaptics() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return notInitializedErr<engine::input::frontier::FrontierInputAndHapticsRuntime*>(
				"ProductionAndPlatformStudio.AdaptiveHaptics" );
		}
		if ( adaptiveHaptics_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::input::frontier::AdaptiveHapticsAndSubframeInputConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::input::frontier::FrontierInputAndHapticsRuntime*>(
					"ProductionAndPlatformStudio.AdaptiveHaptics", std::move( cfg ).error() );
			}
			auto rt = std::make_unique<engine::input::frontier::FrontierInputAndHapticsRuntime>();
			rt->configure( cfg.value() );
			adaptiveHaptics_ = std::move( rt );
		}
		return studioOk<engine::input::frontier::FrontierInputAndHapticsRuntime*>( adaptiveHaptics_.get() );
	}

	// 13. Context-Stack Input Action System & Dual-Motor Procedural Haptics Synthesizer
	[[nodiscard]] StudioResult<InputActionsSlot*> enableInputActions() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return notInitializedErr<InputActionsSlot*>( "ProductionAndPlatformStudio.InputActions" );
		}
		if ( inputActions_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::input::InputActionSystemConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<InputActionsSlot*>( "ProductionAndPlatformStudio.InputActions",
														   std::move( cfg ).error() );
			}
			inputActions_ = std::make_unique<InputActionsSlot>( cfg.value() );
		}
		return studioOk<InputActionsSlot*>( inputActions_.get() );
	}

	// 14. Retained Flexbox UI Engine, Localization Table & Single-Draw Metal Renderer
	[[nodiscard]] StudioResult<UiEngineSlot*> enableUiEngine() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return notInitializedErr<UiEngineSlot*>( "ProductionAndPlatformStudio.UiEngine" );
		}
		if ( uiEngine_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::ui::UiEngineConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<UiEngineSlot*>( "ProductionAndPlatformStudio.UiEngine",
													   std::move( cfg ).error() );
			}
			auto slot = std::make_unique<UiEngineSlot>( cfg.value() );
			slot->layout.setAccessibilityScale( studioCfg_.defaultAccessibilityScale );
			uiEngine_ = std::move( slot );
		}
		return studioOk<UiEngineSlot*>( uiEngine_.get() );
	}

	// ========================================================================
	// Ergonomic Suite Bundles
	// ========================================================================

	// Diagnostics + SceneEditor + MultiDomainGraphs + OrraDagDaemon
	[[nodiscard]] StudioResult<DevToolsSuiteHandles>
	enableDevToolsSuite( std::filesystem::path workspaceRoot = {}, uint32_t editorPeerId = 0u ) {
		if ( !initialized_ ) {
			return notInitializedErr<DevToolsSuiteHandles>( "ProductionAndPlatformStudio.DevToolsSuite" );
		}
		auto diagRes = enableDiagnostics();
		if ( !diagRes ) {
			return studioErr<DevToolsSuiteHandles>( std::move( diagRes ).error() );
		}
		auto edRes = enableSceneEditor( editorPeerId );
		if ( !edRes ) {
			return studioErr<DevToolsSuiteHandles>( std::move( edRes ).error() );
		}
		auto mdgRes = enableMultiDomainGraphs();
		if ( !mdgRes ) {
			return studioErr<DevToolsSuiteHandles>( std::move( mdgRes ).error() );
		}
		auto dagRes = enableOrraDagDaemon( std::move( workspaceRoot ) );
		if ( !dagRes ) {
			return studioErr<DevToolsSuiteHandles>( std::move( dagRes ).error() );
		}
		return studioOk<DevToolsSuiteHandles>( DevToolsSuiteHandles{
			diagRes.value(),
			edRes.value(),
			mdgRes.value(),
			dagRes.value(),
		} );
	}

	// MultiplayerServices + RollbackAndCloud + MediaAndPlatform
	[[nodiscard]] StudioResult<OnlineServicesSuiteHandles>
	enableOnlineServicesSuite( uint32_t initialWorldId = 0u ) {
		if ( !initialized_ ) {
			return notInitializedErr<OnlineServicesSuiteHandles>(
				"ProductionAndPlatformStudio.OnlineServicesSuite" );
		}
		auto mpRes = enableMultiplayerServices();
		if ( !mpRes ) {
			return studioErr<OnlineServicesSuiteHandles>( std::move( mpRes ).error() );
		}
		auto rbRes = enableRollbackAndCloud( initialWorldId );
		if ( !rbRes ) {
			return studioErr<OnlineServicesSuiteHandles>( std::move( rbRes ).error() );
		}
		auto platRes = enableMediaAndPlatform();
		if ( !platRes ) {
			return studioErr<OnlineServicesSuiteHandles>( std::move( platRes ).error() );
		}
		return studioOk<OnlineServicesSuiteHandles>( OnlineServicesSuiteHandles{
			mpRes.value(),
			rbRes.value(),
			platRes.value(),
		} );
	}

	// InputActions + AdaptiveHaptics + AccessibilityAndUi + VectorUi + UiEngine
	[[nodiscard]] StudioResult<PlayerInterfaceSuiteHandles> enablePlayerInterfaceSuite() {
		if ( !initialized_ ) {
			return notInitializedErr<PlayerInterfaceSuiteHandles>(
				"ProductionAndPlatformStudio.PlayerInterfaceSuite" );
		}
		auto inRes = enableInputActions();
		if ( !inRes ) {
			return studioErr<PlayerInterfaceSuiteHandles>( std::move( inRes ).error() );
		}
		auto hapRes = enableAdaptiveHaptics();
		if ( !hapRes ) {
			return studioErr<PlayerInterfaceSuiteHandles>( std::move( hapRes ).error() );
		}
		auto a11yRes = enableAccessibilityAndUi();
		if ( !a11yRes ) {
			return studioErr<PlayerInterfaceSuiteHandles>( std::move( a11yRes ).error() );
		}
		auto vecRes = enableVectorUi();
		if ( !vecRes ) {
			return studioErr<PlayerInterfaceSuiteHandles>( std::move( vecRes ).error() );
		}
		auto uiRes = enableUiEngine();
		if ( !uiRes ) {
			return studioErr<PlayerInterfaceSuiteHandles>( std::move( uiRes ).error() );
		}
		return studioOk<PlayerInterfaceSuiteHandles>( PlayerInterfaceSuiteHandles{
			inRes.value(),
			hapRes.value(),
			a11yRes.value(),
			vecRes.value(),
			uiRes.value(),
		} );
	}

	// ========================================================================
	// Optional Metal / Objective-C++ Hardware Initializers
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<engine::platform::VideoToolboxHardwareCodec*>
	initializeVideoToolboxCodec( id<MTLDevice> device ) {
		if ( !initialized_ ) {
			return notInitializedErr<engine::platform::VideoToolboxHardwareCodec*>(
				"ProductionAndPlatformStudio.VideoCodec" );
		}
		if ( mediaAndPlatform_ == nullptr ) {
			return studioErr<engine::platform::VideoToolboxHardwareCodec*>( StudioError{
				StudioErrorCode::PlatformFailure,
				"ProductionAndPlatformStudio.VideoCodec",
				"enableMediaAndPlatform() must be called before initializeVideoToolboxCodec()",
			} );
		}
		const OSStatus st = mediaAndPlatform_->videoCodec.initialize( device, mediaAndPlatform_->config );
		if ( st != noErr ) {
			return studioErr<engine::platform::VideoToolboxHardwareCodec*>( StudioError{
				StudioErrorCode::PlatformFailure,
				"ProductionAndPlatformStudio.VideoCodec",
				"VideoToolboxHardwareCodec::initialize failed with OSStatus " +
					std::to_string( static_cast<long long>( st ) ),
			} );
		}
		return studioOk<engine::platform::VideoToolboxHardwareCodec*>( &mediaAndPlatform_->videoCodec );
	}

	[[nodiscard]] StudioResult<engine::ui::UiMetalRenderer*>
	initializeUiMetalRenderer( id<MTLDevice> device, id<MTLLibrary> library,
							   MTLPixelFormat targetFormat = MTLPixelFormatRGBA16Float ) {
		if ( !initialized_ ) {
			return notInitializedErr<engine::ui::UiMetalRenderer*>( "ProductionAndPlatformStudio.UiMetalRenderer" );
		}
		if ( uiEngine_ == nullptr ) {
			return studioErr<engine::ui::UiMetalRenderer*>( StudioError{
				StudioErrorCode::UiFailure,
				"ProductionAndPlatformStudio.UiMetalRenderer",
				"enableUiEngine() must be called before initializeUiMetalRenderer()",
			} );
		}
		std::string errMsg;
		if ( !uiEngine_->metalRenderer.initialize( device, library, uiEngine_->config, targetFormat, &errMsg ) ) {
			return studioErr<engine::ui::UiMetalRenderer*>( StudioError{
				StudioErrorCode::UiFailure,
				"ProductionAndPlatformStudio.UiMetalRenderer",
				errMsg.empty() ? std::string( "UiMetalRenderer::initialize failed" ) : std::move( errMsg ),
			} );
		}
		return studioOk<engine::ui::UiMetalRenderer*>( &uiEngine_->metalRenderer );
	}

#if defined( __APPLE__ )
	[[nodiscard]] StudioResult<engine::tools::editor::ViewportIdPickGpuEngine*>
	initializeViewportIdPickGpu( id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLLibrary> library ) {
		if ( !initialized_ ) {
			return notInitializedErr<engine::tools::editor::ViewportIdPickGpuEngine*>(
				"ProductionAndPlatformStudio.ViewportIdPick" );
		}
		if ( sceneEditor_ == nullptr ) {
			return studioErr<engine::tools::editor::ViewportIdPickGpuEngine*>( StudioError{
				StudioErrorCode::EditorFailure,
				"ProductionAndPlatformStudio.ViewportIdPick",
				"enableSceneEditor() must be called before initializeViewportIdPickGpu()",
			} );
		}
		try {
			sceneEditor_->idPickGpu.init( device, queue, library, sceneEditor_->config );
		} catch ( const std::exception& ex ) {
			return studioErr<engine::tools::editor::ViewportIdPickGpuEngine*>( StudioError{
				StudioErrorCode::EditorFailure,
				"ProductionAndPlatformStudio.ViewportIdPick",
				std::string( "ViewportIdPickGpuEngine::init failed: " ) + ex.what(),
			} );
		}
		return studioOk<engine::tools::editor::ViewportIdPickGpuEngine*>( &sceneEditor_->idPickGpu );
	}
#endif
#endif // __OBJC__

	// ========================================================================
	// Real Unified `step()` Orchestrating All Active Production/Platform Slots
	// ========================================================================

	[[nodiscard]] ProductionStepSummary step( engine::units::Seconds dt,
											  const ProductionStepInput& input = {} ) {
		ProductionStepSummary out{};
		const float dtSec = dt.raw();
		if ( !initialized_ || !std::isfinite( dtSec ) || dtSec <= 0.0f ) {
			return out;
		}

		const float effectiveFrameMs =
			( std::isfinite( input.measuredFrameTimeMs ) && input.measuredFrameTimeMs > 0.0f )
				? input.measuredFrameTimeMs
				: ( dtSec * 1000.0f );

		{
			[[maybe_unused]] StudioPerfettoZone frameZone =
				( diagnostics_ != nullptr && studioCfg_.recordStepPerfettoZones )
					? scopedPerfettoZone( "ProductionStudio.Step", "studio" )
					: StudioPerfettoZone{};

			++stepIndex_;
			simTimeSec_ += static_cast<double>( dtSec );
			out.stepIndex = stepIndex_;
			out.simTimeSec = simTimeSec_;

			// 1. Diagnostics: FlightRecorder breadcrumb, Perfetto counters & DebugDraw lifetime tick
			if ( diagnostics_ != nullptr ) {
				diagnostics_->debugDraw.tick( dtSec );
				auto& diag = diagnostics_->crashAndPerfetto;
				if ( diag.isEnabled() ) {
					(void)diag.crashHandler().recordBreadcrumb(
						engine::telemetry::frontier::MemoryDomainTag::kMemGeneral, "ProductionStudio.Step" );
					diag.timeline().recordCounter( "ProductionStepDtMs", effectiveFrameMs );
					if ( studioCfg_.publishMemoryCountersEachStep ) {
						diag.publishMemoryCountersToPerfetto();
					}
				}
				out.diagnosticsStepped = true;
			}

			// 2. OrraDag Daemon: non-blocking kqueue / Merkle file-watcher poll
			if ( orraDagDaemon_ != nullptr && orraDagDaemon_->watcherDaemon.isOpen() ) {
				const uint32_t timeoutMs =
					input.daemonPollTimeoutMs.value_or( studioCfg_.defaultDaemonPollTimeoutMs );
				auto scanRes = orraDagDaemon_->watcherDaemon.pollAndComputeAffectedNodes( timeoutMs );
				out.daemonPolled = true;
				if ( scanRes ) {
					out.daemonDirtyEventCount = static_cast<uint32_t>( scanRes.value().dirtyEvents.size() );
					out.daemonAffectedNodeCount = static_cast<uint32_t>( scanRes.value().affectedNodes.size() );
				}
			}

			// 3. Multi-Domain Graphs & Fleet Telemetry: HDR latency histogram & optional spatial heatmap
			if ( multiDomainGraphs_ != nullptr ) {
				(void)multiDomainGraphs_->latencyHistogram.record( static_cast<double>( effectiveFrameMs ) *
																   1000.0 );
				if ( input.telemetryWorldPosM.has_value() ) {
					const simd_float3 p = input.telemetryWorldPosM->raw();
					(void)multiDomainGraphs_->spatialHeatmap.recordFrameSample(
						engine::tools::frontier::Vec3f{ p.x, p.y, p.z }, effectiveFrameMs, input.frameDrawCalls );
				}
				out.multiDomainTelemetryRecorded = true;
			}

			// 4. Multiplayer Services: AOI / VoIP / Lag-Comp / Anti-Cheat monotonic clock & live counters
			if ( multiplayerServices_ != nullptr && multiplayerServices_->isEnabled() ) {
				++multiplayerTick_;
				multiplayerClockMs_ += static_cast<double>( dtSec ) * 1000.0;
				out.multiplayerClockStepped = true;
				out.multiplayerTick = multiplayerTick_;
				out.multiplayerClockMs = multiplayerClockMs_;
				out.multiplayerAoiEntities = multiplayerServices_->activeAoiEntityCount();
				out.multiplayerRewindTracks = multiplayerServices_->activeRewindTrackCount();
				out.multiplayerAntiCheatClients = multiplayerServices_->activeAntiCheatClientCount();
			} else {
				out.multiplayerTick = multiplayerTick_;
				out.multiplayerClockMs = multiplayerClockMs_;
			}

			// 5. Media & Platform Services: Apple Silicon thermal / battery / ProMotion governor
			if ( mediaAndPlatform_ != nullptr ) {
				out.activePlatformBudget = mediaAndPlatform_->thermalGovernor.update(
					input.thermalState, input.onBattery, effectiveFrameMs, static_cast<double>( dtSec ) );
				out.platformThermalStepped = true;
			}

			// 6. Input Action System & Dual-Motor Procedural Haptics Synthesizer
			if ( inputActions_ != nullptr ) {
				if ( input.rawInput.has_value() ) {
					inputActions_->actions.update( *input.rawInput, dtSec );
				}
				out.dualMotorHaptics = inputActions_->haptics.update( dtSec );
				out.inputActionsStepped = true;
			}

			// 7. Frontier Adaptive Haptics & Trigger Evaluation (zero-alloc stack scratch buffer)
			if ( adaptiveHaptics_ != nullptr ) {
				const size_t renderFrames =
					std::clamp<size_t>( static_cast<size_t>( studioCfg_.defaultHapticsRenderFrames ), 1u, 256u );
				std::array<float, 256> outL{};
				std::array<float, 256> outR{};
				adaptiveHaptics_->haptics.renderStereoBlock( std::span<float>( outL.data(), renderFrames ),
															 std::span<float>( outR.data(), renderFrames ) );
				float peakL = 0.0f;
				float peakR = 0.0f;
				for ( size_t i = 0u; i < renderFrames; ++i ) {
					peakL = std::max( peakL, std::fabs( outL[i] ) );
					peakR = std::max( peakR, std::fabs( outR[i] ) );
				}
				out.adaptiveHapticsPeakL = peakL;
				out.adaptiveHapticsPeakR = peakR;
				out.leftTriggerForceN =
					adaptiveHaptics_->triggers
						.evaluate( engine::input::frontier::TriggerSide::Left, input.leftTriggerPull01, 0.0f,
								   simTimeSec_ )
						.forceNewtons;
				out.rightTriggerForceN =
					adaptiveHaptics_->triggers
						.evaluate( engine::input::frontier::TriggerSide::Right, input.rightTriggerPull01, 0.0f,
								   simTimeSec_ )
						.forceNewtons;
				out.adaptiveHapticsStepped = true;
			}

			// 8. Accessibility, Sound Radar, Captions & Diegetic UI frame tick
			if ( accessibilityAndUi_ != nullptr ) {
				accessibilityAndUi_->tick( dtSec, simTimeSec_ );
				out.accessibilityAndUiStepped = true;
			}

			// 9. Retained Flexbox UI Engine layout solve (when caller supplies root & viewport)
			if ( uiEngine_ != nullptr && input.uiRootNode.has_value() && input.uiViewportWidthPx > 0.0f &&
				 input.uiViewportHeightPx > 0.0f ) {
				uiEngine_->layout.solveLayout( *input.uiRootNode, input.uiViewportWidthPx,
											   input.uiViewportHeightPx );
				out.uiLayoutSolved = true;
			}
		}

		// Capture updated diagnostics counters AFTER the frame Perfetto zone closes cleanly!
		if ( diagnostics_ != nullptr ) {
			const auto& diag = diagnostics_->crashAndPerfetto;
			out.perfettoEventsTotal = diag.timeline().totalEventsWritten();
			out.flightRecorderBreadcrumbsTotal = diag.crashHandler().flightRecorder().totalBreadcrumbsRecorded();
			out.trackedLiveBytes = diag.memoryProfiler().liveBytes();
			out.trackedLiveVramBytes = diag.memoryProfiler().liveVramBytes();
		}

		return out;
	}

	// ========================================================================
	// Fluent Cross-Subsystem Recipes
	// ========================================================================

	// Zero-alloc wait-free diagnostic breadcrumb (no-op safe when Diagnostics is disabled!)
	uint64_t recordDiagnosticBreadcrumb( std::string_view category, std::string_view message ) noexcept {
		if ( diagnostics_ == nullptr || !diagnostics_->crashAndPerfetto.isEnabled() ) {
			return 0ull;
		}
		const auto domain = categoryToMemoryDomain( category );
		char formatted[engine::telemetry::frontier::kFlightBreadcrumbMessageBytes]{};
		size_t pos = 0u;
		const size_t maxChars = sizeof( formatted ) - 1u;
		auto appendView = [&]( std::string_view sv ) noexcept {
			const size_t rem = ( pos < maxChars ) ? ( maxChars - pos ) : 0u;
			const size_t n = std::min( rem, sv.size() );
			if ( n > 0u ) {
				std::memcpy( formatted + pos, sv.data(), n );
				pos += n;
			}
		};
		if ( !category.empty() ) {
			appendView( category );
			appendView( ": " );
		}
		appendView( message.empty() ? std::string_view( "event" ) : message );
		formatted[pos] = '\0';

		const std::string_view combined( formatted, pos );
		const uint32_t catHash = engine::telemetry::frontier::hashDiagnosticsString32( category );
		diagnostics_->crashAndPerfetto.timeline().recordInstant( combined, catHash );
		return diagnostics_->crashAndPerfetto.crashHandler().recordBreadcrumb( domain, combined );
	}

	uint64_t recordDiagnosticBreadcrumb(
		engine::telemetry::frontier::MemoryDomainTag domain, std::string_view message,
		uint8_t flags = engine::telemetry::frontier::kBreadcrumbFlagNone ) noexcept {
		if ( diagnostics_ == nullptr || !diagnostics_->crashAndPerfetto.isEnabled() ) {
			return 0ull;
		}
		diagnostics_->crashAndPerfetto.timeline().recordInstant(
			message, engine::telemetry::frontier::hashDiagnosticsString32(
						 engine::telemetry::frontier::memoryDomainName( domain ) ) );
		return diagnostics_->crashAndPerfetto.crashHandler().recordBreadcrumb( domain, message, flags );
	}

	// Zero-alloc RAII Perfetto span helper (no-op safe when Diagnostics is disabled!)
	[[nodiscard]] StudioPerfettoZone scopedPerfettoZone( std::string_view name,
														 std::string_view category = "studio" ) noexcept {
		if ( diagnostics_ == nullptr || !diagnostics_->crashAndPerfetto.isEnabled() ) {
			return StudioPerfettoZone{};
		}
		return StudioPerfettoZone( &diagnostics_->crashAndPerfetto.timeline(), name,
								   engine::telemetry::frontier::hashDiagnosticsString32( category ) );
	}

	// On-disk asset audit covering ORCK v1, ORCK v2 (with full chunk CRC32/SHA-256 verification),
	// strict JSON + nested OSL shader-node rejection, glTF/GLB & USDA header checks.
	[[nodiscard]] StudioResult<engine::cooker::ValidationReport>
	validateAssetPath( const std::filesystem::path& assetPath ) const {
		if ( !initialized_ ) {
			return notInitializedErr<engine::cooker::ValidationReport>(
				"ProductionAndPlatformStudio.AssetValidator" );
		}
		if ( assetCooker_ == nullptr ) {
			return studioErr<engine::cooker::ValidationReport>( StudioError{
				StudioErrorCode::CookerFailure,
				"ProductionAndPlatformStudio.AssetValidator",
				"enableAssetCooker() must be called before validateAssetPath()",
			} );
		}
		if ( assetPath.empty() ) {
			return studioErr<engine::cooker::ValidationReport>( StudioError{
				StudioErrorCode::InvalidArgument,
				"ProductionAndPlatformStudio.AssetValidator",
				"assetPath must not be empty",
			} );
		}

		std::error_code ec;
		if ( !std::filesystem::exists( assetPath, ec ) || !std::filesystem::is_regular_file( assetPath, ec ) ) {
			return studioErr<engine::cooker::ValidationReport>( StudioError{
				StudioErrorCode::CookerFailure,
				"ProductionAndPlatformStudio.AssetValidator",
				"asset file does not exist or is not a regular file: " + assetPath.string(),
			} );
		}

		std::ifstream ifs( assetPath, std::ios::binary | std::ios::ate );
		if ( !ifs.is_open() ) {
			return studioErr<engine::cooker::ValidationReport>( StudioError{
				StudioErrorCode::CookerFailure,
				"ProductionAndPlatformStudio.AssetValidator",
				"failed to open asset file for validation: " + assetPath.string(),
			} );
		}
		const std::streamoff sz = ifs.tellg();
		if ( sz < 0 ) {
			return studioErr<engine::cooker::ValidationReport>( StudioError{
				StudioErrorCode::CookerFailure,
				"ProductionAndPlatformStudio.AssetValidator",
				"failed to determine size of asset file: " + assetPath.string(),
			} );
		}
		std::vector<uint8_t> bytes( static_cast<size_t>( sz ) );
		ifs.seekg( 0, std::ios::beg );
		if ( !bytes.empty() &&
			 !ifs.read( reinterpret_cast<char*>( bytes.data() ), static_cast<std::streamsize>( bytes.size() ) ) ) {
			return studioErr<engine::cooker::ValidationReport>( StudioError{
				StudioErrorCode::CookerFailure,
				"ProductionAndPlatformStudio.AssetValidator",
				"failed to read asset bytes: " + assetPath.string(),
			} );
		}

		engine::cooker::ValidationReport report{};
		const std::string assetName = assetPath.filename().string();
		const std::string ext = lowercaseExtension( assetPath );

		if ( bytes.empty() ) {
			report.addIssue( engine::cooker::ValidationErrorCode::BundleHeaderCorrupt,
							 engine::cooker::ValidationSeverity::Error, assetName, "Asset file is empty" );
			return studioOk<engine::cooker::ValidationReport>( std::move( report ) );
		}

		uint32_t magic = 0u;
		uint32_t version = 0u;
		if ( bytes.size() >= 8u ) {
			std::memcpy( &magic, bytes.data(), sizeof( magic ) );
			std::memcpy( &version, bytes.data() + 4u, sizeof( version ) );
		}

		const bool isOrckExt = ( ext == ".orracook" || ext == ".orrapak" || ext == ".orck" );
		if ( magic == engine::cooker::kOrraCookMagic || isOrckExt ) {
			if ( magic != engine::cooker::kOrraCookMagic ) {
				report.addIssue( engine::cooker::ValidationErrorCode::BundleHeaderCorrupt,
								 engine::cooker::ValidationSeverity::Error, assetName,
								 "ORCK bundle file does not start with valid ORCK magic" );
				return studioOk<engine::cooker::ValidationReport>( std::move( report ) );
			}
			if ( version == engine::cooker::kOrckV2Version ) {
				auto viewRes =
					engine::cooker::OrckV2StreamBundleView::open( bytes, assetCooker_->nativeGpuConfig );
				if ( !viewRes ) {
					const auto errCode = ( viewRes.error() == engine::cooker::NativeCookError::CorruptHeaderCrc ||
										   viewRes.error() == engine::cooker::NativeCookError::CorruptChunkChecksum ||
										   viewRes.error() == engine::cooker::NativeCookError::CorruptChunkHash )
											 ? engine::cooker::ValidationErrorCode::BundleCrcMismatch
											 : engine::cooker::ValidationErrorCode::BundleHeaderCorrupt;
					report.addIssue( errCode, engine::cooker::ValidationSeverity::Error, assetName,
									 std::string( "ORCK v2 header validation failed: " ) +
										 engine::cooker::nativeCookErrorName( viewRes.error() ) );
					return studioOk<engine::cooker::ValidationReport>( std::move( report ) );
				}
				const auto& view = viewRes.value();
				for ( uint32_t ci = 0u; ci < view.chunkCount(); ++ci ) {
					auto chunkRes = view.unpackChunk( ci, assetCooker_->nativeGpuConfig );
					if ( !chunkRes ) {
						const auto errCode =
							( chunkRes.error() == engine::cooker::NativeCookError::CorruptChunkChecksum ||
							  chunkRes.error() == engine::cooker::NativeCookError::CorruptChunkHash )
								? engine::cooker::ValidationErrorCode::BundleCrcMismatch
								: engine::cooker::ValidationErrorCode::BundleHeaderCorrupt;
						report.addIssue( errCode, engine::cooker::ValidationSeverity::Error, assetName,
										 std::string( "ORCK v2 chunk unpack failed: " ) +
											 engine::cooker::nativeCookErrorName( chunkRes.error() ),
										 ci );
					}
				}
				return studioOk<engine::cooker::ValidationReport>( std::move( report ) );
			}
			if ( version == engine::cooker::kOrraCookVersion ) {
				assetCooker_->validator.validateCookedBundle( bytes, {}, assetName, report );
				return studioOk<engine::cooker::ValidationReport>( std::move( report ) );
			}
			report.addIssue( engine::cooker::ValidationErrorCode::BundleHeaderCorrupt,
							 engine::cooker::ValidationSeverity::Error, assetName,
							 "Unsupported ORCK bundle version: " + std::to_string( version ) );
			return studioOk<engine::cooker::ValidationReport>( std::move( report ) );
		}

		if ( ext == ".json" || ext == ".gltf" ) {
			const std::string_view text( reinterpret_cast<const char*>( bytes.data() ), bytes.size() );
			auto parsed = engine::core::parseConfigJson( text, assetPath.string() );
			if ( !parsed ) {
				report.addIssue( engine::cooker::ValidationErrorCode::BundleHeaderCorrupt,
								 engine::cooker::ValidationSeverity::Error, assetName,
								 "Strict JSON parse failed: " + parsed.error().format() );
				return studioOk<engine::cooker::ValidationReport>( std::move( report ) );
			}
			if ( assetCooker_->validator.config().rejectOslShaderNodes ) {
				scanJsonForForbiddenOsl( parsed.value(), assetName, {}, report );
			}
			return studioOk<engine::cooker::ValidationReport>( std::move( report ) );
		}

		if ( ext == ".glb" ) {
			constexpr uint32_t kGlbMagic = 0x46546C67u; // "glTF"
			if ( bytes.size() < 12u || magic != kGlbMagic ) {
				report.addIssue( engine::cooker::ValidationErrorCode::BundleHeaderCorrupt,
								 engine::cooker::ValidationSeverity::Error, assetName,
								 "Invalid GLB binary header magic" );
			}
			return studioOk<engine::cooker::ValidationReport>( std::move( report ) );
		}

		if ( ext == ".usda" ) {
			const std::string_view text( reinterpret_cast<const char*>( bytes.data() ), bytes.size() );
			if ( !text.starts_with( "#usda" ) ) {
				report.addIssue( engine::cooker::ValidationErrorCode::BundleHeaderCorrupt,
								 engine::cooker::ValidationSeverity::Error, assetName,
								 "USDA file does not begin with '#usda' header" );
			}
			return studioOk<engine::cooker::ValidationReport>( std::move( report ) );
		}

		return studioOk<engine::cooker::ValidationReport>( std::move( report ) );
	}

	[[nodiscard]] StudioResult<engine::cooker::ValidationReport>
	validateAssetPackage( const engine::cooker::AssetPackage& pkg ) const {
		if ( !initialized_ ) {
			return notInitializedErr<engine::cooker::ValidationReport>(
				"ProductionAndPlatformStudio.AssetValidator" );
		}
		if ( assetCooker_ == nullptr ) {
			return studioErr<engine::cooker::ValidationReport>( StudioError{
				StudioErrorCode::CookerFailure,
				"ProductionAndPlatformStudio.AssetValidator",
				"enableAssetCooker() must be called before validateAssetPackage()",
			} );
		}
		return studioOk<engine::cooker::ValidationReport>( assetCooker_->validator.validatePackage( pkg ) );
	}

	[[nodiscard]] StudioResult<engine::cooker::CanarySuiteReport>
	runAssetCanarySuite( const engine::cooker::AssetPackage& baseline ) const {
		if ( !initialized_ ) {
			return notInitializedErr<engine::cooker::CanarySuiteReport>(
				"ProductionAndPlatformStudio.AssetValidator" );
		}
		if ( assetCooker_ == nullptr ) {
			return studioErr<engine::cooker::CanarySuiteReport>( StudioError{
				StudioErrorCode::CookerFailure,
				"ProductionAndPlatformStudio.AssetValidator",
				"enableAssetCooker() must be called before runAssetCanarySuite()",
			} );
		}
		return studioOk<engine::cooker::CanarySuiteReport>(
			assetCooker_->validator.runOmissionCanarySuite( baseline ) );
	}

	// Exports Perfetto Chrome-Trace JSON, live memory/VRAM fragmentation report, flight-recorder
	// breadcrumbs, and (when `outputDir` is provided) writes atomic trace + crash snapshot files.
	[[nodiscard]] StudioResult<DiagnosticsSnapshotExport>
	exportDiagnosticsSnapshot( const std::filesystem::path& outputDir = {} ) const {
		if ( !initialized_ ) {
			return notInitializedErr<DiagnosticsSnapshotExport>( "ProductionAndPlatformStudio.Diagnostics" );
		}
		if ( diagnostics_ == nullptr || !diagnostics_->crashAndPerfetto.isEnabled() ) {
			return studioErr<DiagnosticsSnapshotExport>( StudioError{
				StudioErrorCode::DiagnosticsFailure,
				"ProductionAndPlatformStudio.Diagnostics",
				"enableDiagnostics() must be active before exportDiagnosticsSnapshot()",
			} );
		}

		const auto& diag = diagnostics_->crashAndPerfetto;
		DiagnosticsSnapshotExport snap{};
		diag.timeline().formatChromeTraceJson( snap.perfettoChromeTraceJson );
		snap.memoryReport = diag.memoryProfiler().computeFragmentationReport();
		snap.liveVramBytes = diag.memoryProfiler().liveVramBytes();
		snap.recentBreadcrumbs = diag.crashHandler().flightRecorder().snapshotRecent();
		snap.totalPerfettoEvents = diag.timeline().totalEventsWritten();
		snap.totalBreadcrumbs = diag.crashHandler().flightRecorder().totalBreadcrumbsRecorded();

		if ( !outputDir.empty() ) {
			std::error_code ec;
			std::filesystem::create_directories( outputDir, ec );
			if ( ec ) {
				return studioErr<DiagnosticsSnapshotExport>( StudioError{
					StudioErrorCode::DiagnosticsFailure,
					"ProductionAndPlatformStudio.Diagnostics",
					"failed to create diagnostics export directory: " + ec.message(),
				} );
			}
			const std::filesystem::path tracePath = outputDir / "perfetto_trace.json";
			if ( !diag.timeline().exportChromeTraceJsonFile( tracePath, &snap.traceBytesWritten ) ) {
				return studioErr<DiagnosticsSnapshotExport>( StudioError{
					StudioErrorCode::DiagnosticsFailure,
					"ProductionAndPlatformStudio.Diagnostics",
					"UnifiedPerfettoTimeline::exportChromeTraceJsonFile failed for " + tracePath.string(),
				} );
			}
			snap.writtenTracePath = tracePath;

			const std::filesystem::path crashPath = outputDir / "diagnostics_snapshot.crash.txt";
			const auto dumpRes = diag.crashHandler().simulateCrashBundleDump( crashPath, 0, 0ull );
			if ( !dumpRes.succeeded ) {
				return studioErr<DiagnosticsSnapshotExport>( StudioError{
					StudioErrorCode::DiagnosticsFailure,
					"ProductionAndPlatformStudio.Diagnostics",
					"FlightRecorderAndCrashHandler::simulateCrashBundleDump failed for " + crashPath.string(),
				} );
			}
			snap.writtenCrashBundlePath = crashPath;
			snap.crashBundleBytesWritten = dumpRes.bytesWritten;
		}

		return studioOk<DiagnosticsSnapshotExport>( std::move( snap ) );
	}

	// Dispatches haptic feedback simultaneously across all enabled haptic sinks
	// (AdaptiveHaptics HD LRA + Accessibility AHAP synth + InputActionSystem dual-motor synth).
	[[nodiscard]] StudioResult<HapticFeedbackDispatchSummary>
	triggerHapticFeedback( const HapticFeedbackRequest& req ) {
		if ( !initialized_ ) {
			return notInitializedErr<HapticFeedbackDispatchSummary>( "ProductionAndPlatformStudio.Haptics" );
		}
		if ( !std::isfinite( req.intensity01 ) || !std::isfinite( req.sharpness01 ) ||
			 !std::isfinite( req.duration.raw() ) || !std::isfinite( req.panLR ) || req.intensity01 < 0.0f ||
			 req.intensity01 > 1.0f || req.sharpness01 < 0.0f || req.sharpness01 > 1.0f ||
			 req.duration.raw() <= 0.0f || req.panLR < -1.0f || req.panLR > 1.0f ) {
			return studioErr<HapticFeedbackDispatchSummary>( StudioError{
				StudioErrorCode::InvalidArgument,
				"ProductionAndPlatformStudio.Haptics",
				"HapticFeedbackRequest contains non-finite or out-of-range parameters",
			} );
		}
		if ( adaptiveHaptics_ == nullptr && accessibilityAndUi_ == nullptr && inputActions_ == nullptr ) {
			return studioErr<HapticFeedbackDispatchSummary>( StudioError{
				StudioErrorCode::UiFailure,
				"ProductionAndPlatformStudio.Haptics",
				"No haptic subsystem enabled (enable AdaptiveHaptics, AccessibilityAndUi, or InputActions first)",
			} );
		}

		HapticFeedbackDispatchSummary summary{};

		if ( adaptiveHaptics_ != nullptr ) {
			engine::input::frontier::HapticImpulseDesc imp{};
			imp.amplitude01 = req.intensity01;
			imp.startFreqHz = req.startFreqHz;
			imp.endFreqHz = req.endFreqHz;
			imp.durationSec = req.duration.raw();
			imp.decayRate = req.decayRate;
			imp.panLR = req.panLR;
			adaptiveHaptics_->haptics.triggerImpulse( imp );
			summary.dispatchedToAdaptiveHaptics = true;
			++summary.sinkCount;
		}

		if ( accessibilityAndUi_ != nullptr && accessibilityAndUi_->isEnabled() ) {
			const uint32_t channelMask = ( req.panLR < -0.5f ) ? 1u : ( ( req.panLR > 0.5f ) ? 2u : 3u );
			bool queued = false;
			if ( req.duration.raw() <= 0.025f ) {
				queued = accessibilityAndUi_->haptics().addTransient( 0.0f, req.intensity01, req.sharpness01,
																	  channelMask );
			} else {
				const float dur = req.duration.raw();
				const float atk = std::min( 0.008f, dur * 0.15f );
				const float dec = std::min( 0.015f, dur * 0.25f );
				const float rel = std::min( 0.020f, dur * 0.30f );
				queued = accessibilityAndUi_->haptics().addContinuous( 0.0f, dur, req.intensity01,
																	   req.sharpness01, atk, dec, 0.7f, rel,
																	   channelMask );
			}
			if ( queued ) {
				summary.dispatchedToAccessibilityHaptics = true;
				++summary.sinkCount;
			}
		}

		if ( inputActions_ != nullptr ) {
			engine::input::HapticImpulseDesc d{};
			d.lowFreqPeak = std::clamp( req.intensity01 * ( 1.0f - 0.5f * req.sharpness01 ), 0.0f, 1.0f );
			d.highFreqPeak = std::clamp( req.intensity01 * ( 0.35f + 0.65f * req.sharpness01 ), 0.0f, 1.0f );
			d.attackSec = std::min( 0.008f, req.duration.raw() * 0.2f );
			d.holdSec = req.duration.raw() * 0.35f;
			d.decaySec = std::max( 0.01f, req.duration.raw() * 0.45f );
			d.leftTriggerResistance = std::clamp( req.leftTriggerResistance01, 0.0f, 1.0f );
			d.rightTriggerResistance = std::clamp( req.rightTriggerResistance01, 0.0f, 1.0f );
			d.priority = std::max( 0.1f, req.priority );
			inputActions_->haptics.trigger( d );
			summary.dispatchedToInputHaptics = true;
			++summary.sinkCount;
		}

		if ( summary.sinkCount == 0u ) {
			return studioErr<HapticFeedbackDispatchSummary>( StudioError{
				StudioErrorCode::UiFailure,
				"ProductionAndPlatformStudio.Haptics",
				"All enabled haptic sinks rejected or dropped the feedback event",
			} );
		}

		return studioOk<HapticFeedbackDispatchSummary>( summary );
	}

	[[nodiscard]] StudioResult<HapticFeedbackDispatchSummary>
	triggerHapticFeedback( float intensity01, float sharpness01 = 0.5f,
						   engine::units::Seconds duration = engine::units::Seconds( 0.08f ),
						   float panLR = 0.0f ) {
		HapticFeedbackRequest req{};
		req.intensity01 = intensity01;
		req.sharpness01 = sharpness01;
		req.duration = duration;
		req.panLR = panLR;
		return triggerHapticFeedback( req );
	}

	// Synchronizes accessibility settings cohesively across AccessibilityAndUi, VectorUi, and UiEngine!
	[[nodiscard]] StudioResult<AccessibilityApplySummary>
	applyAccessibilityProfile( const AccessibilityProfile& profile ) {
		if ( !initialized_ ) {
			return notInitializedErr<AccessibilityApplySummary>( "ProductionAndPlatformStudio.Accessibility" );
		}
		if ( !std::isfinite( profile.uiScale ) || profile.uiScale <= 0.0f ||
			 !std::isfinite( profile.highContrastGain ) || profile.highContrastGain < 1.0f ) {
			return studioErr<AccessibilityApplySummary>( StudioError{
				StudioErrorCode::InvalidArgument,
				"ProductionAndPlatformStudio.Accessibility",
				"AccessibilityProfile has invalid uiScale or highContrastGain",
			} );
		}
		if ( accessibilityAndUi_ == nullptr && vectorUi_ == nullptr && uiEngine_ == nullptr ) {
			return studioErr<AccessibilityApplySummary>( StudioError{
				StudioErrorCode::UiFailure,
				"ProductionAndPlatformStudio.Accessibility",
				"No UI/Accessibility subsystem enabled (enable AccessibilityAndUi, VectorUi, or UiEngine first)",
			} );
		}

		AccessibilityApplySummary out{};
		out.effectiveUiScale = profile.uiScale;

		if ( accessibilityAndUi_ != nullptr ) {
			auto& a11y = accessibilityAndUi_->accessibility();
			a11y.setUiScale( profile.uiScale );
			a11y.setDyslexiaFriendlySpacing( profile.dyslexiaFriendlySpacing );
			a11y.setReducedMotion( profile.reducedMotion );
			a11y.setHighContrast( profile.highContrast );
			a11y.setScreenReaderActive( profile.screenReaderActive );
			a11y.setClosedCaptionsEnabled( profile.closedCaptionsEnabled );
			a11y.setSoundRadarEnabled( profile.soundRadarEnabled );
			a11y.setWcagLevel( profile.wcagLevel );
			a11y.setOneHandedPreset( profile.oneHandedPreset );
			out.snapshot = a11y.buildMetricsSnapshot();
			out.effectiveUiScale = out.snapshot.uiScale;
			out.appliedToAccessibilityEngine = true;
		}

		if ( vectorUi_ != nullptr ) {
			const auto effectiveVision =
				( profile.colorVisionMode != engine::ui::frontier::kColorVisionNormal )
					? profile.colorVisionMode
					: ( profile.highContrast ? engine::ui::frontier::kColorVisionHighContrast
											 : engine::ui::frontier::kColorVisionNormal );
			vectorUi_->accessibilityTree.setColorVisionMode( effectiveVision );
			vectorUi_->accessibilityTree.setHighContrastGain( profile.highContrastGain );
			out.appliedToVectorUi = true;
		}

		if ( uiEngine_ != nullptr ) {
			uiEngine_->layout.setAccessibilityScale( profile.uiScale );
			if ( !profile.locale.empty() ) {
				uiEngine_->layout.localization().setLocale( profile.locale );
			}
			out.effectiveUiScale = uiEngine_->layout.accessibilityScale();
			out.appliedToUiEngine = true;
		}

		(void)recordDiagnosticBreadcrumb( "ui", "applied_accessibility_profile" );
		return studioOk<AccessibilityApplySummary>( out );
	}

	// Coordinated SceneEditor transaction: emits CRDT LWW op, records UndoJournal entry,
	// and publishes a Diagnostics flight-recorder breadcrumb if active.
	[[nodiscard]] StudioResult<engine::tools::editor::CrdtOp>
	applyEditorPropertyEdit( uint64_t entityId, std::string_view field,
							 engine::tools::editor::PropertyValue newValue, uint64_t wallTimeMs,
							 std::string_view txLabel = "EditProperty" ) {
		if ( !initialized_ ) {
			return notInitializedErr<engine::tools::editor::CrdtOp>( "ProductionAndPlatformStudio.SceneEditor" );
		}
		if ( sceneEditor_ == nullptr || !sceneEditor_->crdtSync.isEnabled() ) {
			return studioErr<engine::tools::editor::CrdtOp>( StudioError{
				StudioErrorCode::EditorFailure,
				"ProductionAndPlatformStudio.SceneEditor",
				"enableSceneEditor() must be active before applyEditorPropertyEdit()",
			} );
		}
		if ( entityId == 0u || field.empty() || !engine::tools::editor::propertyValueIsFinite( newValue ) ) {
			return studioErr<engine::tools::editor::CrdtOp>( StudioError{
				StudioErrorCode::EditorFailure,
				"ProductionAndPlatformStudio.SceneEditor",
				"Invalid entityId, empty field name, or non-finite property value",
			} );
		}

		const std::string fieldStr( field );
		const std::optional<engine::tools::editor::PropertyValue> prevVal =
			sceneEditor_->crdtSync.getProperty( entityId, fieldStr );

		auto opOpt = sceneEditor_->crdtSync.createSetOp( entityId, fieldStr, newValue, wallTimeMs );
		if ( !opOpt.has_value() ) {
			return studioErr<engine::tools::editor::CrdtOp>( StudioError{
				StudioErrorCode::EditorFailure,
				"ProductionAndPlatformStudio.SceneEditor",
				"CollaborativeCrdtSync::createSetOp failed",
			} );
		}

		auto& undo = sceneEditor_->undoJournal;
		if ( undo.isEnabled() ) {
			const bool ownsTx = !undo.isTransactionOpen();
			if ( ownsTx ) {
				if ( !undo.beginTransaction( std::string( txLabel ), wallTimeMs, false ) ) {
					return studioErr<engine::tools::editor::CrdtOp>( StudioError{
						StudioErrorCode::EditorFailure,
						"ProductionAndPlatformStudio.SceneEditor",
						"TransactionalUndoJournal::beginTransaction failed",
					} );
				}
			}
			const bool recOk = undo.recordPropertyChange( entityId, fieldStr, prevVal, newValue, wallTimeMs );
			if ( !recOk ) {
				if ( ownsTx ) {
					(void)undo.rollbackActiveTransaction(
						[]( uint64_t, const std::string&,
							const std::optional<engine::tools::editor::PropertyValue>& ) {} );
				}
				return studioErr<engine::tools::editor::CrdtOp>( StudioError{
					StudioErrorCode::EditorFailure,
					"ProductionAndPlatformStudio.SceneEditor",
					"TransactionalUndoJournal::recordPropertyChange failed",
				} );
			}
			if ( ownsTx && !undo.commitTransaction() ) {
				return studioErr<engine::tools::editor::CrdtOp>( StudioError{
					StudioErrorCode::EditorFailure,
					"ProductionAndPlatformStudio.SceneEditor",
					"TransactionalUndoJournal::commitTransaction failed",
				} );
			}
		}

		(void)recordDiagnosticBreadcrumb( "editor", field );
		return studioOk<engine::tools::editor::CrdtOp>( std::move( *opOpt ) );
	}

	// Authenticated 3-way cloud-save conflict resolver recipe (typed PlatformFailure on corruption/disabled)
	[[nodiscard]] StudioResult<engine::platform::CloudSaveResolutionResult> resolveCloudSaveConflict(
		const engine::platform::CloudSaveRecordView* baseAncestor,
		const engine::platform::CloudSaveRecordView& local, const engine::platform::CloudSaveRecordView& remote,
		std::optional<engine::platform::CloudConflictPolicy> policyOverride = std::nullopt ) const {
		if ( !initialized_ ) {
			return notInitializedErr<engine::platform::CloudSaveResolutionResult>(
				"ProductionAndPlatformStudio.CloudSave" );
		}
		if ( mediaAndPlatform_ == nullptr ) {
			return studioErr<engine::platform::CloudSaveResolutionResult>( StudioError{
				StudioErrorCode::PlatformFailure,
				"ProductionAndPlatformStudio.CloudSave",
				"enableMediaAndPlatform() must be called before resolveCloudSaveConflict()",
			} );
		}
		const auto res =
			mediaAndPlatform_->cloudSaveResolver.resolve3Way( baseAncestor, local, remote, policyOverride );
		using S = engine::platform::CloudSaveResolutionStatus;
		switch ( res.status ) {
			case S::ResolvedLocal:
			case S::ResolvedRemote:
			case S::ResolvedIdentical:
			case S::MergedForkRequired:
				return studioOk<engine::platform::CloudSaveResolutionResult>( res );
			case S::RejectedCorruptLocal:
				return studioErr<engine::platform::CloudSaveResolutionResult>( StudioError{
					StudioErrorCode::PlatformFailure,
					"ProductionAndPlatformStudio.CloudSave",
					"Local cloud-save payload failed SHA-256 integrity verification",
				} );
			case S::RejectedCorruptRemote:
				return studioErr<engine::platform::CloudSaveResolutionResult>( StudioError{
					StudioErrorCode::PlatformFailure,
					"ProductionAndPlatformStudio.CloudSave",
					"Remote cloud-save payload failed SHA-256 integrity verification",
				} );
			case S::RejectedCorruptBase:
				return studioErr<engine::platform::CloudSaveResolutionResult>( StudioError{
					StudioErrorCode::PlatformFailure,
					"ProductionAndPlatformStudio.CloudSave",
					"Base ancestor cloud-save payload failed SHA-256 integrity verification",
				} );
			case S::RejectedPayloadTooLarge:
				return studioErr<engine::platform::CloudSaveResolutionResult>( StudioError{
					StudioErrorCode::PlatformFailure,
					"ProductionAndPlatformStudio.CloudSave",
					"Cloud-save payload exceeds configured max_payload_bytes",
				} );
			case S::RejectedInvalidSlot:
				return studioErr<engine::platform::CloudSaveResolutionResult>( StudioError{
					StudioErrorCode::PlatformFailure,
					"ProductionAndPlatformStudio.CloudSave",
					"Cloud-save slotId is invalid or mismatched",
				} );
			case S::RejectedClockOverflow:
				return studioErr<engine::platform::CloudSaveResolutionResult>( StudioError{
					StudioErrorCode::PlatformFailure,
					"ProductionAndPlatformStudio.CloudSave",
					"Cloud-save vector clock is malformed or exceeds max_vector_clock_peers",
				} );
			case S::Disabled:
				return studioErr<engine::platform::CloudSaveResolutionResult>( StudioError{
					StudioErrorCode::PlatformFailure,
					"ProductionAndPlatformStudio.CloudSave",
					"CloudSaveConflictResolver is disabled by configuration",
				} );
		}
		return studioErr<engine::platform::CloudSaveResolutionResult>( StudioError{
			StudioErrorCode::PlatformFailure,
			"ProductionAndPlatformStudio.CloudSave",
			"Unknown cloud-save resolution status",
		} );
	}

	[[nodiscard]] StudioResult<engine::platform::AchievementEnqueueStatus>
	reportPlatformAchievement( std::string_view achievementId, float progress01, uint64_t timestampNs = 0ull ) {
		if ( !initialized_ ) {
			return notInitializedErr<engine::platform::AchievementEnqueueStatus>(
				"ProductionAndPlatformStudio.Achievements" );
		}
		if ( mediaAndPlatform_ == nullptr ) {
			return studioErr<engine::platform::AchievementEnqueueStatus>( StudioError{
				StudioErrorCode::PlatformFailure,
				"ProductionAndPlatformStudio.Achievements",
				"enableMediaAndPlatform() must be called before reportPlatformAchievement()",
			} );
		}
		const auto st =
			mediaAndPlatform_->achievementQueue.reportAchievementProgress( achievementId, progress01, timestampNs );
		using E = engine::platform::AchievementEnqueueStatus;
		if ( st == E::Enqueued || st == E::Deduplicated ) {
			return studioOk<engine::platform::AchievementEnqueueStatus>( st );
		}
		return studioErr<engine::platform::AchievementEnqueueStatus>( StudioError{
			StudioErrorCode::PlatformFailure,
			"ProductionAndPlatformStudio.Achievements",
			"PlatformAchievementQueue rejected achievement report",
		} );
	}

	// ========================================================================
	// Direct `has*()` Queries & Raw Escape Hatches (nullptr When Disabled!)
	// ========================================================================

	[[nodiscard]] bool hasOrraDagDaemon() const noexcept { return orraDagDaemon_ != nullptr; }
	[[nodiscard]] OrraDagDaemonSlot* orraDagDaemon() noexcept { return orraDagDaemon_.get(); }
	[[nodiscard]] const OrraDagDaemonSlot* orraDagDaemon() const noexcept { return orraDagDaemon_.get(); }

	[[nodiscard]] bool hasAssetCooker() const noexcept { return assetCooker_ != nullptr; }
	[[nodiscard]] AssetCookerSlot* assetCooker() noexcept { return assetCooker_.get(); }
	[[nodiscard]] const AssetCookerSlot* assetCooker() const noexcept { return assetCooker_.get(); }

	[[nodiscard]] bool hasSceneEditor() const noexcept { return sceneEditor_ != nullptr; }
	[[nodiscard]] SceneEditorSlot* sceneEditor() noexcept { return sceneEditor_.get(); }
	[[nodiscard]] const SceneEditorSlot* sceneEditor() const noexcept { return sceneEditor_.get(); }

	[[nodiscard]] bool hasMultiDomainGraphs() const noexcept { return multiDomainGraphs_ != nullptr; }
	[[nodiscard]] MultiDomainGraphsSlot* multiDomainGraphs() noexcept { return multiDomainGraphs_.get(); }
	[[nodiscard]] const MultiDomainGraphsSlot* multiDomainGraphs() const noexcept {
		return multiDomainGraphs_.get();
	}

	[[nodiscard]] bool hasExtensibility() const noexcept { return extensibility_ != nullptr; }
	[[nodiscard]] ExtensibilitySlot* extensibility() noexcept { return extensibility_.get(); }
	[[nodiscard]] const ExtensibilitySlot* extensibility() const noexcept { return extensibility_.get(); }

	[[nodiscard]] bool hasDiagnostics() const noexcept { return diagnostics_ != nullptr; }
	[[nodiscard]] DiagnosticsSlot* diagnostics() noexcept { return diagnostics_.get(); }
	[[nodiscard]] const DiagnosticsSlot* diagnostics() const noexcept { return diagnostics_.get(); }
	[[nodiscard]] engine::telemetry::frontier::CrashMemoryAndPerfettoDiagnostics*
	perfettoDiagnostics() noexcept {
		return diagnostics_ != nullptr ? &diagnostics_->crashAndPerfetto : nullptr;
	}
	[[nodiscard]] const engine::telemetry::frontier::CrashMemoryAndPerfettoDiagnostics*
	perfettoDiagnostics() const noexcept {
		return diagnostics_ != nullptr ? &diagnostics_->crashAndPerfetto : nullptr;
	}
	[[nodiscard]] engine::telemetry::Profiler* profiler() noexcept {
		return diagnostics_ != nullptr ? &diagnostics_->profiler : nullptr;
	}
	[[nodiscard]] const engine::telemetry::Profiler* profiler() const noexcept {
		return diagnostics_ != nullptr ? &diagnostics_->profiler : nullptr;
	}
	[[nodiscard]] engine::telemetry::Console* console() noexcept {
		return diagnostics_ != nullptr ? &diagnostics_->console : nullptr;
	}
	[[nodiscard]] const engine::telemetry::Console* console() const noexcept {
		return diagnostics_ != nullptr ? &diagnostics_->console : nullptr;
	}
	[[nodiscard]] engine::telemetry::DebugDraw* debugDraw() noexcept {
		return diagnostics_ != nullptr ? &diagnostics_->debugDraw : nullptr;
	}
	[[nodiscard]] const engine::telemetry::DebugDraw* debugDraw() const noexcept {
		return diagnostics_ != nullptr ? &diagnostics_->debugDraw : nullptr;
	}

	[[nodiscard]] bool hasMultiplayerServices() const noexcept { return multiplayerServices_ != nullptr; }
	[[nodiscard]] engine::network::services::MultiplayerLiveOpsEngine* multiplayerServices() noexcept {
		return multiplayerServices_.get();
	}
	[[nodiscard]] const engine::network::services::MultiplayerLiveOpsEngine* multiplayerServices() const noexcept {
		return multiplayerServices_.get();
	}

	[[nodiscard]] bool hasRollbackAndCloud() const noexcept { return rollbackAndCloud_ != nullptr; }
	[[nodiscard]] RollbackAndCloudSlot* rollbackAndCloud() noexcept { return rollbackAndCloud_.get(); }
	[[nodiscard]] const RollbackAndCloudSlot* rollbackAndCloud() const noexcept { return rollbackAndCloud_.get(); }

	[[nodiscard]] bool hasMediaAndPlatform() const noexcept { return mediaAndPlatform_ != nullptr; }
	[[nodiscard]] MediaAndPlatformSlot* mediaAndPlatform() noexcept { return mediaAndPlatform_.get(); }
	[[nodiscard]] const MediaAndPlatformSlot* mediaAndPlatform() const noexcept { return mediaAndPlatform_.get(); }

	[[nodiscard]] bool hasAccessibilityAndUi() const noexcept { return accessibilityAndUi_ != nullptr; }
	[[nodiscard]] engine::ui::frontier::AccessibilityHapticsInputAndDiegeticUiEngine*
	accessibilityAndUi() noexcept {
		return accessibilityAndUi_.get();
	}
	[[nodiscard]] const engine::ui::frontier::AccessibilityHapticsInputAndDiegeticUiEngine*
	accessibilityAndUi() const noexcept {
		return accessibilityAndUi_.get();
	}

	[[nodiscard]] bool hasVectorUi() const noexcept { return vectorUi_ != nullptr; }
	[[nodiscard]] VectorUiSlot* vectorUi() noexcept { return vectorUi_.get(); }
	[[nodiscard]] const VectorUiSlot* vectorUi() const noexcept { return vectorUi_.get(); }

	[[nodiscard]] bool hasAdaptiveHaptics() const noexcept { return adaptiveHaptics_ != nullptr; }
	[[nodiscard]] engine::input::frontier::FrontierInputAndHapticsRuntime* adaptiveHaptics() noexcept {
		return adaptiveHaptics_.get();
	}
	[[nodiscard]] const engine::input::frontier::FrontierInputAndHapticsRuntime* adaptiveHaptics() const noexcept {
		return adaptiveHaptics_.get();
	}

	[[nodiscard]] bool hasInputActions() const noexcept { return inputActions_ != nullptr; }
	[[nodiscard]] InputActionsSlot* inputActions() noexcept { return inputActions_.get(); }
	[[nodiscard]] const InputActionsSlot* inputActions() const noexcept { return inputActions_.get(); }

	[[nodiscard]] bool hasUiEngine() const noexcept { return uiEngine_ != nullptr; }
	[[nodiscard]] UiEngineSlot* uiEngine() noexcept { return uiEngine_.get(); }
	[[nodiscard]] const UiEngineSlot* uiEngine() const noexcept { return uiEngine_.get(); }

	[[nodiscard]] uint64_t stepCount() const noexcept { return stepIndex_; }
	[[nodiscard]] double simTimeSec() const noexcept { return simTimeSec_; }
	[[nodiscard]] uint64_t multiplayerTick() const noexcept { return multiplayerTick_; }
	[[nodiscard]] double multiplayerClockMs() const noexcept { return multiplayerClockMs_; }
};

} // namespace engine::api
