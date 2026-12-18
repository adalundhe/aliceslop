#pragma once

#include "Engine/API/AiAndGameplayStudio.hpp"
#include "Engine/API/AudioStudio.hpp"
#include "Engine/API/CharacterMotionAndBioStudio.hpp"
#include "Engine/API/CinemaAndAutomationStudio.hpp"
#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/API/FrontierRenderStudio.hpp"
#include "Engine/API/PhysicsStudio.hpp"
#include "Engine/API/ProductionAndPlatformStudio.hpp"
#include "Engine/API/VisualsAndMaterialsStudio.hpp"
#include "Engine/API/WorldAndWeatherStudio.hpp"
#include "Engine/Camera/TracksAndFollow/CameraTrackAutomation.hpp"
#include "Engine/Core/Automation/UniversalAutomationDirector.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/Render/EngineFrameRenderer.hpp"
#include "Engine/Render/FramePacer.hpp"
#include "Engine/Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <simd/simd.h>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::api {

// ============================================================================
// Mirrored Config Schema (`Engine/Config/API/orra_engine_config.json`)
// ============================================================================
struct OrraEngineConfig {
	uint32_t schemaVersion = 1u;
	bool enableVisuals = true;
	bool enableAudio = false;
	bool enablePhysics = false;
	bool enableAi = false;
	bool enableMotionAndBio = false;
	bool enableWorldAndWeather = false;
	bool enableCinemaAndAutomation = false;
	bool enableFrontierRender = false;
	bool enableProductionAndPlatform = false;
	bool autoWireSharedBuses = true;
	float defaultFixedDtHz = 60.0f;
	bool resetFrameArenaEachTick = true;

	[[nodiscard]] static engine::core::ConfigResult<OrraEngineConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		OrraEngineConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enableVisuals = r.requireBool( "enable_visuals" );
		cfg.enableAudio = r.requireBool( "enable_audio" );
		cfg.enablePhysics = r.requireBool( "enable_physics" );
		cfg.enableAi = r.requireBool( "enable_ai" );
		cfg.enableMotionAndBio = r.requireBool( "enable_motion_and_bio" );
		if ( obj.contains( "enable_world_and_weather" ) ) {
			cfg.enableWorldAndWeather = r.requireBool( "enable_world_and_weather" );
		}
		if ( obj.contains( "enable_cinema_and_automation" ) ) {
			cfg.enableCinemaAndAutomation = r.requireBool( "enable_cinema_and_automation" );
		}
		if ( obj.contains( "enable_frontier_render" ) ) {
			cfg.enableFrontierRender = r.requireBool( "enable_frontier_render" );
		}
		if ( obj.contains( "enable_production_and_platform" ) ) {
			cfg.enableProductionAndPlatform = r.requireBool( "enable_production_and_platform" );
		}
		if ( obj.contains( "auto_wire_shared_buses" ) ) {
			cfg.autoWireSharedBuses = r.requireBool( "auto_wire_shared_buses" );
		}
		cfg.defaultFixedDtHz = r.requireFloat( "default_fixed_dt_hz", 1.0f, 1000.0f );
		cfg.resetFrameArenaEachTick = r.requireBool( "reset_frame_arena_each_tick" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<OrraEngineConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<OrraEngineConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OrraEngineConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OrraEngineConfig>( "API/OrraEngine" );
	}
};

// ============================================================================
// Declarative Feature Overrides for Zero-Cost Opt-In Engine Composition
// Visuals defaults ON (opt-out for headless servers); all other studios are
// opt-in std::unique_ptr slots (nullptr = 0 B allocated, 0 tick cycles).
// ============================================================================
struct OrraEngineFeatures {
	std::optional<bool> enableVisuals{};
	std::optional<bool> enableAudio{};
	std::optional<bool> enablePhysics{};
	std::optional<bool> enableAi{};
	std::optional<bool> enableMotionAndBio{};
	std::optional<bool> enableWorldAndWeather{};
	std::optional<bool> enableCinemaAndAutomation{};
	std::optional<bool> enableFrontierRender{};
	std::optional<bool> enableProductionAndPlatform{};
	std::optional<bool> autoWireSharedBuses{};
	std::optional<MindFeatures> mindFeatures{};

	[[nodiscard]] static constexpr OrraEngineFeatures configDefaults() noexcept { return OrraEngineFeatures{}; }

	[[nodiscard]] static constexpr OrraEngineFeatures headlessServer() noexcept {
		OrraEngineFeatures f{};
		f.enableVisuals = false;
		f.enableAudio = false;
		f.enablePhysics = false;
		f.enableAi = false;
		f.enableMotionAndBio = false;
		f.enableWorldAndWeather = false;
		f.enableCinemaAndAutomation = false;
		f.enableFrontierRender = false;
		f.enableProductionAndPlatform = false;
		return f;
	}

	[[nodiscard]] static constexpr OrraEngineFeatures playableGame() noexcept {
		OrraEngineFeatures f{};
		f.enableVisuals = true;
		f.enableAudio = true;
		f.enablePhysics = true;
		f.enableAi = true;
		f.enableMotionAndBio = true;
		f.enableWorldAndWeather = false;
		f.enableCinemaAndAutomation = false;
		f.enableFrontierRender = false;
		f.enableProductionAndPlatform = false;
		f.autoWireSharedBuses = true;
		return f;
	}

	[[nodiscard]] static constexpr OrraEngineFeatures openWorldSandbox() noexcept {
		OrraEngineFeatures f{};
		f.enableVisuals = true;
		f.enableAudio = true;
		f.enablePhysics = true;
		f.enableAi = true;
		f.enableMotionAndBio = true;
		f.enableWorldAndWeather = true;
		f.enableCinemaAndAutomation = false;
		f.enableFrontierRender = true;
		f.enableProductionAndPlatform = false;
		f.autoWireSharedBuses = true;
		return f;
	}

	[[nodiscard]] static constexpr OrraEngineFeatures cinematicProduction() noexcept {
		OrraEngineFeatures f{};
		f.enableVisuals = true;
		f.enableAudio = true;
		f.enablePhysics = true;
		f.enableAi = false;
		f.enableMotionAndBio = true;
		f.enableWorldAndWeather = true;
		f.enableCinemaAndAutomation = true;
		f.enableFrontierRender = true;
		f.enableProductionAndPlatform = true;
		f.autoWireSharedBuses = true;
		return f;
	}

	[[nodiscard]] static constexpr OrraEngineFeatures fullStudio() noexcept {
		OrraEngineFeatures f{};
		f.enableVisuals = true;
		f.enableAudio = true;
		f.enablePhysics = true;
		f.enableAi = true;
		f.enableMotionAndBio = true;
		f.enableWorldAndWeather = true;
		f.enableCinemaAndAutomation = true;
		f.enableFrontierRender = true;
		f.enableProductionAndPlatform = true;
		f.autoWireSharedBuses = true;
		return f;
	}
};

// ============================================================================
// Unified 8-Phase Frame Input Context & Backwards-Compatible Frame Summary
// ============================================================================
struct OrraFrameContext {
	MindTickContext aiCtx{};
	WorldStepInput worldInput{};
	CinemaFrameInput cinemaInput{};
	ProductionStepInput productionInput{};
	engine::units::Pos3Meters listenerWorldPosM{ 0.0f, 0.0f, 1.7f };
	engine::units::Pos3Meters groomWorldPosM{ 0.0f, 0.0f, 1.6f };
	bool enableAutoMediumSync = true;
	bool stepMotionBiomechanics = true;
	bool shadeGroom = false;
	bool replanFrontierFrame = false;
	const engine::render::EngineFrameRendererConfig* frontierRenderConfigOverride = nullptr;
#ifdef __OBJC__
	id<MTLTexture> frameRenderOutputTex = nil;
	engine::render::EngineFrameInput frameRenderInput{};
#endif
};

struct OrraFrameSummary {
	engine::tick::AdvanceSummary coreAdvance{};
	AiStudioTickSummary aiSummary{};
	bool physicsStepped = false;
	bool aiStepped = false;
	bool worldStepped = false;
	bool motionAndBioStepped = false;
	bool cinemaEvaluated = false;
	bool cinemaEvalFailed = false;
	std::optional<StudioErrorCode> cinemaErrorCode{};
	bool productionStepped = false;
	bool frontierRenderPlanned = false;
	bool framePacerStepped = false;
	bool cameraTrackAutomationStepped = false;
	bool lightingTrackAutomationStepped = false;
	bool universalAutomationStepped = false;
	bool frameRendererSubmitted = false;
	bool frameRendererFailed = false;
	engine::render::FrameStep lastFramePacerStep{};
	engine::camera::tracks::AutomatedCameraRigState cameraTrackState{};
	engine::core::automation::DirectorStepSummary universalAutomationSummary{};
	WorldStepSummary worldSummary{};
	MotionAndGroomStepReport motionAndBioReport{};
	CinemaFrameOutput cinemaOutput{};
	ProductionStepSummary productionSummary{};
	float narrativeTension = 0.0f;
	bool listenerSubmerged = false;
	float musicalBeatPhase = 0.0f;
};

// ============================================================================
// OrraEngine: Unified Top-Level Aggregate Root Over All 10 Domain Studios
// ============================================================================
class OrraEngine {
	OrraEngineConfig engineCfg_{};
	CoreStudio core_{};

	// Shared cross-studio bus is declared BEFORE all consumer/producer studios so both
	// explicit teardown (`invalidateForRebuild`) and C++ reverse-order destruction always
	// detach & destroy every studio before `PhysicalFieldBus` or `CoreStudio::EventBus`.
	std::unique_ptr<engine::core::fields::PhysicalFieldBus> physicalFieldBus_{};

	// Visuals defaults ON (opt-out for headless servers); all other studios are strictly opt-in!
	std::unique_ptr<VisualsAndMaterialsStudio> visuals_{};
	std::unique_ptr<AudioStudio> audio_{};
	std::unique_ptr<PhysicsStudio> physics_{};
	std::unique_ptr<AiAndGameplayStudio> ai_{};
	std::unique_ptr<CharacterMotionAndBioStudio> motionAndBio_{};
	std::unique_ptr<WorldAndWeatherStudio> world_{};
	std::unique_ptr<CinemaAndAutomationStudio> cinema_{};
	std::unique_ptr<FrontierRenderStudio> frontierRender_{};
	std::unique_ptr<ProductionAndPlatformStudio> production_{};

	// Optional standalone orchestrators (zero cost until enabled)
	std::unique_ptr<engine::render::FramePacer> framePacer_{};
	std::unique_ptr<engine::camera::tracks::CameraTrackAutomationEngine> cameraTrackAutomation_{};
	std::unique_ptr<engine::render::lighting::tracks::LightingTrackAndAutomationEngine>
		lightingTrackAutomation_{};
	std::unique_ptr<engine::core::automation::UniversalAutomationDirector> universalAutomation_{};
	OpaqueGpuSlot metalGpu_{};

#ifdef __OBJC__
	struct MetalGpuState {
		std::unique_ptr<engine::render::EngineFrameRenderer> frameRenderer{};

		~MetalGpuState() noexcept {
			if ( frameRenderer != nullptr ) {
				frameRenderer->shutdown();
				frameRenderer.reset();
			}
		}
	};

	[[nodiscard]] MetalGpuState* metalGpuState() noexcept {
		return static_cast<MetalGpuState*>( metalGpu_.ptr );
	}
	[[nodiscard]] const MetalGpuState* metalGpuState() const noexcept {
		return static_cast<const MetalGpuState*>( metalGpu_.ptr );
	}
	[[nodiscard]] MetalGpuState& ensureMetalGpuState() {
		if ( metalGpu_.ptr == nullptr ) {
			metalGpu_.ptr = new MetalGpuState();
			metalGpu_.destroy = +[]( void* p ) noexcept { delete static_cast<MetalGpuState*>( p ); };
		}
		return *static_cast<MetalGpuState*>( metalGpu_.ptr );
	}
#endif

	// Cached offline Frontier RenderGraph frame plan (populated on boot/replan -> 0 steady-state allocs!)
	engine::render::EngineFramePlan cachedFrontierFramePlan_{};
	bool frontierPlanCached_ = false;
	std::optional<StudioError> lastCinemaError_{};
	uint32_t frameCounter_ = 0u;
	uint64_t lastAudioTotalBeats_ = 0ull;
	bool hasAudioBeatBaseline_ = false;
	bool autoWireSharedBuses_ = true;
	bool initialized_ = false;

	void prewarmFrontierFramePlan() noexcept {
		frontierPlanCached_ = false;
		cachedFrontierFramePlan_ = engine::render::EngineFramePlan{};
		if ( frontierRender_ == nullptr || !frontierRender_->isInitialized() ) {
			return;
		}
		if ( auto planRes = frontierRender_->planFrame(); planRes ) {
			cachedFrontierFramePlan_ = std::move( planRes ).value();
			frontierPlanCached_ = true;
		}
	}

	void invalidateForRebuild() noexcept {
		initialized_ = false;
		autoWireSharedBuses_ = true;
		frontierPlanCached_ = false;
		cachedFrontierFramePlan_ = engine::render::EngineFramePlan{};
		lastCinemaError_.reset();
		frameCounter_ = 0u;
		lastAudioTotalBeats_ = 0ull;
		hasAudioBeatBaseline_ = false;

		// 1. Explicitly unbind all cross-studio shared bus pointers BEFORE resetting any studio
		//    or destroying PhysicalFieldBus / CoreStudio::EventBus (zero dangling pointers!).
		if ( cinema_ != nullptr ) {
			cinema_->unbindBuses();
		}
		if ( motionAndBio_ != nullptr ) {
			motionAndBio_->unbindPhysicalFieldBus();
		}
		if ( physics_ != nullptr ) {
			physics_->unbindPhysicalFieldBus();
		}
		if ( world_ != nullptr ) {
			world_->bindPhysicalFieldBus( nullptr );
		}

		// 2. Destroy all 9 optional domain studios & standalone orchestrators first.
		production_.reset();
		frontierRender_.reset();
		cinema_.reset();
		motionAndBio_.reset();
		ai_.reset();
		physics_.reset();
		audio_.reset();
		world_.reset();
		visuals_.reset();

		framePacer_.reset();
		cameraTrackAutomation_.reset();
		lightingTrackAutomation_.reset();
		universalAutomation_.reset();
		metalGpu_.reset();

		// 3. Reset PhysicalFieldBus ONLY AFTER every producer & consumer has cleanly detached.
		physicalFieldBus_.reset();
	}

	[[nodiscard]] StudioResult<engine::fx::Unit> initializeStudios( const OrraEngineFeatures& overrides ) {
		invalidateForRebuild();

		auto cfgRes = engine::core::loadConfig<OrraEngineConfig>( core_.configs() );
		if ( !cfgRes ) {
			return studioConfigErr<engine::fx::Unit>( "OrraEngine", std::move( cfgRes ).error() );
		}
		engineCfg_ = cfgRes.value();

		const bool wantVisuals = overrides.enableVisuals.value_or( engineCfg_.enableVisuals );
		const bool wantAudio = overrides.enableAudio.value_or( engineCfg_.enableAudio );
		const bool wantPhysics = overrides.enablePhysics.value_or( engineCfg_.enablePhysics );
		const bool wantAi = overrides.enableAi.value_or( engineCfg_.enableAi );
		const bool wantMotion = overrides.enableMotionAndBio.value_or( engineCfg_.enableMotionAndBio );
		const bool wantWorld = overrides.enableWorldAndWeather.value_or( engineCfg_.enableWorldAndWeather );
		const bool wantCinema =
			overrides.enableCinemaAndAutomation.value_or( engineCfg_.enableCinemaAndAutomation );
		const bool wantFrontierRender =
			overrides.enableFrontierRender.value_or( engineCfg_.enableFrontierRender );
		const bool wantProduction =
			overrides.enableProductionAndPlatform.value_or( engineCfg_.enableProductionAndPlatform );
		const bool wantAutoWireBuses = overrides.autoWireSharedBuses.value_or( engineCfg_.autoWireSharedBuses );

		std::unique_ptr<VisualsAndMaterialsStudio> nextVisuals{};
		std::unique_ptr<AudioStudio> nextAudio{};
		std::unique_ptr<PhysicsStudio> nextPhysics{};
		std::unique_ptr<AiAndGameplayStudio> nextAi{};
		std::unique_ptr<CharacterMotionAndBioStudio> nextMotion{};
		std::unique_ptr<WorldAndWeatherStudio> nextWorld{};
		std::unique_ptr<CinemaAndAutomationStudio> nextCinema{};
		std::unique_ptr<FrontierRenderStudio> nextFrontierRender{};
		std::unique_ptr<ProductionAndPlatformStudio> nextProduction{};

		if ( wantVisuals ) {
			auto studio = std::make_unique<VisualsAndMaterialsStudio>();
			if ( auto res = studio->initialize( core_.configs() ); !res ) {
				return res;
			}
			nextVisuals = std::move( studio );
		}
		if ( wantAudio ) {
			auto studio = std::make_unique<AudioStudio>();
			if ( auto res = studio->initialize( core_.configs() ); !res ) {
				return res;
			}
			nextAudio = std::move( studio );
		}
		if ( wantPhysics ) {
			auto studio = std::make_unique<PhysicsStudio>();
			if ( auto res = studio->initialize( core_.configs() ); !res ) {
				return res;
			}
			nextPhysics = std::move( studio );
		}
		if ( wantAi ) {
			auto studio = std::make_unique<AiAndGameplayStudio>();
			if ( auto res = studio->initialize( core_.configs(), overrides.mindFeatures ); !res ) {
				return res;
			}
			nextAi = std::move( studio );
		}
		if ( wantMotion ) {
			auto studio = std::make_unique<CharacterMotionAndBioStudio>();
			if ( auto res = studio->initialize( core_.configs() ); !res ) {
				return res;
			}
			nextMotion = std::move( studio );
		}
		if ( wantWorld ) {
			auto studio = std::make_unique<WorldAndWeatherStudio>();
			if ( auto res = studio->initialize( core_.configs() ); !res ) {
				return res;
			}
			nextWorld = std::move( studio );
		}
		if ( wantCinema ) {
			auto studio = std::make_unique<CinemaAndAutomationStudio>();
			if ( auto res = studio->initialize( core_.configs() ); !res ) {
				return res;
			}
			nextCinema = std::move( studio );
		}
		if ( wantFrontierRender ) {
			auto studio = std::make_unique<FrontierRenderStudio>();
			if ( auto res = studio->initialize( core_.configs() ); !res ) {
				return res;
			}
			nextFrontierRender = std::move( studio );
		}
		if ( wantProduction ) {
			auto studio = std::make_unique<ProductionAndPlatformStudio>();
			if ( auto res = studio->initialize( core_.configs() ); !res ) {
				return res;
			}
			nextProduction = std::move( studio );
		}

		if ( nextAi != nullptr ) {
			engine::ai::senses::SensoryCortexSystem::registerEvents( core_.events() );
		}
		visuals_ = std::move( nextVisuals );
		audio_ = std::move( nextAudio );
		physics_ = std::move( nextPhysics );
		ai_ = std::move( nextAi );
		motionAndBio_ = std::move( nextMotion );
		world_ = std::move( nextWorld );
		cinema_ = std::move( nextCinema );
		frontierRender_ = std::move( nextFrontierRender );
		production_ = std::move( nextProduction );
		autoWireSharedBuses_ = wantAutoWireBuses;
		initialized_ = true;

		if ( auto busRes = syncSharedBusBindings(); !busRes ) {
			invalidateForRebuild();
			return busRes;
		}
		prewarmFrontierFramePlan();
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

public:
	class Builder {
		std::filesystem::path configRoot_{};
		engine::core::ConfigRegistry* externalRegistry_ = nullptr;
		std::vector<std::string> presets_{};
		OrraEngineFeatures features_{};

	public:
		Builder() = default;

		Builder& withConfigRoot( std::filesystem::path configRoot ) {
			configRoot_ = std::move( configRoot );
			externalRegistry_ = nullptr;
			return *this;
		}

		Builder& withConfigRegistry( engine::core::ConfigRegistry& registry ) noexcept {
			externalRegistry_ = &registry;
			return *this;
		}

		Builder& withPreset( std::string presetId ) {
			presets_.push_back( std::move( presetId ) );
			return *this;
		}

		Builder& headless() noexcept {
			features_ = OrraEngineFeatures::headlessServer();
			return *this;
		}

		Builder& playableGame() noexcept {
			features_ = OrraEngineFeatures::playableGame();
			return *this;
		}

		Builder& openWorldSandbox() noexcept {
			features_ = OrraEngineFeatures::openWorldSandbox();
			return *this;
		}

		Builder& cinematicProduction() noexcept {
			features_ = OrraEngineFeatures::cinematicProduction();
			return *this;
		}

		Builder& fullStudio() noexcept {
			features_ = OrraEngineFeatures::fullStudio();
			return *this;
		}

		Builder& withVisuals( bool enabled = true ) noexcept {
			features_.enableVisuals = enabled;
			return *this;
		}

		Builder& withAudio( bool enabled = true ) noexcept {
			features_.enableAudio = enabled;
			return *this;
		}

		Builder& withPhysics( bool enabled = true ) noexcept {
			features_.enablePhysics = enabled;
			return *this;
		}

		Builder& withAi( bool enabled = true ) noexcept {
			features_.enableAi = enabled;
			return *this;
		}

		Builder& withAiMind( MindFeatures mindFeatures ) noexcept {
			features_.enableAi = true;
			features_.mindFeatures = mindFeatures;
			return *this;
		}

		Builder& withMotionAndBio( bool enabled = true ) noexcept {
			features_.enableMotionAndBio = enabled;
			return *this;
		}

		Builder& withWorldAndWeather( bool enabled = true ) noexcept {
			features_.enableWorldAndWeather = enabled;
			return *this;
		}

		Builder& withCinemaAndAutomation( bool enabled = true ) noexcept {
			features_.enableCinemaAndAutomation = enabled;
			return *this;
		}

		Builder& withFrontierRender( bool enabled = true ) noexcept {
			features_.enableFrontierRender = enabled;
			return *this;
		}

		Builder& withProductionAndPlatform( bool enabled = true ) noexcept {
			features_.enableProductionAndPlatform = enabled;
			return *this;
		}

		Builder& withAutoWireSharedBuses( bool enabled = true ) noexcept {
			features_.autoWireSharedBuses = enabled;
			return *this;
		}

		[[nodiscard]] StudioResult<engine::fx::Unit> build( OrraEngine& outEngine ) const {
			outEngine.invalidateForRebuild();
			auto coreRes = externalRegistry_ != nullptr
							   ? outEngine.core_.initializeWithPresets( *externalRegistry_, presets_ )
							   : outEngine.core_.initializeWithPresets( configRoot_, presets_ );
			if ( !coreRes ) {
				return coreRes;
			}
			return outEngine.initializeStudios( features_ );
		}
	};

	OrraEngine() = default;
	~OrraEngine() noexcept { invalidateForRebuild(); }
	OrraEngine( const OrraEngine& ) = delete;
	OrraEngine& operator=( const OrraEngine& ) = delete;
	OrraEngine( OrraEngine&& ) = delete;
	OrraEngine& operator=( OrraEngine&& ) = delete;

	[[nodiscard]] static Builder builder() noexcept { return Builder{}; }

	[[nodiscard]] StudioResult<engine::fx::Unit>
	initialize( std::filesystem::path configRootOverride = {},
				const OrraEngineFeatures& overrides = OrraEngineFeatures::configDefaults() ) {
		invalidateForRebuild();
		if ( auto res = core_.initialize( std::move( configRootOverride ) ); !res ) {
			return res;
		}
		return initializeStudios( overrides );
	}

	[[nodiscard]] StudioResult<engine::fx::Unit>
	initialize( engine::core::ConfigRegistry& sharedRegistry,
				const OrraEngineFeatures& overrides = OrraEngineFeatures::configDefaults() ) {
		invalidateForRebuild();
		if ( auto res = core_.initialize( sharedRegistry ); !res ) {
			return res;
		}
		return initializeStudios( overrides );
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] const OrraEngineConfig& config() const noexcept { return engineCfg_; }
	[[nodiscard]] bool autoWireSharedBuses() const noexcept { return autoWireSharedBuses_; }
	[[nodiscard]] engine::units::Seconds defaultFixedDt() const noexcept {
		return engine::units::Hertz( engineCfg_.defaultFixedDtHz ).dt();
	}

	[[nodiscard]] uint32_t activeStudioCount() const noexcept {
		uint32_t count = initialized_ ? 1u : 0u; // CoreStudio
		count += static_cast<uint32_t>( visuals_ != nullptr );
		count += static_cast<uint32_t>( audio_ != nullptr );
		count += static_cast<uint32_t>( physics_ != nullptr );
		count += static_cast<uint32_t>( ai_ != nullptr );
		count += static_cast<uint32_t>( motionAndBio_ != nullptr );
		count += static_cast<uint32_t>( world_ != nullptr );
		count += static_cast<uint32_t>( cinema_ != nullptr );
		count += static_cast<uint32_t>( frontierRender_ != nullptr );
		count += static_cast<uint32_t>( production_ != nullptr );
		return count;
	}

	// ---- Automatic Cross-Studio Shared-Bus Wiring (Idempotent & Safe) ----
	[[nodiscard]] StudioResult<engine::fx::Unit> syncSharedBusBindings() {
		if ( !initialized_ || !autoWireSharedBuses_ ) {
			return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
		const bool anyBusConsumer =
			( world_ != nullptr || physics_ != nullptr || motionAndBio_ != nullptr || cinema_ != nullptr );
		if ( !anyBusConsumer ) {
			return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
		if ( physicalFieldBus_ == nullptr ) {
			auto busRes = enablePhysicalFieldBus();
			if ( !busRes ) {
				return studioErr<engine::fx::Unit>( std::move( busRes ).error() );
			}
		}
		auto* const bus = physicalFieldBus_.get();
		if ( world_ != nullptr && world_->physicalFieldBus() != bus ) {
			world_->bindPhysicalFieldBus( bus );
		}
		if ( physics_ != nullptr && physics_->physicalFieldBus() != bus ) {
			physics_->bindPhysicalFieldBus( bus );
		}
		if ( motionAndBio_ != nullptr && motionAndBio_->physicalFieldBus() != bus ) {
			motionAndBio_->bindPhysicalFieldBus( bus );
		}
		if ( cinema_ != nullptr ) {
			auto* const evBus = core_.isInitialized() ? &core_.events() : nullptr;
			if ( cinema_->physicalFieldBus() != bus || cinema_->eventBus() != evBus ) {
				cinema_->bindBuses( bus, evBus );
			}
		}
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	// ---- Runtime Lazy Opt-In Enable Helpers (All Share core_.configs()!) ----
	[[nodiscard]] StudioResult<VisualsAndMaterialsStudio*> enableVisuals() {
		if ( !initialized_ ) {
			return studioErr<VisualsAndMaterialsStudio*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		if ( visuals_ == nullptr ) {
			auto s = std::make_unique<VisualsAndMaterialsStudio>();
			if ( auto res = s->initialize( core_.configs() ); !res ) {
				return studioErr<VisualsAndMaterialsStudio*>( std::move( res ).error() );
			}
			visuals_ = std::move( s );
		}
		return studioOk<VisualsAndMaterialsStudio*>( visuals_.get() );
	}

	[[nodiscard]] StudioResult<AudioStudio*> enableAudio() {
		if ( !initialized_ ) {
			return studioErr<AudioStudio*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		if ( audio_ == nullptr ) {
			auto s = std::make_unique<AudioStudio>();
			if ( auto res = s->initialize( core_.configs() ); !res ) {
				return studioErr<AudioStudio*>( std::move( res ).error() );
			}
			audio_ = std::move( s );
		}
		return studioOk<AudioStudio*>( audio_.get() );
	}

	[[nodiscard]] StudioResult<PhysicsStudio*> enablePhysics() {
		if ( !initialized_ ) {
			return studioErr<PhysicsStudio*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		if ( physics_ == nullptr ) {
			auto s = std::make_unique<PhysicsStudio>();
			if ( auto res = s->initialize( core_.configs() ); !res ) {
				return studioErr<PhysicsStudio*>( std::move( res ).error() );
			}
			if ( autoWireSharedBuses_ && physicalFieldBus_ == nullptr ) {
				if ( auto busRes = enablePhysicalFieldBus(); !busRes ) {
					return studioErr<PhysicsStudio*>( std::move( busRes ).error() );
				}
			}
			physics_ = std::move( s );
			if ( auto syncRes = syncSharedBusBindings(); !syncRes ) {
				physics_->unbindPhysicalFieldBus();
				physics_.reset();
				return studioErr<PhysicsStudio*>( std::move( syncRes ).error() );
			}
		}
		return studioOk<PhysicsStudio*>( physics_.get() );
	}

	[[nodiscard]] StudioResult<AiAndGameplayStudio*>
	enableAi( std::optional<MindFeatures> mindOverride = std::nullopt ) {
		if ( !initialized_ ) {
			return studioErr<AiAndGameplayStudio*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		if ( ai_ == nullptr ) {
			auto s = std::make_unique<AiAndGameplayStudio>();
			if ( auto res = s->initialize( core_.configs(), std::move( mindOverride ) ); !res ) {
				return studioErr<AiAndGameplayStudio*>( std::move( res ).error() );
			}
			engine::ai::senses::SensoryCortexSystem::registerEvents( core_.events() );
			ai_ = std::move( s );
		}
		return studioOk<AiAndGameplayStudio*>( ai_.get() );
	}

	[[nodiscard]] StudioResult<CharacterMotionAndBioStudio*> enableMotionAndBio() {
		if ( !initialized_ ) {
			return studioErr<CharacterMotionAndBioStudio*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		if ( motionAndBio_ == nullptr ) {
			auto s = std::make_unique<CharacterMotionAndBioStudio>();
			if ( auto res = s->initialize( core_.configs() ); !res ) {
				return studioErr<CharacterMotionAndBioStudio*>( std::move( res ).error() );
			}
			if ( autoWireSharedBuses_ && physicalFieldBus_ == nullptr ) {
				if ( auto busRes = enablePhysicalFieldBus(); !busRes ) {
					return studioErr<CharacterMotionAndBioStudio*>( std::move( busRes ).error() );
				}
			}
			motionAndBio_ = std::move( s );
			if ( auto syncRes = syncSharedBusBindings(); !syncRes ) {
				motionAndBio_->unbindPhysicalFieldBus();
				motionAndBio_.reset();
				return studioErr<CharacterMotionAndBioStudio*>( std::move( syncRes ).error() );
			}
		}
		return studioOk<CharacterMotionAndBioStudio*>( motionAndBio_.get() );
	}

	[[nodiscard]] StudioResult<WorldAndWeatherStudio*> enableWorldAndWeather() {
		if ( !initialized_ ) {
			return studioErr<WorldAndWeatherStudio*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		if ( world_ == nullptr ) {
			auto s = std::make_unique<WorldAndWeatherStudio>();
			if ( auto res = s->initialize( core_.configs() ); !res ) {
				return studioErr<WorldAndWeatherStudio*>( std::move( res ).error() );
			}
			if ( autoWireSharedBuses_ && physicalFieldBus_ == nullptr ) {
				if ( auto busRes = enablePhysicalFieldBus(); !busRes ) {
					return studioErr<WorldAndWeatherStudio*>( std::move( busRes ).error() );
				}
			}
			world_ = std::move( s );
			if ( auto syncRes = syncSharedBusBindings(); !syncRes ) {
				world_->bindPhysicalFieldBus( nullptr );
				world_.reset();
				return studioErr<WorldAndWeatherStudio*>( std::move( syncRes ).error() );
			}
		}
		return studioOk<WorldAndWeatherStudio*>( world_.get() );
	}

	[[nodiscard]] StudioResult<CinemaAndAutomationStudio*> enableCinemaAndAutomation() {
		if ( !initialized_ ) {
			return studioErr<CinemaAndAutomationStudio*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		if ( cinema_ == nullptr ) {
			auto s = std::make_unique<CinemaAndAutomationStudio>();
			if ( auto res = s->initialize( core_.configs() ); !res ) {
				return studioErr<CinemaAndAutomationStudio*>( std::move( res ).error() );
			}
			if ( autoWireSharedBuses_ && physicalFieldBus_ == nullptr ) {
				if ( auto busRes = enablePhysicalFieldBus(); !busRes ) {
					return studioErr<CinemaAndAutomationStudio*>( std::move( busRes ).error() );
				}
			}
			cinema_ = std::move( s );
			if ( auto syncRes = syncSharedBusBindings(); !syncRes ) {
				cinema_->unbindBuses();
				cinema_.reset();
				return studioErr<CinemaAndAutomationStudio*>( std::move( syncRes ).error() );
			}
		}
		return studioOk<CinemaAndAutomationStudio*>( cinema_.get() );
	}

	[[nodiscard]] StudioResult<FrontierRenderStudio*> enableFrontierRender() {
		if ( !initialized_ ) {
			return studioErr<FrontierRenderStudio*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		if ( frontierRender_ == nullptr ) {
			auto s = std::make_unique<FrontierRenderStudio>();
			if ( auto res = s->initialize( core_.configs() ); !res ) {
				return studioErr<FrontierRenderStudio*>( std::move( res ).error() );
			}
			frontierRender_ = std::move( s );
			prewarmFrontierFramePlan();
		}
		return studioOk<FrontierRenderStudio*>( frontierRender_.get() );
	}

	[[nodiscard]] StudioResult<ProductionAndPlatformStudio*> enableProductionAndPlatform() {
		if ( !initialized_ ) {
			return studioErr<ProductionAndPlatformStudio*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		if ( production_ == nullptr ) {
			auto s = std::make_unique<ProductionAndPlatformStudio>();
			if ( auto res = s->initialize( core_.configs() ); !res ) {
				return studioErr<ProductionAndPlatformStudio*>( std::move( res ).error() );
			}
			production_ = std::move( s );
		}
		return studioOk<ProductionAndPlatformStudio*>( production_.get() );
	}

	// Optional zero-cost universal FramePacer (loaded from Render/FramePacer mirrored config).
	[[nodiscard]] StudioResult<engine::render::FramePacer*> enableFramePacer() {
		if ( !initialized_ ) {
			return studioErr<engine::render::FramePacer*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		if ( framePacer_ == nullptr ) {
			auto cfgRes = engine::core::loadConfig<engine::render::FramePacerConfig>( core_.configs() );
			if ( !cfgRes ) {
				return studioConfigErr<engine::render::FramePacer*>( "OrraEngine.FramePacer",
																	 std::move( cfgRes ).error() );
			}
			auto p = std::make_unique<engine::render::FramePacer>();
			if ( !p->configure( cfgRes.value() ) ) {
				return studioErr<engine::render::FramePacer*>( StudioError{
					StudioErrorCode::InvalidArgument, "OrraEngine.FramePacer", "Invalid FramePacerConfig" } );
			}
			framePacer_ = std::move( p );
		}
		return studioOk<engine::render::FramePacer*>( framePacer_.get() );
	}

	// Optional zero-cost PhysicalFieldBus (loaded from Core/PhysicalFieldBus mirrored config).
	[[nodiscard]] StudioResult<engine::core::fields::PhysicalFieldBus*> enablePhysicalFieldBus() {
		if ( !initialized_ ) {
			return studioErr<engine::core::fields::PhysicalFieldBus*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		if ( physicalFieldBus_ == nullptr ) {
			auto cfgRes =
				engine::core::loadConfig<engine::core::fields::PhysicalFieldBusConfig>( core_.configs() );
			if ( !cfgRes ) {
				return studioConfigErr<engine::core::fields::PhysicalFieldBus*>( "OrraEngine.PhysicalFieldBus",
																				 std::move( cfgRes ).error() );
			}
			auto bus = std::make_unique<engine::core::fields::PhysicalFieldBus>();
			bus->initialize( cfgRes.value() );
			physicalFieldBus_ = std::move( bus );
			if ( autoWireSharedBuses_ ) {
				(void)syncSharedBusBindings();
			}
		}
		return studioOk<engine::core::fields::PhysicalFieldBus*>( physicalFieldBus_.get() );
	}

	// Optional zero-cost 4-Pillar CameraTrackAutomationEngine.
	[[nodiscard]] StudioResult<engine::camera::tracks::CameraTrackAutomationEngine*>
	enableCameraTrackAutomation() {
		if ( !initialized_ ) {
			return studioErr<engine::camera::tracks::CameraTrackAutomationEngine*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		if ( cameraTrackAutomation_ == nullptr ) {
			auto cfgRes = engine::core::loadConfig<engine::camera::tracks::CameraTrackAutomationConfig>(
				core_.configs() );
			if ( !cfgRes ) {
				return studioConfigErr<engine::camera::tracks::CameraTrackAutomationEngine*>(
					"OrraEngine.CameraTrackAutomation", std::move( cfgRes ).error() );
			}
			auto eng = std::make_unique<engine::camera::tracks::CameraTrackAutomationEngine>();
			eng->configure( cfgRes.value() );
			eng->setEnabled( true );
			cameraTrackAutomation_ = std::move( eng );
		}
		return studioOk<engine::camera::tracks::CameraTrackAutomationEngine*>( cameraTrackAutomation_.get() );
	}

	// Optional zero-cost 4-Pillar LightingTrackAndAutomationEngine.
	[[nodiscard]] StudioResult<engine::render::lighting::tracks::LightingTrackAndAutomationEngine*>
	enableLightingTrackAutomation() {
		if ( !initialized_ ) {
			return studioErr<engine::render::lighting::tracks::LightingTrackAndAutomationEngine*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		if ( lightingTrackAutomation_ == nullptr ) {
			auto cfgRes =
				engine::core::loadConfig<engine::render::lighting::tracks::LightingTrackAndAutomationConfig>(
					core_.configs() );
			if ( !cfgRes ) {
				return studioConfigErr<engine::render::lighting::tracks::LightingTrackAndAutomationEngine*>(
					"OrraEngine.LightingTrackAutomation", std::move( cfgRes ).error() );
			}
			auto eng = std::make_unique<engine::render::lighting::tracks::LightingTrackAndAutomationEngine>();
			eng->configure( cfgRes.value() );
			lightingTrackAutomation_ = std::move( eng );
		}
		return studioOk<engine::render::lighting::tracks::LightingTrackAndAutomationEngine*>(
			lightingTrackAutomation_.get() );
	}

	// Optional zero-cost 12-Domain UniversalAutomationDirector.
	[[nodiscard]] StudioResult<engine::core::automation::UniversalAutomationDirector*>
	enableUniversalAutomation() {
		if ( !initialized_ ) {
			return studioErr<engine::core::automation::UniversalAutomationDirector*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		if ( universalAutomation_ == nullptr ) {
			auto cfgRes = engine::core::loadConfig<engine::core::automation::UniversalAutomationDirectorConfig>(
				core_.configs() );
			if ( !cfgRes ) {
				return studioConfigErr<engine::core::automation::UniversalAutomationDirector*>(
					"OrraEngine.UniversalAutomation", std::move( cfgRes ).error() );
			}
			auto dir = std::make_unique<engine::core::automation::UniversalAutomationDirector>();
			dir->initialize( cfgRes.value() );
			universalAutomation_ = std::move( dir );
		}
		return studioOk<engine::core::automation::UniversalAutomationDirector*>( universalAutomation_.get() );
	}

#ifdef __OBJC__
	// Optional zero-cost master RenderGraph-driven EngineFrameRenderer (with FrameSyncRing + FramePacer).
	[[nodiscard]] StudioResult<engine::render::EngineFrameRenderer*>
	enableFrameRenderer( id<MTLDevice> device, id<MTLCommandQueue> externalGraphicsQueue = nil,
						 engine::streaming::ShaderPipelineStreamer* externalShaderStreamer = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::render::EngineFrameRenderer*>(
				StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" } );
		}
		auto& g = ensureMetalGpuState();
		if ( g.frameRenderer == nullptr ) {
			auto bundleRes =
				engine::core::loadConfigBundle<engine::render::EngineFrameRendererConfig,
											   engine::render::FrameSyncRingConfig,
											   engine::render::FramePacerConfig>( core_.configs() );
			if ( !bundleRes ) {
				return studioConfigErr<engine::render::EngineFrameRenderer*>( "OrraEngine.FrameRenderer",
																			  std::move( bundleRes ).error() );
			}
			const auto& [renderCfg, syncCfg, pacerCfg] = bundleRes.value();
			auto renderer = std::make_unique<engine::render::EngineFrameRenderer>();
			auto res = renderer->init( device, renderCfg, syncCfg, pacerCfg, externalGraphicsQueue,
									   externalShaderStreamer );
			if ( !res ) {
				return studioErr<engine::render::EngineFrameRenderer*>(
					StudioError{ StudioErrorCode::VisualsFailure, "OrraEngine.FrameRenderer",
								 std::string( engine::render::engineFrameRendererErrorName( res.error() ) ) } );
			}
			g.frameRenderer = std::move( renderer );
		}
		return studioOk<engine::render::EngineFrameRenderer*>( g.frameRenderer.get() );
	}
#endif

	// ---- Deterministic 8-Phase Zero-Steady-State-Alloc Frame Orchestration ----
	[[nodiscard]] OrraFrameSummary stepFrame( engine::units::Seconds dt, const OrraFrameContext& ctx ) {
		OrraFrameSummary out{};
		if ( !initialized_ ) {
			return out;
		}

		// Phase 1: Arena reset + optional RAII Perfetto master frame zone + CoreStudio advance.
		if ( engineCfg_.resetFrameArenaEachTick ) {
			core_.resetFrameArena();
		}
		[[maybe_unused]] StudioPerfettoZone masterFrameZone =
			( production_ != nullptr && production_->isInitialized() && production_->hasDiagnostics() )
				? production_->scopedPerfettoZone( "OrraEngine.StepFrame", "engine" )
				: StudioPerfettoZone{};
		out.coreAdvance = core_.stepFrame( dt );
		const uint32_t frameIdx = frameCounter_++;

		if ( framePacer_ != nullptr ) {
			out.lastFramePacerStep = framePacer_->advanceAt( core_.scheduler().nowNs() );
			out.framePacerStepped = true;
		}

		// Phase 2: WorldAndWeatherStudio (Weather -> Precip -> Lightning -> Hydrology -> Foliage ->
		//          DesirePaths -> Planetary -> PhysicalFieldBus).
		if ( world_ != nullptr && world_->isInitialized() ) {
			out.worldSummary = world_->step( dt, ctx.worldInput );
			out.worldStepped = out.worldSummary.stepped;
		}

		// Phase 3: PhysicsStudio (reads PhysicalFieldBus -> rigid/fluids/decay/ballistics/explosions ->
		//          publishes back to PhysicalFieldBus).
		if ( physics_ != nullptr && physics_->isInitialized() ) {
			physics_->step( dt );
			out.physicsStepped = true;
		}

		// Phase 4: AiAndGameplayStudio (senses/cortex/HTN/triggers/crowds -> sample narrative tension).
		if ( ai_ != nullptr && ai_->isInitialized() ) {
			MindTickContext aiCtx = ctx.aiCtx;
			if ( aiCtx.eventBus == nullptr ) {
				aiCtx.eventBus = &core_.events();
			}
			if ( aiCtx.simTimeNs == 0u ) {
				aiCtx.simTimeNs = core_.scheduler().nowNs();
			}
			if ( world_ != nullptr && world_->isInitialized() && world_->hasWeatherCore() &&
				 world_->weatherCore()->isActive() && aiCtx.sensoryEnv.rainIntensity01 == 0.0f &&
				 simd_length_squared( aiCtx.sensoryEnv.windVelocityMps ) == 0.0f ) {
				const auto ws = world_->weatherCore()->sampleWeather3D( ctx.worldInput.focusPosM.raw() );
				aiCtx.sensoryEnv.rainIntensity01 = std::clamp( ws.rainRateMmHr / 25.0f, 0.0f, 1.0f );
				aiCtx.sensoryEnv.windVelocityMps = simd_float3{ ws.windXMps, ws.windYMps, ws.windZMps };
				aiCtx.sensoryEnv.ambientTempC = ws.temperatureK - 273.15f;
				aiCtx.sensoryEnv.humidity01 = engine::world::weather::weatherSampleRelativeHumidity01( ws );
			}
			out.aiSummary = ai_->tick( core_.registry(), dt, aiCtx );
			out.narrativeTension = ai_->sampleNarrativeTension();
			out.aiStepped = true;
		}

		// Phase 5: CharacterMotionAndBioStudio (biomechanics + live PhysicalFieldBus wind/wetness -> Groom).
		if ( motionAndBio_ != nullptr && motionAndBio_->isInitialized() ) {
			out.motionAndBioReport = motionAndBio_->stepMotionAndGroom(
				dt, ctx.groomWorldPosM, ctx.stepMotionBiomechanics, ctx.shadeGroom );
			out.motionAndBioStepped = true;
		}

		// Phase 6: AudioStudio cross-system sync (World hydrology submersion -> Air/Water medium switch;
		//          read live MusicalClock & LipSync envelope for Cinema).
		engine::audio::frontier::MusicalClockState musicClock{};
		LipSyncEnvelopeSample lipSyncEnv{};
		bool hasMusicClock = false;
		bool audioBeatPulse = false;

		if ( world_ != nullptr && world_->isInitialized() && world_->hasHydrology() &&
			 world_->hydrology()->isEnabled() ) {
			const simd_float3 lp = ctx.listenerWorldPosM.raw();
			if ( std::isfinite( lp.x ) && std::isfinite( lp.y ) && std::isfinite( lp.z ) ) {
				const auto wf = world_->hydrology()->sampleFlowAtWorldXY( lp.x, lp.y );
				const bool submerged = ( wf.waterDepthM > 1.0e-4f ) && ( lp.z <= wf.waterSurfaceZ ) &&
									   ( lp.z >= ( wf.waterSurfaceZ - wf.waterDepthM ) );
				out.listenerSubmerged = submerged;
				if ( ctx.enableAutoMediumSync && audio_ != nullptr && audio_->isInitialized() &&
					 audio_->hasGenerativeMusicAndLipSync() ) {
					if ( submerged ) {
						const uint32_t bodyKind =
							engine::world::openworld::unpackWaterCellKind( wf.bodyKindAndFlags );
						const uint32_t cellFlags =
							engine::world::openworld::unpackWaterCellFlags( wf.bodyKindAndFlags );
						const bool isSeawater =
							( bodyKind == engine::world::openworld::kWaterOceanCoast ) ||
							( ( cellFlags & engine::world::openworld::kCellFlagOceanTidal ) != 0u );
						const float depthBelowSurfaceM = std::max( 0.0f, wf.waterSurfaceZ - lp.z );
						const float submersionDepth01 = std::clamp( depthBelowSurfaceM / 2.0f, 0.05f, 1.0f );
						(void)audio_->setListenerMedium(
							isSeawater ? engine::audio::frontier::AcousticMediumKind::Seawater
									   : engine::audio::frontier::AcousticMediumKind::Water,
							submersionDepth01 );
					} else {
						const auto currentKind = audio_->listenerMediumKind();
						if ( currentKind == engine::audio::frontier::AcousticMediumKind::Water ||
							 currentKind == engine::audio::frontier::AcousticMediumKind::Seawater ) {
							(void)audio_->setListenerMedium( engine::audio::frontier::AcousticMediumKind::Air,
															 0.0f );
						}
					}
				}
			}
		}

		if ( audio_ != nullptr && audio_->isInitialized() ) {
			musicClock = audio_->sampleMusicalClock();
			hasMusicClock = true;
			out.musicalBeatPhase = static_cast<float>( musicClock.beatPhase01 );
			if ( audio_->hasGenerativeMusicAndLipSync() ) {
				if ( hasAudioBeatBaseline_ && musicClock.totalBeats > lastAudioTotalBeats_ ) {
					audioBeatPulse = true;
				}
				lastAudioTotalBeats_ = musicClock.totalBeats;
				hasAudioBeatBaseline_ = true;
				lipSyncEnv = audio_->sampleLipSyncEnvelope();
			}
		}

		// Phase 7: CinemaAndAutomationStudio (AI narrative tension + Audio beat/lip-sync +
		//          PhysicalFieldBus telemetry -> WCAG/BT.1702 governed output).
		if ( cinema_ != nullptr && cinema_->initialized() ) {
			CinemaFrameInput mergedCinema = ctx.cinemaInput;
			mergedCinema.targetTension01 = std::max( mergedCinema.targetTension01, out.narrativeTension );
			if ( hasMusicClock && audio_ != nullptr && audio_->hasGenerativeMusicAndLipSync() ) {
				if ( std::isfinite( musicClock.bpm ) && musicClock.bpm > 0.0f ) {
					mergedCinema.musicalBpm = musicClock.bpm;
				}
				if ( musicClock.sampleRateHz >= 8000u ) {
					mergedCinema.audioSampleRateHz = static_cast<float>( musicClock.sampleRateHz );
				}
				mergedCinema.beatPulseThisFrame = mergedCinema.beatPulseThisFrame || audioBeatPulse;
				if ( lipSyncEnv.active && std::isfinite( lipSyncEnv.rmsEnergy ) ) {
					mergedCinema.speechRms01 =
						std::max( mergedCinema.speechRms01, std::clamp( lipSyncEnv.rmsEnergy, 0.0f, 1.0f ) );
				}
			}
			if ( auto cinemaRes = cinema_->evaluateFrame( dt, mergedCinema ); cinemaRes ) {
				out.cinemaOutput = cinemaRes.value();
				out.cinemaEvaluated = true;
				if ( lastCinemaError_.has_value() ) {
					lastCinemaError_.reset();
				}
			} else {
				out.cinemaEvalFailed = true;
				out.cinemaErrorCode = cinemaRes.error().code;
				lastCinemaError_ = std::move( cinemaRes ).error();
			}
		}

		// Tick any enabled standalone top-level orchestrators (strictly 0 steady-state allocs!).
		const bool needTopLevelAutomation =
			( cameraTrackAutomation_ != nullptr && cameraTrackAutomation_->isEnabled() ) ||
			( lightingTrackAutomation_ != nullptr ) ||
			( universalAutomation_ != nullptr && universalAutomation_->isEnabled() );
		if ( needTopLevelAutomation ) {
			const float dtSec = std::max( 0.0f, dt.raw() );
			const float effectiveTension01 =
				std::clamp( std::max( ctx.cinemaInput.targetTension01, out.narrativeTension ), 0.0f, 1.0f );
			float effectiveSpeechRms = std::clamp( ctx.cinemaInput.speechRms01, 0.0f, 1.0f );
			if ( lipSyncEnv.active && std::isfinite( lipSyncEnv.rmsEnergy ) ) {
				effectiveSpeechRms = std::max( effectiveSpeechRms, std::clamp( lipSyncEnv.rmsEnergy, 0.0f, 1.0f ) );
			}
			float blastPa = std::max( ctx.cinemaInput.blastOverpressurePa, 0.0f );
			float rainRateMmHr = std::max( ctx.cinemaInput.rainRateMmHr, 0.0f );
			float heatFluxWm2 = 0.0f;
			if ( out.cinemaEvaluated ) {
				blastPa = std::max( blastPa, out.cinemaOutput.sampledBlastOverpressurePa );
				rainRateMmHr = std::max( rainRateMmHr, out.cinemaOutput.sampledRainRateMmHr );
			} else if ( physicalFieldBus_ != nullptr && physicalFieldBus_->isInitialized() ) {
				const simd_float3 camPosRaw = ctx.cinemaInput.cameraPosM.raw();
				const auto vpSample = physicalFieldBus_->velocityPressure().sampleVelocityPressure( camPosRaw );
				blastPa = std::max( blastPa, std::max( vpSample.overpressurePa, 0.0f ) );
				const auto therm = physicalFieldBus_->thermalPhase().sampleThermal( camPosRaw );
				rainRateMmHr = std::max( rainRateMmHr, std::max( therm.rainRateMmHr, 0.0f ) );
				heatFluxWm2 = std::max( therm.heatFluxWm2, 0.0f );
			}

			if ( cameraTrackAutomation_ != nullptr && cameraTrackAutomation_->isEnabled() ) {
				engine::camera::tracks::AutomationFrameInput ctIn{};
				ctIn.dtSec = dtSec;
				ctIn.frameIndex = frameIdx;
				ctIn.cameraPosCm = ctx.cinemaInput.cameraPosM.toCm().raw();
				ctIn.subjectPosCm = ctx.cinemaInput.subjectPosM.toCm().raw();
				ctIn.hasSubject = true;
				ctIn.frameRateFps = engineCfg_.defaultFixedDtHz;
				ctIn.effects.blastOverpressurePa = blastPa;
				ctIn.effects.wetnessAndFog01 = std::clamp( rainRateMmHr / 25.0f, 0.0f, 1.0f );
				ctIn.effects.audioSplDb = ctx.cinemaInput.audioPeakSplDb;
				ctIn.effects.sceneLuminanceNits = ctx.cinemaInput.sceneLuminanceNits;
				out.cameraTrackState = cameraTrackAutomation_->step( ctIn, &core_.events() );
				out.cameraTrackAutomationStepped = true;
			}

			if ( lightingTrackAutomation_ != nullptr ) {
				engine::render::lighting::tracks::LightingSceneFrameInput lIn{};
				const simd_float3 camPosRaw = ctx.cinemaInput.cameraPosM.raw();
				const simd_float3 subPosRaw = ctx.cinemaInput.subjectPosM.raw();
				const simd_float3 toSub = subPosRaw - camPosRaw;
				const simd_float3 camFwd = ( simd_length( toSub ) > 1.0e-4f )
											   ? simd_normalize( toSub )
											   : simd_make_float3( 0.0f, 1.0f, 0.0f );
				lIn.subjectPosCm = ctx.cinemaInput.subjectPosM.toCm().raw();
				lIn.subjectForwardDir = ctx.cinemaInput.subjectForward;
				lIn.cameraPosCm = ctx.cinemaInput.cameraPosM.toCm().raw();
				lIn.cameraForwardDir = camFwd;
				lIn.dtSec = dtSec;
				lIn.frameIndex = frameIdx;
				lIn.effects.blastOverpressurePa = blastPa;
				lIn.effects.blastImpulseDir = ctx.cinemaInput.blastImpulseDir;
				lIn.effects.wetnessAndFog01 = std::clamp( rainRateMmHr / 25.0f, 0.0f, 1.0f );
				lIn.effects.thermalFireFluxWpm2 = heatFluxWm2;
				lIn.effects.audioSplDb = ctx.cinemaInput.audioPeakSplDb;
				lIn.effects.stealthTension01 = effectiveTension01;
				lIn.eventBus = &core_.events();
				lightingTrackAutomation_->evaluateFrame( lIn );
				out.lightingTrackAutomationStepped = true;
			}

			if ( universalAutomation_ != nullptr && universalAutomation_->isEnabled() ) {
				using namespace engine::core::automation;
				if ( hasMusicClock && std::isfinite( musicClock.bpm ) && musicClock.bpm > 0.0f &&
					 musicClock.sampleRateHz >= 8000u ) {
					universalAutomation_->configureMusicalClock( std::clamp( musicClock.bpm, 20.0f, 360.0f ),
																 musicClock.sampleRateHz );
				}
				DirectorFrameInput dIn{};
				dIn.dtSec = dtSec;
				dIn.frameIndex = frameIdx;
				const simd_float3 camCm = ctx.cinemaInput.cameraPosM.toCm().raw();
				const simd_float3 subCm = ctx.cinemaInput.subjectPosM.toCm().raw();
				dIn.cameraPosCm = engine::core::automation::Vec3f{ camCm.x, camCm.y, camCm.z };
				dIn.subjectPosCm = engine::core::automation::Vec3f{ subCm.x, subCm.y, subCm.z };
				dIn.effects.blastOverpressurePa = blastPa;
				dIn.effects.blastImpulseDir = engine::core::automation::Vec3f{
					ctx.cinemaInput.blastImpulseDir.x, ctx.cinemaInput.blastImpulseDir.y,
					ctx.cinemaInput.blastImpulseDir.z };
				dIn.effects.wetnessAndFog01 = std::clamp( rainRateMmHr / 25.0f, 0.0f, 1.0f );
				dIn.effects.thermalFireFluxWm2 = heatFluxWm2;
				dIn.effects.audioSplDb = ctx.cinemaInput.audioPeakSplDb;
				dIn.effects.speechRms01 = effectiveSpeechRms;
				dIn.effects.npcEmotionalArousal01 = effectiveTension01;
				dIn.effects.sceneLuminanceNits = ctx.cinemaInput.sceneLuminanceNits;
				dIn.effects.subjectLuminanceNits = ctx.cinemaInput.subjectLuminanceNits;
				dIn.effects.backgroundLuminanceNits = ctx.cinemaInput.backgroundLuminanceNits;
				const uint32_t attN = std::min<uint32_t>(
					static_cast<uint32_t>( ctx.cinemaInput.actors.size() ), kMaxAttentionCandidates );
				dIn.effects.attentionCandidateCount = attN;
				for ( uint32_t i = 0u; i < attN; ++i ) {
					const auto& a = ctx.cinemaInput.actors[i];
					dIn.effects.attentionCandidates[i] = ActorAttentionSample{
						a.actorId,
						engine::core::automation::Vec3f{ a.eyePos.x * 100.0f, a.eyePos.y * 100.0f,
														 a.eyePos.z * 100.0f },
						a.speakingWeight01,
						a.threatWeight01,
						1.0f,
					};
				}
				out.universalAutomationSummary = universalAutomation_->step( dIn );
				out.universalAutomationStepped = ( out.universalAutomationSummary.enabled != 0u );
			}
		}

		// Phase 8: ProductionAndPlatformStudio + FrontierRenderStudio planning + optional FrameRenderer submit.
		if ( production_ != nullptr && production_->isInitialized() ) {
			out.productionSummary = production_->step( dt, ctx.productionInput );
			out.productionStepped = ( out.productionSummary.stepIndex > 0ull );
		}
		if ( frontierRender_ != nullptr && frontierRender_->isInitialized() ) {
			if ( !frontierPlanCached_ || ctx.replanFrontierFrame ||
				 ctx.frontierRenderConfigOverride != nullptr ) {
				if ( auto planRes = frontierRender_->planFrame( ctx.frontierRenderConfigOverride ); planRes ) {
					cachedFrontierFramePlan_ = std::move( planRes ).value();
					frontierPlanCached_ = true;
				} else {
					frontierPlanCached_ = false;
				}
			}
			out.frontierRenderPlanned = frontierPlanCached_;
		}
#ifdef __OBJC__
		if ( auto* g = metalGpuState();
			 g != nullptr && g->frameRenderer != nullptr && g->frameRenderer->isInitialized() &&
			 ctx.frameRenderOutputTex != nil ) {
			engine::render::EngineFrameInput renderIn = ctx.frameRenderInput;
			if ( !renderIn.useExplicitTimestamp ) {
				renderIn.useExplicitTimestamp = true;
				renderIn.explicitTimestampNs = core_.scheduler().nowNs();
			}
			if ( auto renderRes = g->frameRenderer->renderFrame( ctx.frameRenderOutputTex, renderIn ); renderRes ) {
				out.frameRendererSubmitted = true;
			} else {
				out.frameRendererFailed = true;
			}
		}
#endif

		return out;
	}

	[[nodiscard]] const std::optional<StudioError>& lastCinemaError() const noexcept { return lastCinemaError_; }

	// Backwards-compatible 2-argument overload delegating directly to the unified 8-phase pipeline.
	[[nodiscard]] OrraFrameSummary stepFrame( engine::units::Seconds dt, const MindTickContext& aiCtx = {} ) {
		OrraFrameContext ctx{};
		ctx.aiCtx = aiCtx;
		return stepFrame( dt, ctx );
	}

	void invalidateFrontierFramePlan() noexcept { frontierPlanCached_ = false; }

	[[nodiscard]] const engine::render::EngineFramePlan* lastFrontierFramePlan() const noexcept {
		return frontierPlanCached_ ? &cachedFrontierFramePlan_ : nullptr;
	}

	// ---- Consistent Studio & Bus Presence Helpers (`has*()`) ----
	[[nodiscard]] bool hasVisuals() const noexcept { return visuals_ != nullptr; }
	[[nodiscard]] bool hasAudio() const noexcept { return audio_ != nullptr; }
	[[nodiscard]] bool hasPhysics() const noexcept { return physics_ != nullptr; }
	[[nodiscard]] bool hasAi() const noexcept { return ai_ != nullptr; }
	[[nodiscard]] bool hasMotionAndBio() const noexcept { return motionAndBio_ != nullptr; }
	[[nodiscard]] bool hasWorldAndWeather() const noexcept { return world_ != nullptr; }
	[[nodiscard]] bool hasCinemaAndAutomation() const noexcept { return cinema_ != nullptr; }
	[[nodiscard]] bool hasFrontierRender() const noexcept { return frontierRender_ != nullptr; }
	[[nodiscard]] bool hasProductionAndPlatform() const noexcept { return production_ != nullptr; }
	[[nodiscard]] bool hasPhysicalFieldBus() const noexcept { return physicalFieldBus_ != nullptr; }
	[[nodiscard]] bool hasFramePacer() const noexcept { return framePacer_ != nullptr; }
	[[nodiscard]] bool hasCameraTrackAutomation() const noexcept { return cameraTrackAutomation_ != nullptr; }
	[[nodiscard]] bool hasLightingTrackAutomation() const noexcept {
		return lightingTrackAutomation_ != nullptr;
	}
	[[nodiscard]] bool hasUniversalAutomation() const noexcept { return universalAutomation_ != nullptr; }
#ifdef __OBJC__
	[[nodiscard]] bool hasFrameRenderer() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr && g->frameRenderer != nullptr;
	}
#endif

	// ---- Direct Studio Escape Hatches ----
	[[nodiscard]] CoreStudio& core() noexcept { return core_; }
	[[nodiscard]] const CoreStudio& core() const noexcept { return core_; }

	[[nodiscard]] VisualsAndMaterialsStudio* visuals() noexcept { return visuals_.get(); }
	[[nodiscard]] const VisualsAndMaterialsStudio* visuals() const noexcept { return visuals_.get(); }

	[[nodiscard]] AudioStudio* audio() noexcept { return audio_.get(); }
	[[nodiscard]] const AudioStudio* audio() const noexcept { return audio_.get(); }

	[[nodiscard]] PhysicsStudio* physics() noexcept { return physics_.get(); }
	[[nodiscard]] const PhysicsStudio* physics() const noexcept { return physics_.get(); }

	[[nodiscard]] AiAndGameplayStudio* ai() noexcept { return ai_.get(); }
	[[nodiscard]] const AiAndGameplayStudio* ai() const noexcept { return ai_.get(); }

	[[nodiscard]] CharacterMotionAndBioStudio* motionAndBio() noexcept { return motionAndBio_.get(); }
	[[nodiscard]] const CharacterMotionAndBioStudio* motionAndBio() const noexcept {
		return motionAndBio_.get();
	}

	[[nodiscard]] WorldAndWeatherStudio* world() noexcept { return world_.get(); }
	[[nodiscard]] const WorldAndWeatherStudio* world() const noexcept { return world_.get(); }

	[[nodiscard]] CinemaAndAutomationStudio* cinema() noexcept { return cinema_.get(); }
	[[nodiscard]] const CinemaAndAutomationStudio* cinema() const noexcept { return cinema_.get(); }

	[[nodiscard]] FrontierRenderStudio* frontierRender() noexcept { return frontierRender_.get(); }
	[[nodiscard]] const FrontierRenderStudio* frontierRender() const noexcept { return frontierRender_.get(); }

	[[nodiscard]] ProductionAndPlatformStudio* production() noexcept { return production_.get(); }
	[[nodiscard]] const ProductionAndPlatformStudio* production() const noexcept { return production_.get(); }

	[[nodiscard]] engine::render::FramePacer* framePacer() noexcept { return framePacer_.get(); }
	[[nodiscard]] const engine::render::FramePacer* framePacer() const noexcept { return framePacer_.get(); }

	[[nodiscard]] engine::core::fields::PhysicalFieldBus* physicalFieldBus() noexcept {
		return physicalFieldBus_.get();
	}
	[[nodiscard]] const engine::core::fields::PhysicalFieldBus* physicalFieldBus() const noexcept {
		return physicalFieldBus_.get();
	}

	[[nodiscard]] engine::camera::tracks::CameraTrackAutomationEngine* cameraTrackAutomation() noexcept {
		return cameraTrackAutomation_.get();
	}
	[[nodiscard]] const engine::camera::tracks::CameraTrackAutomationEngine*
	cameraTrackAutomation() const noexcept {
		return cameraTrackAutomation_.get();
	}

	[[nodiscard]] engine::render::lighting::tracks::LightingTrackAndAutomationEngine*
	lightingTrackAutomation() noexcept {
		return lightingTrackAutomation_.get();
	}
	[[nodiscard]] const engine::render::lighting::tracks::LightingTrackAndAutomationEngine*
	lightingTrackAutomation() const noexcept {
		return lightingTrackAutomation_.get();
	}

	[[nodiscard]] engine::core::automation::UniversalAutomationDirector* universalAutomation() noexcept {
		return universalAutomation_.get();
	}
	[[nodiscard]] const engine::core::automation::UniversalAutomationDirector*
	universalAutomation() const noexcept {
		return universalAutomation_.get();
	}

#ifdef __OBJC__
	[[nodiscard]] engine::render::EngineFrameRenderer* frameRenderer() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->frameRenderer.get() : nullptr;
	}
	[[nodiscard]] const engine::render::EngineFrameRenderer* frameRenderer() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->frameRenderer.get() : nullptr;
	}
#endif
};

} // namespace engine::api
