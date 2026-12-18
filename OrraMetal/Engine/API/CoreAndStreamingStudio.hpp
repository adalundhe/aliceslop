#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Extensibility/CrossPlatformI18nReflectionAndScripting.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Core/PresetLibrary.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/Graph/Frontier/NodeGraphDebuggerAndGpuBackend.hpp"
#include "Engine/Network/Frontier/EncryptedDeltaReplication.hpp"
#include "Engine/Persistence/Frontier/AtomicSaveJournal.hpp"
#include "Engine/Persistence/Frontier/LongReplayDesyncBisector.hpp"
#include "Engine/Persistence/Frontier/StreamingWorldDeltaStore.hpp"
#include "Engine/Persistence/SaveReplaySystem.hpp"
#include "Engine/Streaming/AssetBundlePack.hpp"
#include "Engine/Streaming/ResourceStreamEngine.hpp"
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"
#include "Engine/Streaming/TextureStreamPool.hpp"
#include "Engine/Streaming/ViewDependentStreamer.hpp"
#ifdef __OBJC__
#include "Engine/Streaming/ResidentPrograms.hpp"
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <optional>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::api {

// ============================================================================
// Unified Studio Diagnostics (`engine::fx::Result<T, StudioError>`)
// ============================================================================
enum class StudioErrorCode : uint8_t {
	NotInitialized = 0u,
	InvalidArgument = 1u,
	ConfigFailure = 2u,
	PresetFailure = 3u,
	StreamingFailure = 4u,
	PersistenceFailure = 5u,
	NetworkFailure = 6u,
	GraphFailure = 7u,
	AudioFailure = 8u,
	MaterialFailure = 9u,
	VisualsFailure = 10u,
	PhysicsFailure = 11u,
	AiFailure = 12u,
	MotionFailure = 13u,
	CameraFailure = 14u,
	BiomechanicsFailure = 15u,
	WorldFailure = 16u,
	WeatherFailure = 17u,
	CinemaFailure = 18u,
	AutomationFailure = 19u,
	RenderFailure = 20u,
	CookerFailure = 21u,
	EditorFailure = 22u,
	DiagnosticsFailure = 23u,
	PlatformFailure = 24u,
	UiFailure = 25u,
};

[[nodiscard]] constexpr std::string_view studioErrorCodeName( StudioErrorCode code ) noexcept {
	switch ( code ) {
		case StudioErrorCode::NotInitialized:
			return "NotInitialized";
		case StudioErrorCode::InvalidArgument:
			return "InvalidArgument";
		case StudioErrorCode::ConfigFailure:
			return "ConfigFailure";
		case StudioErrorCode::PresetFailure:
			return "PresetFailure";
		case StudioErrorCode::StreamingFailure:
			return "StreamingFailure";
		case StudioErrorCode::PersistenceFailure:
			return "PersistenceFailure";
		case StudioErrorCode::NetworkFailure:
			return "NetworkFailure";
		case StudioErrorCode::GraphFailure:
			return "GraphFailure";
		case StudioErrorCode::AudioFailure:
			return "AudioFailure";
		case StudioErrorCode::MaterialFailure:
			return "MaterialFailure";
		case StudioErrorCode::VisualsFailure:
			return "VisualsFailure";
		case StudioErrorCode::PhysicsFailure:
			return "PhysicsFailure";
		case StudioErrorCode::AiFailure:
			return "AiFailure";
		case StudioErrorCode::MotionFailure:
			return "MotionFailure";
		case StudioErrorCode::CameraFailure:
			return "CameraFailure";
		case StudioErrorCode::BiomechanicsFailure:
			return "BiomechanicsFailure";
		case StudioErrorCode::WorldFailure:
			return "WorldFailure";
		case StudioErrorCode::WeatherFailure:
			return "WeatherFailure";
		case StudioErrorCode::CinemaFailure:
			return "CinemaFailure";
		case StudioErrorCode::AutomationFailure:
			return "AutomationFailure";
		case StudioErrorCode::RenderFailure:
			return "RenderFailure";
		case StudioErrorCode::CookerFailure:
			return "CookerFailure";
		case StudioErrorCode::EditorFailure:
			return "EditorFailure";
		case StudioErrorCode::DiagnosticsFailure:
			return "DiagnosticsFailure";
		case StudioErrorCode::PlatformFailure:
			return "PlatformFailure";
		case StudioErrorCode::UiFailure:
			return "UiFailure";
	}
	return "UnknownStudioError";
}

struct StudioError {
	StudioErrorCode code = StudioErrorCode::InvalidArgument;
	std::string subsystem{};
	std::string message{};
	std::optional<engine::core::ConfigError> configError{};

	[[nodiscard]] std::string format() const {
		std::string out = "[" + subsystem + ":" + std::string( studioErrorCodeName( code ) ) + "] " + message;
		if ( configError.has_value() ) {
			out += " (";
			out += configError->format();
			out += ')';
		}
		return out;
	}
};

template <class T> using StudioResult = engine::fx::Result<T, StudioError>;

template <class T> [[nodiscard]] inline StudioResult<T> studioOk( T value ) {
	return StudioResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline StudioResult<T> studioErr( StudioError error ) {
	return StudioResult<T>::failure( std::move( error ) );
}

template <class T>
[[nodiscard]] inline StudioResult<T> studioConfigErr( std::string_view subsystem,
													  engine::core::ConfigError cfgErr ) {
	return studioErr<T>( StudioError{
		StudioErrorCode::ConfigFailure,
		std::string( subsystem ),
		cfgErr.message,
		std::move( cfgErr ),
	} );
}

// ============================================================================
// Strict Mirrored Config Schema (`Engine/Config/API/core_and_streaming_studio_config.json`)
// ============================================================================
struct CoreAndStreamingStudioConfig {
	uint32_t schemaVersion = 1u;
	uint32_t defaultEntityReserve = 1024u;
	uint32_t defaultRelocatableHeapMiB = 16u;
	uint32_t defaultFrameArenaKiB = 256u;
	bool enableParallelScheduler = true;
	bool enableAllCoreTeam = true;
	bool enableStreamingEngine = true;
	bool enableSaveJournal = true;
	bool enableDeltaStore = true;
	bool enableReplayRecorder = true;
	bool enableEncryptedTransport = true;
	bool enableGraphDebugger = true;
	float defaultStreamingBudgetMs = 1.5f;
	uint64_t defaultWorldSeed = 1337u;

	// Opt-in streaming, persistence & extensibility subsystems (default false -> 0 B allocated!)
	bool enableViewDependentStreamer = false;
	bool enableShaderPipelineStreamer = false;
	bool enableTextureStreamPool = false;
	bool enableAssetBundlePack = false;
	bool enableResidentPrograms = false;
	bool enableSaveReplaySystem = false;
	bool enableExtensibility = false;

	[[nodiscard]] static engine::core::ConfigResult<CoreAndStreamingStudioConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		CoreAndStreamingStudioConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.defaultEntityReserve = r.requireUint( "default_entity_reserve", 1u, 16777216u );
		cfg.defaultRelocatableHeapMiB = r.requireUint( "default_relocatable_heap_mib", 1u, 16384u );
		cfg.defaultFrameArenaKiB = r.requireUint( "default_frame_arena_kib", 16u, 1048576u );
		cfg.enableParallelScheduler = r.requireBool( "enable_parallel_scheduler" );
		cfg.enableAllCoreTeam = r.requireBool( "enable_all_core_team" );
		cfg.enableStreamingEngine = r.requireBool( "enable_streaming_engine" );
		cfg.enableSaveJournal = r.requireBool( "enable_save_journal" );
		cfg.enableDeltaStore = r.requireBool( "enable_delta_store" );
		cfg.enableReplayRecorder = r.requireBool( "enable_replay_recorder" );
		cfg.enableEncryptedTransport = r.requireBool( "enable_encrypted_transport" );
		cfg.enableGraphDebugger = r.requireBool( "enable_graph_debugger" );
		cfg.defaultStreamingBudgetMs = r.requireFloat( "default_streaming_budget_ms", 0.05f, 100.0f );
		cfg.defaultWorldSeed = static_cast<uint64_t>(
			r.requireInt64( "default_world_seed", 0ll, std::numeric_limits<int64_t>::max() ) );
		if ( obj.contains( "enable_view_dependent_streamer" ) )
			cfg.enableViewDependentStreamer = r.requireBool( "enable_view_dependent_streamer" );
		if ( obj.contains( "enable_shader_pipeline_streamer" ) )
			cfg.enableShaderPipelineStreamer = r.requireBool( "enable_shader_pipeline_streamer" );
		if ( obj.contains( "enable_texture_stream_pool" ) )
			cfg.enableTextureStreamPool = r.requireBool( "enable_texture_stream_pool" );
		if ( obj.contains( "enable_asset_bundle_pack" ) )
			cfg.enableAssetBundlePack = r.requireBool( "enable_asset_bundle_pack" );
		if ( obj.contains( "enable_resident_programs" ) )
			cfg.enableResidentPrograms = r.requireBool( "enable_resident_programs" );
		if ( obj.contains( "enable_save_replay_system" ) )
			cfg.enableSaveReplaySystem = r.requireBool( "enable_save_replay_system" );
		if ( obj.contains( "enable_extensibility" ) )
			cfg.enableExtensibility = r.requireBool( "enable_extensibility" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CoreAndStreamingStudioConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CoreAndStreamingStudioConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CoreAndStreamingStudioConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CoreAndStreamingStudioConfig>( "API/CoreAndStreamingStudio" );
	}
};

// ============================================================================
// Standard Unit-Safe Spatial & Streaming ECS Components (Trivially Copyable)
// ============================================================================
struct WorldTransformComponent {
	engine::units::Pos3Meters positionM{};
	simd_quatf rotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	simd_float3 scale{ 1.0f, 1.0f, 1.0f };

	[[nodiscard]] constexpr engine::units::Pos3Cm positionCm() const noexcept { return positionM.toCm(); }
};
static_assert( std::is_trivially_copyable_v<WorldTransformComponent> );

struct WorldVelocityComponent {
	engine::units::Vel3Mps linearMps{};
	simd_float3 angularRadPerSec{ 0.0f, 0.0f, 0.0f };

	[[nodiscard]] constexpr engine::units::Vel3Cmps linearCmPerSec() const noexcept {
		return linearMps.toCmPerSec();
	}
};
static_assert( std::is_trivially_copyable_v<WorldVelocityComponent> );

struct StreamingAnchorComponent {
	engine::core::Uuid zoneUuid{};
	engine::units::Meters loadRadiusM{};
	engine::units::Meters evictRadiusM{};
};
static_assert( std::is_trivially_copyable_v<StreamingAnchorComponent> );

// ============================================================================
// Fluent Zero-Allocation EntityComposer
// ============================================================================
class EntityComposer {
	engine::ecs::Registry* registry_ = nullptr;
	engine::ecs::Entity entity_{};
	bool ok_ = false;

public:
	explicit EntityComposer( engine::ecs::Registry& registry )
		: registry_( &registry ), entity_( registry.create() ), ok_( true ) {}

	EntityComposer( engine::ecs::Registry& registry, engine::ecs::Entity existing ) noexcept
		: registry_( &registry ), entity_( existing ), ok_( registry.alive( existing ) ) {}

	EntityComposer& named( uint32_t instanceId ) {
		if ( ok_ && registry_ != nullptr ) {
			ok_ = registry_->bind( instanceId, entity_ );
		}
		return *this;
	}

	EntityComposer& at( engine::units::Pos3Meters posM,
						simd_quatf rotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ),
						simd_float3 scale = simd_float3{ 1.0f, 1.0f, 1.0f } ) {
		return setOrAttach( WorldTransformComponent{ posM, rotation, scale } );
	}

	EntityComposer& at( engine::units::Pos3Cm posCm,
						simd_quatf rotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ),
						simd_float3 scale = simd_float3{ 1.0f, 1.0f, 1.0f } ) {
		return at( posCm.toMeters(), rotation, scale );
	}

	EntityComposer& withVelocity( engine::units::Vel3Mps velMps,
								  simd_float3 angularRadPerSec = simd_float3{ 0.0f, 0.0f, 0.0f } ) {
		return setOrAttach( WorldVelocityComponent{ velMps, angularRadPerSec } );
	}

	EntityComposer& withVelocity( engine::units::Vel3Cmps velCmps,
								  simd_float3 angularRadPerSec = simd_float3{ 0.0f, 0.0f, 0.0f } ) {
		return withVelocity( velCmps.toMps(), angularRadPerSec );
	}

	EntityComposer& withStreamingAnchor( const engine::core::Uuid& zoneUuid, engine::units::Meters loadRadius,
										 engine::units::Meters evictRadius ) {
		return setOrAttach( StreamingAnchorComponent{ zoneUuid, loadRadius, evictRadius } );
	}

	template <class Component> EntityComposer& with( Component value ) {
		return setOrAttach( std::move( value ) );
	}

	[[nodiscard]] bool valid() const noexcept {
		return ok_ && registry_ != nullptr && registry_->alive( entity_ );
	}
	[[nodiscard]] engine::ecs::Entity entity() const noexcept { return entity_; }
	[[nodiscard]] engine::ecs::Entity finish() const noexcept { return entity_; }
	operator engine::ecs::Entity() const noexcept { return entity_; }

private:
	template <class Component> EntityComposer& setOrAttach( Component value ) {
		if ( !ok_ || registry_ == nullptr ) {
			return *this;
		}
		if ( registry_->has<Component>( entity_ ) ) {
			ok_ = registry_->replace<Component>( entity_, std::move( value ) );
		} else {
			ok_ = registry_->attach<Component>( entity_, std::move( value ) );
		}
		return *this;
	}
};

// ============================================================================
// Unit-Safe View Streaming Camera State & Opt-In Subsystem Bundles
// ============================================================================
struct ViewStreamCameraState {
	engine::units::Pos3Meters positionM{};
	simd_float3 forward{ 1.0f, 0.0f, 0.0f };
	simd_float3 right{ 0.0f, -1.0f, 0.0f };
	simd_float3 up{ 0.0f, 0.0f, 1.0f };
	engine::units::Vel3Mps linearVelMps{};
	simd_float3 angularVelRadSec{ 0.0f, 0.0f, 0.0f };
	float focalLengthMm = 50.0f;
	float sensorHeightMm = 24.0f;
	float viewportWidthPx = 1920.0f;
	float viewportHeightPx = 1080.0f;
	float nearPlaneCm = 10.0f;
	float farPlaneCm = 2000000.0f;
	engine::streaming::ViewKind kind = engine::streaming::kViewKindPrimary;
	float viewWeight = 1.0f;
	float cutLeadSec = 0.0f;
	uint32_t viewId = 0u;
	uint32_t viewFlags = engine::streaming::kViewFlagDefault;
	float errorScale = 1.0f;

	[[nodiscard]] engine::streaming::StreamingViewDesc toStreamingViewDesc() const noexcept {
		return engine::streaming::StreamingViewBuilder::makePerspectiveViewFromBasis(
			positionM.toCm().raw(), forward, right, up, focalLengthMm, sensorHeightMm, viewportWidthPx,
			viewportHeightPx, nearPlaneCm, farPlaneCm, kind, viewWeight, linearVelMps.toCmPerSec().raw(),
			angularVelRadSec, cutLeadSec, viewId, viewFlags, errorScale );
	}
};

struct SaveReplayBundle {
	engine::persistence::SaveReplaySystemConfig config{};
	engine::persistence::TimeScrubRing scrubRing;
	engine::persistence::SchemaMigrationRegistry migrations;
	engine::persistence::SaveArchiveWriter archiveWriter;

	explicit SaveReplayBundle( const engine::persistence::SaveReplaySystemConfig& cfg )
		: config( cfg ), scrubRing( cfg ), migrations( cfg ), archiveWriter( cfg.archiveSchemaVersion ) {}
};

struct ExtensibilityRuntime {
	engine::core::extensibility::CrossPlatformI18nReflectionAndScriptingConfig config{};
	engine::core::extensibility::OrraPatchEngine patcher;
	engine::core::extensibility::LocalizationEngine localization;
	engine::core::extensibility::SandboxedScriptVm scriptVm;

	explicit ExtensibilityRuntime(
		const engine::core::extensibility::CrossPlatformI18nReflectionAndScriptingConfig& cfg )
		: config( cfg ), patcher( cfg.effectivePatcherConfig() ), localization( cfg.effectiveI18nConfig() ),
		  scriptVm( cfg.effectiveScriptingVmConfig() ) {}
};

// ============================================================================
// CoreStudio: Unified Fluent Facade over Core, Presets, ECS, EventBus,
// Scheduler, AllCoreTeam, RelocatableHeap, Streaming, Persistence, Network
// & NodeGraph Debugger
// ============================================================================
class CoreStudio {
	std::unique_ptr<engine::core::ConfigRegistry> ownedConfigRegistry_{};
	engine::core::ConfigRegistry* configRegistry_ = nullptr;

	CoreAndStreamingStudioConfig studioCfg_{};
	engine::core::MemoryConfig memoryCfg_{};
	engine::ecs::EntityConfig entityCfg_{};
	engine::events::EventBusConfig eventBusCfg_{};
	engine::tick::SystemSchedulerConfig schedulerCfg_{};
	engine::streaming::ResourceStreamEngineConfig streamCfg_{};
	engine::persistence::frontier::AtomicSaveJournalConfig journalCfg_{};
	engine::persistence::frontier::StreamingWorldDeltaStoreConfig deltaStoreCfg_{};
	engine::persistence::frontier::LongReplayDesyncBisectorConfig replayCfg_{};
	engine::network::frontier::EncryptedDeltaReplicationConfig netCfg_{};
	engine::graph::frontier::NodeGraphDebuggerAndGpuBackendConfig graphCfg_{};
	engine::streaming::ViewDependentStreamerConfig viewStreamerCfg_{};
	engine::streaming::ShaderStreamerConfig shaderStreamerCfg_{};
	engine::streaming::TextureStreamPoolConfig texturePoolCfg_{};
	engine::persistence::SaveReplaySystemConfig saveReplayCfg_{};
	engine::core::extensibility::CrossPlatformI18nReflectionAndScriptingConfig extensibilityCfg_{};

	engine::ecs::Registry ecsRegistry_{};
	std::unique_ptr<engine::events::EventBus> eventBus_{};
	std::unique_ptr<engine::tick::SystemScheduler> scheduler_{};
	std::unique_ptr<engine::core::RelocatableHeap> heap_{};
	std::unique_ptr<engine::core::Arena> frameArena_{};
#ifdef __OBJC__
	engine::streaming::ResourceStreamEngine streamEngine_{};
	std::unique_ptr<engine::streaming::ShaderPipelineStreamer> shaderPipelineStreamer_{};
	std::unique_ptr<engine::streaming::TextureStreamPool> textureStreamPool_{};
	std::unique_ptr<engine::streaming::ResidentPrograms> residentPrograms_{};
#endif
	std::unique_ptr<engine::streaming::ViewDependentStreamer> viewStreamer_{};
	std::unique_ptr<engine::streaming::AssetBundleReader> assetBundleReader_{};
	std::unique_ptr<engine::streaming::AssetBundleWriter> assetBundleWriter_{};
	std::unique_ptr<SaveReplayBundle> saveReplay_{};
	std::unique_ptr<ExtensibilityRuntime> extensibility_{};
	std::unique_ptr<engine::persistence::frontier::AtomicSaveJournal> saveJournal_{};
	std::unique_ptr<engine::persistence::frontier::StreamingWorldDeltaStore> deltaStore_{};
	std::unique_ptr<engine::persistence::frontier::LongReplayRecorder> replayRecorder_{};
	engine::network::frontier::AuthenticatedTransport netTransport_{};
	engine::network::frontier::DeltaSnapshotQuantizer netQuantizer_{};
	engine::graph::frontier::GraphDebugSession graphDebugSession_{};
	engine::graph::frontier::GraphDebugStepper graphDebugStepper_{};

	bool initialized_ = false;
	bool streamingReady_ = false;
	bool networkSessionReady_ = false;
	bool streamCfgLoaded_ = false;
	bool journalCfgLoaded_ = false;
	bool deltaStoreCfgLoaded_ = false;
	bool replayCfgLoaded_ = false;
	bool netCfgLoaded_ = false;
	bool graphCfgLoaded_ = false;

	void resetOptInSubsystems() noexcept {
		viewStreamer_.reset();
		assetBundleReader_.reset();
		assetBundleWriter_.reset();
		saveReplay_.reset();
		extensibility_.reset();
#ifdef __OBJC__
		shaderPipelineStreamer_.reset();
		textureStreamPool_.reset();
		residentPrograms_.reset();
#endif
	}

public:
	CoreStudio() = default;

	// Initialize owning an internal ConfigRegistry with presets applied before Core consumers.
	[[nodiscard]] StudioResult<engine::fx::Unit>
	initializeWithPresets( std::filesystem::path configRootOverride, std::span<const std::string> presets ) {
		initialized_ = false;
		ownedConfigRegistry_ =
			std::make_unique<engine::core::ConfigRegistry>( std::move( configRootOverride ) );
		return initializeWithPresets( *ownedConfigRegistry_, presets );
	}

	// Initialize against an existing shared ConfigRegistry with presets applied before Core consumers.
	[[nodiscard]] StudioResult<engine::fx::Unit> initializeWithPresets( engine::core::ConfigRegistry& registry,
																		std::span<const std::string> presets ) {
		initialized_ = false;
		streamingReady_ = false;
		networkSessionReady_ = false;
		saveJournal_.reset();
		deltaStore_.reset();
		replayRecorder_.reset();
		resetOptInSubsystems();
		graphDebugSession_.detach();
		configRegistry_ = &registry;

		for ( const std::string& p : presets ) {
			auto pres = engine::core::PresetLibrary::apply( registry, p );
			if ( !pres ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.PresetLibrary",
														  std::move( pres ).error() );
			}
		}
		return initialize( registry );
	}

	// Initialize owning an internal ConfigRegistry (optionally pointing at a custom config root).
	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( std::filesystem::path configRootOverride = {} ) {
		initialized_ = false;
		ownedConfigRegistry_ =
			std::make_unique<engine::core::ConfigRegistry>( std::move( configRootOverride ) );
		return initialize( *ownedConfigRegistry_ );
	}

	// Initialize against an existing shared ConfigRegistry.
	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( engine::core::ConfigRegistry& registry ) {
		initialized_ = false;
		streamingReady_ = false;
		networkSessionReady_ = false;
		streamCfgLoaded_ = false;
		journalCfgLoaded_ = false;
		deltaStoreCfgLoaded_ = false;
		replayCfgLoaded_ = false;
		netCfgLoaded_ = false;
		graphCfgLoaded_ = false;
#ifdef __OBJC__
		// Tear down ResourceStreamEngine and SystemScheduler BEFORE replacing eventBus_
		// so neither ever retains a dangling EventBus* across re-initialization.
		streamEngine_.shutdown();
#endif
		scheduler_.reset();
		saveJournal_.reset();
		deltaStore_.reset();
		replayRecorder_.reset();
		resetOptInSubsystems();
		graphDebugSession_.detach();
		configRegistry_ = &registry;

		auto sCfg = engine::core::loadConfig<CoreAndStreamingStudioConfig>( registry );
		if ( !sCfg ) {
			return studioConfigErr<engine::fx::Unit>( "CoreStudio", std::move( sCfg ).error() );
		}
		studioCfg_ = std::move( sCfg ).value();

		auto acRes = engine::core::loadConfig<engine::core::AllCoreRuntimeConfig>( registry );
		if ( !acRes ) {
			return studioConfigErr<engine::fx::Unit>( "CoreStudio", std::move( acRes ).error() );
		}
		auto jobsRes = engine::core::loadConfig<engine::jobs::JobsConfig>( registry );
		if ( !jobsRes ) {
			return studioConfigErr<engine::fx::Unit>( "CoreStudio.Jobs", std::move( jobsRes ).error() );
		}

		auto memRes = engine::core::loadConfig<engine::core::MemoryConfig>( registry );
		if ( !memRes ) {
			return studioConfigErr<engine::fx::Unit>( "CoreStudio", std::move( memRes ).error() );
		}
		memoryCfg_ = std::move( memRes ).value();

		auto entRes = engine::core::loadConfig<engine::ecs::EntityConfig>( registry );
		if ( !entRes ) {
			return studioConfigErr<engine::fx::Unit>( "CoreStudio", std::move( entRes ).error() );
		}
		entityCfg_ = std::move( entRes ).value();

		auto busRes = engine::core::loadConfig<engine::events::EventBusConfig>( registry );
		if ( !busRes ) {
			return studioConfigErr<engine::fx::Unit>( "CoreStudio", std::move( busRes ).error() );
		}
		eventBusCfg_ = std::move( busRes ).value();

		auto schRes = engine::core::loadConfig<engine::tick::SystemSchedulerConfig>( registry );
		if ( !schRes ) {
			return studioConfigErr<engine::fx::Unit>( "CoreStudio", std::move( schRes ).error() );
		}
		schedulerCfg_ = std::move( schRes ).value();
		schedulerCfg_.allowParallel = schedulerCfg_.allowParallel && studioCfg_.enableParallelScheduler;

		// Load optional subsystem configs ONLY when selected at startup (unselected optional
		// configs never block startup and can be loaded lazily when later opted into).
		if ( studioCfg_.enableStreamingEngine ) {
			auto strRes = engine::core::loadConfig<engine::streaming::ResourceStreamEngineConfig>( registry );
			if ( !strRes ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.Streaming", std::move( strRes ).error() );
			}
			streamCfg_ = std::move( strRes ).value();
			streamCfgLoaded_ = true;
		}
		if ( studioCfg_.enableSaveJournal ) {
			auto jrnRes =
				engine::core::loadConfig<engine::persistence::frontier::AtomicSaveJournalConfig>( registry );
			if ( !jrnRes ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.SaveJournal", std::move( jrnRes ).error() );
			}
			journalCfg_ = std::move( jrnRes ).value();
			journalCfgLoaded_ = true;
		}
		if ( studioCfg_.enableDeltaStore ) {
			auto dltRes =
				engine::core::loadConfig<engine::persistence::frontier::StreamingWorldDeltaStoreConfig>( registry );
			if ( !dltRes ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.DeltaStore", std::move( dltRes ).error() );
			}
			deltaStoreCfg_ = std::move( dltRes ).value();
			deltaStoreCfgLoaded_ = true;
		}
		if ( studioCfg_.enableReplayRecorder ) {
			auto rplRes =
				engine::core::loadConfig<engine::persistence::frontier::LongReplayDesyncBisectorConfig>( registry );
			if ( !rplRes ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.ReplayRecorder", std::move( rplRes ).error() );
			}
			replayCfg_ = std::move( rplRes ).value();
			replayCfgLoaded_ = true;
		}
		if ( studioCfg_.enableEncryptedTransport ) {
			auto netRes =
				engine::core::loadConfig<engine::network::frontier::EncryptedDeltaReplicationConfig>( registry );
			if ( !netRes ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.Network", std::move( netRes ).error() );
			}
			netCfg_ = std::move( netRes ).value();
			netCfgLoaded_ = true;
		}
		if ( studioCfg_.enableGraphDebugger ) {
			auto grpRes =
				engine::core::loadConfig<engine::graph::frontier::NodeGraphDebuggerAndGpuBackendConfig>( registry );
			if ( !grpRes ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.GraphDebugger", std::move( grpRes ).error() );
			}
			graphCfg_ = std::move( grpRes ).value();
			graphCfgLoaded_ = true;
		}

		// Pre-reserve ECS pools & core memory arenas so steady-state ticks stay zero-allocation!
		ecsRegistry_ = engine::ecs::Registry( entityCfg_ );
		ecsRegistry_.reserve( studioCfg_.defaultEntityReserve );
		ecsRegistry_.reserve<WorldTransformComponent>( studioCfg_.defaultEntityReserve );
		ecsRegistry_.reserve<WorldVelocityComponent>( studioCfg_.defaultEntityReserve );

		// streamEngine_ is shut down and scheduler_ is reset above prior to replacing eventBus_.
		eventBus_ = std::make_unique<engine::events::EventBus>( eventBusCfg_ );
		scheduler_ = std::make_unique<engine::tick::SystemScheduler>( *eventBus_, schedulerCfg_ );

		const size_t heapBytes = size_t( studioCfg_.defaultRelocatableHeapMiB ) * 1024u * 1024u;
		heap_ = std::make_unique<engine::core::RelocatableHeap>( heapBytes, memoryCfg_ );
		const size_t arenaBytes = size_t( studioCfg_.defaultFrameArenaKiB ) * 1024u;
		frameArena_ = std::make_unique<engine::core::Arena>( arenaBytes );

		if ( studioCfg_.enableDeltaStore ) {
			deltaStore_ = std::make_unique<engine::persistence::frontier::StreamingWorldDeltaStore>(
				deltaStoreCfg_, 1u, 0u, studioCfg_.defaultWorldSeed );
		} else {
			deltaStore_.reset();
		}
		if ( studioCfg_.enableReplayRecorder ) {
			replayRecorder_ = std::make_unique<engine::persistence::frontier::LongReplayRecorder>(
				replayCfg_, studioCfg_.defaultWorldSeed, 1u );
		} else {
			replayRecorder_.reset();
		}
		if ( studioCfg_.enableEncryptedTransport ) {
			auto qInit = netQuantizer_.init( netCfg_.quantization, netCfg_.replication );
			if ( !qInit ) {
				return studioErr<engine::fx::Unit>( StudioError{
					StudioErrorCode::NetworkFailure,
					"CoreStudio.NetQuantizer",
					"failed to initialize DeltaSnapshotQuantizer from config",
				} );
			}
		}

		// The host owns the worker pools. Bind the validated settings before a client
		// can fetch a default team, leaving construction lazy until the first dispatch.
		try {
			engine::core::startupSettings<engine::core::AllCoreTeam>( &acRes.value() );
			engine::core::startupSettings<engine::jobs::Scheduler>( &jobsRes.value() );
		} catch ( const std::logic_error& error ) {
			return studioErr<engine::fx::Unit>(
				StudioError{ StudioErrorCode::ConfigFailure, "CoreStudio.Workers", error.what() } );
		}

		// Opt-in streaming, persistence & extensibility subsystems (allocated ONLY when enabled!)
		if ( studioCfg_.enableViewDependentStreamer ) {
			auto vCfg = engine::core::loadConfig<engine::streaming::ViewDependentStreamerConfig>( registry );
			if ( !vCfg ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.ViewDependentStreamer",
														  std::move( vCfg ).error() );
			}
			viewStreamerCfg_ = std::move( vCfg ).value();
			auto streamer = std::make_unique<engine::streaming::ViewDependentStreamer>();
			auto vInit = streamer->initialize( viewStreamerCfg_ );
			if ( !vInit ) {
				return studioErr<engine::fx::Unit>(
					StudioError{ StudioErrorCode::StreamingFailure, "CoreStudio.ViewDependentStreamer",
								 "ViewDependentStreamer::initialize failed" } );
			}
			viewStreamer_ = std::move( streamer );
		}
		if ( studioCfg_.enableShaderPipelineStreamer || studioCfg_.enableResidentPrograms ) {
			auto shCfg = engine::core::loadConfig<engine::streaming::ShaderStreamerConfig>( registry );
			if ( !shCfg ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.ShaderPipelineStreamer",
														  std::move( shCfg ).error() );
			}
			shaderStreamerCfg_ = std::move( shCfg ).value();
		}
		if ( studioCfg_.enableTextureStreamPool ) {
			auto txCfg = engine::core::loadConfig<engine::streaming::TextureStreamPoolConfig>( registry );
			if ( !txCfg ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.TextureStreamPool",
														  std::move( txCfg ).error() );
			}
			texturePoolCfg_ = std::move( txCfg ).value();
		}
		if ( studioCfg_.enableAssetBundlePack ) {
			assetBundleReader_ = std::make_unique<engine::streaming::AssetBundleReader>();
		}
		if ( studioCfg_.enableSaveReplaySystem ) {
			auto srCfg = engine::core::loadConfig<engine::persistence::SaveReplaySystemConfig>( registry );
			if ( !srCfg ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.SaveReplaySystem",
														  std::move( srCfg ).error() );
			}
			saveReplayCfg_ = std::move( srCfg ).value();
			saveReplay_ = std::make_unique<SaveReplayBundle>( saveReplayCfg_ );
		}
		if ( studioCfg_.enableExtensibility ) {
			auto exCfg = engine::core::loadConfig<
				engine::core::extensibility::CrossPlatformI18nReflectionAndScriptingConfig>( registry );
			if ( !exCfg ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.Extensibility",
														  std::move( exCfg ).error() );
			}
			extensibilityCfg_ = std::move( exCfg ).value();
			extensibility_ = std::make_unique<ExtensibilityRuntime>( extensibilityCfg_ );
		}

		streamingReady_ = false;
		networkSessionReady_ = false;
		initialized_ = true;
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] const CoreAndStreamingStudioConfig& config() const noexcept { return studioCfg_; }

	// ---- Config & Curated Preset Stack Orchestration ----

	[[nodiscard]] engine::core::ConfigRegistry& configs() { return *configRegistry_; }
	[[nodiscard]] const engine::core::ConfigRegistry& configs() const { return *configRegistry_; }

	template <engine::core::BootstrappableConfig T> [[nodiscard]] engine::core::ConfigResult<T> loadConfig() {
		return engine::core::loadConfig<T>( *configRegistry_ );
	}

	template <engine::core::BootstrappableConfig T>
	[[nodiscard]] engine::core::ConfigResult<const T*> loadConfigPtr() {
		return engine::core::loadConfigPtr<T>( *configRegistry_ );
	}

	template <class T>
		requires engine::core::HasRegisteredConfigTraits<T>
	void setOverrideJson( std::string jsonPatch ) {
		engine::core::setEngineOverrideJsonFor<T>( *configRegistry_, std::move( jsonPatch ) );
	}

	[[nodiscard]] StudioResult<engine::core::PresetManifest> applyPreset( std::string_view presetId ) {
		if ( !initialized_ ) {
			return studioErr<engine::core::PresetManifest>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio",
							 "CoreStudio must be initialized before applyPreset" } );
		}
		auto res = engine::core::PresetLibrary::apply( *configRegistry_, presetId );
		if ( !res ) {
			return studioConfigErr<engine::core::PresetManifest>( "CoreStudio.PresetLibrary",
																  std::move( res ).error() );
		}
		return studioOk<engine::core::PresetManifest>( std::move( res ).value() );
	}

	[[nodiscard]] StudioResult<size_t> applyPresetStack( std::initializer_list<std::string_view> presetIds ) {
		return applyPresetStack( std::span<const std::string_view>( presetIds.begin(), presetIds.size() ) );
	}

	[[nodiscard]] StudioResult<size_t> applyPresetStack( std::span<const std::string_view> presetIds ) {
		if ( !initialized_ ) {
			return studioErr<size_t>( StudioError{ StudioErrorCode::NotInitialized, "CoreStudio",
												   "CoreStudio must be initialized before applyPresetStack" } );
		}
		auto res = engine::core::PresetLibrary::applyStack( *configRegistry_, presetIds );
		if ( !res ) {
			return studioConfigErr<size_t>( "CoreStudio.PresetLibrary", std::move( res ).error() );
		}
		return studioOk<size_t>( res.value() );
	}

	void resetPresets() {
		if ( configRegistry_ != nullptr ) {
			(void)engine::core::PresetLibrary::resetToDefaults( *configRegistry_ );
		}
	}

	[[nodiscard]] std::vector<std::string> activePresets() const {
		return engine::core::PresetLibrary::activePresetStack();
	}

	// ---- Fluent ECS Composition ----

	[[nodiscard]] engine::ecs::Registry& registry() noexcept { return ecsRegistry_; }
	[[nodiscard]] const engine::ecs::Registry& registry() const noexcept { return ecsRegistry_; }

	[[nodiscard]] EntityComposer spawnEntity() { return EntityComposer( ecsRegistry_ ); }
	[[nodiscard]] EntityComposer editEntity( engine::ecs::Entity e ) noexcept {
		return EntityComposer( ecsRegistry_, e );
	}
	bool destroyEntity( engine::ecs::Entity e ) { return ecsRegistry_.destroy( e ); }

	// ---- EventBus & Multi-Rate SystemScheduler ----

	[[nodiscard]] engine::events::EventBus& events() noexcept { return *eventBus_; }
	[[nodiscard]] const engine::events::EventBus& events() const noexcept { return *eventBus_; }
	[[nodiscard]] engine::tick::SystemScheduler& scheduler() noexcept { return *scheduler_; }
	[[nodiscard]] const engine::tick::SystemScheduler& scheduler() const noexcept { return *scheduler_; }

	template <class Payload>
	bool publishEvent( const Payload& ev, engine::events::DomainId domain = engine::events::kGlobalDomain ) {
		if ( !eventBus_ || !scheduler_ ) {
			return false;
		}
		eventBus_->registerEvent<Payload>();
		return scheduler_->publishImmediateAndWake( domain, ev ) > 0u;
	}

	engine::tick::AdvanceSummary advance( engine::units::Seconds dt ) {
		return scheduler_->advanceBySeconds( static_cast<double>( dt.raw() ) );
	}

	engine::tick::AdvanceSummary stepFrame( engine::units::Seconds dt ) {
		const double sec = static_cast<double>( dt.raw() );
		if ( !std::isfinite( sec ) || sec < 0.0 ) {
			throw std::invalid_argument( "Invalid or negative stepFrame dt" );
		}
		const double scaled = sec * double( engine::tick::kSecondNs ) + 0.5;
		const engine::events::SimTimeNs frameDtNs = static_cast<engine::events::SimTimeNs>( scaled );
		return scheduler_->stepFrame( frameDtNs );
	}

	// ---- AllCoreTeam & Zero-Alloc Pooled Memory ----

	[[nodiscard]] engine::core::AllCoreTeam& allCoreTeam() const { return engine::core::allCoreTeam(); }

	template <class Fn> void parallelFor( size_t itemCount, Fn&& fn, uint32_t requestedThreads = 0u ) const {
		if ( !studioCfg_.enableAllCoreTeam || itemCount <= 1u ) {
			for ( size_t i = 0u; i < itemCount; ++i ) {
				fn( i );
			}
			return;
		}
		engine::core::allCoreTeam().parallelForDeterministic( itemCount, std::forward<Fn>( fn ),
															  requestedThreads );
	}

	[[nodiscard]] engine::core::RelocatableHeap& heap() noexcept { return *heap_; }
	[[nodiscard]] const engine::core::RelocatableHeap& heap() const noexcept { return *heap_; }
	[[nodiscard]] engine::core::Arena& frameArena() noexcept { return *frameArena_; }
	void resetFrameArena() noexcept {
		if ( frameArena_ ) {
			frameArena_->reset();
		}
	}

	template <class T> [[nodiscard]] T* allocFrameScratch( size_t count ) noexcept {
		static_assert( std::is_trivially_destructible_v<T> );
		if ( !frameArena_ || count == 0u ) {
			return nullptr;
		}
		if ( count > ( std::numeric_limits<size_t>::max() / sizeof( T ) ) ) {
			return nullptr;
		}
		const size_t align = std::max<size_t>( alignof( T ), 16u );
		const size_t bytes = count * sizeof( T );
		return static_cast<T*>( frameArena_->tryAllocate( bytes, align ) );
	}

	// Computes the active FrameStreamBudget scaled from `defaultStreamingBudgetMs` (baseline 1.5 ms).
	[[nodiscard]] engine::streaming::FrameStreamBudget effectiveStreamingBudget() const noexcept {
		engine::streaming::FrameStreamBudget budget = streamCfg_.defaultFrameBudget;
		constexpr double kBaselineStreamingBudgetMs = 1.5;
		const double budgetMs = static_cast<double>( studioCfg_.defaultStreamingBudgetMs );
		if ( std::fabs( budgetMs - kBaselineStreamingBudgetMs ) > 1e-6 ) {
			const double scale =
				std::clamp( budgetMs / kBaselineStreamingBudgetMs, 0.05 / kBaselineStreamingBudgetMs,
							100.0 / kBaselineStreamingBudgetMs );
			const auto scaleSize = [scale]( size_t base, size_t lo, size_t hi ) noexcept -> size_t {
				const double scaled = static_cast<double>( base ) * scale;
				if ( scaled <= static_cast<double>( lo ) ) {
					return lo;
				}
				if ( scaled >= static_cast<double>( hi ) ) {
					return hi;
				}
				return static_cast<size_t>( std::llround( scaled ) );
			};
			const auto scaleU32 = [scale]( uint32_t base, uint32_t lo, uint32_t hi ) noexcept -> uint32_t {
				const double scaled = static_cast<double>( base ) * scale;
				if ( scaled <= static_cast<double>( lo ) ) {
					return lo;
				}
				if ( scaled >= static_cast<double>( hi ) ) {
					return hi;
				}
				return static_cast<uint32_t>( std::llround( scaled ) );
			};
			const size_t minAsset = std::min<size_t>( 65536u, budget.maxAssetHeapBytes );
			budget.maxAssetBytesPerFrame =
				scaleSize( budget.maxAssetBytesPerFrame, minAsset, budget.maxAssetHeapBytes );
			budget.maxAssetMountsPerFrame = scaleU32( budget.maxAssetMountsPerFrame, 1u, 1024u );
			budget.maxTextureIoBytesPerFrame =
				scaleSize( budget.maxTextureIoBytesPerFrame, 65536u, 4294967296ull );
			budget.maxTextureLoadsPerFrame = scaleU32( budget.maxTextureLoadsPerFrame, 1u, 256u );
			budget.maxPsoSubmitsPerFrame = scaleU32( budget.maxPsoSubmitsPerFrame, 1u, 256u );
			budget.defragBytesPerFrame = scaleSize( budget.defragBytesPerFrame, 0u, 67108864u );
		}
		return budget;
	}

	// ---- Predictive Streaming Engine (Metal GPU-backed under Objective-C++) ----
#ifdef __OBJC__
	[[nodiscard]] StudioResult<engine::fx::Unit> initializeStreaming( id<MTLDevice> gpu,
																	  id<MTLLibrary> feedbackLib = nil ) {
		if ( !initialized_ ) {
			return studioErr<engine::fx::Unit>( StudioError{
				StudioErrorCode::NotInitialized, "CoreStudio.Streaming", "CoreStudio is not initialized" } );
		}
		if ( !studioCfg_.enableStreamingEngine ) {
			streamingReady_ = false;
			return studioErr<engine::fx::Unit>(
				StudioError{ StudioErrorCode::StreamingFailure, "CoreStudio.Streaming",
							 "Streaming engine is disabled in CoreAndStreamingStudioConfig" } );
		}
		if ( !streamCfgLoaded_ && configRegistry_ != nullptr ) {
			auto strRes = engine::core::loadConfig<engine::streaming::ResourceStreamEngineConfig>( *configRegistry_ );
			if ( !strRes ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.Streaming", std::move( strRes ).error() );
			}
			streamCfg_ = std::move( strRes ).value();
			streamCfgLoaded_ = true;
		}
		auto res = streamEngine_.initialize( gpu, feedbackLib, streamCfg_, eventBus_.get() );
		if ( !res ) {
			return studioErr<engine::fx::Unit>( StudioError{ StudioErrorCode::StreamingFailure,
															 "CoreStudio.Streaming",
															 "ResourceStreamEngine initialization failed" } );
		}
		streamingReady_ = true;
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] StudioResult<engine::streaming::StreamTickReport>
	tickStreaming( engine::units::Pos3Meters cameraPosM, engine::units::Vel3Mps cameraVelMps,
				   const simd_float4* frustumPlanes = nullptr ) {
		if ( !streamingReady_ ) {
			return studioErr<engine::streaming::StreamTickReport>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.Streaming",
							 "initializeStreaming() must succeed before tickStreaming()" } );
		}
		const engine::streaming::FrameStreamBudget budget = effectiveStreamingBudget();
		auto res = streamEngine_.tick( cameraPosM.toCm().raw(), cameraVelMps.toCmPerSec().raw(), frustumPlanes,
									   budget, scheduler_->nowNs() );
		if ( !res ) {
			return studioErr<engine::streaming::StreamTickReport>(
				StudioError{ StudioErrorCode::StreamingFailure, "CoreStudio.Streaming",
							 "ResourceStreamEngine tick failed" } );
		}
		return studioOk<engine::streaming::StreamTickReport>( res.value() );
	}

	[[nodiscard]] engine::streaming::ResourceStreamEngine& streaming() noexcept { return streamEngine_; }
	[[nodiscard]] const engine::streaming::ResourceStreamEngine& streaming() const noexcept {
		return streamEngine_;
	}
#endif
	[[nodiscard]] bool isStreamingReady() const noexcept { return streamingReady_; }

	// ---- Frontier Persistence: AtomicSaveJournal, StreamingWorldDeltaStore & LongReplay ----

	[[nodiscard]] StudioResult<engine::fx::Unit> initSaveJournal( std::filesystem::path saveRootDir,
																  std::span<const uint8_t> authKey = {} ) {
		if ( !initialized_ ) {
			return studioErr<engine::fx::Unit>( StudioError{
				StudioErrorCode::NotInitialized, "CoreStudio.SaveJournal", "CoreStudio is not initialized" } );
		}
		if ( !studioCfg_.enableSaveJournal ) {
			saveJournal_.reset();
			return studioErr<engine::fx::Unit>(
				StudioError{ StudioErrorCode::PersistenceFailure, "CoreStudio.SaveJournal",
							 "Save journal is disabled in CoreAndStreamingStudioConfig" } );
		}
		if ( !journalCfgLoaded_ && configRegistry_ != nullptr ) {
			auto jrnRes =
				engine::core::loadConfig<engine::persistence::frontier::AtomicSaveJournalConfig>( *configRegistry_ );
			if ( !jrnRes ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.SaveJournal", std::move( jrnRes ).error() );
			}
			journalCfg_ = std::move( jrnRes ).value();
			journalCfgLoaded_ = true;
		}
		saveJournal_ = std::make_unique<engine::persistence::frontier::AtomicSaveJournal>(
			std::move( saveRootDir ), journalCfg_, authKey );
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] engine::persistence::frontier::AtomicSaveJournal* saveJournal() noexcept {
		return saveJournal_.get();
	}

	[[nodiscard]] StudioResult<std::vector<uint8_t>>
	sealSaveEnvelope( std::span<const uint8_t> payload,
					  engine::persistence::frontier::CommitMetadata meta = {} ) {
		if ( !saveJournal_ ) {
			return studioErr<std::vector<uint8_t>>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.SaveJournal",
							 "initSaveJournal() must be called before sealSaveEnvelope()" } );
		}
		auto res = saveJournal_->sealEnvelope( payload, meta );
		if ( !res ) {
			return studioErr<std::vector<uint8_t>>( StudioError{ StudioErrorCode::PersistenceFailure,
																 "CoreStudio.SaveJournal",
																 "AtomicSaveJournal::sealEnvelope failed" } );
		}
		return studioOk<std::vector<uint8_t>>( std::move( res ).value() );
	}

	[[nodiscard]] StudioResult<engine::persistence::frontier::JournalManifest>
	verifySaveEnvelope( std::span<const uint8_t> image ) const {
		if ( !saveJournal_ ) {
			return studioErr<engine::persistence::frontier::JournalManifest>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.SaveJournal",
							 "initSaveJournal() must be called before verifySaveEnvelope()" } );
		}
		auto res = saveJournal_->verifyEnvelope( image );
		if ( !res ) {
			return studioErr<engine::persistence::frontier::JournalManifest>(
				StudioError{ StudioErrorCode::PersistenceFailure, "CoreStudio.SaveJournal",
							 "AtomicSaveJournal::verifyEnvelope rejected save image" } );
		}
		return studioOk<engine::persistence::frontier::JournalManifest>( res.value() );
	}

	[[nodiscard]] StudioResult<engine::persistence::frontier::StreamingWorldDeltaStore*>
	enableWorldDeltaStore( uint32_t worldId = 1u, uint32_t regionEpoch = 0u ) {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::persistence::frontier::StreamingWorldDeltaStore*>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.DeltaStore",
							 "CoreStudio must be initialized before enableWorldDeltaStore()" } );
		}
		if ( deltaStore_ == nullptr ) {
			auto dltRes = engine::core::loadConfig<engine::persistence::frontier::StreamingWorldDeltaStoreConfig>(
				*configRegistry_ );
			if ( !dltRes ) {
				return studioConfigErr<engine::persistence::frontier::StreamingWorldDeltaStore*>(
					"CoreStudio.DeltaStore", std::move( dltRes ).error() );
			}
			deltaStoreCfg_ = std::move( dltRes ).value();
			deltaStoreCfgLoaded_ = true;
			deltaStore_ = std::make_unique<engine::persistence::frontier::StreamingWorldDeltaStore>(
				deltaStoreCfg_, worldId, regionEpoch, studioCfg_.defaultWorldSeed );
		}
		return studioOk<engine::persistence::frontier::StreamingWorldDeltaStore*>( deltaStore_.get() );
	}

	[[nodiscard]] StudioResult<engine::persistence::frontier::LongReplayRecorder*>
	enableReplayRecorder( uint32_t sessionId = 1u ) {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::persistence::frontier::LongReplayRecorder*>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.ReplayRecorder",
							 "CoreStudio must be initialized before enableReplayRecorder()" } );
		}
		if ( replayRecorder_ == nullptr ) {
			auto rplRes = engine::core::loadConfig<engine::persistence::frontier::LongReplayDesyncBisectorConfig>(
				*configRegistry_ );
			if ( !rplRes ) {
				return studioConfigErr<engine::persistence::frontier::LongReplayRecorder*>(
					"CoreStudio.ReplayRecorder", std::move( rplRes ).error() );
			}
			replayCfg_ = std::move( rplRes ).value();
			replayCfgLoaded_ = true;
			replayRecorder_ = std::make_unique<engine::persistence::frontier::LongReplayRecorder>(
				replayCfg_, studioCfg_.defaultWorldSeed, sessionId );
		}
		return studioOk<engine::persistence::frontier::LongReplayRecorder*>( replayRecorder_.get() );
	}

	[[nodiscard]] engine::persistence::frontier::StreamingWorldDeltaStore* worldDeltaStore() noexcept {
		return deltaStore_.get();
	}
	[[nodiscard]] const engine::persistence::frontier::StreamingWorldDeltaStore*
	worldDeltaStore() const noexcept {
		return deltaStore_.get();
	}
	[[nodiscard]] engine::persistence::frontier::LongReplayRecorder* replayRecorder() noexcept {
		return replayRecorder_.get();
	}
	[[nodiscard]] const engine::persistence::frontier::LongReplayRecorder* replayRecorder() const noexcept {
		return replayRecorder_.get();
	}

	// ---- Frontier Network: AuthenticatedTransport & DeltaSnapshotQuantizer ----

	[[nodiscard]] StudioResult<engine::fx::Unit> initNetworkSession(
		std::span<const uint8_t, engine::network::frontier::kChaChaKeyBytes> key,
		std::span<const uint8_t, 4u> sessionSalt,
		std::span<const engine::network::frontier::ChannelMode> channelModes = {},
		engine::network::frontier::PeerRole localRole = engine::network::frontier::PeerRole::Client ) {
		if ( !initialized_ ) {
			return studioErr<engine::fx::Unit>( StudioError{
				StudioErrorCode::NotInitialized, "CoreStudio.Network", "CoreStudio is not initialized" } );
		}
		if ( !netCfgLoaded_ && configRegistry_ != nullptr ) {
			auto netRes = engine::core::loadConfig<engine::network::frontier::EncryptedDeltaReplicationConfig>(
				*configRegistry_ );
			if ( !netRes ) {
				return studioConfigErr<engine::fx::Unit>( "CoreStudio.Network", std::move( netRes ).error() );
			}
			netCfg_ = std::move( netRes ).value();
			auto qInit = netQuantizer_.init( netCfg_.quantization, netCfg_.replication );
			if ( !qInit ) {
				return studioErr<engine::fx::Unit>( StudioError{
					StudioErrorCode::NetworkFailure, "CoreStudio.NetQuantizer",
					"failed to initialize DeltaSnapshotQuantizer from config" } );
			}
			netCfgLoaded_ = true;
		}
		std::vector<engine::network::frontier::ChannelMode> defaultModes;
		std::span<const engine::network::frontier::ChannelMode> effectiveModes = channelModes;
		if ( effectiveModes.empty() ) {
			defaultModes.assign( netCfg_.transport.channelCount,
								 engine::network::frontier::ChannelMode::ReliableOrdered );
			if ( defaultModes.size() > 1u ) {
				defaultModes.back() = engine::network::frontier::ChannelMode::UnreliableUnsequenced;
			}
			effectiveModes = defaultModes;
		}
		auto res = netTransport_.init( netCfg_.transport, key, sessionSalt, effectiveModes, localRole );
		if ( !res ) {
			return studioErr<engine::fx::Unit>( StudioError{ StudioErrorCode::NetworkFailure,
															 "CoreStudio.Network",
															 "AuthenticatedTransport::init failed" } );
		}
		networkSessionReady_ = true;
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] bool isNetworkSessionReady() const noexcept { return networkSessionReady_; }
	[[nodiscard]] engine::network::frontier::AuthenticatedTransport& netTransport() noexcept {
		return netTransport_;
	}
	[[nodiscard]] engine::network::frontier::DeltaSnapshotQuantizer& netQuantizer() noexcept {
		return netQuantizer_;
	}

	// ---- Frontier NodeGraph Debugger ----

	[[nodiscard]] StudioResult<engine::graph::frontier::GraphDebugSession*> enableGraphDebugger() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::graph::frontier::GraphDebugSession*>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.GraphDebugger",
							 "CoreStudio must be initialized before enableGraphDebugger()" } );
		}
		if ( !graphCfgLoaded_ ) {
			auto grpRes = engine::core::loadConfig<engine::graph::frontier::NodeGraphDebuggerAndGpuBackendConfig>(
				*configRegistry_ );
			if ( !grpRes ) {
				return studioConfigErr<engine::graph::frontier::GraphDebugSession*>(
					"CoreStudio.GraphDebugger", std::move( grpRes ).error() );
			}
			graphCfg_ = std::move( grpRes ).value();
			graphCfgLoaded_ = true;
		}
		graphDebugSession_.attach( graphCfg_.debugger );
		return studioOk<engine::graph::frontier::GraphDebugSession*>( &graphDebugSession_ );
	}

	void attachGraphDebugger() {
		if ( initialized_ && studioCfg_.enableGraphDebugger ) {
			if ( !graphCfgLoaded_ && configRegistry_ != nullptr ) {
				auto grpRes = engine::core::loadConfig<engine::graph::frontier::NodeGraphDebuggerAndGpuBackendConfig>(
					*configRegistry_ );
				if ( !grpRes ) {
					return;
				}
				graphCfg_ = std::move( grpRes ).value();
				graphCfgLoaded_ = true;
			}
			graphDebugSession_.attach( graphCfg_.debugger );
		}
	}

	void detachGraphDebugger() noexcept { graphDebugSession_.detach(); }

	[[nodiscard]] engine::graph::frontier::GraphDebugSession& graphDebugger() noexcept {
		return graphDebugSession_;
	}
	[[nodiscard]] engine::graph::frontier::GraphDebugStepper& graphStepper() noexcept {
		return graphDebugStepper_;
	}

	// ---- Zero-Cost Opt-In View-Dependent Streaming, Bundle Pack, Shaders, Textures,
	//      Save/Replay & Cross-Platform Extensibility Subsystems ----

	[[nodiscard]] StudioResult<engine::streaming::ViewDependentStreamer*>
	enableViewDependentStreamer( uint32_t maxThreads = 0u ) {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::streaming::ViewDependentStreamer*>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.ViewDependentStreamer",
							 "CoreStudio must be initialized before enableViewDependentStreamer()" } );
		}
		if ( viewStreamer_ == nullptr ) {
			auto cfg =
				engine::core::loadConfig<engine::streaming::ViewDependentStreamerConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::streaming::ViewDependentStreamer*>(
					"CoreStudio.ViewDependentStreamer", std::move( cfg ).error() );
			}
			viewStreamerCfg_ = std::move( cfg ).value();
			auto s = std::make_unique<engine::streaming::ViewDependentStreamer>();
			auto res = s->initialize( viewStreamerCfg_, maxThreads );
			if ( !res ) {
				return studioErr<engine::streaming::ViewDependentStreamer*>(
					StudioError{ StudioErrorCode::StreamingFailure, "CoreStudio.ViewDependentStreamer",
								 "ViewDependentStreamer::initialize failed" } );
			}
			viewStreamer_ = std::move( s );
		}
		return studioOk<engine::streaming::ViewDependentStreamer*>( viewStreamer_.get() );
	}

#ifdef __OBJC__
	[[nodiscard]] StudioResult<engine::streaming::ViewDependentStreamer*>
	enableViewDependentStreamerGpu( id<MTLDevice> device, uint32_t maxThreads = 0u ) {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::streaming::ViewDependentStreamer*>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.ViewDependentStreamer",
							 "CoreStudio must be initialized before enableViewDependentStreamerGpu()" } );
		}
		if ( viewStreamer_ == nullptr ) {
			auto cfg =
				engine::core::loadConfig<engine::streaming::ViewDependentStreamerConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::streaming::ViewDependentStreamer*>(
					"CoreStudio.ViewDependentStreamer", std::move( cfg ).error() );
			}
			viewStreamerCfg_ = std::move( cfg ).value();
			auto s = std::make_unique<engine::streaming::ViewDependentStreamer>();
			auto res = s->initialize( viewStreamerCfg_, maxThreads, device );
			if ( !res ) {
				return studioErr<engine::streaming::ViewDependentStreamer*>(
					StudioError{ StudioErrorCode::StreamingFailure, "CoreStudio.ViewDependentStreamer",
								 "ViewDependentStreamer::initialize (GPU) failed" } );
			}
			viewStreamer_ = std::move( s );
		}
		return studioOk<engine::streaming::ViewDependentStreamer*>( viewStreamer_.get() );
	}
#endif

	[[nodiscard]] bool hasViewDependentStreamer() const noexcept { return viewStreamer_ != nullptr; }
	[[nodiscard]] engine::streaming::ViewDependentStreamer* viewDependentStreamer() noexcept {
		return viewStreamer_.get();
	}
	[[nodiscard]] const engine::streaming::ViewDependentStreamer* viewDependentStreamer() const noexcept {
		return viewStreamer_.get();
	}

	// Fluent view-dependent streaming update forwarding directly into ViewDependentStreamer when enabled.
	[[nodiscard]] StudioResult<engine::streaming::ViewStreamTickReport>
	updateViewStreaming( const ViewStreamCameraState& camera, bool evaluateCpuViews = true ) {
		if ( viewStreamer_ == nullptr ) {
			return studioErr<engine::streaming::ViewStreamTickReport>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.ViewDependentStreamer",
							 "ViewDependentStreamer is not enabled; call enableViewDependentStreamer() first" } );
		}
		const std::array<engine::streaming::StreamingViewDesc, 1u> views{ camera.toStreamingViewDesc() };
		engine::streaming::ViewStreamTickReport rep = viewStreamer_->tick( views, evaluateCpuViews );
		if ( rep.error != engine::streaming::ViewStreamerError::None ) {
			return studioErr<engine::streaming::ViewStreamTickReport>(
				StudioError{ StudioErrorCode::StreamingFailure, "CoreStudio.ViewDependentStreamer",
							 "ViewDependentStreamer::tick reported an error" } );
		}
		return studioOk<engine::streaming::ViewStreamTickReport>( rep );
	}

	[[nodiscard]] StudioResult<engine::streaming::ViewStreamTickReport>
	updateViewStreaming( std::span<const ViewStreamCameraState> cameras, bool evaluateCpuViews = true ) {
		if ( viewStreamer_ == nullptr ) {
			return studioErr<engine::streaming::ViewStreamTickReport>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.ViewDependentStreamer",
							 "ViewDependentStreamer is not enabled; call enableViewDependentStreamer() first" } );
		}
		std::array<engine::streaming::StreamingViewDesc, engine::streaming::kViewMaxActiveViews> views{};
		const size_t count = std::min<size_t>( cameras.size(), engine::streaming::kViewMaxActiveViews );
		for ( size_t i = 0u; i < count; ++i ) {
			views[i] = cameras[i].toStreamingViewDesc();
		}
		engine::streaming::ViewStreamTickReport rep = viewStreamer_->tick(
			std::span<const engine::streaming::StreamingViewDesc>( views.data(), count ), evaluateCpuViews );
		if ( rep.error != engine::streaming::ViewStreamerError::None ) {
			return studioErr<engine::streaming::ViewStreamTickReport>(
				StudioError{ StudioErrorCode::StreamingFailure, "CoreStudio.ViewDependentStreamer",
							 "ViewDependentStreamer::tick reported an error" } );
		}
		return studioOk<engine::streaming::ViewStreamTickReport>( rep );
	}

#ifdef __OBJC__
	[[nodiscard]] StudioResult<engine::streaming::ShaderPipelineStreamer*>
	enableShaderPipelineStreamer( id<MTLDevice> gpu ) {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::streaming::ShaderPipelineStreamer*>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.ShaderPipelineStreamer",
							 "CoreStudio must be initialized before enableShaderPipelineStreamer()" } );
		}
		if ( shaderPipelineStreamer_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::streaming::ShaderStreamerConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::streaming::ShaderPipelineStreamer*>(
					"CoreStudio.ShaderPipelineStreamer", std::move( cfg ).error() );
			}
			shaderStreamerCfg_ = std::move( cfg ).value();
			auto s = std::make_unique<engine::streaming::ShaderPipelineStreamer>();
			auto res = s->initialize( gpu, shaderStreamerCfg_ );
			if ( !res ) {
				return studioErr<engine::streaming::ShaderPipelineStreamer*>( StudioError{
					StudioErrorCode::StreamingFailure, "CoreStudio.ShaderPipelineStreamer",
					std::string( "ShaderPipelineStreamer::initialize failed: " ) +
						engine::streaming::streamErrorName( res.error() ) } );
			}
			shaderPipelineStreamer_ = std::move( s );
		}
		return studioOk<engine::streaming::ShaderPipelineStreamer*>( shaderPipelineStreamer_.get() );
	}

	[[nodiscard]] engine::streaming::ShaderPipelineStreamer* shaderPipelineStreamer() noexcept {
		return shaderPipelineStreamer_.get();
	}
	[[nodiscard]] const engine::streaming::ShaderPipelineStreamer* shaderPipelineStreamer() const noexcept {
		return shaderPipelineStreamer_.get();
	}

	[[nodiscard]] StudioResult<engine::streaming::TextureStreamPool*>
	enableTextureStreamPool( id<MTLDevice> gpu, id<MTLLibrary> feedbackLib = nil ) {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::streaming::TextureStreamPool*>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.TextureStreamPool",
							 "CoreStudio must be initialized before enableTextureStreamPool()" } );
		}
		if ( textureStreamPool_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::streaming::TextureStreamPoolConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::streaming::TextureStreamPool*>( "CoreStudio.TextureStreamPool",
																			   std::move( cfg ).error() );
			}
			texturePoolCfg_ = std::move( cfg ).value();
			auto s = std::make_unique<engine::streaming::TextureStreamPool>();
			auto res = s->initialize( gpu, feedbackLib, texturePoolCfg_ );
			if ( !res ) {
				return studioErr<engine::streaming::TextureStreamPool*>(
					StudioError{ StudioErrorCode::StreamingFailure, "CoreStudio.TextureStreamPool",
								 std::string( "TextureStreamPool::initialize failed: " ) +
									 engine::streaming::streamErrorName( res.error() ) } );
			}
			textureStreamPool_ = std::move( s );
		}
		return studioOk<engine::streaming::TextureStreamPool*>( textureStreamPool_.get() );
	}

	[[nodiscard]] engine::streaming::TextureStreamPool* textureStreamPool() noexcept {
		return textureStreamPool_.get();
	}
	[[nodiscard]] const engine::streaming::TextureStreamPool* textureStreamPool() const noexcept {
		return textureStreamPool_.get();
	}

	[[nodiscard]] StudioResult<engine::streaming::ResidentPrograms*>
	enableResidentPrograms( id<MTLDevice> gpu, id<MTLLibrary> shaders,
							std::string libraryName = "DefaultShaders" ) {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::streaming::ResidentPrograms*>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.ResidentPrograms",
							 "CoreStudio must be initialized before enableResidentPrograms()" } );
		}
		if ( residentPrograms_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::streaming::ShaderStreamerConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::streaming::ResidentPrograms*>( "CoreStudio.ResidentPrograms",
																			  std::move( cfg ).error() );
			}
			shaderStreamerCfg_ = std::move( cfg ).value();
			try {
				residentPrograms_ = std::make_unique<engine::streaming::ResidentPrograms>(
					gpu, shaders, shaderStreamerCfg_, std::move( libraryName ) );
			} catch ( const std::exception& ex ) {
				return studioErr<engine::streaming::ResidentPrograms*>(
					StudioError{ StudioErrorCode::StreamingFailure, "CoreStudio.ResidentPrograms", ex.what() } );
			}
		}
		return studioOk<engine::streaming::ResidentPrograms*>( residentPrograms_.get() );
	}

	[[nodiscard]] engine::streaming::ResidentPrograms* residentPrograms() noexcept {
		return residentPrograms_.get();
	}
	[[nodiscard]] const engine::streaming::ResidentPrograms* residentPrograms() const noexcept {
		return residentPrograms_.get();
	}
#endif

	[[nodiscard]] bool hasShaderPipelineStreamer() const noexcept {
#ifdef __OBJC__
		return shaderPipelineStreamer_ != nullptr;
#else
		return false;
#endif
	}
	[[nodiscard]] bool hasTextureStreamPool() const noexcept {
#ifdef __OBJC__
		return textureStreamPool_ != nullptr;
#else
		return false;
#endif
	}
	[[nodiscard]] bool hasResidentPrograms() const noexcept {
#ifdef __OBJC__
		return residentPrograms_ != nullptr;
#else
		return false;
#endif
	}
	[[nodiscard]] const engine::streaming::ShaderStreamerConfig& shaderStreamerConfig() const noexcept {
		return shaderStreamerCfg_;
	}
	[[nodiscard]] const engine::streaming::TextureStreamPoolConfig& textureStreamPoolConfig() const noexcept {
		return texturePoolCfg_;
	}

	[[nodiscard]] StudioResult<engine::streaming::AssetBundleReader*> enableAssetBundleReader() {
		if ( !initialized_ ) {
			return studioErr<engine::streaming::AssetBundleReader*>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.AssetBundlePack",
							 "CoreStudio must be initialized before enableAssetBundleReader()" } );
		}
		if ( assetBundleReader_ == nullptr ) {
			assetBundleReader_ = std::make_unique<engine::streaming::AssetBundleReader>();
		}
		return studioOk<engine::streaming::AssetBundleReader*>( assetBundleReader_.get() );
	}

	[[nodiscard]] StudioResult<engine::streaming::AssetBundleReader*>
	openAssetBundle( const std::string& path, bool verifyAllEntries = false ) {
		auto rRes = enableAssetBundleReader();
		if ( !rRes ) {
			return rRes;
		}
		auto openRes = rRes.value()->open( path, verifyAllEntries );
		if ( !openRes ) {
			return studioErr<engine::streaming::AssetBundleReader*>(
				StudioError{ StudioErrorCode::StreamingFailure, "CoreStudio.AssetBundlePack",
							 std::string( "AssetBundleReader::open failed: " ) +
								 engine::streaming::streamErrorName( openRes.error() ) } );
		}
		return rRes;
	}

	[[nodiscard]] StudioResult<engine::streaming::AssetBundleWriter*>
	enableAssetBundleWriter( uint32_t pageAlignment = engine::streaming::kOrraPakDefaultPageAlign ) {
		if ( !initialized_ ) {
			return studioErr<engine::streaming::AssetBundleWriter*>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.AssetBundlePack",
							 "CoreStudio must be initialized before enableAssetBundleWriter()" } );
		}
		if ( assetBundleWriter_ == nullptr ) {
			assetBundleWriter_ = std::make_unique<engine::streaming::AssetBundleWriter>( pageAlignment );
		}
		return studioOk<engine::streaming::AssetBundleWriter*>( assetBundleWriter_.get() );
	}

	[[nodiscard]] bool hasAssetBundleReader() const noexcept { return assetBundleReader_ != nullptr; }
	[[nodiscard]] engine::streaming::AssetBundleReader* assetBundleReader() noexcept {
		return assetBundleReader_.get();
	}
	[[nodiscard]] const engine::streaming::AssetBundleReader* assetBundleReader() const noexcept {
		return assetBundleReader_.get();
	}
	[[nodiscard]] bool hasAssetBundleWriter() const noexcept { return assetBundleWriter_ != nullptr; }
	[[nodiscard]] engine::streaming::AssetBundleWriter* assetBundleWriter() noexcept {
		return assetBundleWriter_.get();
	}
	[[nodiscard]] const engine::streaming::AssetBundleWriter* assetBundleWriter() const noexcept {
		return assetBundleWriter_.get();
	}

	[[nodiscard]] StudioResult<SaveReplayBundle*> enableSaveReplaySystem() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<SaveReplayBundle*>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.SaveReplaySystem",
							 "CoreStudio must be initialized before enableSaveReplaySystem()" } );
		}
		if ( saveReplay_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::persistence::SaveReplaySystemConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<SaveReplayBundle*>( "CoreStudio.SaveReplaySystem",
														   std::move( cfg ).error() );
			}
			saveReplayCfg_ = std::move( cfg ).value();
			saveReplay_ = std::make_unique<SaveReplayBundle>( saveReplayCfg_ );
		}
		return studioOk<SaveReplayBundle*>( saveReplay_.get() );
	}

	[[nodiscard]] bool hasSaveReplaySystem() const noexcept { return saveReplay_ != nullptr; }
	[[nodiscard]] SaveReplayBundle* saveReplaySystem() noexcept { return saveReplay_.get(); }
	[[nodiscard]] const SaveReplayBundle* saveReplaySystem() const noexcept { return saveReplay_.get(); }
	[[nodiscard]] engine::persistence::TimeScrubRing* timeScrubRing() noexcept {
		return saveReplay_ != nullptr ? &saveReplay_->scrubRing : nullptr;
	}
	[[nodiscard]] const engine::persistence::TimeScrubRing* timeScrubRing() const noexcept {
		return saveReplay_ != nullptr ? &saveReplay_->scrubRing : nullptr;
	}
	[[nodiscard]] engine::persistence::SchemaMigrationRegistry* schemaMigrations() noexcept {
		return saveReplay_ != nullptr ? &saveReplay_->migrations : nullptr;
	}
	[[nodiscard]] const engine::persistence::SchemaMigrationRegistry* schemaMigrations() const noexcept {
		return saveReplay_ != nullptr ? &saveReplay_->migrations : nullptr;
	}

	[[nodiscard]] StudioResult<ExtensibilityRuntime*> enableExtensibility() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<ExtensibilityRuntime*>(
				StudioError{ StudioErrorCode::NotInitialized, "CoreStudio.Extensibility",
							 "CoreStudio must be initialized before enableExtensibility()" } );
		}
		if ( extensibility_ == nullptr ) {
			auto cfg = engine::core::loadConfig<
				engine::core::extensibility::CrossPlatformI18nReflectionAndScriptingConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<ExtensibilityRuntime*>( "CoreStudio.Extensibility",
															   std::move( cfg ).error() );
			}
			extensibilityCfg_ = std::move( cfg ).value();
			extensibility_ = std::make_unique<ExtensibilityRuntime>( extensibilityCfg_ );
		}
		return studioOk<ExtensibilityRuntime*>( extensibility_.get() );
	}

	[[nodiscard]] bool hasExtensibility() const noexcept { return extensibility_ != nullptr; }
	[[nodiscard]] ExtensibilityRuntime* extensibility() noexcept { return extensibility_.get(); }
	[[nodiscard]] const ExtensibilityRuntime* extensibility() const noexcept { return extensibility_.get(); }
	[[nodiscard]] engine::core::extensibility::OrraPatchEngine* patchEngine() noexcept {
		return extensibility_ != nullptr ? &extensibility_->patcher : nullptr;
	}
	[[nodiscard]] const engine::core::extensibility::OrraPatchEngine* patchEngine() const noexcept {
		return extensibility_ != nullptr ? &extensibility_->patcher : nullptr;
	}
	[[nodiscard]] engine::core::extensibility::LocalizationEngine* localization() noexcept {
		return extensibility_ != nullptr ? &extensibility_->localization : nullptr;
	}
	[[nodiscard]] const engine::core::extensibility::LocalizationEngine* localization() const noexcept {
		return extensibility_ != nullptr ? &extensibility_->localization : nullptr;
	}
	[[nodiscard]] engine::core::extensibility::SandboxedScriptVm* scriptVm() noexcept {
		return extensibility_ != nullptr ? &extensibility_->scriptVm : nullptr;
	}
	[[nodiscard]] const engine::core::extensibility::SandboxedScriptVm* scriptVm() const noexcept {
		return extensibility_ != nullptr ? &extensibility_->scriptVm : nullptr;
	}
};

} // namespace engine::api
