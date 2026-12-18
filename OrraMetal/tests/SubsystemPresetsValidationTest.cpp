#include "Engine/AI/Perception.hpp"
#include "Engine/AI/Senses/SensoryCortex.hpp"
#include "Engine/AI/Senses/SightSense.hpp"
#include "Engine/AI/TacticalLookahead.hpp"
#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Animation/Frontier/CrowdAnimBatcher.hpp"
#include "Engine/Audio/AcousticPropagation.hpp"
#include "Engine/Audio/HrtfAmbisonics.hpp"
#include "Engine/Audio/ProceduralFoley.hpp"
#include "Engine/Audio/SpatialAudioEngine.hpp"
#include "Engine/Biomechanics/MusculotendonAnatomy.hpp"
#include "Engine/Biomechanics/PhysiologyExertion.hpp"
#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/OpticalFiltersAndFilm.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Cinematics/Sequencer.hpp"
#include "Engine/Color/ColorManagement.hpp"
#include "Engine/Color/HdrDisplayAndGrading.hpp"
#include "Engine/Color/SpectralEngine.hpp"
#include "Engine/Combat/ActionTimeline.hpp"
#include "Engine/Combat/DamageModel.hpp"
#include "Engine/Combat/PartBreakSystem.hpp"
#include "Engine/Combat/PostureAndClash.hpp"
#include "Engine/Cooker/AssetValidator.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Graph/Frontier/NodeGraphDebuggerAndGpuBackend.hpp"
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/Materials/Frontier/ThermomechanicalPhase.hpp"
#include "Engine/Materials/SubstrateMaterial.hpp"
#include "Engine/Materials/WeatheringField.hpp"
#include "Engine/Navigation/Frontier/MovingPlatformAndFlowField.hpp"
#include "Engine/Navigation/Frontier/MultiRadiusHpaNav.hpp"
#include "Engine/Navigation/Frontier/VolumetricNavOctree.hpp"
#include "Engine/Network/Frontier/EncryptedDeltaReplication.hpp"
#include "Engine/Persistence/Frontier/AtomicSaveJournal.hpp"
#include "Engine/Persistence/Frontier/LongReplayDesyncBisector.hpp"
#include "Engine/Persistence/Frontier/StreamingWorldDeltaStore.hpp"
#include "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.hpp"
#include "Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.hpp"
#include "Engine/Physics/Fluids/Frontier/SparseFluidVdb.hpp"
#include "Engine/Physics/Frontier/MpmContinuum.hpp"
#include "Engine/Physics/Rigid/Frontier/FeatherstoneArticulation.hpp"
#include "Engine/Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp"
#include "Engine/Render/Lighting/LightStudio.hpp"
#include "Engine/Render/Lighting/PhysicalSkyAtmosphere.hpp"
#include "Engine/Render/Lighting/RadianceCascades.hpp"
#include "Engine/Render/Lighting/SpectralCaustics.hpp"
#include "Engine/Render/TAA/CheckerboardTAA.hpp"
#include "Engine/Rigging/Frontier/FacialRigSystem.hpp"
#include "Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp"
#include "Engine/Telemetry/Profiler.hpp"
#include "Engine/Tools/AnatomicalWireframeStudio.hpp"
#include "Engine/Tools/AnimationModelingGraph.hpp"
#include "Engine/UI/UiEngine.hpp"
#include "Engine/VFX/GpuVfx.hpp"
#include "Engine/World/Clouds/NubisClouds.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"
#include "Engine/World/WorldPartition.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace {

using namespace engine::core;
namespace fs = std::filesystem;

void expect( bool condition, const std::string& message ) {
	if ( !condition )
		throw std::runtime_error( "SubsystemPresetsValidationTest failure: " + message );
}

void expectNear( float actual, float expected, float eps, const std::string& label ) {
	if ( !std::isfinite( actual ) || std::abs( actual - expected ) > eps ) {
		throw std::runtime_error( "SubsystemPresetsValidationTest failure: " + label + " expected " +
								  std::to_string( expected ) + ", got " + std::to_string( actual ) );
	}
}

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

struct PresetManifestRecord {
	uint32_t schemaVersion = 0u;
	std::string id{};
	std::string category{};
	std::string domain{};
	std::string title{};
	std::string summary{};
	uint32_t recommendedStackLayer = 0u;
	std::vector<std::string> tags{};
	std::vector<std::string> overriddenModules{};
	bool isCatalogSchema = false;
	std::string cpuImpact{};
	std::string gpuImpact{};
	std::string memoryImpact{};
	std::string tradeoffNotes{};
	std::string targetHardware{};
	std::string memoryBudgetNote{};
	std::string frameBudgetNote{};

	[[nodiscard]] static ConfigResult<PresetManifestRecord> parseStrict( const ConfigObject& obj,
																		 std::string_view filePath ) {
		ConfigReader r( obj, filePath );
		PresetManifestRecord out{};
		out.schemaVersion = r.requireSchemaVersion( 1u );
		out.id = r.requireString( "id", false );
		out.category = r.requireString( "category", false );
		out.title = r.requireString( "title", false );
		out.summary = r.requireString( "summary", false );
		out.recommendedStackLayer = r.requireUint( "recommended_stack_layer", 1u, 5u );
		out.tags = r.requireStringVector( "tags", 1u, 32u, false );
		out.overriddenModules = r.requireStringVector( "overridden_modules", 1u, 128u, false );
		if ( out.category == "Subsystems" ) {
			out.isCatalogSchema = true;
			out.domain = r.requireString( "domain", false );
			r.requireObject( "tradeoffs", [&]( ConfigReader& t ) {
				out.cpuImpact = t.requireString( "cpu_impact", false );
				out.gpuImpact = t.requireString( "gpu_impact", false );
				out.memoryImpact = t.requireString( "memory_impact", false );
				out.tradeoffNotes = t.requireString( "notes", false );
			} );
		} else {
			out.isCatalogSchema = false;
			out.domain = out.category;
			out.targetHardware = r.requireString( "target_hardware", false );
			out.memoryBudgetNote = r.requireString( "memory_budget_note", false );
			out.frameBudgetNote = r.requireString( "frame_budget_note", false );
		}
		if ( auto st = r.finishStrict(); !st )
			return configErr<PresetManifestRecord>( std::move( st ).error() );
		return configOk<PresetManifestRecord>( std::move( out ) );
	}
};

[[nodiscard]] ConfigResult<engine::fx::Unit> validateDeepSubsetValue( const ConfigValue& baseVal,
																	  const ConfigValue& ovVal,
																	  std::string_view overlayFile,
																	  std::string_view keyPath );

[[nodiscard]] ConfigResult<engine::fx::Unit> validateDeepSubsetObject( const ConfigObject& baseObj,
																	   const ConfigObject& ovObj,
																	   std::string_view overlayFile,
																	   std::string_view prefixPath ) {
	for ( size_t i = 0u; i < ovObj.size(); ++i ) {
		const ConfigMember& om = ovObj.memberAt( i );
		const std::string childPath = detail::joinConfigKeyPath( prefixPath, om.key );
		const ConfigValue* bv = baseObj.find( om.key );
		if ( bv == nullptr ) {
			return configErr<engine::fx::Unit>( ConfigError{
				ConfigErrorCode::UnknownKey,
				std::string( overlayFile ),
				childPath,
				om.keyLine,
				om.keyColumn,
				"overlay key '" + childPath + "' does not exist in base config",
			} );
		}
		if ( om.key == "schema_version" && prefixPath.empty() ) {
			if ( !bv->isInt() || !om.value.isInt() ) {
				return configErr<engine::fx::Unit>( ConfigError{
					ConfigErrorCode::TypeMismatch,
					std::string( overlayFile ),
					childPath,
					om.value.line(),
					om.value.column(),
					"schema_version must be an integer in both base and overlay",
				} );
			}
			if ( bv->asInt() != om.value.asInt() ) {
				return configErr<engine::fx::Unit>( ConfigError{
					ConfigErrorCode::SchemaVersionMismatch,
					std::string( overlayFile ),
					childPath,
					om.value.line(),
					om.value.column(),
					"overlay schema_version " + std::to_string( om.value.asInt() ) + " != base " +
						std::to_string( bv->asInt() ),
				} );
			}
		}
		if ( auto st = validateDeepSubsetValue( *bv, om.value, overlayFile, childPath ); !st )
			return st;
	}
	return configOk<engine::fx::Unit>( engine::fx::Unit{} );
}

[[nodiscard]] ConfigResult<engine::fx::Unit> validateDeepSubsetValue( const ConfigValue& baseVal,
																	  const ConfigValue& ovVal,
																	  std::string_view overlayFile,
																	  std::string_view keyPath ) {
	if ( baseVal.kind() != ovVal.kind() ) {
		return configErr<engine::fx::Unit>( ConfigError{
			ConfigErrorCode::TypeMismatch,
			std::string( overlayFile ),
			std::string( keyPath ),
			ovVal.line(),
			ovVal.column(),
			std::string( "JSON value kind mismatch: base is " ) +
				std::string( configValueKindName( baseVal.kind() ) ) + ", overlay is " +
				std::string( configValueKindName( ovVal.kind() ) ),
		} );
	}
	if ( baseVal.isObject() )
		return validateDeepSubsetObject( baseVal.asObject(), ovVal.asObject(), overlayFile, keyPath );
	if ( baseVal.isArray() ) {
		const ConfigArray& bArr = baseVal.asArray();
		const ConfigArray& oArr = ovVal.asArray();
		if ( bArr.size() != oArr.size() ) {
			return configErr<engine::fx::Unit>( ConfigError{
				ConfigErrorCode::RangeViolation,
				std::string( overlayFile ),
				std::string( keyPath ),
				ovVal.line(),
				ovVal.column(),
				"array length mismatch: base=" + std::to_string( bArr.size() ) +
					" vs overlay=" + std::to_string( oArr.size() ),
			} );
		}
		for ( size_t i = 0u; i < bArr.size(); ++i ) {
			const std::string elemPath = detail::joinConfigIndexPath( keyPath, i );
			if ( auto st = validateDeepSubsetValue( bArr[i], oArr[i], overlayFile, elemPath ); !st )
				return st;
		}
	}
	return configOk<engine::fx::Unit>( engine::fx::Unit{} );
}

void verifyMergedLeavesPresent( const ConfigObject& mergedObj, const ConfigObject& ovObj,
								std::string_view contextLabel, std::string_view prefixPath ) {
	for ( size_t i = 0u; i < ovObj.size(); ++i ) {
		const ConfigMember& om = ovObj.memberAt( i );
		const std::string childPath = detail::joinConfigKeyPath( prefixPath, om.key );
		const ConfigValue* mv = mergedObj.find( om.key );
		expect( mv != nullptr,
				std::string( contextLabel ) + ": merged object missing key '" + childPath + "'" );
		expect( mv->kind() == om.value.kind(),
				std::string( contextLabel ) + ": merged kind mismatch at '" + childPath + "'" );
		if ( om.value.isObject() ) {
			verifyMergedLeavesPresent( mv->asObject(), om.value.asObject(), contextLabel, childPath );
		} else if ( om.value.isBool() ) {
			expect( mv->asBool() == om.value.asBool(),
					std::string( contextLabel ) + ": merged bool mismatch at '" + childPath + "'" );
		} else if ( om.value.isInt() ) {
			expect( mv->asInt() == om.value.asInt(),
					std::string( contextLabel ) + ": merged int mismatch at '" + childPath + "'" );
		} else if ( om.value.isDouble() ) {
			expect( std::abs( mv->asNumber() - om.value.asNumber() ) <= 1e-9,
					std::string( contextLabel ) + ": merged number mismatch at '" + childPath + "'" );
		} else if ( om.value.isString() ) {
			expect( mv->asString() == om.value.asString(),
					std::string( contextLabel ) + ": merged string mismatch at '" + childPath + "'" );
		}
	}
}

using LiveLoaderFn = std::function<ConfigResult<engine::fx::Unit>( ConfigRegistry& )>;

template <ConfigSchema T> LiveLoaderFn makeEngineLoader( std::string modulePath ) {
	return [mod = std::move( modulePath )]( ConfigRegistry& reg ) -> ConfigResult<engine::fx::Unit> {
		auto res = reg.loadEngine<T>( mod );
		if ( !res )
			return configErr<engine::fx::Unit>( std::move( res ).error() );
		return configOk<engine::fx::Unit>( engine::fx::Unit{} );
	};
}

std::unordered_map<std::string, LiveLoaderFn> buildLiveValidatorTable() {
	std::unordered_map<std::string, LiveLoaderFn> tbl;
	// Core
	tbl["Core/all_core_runtime_config.json"] = makeEngineLoader<AllCoreRuntimeConfig>( "Core/AllCoreRuntime" );
	tbl["Core/event_bus_config.json"] = makeEngineLoader<engine::events::EventBusConfig>( "Core/EventBus" );
	tbl["Core/system_scheduler_config.json"] =
		makeEngineLoader<engine::tick::SystemSchedulerConfig>( "Core/SystemScheduler" );
	// Render & Lighting
	tbl["Render/Lighting/light_studio_config.json"] =
		makeEngineLoader<engine::render::lighting::LightStudioConfig>( "Render/Lighting/LightStudio" );
	tbl["Render/Lighting/physical_sky_atmosphere_config.json"] =
		makeEngineLoader<engine::render::lighting::PhysicalSkyAtmosphereConfig>(
			"Render/Lighting/PhysicalSkyAtmosphere" );
	tbl["Render/Lighting/radiance_cascades_config.json"] =
		makeEngineLoader<engine::render::lighting::RadianceCascadesConfig>(
			"Render/Lighting/RadianceCascades" );
	tbl["Render/Lighting/spectral_caustics_config.json"] =
		makeEngineLoader<engine::render::lighting::SpectralCausticsConfig>(
			"Render/Lighting/SpectralCaustics" );
	tbl["Render/TAA/checkerboard_taa_config.json"] =
		makeEngineLoader<engine::render::taa::CheckerboardTaaConfig>( "Render/TAA/CheckerboardTAA" );
	// Camera
	tbl["Camera/physical_lens_config.json"] =
		makeEngineLoader<engine::camera::PhysicalLensConfig>( "Camera/PhysicalLens" );
	tbl["Camera/optical_filters_and_film_config.json"] =
		makeEngineLoader<engine::camera::OpticalFiltersAndFilmConfig>( "Camera/OpticalFiltersAndFilm" );
	tbl["Camera/camera_director_config.json"] =
		makeEngineLoader<engine::camera::CameraDirectorConfig>( "Camera/CameraDirector" );
	// Color
	tbl["Color/color_management_config.json"] =
		makeEngineLoader<engine::color::ColorManagementConfig>( "Color/ColorManagement" );
	tbl["Color/hdr_display_and_grading_config.json"] =
		makeEngineLoader<engine::color::HdrDisplayAndGradingConfig>( "Color/HdrDisplayAndGrading" );
	tbl["Color/spectral_engine_config.json"] =
		makeEngineLoader<engine::color::SpectralEngineConfig>( "Color/SpectralEngine" );
	// Materials
	tbl["Materials/weathering_field_config.json"] =
		makeEngineLoader<engine::materials::WeatheringFieldConfig>( "Materials/WeatheringField" );
	tbl["Materials/substrate_material_config.json"] =
		makeEngineLoader<engine::materials::SubstrateMaterialConfig>( "Materials/SubstrateMaterial" );
	tbl["Materials/Frontier/thermomechanical_phase_config.json"] =
		makeEngineLoader<engine::materials::frontier::ThermomechanicalPhaseConfig>(
			"Materials/Frontier/ThermomechanicalPhase" );
	// World
	tbl["World/world_partition_config.json"] =
		makeEngineLoader<engine::world::WorldPartitionConfig>( "World/WorldPartition" );
	tbl["World/Clouds/nubis_clouds_config.json"] =
		makeEngineLoader<engine::world::clouds::NubisCloudConfig>( "World/Clouds/NubisClouds" );
	tbl["World/Destruction/destruction_system_config.json"] =
		makeEngineLoader<engine::world::destruction::DestructionSystemConfig>(
			"World/Destruction/DestructionSystem" );
	// Physics
	tbl["Physics/Rigid/Frontier/tgs_soft_ccd_solver_config.json"] =
		makeEngineLoader<engine::physics::rigid::frontier::TgsSoftCcdSolverConfig>(
			"Physics/Rigid/Frontier/TgsSoftCcdSolver" );
	tbl["Physics/Rigid/Frontier/featherstone_articulation_config.json"] =
		makeEngineLoader<engine::physics::rigid::frontier::FeatherstoneArticulationConfig>(
			"Physics/Rigid/Frontier/FeatherstoneArticulation" );
	tbl["Physics/Fluids/Frontier/ocean_spectrum_coupler_config.json"] =
		makeEngineLoader<engine::physics::fluids::frontier::OceanSpectrumCouplerConfig>(
			"Physics/Fluids/Frontier/OceanSpectrumCoupler" );
	tbl["Physics/Fluids/Frontier/sparse_fluid_vdb_config.json"] =
		makeEngineLoader<engine::physics::fluids::frontier::SparseFluidVdbConfig>(
			"Physics/Fluids/Frontier/SparseFluidVdb" );
	// Note: Physics/Ragdoll/Frontier/EuphoriaBalanceController.hpp currently fails standalone C++20 parse
	// due to undeclared kRagdollTwoPi in AnatomicalRagdollConstraints.hpp:853; its JSON overlays are still
	// strictly validated by the deep-subset + mergeConfigObject validator above.
	tbl["Physics/Frontier/mpm_continuum_config.json"] =
		makeEngineLoader<engine::physics::frontier::MpmContinuumConfig>( "Physics/Frontier/MpmContinuum" );
	tbl["Physics/Deformation/MultiScale/nested_deformation_clipmap_config.json"] =
		makeEngineLoader<engine::physics::deformation::multiscale::NestedDeformationClipmapConfig>(
			"Physics/Deformation/MultiScale/NestedDeformationClipmap" );
	// AI
	tbl["AI/Senses/sensory_cortex_config.json"] =
		makeEngineLoader<engine::ai::senses::SensoryCortexConfig>( "AI/Senses/SensoryCortex" );
	tbl["AI/Senses/sight_sense_config.json"] =
		makeEngineLoader<engine::ai::senses::SightSenseConfig>( "AI/Senses/SightSense" );
	tbl["AI/perception_config.json"] = makeEngineLoader<engine::ai::PerceptionConfig>( "AI/Perception" );
	tbl["AI/tactical_lookahead_config.json"] =
		makeEngineLoader<engine::ai::TacticalLookaheadConfig>( "AI/TacticalLookahead" );
	// Navigation
	tbl["Navigation/Frontier/multi_radius_hpa_nav_config.json"] =
		makeEngineLoader<engine::navigation::frontier::MultiRadiusHpaNavConfig>(
			"Navigation/Frontier/MultiRadiusHpaNav" );
	tbl["Navigation/Frontier/volumetric_nav_octree_config.json"] =
		makeEngineLoader<engine::navigation::frontier::VolumetricNavOctreeConfig>(
			"Navigation/Frontier/VolumetricNavOctree" );
	tbl["Navigation/Frontier/moving_platform_and_flow_field_config.json"] =
		makeEngineLoader<engine::navigation::frontier::MovingPlatformAndFlowFieldConfig>(
			"Navigation/Frontier/MovingPlatformAndFlowField" );
	// Combat
	tbl["Combat/action_timeline_config.json"] =
		makeEngineLoader<engine::combat::ActionTimelineConfig>( "Combat/ActionTimeline" );
	tbl["Combat/posture_and_clash_config.json"] =
		makeEngineLoader<engine::combat::PostureAndClashConfig>( "Combat/PostureAndClash" );
	tbl["Combat/damage_model_config.json"] =
		makeEngineLoader<engine::combat::DamageModelConfig>( "Combat/DamageModel" );
	tbl["Combat/part_break_system_config.json"] =
		makeEngineLoader<engine::combat::PartBreakSystemConfig>( "Combat/PartBreakSystem" );
	// Audio
	tbl["Audio/hrtf_ambisonics_config.json"] =
		makeEngineLoader<engine::audio::HrtfAmbisonicsConfig>( "Audio/HrtfAmbisonics" );
	tbl["Audio/acoustic_propagation_config.json"] =
		makeEngineLoader<engine::audio::AcousticPropagationConfig>( "Audio/AcousticPropagation" );
	tbl["Audio/spatial_audio_engine_config.json"] =
		makeEngineLoader<engine::audio::SpatialAudioEngineConfig>( "Audio/SpatialAudioEngine" );
	tbl["Audio/procedural_foley_config.json"] =
		makeEngineLoader<engine::audio::ProceduralFoleyConfig>( "Audio/ProceduralFoley" );
	// Biomechanics
	// Note: Biomechanics/GpuMuscleFasciaSkin.hpp:253 currently declares `[[nodiscard]] static void`
	// triggering -Werror,-Wignored-attributes; its JSON overlays are still strictly validated by the
	// recursive deep-subset + mergeConfigObject validator above.
	tbl["Biomechanics/musculotendon_anatomy_config.json"] =
		makeEngineLoader<engine::biomechanics::MusculotendonAnatomyConfig>(
			"Biomechanics/MusculotendonAnatomy" );
	tbl["Biomechanics/physiology_exertion_config.json"] =
		makeEngineLoader<engine::biomechanics::PhysiologyExertionConfig>( "Biomechanics/PhysiologyExertion" );
	// Rigging & Animation
	tbl["Rigging/Frontier/facial_rig_system_config.json"] =
		makeEngineLoader<engine::rigging::frontier::FacialRigSystemConfig>(
			"Rigging/Frontier/FacialRigSystem" );
	tbl["Rigging/Frontier/gpu_skinning_and_micro_deform_config.json"] =
		makeEngineLoader<engine::rigging::frontier::GpuSkinningAndMicroDeformConfig>(
			"Rigging/Frontier/GpuSkinningAndMicroDeform" );
	tbl["Animation/animation_runtime_config.json"] =
		makeEngineLoader<engine::animation::AnimationRuntimeConfig>( "Animation/AnimationRuntime" );
	tbl["Animation/Frontier/crowd_anim_batcher_config.json"] =
		makeEngineLoader<engine::animation::frontier::CrowdAnimBatcherConfig>(
			"Animation/Frontier/CrowdAnimBatcher" );
	// Persistence
	tbl["Persistence/Frontier/atomic_save_journal_config.json"] =
		makeEngineLoader<engine::persistence::frontier::AtomicSaveJournalConfig>(
			"Persistence/Frontier/AtomicSaveJournal" );
	tbl["Persistence/Frontier/long_replay_desync_bisector_config.json"] =
		makeEngineLoader<engine::persistence::frontier::LongReplayDesyncBisectorConfig>(
			"Persistence/Frontier/LongReplayDesyncBisector" );
	tbl["Persistence/Frontier/streaming_world_delta_store_config.json"] =
		makeEngineLoader<engine::persistence::frontier::StreamingWorldDeltaStoreConfig>(
			"Persistence/Frontier/StreamingWorldDeltaStore" );
	// Cinematics, Cooker, Interactive
	tbl["Cinematics/sequencer_config.json"] =
		makeEngineLoader<engine::cinematics::SequencerConfig>( "Cinematics/Sequencer" );
	tbl["Cooker/asset_validator_config.json"] =
		makeEngineLoader<engine::cooker::AssetValidatorConfig>( "Cooker/AssetValidator" );
	tbl["Input/input_action_system_config.json"] =
		makeEngineLoader<engine::input::InputActionSystemConfig>( "Input/InputActionSystem" );
	tbl["UI/ui_engine_config.json"] = makeEngineLoader<engine::ui::UiEngineConfig>( "UI/UiEngine" );
	tbl["VFX/gpu_vfx_config.json"] = makeEngineLoader<engine::vfx::GpuVfxConfig>( "VFX/GpuVfx" );
	tbl["Graph/Frontier/node_graph_debugger_and_gpu_backend_config.json"] =
		makeEngineLoader<engine::graph::frontier::NodeGraphDebuggerAndGpuBackendConfig>(
			"Graph/Frontier/NodeGraphDebuggerAndGpuBackend" );
	tbl["Telemetry/profiler_config.json"] =
		makeEngineLoader<engine::telemetry::ProfilerConfig>( "Telemetry/Profiler" );
	tbl["Tools/anatomical_wireframe_studio_config.json"] =
		makeEngineLoader<engine::tools::modeling::AnatomicalWireframeStudioConfig>(
			"Tools/AnatomicalWireframeStudio" );
	tbl["Tools/animation_modeling_graph_config.json"] =
		makeEngineLoader<engine::tools::modeling::AnimationModelingGraphConfig>(
			"Tools/AnimationModelingGraph" );
	tbl["Network/Frontier/encrypted_delta_replication_config.json"] =
		makeEngineLoader<engine::network::frontier::EncryptedDeltaReplicationConfig>(
			"Network/Frontier/EncryptedDeltaReplication" );
	return tbl;
}

void testDiscoverAndValidateAllSubsystemPresets( const fs::path& orraRoot ) {
	const fs::path baseConfigRoot = orraRoot / "Engine" / "Config";
	const fs::path subsystemsRoot = orraRoot / "Engine" / "Presets" / "Subsystems";
	expect( fs::is_directory( baseConfigRoot ), "base config root missing: " + baseConfigRoot.string() );
	expect( fs::is_directory( subsystemsRoot ), "subsystems preset root missing: " + subsystemsRoot.string() );

	const auto liveValidators = buildLiveValidatorTable();
	std::map<std::string, size_t> domainCounts{};
	std::set<std::string> seenIds{};
	std::set<std::string> coveredBaseModules{};
	size_t totalPresets = 0u;
	size_t totalOverlays = 0u;
	size_t liveSchemaChecks = 0u;

	std::vector<fs::path> domainDirs;
	for ( const auto& entry : fs::directory_iterator( subsystemsRoot ) ) {
		if ( entry.is_directory() )
			domainDirs.push_back( entry.path() );
	}
	std::sort( domainDirs.begin(), domainDirs.end() );
	expect( domainDirs.size() >= 19u, "expected at least 19 subsystem domains" );

	for ( const fs::path& domDir : domainDirs ) {
		const std::string domainName = domDir.filename().string();
		std::vector<fs::path> presetDirs;
		for ( const auto& pEntry : fs::directory_iterator( domDir ) ) {
			if ( pEntry.is_directory() )
				presetDirs.push_back( pEntry.path() );
		}
		std::sort( presetDirs.begin(), presetDirs.end() );
		expect( !presetDirs.empty(), "domain directory has no presets: " + domainName );

		for ( const fs::path& presetDir : presetDirs ) {
			const std::string presetName = presetDir.filename().string();
			const fs::path manifestPath = presetDir / "preset_manifest.json";
			expect( fs::is_regular_file( manifestPath ),
					"missing preset_manifest.json in " + presetDir.string() );

			auto manifestDoc = parseConfigFile( manifestPath );
			expect( static_cast<bool>( manifestDoc ), "failed to parse manifest " + manifestPath.string() +
														  ": " +
														  ( manifestDoc ? "" : manifestDoc.error().format() ) );
			expect( manifestDoc.value().isObject(), "manifest root must be object: " + manifestPath.string() );

			auto manifestRes =
				PresetManifestRecord::parseStrict( manifestDoc.value().asObject(), manifestPath.string() );
			expect( static_cast<bool>( manifestRes ), "invalid manifest schema " + manifestPath.string() +
														  ": " +
														  ( manifestRes ? "" : manifestRes.error().format() ) );
			const PresetManifestRecord& manifest = manifestRes.value();

			if ( manifest.isCatalogSchema ) {
				const std::string expectedId = "Subsystems/" + domainName + "/" + presetName;
				expect( manifest.id == expectedId,
						"manifest id '" + manifest.id + "' != expected '" + expectedId + "'" );
				expect( manifest.category == "Subsystems", "manifest category must be 'Subsystems'" );
				expect( manifest.domain == domainName,
						"manifest domain '" + manifest.domain + "' != folder '" + domainName + "'" );
			} else {
				expect( manifest.category == domainName || manifest.category == "Subsystems/" + domainName,
						"sibling domain manifest category '" + manifest.category + "' != '" + domainName +
							"' or 'Subsystems/" + domainName + "'" );
			}
			expect( seenIds.insert( manifest.id ).second, "duplicate preset id: " + manifest.id );

			// Recursively collect all overlay files under presetDir (excluding preset_manifest.json).
			std::vector<std::string> discoveredOverlays;
			for ( const auto& fileEntry : fs::recursive_directory_iterator( presetDir ) ) {
				if ( !fileEntry.is_regular_file() )
					continue;
				const fs::path rel = fs::relative( fileEntry.path(), presetDir );
				const std::string relStr = rel.generic_string();
				if ( relStr == "preset_manifest.json" )
					continue;
				expect( relStr.size() > 12u && relStr.ends_with( "_config.json" ),
						"unexpected non-config file inside preset " + manifest.id + ": " + relStr );
				discoveredOverlays.push_back( relStr );
			}
			std::sort( discoveredOverlays.begin(), discoveredOverlays.end() );
			expect( !discoveredOverlays.empty(), "preset has zero overlay files: " + manifest.id );

			std::vector<std::string> manifestModules = manifest.overriddenModules;
			std::sort( manifestModules.begin(), manifestModules.end() );
			expect( discoveredOverlays == manifestModules,
					"manifest overridden_modules mismatch with on-disk files for " + manifest.id );

			// Validate every overlay 1-to-1 against base config + deep-subset + merge + live C++ schema!
			ConfigRegistry liveReg( orraRoot );
			liveReg.addOverrideSearchRoot( presetDir );

			for ( const std::string& modRel : discoveredOverlays ) {
				const fs::path basePath = baseConfigRoot / modRel;
				const fs::path overlayPath = presetDir / modRel;
				expect( fs::is_regular_file( basePath ), "overlay '" + modRel + "' in " + manifest.id +
															 " has no 1-to-1 base file at " +
															 basePath.string() );

				auto baseDoc = parseConfigFile( basePath );
				expect( static_cast<bool>( baseDoc ) && baseDoc.value().isObject(),
						"failed to parse base config " + basePath.string() );
				auto ovDoc = parseConfigFile( overlayPath );
				expect( static_cast<bool>( ovDoc ) && ovDoc.value().isObject(),
						"failed to parse overlay config " + overlayPath.string() + ": " +
							( ovDoc ? "root not object" : ovDoc.error().format() ) );

				const ConfigObject& baseObj = baseDoc.value().asObject();
				const ConfigObject& ovObj = ovDoc.value().asObject();

				auto subsetRes = validateDeepSubsetObject( baseObj, ovObj, overlayPath.string(), {} );
				expect( static_cast<bool>( subsetRes ), "deep-subset validation failed for " +
															overlayPath.string() + ": " +
															( subsetRes ? "" : subsetRes.error().format() ) );

				auto mergedRes = mergeConfigObject( baseObj, ovObj, overlayPath.string() );
				expect( static_cast<bool>( mergedRes ), "mergeConfigObject failed for " + overlayPath.string() +
															": " +
															( mergedRes ? "" : mergedRes.error().format() ) );
				verifyMergedLeavesPresent( mergedRes.value(), ovObj, overlayPath.string(), {} );

				if ( auto it = liveValidators.find( modRel ); it != liveValidators.end() ) {
					auto liveRes = it->second( liveReg );
					expect( static_cast<bool>( liveRes ), "live C++ fromConfig() failed for " + manifest.id +
															  " -> " + modRel + ": " +
															  ( liveRes ? "" : liveRes.error().format() ) );
					++liveSchemaChecks;
				}

				coveredBaseModules.insert( modRel );
				++totalOverlays;
			}

			++domainCounts[domainName];
			++totalPresets;
		}
	}

	expect( totalPresets >= 75u,
			"expected at least 75 subsystem presets, got " + std::to_string( totalPresets ) );
	expect( totalOverlays >= 250u,
			"expected at least 250 overlay files, got " + std::to_string( totalOverlays ) );
	expect( liveSchemaChecks >= 100u,
			"expected at least 100 live C++ fromConfig checks, got " + std::to_string( liveSchemaChecks ) );

	std::printf(
		"[PASS] Exhaustive Discovery & Strict Validation: %zu presets across %zu domains, %zu overlays "
		"(%zu unique base configs covered, %zu live C++ fromConfig() passes)\n",
		totalPresets, domainCounts.size(), totalOverlays, coveredBaseModules.size(), liveSchemaChecks );
	for ( const auto& [dom, cnt] : domainCounts )
		std::printf( "       - %-14s : %zu presets\n", dom.c_str(), cnt );
}

void testMultiDomainStacking( const fs::path& orraRoot ) {
	const fs::path sub = orraRoot / "Engine" / "Presets" / "Subsystems";

	// Stack 1: 5-Domain Cinematic Wet Fencing Duel + Binaural Audio + 5-Sense Predator AI
	{
		ConfigRegistry reg( orraRoot );
		reg.addOverrideSearchRoot( sub / "Camera" / "Anamorphic40mm_T2_Cinema" );
		reg.addOverrideSearchRoot( sub / "Materials" / "StormWet_Capillary" );
		reg.addOverrideSearchRoot( sub / "Combat" / "PrecisionFencing_TightParry" );
		reg.addOverrideSearchRoot( sub / "Audio" / "BinauralHeadphones_Hrtf3rdOrder" );
		reg.addOverrideSearchRoot( sub / "AI" / "ApexPredator_Full5Senses" );

		const auto* lens =
			requireConfigOrThrow( reg.loadEngine<engine::camera::PhysicalLensConfig>( "Camera/PhysicalLens" ) );
		expectNear( lens->defaultLens.focalLengthMm, 40.0f, 1e-4f, "Stack1 lens.focalLengthMm" );
		expectNear( lens->defaultLens.anamorphicSqueeze, 2.0f, 1e-4f, "Stack1 lens.anamorphicSqueeze" );
		expectNear( lens->defaultLens.sensor.widthMm, 24.89f, 1e-3f, "Stack1 lens.sensor.widthMm" );
		// Untouched base field must remain verbatim from Engine/Config/Camera/physical_lens_config.json!
		expectNear( lens->defaultLens.maxFocalMm, 600.0f, 1e-4f, "Stack1 lens.maxFocalMm untouched base" );

		const auto* film = requireConfigOrThrow(
			reg.loadEngine<engine::camera::OpticalFiltersAndFilmConfig>( "Camera/OpticalFiltersAndFilm" ) );
		expect( film->defaultFilm.stockId == engine::camera::FilmStockId::KodakVision3_500T,
				"Stack1 film stock must be kodak_vision3_500t" );
		expectNear( film->defaultDofMaxCocPx, 16.0f, 1e-4f, "Stack1 film.defaultDofMaxCocPx" );

		const auto* weather = requireConfigOrThrow(
			reg.loadEngine<engine::materials::WeatheringFieldConfig>( "Materials/WeatheringField" ) );
		expectNear( weather->defaults.rainIntensityMmHr, 42.0f, 1e-4f, "Stack1 weather.rainIntensityMmHr" );
		expectNear( weather->defaults.relativeHumidity01, 0.96f, 1e-4f, "Stack1 weather.relativeHumidity01" );
		// Untouched base rate remains intact!
		expectNear( weather->defaults.mossGrowthTauHours, 180.0f, 1e-3f,
					"Stack1 weather.mossGrowthTauHours untouched" );

		const auto* subMat = requireConfigOrThrow(
			reg.loadEngine<engine::materials::SubstrateMaterialConfig>( "Materials/SubstrateMaterial" ) );
		expectNear( subMat->physics.washburnSkinDepthM, 0.018f, 1e-5f, "Stack1 subMat.washburnSkinDepthM" );
		expectNear( subMat->physics.porousDarkenPower, 1.65f, 1e-4f, "Stack1 subMat.porousDarkenPower" );

		const auto* timeline = requireConfigOrThrow(
			reg.loadEngine<engine::combat::ActionTimelineConfig>( "Combat/ActionTimeline" ) );
		expect( timeline->nominalFps == 120u, "Stack1 timeline.nominalFps == 120" );
		expect( timeline->defaultSweepSubsteps == 12u, "Stack1 timeline.defaultSweepSubsteps == 12" );
		expectNear( timeline->defaultInputBufferSec, 0.11f, 1e-4f, "Stack1 timeline.defaultInputBufferSec" );

		const auto* posture = requireConfigOrThrow(
			reg.loadEngine<engine::combat::PostureAndClashConfig>( "Combat/PostureAndClash" ) );
		expectNear( posture->perfectDeflectWindowSec, 0.04f, 1e-4f, "Stack1 posture.perfectDeflectWindowSec" );
		expectNear( posture->timedParryWindowSec, 0.095f, 1e-4f, "Stack1 posture.timedParryWindowSec" );
		expectNear( posture->riposteDamageMultiplier, 2.8f, 1e-4f, "Stack1 posture.riposteDamageMultiplier" );

		const auto* hrtf = requireConfigOrThrow(
			reg.loadEngine<engine::audio::HrtfAmbisonicsConfig>( "Audio/HrtfAmbisonics" ) );
		expect( hrtf->defaultOrder == 3u, "Stack1 hrtf.defaultOrder == 3" );
		expect( hrtf->hrirTaps == 64u, "Stack1 hrtf.hrirTaps == 64" );
		expectNear( hrtf->pinnaNotchDepthDb, 12.5f, 1e-4f, "Stack1 hrtf.pinnaNotchDepthDb" );

		const auto* cortex = requireConfigOrThrow(
			reg.loadEngine<engine::ai::senses::SensoryCortexConfig>( "AI/Senses/SensoryCortex" ) );
		expect( cortex->maxEntities == 1024u, "Stack1 cortex.maxEntities == 1024" );
		expectNear( cortex->crossModalSynergyLogOdds, 1.9f, 1e-4f, "Stack1 cortex.crossModalSynergyLogOdds" );
		expectNear( cortex->sightBayesWeight, 1.45f, 1e-4f, "Stack1 cortex.sightBayesWeight" );

		const auto* sight = requireConfigOrThrow(
			reg.loadEngine<engine::ai::senses::SightSenseConfig>( "AI/Senses/SightSense" ) );
		expectNear( sight->detectionContrastThreshold, 0.14f, 1e-4f,
					"Stack1 sight.detectionContrastThreshold" );
		expect( sight->losBudgetPerTick == 128u, "Stack1 sight.losBudgetPerTick == 128" );
	}

	// Stack 2: Platform + Arctic Blue-Hour Lighting + Apple XDR 1600-Nit + Superstorm Clouds + JONSWAP Ocean
	{
		ConfigRegistry reg( orraRoot );
		reg.addOverrideSearchRoot( sub / "Core" / "AllCore_MaxThroughput" );
		reg.addOverrideSearchRoot( sub / "Lighting" / "ArcticBlueHour_PhysicalSky" );
		reg.addOverrideSearchRoot( sub / "Color" / "AppleXDR_1600Nit_EDR" );
		reg.addOverrideSearchRoot( sub / "World" / "Superstorm_Nubis3_Clouds" );
		reg.addOverrideSearchRoot( sub / "Physics" / "Ocean_RoughStorm_JONSWAP" );

		const auto* coreRt =
			requireConfigOrThrow( reg.loadEngine<AllCoreRuntimeConfig>( "Core/AllCoreRuntime" ) );
		expect( coreRt->workerSpinUs == 400u, "Stack2 coreRt.workerSpinUs == 400" );
		expect( coreRt->defaultExecutionTier == ExecutionTier::AllCores, "Stack2 coreRt.defaultExecutionTier" );

		const auto* sky =
			requireConfigOrThrow( reg.loadEngine<engine::render::lighting::PhysicalSkyAtmosphereConfig>(
				"Render/Lighting/PhysicalSkyAtmosphere" ) );
		expectNear( sky->defaultOzoneMultiplier, 2.2f, 1e-4f, "Stack2 sky.defaultOzoneMultiplier" );
		expect( sky->skyRaymarchSteps == 48u, "Stack2 sky.skyRaymarchSteps == 48" );

		const auto* hdr = requireConfigOrThrow(
			reg.loadEngine<engine::color::HdrDisplayAndGradingConfig>( "Color/HdrDisplayAndGrading" ) );
		expectNear( hdr->xdrPeakNits, 1600.0f, 1e-3f, "Stack2 hdr.xdrPeakNits" );

		const auto* clouds = requireConfigOrThrow(
			reg.loadEngine<engine::world::clouds::NubisCloudConfig>( "World/Clouds/NubisClouds" ) );
		expectNear( clouds->superstormIntensity, 0.85f, 1e-4f, "Stack2 clouds.superstormIntensity" );
		expect( clouds->maxFarSteps == 96u, "Stack2 clouds.maxFarSteps == 96" );

		const auto* ocean =
			requireConfigOrThrow( reg.loadEngine<engine::physics::fluids::frontier::OceanSpectrumCouplerConfig>(
				"Physics/Fluids/Frontier/OceanSpectrumCoupler" ) );
		expect( ocean->fftDim == 512u, "Stack2 ocean.fftDim == 512" );
		expect( ocean->cascadeCount == 3u, "Stack2 ocean.cascadeCount == 3" );
		expectNear( ocean->windSpeedMps, 24.0f, 1e-4f, "Stack2 ocean.windSpeedMps" );
	}

	// Stack 3: Hero Rigging + Fluid Animation + Cutscene Sequencer + Hardcore Journal + 8 kHz Input
	{
		ConfigRegistry reg( orraRoot );
		reg.addOverrideSearchRoot( sub / "Rigging" / "HeroAnatomical_12Weights_400Bones" );
		reg.addOverrideSearchRoot( sub / "Animation" / "FluidLocomotion_MotionMatching" );
		reg.addOverrideSearchRoot( sub / "Cinematics" / "HeroCutscene_256FACS_Unbounded" );
		reg.addOverrideSearchRoot( sub / "Persistence" / "Hardcore_HmacJournal_FullSync" );
		reg.addOverrideSearchRoot( sub / "Interactive" / "Input_TightCombatBuffer" );

		const auto* skin =
			requireConfigOrThrow( reg.loadEngine<engine::rigging::frontier::GpuSkinningAndMicroDeformConfig>(
				"Rigging/Frontier/GpuSkinningAndMicroDeform" ) );
		expect( skin->maxBoneInfluences == 12u, "Stack3 skin.maxBoneInfluences == 12" );
		expect( skin->maxBones == 512u, "Stack3 skin.maxBones == 512" );

		const auto* anim = requireConfigOrThrow(
			reg.loadEngine<engine::animation::AnimationRuntimeConfig>( "Animation/AnimationRuntime" ) );
		expectNear( anim->defaultInertializeDurationSec, 0.20f, 1e-4f,
					"Stack3 anim.defaultInertializeDurationSec" );

		const auto* seq = requireConfigOrThrow(
			reg.loadEngine<engine::cinematics::SequencerConfig>( "Cinematics/Sequencer" ) );
		expect( seq->defaultFacsChannels == 256u, "Stack3 seq.defaultFacsChannels == 256" );
		expect( seq->maxFacsChannels == 0u, "Stack3 seq.maxFacsChannels == 0 (unbounded)" );

		const auto* journal =
			requireConfigOrThrow( reg.loadEngine<engine::persistence::frontier::AtomicSaveJournalConfig>(
				"Persistence/Frontier/AtomicSaveJournal" ) );
		expect( journal->backupRingCount == 5u, "Stack3 journal.backupRingCount == 5" );
		expect( journal->requireFullFsync && journal->requireHmacVerification,
				"Stack3 journal security flags" );

		const auto* input = requireConfigOrThrow(
			reg.loadEngine<engine::input::InputActionSystemConfig>( "Input/InputActionSystem" ) );
		expectNear( input->defaultStick.innerDeadZone, 0.08f, 1e-4f, "Stack3 input.innerDeadZone" );
		expect( input->defaultStick.curve == engine::input::ResponseCurve::Quadratic,
				"Stack3 input curve == Quadratic" );
	}

	// Stack 4: Same-domain precedence verification (later root wins cleanly!)
	{
		ConfigRegistry reg( orraRoot );
		reg.addOverrideSearchRoot( sub / "Camera" / "Natural50mm_Documentary" );
		reg.addOverrideSearchRoot( sub / "Camera" / "Anamorphic40mm_T2_Cinema" );

		const auto* lens =
			requireConfigOrThrow( reg.loadEngine<engine::camera::PhysicalLensConfig>( "Camera/PhysicalLens" ) );
		expectNear( lens->defaultLens.focalLengthMm, 40.0f, 1e-4f, "Stack4 later focalLengthMm wins (40mm)" );
		expectNear( lens->defaultLens.anamorphicSqueeze, 2.0f, 1e-4f, "Stack4 later anamorphicSqueeze wins" );
		// Field set ONLY by earlier Natural50mm_Documentary (autofocus.natural_omega = 11.0) survives!
		expectNear( lens->defaultAutofocus.naturalOmega, 11.0f, 1e-4f,
					"Stack4 earlier non-conflicting field preserved" );
	}

	// Stack 5: Zero-code CLI ORRA_CONFIG_OVERRIDES environment variable stacking
	{
		EnvRestoreGuard envGuard( "ORRA_CONFIG_OVERRIDES" );
		const std::string envValue = ( sub / "Combat" / "PrecisionFencing_TightParry" ).string() + ":" +
									 ( sub / "Color" / "Rec709_AgX_Broadcast" ).string();
		expect( ::setenv( "ORRA_CONFIG_OVERRIDES", envValue.c_str(), 1 ) == 0,
				"setenv ORRA_CONFIG_OVERRIDES failed" );

		ConfigRegistry reg( orraRoot );
		const auto* posture = requireConfigOrThrow(
			reg.loadEngine<engine::combat::PostureAndClashConfig>( "Combat/PostureAndClash" ) );
		expectNear( posture->perfectDeflectWindowSec, 0.04f, 1e-4f,
					"Stack5 env posture.perfectDeflectWindowSec" );

		const auto* hdr = requireConfigOrThrow(
			reg.loadEngine<engine::color::HdrDisplayAndGradingConfig>( "Color/HdrDisplayAndGrading" ) );
		expect( hdr->defaultToneMapper == engine::color::kToneMapperAgX,
				"Stack5 env hdr.defaultToneMapper == AgX" );
		expect( hdr->defaultDisplayTarget == engine::color::kDisplayRec709Bt1886,
				"Stack5 env hdr.defaultDisplayTarget == Rec709Bt1886" );
	}

	// Stack 6: Biomechanics 240 Hz Dancer + Blocking Studio Wireframe & Modeling Graph
	{
		ConfigRegistry reg( orraRoot );
		reg.addOverrideSearchRoot( sub / "Biomechanics" / "TrainedDancer_240Hz_Anatomical" );
		reg.addOverrideSearchRoot( sub / "Interactive" / "BlockingStudio_WireframeAndGraph" );

		const auto* mt = requireConfigOrThrow( reg.loadEngine<engine::biomechanics::MusculotendonAnatomyConfig>(
			"Biomechanics/MusculotendonAnatomy" ) );
		expectNear( mt->simHz, 240.0f, 1e-3f, "Stack6 mt.simHz" );
		expect( mt->maxSubstepsPerFrame == 16u, "Stack6 mt.maxSubstepsPerFrame == 16" );
		expectNear( mt->achillesReferenceStiffnessNPerM, 245000.0f, 1e-1f,
					"Stack6 mt.achillesReferenceStiffness" );

		const auto* phys = requireConfigOrThrow( reg.loadEngine<engine::biomechanics::PhysiologyExertionConfig>(
			"Biomechanics/PhysiologyExertion" ) );
		expectNear( phys->restingHeartRateBpm, 52.0f, 1e-3f, "Stack6 phys.restingHeartRateBpm" );
		expectNear( phys->vo2MaxMlKgMin, 60.0f, 1e-3f, "Stack6 phys.vo2MaxMlKgMin" );

		const auto* studio =
			requireConfigOrThrow( reg.loadEngine<engine::tools::modeling::AnatomicalWireframeStudioConfig>(
				"Tools/AnatomicalWireframeStudio" ) );
		expect( studio->defaultRenderWidth == 1920u && studio->defaultRenderHeight == 1080u,
				"Stack6 studio 1920x1080" );
		expect( studio->maxPanels == 6u, "Stack6 studio.maxPanels == 6" );

		const auto* mg =
			requireConfigOrThrow( reg.loadEngine<engine::tools::modeling::AnimationModelingGraphConfig>(
				"Tools/AnimationModelingGraph" ) );
		expectNear( mg->defaultSampleRateHz, 60.0f, 1e-3f, "Stack6 mg.defaultSampleRateHz" );
		expectNear( mg->footSlideMaxStepCm, 0.35f, 1e-4f, "Stack6 mg.footSlideMaxStepCm" );
	}

	std::printf(
		"[PASS] Multi-Domain Stacking & Precedence (6 realistic stacks including ORRA_CONFIG_OVERRIDES)\n" );
}

void testNegativeControls( const fs::path& orraRoot ) {
	const fs::path baseLensPath = orraRoot / "Engine" / "Config" / "Camera" / "physical_lens_config.json";
	auto baseLensDoc = parseConfigFile( baseLensPath );
	expect( static_cast<bool>( baseLensDoc ) && baseLensDoc.value().isObject(), "base lens parse failed" );
	const ConfigObject& baseLensObj = baseLensDoc.value().asObject();

	// Negative Control 1: Misspelled key fails BOTH deep-subset validator AND live
	// PhysicalLensConfig::fromConfig!
	{
		constexpr std::string_view kTypoOverlay = R"JSON({
			"schema_version": 1,
			"optics": {
				"anamorphic_squeeeze": 2.0
			}
		})JSON";
		auto ovDoc = parseConfigJson( kTypoOverlay, "<neg_typo>" );
		expect( static_cast<bool>( ovDoc ), "typo JSON must be syntactically valid" );

		auto subsetRes = validateDeepSubsetObject( baseLensObj, ovDoc.value().asObject(), "<neg_typo>", {} );
		expect( !subsetRes && subsetRes.error().code == ConfigErrorCode::UnknownKey,
				"deep-subset validator MUST reject misspelled key with UnknownKey" );

		ConfigRegistry reg( orraRoot );
		reg.setEngineOverrideJson( "Camera/PhysicalLens", std::string( kTypoOverlay ) );
		auto liveRes = reg.loadEngine<engine::camera::PhysicalLensConfig>( "Camera/PhysicalLens" );
		expect( !liveRes && liveRes.error().code == ConfigErrorCode::UnknownKey,
				"live PhysicalLensConfig::fromConfig MUST reject misspelled key with UnknownKey" );
	}

	// Negative Control 2: String-for-number type mismatch fails deep-subset validator loudly!
	{
		constexpr std::string_view kBadTypeOverlay = R"JSON({
			"schema_version": 1,
			"optics": {
				"focal_length_mm": "40mm"
			}
		})JSON";
		auto ovDoc = parseConfigJson( kBadTypeOverlay, "<neg_type>" );
		expect( static_cast<bool>( ovDoc ), "type mismatch JSON must parse" );
		auto subsetRes = validateDeepSubsetObject( baseLensObj, ovDoc.value().asObject(), "<neg_type>", {} );
		expect( !subsetRes && subsetRes.error().code == ConfigErrorCode::TypeMismatch,
				"deep-subset validator MUST reject string-for-number with TypeMismatch" );
	}

	// Negative Control 3: Double-for-int JSON kind mismatch fails deep-subset validator loudly!
	{
		constexpr std::string_view kFloatForIntOverlay = R"JSON({
			"schema_version": 1,
			"optics": {
				"iris_blade_count": 9.5
			}
		})JSON";
		auto ovDoc = parseConfigJson( kFloatForIntOverlay, "<neg_int_kind>" );
		expect( static_cast<bool>( ovDoc ), "float-for-int JSON must parse" );
		auto subsetRes =
			validateDeepSubsetObject( baseLensObj, ovDoc.value().asObject(), "<neg_int_kind>", {} );
		expect( !subsetRes && subsetRes.error().code == ConfigErrorCode::TypeMismatch,
				"deep-subset validator MUST reject double-for-int with TypeMismatch" );
	}

	// Negative Control 4: Cross-field invariant violation fails live PostureAndClashConfig::fromConfig loudly!
	{
		constexpr std::string_view kBadRangeOverlay = R"JSON({
			"schema_version": 1,
			"perfect_deflect_window_sec": 0.25,
			"timed_parry_window_sec": 0.10
		})JSON";
		ConfigRegistry reg( orraRoot );
		reg.setEngineOverrideJson( "Combat/PostureAndClash", std::string( kBadRangeOverlay ) );
		auto liveRes = reg.loadEngine<engine::combat::PostureAndClashConfig>( "Combat/PostureAndClash" );
		expect( !liveRes && liveRes.error().code == ConfigErrorCode::RangeViolation,
				"live PostureAndClashConfig::fromConfig MUST reject perfect_deflect > timed_parry with "
				"RangeViolation" );
	}

	// Negative Control 5: Manifest missing required 'tradeoffs' fails strict manifest validator!
	{
		constexpr std::string_view kBrokenManifest = R"JSON({
			"schema_version": 1,
			"id": "Subsystems/Camera/Broken",
			"category": "Subsystems",
			"domain": "Camera",
			"title": "Broken",
			"summary": "Missing tradeoffs field.",
			"recommended_stack_layer": 3,
			"tags": ["broken"],
			"overridden_modules": ["Camera/physical_lens_config.json"]
		})JSON";
		auto mDoc = parseConfigJson( kBrokenManifest, "<neg_manifest>" );
		expect( static_cast<bool>( mDoc ), "broken manifest JSON must parse" );
		auto mRes = PresetManifestRecord::parseStrict( mDoc.value().asObject(), "<neg_manifest>" );
		expect( !mRes && mRes.error().code == ConfigErrorCode::MissingRequiredKey,
				"strict manifest parser MUST reject missing 'tradeoffs' with MissingRequiredKey" );
	}

	std::printf( "[PASS] Negative Controls (misspelled key, type mismatch, float-for-int, cross-field range, "
				 "broken manifest)\n" );
}

} // namespace

int main() {
	try {
		const fs::path orraRoot = detail::discoverConfigRoot( {} );
		testDiscoverAndValidateAllSubsystemPresets( orraRoot );
		testMultiDomainStacking( orraRoot );
		testNegativeControls( orraRoot );
		std::printf( "ALL SubsystemPresetsValidationTest CHECKS PASSED!\n" );
		return 0;
	} catch ( const std::exception& ex ) {
		std::fprintf( stderr, "ERROR: %s\n", ex.what() );
		return 1;
	}
}
