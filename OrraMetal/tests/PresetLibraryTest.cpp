#include "Engine/AI/CrowdSteering.hpp"
#include "Engine/AI/Frontier/GpuMassiveCrowdSim.hpp"
#include "Engine/AI/PacingAndResponse.hpp"
#include "Engine/AI/Perception.hpp"
#include "Engine/AI/Senses/HearingSense.hpp"
#include "Engine/AI/Senses/SensoryCortex.hpp"
#include "Engine/AI/Senses/SightSense.hpp"
#include "Engine/AI/SocialMemory.hpp"
#include "Engine/AI/SquadDirector.hpp"
#include "Engine/AI/TacticalLookahead.hpp"
#include "Engine/Animation/Frontier/CrowdAnimBatcher.hpp"
#include "Engine/Audio/AcousticPropagation.hpp"
#include "Engine/Audio/DynamicMixAndMusic.hpp"
#include "Engine/Audio/SpatialAudioEngine.hpp"
#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/OpticalFiltersAndFilm.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Cinematics/Sequencer.hpp"
#include "Engine/Color/ColorManagement.hpp"
#include "Engine/Color/HdrDisplayAndGrading.hpp"
#include "Engine/Combat/ActionTimeline.hpp"
#include "Engine/Combat/CombatInspector.hpp"
#include "Engine/Combat/DamageModel.hpp"
#include "Engine/Combat/PartBreakSystem.hpp"
#include "Engine/Combat/PostureAndClash.hpp"
#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Cooker/AssetValidator.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Core/PresetLibrary.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Gameplay/DeterministicNetSync.hpp"
#include "Engine/Geometry/MeshProcessor.hpp"
#include "Engine/Graph/Frontier/NodeGraphDebuggerAndGpuBackend.hpp"
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Engine/Materials/SubstrateMaterial.hpp"
#include "Engine/Materials/WeatheringField.hpp"
#include "Engine/Navigation/Frontier/MultiRadiusHpaNav.hpp"
#include "Engine/Persistence/Frontier/AtomicSaveJournal.hpp"
#include "Engine/Persistence/Frontier/LongReplayDesyncBisector.hpp"
#include "Engine/Persistence/Frontier/StreamingWorldDeltaStore.hpp"
#include "Engine/Persistence/SaveReplaySystem.hpp"
#include "Engine/Physics/Fluids/FluidGasCompute.hpp"
#include "Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.hpp"
#include "Engine/Physics/Frontier/AeroVortexField.hpp"
#include "Engine/Physics/Frontier/XpbdSoftBodyCloth.hpp"
#include "Engine/Physics/Rigid/Frontier/MeshSdfBuoyancyCollider.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"
#include "Engine/Physics/Thermo/Condensation.hpp"
#include "Engine/Remote/Server.hpp"
#include "Engine/Render/Lighting/AreaIesGoboLights.hpp"
#include "Engine/Render/Lighting/LightStudio.hpp"
#include "Engine/Render/Lighting/PhysicalSkyAtmosphere.hpp"
#include "Engine/Render/Lighting/RadianceCascades.hpp"
#include "Engine/Render/Lighting/RestirGi.hpp"
#include "Engine/Render/Lighting/SoftCachedShadows.hpp"
#include "Engine/Render/Lighting/SpectralCaustics.hpp"
#include "Engine/Render/PostProcess/PostProcess.hpp"
#include "Engine/Render/TAA/CheckerboardTAA.hpp"
#include "Engine/Render/Visuals/AaaShadingModels.hpp"
#include "Engine/Render/Visuals/GtaoAndTemporalVisuals.hpp"
#include "Engine/Render/Visuals/HybridReflections.hpp"
#include "Engine/Render/WaveOptics/GlintPolarizedVrs.hpp"
#include "Engine/Rigging/Frontier/AnatomicalSkeletonRig.hpp"
#include "Engine/Rigging/Frontier/FacialRigSystem.hpp"
#include "Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp"
#include "Engine/Rigging/Frontier/NeuralTissueDeformer.hpp"
#include "Engine/Rigging/RbfCorrectives.hpp"
#include "Engine/Streaming/ResourceStreamEngine.hpp"
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"
#include "Engine/Streaming/TextureStreamPool.hpp"
#include "Engine/Telemetry/Console.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"
#include "Engine/Telemetry/Profiler.hpp"
#include "Engine/Tools/CharacterWorkbench.hpp"
#include "Engine/VFX/Frontier/CoupledOitGpuVfx.hpp"
#include "Engine/VFX/GpuVfx.hpp"
#include "Engine/World/Clouds/NubisClouds.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"
#include "Engine/World/Terrain/TerrainClipmap.hpp"
#include "Engine/World/WorldPartition.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>

namespace {

using namespace engine::core;

void expect( bool cond, const std::string& msg ) {
	if ( !cond )
		throw std::runtime_error( "PresetLibraryTest failure: " + msg );
}

bool approx( float a, float b, float eps = 1e-4f ) noexcept {
	return std::fabs( a - b ) <= eps;
}

bool isCrossCuttingCategory( std::string_view cat ) noexcept {
	return cat == "Performance" || cat == "LookDev" || cat == "Genre" || cat == "Authoring";
}

struct TempDirGuard {
	std::filesystem::path path;

	explicit TempDirGuard( std::string_view tag ) {
		path = std::filesystem::temp_directory_path() /
			   ( std::string( "orra_preset_lib_test_" ) + std::string( tag ) + "_" +
				 std::to_string( ::getpid() ) );
		std::error_code ec;
		std::filesystem::remove_all( path, ec );
		std::filesystem::create_directories( path );
	}

	~TempDirGuard() {
		std::error_code ec;
		std::filesystem::remove_all( path, ec );
	}
};

struct EnvRestoreGuard {
	std::string name;
	std::optional<std::string> prior;

	explicit EnvRestoreGuard( std::string varName ) : name( std::move( varName ) ) {
		if ( const char* val = std::getenv( name.c_str() ) )
			prior = std::string( val );
	}

	~EnvRestoreGuard() {
		if ( prior.has_value() )
			::setenv( name.c_str(), prior->c_str(), 1 );
		else
			::unsetenv( name.c_str() );
	}
};

void writeTextFile( const std::filesystem::path& filePath, std::string_view content ) {
	std::filesystem::create_directories( filePath.parent_path() );
	std::ofstream ofs( filePath, std::ios::binary | std::ios::trunc );
	expect( static_cast<bool>( ofs ), "failed to open temp file for writing: " + filePath.string() );
	ofs.write( content.data(), static_cast<std::streamsize>( content.size() ) );
	ofs.flush();
	expect( static_cast<bool>( ofs ), "failed to write temp file: " + filePath.string() );
}

template <ConfigSchema T> void loadRequiredEngineConfig( ConfigRegistry& reg, std::string_view modulePath ) {
	auto res = reg.loadEngine<T>( modulePath );
	if ( !res ) {
		expect( false, "loadEngine<" + std::string( modulePath ) + "> failed: " + res.error().format() );
	}
}

// Loads ALL 86 distinct real C++ engine config schemas targeted across the 20 curated presets.
void loadAll86EngineConfigs( ConfigRegistry& reg ) {
	// AI (10)
	loadRequiredEngineConfig<engine::ai::frontier::GpuMassiveCrowdSimConfig>(
		reg, "AI/Frontier/GpuMassiveCrowdSim" );
	loadRequiredEngineConfig<engine::ai::senses::HearingSenseConfig>( reg, "AI/Senses/HearingSense" );
	loadRequiredEngineConfig<engine::ai::senses::SensoryCortexConfig>( reg, "AI/Senses/SensoryCortex" );
	loadRequiredEngineConfig<engine::ai::senses::SightSenseConfig>( reg, "AI/Senses/SightSense" );
	loadRequiredEngineConfig<engine::ai::CrowdSteeringConfig>( reg, "AI/CrowdSteering" );
	loadRequiredEngineConfig<engine::ai::PacingAndResponseConfig>( reg, "AI/PacingAndResponse" );
	loadRequiredEngineConfig<engine::ai::PerceptionConfig>( reg, "AI/Perception" );
	loadRequiredEngineConfig<engine::ai::SocialMemoryConfig>( reg, "AI/SocialMemory" );
	loadRequiredEngineConfig<engine::ai::SquadDirectorConfig>( reg, "AI/SquadDirector" );
	loadRequiredEngineConfig<engine::ai::TacticalLookaheadConfig>( reg, "AI/TacticalLookahead" );

	// Animation (1)
	loadRequiredEngineConfig<engine::animation::frontier::CrowdAnimBatcherConfig>(
		reg, "Animation/Frontier/CrowdAnimBatcher" );

	// Audio (3)
	loadRequiredEngineConfig<engine::audio::AcousticPropagationConfig>( reg, "Audio/AcousticPropagation" );
	loadRequiredEngineConfig<engine::audio::DynamicMixAndMusicConfig>( reg, "Audio/DynamicMixAndMusic" );
	loadRequiredEngineConfig<engine::audio::SpatialAudioEngineConfig>( reg, "Audio/SpatialAudioEngine" );

	// Camera (3)
	loadRequiredEngineConfig<engine::camera::CameraDirectorConfig>( reg, "Camera/CameraDirector" );
	loadRequiredEngineConfig<engine::camera::OpticalFiltersAndFilmConfig>( reg,
																		   "Camera/OpticalFiltersAndFilm" );
	loadRequiredEngineConfig<engine::camera::PhysicalLensConfig>( reg, "Camera/PhysicalLens" );

	// Cinematics (1)
	loadRequiredEngineConfig<engine::cinematics::SequencerConfig>( reg, "Cinematics/Sequencer" );

	// Color (2)
	loadRequiredEngineConfig<engine::color::ColorManagementConfig>( reg, "Color/ColorManagement" );
	loadRequiredEngineConfig<engine::color::HdrDisplayAndGradingConfig>( reg, "Color/HdrDisplayAndGrading" );

	// Combat (5)
	loadRequiredEngineConfig<engine::combat::ActionTimelineConfig>( reg, "Combat/ActionTimeline" );
	loadRequiredEngineConfig<engine::combat::CombatInspectorConfig>( reg, "Combat/CombatInspector" );
	loadRequiredEngineConfig<engine::combat::DamageModelConfig>( reg, "Combat/DamageModel" );
	loadRequiredEngineConfig<engine::combat::PartBreakSystemConfig>( reg, "Combat/PartBreakSystem" );
	loadRequiredEngineConfig<engine::combat::PostureAndClashConfig>( reg, "Combat/PostureAndClash" );

	// Cooker (2)
	loadRequiredEngineConfig<engine::cooker::AssetCookerConfig>( reg, "Cooker/AssetCooker" );
	loadRequiredEngineConfig<engine::cooker::AssetValidatorConfig>( reg, "Cooker/AssetValidator" );

	// Core (8)
	loadRequiredEngineConfig<engine::core::AllCoreRuntimeConfig>( reg, "Core/AllCoreRuntime" );
	loadRequiredEngineConfig<engine::ecs::EntityConfig>( reg, "Core/Entity" );
	loadRequiredEngineConfig<engine::events::EventBusConfig>( reg, "Core/EventBus" );
	loadRequiredEngineConfig<engine::jobs::JobsConfig>( reg, "Core/Jobs" );
	loadRequiredEngineConfig<engine::core::MemoryConfig>( reg, "Core/Memory" );
	loadRequiredEngineConfig<engine::core::SceneConfig>( reg, "Core/Scene" );
	loadRequiredEngineConfig<engine::core::SpatialRingConfig>( reg, "Core/StaticTileBlob" );
	loadRequiredEngineConfig<engine::tick::SystemSchedulerConfig>( reg, "Core/SystemScheduler" );

	// Gameplay (1)
	loadRequiredEngineConfig<engine::netsync::DeterministicNetSyncConfig>( reg,
																		   "Gameplay/DeterministicNetSync" );

	// Geometry (1)
	loadRequiredEngineConfig<engine::geometry::MeshProcessorConfig>( reg, "Geometry/MeshProcessor" );

	// Graph (1)
	loadRequiredEngineConfig<engine::graph::frontier::NodeGraphDebuggerAndGpuBackendConfig>(
		reg, "Graph/Frontier/NodeGraphDebuggerAndGpuBackend" );

	// Input (1)
	loadRequiredEngineConfig<engine::input::InputActionSystemConfig>( reg, "Input/InputActionSystem" );

	// Materials (3)
	loadRequiredEngineConfig<engine::materials::MaterialTraitsConfig>( reg, "Materials/MaterialTraits" );
	loadRequiredEngineConfig<engine::materials::SubstrateMaterialConfig>( reg, "Materials/SubstrateMaterial" );
	loadRequiredEngineConfig<engine::materials::WeatheringFieldConfig>( reg, "Materials/WeatheringField" );

	// Navigation (1)
	loadRequiredEngineConfig<engine::navigation::frontier::MultiRadiusHpaNavConfig>(
		reg, "Navigation/Frontier/MultiRadiusHpaNav" );

	// Persistence (4)
	loadRequiredEngineConfig<engine::persistence::frontier::AtomicSaveJournalConfig>(
		reg, "Persistence/Frontier/AtomicSaveJournal" );
	loadRequiredEngineConfig<engine::persistence::frontier::LongReplayDesyncBisectorConfig>(
		reg, "Persistence/Frontier/LongReplayDesyncBisector" );
	loadRequiredEngineConfig<engine::persistence::frontier::StreamingWorldDeltaStoreConfig>(
		reg, "Persistence/Frontier/StreamingWorldDeltaStore" );
	loadRequiredEngineConfig<engine::persistence::SaveReplaySystemConfig>( reg,
																		   "Persistence/SaveReplaySystem" );

	// Physics (7)
	loadRequiredEngineConfig<engine::physics::fluids::frontier::OceanSpectrumCouplerConfig>(
		reg, "Physics/Fluids/Frontier/OceanSpectrumCoupler" );
	loadRequiredEngineConfig<engine::physics::fluids::FluidGasComputeConfig>(
		reg, "Physics/Fluids/FluidGasCompute" );
	loadRequiredEngineConfig<engine::physics::frontier::AeroVortexFieldConfig>(
		reg, "Physics/Frontier/AeroVortexField" );
	loadRequiredEngineConfig<engine::physics::frontier::XpbdSoftBodyClothConfig>(
		reg, "Physics/Frontier/XpbdSoftBodyCloth" );
	loadRequiredEngineConfig<engine::physics::rigid::frontier::MeshSdfBuoyancyColliderConfig>(
		reg, "Physics/Rigid/Frontier/MeshSdfBuoyancyCollider" );
	loadRequiredEngineConfig<engine::physics::rigid::ParallelSolverConfig>( reg,
																			"Physics/Rigid/ParallelSolver" );
	loadRequiredEngineConfig<engine::physics::thermo::CondensationConfig>( reg, "Physics/Thermo/Condensation" );

	// Remote (1)
	loadRequiredEngineConfig<engine::remote::ServerConfig>( reg, "Remote/Server" );

	// Render (13)
	loadRequiredEngineConfig<engine::render::lighting::AreaIesGoboLightsConfig>(
		reg, "Render/Lighting/AreaIesGoboLights" );
	loadRequiredEngineConfig<engine::render::lighting::LightStudioConfig>( reg, "Render/Lighting/LightStudio" );
	loadRequiredEngineConfig<engine::render::lighting::PhysicalSkyAtmosphereConfig>(
		reg, "Render/Lighting/PhysicalSkyAtmosphere" );
	loadRequiredEngineConfig<engine::render::lighting::RadianceCascadesConfig>(
		reg, "Render/Lighting/RadianceCascades" );
	loadRequiredEngineConfig<engine::render::lighting::RestirGiConfig>( reg, "Render/Lighting/RestirGi" );
	loadRequiredEngineConfig<engine::render::lighting::SoftCachedShadowsConfig>(
		reg, "Render/Lighting/SoftCachedShadows" );
	loadRequiredEngineConfig<engine::render::lighting::SpectralCausticsConfig>(
		reg, "Render/Lighting/SpectralCaustics" );
	loadRequiredEngineConfig<engine::render::post::PostProcessConfig>( reg, "Render/PostProcess/PostProcess" );
	loadRequiredEngineConfig<engine::render::taa::CheckerboardTaaConfig>( reg, "Render/TAA/CheckerboardTAA" );
	loadRequiredEngineConfig<engine::render::visuals::AaaShadingModelsConfig>(
		reg, "Render/Visuals/AaaShadingModels" );
	loadRequiredEngineConfig<engine::render::visuals::GtaoAndTemporalVisualsConfig>(
		reg, "Render/Visuals/GtaoAndTemporalVisuals" );
	loadRequiredEngineConfig<engine::render::visuals::HybridReflectionsConfig>(
		reg, "Render/Visuals/HybridReflections" );
	loadRequiredEngineConfig<engine::render::wave_optics::GlintPolarizedVrsConfig>(
		reg, "Render/WaveOptics/GlintPolarizedVrs" );

	// Rigging (5)
	loadRequiredEngineConfig<engine::rigging::frontier::AnatomicalSkeletonRigConfig>(
		reg, "Rigging/Frontier/AnatomicalSkeletonRig" );
	loadRequiredEngineConfig<engine::rigging::frontier::FacialRigSystemConfig>(
		reg, "Rigging/Frontier/FacialRigSystem" );
	loadRequiredEngineConfig<engine::rigging::frontier::GpuSkinningAndMicroDeformConfig>(
		reg, "Rigging/Frontier/GpuSkinningAndMicroDeform" );
	loadRequiredEngineConfig<engine::rigging::frontier::NeuralTissueDeformerConfig>(
		reg, "Rigging/Frontier/NeuralTissueDeformer" );
	loadRequiredEngineConfig<engine::rigging::RbfCorrectivesConfig>( reg, "Rigging/RbfCorrectives" );

	// Streaming (3)
	loadRequiredEngineConfig<engine::streaming::ResourceStreamEngineConfig>( reg,
																			 "Streaming/ResourceStreamEngine" );
	loadRequiredEngineConfig<engine::streaming::ShaderStreamerConfig>( reg,
																	   "Streaming/ShaderPipelineStreamer" );
	loadRequiredEngineConfig<engine::streaming::TextureStreamPoolConfig>( reg, "Streaming/TextureStreamPool" );

	// Telemetry (3)
	loadRequiredEngineConfig<engine::telemetry::ConsoleConfig>( reg, "Telemetry/Console" );
	loadRequiredEngineConfig<engine::telemetry::DebugDrawConfig>( reg, "Telemetry/DebugDraw" );
	loadRequiredEngineConfig<engine::telemetry::ProfilerConfig>( reg, "Telemetry/Profiler" );

	// Tools (1)
	loadRequiredEngineConfig<engine::tools::CharacterWorkbenchConfig>( reg, "Tools/CharacterWorkbench" );

	// VFX (2)
	loadRequiredEngineConfig<engine::vfx::frontier::CoupledOitGpuVfxConfig>( reg,
																			 "VFX/Frontier/CoupledOitGpuVfx" );
	loadRequiredEngineConfig<engine::vfx::GpuVfxConfig>( reg, "VFX/GpuVfx" );

	// World (4)
	loadRequiredEngineConfig<engine::world::clouds::NubisCloudConfig>( reg, "World/Clouds/NubisClouds" );
	loadRequiredEngineConfig<engine::world::destruction::DestructionSystemConfig>(
		reg, "World/Destruction/DestructionSystem" );
	loadRequiredEngineConfig<engine::world::terrain::TerrainClipmapConfig>( reg,
																			"World/Terrain/TerrainClipmap" );
	loadRequiredEngineConfig<engine::world::WorldPartitionConfig>( reg, "World/WorldPartition" );
}

void testMirroredPresetLibraryConfig() {
	ConfigRegistry reg{};
	auto cfgRes = PresetLibrary::loadConfigFromRegistry( reg );
	expect( static_cast<bool>( cfgRes ),
			"PresetLibraryConfig must load from mirrored Engine/Config/Core/preset_library_config.json: " +
				( cfgRes ? std::string{} : cfgRes.error().format() ) );
	const PresetLibraryConfig& cfg = *cfgRes.value();
	expect( cfg.schemaVersion == 1u, "PresetLibraryConfig schema_version must be 1" );
	expect( cfg.defaultPresetsRelativeDir == "Engine/Presets", "default_presets_relative_dir mismatch" );
	expect( cfg.manifestFilename == "preset_manifest.json", "manifest_filename mismatch" );
	expect( cfg.maxDiscoveryDepth >= 4u, "max_discovery_depth must allow nested Subsystems/**" );
	expect( cfg.maxStackDepth >= 8u, "max_stack_depth must support multi-layer stacking" );
	expect( cfg.auditSchemaOnApply && cfg.rollbackOnReloadError,
			"audit_schema_on_apply and rollback_on_reload_error must default true" );
}

void testDiscoveryMetadataAndSchemaAudit() {
	const std::filesystem::path configRoot = detail::discoverConfigRoot( {} );
	const std::filesystem::path baseEngineConfigDir = configRoot / "Engine" / "Config";
	const std::filesystem::path presetsRoot = configRoot / "Engine" / "Presets";

	auto discovered = PresetLibrary::discover( presetsRoot );
	expect( static_cast<bool>( discovered ),
			"PresetLibrary::discover failed: " + ( discovered ? std::string{} : discovered.error().format() ) );

	// Filter exact-count assertions strictly to the 4 cross-cutting categories so concurrent
	// Subsystems/** presets never interfere.
	const auto perf = PresetLibrary::listByCategory( "Performance" );
	const auto lookdev = PresetLibrary::listByCategory( "LookDev" );
	const auto genre = PresetLibrary::listByCategory( "Genre" );
	const auto authoring = PresetLibrary::listByCategory( "Authoring" );

	expect( perf.size() == 5u, "expected 5 Performance presets, got " + std::to_string( perf.size() ) );
	expect( lookdev.size() == 6u, "expected 6 LookDev presets, got " + std::to_string( lookdev.size() ) );
	expect( genre.size() == 5u, "expected 5 Genre presets, got " + std::to_string( genre.size() ) );
	expect( authoring.size() == 4u, "expected 4 Authoring presets, got " + std::to_string( authoring.size() ) );

	std::vector<PresetManifest> crossCutting;
	for ( const auto& p : PresetLibrary::listPresets() ) {
		if ( isCrossCuttingCategory( p.category ) )
			crossCutting.push_back( p );
	}
	expect( crossCutting.size() == 20u,
			"expected exactly 20 cross-cutting curated presets, got " + std::to_string( crossCutting.size() ) );

	size_t totalOverlays = 0u;
	size_t totalLeaves = 0u;
	for ( const auto& p : crossCutting ) {
		// 1. Strict manifest validation (zero missing fields, zero unknown keys).
		auto strictManifest = PresetLibrary::parseManifestFile( p.manifestPath, /*strictSchema=*/true );
		expect( static_cast<bool>( strictManifest ),
				"strict manifest validation failed for " + p.id + ": " +
					( strictManifest ? std::string{} : strictManifest.error().format() ) );
		expect( !p.targetHardware.empty() && !p.memoryBudgetNote.empty() && !p.frameBudgetNote.empty(),
				"incomplete metadata notes on " + p.id );
		expect( p.tags.size() >= 4u, "expected rich tags on " + p.id );
		expect( p.overriddenModules.size() >= 4u && p.overriddenModules.size() <= 10u,
				"expected 4..10 overridden modules on " + p.id );

		// 2. find() & describe() verification.
		const auto found = PresetLibrary::find( p.id );
		expect( found.has_value() && found->id == p.id, "find() failed for " + p.id );
		const auto desc = PresetLibrary::describe( p.id );
		expect( static_cast<bool>( desc ) && desc.value().find( p.title ) != std::string::npos,
				"describe() failed for " + p.id );

		// 3. Deep subset schema audit against live Engine/Config/**.
		auto audit = PresetLibrary::auditDirectorySchema( p.directory, baseEngineConfigDir );
		expect( static_cast<bool>( audit ), "auditDirectorySchema failed for " + p.id + ": " +
												( audit ? std::string{} : audit.error().format() ) );

		// 4. Verify manifest.overridden_modules matches on-disk overlay list 1-to-1.
		std::vector<std::string> manifestMods = p.overriddenModules;
		std::vector<std::string> diskMods = audit.value().auditedModules;
		std::sort( manifestMods.begin(), manifestMods.end() );
		std::sort( diskMods.begin(), diskMods.end() );
		expect( manifestMods == diskMods,
				"manifest overridden_modules drifted from disk overlays for " + p.id );

		totalOverlays += audit.value().overlayFilesAudited;
		totalLeaves += audit.value().leafKeysValidated;
	}

	expect( totalOverlays >= 140u, "expected rich overlay coverage across 20 presets" );
	expect( totalLeaves >= 800u, "expected rich key coverage across 20 presets" );
}

void verifyConcretePresetEffect( const ConfigRegistry& reg, std::string_view presetId ) {
	if ( presetId == "Performance/M5Max_4K60_Ultra" ) {
		expect( !reg.get<engine::render::visuals::HybridReflectionsConfig>().halfResMode,
				"M5Max_4K60_Ultra must disable half_res_mode reflections" );
		expect( reg.get<engine::render::lighting::SoftCachedShadowsConfig>().vsmVirtualPagesDim == 64u,
				"M5Max_4K60_Ultra must set vsm_virtual_pages_dim=64" );
		expect( reg.get<engine::render::lighting::RestirGiConfig>().bufferWidth == 1280u,
				"M5Max_4K60_Ultra must set ReSTIR buffer_width=1280" );
	} else if ( presetId == "Performance/Competitive_120Hz_LowLatency" ) {
		expect( reg.get<engine::tick::SystemSchedulerConfig>().inputControlHz == 240u,
				"Competitive_120Hz must set input_control_hz=240" );
		expect( approx( reg.get<engine::render::taa::CheckerboardTaaConfig>().drs.targetFrameMs, 7.4f ),
				"Competitive_120Hz must set target_frame_ms=7.4" );
		expect( !reg.get<engine::render::visuals::HybridReflectionsConfig>().enableHardwareRt,
				"Competitive_120Hz must disable hardware RT reflections" );
	} else if ( presetId == "Performance/Laptop_8GiB_LeanMemory" ) {
		expect( reg.get<engine::core::AllCoreRuntimeConfig>().maxTeamThreads == 8u,
				"Laptop_8GiB must set max_team_threads=8" );
		expect( reg.get<engine::streaming::TextureStreamPoolConfig>().maxTextures == 512u,
				"Laptop_8GiB must set max_textures=512" );
		expect( approx( reg.get<engine::world::WorldPartitionConfig>().totalMemoryBudgetMb, 160.0f ),
				"Laptop_8GiB must set total_memory_budget_mb=160" );
	} else if ( presetId == "Performance/HeroCinematic_OfflineCapture" ) {
		expect( approx( reg.get<engine::render::taa::CheckerboardTaaConfig>().drs.minScale, 1.0f ),
				"HeroCinematic must lock DRS min_scale=1.0" );
		expect( reg.get<engine::render::lighting::RadianceCascadesConfig>().numCascades == 6u,
				"HeroCinematic must set num_cascades=6" );
		expect( reg.get<engine::cinematics::SequencerConfig>().defaultFpsNum == 24u,
				"HeroCinematic must set sequencer default_fps_num=24" );
	} else if ( presetId == "Performance/MassiveScale_StressBench" ) {
		expect( reg.get<engine::events::EventBusConfig>().defaultRingCapacity == 4096u,
				"MassiveScale must set EventBus default_ring_capacity=4096" );
		expect( reg.get<engine::ecs::EntityConfig>().initialEntityCapacity == 65536u,
				"MassiveScale must set initial_entity_capacity=65536" );
		expect( reg.get<engine::ai::frontier::GpuMassiveCrowdSimConfig>().defaultMaxAgents == 250000u,
				"MassiveScale must set default_max_agents=250000" );
	} else if ( presetId == "LookDev/GoldenHour_Cinema_Vision3" ) {
		expect( reg.get<engine::camera::OpticalFiltersAndFilmConfig>().defaultFilm.stockId ==
					engine::camera::FilmStockId::KodakVision3_250D,
				"GoldenHour must select kodak_vision3_250d" );
		expect( reg.get<engine::render::lighting::LightStudioConfig>().defaultPreset ==
					engine::render::lighting::LightingPreset::GoldenHour,
				"GoldenHour must select golden_hour LightStudio preset" );
		expect( approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm, 50.0f ),
				"GoldenHour must set 50 mm focal length" );
	} else if ( presetId == "LookDev/NoirRain_Anamorphic_5222" ) {
		expect( approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.anamorphicSqueeze, 2.0f ),
				"NoirRain must set 2.0x anamorphic squeeze" );
		expect( reg.get<engine::camera::OpticalFiltersAndFilmConfig>().defaultFilm.stockId ==
					engine::camera::FilmStockId::KodakDoubleX_5222,
				"NoirRain must select kodak_double_x_5222" );
		expect( approx( reg.get<engine::render::visuals::HybridReflectionsConfig>().wetnessFloor, 0.58f ),
				"NoirRain must set wetness_floor=0.58" );
	} else if ( presetId == "LookDev/OvercastNordic_SoftNatural" ) {
		expect( reg.get<engine::color::HdrDisplayAndGradingConfig>().defaultToneMapper ==
					engine::color::kToneMapperAgX,
				"OvercastNordic must select AgX tone mapper" );
		expect( approx( reg.get<engine::world::clouds::NubisCloudConfig>().coverage, 0.88f ),
				"OvercastNordic must set cloud coverage=0.88" );
	} else if ( presetId == "LookDev/MoonlitCathedral_Candlelight" ) {
		expect( reg.get<engine::render::lighting::LightStudioConfig>().defaultPreset ==
					engine::render::lighting::LightingPreset::CandlelitInterior,
				"MoonlitCathedral must select candlelit_interior" );
		expect( reg.get<engine::render::lighting::SpectralCausticsConfig>().receiverWidth == 1024u,
				"MoonlitCathedral must set spectral caustics receiver_width=1024" );
	} else if ( presetId == "LookDev/ArcticAurora_SubZero" ) {
		expect( approx( reg.get<engine::render::wave_optics::GlintPolarizedVrsConfig>().glintDensityPerUv,
						1024.0f ),
				"ArcticAurora must set glint_density_per_uv=1024" );
		expect( approx( reg.get<engine::materials::WeatheringFieldConfig>().defaults.ambientTempK, 255.15f ),
				"ArcticAurora must set sub-zero ambient_temp_k=255.15" );
	} else if ( presetId == "LookDev/StudioPortrait_Softbox_XDR" ) {
		expect( approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm, 85.0f ),
				"StudioPortrait must set 85 mm portrait lens" );
		expect( reg.get<engine::color::HdrDisplayAndGradingConfig>().defaultToneMapper ==
					engine::color::kToneMapperKhronosPbrNeutral,
				"StudioPortrait must select khronos_pbr_neutral" );
		expect( approx( reg.get<engine::render::post::PostProcessConfig>().fogBaseDensity, 0.0f ),
				"StudioPortrait must disable volumetric fog" );
	} else if ( presetId == "Genre/TacticalAction_Swordplay" ) {
		expect( reg.get<engine::combat::ActionTimelineConfig>().defaultSweepSubsteps == 16u,
				"TacticalAction must set default_sweep_substeps=16" );
		expect( approx( reg.get<engine::combat::PostureAndClashConfig>().perfectDeflectWindowSec, 0.065f ),
				"TacticalAction must set perfect_deflect_window_sec=0.065" );
		expect( reg.get<engine::ai::TacticalLookaheadConfig>().maxPlyDepth == 5u,
				"TacticalAction must set max_ply_depth=5" );
	} else if ( presetId == "Genre/OpenWorld_Exploration" ) {
		expect( reg.get<engine::world::WorldPartitionConfig>().gridCellsX == 16u,
				"OpenWorld must set grid_cells_x=16" );
		expect( reg.get<engine::navigation::frontier::MultiRadiusHpaNavConfig>().defaultTilesX == 256u,
				"OpenWorld must set default_tiles_x=256" );
		expect( reg.get<engine::core::SpatialRingConfig>().lod2Radius == 10,
				"OpenWorld must set static tile lod2_radius=10" );
	} else if ( presetId == "Genre/Stealth_HighPerception" ) {
		expect( reg.get<engine::ai::PerceptionConfig>().losBudgetPerTick == 192u,
				"Stealth must set los_budget_per_tick=192" );
		expect( reg.get<engine::audio::AcousticPropagationConfig>().maxReflectionBounces == 5u,
				"Stealth must set max_reflection_bounces=5" );
		expect( approx( reg.get<engine::ai::senses::SightSenseConfig>().detectionContrastThreshold, 0.18f ),
				"Stealth must set detection_contrast_threshold=0.18" );
	} else if ( presetId == "Genre/LargeBattle_CrowdsAndDestruction" ) {
		expect( reg.get<engine::ai::SquadDirectorConfig>().maxSquads == 256u,
				"LargeBattle must set max_squads=256" );
		expect(
			reg.get<engine::world::destruction::DestructionSystemConfig>().debrisBudget.maxActiveRigidIslands ==
				128u,
			"LargeBattle must set max_active_rigid_islands=128" );
		expect( reg.get<engine::animation::frontier::CrowdAnimBatcherConfig>().defaultAgentCapacity == 8192u,
				"LargeBattle must set crowd_anim_batcher default_agent_capacity=8192" );
	} else if ( presetId == "Genre/Maritime_OceanAndStorm" ) {
		expect( reg.get<engine::physics::fluids::frontier::OceanSpectrumCouplerConfig>().fftDim == 512u,
				"Maritime must set fft_dim=512" );
		expect(
			approx( reg.get<engine::physics::rigid::frontier::MeshSdfBuoyancyColliderConfig>().fluidDensityKgM3,
					1025.0f ),
			"Maritime must set seawater fluid_density_kg_m3=1025" );
		expect( approx( reg.get<engine::world::clouds::NubisCloudConfig>().superstormIntensity, 0.72f ),
				"Maritime must set superstorm_intensity=0.72" );
	} else if ( presetId == "Authoring/HeroCharacter_12Weights_HighBone" ) {
		expect( reg.get<engine::rigging::frontier::GpuSkinningAndMicroDeformConfig>().maxBoneInfluences ==
						12u &&
					reg.get<engine::rigging::frontier::GpuSkinningAndMicroDeformConfig>().maxBones == 2048u,
				"HeroCharacter must set 12 bone influences and 2048 max_bones" );
		expect( reg.get<engine::cooker::AssetValidatorConfig>().maxBoneInfluences == 12u,
				"HeroCharacter must raise AssetValidator max_bone_influences=12" );
		expect( reg.get<engine::geometry::MeshProcessorConfig>().maxBoneInfluences == 12u,
				"HeroCharacter must raise MeshProcessor max_bone_influences=12" );
	} else if ( presetId == "Authoring/MegaCatalog_4096Materials_Unbounded" ) {
		expect( reg.get<engine::materials::MaterialTraitsConfig>().registry.initialMaterialCapacity == 4096u,
				"MegaCatalog must set MaterialTraits initial_material_capacity=4096" );
		expect( reg.get<engine::materials::SubstrateMaterialConfig>().initialTableCapacity == 4096u &&
					reg.get<engine::materials::SubstrateMaterialConfig>().maxBindlessRecords == 262144u,
				"MegaCatalog must set Substrate initial_table_capacity=4096 and 262144 bindless records" );
		expect( reg.get<engine::cooker::AssetCookerConfig>().maxMeshletVertices == 128u,
				"MegaCatalog must set AssetCooker max_meshlet_vertices=128" );
	} else if ( presetId == "Authoring/Deterministic_CI_And_Replay" ) {
		expect( !reg.get<engine::tick::SystemSchedulerConfig>().allowParallel,
				"Deterministic_CI must disable scheduler allow_parallel" );
		expect( reg.get<engine::jobs::JobsConfig>().maxWorkerThreads == 1u,
				"Deterministic_CI must pin Jobs max_worker_threads=1" );
		expect( reg.get<engine::persistence::frontier::AtomicSaveJournalConfig>().backupRingCount == 4u,
				"Deterministic_CI must set backup_ring_count=4" );
	} else if ( presetId == "Authoring/LiveDev_HotReload_Studio" ) {
		expect( reg.get<engine::telemetry::ProfilerConfig>().perThreadSamples == 65536u,
				"LiveDev must set profiler per_thread_samples=65536" );
		expect( reg.get<engine::telemetry::DebugDrawConfig>().maxLines == 131072u,
				"LiveDev must set debug_draw max_lines=131072" );
		expect(
			reg.get<engine::graph::frontier::NodeGraphDebuggerAndGpuBackendConfig>().codegen.emitDebugComments,
			"LiveDev must enable Metal graph emit_debug_comments" );
	} else {
		expect( false, "missing concrete effect verification branch for " + std::string( presetId ) );
	}
}

void testAll20PresetsAgainstAll86LiveLoaders() {
	ConfigRegistry reg{};
	loadAll86EngineConfigs( reg );

	// Capture representative base defaults before any preset is applied.
	const float baseFocalMm = reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm;
	const bool baseHalfResRefl = reg.get<engine::render::visuals::HybridReflectionsConfig>().halfResMode;
	const uint32_t baseMaxInfluences =
		reg.get<engine::rigging::frontier::GpuSkinningAndMicroDeformConfig>().maxBoneInfluences;
	const bool baseAllowParallel = reg.get<engine::tick::SystemSchedulerConfig>().allowParallel;
	const uint32_t baseMatCap =
		reg.get<engine::materials::MaterialTraitsConfig>().registry.initialMaterialCapacity;

	std::vector<std::string> crossCuttingIds;
	for ( const auto& p : PresetLibrary::listPresets() ) {
		if ( isCrossCuttingCategory( p.category ) )
			crossCuttingIds.push_back( p.id );
	}
	expect( crossCuttingIds.size() == 20u, "expected 20 cross-cutting preset IDs" );

	for ( const auto& id : crossCuttingIds ) {
		const auto resetSummary = PresetLibrary::resetToDefaults( reg );
		expect( resetSummary.errors.empty(), "resetToDefaults produced errors before " + id );

		auto applied = PresetLibrary::apply( reg, id );
		expect( static_cast<bool>( applied ), "PresetLibrary::apply failed for " + id + ": " +
												  ( applied ? std::string{} : applied.error().format() ) );

		// Re-verify concrete C++ struct values actually reflect the applied preset!
		verifyConcretePresetEffect( reg, id );
	}

	// Reset to defaults and prove exact base values are restored!
	const auto finalReset = PresetLibrary::resetToDefaults( reg );
	expect( finalReset.errors.empty(), "final resetToDefaults must have zero errors" );
	expect( PresetLibrary::activePresetStack().empty(), "activePresetStack must be empty after reset" );
	expect( approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm, baseFocalMm ),
			"PhysicalLens focalLengthMm did not restore to base default" );
	expect( reg.get<engine::render::visuals::HybridReflectionsConfig>().halfResMode == baseHalfResRefl,
			"HybridReflections halfResMode did not restore to base default" );
	expect( reg.get<engine::rigging::frontier::GpuSkinningAndMicroDeformConfig>().maxBoneInfluences ==
				baseMaxInfluences,
			"GpuSkinning maxBoneInfluences did not restore to base default" );
	expect( reg.get<engine::tick::SystemSchedulerConfig>().allowParallel == baseAllowParallel,
			"SystemScheduler allowParallel did not restore to base default" );
	expect( reg.get<engine::materials::MaterialTraitsConfig>().registry.initialMaterialCapacity == baseMatCap,
			"MaterialTraits initialMaterialCapacity did not restore to base default" );
}

void testMultiLayerStackingAndPrecedence() {
	ConfigRegistry reg{};
	loadAll86EngineConfigs( reg );

	// 1. Prompt's flagship 3-layer stack: Performance -> LookDev -> Authoring
	{
		auto res = PresetLibrary::applyStack( reg, {
													   "Performance/M5Max_4K60_Ultra",
													   "LookDev/NoirRain_Anamorphic_5222",
													   "Authoring/HeroCharacter_12Weights_HighBone",
												   } );
		expect( static_cast<bool>( res ) && res.value() == 3u,
				"3-layer flagship stack must apply cleanly: " +
					( res ? std::string{} : res.error().format() ) );

		// Deep partial merge proof on HybridReflectionsConfig:
		// M5Max sets half_res_mode=false, max_ssr_steps=48;
		// NoirRain overrides wetness_floor=0.58, roughness_cutoff=0.65 (over M5Max's 0.62!),
		// rain_ripple_intensity=1.35.
		const auto& refl = reg.get<engine::render::visuals::HybridReflectionsConfig>();
		expect( !refl.halfResMode && refl.maxSsrSteps == 48u,
				"Layer 1 M5Max keys in HybridReflections must survive Layer 3 NoirRain overlay" );
		expect( approx( refl.roughnessCutoff, 0.65f ) && approx( refl.wetnessFloor, 0.58f ) &&
					approx( refl.rainRippleIntensity, 1.35f ),
				"Layer 3 NoirRain keys must override Layer 1 M5Max on overlapping roughness_cutoff" );

		// Layer 3 optical/film overrides
		const auto& lens = reg.get<engine::camera::PhysicalLensConfig>();
		expect( approx( lens.defaultLens.anamorphicSqueeze, 2.0f ) &&
					approx( lens.defaultLens.focalLengthMm, 40.0f ),
				"Layer 3 NoirRain lens optics must reach PhysicalLensConfig" );

		// Layer 4 HeroCharacter overrides
		const auto& skin = reg.get<engine::rigging::frontier::GpuSkinningAndMicroDeformConfig>();
		expect( skin.maxBones == 2048u && skin.maxBoneInfluences == 12u,
				"Layer 4 HeroCharacter skinning overrides must reach GpuSkinningAndMicroDeformConfig" );
		expect( reg.get<engine::cooker::AssetValidatorConfig>().maxBoneInfluences == 12u,
				"Layer 4 HeroCharacter AssetValidator max_bone_influences must be 12" );
	}

	// 2. Full 4-layer stack A: M5Max + TacticalAction + NoirRain + HeroCharacter
	{
		auto res = PresetLibrary::applyStack( reg, {
													   "Performance/M5Max_4K60_Ultra",
													   "Genre/TacticalAction_Swordplay",
													   "LookDev/NoirRain_Anamorphic_5222",
													   "Authoring/HeroCharacter_12Weights_HighBone",
												   } );
		expect( static_cast<bool>( res ) && res.value() == 4u, "4-layer stack A failed" );
		// TacticalAction sets rigid_physics_substeps=3 over M5Max's 2 while keeping M5Max's
		// input_combat_hz=120.
		expect( reg.get<engine::tick::SystemSchedulerConfig>().rigidPhysicsSubsteps == 3u,
				"Layer 2 TacticalAction must override Layer 1 rigid_physics_substeps to 3" );
		expect( approx( reg.get<engine::combat::PostureAndClashConfig>().perfectDeflectWindowSec, 0.065f ),
				"Layer 2 TacticalAction posture window must reach PostureAndClashConfig" );
		expect( approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.anamorphicSqueeze, 2.0f ),
				"Layer 3 NoirRain optics must persist alongside Layer 2" );
		expect( reg.get<engine::rigging::frontier::FacialRigSystemConfig>().auChannelCount == 128u,
				"Layer 4 HeroCharacter facial AU channel count must be 128" );
	}

	// 3. Full 4-layer stack B: Laptop_8GiB + OpenWorld + OvercastNordic + LiveDev
	{
		auto res = PresetLibrary::applyStack( reg, {
													   "Performance/Laptop_8GiB_LeanMemory",
													   "Genre/OpenWorld_Exploration",
													   "LookDev/OvercastNordic_SoftNatural",
													   "Authoring/LiveDev_HotReload_Studio",
												   } );
		expect( static_cast<bool>( res ) && res.value() == 4u, "4-layer stack B failed" );
		// OpenWorld overrides WorldPartition over Laptop_8GiB, OvercastNordic overrides NubisClouds
		// coverage=0.88 over OpenWorld's 0.48!
		expect( approx( reg.get<engine::world::clouds::NubisCloudConfig>().coverage, 0.88f ),
				"Layer 3 OvercastNordic must override Layer 2 OpenWorld cloud coverage to 0.88" );
		expect( reg.get<engine::world::clouds::NubisCloudConfig>().maxFarSteps == 64u,
				"Layer 2 OpenWorld max_far_steps=64 must survive Layer 3 OvercastNordic overlay" );
		expect( reg.get<engine::telemetry::ProfilerConfig>().perThreadSamples == 65536u,
				"Layer 4 LiveDev profiler ring size must apply" );
	}

	// 4. Full 4-layer stack C: HeroCinematic + Maritime + GoldenHour + MegaCatalog
	{
		auto res = PresetLibrary::applyStack( reg, {
													   "Performance/HeroCinematic_OfflineCapture",
													   "Genre/Maritime_OceanAndStorm",
													   "LookDev/GoldenHour_Cinema_Vision3",
													   "Authoring/MegaCatalog_4096Materials_Unbounded",
												   } );
		expect( static_cast<bool>( res ) && res.value() == 4u, "4-layer stack C failed" );
		expect( reg.get<engine::physics::fluids::frontier::OceanSpectrumCouplerConfig>().fftDim == 512u,
				"Layer 2 Maritime ocean FFT dim must be 512" );
		expect( reg.get<engine::materials::MaterialTraitsConfig>().registry.initialMaterialCapacity == 4096u,
				"Layer 4 MegaCatalog material capacity must be 4096" );
		// HeroCinematic sets force_full_eval=true on NubisClouds; GoldenHour sets silver_lining_boost=1.65!
		expect( reg.get<engine::world::clouds::NubisCloudConfig>().forceFullEval &&
					approx( reg.get<engine::world::clouds::NubisCloudConfig>().silverLiningBoost, 1.65f ),
				"NubisClouds must deep-merge Layer 1 force_full_eval + Layer 3 silver_lining_boost" );
	}

	// 5. Full 4-layer stack D: MassiveScale + LargeBattle + ArcticAurora + Deterministic_CI
	{
		auto res = PresetLibrary::applyStack( reg, {
													   "Performance/MassiveScale_StressBench",
													   "Genre/LargeBattle_CrowdsAndDestruction",
													   "LookDev/ArcticAurora_SubZero",
													   "Authoring/Deterministic_CI_And_Replay",
												   } );
		expect( static_cast<bool>( res ) && res.value() == 4u, "4-layer stack D failed" );
		// Deterministic_CI (Layer 4) MUST beat MassiveScale (Layer 1) on allow_parallel & max_worker_threads!
		expect( !reg.get<engine::tick::SystemSchedulerConfig>().allowParallel &&
					reg.get<engine::jobs::JobsConfig>().maxWorkerThreads == 1u &&
					!reg.get<engine::physics::rigid::ParallelSolverConfig>().enableParallel,
				"Layer 4 Deterministic_CI must override Layer 1 MassiveScale parallelism settings" );
		// MassiveScale EventBus capacity (untouched by Layer 4) must survive!
		expect( reg.get<engine::events::EventBusConfig>().defaultRingCapacity == 4096u,
				"Layer 1 MassiveScale EventBus ring capacity must persist under Layer 4" );
	}

	// 6. Full 4-layer stack E: Competitive_120Hz + Stealth + MoonlitCathedral + StudioPortrait
	{
		auto res = PresetLibrary::applyStack( reg, {
													   "Performance/Competitive_120Hz_LowLatency",
													   "Genre/Stealth_HighPerception",
													   "LookDev/MoonlitCathedral_Candlelight",
													   "LookDev/StudioPortrait_Softbox_XDR",
												   } );
		expect( static_cast<bool>( res ) && res.value() == 4u, "4-layer stack E failed" );
		// StudioPortrait (last) beats MoonlitCathedral on focal_length_mm (85 vs 28), while MoonlitCathedral's
		// caustics survive!
		expect( approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm, 85.0f ),
				"Later LookDev preset StudioPortrait must override MoonlitCathedral focal length to 85 mm" );
		expect( reg.get<engine::render::lighting::SpectralCausticsConfig>().receiverWidth == 1024u,
				"MoonlitCathedral spectral caustics must persist when untouched by StudioPortrait" );
		expect( reg.get<engine::ai::PerceptionConfig>().losBudgetPerTick == 192u,
				"Layer 2 Stealth perception must persist" );
	}

	// 7. Process-default 1-line C++ convenience API (`PresetLibrary::applyStack({ ... })`)
	{
		PresetLibrary::bindRegistry( &reg );
		auto oneLiner = PresetLibrary::applyStack( {
			"Performance/M5Max_4K60_Ultra",
			"LookDev/NoirRain_Anamorphic_5222",
			"Authoring/HeroCharacter_12Weights_HighBone",
		} );
		expect( static_cast<bool>( oneLiner ) && oneLiner.value() == 3u,
				"1-line static PresetLibrary::applyStack({...}) must succeed" );
		expect( PresetLibrary::activePresetStack().size() == 3u, "activePresetStack must record 3 items" );
		const auto resetSummary = PresetLibrary::resetToDefaults();
		expect( resetSummary.errors.empty(), "default resetToDefaults must succeed" );
		PresetLibrary::bindRegistry( nullptr );
	}

	// 8. Plug-and-play CLI `ORRA_CONFIG_OVERRIDES` compatibility (zero C++ PresetLibrary calls!)
	{
		EnvRestoreGuard envGuard( "ORRA_CONFIG_OVERRIDES" );
		const std::filesystem::path root = detail::discoverConfigRoot( {} );
		const std::string envVal = ( root / "Engine/Presets/Performance/M5Max_4K60_Ultra" ).string() + ":" +
								   ( root / "Engine/Presets/LookDev/NoirRain_Anamorphic_5222" ).string();
		::setenv( "ORRA_CONFIG_OVERRIDES", envVal.c_str(), 1 );

		ConfigRegistry cliReg{};
		auto lensRes = engine::camera::PhysicalLensConfig::loadDefaultConfig( cliReg );
		auto reflRes = engine::render::visuals::HybridReflectionsConfig::loadDefaultConfig( cliReg );
		expect( static_cast<bool>( lensRes ) && static_cast<bool>( reflRes ),
				"ORRA_CONFIG_OVERRIDES CLI loading must succeed cleanly" );
		expect( approx( lensRes.value()->defaultLens.anamorphicSqueeze, 2.0f ) &&
					!reflRes.value()->halfResMode && approx( reflRes.value()->wetnessFloor, 0.58f ),
				"ORRA_CONFIG_OVERRIDES must deep-merge M5Max + NoirRain identically to C++ PresetLibrary" );
	}
}

void testRecursiveNestedDiscoveryAndNegativeControls( const std::filesystem::path& tempRoot ) {
	const std::filesystem::path configRoot = detail::discoverConfigRoot( {} );
	const std::filesystem::path baseEngineConfigDir = configRoot / "Engine" / "Config";

	// 1. Recursive multi-depth discovery: depth-2 (<Category>/<Name>) + depth-3 (Subsystems/<Domain>/<Name>)
	//    + depth-4 (Subsystems/<Domain>/<Sub>/<Name>) with extended manifest metadata keys!
	{
		const std::filesystem::path mockRoot = tempRoot / "nested_tree";
		writeTextFile( mockRoot / "Performance/Fast/preset_manifest.json", R"JSON({
  "schema_version": 1,
  "id": "Performance/Fast",
  "category": "Performance",
  "title": "Fast Mock",
  "summary": "Fast mock preset",
  "recommended_stack_layer": 1,
  "tags": ["perf"],
  "target_hardware": "Any",
  "memory_budget_note": "Low",
  "frame_budget_note": "60fps",
  "overridden_modules": ["Core/all_core_runtime_config.json"]
})JSON" );
		writeTextFile( mockRoot / "Performance/Fast/Core/all_core_runtime_config.json", R"JSON({
  "schema_version": 1,
  "worker_spin_us": 123
})JSON" );

		// Depth-3 subsystem preset with extended custom fields & string layer label.
		writeTextFile( mockRoot / "Subsystems/Camera/AnamorphicMock/preset_manifest.json", R"JSON({
  "schema_version": 1,
  "id": "Subsystems/Camera/AnamorphicMock",
  "category": "Subsystems/Camera",
  "title": "Anamorphic Mock Subsystem Preset",
  "summary": "Overrides only physical lens squeeze",
  "recommended_stack_layer": "subsystem",
  "subsystem_domain": "Camera",
  "overridden_modules": ["Camera/physical_lens_config.json"]
})JSON" );
		writeTextFile( mockRoot / "Subsystems/Camera/AnamorphicMock/Camera/physical_lens_config.json", R"JSON({
  "schema_version": 1,
  "optics": {
    "anamorphic_squeeze": 1.8
  }
})JSON" );

		// Depth-4 deeply nested preset.
		writeTextFile( mockRoot / "Subsystems/Render/Lighting/DeepMock/preset_manifest.json", R"JSON({
  "schema_version": 1,
  "id": "Subsystems/Render/Lighting/DeepMock",
  "category": "Subsystems/Render/Lighting",
  "title": "Deep Nested Preset",
  "summary": "Validates arbitrary nesting depth discovery",
  "overridden_modules": ["Render/Lighting/light_studio_config.json"]
})JSON" );
		writeTextFile( mockRoot /
						   "Subsystems/Render/Lighting/DeepMock/Render/Lighting/light_studio_config.json",
					   R"JSON({
  "schema_version": 1,
  "default_ambient_nits": 4.25
})JSON" );

		auto disc = PresetLibrary::discover( mockRoot );
		expect( static_cast<bool>( disc ) && disc.value().size() == 3u,
				"recursive discover must find depth 2, 3, and 4 presets cleanly" );

		ConfigRegistry nestedReg{};
		loadRequiredEngineConfig<engine::core::AllCoreRuntimeConfig>( nestedReg, "Core/AllCoreRuntime" );
		loadRequiredEngineConfig<engine::camera::PhysicalLensConfig>( nestedReg, "Camera/PhysicalLens" );
		loadRequiredEngineConfig<engine::render::lighting::LightStudioConfig>( nestedReg,
																			   "Render/Lighting/LightStudio" );

		auto stackRes = PresetLibrary::applyStack( nestedReg, {
																  "Performance/Fast",
																  "Subsystems/Camera/AnamorphicMock",
																  "Subsystems/Render/Lighting/DeepMock",
															  } );
		expect( static_cast<bool>( stackRes ) && stackRes.value() == 3u,
				"unified applyStack across cross-cutting + nested Subsystem presets must succeed" );
		expect( nestedReg.get<engine::core::AllCoreRuntimeConfig>().workerSpinUs == 123u,
				"depth-2 preset override did not apply" );
		expect(
			approx( nestedReg.get<engine::camera::PhysicalLensConfig>().defaultLens.anamorphicSqueeze, 1.8f ),
			"depth-3 Subsystem preset override did not apply" );
		expect(
			approx( nestedReg.get<engine::render::lighting::LightStudioConfig>().defaultAmbientNits, 4.25f ),
			"depth-4 Subsystem preset override did not apply" );
	}

	// Restore real library discovery for negative controls.
	expect( static_cast<bool>( PresetLibrary::discover() ), "re-discovering real presets failed" );

	// 2. Negative control: unknown preset ID fails loudly & preserves previous valid stack!
	{
		ConfigRegistry reg{};
		loadRequiredEngineConfig<engine::camera::PhysicalLensConfig>( reg, "Camera/PhysicalLens" );
		expect( static_cast<bool>( PresetLibrary::apply( reg, "LookDev/StudioPortrait_Softbox_XDR" ) ),
				"initial valid apply must succeed" );
		expect( approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm, 85.0f ),
				"pre-failure focal length must be 85 mm" );

		auto badSingle = PresetLibrary::apply( reg, "LookDev/DoesNotExist_999" );
		expect( !badSingle && badSingle.error().code == ConfigErrorCode::FileNotFound,
				"unknown preset ID to apply() must fail loudly with FileNotFound" );

		auto badStack = PresetLibrary::applyStack( reg, {
															"LookDev/GoldenHour_Cinema_Vision3",
															"Authoring/NonExistentPreset",
														} );
		expect( !badStack && badStack.error().code == ConfigErrorCode::FileNotFound,
				"unknown preset ID inside applyStack() must fail loudly with FileNotFound" );
		expect( approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm, 85.0f ),
				"failed applyStack must not partially mutate existing ConfigRegistry state" );

		auto badDesc = PresetLibrary::describe( "NoSuch/Preset" );
		expect( !badDesc && badDesc.error().code == ConfigErrorCode::FileNotFound,
				"describe() on unknown preset must fail with FileNotFound" );
	}

	// 3. Negative control: misspelled key fails BOTH auditDirectorySchema AND ConfigRegistry strict load!
	{
		const std::filesystem::path badKeyPreset = tempRoot / "bad_key_preset";
		writeTextFile( badKeyPreset / "Camera/physical_lens_config.json", R"JSON({
  "schema_version": 1,
  "optics": {
    "focal_lenght_mm": 50.0
  }
})JSON" );
		auto auditRes = PresetLibrary::auditDirectorySchema( badKeyPreset, baseEngineConfigDir );
		expect( !auditRes && auditRes.error().code == ConfigErrorCode::UnknownKey &&
					auditRes.error().keyPath == "optics.focal_lenght_mm",
				"misspelled key must fail auditDirectorySchema with UnknownKey and exact keyPath" );

		ConfigRegistry strictReg{};
		strictReg.addOverrideSearchRoot( badKeyPreset );
		auto loadRes = engine::camera::PhysicalLensConfig::loadDefaultConfig( strictReg );
		expect( !loadRes && loadRes.error().code == ConfigErrorCode::UnknownKey,
				"misspelled key must also fail ConfigRegistry strict load with UnknownKey" );
	}

	// 4. Negative control: type mismatch (float on integer field) fails auditDirectorySchema!
	{
		const std::filesystem::path badTypePreset = tempRoot / "bad_type_preset";
		writeTextFile( badTypePreset / "Rigging/Frontier/gpu_skinning_and_micro_deform_config.json", R"JSON({
  "schema_version": 1,
  "max_bones": 1024.5
})JSON" );
		auto auditRes = PresetLibrary::auditDirectorySchema( badTypePreset, baseEngineConfigDir );
		expect( !auditRes && auditRes.error().code == ConfigErrorCode::TypeMismatch,
				"float on int field must fail auditDirectorySchema with TypeMismatch" );
	}

	// 5. Negative control: schema_version mismatch fails auditDirectorySchema!
	{
		const std::filesystem::path badVerPreset = tempRoot / "bad_ver_preset";
		writeTextFile( badVerPreset / "Core/all_core_runtime_config.json", R"JSON({
  "schema_version": 99,
  "worker_spin_us": 100
})JSON" );
		auto auditRes = PresetLibrary::auditDirectorySchema( badVerPreset, baseEngineConfigDir );
		expect( !auditRes && auditRes.error().code == ConfigErrorCode::SchemaVersionMismatch,
				"wrong schema_version must fail auditDirectorySchema with SchemaVersionMismatch" );
	}

	// 6. Negative control: overlay targeting non-existent module fails auditDirectorySchema!
	{
		const std::filesystem::path badModPreset = tempRoot / "bad_mod_preset";
		writeTextFile( badModPreset / "Imaginary/nonexistent_module_config.json", R"JSON({
  "schema_version": 1,
  "foo": 1
})JSON" );
		auto auditRes = PresetLibrary::auditDirectorySchema( badModPreset, baseEngineConfigDir );
		expect( !auditRes && auditRes.error().code == ConfigErrorCode::FileNotFound,
				"overlay without matching Engine/Config base file must fail with FileNotFound" );
	}

	// 7. Negative control: out-of-range value triggers transactional rollback across ALL loaded slots!
	{
		const std::filesystem::path rollbackTree = tempRoot / "rollback_tree";
		writeTextFile( rollbackTree / "Good/Base/preset_manifest.json", R"JSON({
  "schema_version": 1,
  "id": "Good/Base",
  "category": "Good",
  "title": "Good Base",
  "summary": "Valid baseline",
  "recommended_stack_layer": 1,
  "tags": ["good"],
  "target_hardware": "Any",
  "memory_budget_note": "N/A",
  "frame_budget_note": "N/A",
  "overridden_modules": ["Core/all_core_runtime_config.json", "Camera/physical_lens_config.json"]
})JSON" );
		writeTextFile( rollbackTree / "Good/Base/Core/all_core_runtime_config.json",
					   R"JSON({"schema_version": 1, "worker_spin_us": 333})JSON" );
		writeTextFile( rollbackTree / "Good/Base/Camera/physical_lens_config.json",
					   R"JSON({"schema_version": 1, "optics": {"focal_length_mm": 55.0}})JSON" );

		writeTextFile( rollbackTree / "Bad/OutOfRange/preset_manifest.json", R"JSON({
  "schema_version": 1,
  "id": "Bad/OutOfRange",
  "category": "Bad",
  "title": "Bad Range",
  "summary": "Valid spin_us + out-of-range f-stop",
  "recommended_stack_layer": 2,
  "tags": ["bad"],
  "target_hardware": "Any",
  "memory_budget_note": "N/A",
  "frame_budget_note": "N/A",
  "overridden_modules": ["Core/all_core_runtime_config.json", "Camera/physical_lens_config.json"]
})JSON" );
		writeTextFile( rollbackTree / "Bad/OutOfRange/Core/all_core_runtime_config.json",
					   R"JSON({"schema_version": 1, "worker_spin_us": 999})JSON" );
		writeTextFile( rollbackTree / "Bad/OutOfRange/Camera/physical_lens_config.json",
					   R"JSON({"schema_version": 1, "optics": {"aperture_fstop": 999.0}})JSON" );

		expect( static_cast<bool>( PresetLibrary::discover( rollbackTree ) ),
				"discover on rollback test tree must succeed" );

		ConfigRegistry reg{};
		loadRequiredEngineConfig<engine::core::AllCoreRuntimeConfig>( reg, "Core/AllCoreRuntime" );
		loadRequiredEngineConfig<engine::camera::PhysicalLensConfig>( reg, "Camera/PhysicalLens" );

		expect( static_cast<bool>( PresetLibrary::apply( reg, "Good/Base" ) ), "Good/Base must apply cleanly" );
		expect( reg.get<engine::core::AllCoreRuntimeConfig>().workerSpinUs == 333u &&
					approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm, 55.0f ),
				"Good/Base values must be live before rollback test" );

		auto failedStack = PresetLibrary::applyStack( reg, { "Good/Base", "Bad/OutOfRange" } );
		expect( !failedStack && failedStack.error().code == ConfigErrorCode::RangeViolation,
				"Bad/OutOfRange must fail loudly with RangeViolation" );
		// Even though Core/all_core_runtime_config.json in Bad/OutOfRange was valid (999),
		// transactional rollback MUST restore workerSpinUs back to 333!
		expect( reg.get<engine::core::AllCoreRuntimeConfig>().workerSpinUs == 333u &&
					approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm, 55.0f ),
				"transactional rollback must restore ALL previously reloaded slots to pre-stack values" );
	}

	// 8. Negative control: duplicate preset IDs fail discover() loudly!
	{
		const std::filesystem::path dupTree = tempRoot / "dup_tree";
		constexpr std::string_view dupManifest = R"JSON({
  "schema_version": 1,
  "id": "Dup/SameId",
  "category": "Dup",
  "title": "Dup",
  "summary": "Duplicate ID test",
  "overridden_modules": ["Core/all_core_runtime_config.json"]
})JSON";
		writeTextFile( dupTree / "A/preset_manifest.json", dupManifest );
		writeTextFile( dupTree / "B/preset_manifest.json", dupManifest );
		auto dupRes = PresetLibrary::discover( dupTree );
		expect( !dupRes && dupRes.error().code == ConfigErrorCode::ParseError,
				"duplicate preset id across two directories must fail discover() loudly" );
	}

	// 9. Negative control: strict manifest parser rejects unknown keys!
	{
		const std::filesystem::path badManifest = tempRoot / "bad_strict_manifest.json";
		writeTextFile( badManifest, R"JSON({
  "schema_version": 1,
  "id": "Test/Bad",
  "category": "Test",
  "title": "Bad",
  "summary": "Has unknown key",
  "recommended_stack_layer": 1,
  "tags": ["bad"],
  "target_hardware": "Any",
  "memory_budget_note": "N/A",
  "frame_budget_note": "N/A",
  "overridden_modules": ["Core/all_core_runtime_config.json"],
  "rogue_extra_key": 42
})JSON" );
		auto res = PresetLibrary::parseManifestFile( badManifest, /*strictSchema=*/true );
		expect( !res && res.error().code == ConfigErrorCode::UnknownKey,
				"strict manifest parser must reject unknown keys" );
	}
}

} // namespace

int main() {
	TempDirGuard tempDir( "suite" );
	testMirroredPresetLibraryConfig();
	testDiscoveryMetadataAndSchemaAudit();
	testAll20PresetsAgainstAll86LiveLoaders();
	testMultiLayerStackingAndPrecedence();
	testRecursiveNestedDiscoveryAndNegativeControls( tempDir.path );
	std::printf( "PresetLibraryTest: ALL PASSED (20 curated presets, 86 live engine config schemas, "
				 "6 multi-layer stacks, CLI ORRA_CONFIG_OVERRIDES, recursive depth-4 discovery & "
				 "transactional rollback negative controls)\n" );
	return 0;
}
