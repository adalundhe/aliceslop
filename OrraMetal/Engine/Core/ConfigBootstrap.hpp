#pragma once

#include "Engine/Core/Config.hpp"

#include <concepts>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

// ============================================================================
// Forward Declarations for All Settled Engine Config Schemas
// Keeps ConfigBootstrap.hpp ultra-lightweight: callers only include the
// specific subsystem headers they actually use!
// ============================================================================
namespace engine::ai {
struct AiArenaHarnessConfig;
struct ArchetypeBuilderConfig;
struct CrowdSteeringConfig;
struct EnvironmentalAffordancesConfig;
struct InfluenceMapConfig;
struct PacingAndResponseConfig;
struct PerceptionConfig;
struct SmartObjectsConfig;
struct SocialMemoryConfig;
struct SquadDirectorConfig;
struct TacticalLookaheadConfig;
struct TacticalQueryConfig;
struct TinyNeuralAiConfig;
struct UtilityAdaptiveAiConfig;
} // namespace engine::ai

namespace engine::ai::crowds {
struct CrowdsSwarmsAndMultiModalNavConfig;
} // namespace engine::ai::crowds

namespace engine::ai::htn {
struct TraceConfig;
struct WorldStateConfig;
} // namespace engine::ai::htn

namespace engine::ai::senses {
struct HearingSenseConfig;
struct SensoryCommonConfig;
struct SensoryCortexConfig;
struct SightSenseConfig;
struct SmellSenseConfig;
struct TasteSenseConfig;
struct TouchSenseConfig;
} // namespace engine::ai::senses

namespace engine::animation {
struct AnimationRuntimeConfig;
} // namespace engine::animation

namespace engine::animation::frontier {
struct AnimGraphCompilerConfig;
struct CrowdAnimBatcherConfig;
struct LearnedMotionMatchingConfig;
struct LocomotionWarpingConfig;
struct ProceduralAnimationModifiersConfig;
struct SyncedInteractionWarpConfig;
} // namespace engine::animation::frontier

namespace engine::api {
struct AiAndGameplayStudioConfig;
struct AudioStudioConfig;
struct CharacterMotionAndBioStudioConfig;
struct CoreAndStreamingStudioConfig;
struct OrraEngineConfig;
struct PhysicsStudioConfig;
struct VisualsAndMaterialsStudioConfig;
} // namespace engine::api

namespace engine::audio {
struct AcousticPropagationConfig;
struct AudioDspGraphConfig;
struct AudioStreamDecoderConfig;
struct DynamicMixAndMusicConfig;
struct HrtfAmbisonicsConfig;
struct ProceduralFoleyConfig;
struct SpatialAudioEngineConfig;
} // namespace engine::audio

namespace engine::audio::frontier {
struct GenerativeMusicLipSyncAndMediumAudioConfig;
struct HardwareRtAcousticsConfig;
struct PartitionedConvolutionAndVocalSynthConfig;
} // namespace engine::audio::frontier

namespace engine::build {
struct OrraDagConfig;
} // namespace engine::build

namespace engine::camera {
struct CameraDirectorConfig;
struct OpticalFiltersAndFilmConfig;
struct PhysicalLensConfig;
} // namespace engine::camera

namespace engine::camera::frontier {
struct GenreCamerasAndFrontierCinematicsConfig;
} // namespace engine::camera::frontier

namespace engine::camera::tracks {
struct CameraTrackAutomationConfig;
} // namespace engine::camera::tracks

namespace engine::cinematics {
struct SequencerConfig;
} // namespace engine::cinematics

namespace engine::color {
struct ColorManagementConfig;
struct HdrDisplayAndGradingConfig;
struct SpectralEngineConfig;
} // namespace engine::color

namespace engine::combat {
struct ActionTimelineConfig;
struct CombatInspectorConfig;
struct DamageModelConfig;
struct PartBreakSystemConfig;
struct PostureAndClashConfig;
} // namespace engine::combat

namespace engine::combat::ballistics {
struct BallisticsAndFirearmsConfig;
struct ExplosionsAndFragmentationConfig;
} // namespace engine::combat::ballistics

namespace engine::cooker {
struct AssetCookerConfig;
struct AssetValidatorConfig;
} // namespace engine::cooker

namespace engine::core {
struct AllCoreRuntimeConfig;
struct EngineConfig;
struct MemoryConfig;
struct PresetLibraryConfig;
struct SceneConfig;
struct SpatialRingConfig;
} // namespace engine::core

namespace engine::core::automation {
struct UniversalAutomationDirectorConfig;
} // namespace engine::core::automation

namespace engine::core::extensibility {
struct CrossPlatformI18nReflectionAndScriptingConfig;
} // namespace engine::core::extensibility

namespace engine::core::fields {
struct PhysicalFieldBusConfig;
} // namespace engine::core::fields

namespace engine::ecs {
struct EntityConfig;
} // namespace engine::ecs

namespace engine::events {
struct EventBusConfig;
} // namespace engine::events

namespace engine::gameplay {
struct AbilitySystemConfig;
struct GameplayFrameworkConfig;
} // namespace engine::gameplay

namespace engine::gameplay::systems {
struct BroadGameplaySystemsConfig;
} // namespace engine::gameplay::systems

namespace engine::geometry {
struct ColliderFitterConfig;
struct MeshProcessorConfig;
} // namespace engine::geometry

namespace engine::geometry::procedural {
struct RuntimeProceduralGeometryConfig;
} // namespace engine::geometry::procedural

namespace engine::graph {
struct BlendConfig;
struct SpringConfig;
} // namespace engine::graph

namespace engine::graph::frontier {
struct NodeGraphDebuggerAndGpuBackendConfig;
} // namespace engine::graph::frontier

namespace engine::input {
struct InputActionSystemConfig;
} // namespace engine::input

namespace engine::input::frontier {
struct AdaptiveHapticsAndSubframeInputConfig;
} // namespace engine::input::frontier

namespace engine::jobs {
struct JobsConfig;
} // namespace engine::jobs

namespace engine::materials {
struct MaterialTraitsConfig;
struct SubstrateMaterialConfig;
struct WeatheringFieldConfig;
} // namespace engine::materials

namespace engine::materials::exotic {
struct ExoticMaterialsAndSpecialtyColorConfig;
} // namespace engine::materials::exotic

namespace engine::materials::frontier {
struct InverseBrdfFitterConfig;
struct ProceduralMicrostructureConfig;
struct StratifiedInteriorConfig;
struct ThermomechanicalPhaseConfig;
} // namespace engine::materials::frontier

namespace engine::navigation {
struct DynamicNavMeshConfig;
} // namespace engine::navigation

namespace engine::navigation::frontier {
struct MovingPlatformAndFlowFieldConfig;
struct MultiRadiusHpaNavConfig;
struct VolumetricNavOctreeConfig;
} // namespace engine::navigation::frontier

namespace engine::netsync {
struct DeterministicNetSyncConfig;
} // namespace engine::netsync

namespace engine::network::frontier {
struct EncryptedDeltaReplicationConfig;
struct RollbackNetcodeCloudAndPortalStreamingConfig;
} // namespace engine::network::frontier

namespace engine::persistence {
struct SaveReplaySystemConfig;
} // namespace engine::persistence

namespace engine::persistence::frontier {
struct AtomicSaveJournalConfig;
struct LongReplayDesyncBisectorConfig;
struct StreamingWorldDeltaStoreConfig;
} // namespace engine::persistence::frontier

namespace engine::physics::collision {
struct GjkEpaConfig;
struct Qbvh4Config;
} // namespace engine::physics::collision

namespace engine::physics::deformation {
struct DeformationFieldConfig;
} // namespace engine::physics::deformation

namespace engine::physics::deformation::multiscale {
struct DecayAndAgingDeformationConfig;
struct NestedDeformationClipmapConfig;
struct SurfaceDentGougeConfig;
} // namespace engine::physics::deformation::multiscale

namespace engine::physics::fields {
struct CosseratRopesAndElectromagnetismConfig;
} // namespace engine::physics::fields

namespace engine::physics::fluids {
struct FluidGasComputeConfig;
} // namespace engine::physics::fluids

namespace engine::physics::fluids::frontier {
struct ApicFlipLiquidConfig;
struct OceanSpectrumCouplerConfig;
struct SparseFluidVdbConfig;
struct SurfaceLiquidFieldConfig;
} // namespace engine::physics::fluids::frontier

namespace engine::physics::frontier {
struct AeroVortexFieldConfig;
struct CompressibleBlastFieldConfig;
struct MpmContinuumConfig;
struct XpbdSoftBodyClothConfig;
} // namespace engine::physics::frontier

namespace engine::physics::ik {
struct TerrainIkConfig;
} // namespace engine::physics::ik

namespace engine::physics::ragdoll {
struct ArticulatedRagdollConfig;
} // namespace engine::physics::ragdoll

namespace engine::physics::ragdoll::frontier {
struct AnatomicalRagdollConstraintsConfig;
struct EuphoriaBalanceControllerConfig;
struct PoseMatchedGetUpAndCrowdConfig;
} // namespace engine::physics::ragdoll::frontier

namespace engine::physics::rigid {
struct JointsConfig;
struct ParallelSolverConfig;
} // namespace engine::physics::rigid

namespace engine::physics::rigid::frontier {
struct FeatherstoneArticulationConfig;
struct MeshSdfBuoyancyColliderConfig;
struct TgsSoftCcdSolverConfig;
} // namespace engine::physics::rigid::frontier

namespace engine::physics::thermo {
struct CondensationConfig;
struct LiquidPropertiesConfig;
struct LiquidSpeciesConfig;
} // namespace engine::physics::thermo

namespace engine::physics::vehicles {
struct VehicleAndMachineryDynamicsConfig;
} // namespace engine::physics::vehicles

namespace engine::remote {
struct ServerConfig;
} // namespace engine::remote

namespace engine::render {
struct EngineFrameRendererConfig;
struct FramePacerConfig;
struct FrameSyncRingConfig;
} // namespace engine::render

namespace engine::render::graph {
struct RenderGraphConfig;
} // namespace engine::render::graph

namespace engine::render::lighting {
struct AreaIesGoboLightsConfig;
struct LightStudioConfig;
struct PhysicalSkyAtmosphereConfig;
struct RadianceCascadesConfig;
struct RestirGiConfig;
struct SoftCachedShadowsConfig;
struct SpectralCausticsConfig;
} // namespace engine::render::lighting

namespace engine::render::lighting::tracks {
struct LightingTrackAndAutomationConfig;
} // namespace engine::render::lighting::tracks

namespace engine::render::modes {
struct Stylized2DPortalXrSensorConfig;
} // namespace engine::render::modes

namespace engine::render::neural {
struct NeuralRadianceCacheConfig;
struct NeuralTextureCompressionConfig;
} // namespace engine::render::neural

namespace engine::render::pbr {
struct ClusteredPbrConfig;
} // namespace engine::render::pbr

namespace engine::render::post {
struct PostProcessConfig;
} // namespace engine::render::post

namespace engine::render::taa {
struct CheckerboardTaaConfig;
} // namespace engine::render::taa

namespace engine::render::vfx {
struct VolumetricBeamsAndFluidDecalsConfig;
} // namespace engine::render::vfx

namespace engine::render::visibility {
struct GpuVisibilityConfig;
} // namespace engine::render::visibility

namespace engine::render::visuals {
struct AaaShadingModelsConfig;
struct GtaoAndTemporalVisualsConfig;
struct HybridReflectionsConfig;
} // namespace engine::render::visuals

namespace engine::render::wave_optics {
struct GlintPolarizedVrsConfig;
} // namespace engine::render::wave_optics

namespace engine::rigging {
struct ControlRigConfig;
struct FullBodyIKConfig;
struct RbfCorrectivesConfig;
struct RetargeterConfig;
} // namespace engine::rigging

namespace engine::rigging::creatures {
struct NonHumanoidRiggingAndAnimConfig;
} // namespace engine::rigging::creatures

namespace engine::rigging::frontier {
struct AnatomicalSkeletonRigConfig;
struct AutoRigBuilderConfig;
struct FacialRigSystemConfig;
struct GpuSkinningAndMicroDeformConfig;
struct NeuralTissueDeformerConfig;
struct PoweredAnimationRigConfig;
} // namespace engine::rigging::frontier

namespace engine::streaming {
struct ResourceStreamEngineConfig;
struct ShaderStreamerConfig;
struct TextureStreamPoolConfig;
struct ViewDependentStreamerConfig;
} // namespace engine::streaming

namespace engine::telemetry {
struct ConsoleConfig;
struct DebugDrawConfig;
struct ProfilerConfig;
} // namespace engine::telemetry

namespace engine::tick {
struct SystemSchedulerConfig;
} // namespace engine::tick

namespace engine::tools {
struct CharacterWorkbenchConfig;
} // namespace engine::tools

namespace engine::tools::frontier {
struct MultiDomainGraphsOpenAssetsAndTelemetryConfig;
} // namespace engine::tools::frontier

namespace engine::tools::modeling {
struct AnatomicalWireframeStudioConfig;
struct AnimationModelingGraphConfig;
} // namespace engine::tools::modeling

namespace engine::ui {
struct UiEngineConfig;
} // namespace engine::ui

namespace engine::ui::frontier {
struct AccessibilityHapticsInputAndDiegeticUiConfig;
struct VectorSdfAndBidiUiConfig;
} // namespace engine::ui::frontier

namespace engine::vfx {
struct GpuVfxConfig;
} // namespace engine::vfx

namespace engine::vfx::frontier {
struct CoupledOitGpuVfxConfig;
} // namespace engine::vfx::frontier

namespace engine::world {
struct ClusterLodDagConfig;
struct WorldPartitionConfig;
} // namespace engine::world

namespace engine::world::architecture {
struct LoadBearingArchitectureConfig;
} // namespace engine::world::architecture

namespace engine::world::clouds {
struct NubisCloudConfig;
} // namespace engine::world::clouds

namespace engine::world::destruction {
struct DestructionSystemConfig;
} // namespace engine::world::destruction

namespace engine::world::gi {
struct VoxelIrradianceConfig;
} // namespace engine::world::gi

namespace engine::world::placement {
struct ProceduralPlacementConfig;
} // namespace engine::world::placement

namespace engine::world::planetary {
struct PlanetaryAndLivingEcologyConfig;
} // namespace engine::world::planetary

namespace engine::world::terrain {
struct TerrainClipmapConfig;
} // namespace engine::world::terrain

namespace engine::world::terrain::volumetric {
struct TerrainSvtAndErosionConfig;
struct VolumetricTerrainSdfConfig;
} // namespace engine::world::terrain::volumetric

// ============================================================================
// Universal Config Bootstrap Traits & 1-Line Loader API (`engine::core`)
// ============================================================================
namespace engine::core {

template <class T> struct ConfigSchemaTraits {
	static constexpr bool kRegistered = false;
	static constexpr std::string_view kModulePath{};
};

#define ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ConfigType, ModulePathLiteral )                                    \
	template <> struct ConfigSchemaTraits<ConfigType> {                                                        \
		static constexpr bool kRegistered = true;                                                              \
		static constexpr std::string_view kModulePath = ModulePathLiteral;                                     \
	};

// AI & Senses
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::AiArenaHarnessConfig, "AI/AiArenaHarness" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::ArchetypeBuilderConfig, "AI/ArchetypeBuilder" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::CrowdSteeringConfig, "AI/CrowdSteering" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::EnvironmentalAffordancesConfig,
									"AI/EnvironmentalAffordances" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::InfluenceMapConfig, "AI/InfluenceMap" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::PacingAndResponseConfig, "AI/PacingAndResponse" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::PerceptionConfig, "AI/Perception" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::SmartObjectsConfig, "AI/SmartObjects" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::SocialMemoryConfig, "AI/SocialMemory" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::SquadDirectorConfig, "AI/SquadDirector" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::TacticalLookaheadConfig, "AI/TacticalLookahead" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::TacticalQueryConfig, "AI/TacticalQuery" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::TinyNeuralAiConfig, "AI/TinyNeuralAI" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::UtilityAdaptiveAiConfig, "AI/UtilityAdaptiveAI" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::htn::TraceConfig, "AI/HTN/Trace" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::htn::WorldStateConfig, "AI/HTN/WorldState" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::senses::HearingSenseConfig, "AI/Senses/HearingSense" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::senses::SensoryCommonConfig, "AI/Senses/SensoryCommon" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::senses::SensoryCortexConfig, "AI/Senses/SensoryCortex" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::senses::SightSenseConfig, "AI/Senses/SightSense" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::senses::SmellSenseConfig, "AI/Senses/SmellSense" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::senses::TasteSenseConfig, "AI/Senses/TasteSense" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::senses::TouchSenseConfig, "AI/Senses/TouchSense" )

// Animation (Regular & Frontier)
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::animation::AnimationRuntimeConfig, "Animation/AnimationRuntime" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::animation::frontier::AnimGraphCompilerConfig,
									"Animation/Frontier/AnimGraphCompiler" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::animation::frontier::CrowdAnimBatcherConfig,
									"Animation/Frontier/CrowdAnimBatcher" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::animation::frontier::LearnedMotionMatchingConfig,
									"Animation/Frontier/LearnedMotionMatching" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::animation::frontier::LocomotionWarpingConfig,
									"Animation/Frontier/LocomotionWarping" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::animation::frontier::ProceduralAnimationModifiersConfig,
									"Animation/Frontier/ProceduralAnimationModifiers" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::animation::frontier::SyncedInteractionWarpConfig,
									"Animation/Frontier/SyncedInteractionWarp" )

// Unified Engine API Studios
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::api::AiAndGameplayStudioConfig, "API/AiAndGameplayStudio" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::api::AudioStudioConfig, "API/AudioStudio" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::api::CharacterMotionAndBioStudioConfig,
									"API/CharacterMotionAndBioStudio" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::api::CoreAndStreamingStudioConfig, "API/CoreAndStreamingStudio" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::api::OrraEngineConfig, "API/OrraEngine" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::api::PhysicsStudioConfig, "API/PhysicsStudio" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::api::VisualsAndMaterialsStudioConfig,
									"API/VisualsAndMaterialsStudio" )

// Audio (Regular & Frontier)
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::build::OrraDagConfig, "Build/OrraDag" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::audio::AcousticPropagationConfig, "Audio/AcousticPropagation" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::audio::AudioDspGraphConfig, "Audio/AudioDspGraph" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::audio::AudioStreamDecoderConfig, "Audio/AudioStreamDecoder" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::audio::DynamicMixAndMusicConfig, "Audio/DynamicMixAndMusic" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::audio::HrtfAmbisonicsConfig, "Audio/HrtfAmbisonics" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::audio::ProceduralFoleyConfig, "Audio/ProceduralFoley" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::audio::SpatialAudioEngineConfig, "Audio/SpatialAudioEngine" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::audio::frontier::HardwareRtAcousticsConfig,
									"Audio/Frontier/HardwareRtAcoustics" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::audio::frontier::PartitionedConvolutionAndVocalSynthConfig,
									"Audio/Frontier/PartitionedConvolutionAndVocalSynth" )

// Camera, Cinematics & Color
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::camera::CameraDirectorConfig, "Camera/CameraDirector" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::camera::OpticalFiltersAndFilmConfig,
									"Camera/OpticalFiltersAndFilm" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::camera::PhysicalLensConfig, "Camera/PhysicalLens" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::cinematics::SequencerConfig, "Cinematics/Sequencer" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::color::ColorManagementConfig, "Color/ColorManagement" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::color::HdrDisplayAndGradingConfig, "Color/HdrDisplayAndGrading" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::color::SpectralEngineConfig, "Color/SpectralEngine" )

// Combat & Cooker
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::combat::ActionTimelineConfig, "Combat/ActionTimeline" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::combat::CombatInspectorConfig, "Combat/CombatInspector" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::combat::DamageModelConfig, "Combat/DamageModel" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::combat::PartBreakSystemConfig, "Combat/PartBreakSystem" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::combat::PostureAndClashConfig, "Combat/PostureAndClash" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::cooker::AssetCookerConfig, "Cooker/AssetCooker" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::cooker::AssetValidatorConfig, "Cooker/AssetValidator" )

// Core, ECS, Events, Jobs & Scheduler
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::core::AllCoreRuntimeConfig, "Core/AllCoreRuntime" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::core::EngineConfig, "Core/Engine" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::core::MemoryConfig, "Core/Memory" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::core::PresetLibraryConfig, "Core/PresetLibrary" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::core::SceneConfig, "Core/Scene" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::core::SpatialRingConfig, "Core/StaticTileBlob" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ecs::EntityConfig, "Core/Entity" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::events::EventBusConfig, "Core/EventBus" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::jobs::JobsConfig, "Core/Jobs" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::tick::SystemSchedulerConfig, "Core/SystemScheduler" )

// Gameplay, Geometry, Graph & Input
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::gameplay::AbilitySystemConfig, "Gameplay/AbilitySystem" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::gameplay::GameplayFrameworkConfig, "Gameplay/GameplayFramework" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::netsync::DeterministicNetSyncConfig,
									"Gameplay/DeterministicNetSync" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::geometry::ColliderFitterConfig, "Geometry/ColliderFitter" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::geometry::MeshProcessorConfig, "Geometry/MeshProcessor" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::graph::BlendConfig, "Graph/Blend" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::graph::SpringConfig, "Graph/Spring" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::graph::frontier::NodeGraphDebuggerAndGpuBackendConfig,
									"Graph/Frontier/NodeGraphDebuggerAndGpuBackend" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::input::InputActionSystemConfig, "Input/InputActionSystem" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::input::frontier::AdaptiveHapticsAndSubframeInputConfig,
									"Input/Frontier/AdaptiveHapticsAndSubframeInput" )

// Materials (Regular & Frontier)
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::materials::MaterialTraitsConfig, "Materials/MaterialTraits" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::materials::SubstrateMaterialConfig,
									"Materials/SubstrateMaterial" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::materials::WeatheringFieldConfig, "Materials/WeatheringField" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::materials::frontier::InverseBrdfFitterConfig,
									"Materials/Frontier/InverseBrdfFitter" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::materials::frontier::ProceduralMicrostructureConfig,
									"Materials/Frontier/ProceduralMicrostructure" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::materials::frontier::StratifiedInteriorConfig,
									"Materials/Frontier/StratifiedInterior" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::materials::frontier::ThermomechanicalPhaseConfig,
									"Materials/Frontier/ThermomechanicalPhase" )

// Navigation, Networking & Persistence
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::navigation::DynamicNavMeshConfig, "Navigation/DynamicNavMesh" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::navigation::frontier::MovingPlatformAndFlowFieldConfig,
									"Navigation/Frontier/MovingPlatformAndFlowField" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::navigation::frontier::MultiRadiusHpaNavConfig,
									"Navigation/Frontier/MultiRadiusHpaNav" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::navigation::frontier::VolumetricNavOctreeConfig,
									"Navigation/Frontier/VolumetricNavOctree" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::network::frontier::EncryptedDeltaReplicationConfig,
									"Network/Frontier/EncryptedDeltaReplication" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::persistence::SaveReplaySystemConfig,
									"Persistence/SaveReplaySystem" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::persistence::frontier::AtomicSaveJournalConfig,
									"Persistence/Frontier/AtomicSaveJournal" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::persistence::frontier::LongReplayDesyncBisectorConfig,
									"Persistence/Frontier/LongReplayDesyncBisector" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::persistence::frontier::StreamingWorldDeltaStoreConfig,
									"Persistence/Frontier/StreamingWorldDeltaStore" )

// Physics (Regular & Frontier)
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::collision::GjkEpaConfig, "Physics/Collision/GjkEpa" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::collision::Qbvh4Config, "Physics/Collision/QBVH4" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::deformation::DeformationFieldConfig,
									"Physics/Deformation/DeformationField" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::deformation::multiscale::NestedDeformationClipmapConfig,
									"Physics/Deformation/MultiScale/NestedDeformationClipmap" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::deformation::multiscale::SurfaceDentGougeConfig,
									"Physics/Deformation/MultiScale/SurfaceDentGouge" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::fluids::FluidGasComputeConfig,
									"Physics/Fluids/FluidGasCompute" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::fluids::frontier::ApicFlipLiquidConfig,
									"Physics/Fluids/Frontier/ApicFlipLiquid" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::fluids::frontier::OceanSpectrumCouplerConfig,
									"Physics/Fluids/Frontier/OceanSpectrumCoupler" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::fluids::frontier::SparseFluidVdbConfig,
									"Physics/Fluids/Frontier/SparseFluidVdb" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::frontier::AeroVortexFieldConfig,
									"Physics/Frontier/AeroVortexField" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::frontier::MpmContinuumConfig,
									"Physics/Frontier/MpmContinuum" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::frontier::XpbdSoftBodyClothConfig,
									"Physics/Frontier/XpbdSoftBodyCloth" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::ik::TerrainIkConfig, "Physics/IK/TerrainIK" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::ragdoll::ArticulatedRagdollConfig,
									"Physics/Ragdoll/ArticulatedRagdoll" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::ragdoll::frontier::AnatomicalRagdollConstraintsConfig,
									"Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::ragdoll::frontier::EuphoriaBalanceControllerConfig,
									"Physics/Ragdoll/Frontier/EuphoriaBalanceController" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::ragdoll::frontier::PoseMatchedGetUpAndCrowdConfig,
									"Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::rigid::JointsConfig, "Physics/Rigid/Joints" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::rigid::ParallelSolverConfig,
									"Physics/Rigid/ParallelSolver" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::rigid::frontier::FeatherstoneArticulationConfig,
									"Physics/Rigid/Frontier/FeatherstoneArticulation" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::rigid::frontier::MeshSdfBuoyancyColliderConfig,
									"Physics/Rigid/Frontier/MeshSdfBuoyancyCollider" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::rigid::frontier::TgsSoftCcdSolverConfig,
									"Physics/Rigid/Frontier/TgsSoftCcdSolver" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::thermo::CondensationConfig,
									"Physics/Thermo/Condensation" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::thermo::LiquidPropertiesConfig,
									"Physics/Thermo/LiquidProperties" )

// Remote & Rendering
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::remote::ServerConfig, "Remote/Server" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::EngineFrameRendererConfig, "Render/EngineFrameRenderer" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::FramePacerConfig, "Render/FramePacer" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::FrameSyncRingConfig, "Render/FrameSyncRing" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::graph::RenderGraphConfig, "Render/Graph/RenderGraph" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::lighting::AreaIesGoboLightsConfig,
									"Render/Lighting/AreaIesGoboLights" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::lighting::LightStudioConfig,
									"Render/Lighting/LightStudio" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::lighting::PhysicalSkyAtmosphereConfig,
									"Render/Lighting/PhysicalSkyAtmosphere" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::lighting::RadianceCascadesConfig,
									"Render/Lighting/RadianceCascades" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::lighting::RestirGiConfig, "Render/Lighting/RestirGi" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::lighting::SoftCachedShadowsConfig,
									"Render/Lighting/SoftCachedShadows" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::lighting::SpectralCausticsConfig,
									"Render/Lighting/SpectralCaustics" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::neural::NeuralRadianceCacheConfig,
									"Render/Neural/NeuralRadianceCache" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::neural::NeuralTextureCompressionConfig,
									"Render/Neural/NeuralTextureCompression" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::pbr::ClusteredPbrConfig, "Render/PBR/ClusteredPBR" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::post::PostProcessConfig,
									"Render/PostProcess/PostProcess" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::taa::CheckerboardTaaConfig, "Render/TAA/CheckerboardTAA" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::visibility::GpuVisibilityConfig,
									"Render/Visibility/GpuVisibility" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::visuals::AaaShadingModelsConfig,
									"Render/Visuals/AaaShadingModels" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::visuals::GtaoAndTemporalVisualsConfig,
									"Render/Visuals/GtaoAndTemporalVisuals" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::visuals::HybridReflectionsConfig,
									"Render/Visuals/HybridReflections" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::wave_optics::GlintPolarizedVrsConfig,
									"Render/WaveOptics/GlintPolarizedVrs" )

// Rigging, Streaming, Telemetry, Tools, UI, VFX & World
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::rigging::ControlRigConfig, "Rigging/ControlRig" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::rigging::FullBodyIKConfig, "Rigging/FullBodyIK" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::rigging::RbfCorrectivesConfig, "Rigging/RbfCorrectives" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::rigging::RetargeterConfig, "Rigging/Retargeter" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::rigging::frontier::AnatomicalSkeletonRigConfig,
									"Rigging/Frontier/AnatomicalSkeletonRig" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::rigging::frontier::AutoRigBuilderConfig,
									"Rigging/Frontier/AutoRigBuilder" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::rigging::frontier::FacialRigSystemConfig,
									"Rigging/Frontier/FacialRigSystem" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::rigging::frontier::GpuSkinningAndMicroDeformConfig,
									"Rigging/Frontier/GpuSkinningAndMicroDeform" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::rigging::frontier::NeuralTissueDeformerConfig,
									"Rigging/Frontier/NeuralTissueDeformer" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::rigging::frontier::PoweredAnimationRigConfig,
									"Rigging/Frontier/PoweredAnimationRig" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::streaming::ResourceStreamEngineConfig,
									"Streaming/ResourceStreamEngine" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::streaming::ShaderStreamerConfig,
									"Streaming/ShaderPipelineStreamer" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::streaming::TextureStreamPoolConfig,
									"Streaming/TextureStreamPool" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::streaming::ViewDependentStreamerConfig,
									"Streaming/ViewDependentStreamer" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::telemetry::ConsoleConfig, "Telemetry/Console" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::telemetry::DebugDrawConfig, "Telemetry/DebugDraw" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::telemetry::ProfilerConfig, "Telemetry/Profiler" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::tools::CharacterWorkbenchConfig, "Tools/CharacterWorkbench" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::tools::modeling::AnatomicalWireframeStudioConfig,
									"Tools/AnatomicalWireframeStudio" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::tools::modeling::AnimationModelingGraphConfig,
									"Tools/AnimationModelingGraph" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ui::UiEngineConfig, "UI/UiEngine" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ui::frontier::VectorSdfAndBidiUiConfig,
									"UI/Frontier/VectorSdfAndBidiUi" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::vfx::GpuVfxConfig, "VFX/GpuVfx" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::vfx::frontier::CoupledOitGpuVfxConfig,
									"VFX/Frontier/CoupledOitGpuVfx" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::world::ClusterLodDagConfig, "World/ClusterLodDag" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::world::WorldPartitionConfig, "World/WorldPartition" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::world::clouds::NubisCloudConfig, "World/Clouds/NubisClouds" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::world::destruction::DestructionSystemConfig,
									"World/Destruction/DestructionSystem" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::world::gi::VoxelIrradianceConfig, "World/GI/VoxelIrradiance" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::world::placement::ProceduralPlacementConfig,
									"World/Placement/ProceduralPlacement" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::world::terrain::TerrainClipmapConfig,
									"World/Terrain/TerrainClipmap" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::world::terrain::volumetric::TerrainSvtAndErosionConfig,
									"World/Terrain/Volumetric/TerrainSvtAndErosion" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::world::terrain::volumetric::VolumetricTerrainSdfConfig,
									"World/Terrain/Volumetric/VolumetricTerrainSdf" )

// Wave A/B Frontier Physics, Optics, Decay, Ballistics & Track Automation + Breadth Tiers 1-4
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::crowds::CrowdsSwarmsAndMultiModalNavConfig,
									"AI/Crowds/CrowdsSwarmsAndMultiModalNav" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::audio::frontier::GenerativeMusicLipSyncAndMediumAudioConfig,
									"Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::camera::frontier::GenreCamerasAndFrontierCinematicsConfig,
									"Camera/Frontier/GenreCamerasAndFrontierCinematics" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::camera::tracks::CameraTrackAutomationConfig,
									"Camera/TracksAndFollow/CameraTrackAutomation" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::combat::ballistics::BallisticsAndFirearmsConfig,
									"Combat/Ballistics/BallisticsAndFirearms" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::combat::ballistics::ExplosionsAndFragmentationConfig,
									"Combat/Ballistics/ExplosionsAndFragmentation" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::core::automation::UniversalAutomationDirectorConfig,
									"Core/Automation/UniversalAutomationDirector" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS(
	::engine::core::extensibility::CrossPlatformI18nReflectionAndScriptingConfig,
	"Core/Extensibility/CrossPlatformI18nReflectionAndScripting" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::core::fields::PhysicalFieldBusConfig, "Core/PhysicalFieldBus" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::gameplay::systems::BroadGameplaySystemsConfig,
									"Gameplay/Systems/BroadGameplaySystems" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::geometry::procedural::RuntimeProceduralGeometryConfig,
									"Geometry/RuntimeProceduralGeometry" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::materials::exotic::ExoticMaterialsAndSpecialtyColorConfig,
									"Materials/Exotic/ExoticMaterialsAndSpecialtyColor" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::network::frontier::RollbackNetcodeCloudAndPortalStreamingConfig,
									"Network/Frontier/RollbackNetcodeCloudAndPortalStreaming" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::deformation::multiscale::DecayAndAgingDeformationConfig,
									"Physics/Deformation/MultiScale/DecayAndAgingDeformation" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::fields::CosseratRopesAndElectromagnetismConfig,
									"Physics/Fields/CosseratRopesAndElectromagnetism" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::fluids::frontier::SurfaceLiquidFieldConfig,
									"Physics/Fluids/Frontier/SurfaceLiquidField" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::frontier::CompressibleBlastFieldConfig,
									"Physics/Frontier/CompressibleBlastField" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::thermo::LiquidSpeciesConfig,
									"Physics/Thermo/LiquidSpecies" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::physics::vehicles::VehicleAndMachineryDynamicsConfig,
									"Physics/Vehicles/VehicleAndMachineryDynamics" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::lighting::tracks::LightingTrackAndAutomationConfig,
									"Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::modes::Stylized2DPortalXrSensorConfig,
									"Render/Modes/Stylized2DPortalXrSensor" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::render::vfx::VolumetricBeamsAndFluidDecalsConfig,
									"Render/VFX/VolumetricBeamsAndFluidDecals" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::rigging::creatures::NonHumanoidRiggingAndAnimConfig,
									"Rigging/Creatures/NonHumanoidRiggingAndAnim" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::tools::frontier::MultiDomainGraphsOpenAssetsAndTelemetryConfig,
									"Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ui::frontier::AccessibilityHapticsInputAndDiegeticUiConfig,
									"UI/Frontier/AccessibilityHapticsInputAndDiegeticUi" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::world::architecture::LoadBearingArchitectureConfig,
									"World/Architecture/LoadBearingArchitecture" )
ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::world::planetary::PlanetaryAndLivingEcologyConfig,
									"World/Planetary/PlanetaryAndLivingEcology" )

#undef ORRA_REGISTER_CONFIG_SCHEMA_TRAITS

// ============================================================================
// C++20 Concept Dispatch (Automatic Delegation to T::loadDefaultConfig OR Traits)
// ============================================================================
template <class T>
concept HasLoadDefaultConfigPtr = requires( ConfigRegistry& reg ) {
	{ T::loadDefaultConfig( reg ) } -> std::same_as<ConfigResult<const T*>>;
};

template <class T>
concept HasLoadDefaultConfigValue = requires( ConfigRegistry& reg ) {
	{ T::loadDefaultConfig( reg ) } -> std::same_as<ConfigResult<T>>;
};

template <class T>
concept HasRegisteredConfigTraits =
	ConfigSchemaTraits<T>::kRegistered && !ConfigSchemaTraits<T>::kModulePath.empty();

template <class T>
concept BootstrappableConfig =
	ConfigSchema<T> &&
	( HasLoadDefaultConfigPtr<T> || HasLoadDefaultConfigValue<T> || HasRegisteredConfigTraits<T> );

// Zero-copy pointer loader returning the immutable 128-byte aligned POD inside ConfigRegistry.
template <BootstrappableConfig T>
	requires( HasLoadDefaultConfigPtr<T> || HasRegisteredConfigTraits<T> )
[[nodiscard]] inline ConfigResult<const T*> loadConfigPtr( ConfigRegistry& registry ) {
	if constexpr ( HasLoadDefaultConfigPtr<T> ) {
		return T::loadDefaultConfig( registry );
	} else {
		return registry.loadEngine<T>( ConfigSchemaTraits<T>::kModulePath );
	}
}

// Single universal 1-liner: `auto cfg = engine::core::loadConfig<T>(registry);`
// Works identically for BOTH legacy configs (via ConfigSchemaTraits) and modern/frontier
// configs (via T::loadDefaultConfig). Always fails loudly on parse/schema errors.
template <BootstrappableConfig T>
	requires std::copy_constructible<T>
[[nodiscard]] inline ConfigResult<T> loadConfig( ConfigRegistry& registry ) {
	if constexpr ( HasLoadDefaultConfigValue<T> ) {
		return T::loadDefaultConfig( registry );
	} else {
		auto ptrRes = loadConfigPtr<T>( registry );
		if ( !ptrRes ) {
			return configErr<T>( std::move( ptrRes ).error() );
		}
		if ( ptrRes.value() == nullptr ) {
			return configErr<T>( ConfigError{
				ConfigErrorCode::FileNotFound,
				{},
				{},
				0u,
				0u,
				"loadConfigPtr returned null config pointer",
			} );
		}
		return configOk<T>( *ptrRes.value() );
	}
}

// Startup-boundary unwrap helper: loads or throws ConfigException with full file:line:col diagnostics.
template <BootstrappableConfig T>
	requires std::copy_constructible<T>
[[nodiscard]] inline T loadConfigOrThrow( ConfigRegistry& registry ) {
	return requireConfigOrThrow( loadConfig<T>( registry ) );
}

// O(1) lock-free lookup when already loaded; loads lazily on first call.
template <BootstrappableConfig T>
	requires( HasLoadDefaultConfigPtr<T> || HasRegisteredConfigTraits<T> )
[[nodiscard]] inline ConfigResult<const T*> getOrLoadConfigPtr( ConfigRegistry& registry ) {
	if ( const T* existing = registry.tryGet<T>() ) {
		return configOk<const T*>( existing );
	}
	return loadConfigPtr<T>( registry );
}

// Compile-time mirrored module path query for any traits-registered schema.
template <class T>
	requires HasRegisteredConfigTraits<T>
[[nodiscard]] constexpr std::string_view configModulePath() noexcept {
	return ConfigSchemaTraits<T>::kModulePath;
}

// Type-safe programmatic partial-override helper (eliminates string-path typos!).
template <class T>
	requires HasRegisteredConfigTraits<T>
inline void setEngineOverrideJsonFor( ConfigRegistry& registry, std::string jsonPatch ) {
	registry.setEngineOverrideJson( ConfigSchemaTraits<T>::kModulePath, std::move( jsonPatch ) );
}

// Atomic multi-config bundle loader: loads Ts... cleanly and short-circuits on the first error.
namespace detail {

template <size_t I, class TupleT, class... Ts>
[[nodiscard]] inline ConfigResult<engine::fx::Unit> loadBundleStep( ConfigRegistry& registry, TupleT& out ) {
	if constexpr ( I < sizeof...( Ts ) ) {
		using ElemT = std::tuple_element_t<I, TupleT>;
		auto res = loadConfig<ElemT>( registry );
		if ( !res ) {
			return configErr<engine::fx::Unit>( std::move( res ).error() );
		}
		std::get<I>( out ) = std::move( res ).value();
		return loadBundleStep<I + 1u, TupleT, Ts...>( registry, out );
	} else {
		return configOk<engine::fx::Unit>( engine::fx::Unit{} );
	}
}

} // namespace detail

template <BootstrappableConfig... Ts>
	requires( std::default_initializable<Ts> && ... ) && ( std::copy_constructible<Ts> && ... )
[[nodiscard]] inline ConfigResult<std::tuple<Ts...>> loadConfigBundle( ConfigRegistry& registry ) {
	if constexpr ( sizeof...( Ts ) > 1u ) {
		for ( uint32_t attempt = 0u; attempt < 16u; ++attempt ) {
			auto staging = registry.createValidationStaging();
			std::tuple<Ts...> stagedBundle{};
			auto stageSt = detail::loadBundleStep<0u, std::tuple<Ts...>, Ts...>( *staging, stagedBundle );
			if ( !stageSt ) {
				return configErr<std::tuple<Ts...>>( std::move( stageSt ).error() );
			}
			bool staleOverrideRev = false;
			auto commitSt = registry.commitValidatedStaging( *staging, &staleOverrideRev );
			if ( !commitSt ) {
				if ( staleOverrideRev ) {
					continue;
				}
				return configErr<std::tuple<Ts...>>( std::move( commitSt ).error() );
			}
			return configOk<std::tuple<Ts...>>( std::move( stagedBundle ) );
		}
		return configErr<std::tuple<Ts...>>( ConfigError{
			ConfigErrorCode::ConcurrentModification,
			{},
			{},
			0u,
			0u,
			"loadConfigBundle aborted after 16 concurrent override revision conflicts; live slots preserved",
		} );
	} else {
		std::tuple<Ts...> bundle{};
		auto st = detail::loadBundleStep<0u, std::tuple<Ts...>, Ts...>( registry, bundle );
		if ( !st ) {
			return configErr<std::tuple<Ts...>>( std::move( st ).error() );
		}
		return configOk<std::tuple<Ts...>>( std::move( bundle ) );
	}
}

} // namespace engine::core
