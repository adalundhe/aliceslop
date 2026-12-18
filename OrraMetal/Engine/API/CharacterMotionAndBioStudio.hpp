#pragma once

#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Animation/Frontier/AnimGraphCompiler.hpp"
#include "Engine/Animation/Frontier/CrowdAnimBatcher.hpp"
#include "Engine/Animation/Frontier/LearnedMotionMatching.hpp"
#include "Engine/Animation/Frontier/LocomotionWarping.hpp"
#include "Engine/Animation/Frontier/ProceduralAnimationModifiers.hpp"
#include "Engine/Animation/Frontier/SyncedInteractionWarp.hpp"
#include "Engine/Biomechanics/GpuMuscleFasciaSkin.hpp"
#include "Engine/Biomechanics/MusculotendonAnatomy.hpp"
#include "Engine/Biomechanics/PhysiologyExertion.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/Rigging/ControlRig.hpp"
#include "Engine/Rigging/Creatures/NonHumanoidRiggingAndAnim.hpp"
#include "Engine/Rigging/Frontier/AnatomicalSkeletonRig.hpp"
#include "Engine/Rigging/Frontier/AutoRigBuilder.hpp"
#include "Engine/Rigging/Frontier/FacialRigSystem.hpp"
#include "Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp"
#include "Engine/Rigging/Frontier/NeuralTissueDeformer.hpp"
#include "Engine/Rigging/Frontier/PoweredAnimationRig.hpp"
#include "Engine/Rigging/FullBodyIK.hpp"
#include "Engine/Rigging/Groom/GroomAndHairEngine.hpp"
#include "Engine/Rigging/RbfCorrectives.hpp"
#include "Engine/Rigging/Retargeter.hpp"
#include "Engine/Tools/AnatomicalWireframeStudio.hpp"
#include "Engine/Tools/AnimationModelingGraph.hpp"
#include "Engine/Tools/CharacterWorkbench.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::api {

// ============================================================================
// Mirrored Config Schema
// (`Engine/Config/API/character_motion_and_bio_studio_config.json`)
// ============================================================================
struct CharacterMotionAndBioStudioConfig {
	uint32_t schemaVersion = 1u;
	uint32_t defaultBoneReserve = 128u;
	float defaultBodyMassKg = 54.0f;
	float defaultCarriedMassKg = 5.0f;
	uint32_t defaultPhysiologyCompartments = 48u;

	bool enableLearnedMotionMatching = false;
	bool enableLocomotionWarping = true;
	bool enableCrowdAnimBatcher = false;
	bool enableControlRig = false;
	bool enableFullBodyIk = true;
	bool enableAnatomicalSkeletonRig = true;
	bool enableFacialRig = true;
	bool enableMusculotendonBio = true;
	bool enablePhysiologyExertion = true;
	bool enableWireframeStudio = false;
	bool enableGroomAndHair = false;
	bool enableNonHumanoidCreatures = false;
	bool enableGpuMuscleFasciaSkin = false;
	bool enableAnimGraphCompiler = false;
	bool enableProceduralAnimModifiers = false;
	bool enableSyncedInteractionWarp = false;
	bool enableAutoRigBuilder = false;
	bool enableGpuSkinningAndMicroDeform = false;
	bool enableNeuralTissueDeformer = false;
	bool enablePoweredAnimationRig = false;
	bool enableRbfCorrectives = false;
	bool enableRetargeter = false;
	bool enableAnimationModelingGraph = false;
	bool enableCharacterWorkbench = false;

	[[nodiscard]] static engine::core::ConfigResult<CharacterMotionAndBioStudioConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		const auto optionalBool = [&]( std::string_view key, bool fallback ) -> bool {
			return obj.contains( key ) ? r.requireBool( key ) : fallback;
		};
		CharacterMotionAndBioStudioConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.defaultBoneReserve = r.requireUint( "default_bone_reserve", 1u, 16384u );
		cfg.defaultBodyMassKg = r.requireFloat( "default_body_mass_kg", 5.0f, 2000.0f );
		cfg.defaultCarriedMassKg = r.requireFloat( "default_carried_mass_kg", 0.0f, 500.0f );
		cfg.defaultPhysiologyCompartments = r.requireUint( "default_physiology_compartments", 1u, 4096u );
		cfg.enableLearnedMotionMatching = r.requireBool( "enable_learned_motion_matching" );
		cfg.enableLocomotionWarping = r.requireBool( "enable_locomotion_warping" );
		cfg.enableCrowdAnimBatcher = r.requireBool( "enable_crowd_anim_batcher" );
		cfg.enableControlRig = r.requireBool( "enable_control_rig" );
		cfg.enableFullBodyIk = r.requireBool( "enable_full_body_ik" );
		cfg.enableAnatomicalSkeletonRig = r.requireBool( "enable_anatomical_skeleton_rig" );
		cfg.enableFacialRig = r.requireBool( "enable_facial_rig" );
		cfg.enableMusculotendonBio = r.requireBool( "enable_musculotendon_bio" );
		cfg.enablePhysiologyExertion = r.requireBool( "enable_physiology_exertion" );
		cfg.enableWireframeStudio = r.requireBool( "enable_wireframe_studio" );
		cfg.enableGroomAndHair = optionalBool( "enable_groom_and_hair", false );
		cfg.enableNonHumanoidCreatures = optionalBool( "enable_non_humanoid_creatures", false );
		cfg.enableGpuMuscleFasciaSkin = optionalBool( "enable_gpu_muscle_fascia_skin", false );
		cfg.enableAnimGraphCompiler = optionalBool( "enable_anim_graph_compiler", false );
		cfg.enableProceduralAnimModifiers = optionalBool( "enable_procedural_anim_modifiers", false );
		cfg.enableSyncedInteractionWarp = optionalBool( "enable_synced_interaction_warp", false );
		cfg.enableAutoRigBuilder = optionalBool( "enable_auto_rig_builder", false );
		cfg.enableGpuSkinningAndMicroDeform = optionalBool( "enable_gpu_skinning_and_micro_deform", false );
		cfg.enableNeuralTissueDeformer = optionalBool( "enable_neural_tissue_deformer", false );
		cfg.enablePoweredAnimationRig = optionalBool( "enable_powered_animation_rig", false );
		cfg.enableRbfCorrectives = optionalBool( "enable_rbf_correctives", false );
		cfg.enableRetargeter = optionalBool( "enable_retargeter", false );
		cfg.enableAnimationModelingGraph = optionalBool( "enable_animation_modeling_graph", false );
		cfg.enableCharacterWorkbench = optionalBool( "enable_character_workbench", false );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CharacterMotionAndBioStudioConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CharacterMotionAndBioStudioConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CharacterMotionAndBioStudioConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CharacterMotionAndBioStudioConfig>( "API/CharacterMotionAndBioStudio" );
	}
};

struct BiomechanicsStepReport {
	engine::biomechanics::MusculotendonStepSummary muscle{};
	float wholeBodyExertion01 = 0.0f;
	float wholeBodyFatigue01 = 0.0f;
	float heartRateBpm = 0.0f;
	float minuteVentilationLPerMin = 0.0f;
	float coreTempC = 0.0f;
	bool physiologyStepped = false;
};

struct MotionAndGroomStepReport {
	BiomechanicsStepReport biomechanics{};
	simd_float3 sampledWindMps{ 0.0f, 0.0f, 0.0f };
	float sampledWetness01 = 0.0f;
	bool fieldBusSampled = false;
	bool groomStepped = false;
	bool groomShaded = false;
};

// Pure C++20 opt-in composite runtime state holders for multi-class rigging/animation modules.
struct NonHumanoidCreatureRuntime {
	engine::rigging::creatures::NonHumanoidRiggingAndAnimConfig config{};
	engine::rigging::creatures::VatCrowdAtlas vatAtlas{};

	explicit NonHumanoidCreatureRuntime(
		const engine::rigging::creatures::NonHumanoidRiggingAndAnimConfig& cfg ) noexcept
		: config( cfg ) {}

	[[nodiscard]] engine::rigging::creatures::VatCrowdSampler makeVatSampler() const noexcept {
		return engine::rigging::creatures::VatCrowdSampler( vatAtlas );
	}
};

struct AnimGraphRuntime {
	engine::animation::frontier::AnimGraphCompilerConfig config{};
	engine::animation::frontier::AnimGraphBuilder builder;
	engine::animation::frontier::AnimGraphInstance instance{};

	explicit AnimGraphRuntime( const engine::animation::frontier::AnimGraphCompilerConfig& cfg ) noexcept
		: config( cfg ), builder( cfg ) {}
};

struct ProceduralAnimModifiersRuntime {
	engine::animation::frontier::ProceduralAnimationModifiersConfig config{};
	engine::animation::frontier::TrajectoryPredictor trajectoryPredictor;
	engine::animation::frontier::ExertionPostureModifier exertionPosture;
	engine::animation::frontier::AnimNotifyTrack notifyTrack{};

	explicit ProceduralAnimModifiersRuntime(
		const engine::animation::frontier::ProceduralAnimationModifiersConfig& cfg )
		: config( cfg ), trajectoryPredictor( cfg ), exertionPosture( cfg ) {
		notifyTrack.configure( cfg.maxNotifiesPerTrack );
	}
};

struct SyncedInteractionWarpRuntime {
	engine::animation::frontier::SyncedInteractionWarpConfig config{};
	engine::animation::frontier::MultiAnchorMotionWarper motionWarper;
	engine::animation::frontier::SyncedInteractionSolver interactionSolver;

	explicit SyncedInteractionWarpRuntime( const engine::animation::frontier::SyncedInteractionWarpConfig& cfg )
		: config( cfg ), motionWarper( cfg ), interactionSolver( cfg ) {}
};

struct RbfCorrectivesRuntime {
	engine::rigging::RbfCorrectivesConfig config{};
	engine::rigging::RbfCorrectiveSolver solver{};
	engine::rigging::SparseDeltaMesh deltaMesh{};

	explicit RbfCorrectivesRuntime( const engine::rigging::RbfCorrectivesConfig& cfg ) noexcept
		: config( cfg ) {}
};

struct AnimationModelingGraphRuntime {
	engine::tools::modeling::AnimationModelingGraphConfig config{};
	engine::tools::modeling::ApprovedPoseVault approvedPoseVault;
	engine::tools::modeling::DefectAuditScratch auditScratch{};

	explicit AnimationModelingGraphRuntime(
		const engine::tools::modeling::AnimationModelingGraphConfig& cfg ) noexcept
		: config( cfg ), approvedPoseVault( cfg ) {}
};

// ============================================================================
// CharacterMotionAndBioStudio: Unified Unit-Safe Facade Over Animation Runtime,
// Motion Matching, Locomotion Warping, Crowd Batching, Control Rig, Full-Body
// IK, Anatomical Skeleton & Facial Rigs, Musculotendon Biomechanics, Physiology
// Exertion & Anatomical Wireframe Studio (Strictly Zero-Cost Opt-In!)
// ============================================================================
class CharacterMotionAndBioStudio {
	CharacterMotionAndBioStudioConfig studioCfg_{};
	engine::core::ConfigRegistry* configRegistry_ = nullptr;
	engine::core::fields::PhysicalFieldBus* fieldBus_ = nullptr;
	bool initialized_ = false;

	// Core lightweight animation runtime config + pre-reserved inertializer
	engine::animation::AnimationRuntimeConfig animRuntimeCfg_{};
	engine::animation::PoseInertializer poseInertializer_{};

	// Opt-in subsystem configs
	engine::animation::frontier::LearnedMotionMatchingConfig motionMatchCfg_{};
	engine::animation::frontier::LocomotionWarpingConfig warpingCfg_{};
	engine::animation::frontier::CrowdAnimBatcherConfig crowdBatcherCfg_{};
	engine::rigging::ControlRigConfig controlRigCfg_{};
	engine::rigging::FullBodyIKConfig fullBodyIkCfg_{};
	engine::rigging::frontier::AnatomicalSkeletonRigConfig anatomicalSkelCfg_{};
	engine::rigging::frontier::FacialRigSystemConfig facialRigCfg_{};
	engine::biomechanics::MusculotendonAnatomyConfig muscleBioCfg_{};
	engine::biomechanics::PhysiologyExertionConfig physiologyCfg_{};
	engine::tools::modeling::AnatomicalWireframeStudioConfig wireframeCfg_{};
	engine::rigging::groom::GroomAndHairEngineConfig groomCfg_{};
	engine::rigging::creatures::NonHumanoidRiggingAndAnimConfig creatureCfg_{};
	engine::biomechanics::GpuMuscleFasciaSkinConfig gpuMuscleCfg_{};
	engine::animation::frontier::AnimGraphCompilerConfig animGraphCfg_{};
	engine::animation::frontier::ProceduralAnimationModifiersConfig proceduralAnimCfg_{};
	engine::animation::frontier::SyncedInteractionWarpConfig syncedWarpCfg_{};
	engine::rigging::frontier::AutoRigBuilderConfig autoRigCfg_{};
	engine::rigging::frontier::GpuSkinningAndMicroDeformConfig gpuSkinningCfg_{};
	engine::rigging::frontier::NeuralTissueDeformerConfig neuralTissueCfg_{};
	engine::rigging::frontier::PoweredAnimationRigConfig poweredRigCfg_{};
	engine::rigging::RbfCorrectivesConfig rbfCorrectivesCfg_{};
	engine::rigging::RetargeterConfig retargeterCfg_{};
	engine::tools::modeling::AnimationModelingGraphConfig modelingGraphCfg_{};
	engine::tools::CharacterWorkbenchConfig characterWorkbenchCfg_{};

	// Opt-in runtime systems (nullptr when disabled -> 0 B allocated, 0 tick cycles!)
	std::unique_ptr<engine::animation::frontier::LearnedMotionNetwork> motionMatching_{};
	std::unique_ptr<engine::animation::frontier::FootContactLocker> footContactLocker_{};
	std::unique_ptr<engine::animation::frontier::CrowdAnimBatcher> crowdAnimBatcher_{};
	std::unique_ptr<engine::rigging::ControlRigInstance> controlRig_{};
	std::unique_ptr<engine::rigging::FullBodyIKSolver> fullBodyIk_{};
	std::unique_ptr<engine::rigging::FullBodyIKWorkspace> fullBodyIkWorkspace_{};
	std::unique_ptr<engine::rigging::frontier::AnatomicalSkeletonRig> anatomicalSkeleton_{};
	std::unique_ptr<engine::rigging::frontier::FacialRigSystem> facialRig_{};
	std::unique_ptr<engine::rigging::frontier::FacialControlInput> facialInputScratch_{};
	std::unique_ptr<engine::rigging::frontier::FacialRigOutput> facialOutputScratch_{};
	std::unique_ptr<engine::biomechanics::BuiltAtlasPose> atlas_{};
	std::unique_ptr<engine::biomechanics::PhysiologyExertionSystem> physiology_{};
	std::unique_ptr<engine::tools::modeling::AnatomicalWireframeStudio> wireframeStudio_{};
	std::unique_ptr<engine::rigging::groom::GroomAndHairSimulator> groomAndHair_{};
	std::unique_ptr<NonHumanoidCreatureRuntime> nonHumanoidCreatures_{};
	std::unique_ptr<engine::biomechanics::GpuMuscleFasciaSkinSystem> gpuMuscleFasciaSkin_{};
	std::unique_ptr<AnimGraphRuntime> animGraph_{};
	std::unique_ptr<ProceduralAnimModifiersRuntime> proceduralAnimModifiers_{};
	std::unique_ptr<SyncedInteractionWarpRuntime> syncedInteractionWarp_{};
	std::unique_ptr<engine::rigging::frontier::AutoRigBuilder> autoRigBuilder_{};
	std::unique_ptr<engine::rigging::frontier::GpuSkinningMicroDeformSystem> gpuSkinningMicroDeform_{};
	std::unique_ptr<engine::rigging::frontier::NeuralTissueDeformer> neuralTissueDeformer_{};
	std::unique_ptr<engine::rigging::frontier::NeuralTissueWorkspace> neuralTissueWorkspace_{};
	std::unique_ptr<engine::rigging::frontier::PoweredAnimationRig> poweredAnimationRig_{};
	std::unique_ptr<RbfCorrectivesRuntime> rbfCorrectives_{};
	std::unique_ptr<engine::rigging::AnimationRetargeter> retargeter_{};
	std::unique_ptr<engine::rigging::RetargetWorkspace> retargetWorkspace_{};
	std::unique_ptr<AnimationModelingGraphRuntime> animationModelingGraph_{};
	std::unique_ptr<engine::tools::CharacterWorkbench> characterWorkbench_{};
	std::unique_ptr<engine::tools::PoseBook> poseBook_{};
	bool fullBodyIkCfgLoaded_ = false;

	[[nodiscard]] engine::core::ConfigRegistry*
	resolveRegistry( engine::core::ConfigRegistry* overrideReg ) const noexcept {
		return overrideReg != nullptr ? overrideReg : configRegistry_;
	}

public:
	CharacterMotionAndBioStudio() = default;

	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( engine::core::ConfigRegistry& registry ) {
		initialized_ = false;
		fullBodyIkCfgLoaded_ = false;
		configRegistry_ = &registry;
		motionMatching_.reset();
		footContactLocker_.reset();
		crowdAnimBatcher_.reset();
		controlRig_.reset();
		fullBodyIk_.reset();
		fullBodyIkWorkspace_.reset();
		anatomicalSkeleton_.reset();
		facialRig_.reset();
		facialInputScratch_.reset();
		facialOutputScratch_.reset();
		atlas_.reset();
		physiology_.reset();
		wireframeStudio_.reset();
		groomAndHair_.reset();
		nonHumanoidCreatures_.reset();
		gpuMuscleFasciaSkin_.reset();
		animGraph_.reset();
		proceduralAnimModifiers_.reset();
		syncedInteractionWarp_.reset();
		autoRigBuilder_.reset();
		gpuSkinningMicroDeform_.reset();
		neuralTissueDeformer_.reset();
		neuralTissueWorkspace_.reset();
		poweredAnimationRig_.reset();
		rbfCorrectives_.reset();
		retargeter_.reset();
		retargetWorkspace_.reset();
		animationModelingGraph_.reset();
		characterWorkbench_.reset();
		poseBook_.reset();

		auto bundle = engine::core::loadConfigBundle<CharacterMotionAndBioStudioConfig,
													 engine::animation::AnimationRuntimeConfig>( registry );
		if ( !bundle ) {
			return studioConfigErr<engine::fx::Unit>( "CharacterMotionAndBioStudio",
													  std::move( bundle ).error() );
		}
		studioCfg_ = std::get<CharacterMotionAndBioStudioConfig>( bundle.value() );
		animRuntimeCfg_ = std::get<engine::animation::AnimationRuntimeConfig>( bundle.value() );
		poseInertializer_.reserve( studioCfg_.defaultBoneReserve );

		if ( studioCfg_.enableLearnedMotionMatching ) {
			auto cfg =
				engine::core::loadConfig<engine::animation::frontier::LearnedMotionMatchingConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMotionAndBioStudio.MotionMatching",
														  std::move( cfg ).error() );
			}
			motionMatchCfg_ = cfg.value();
			motionMatching_ =
				std::make_unique<engine::animation::frontier::LearnedMotionNetwork>( motionMatchCfg_ );
		}

		if ( studioCfg_.enableLocomotionWarping ) {
			auto cfg =
				engine::core::loadConfig<engine::animation::frontier::LocomotionWarpingConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMotionAndBioStudio.LocomotionWarping",
														  std::move( cfg ).error() );
			}
			warpingCfg_ = cfg.value();
			footContactLocker_ =
				std::make_unique<engine::animation::frontier::FootContactLocker>( warpingCfg_ );
		}

		if ( studioCfg_.enableCrowdAnimBatcher ) {
			auto cfg =
				engine::core::loadConfig<engine::animation::frontier::CrowdAnimBatcherConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMotionAndBioStudio.CrowdAnimBatcher",
														  std::move( cfg ).error() );
			}
			crowdBatcherCfg_ = cfg.value();
			crowdAnimBatcher_ =
				std::make_unique<engine::animation::frontier::CrowdAnimBatcher>( crowdBatcherCfg_ );
		}

		if ( studioCfg_.enableControlRig ) {
			auto cfg = engine::core::loadConfig<engine::rigging::ControlRigConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMotionAndBioStudio.ControlRig",
														  std::move( cfg ).error() );
			}
			controlRigCfg_ = cfg.value();
			controlRig_ = std::make_unique<engine::rigging::ControlRigInstance>( controlRigCfg_ );
		}

		if ( studioCfg_.enableFullBodyIk ) {
			auto cfg = engine::core::loadConfig<engine::rigging::FullBodyIKConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMotionAndBioStudio.FullBodyIK",
														  std::move( cfg ).error() );
			}
			fullBodyIkCfg_ = cfg.value();
			fullBodyIkCfgLoaded_ = true;
			fullBodyIk_ = std::make_unique<engine::rigging::FullBodyIKSolver>( fullBodyIkCfg_ );
			fullBodyIkWorkspace_ = std::make_unique<engine::rigging::FullBodyIKWorkspace>();
		}

		if ( studioCfg_.enableAnatomicalSkeletonRig ) {
			auto cfg =
				engine::core::loadConfig<engine::rigging::frontier::AnatomicalSkeletonRigConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMotionAndBioStudio.AnatomicalSkeleton",
														  std::move( cfg ).error() );
			}
			anatomicalSkelCfg_ = cfg.value();
			anatomicalSkeleton_ =
				std::make_unique<engine::rigging::frontier::AnatomicalSkeletonRig>( anatomicalSkelCfg_ );
		}

		if ( studioCfg_.enableFacialRig ) {
			auto cfg = engine::core::loadConfig<engine::rigging::frontier::FacialRigSystemConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMotionAndBioStudio.FacialRig",
														  std::move( cfg ).error() );
			}
			facialRigCfg_ = cfg.value();
			facialRig_ = std::make_unique<engine::rigging::frontier::FacialRigSystem>( facialRigCfg_ );
			facialInputScratch_ =
				std::make_unique<engine::rigging::frontier::FacialControlInput>( facialRig_->makeInput() );
			facialOutputScratch_ =
				std::make_unique<engine::rigging::frontier::FacialRigOutput>( facialRig_->makeOutput() );
		}

		if ( studioCfg_.enableMusculotendonBio ) {
			auto cfg = engine::core::loadConfig<engine::biomechanics::MusculotendonAnatomyConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMotionAndBioStudio.Musculotendon",
														  std::move( cfg ).error() );
			}
			muscleBioCfg_ = cfg.value();
			atlas_ = std::make_unique<engine::biomechanics::BuiltAtlasPose>(
				engine::biomechanics::buildHumanAthleticAtlas( muscleBioCfg_, studioCfg_.defaultBodyMassKg,
															   studioCfg_.defaultCarriedMassKg ) );
		}

		if ( studioCfg_.enablePhysiologyExertion ) {
			auto cfg = engine::core::loadConfig<engine::biomechanics::PhysiologyExertionConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMotionAndBioStudio.Physiology",
														  std::move( cfg ).error() );
			}
			physiologyCfg_ = cfg.value();
			physiology_ = std::make_unique<engine::biomechanics::PhysiologyExertionSystem>( physiologyCfg_ );
			if ( atlas_ != nullptr ) {
				physiology_->attachToMusculotendonRig( physiologyCfg_, atlas_->rig,
													   studioCfg_.defaultBodyMassKg );
			} else {
				physiology_->initialize( physiologyCfg_, studioCfg_.defaultBodyMassKg,
										 studioCfg_.defaultPhysiologyCompartments );
			}
		}

		if ( studioCfg_.enableWireframeStudio ) {
			auto cfg =
				engine::core::loadConfig<engine::tools::modeling::AnatomicalWireframeStudioConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMotionAndBioStudio.WireframeStudio",
														  std::move( cfg ).error() );
			}
			wireframeCfg_ = cfg.value();
			wireframeStudio_ =
				std::make_unique<engine::tools::modeling::AnatomicalWireframeStudio>( wireframeCfg_ );
			wireframeStudio_->reserveFromConfig();
		}

		initialized_ = true;

		// Config-driven opt-in activation of frontier groom, creature, GPU muscle, anim-graph,
		// procedural modifier, interaction-warp, rigging, and character-tooling subsystems (all default false).
		if ( studioCfg_.enableGroomAndHair ) {
			if ( auto res = enableGroomAndHair( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableNonHumanoidCreatures ) {
			if ( auto res = enableNonHumanoidCreatures( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableGpuMuscleFasciaSkin ) {
			if ( auto res = enableGpuMuscleFasciaSkin( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableAnimGraphCompiler ) {
			if ( auto res = enableAnimGraphCompiler( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableProceduralAnimModifiers ) {
			if ( auto res = enableProceduralAnimModifiers( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableSyncedInteractionWarp ) {
			if ( auto res = enableSyncedInteractionWarp( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableAutoRigBuilder ) {
			if ( auto res = enableAutoRigBuilder( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableGpuSkinningAndMicroDeform ) {
			if ( auto res = enableGpuSkinningAndMicroDeform( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableNeuralTissueDeformer ) {
			if ( auto res = enableNeuralTissueDeformer( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enablePoweredAnimationRig ) {
			if ( auto res = enablePoweredAnimationRig( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableRbfCorrectives ) {
			if ( auto res = enableRbfCorrectives( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableRetargeter ) {
			if ( auto res = enableRetargeter( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableAnimationModelingGraph ) {
			if ( auto res = enableAnimationModelingGraph( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableCharacterWorkbench ) {
			if ( auto res = enableCharacterWorkbench( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}

		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( CoreStudio& core ) {
		return initialize( core.configs() );
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

	// ---- Shared PhysicalFieldBus Coupling (Wind / Rain / Surface Wetness -> Groom) ----
	void bindPhysicalFieldBus( engine::core::fields::PhysicalFieldBus* bus ) noexcept { fieldBus_ = bus; }
	void unbindPhysicalFieldBus() noexcept { fieldBus_ = nullptr; }
	[[nodiscard]] engine::core::fields::PhysicalFieldBus* physicalFieldBus() noexcept { return fieldBus_; }
	[[nodiscard]] const engine::core::fields::PhysicalFieldBus* physicalFieldBus() const noexcept {
		return fieldBus_;
	}

	// ---- Zero-Cost Runtime Opt-In Enablers (`-> StudioResult<T*>`) ----
	[[nodiscard]] StudioResult<engine::rigging::groom::GroomAndHairSimulator*>
	enableGroomAndHair( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::rigging::groom::GroomAndHairSimulator*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.GroomAndHair",
				"CharacterMotionAndBioStudio is not initialized" } );
		}
		if ( groomAndHair_ != nullptr ) {
			return studioOk<engine::rigging::groom::GroomAndHairSimulator*>( groomAndHair_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::rigging::groom::GroomAndHairSimulator*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.GroomAndHair",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::rigging::groom::GroomAndHairEngineConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::rigging::groom::GroomAndHairSimulator*>(
				"CharacterMotionAndBioStudio.GroomAndHair", std::move( cfg ).error() );
		}
		groomCfg_ = cfg.value();
		groomCfg_.enabled = true;
		groomAndHair_ = std::make_unique<engine::rigging::groom::GroomAndHairSimulator>( groomCfg_ );
		return studioOk<engine::rigging::groom::GroomAndHairSimulator*>( groomAndHair_.get() );
	}

	[[nodiscard]] StudioResult<NonHumanoidCreatureRuntime*>
	enableNonHumanoidCreatures( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<NonHumanoidCreatureRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.NonHumanoidCreatures",
				"CharacterMotionAndBioStudio is not initialized" } );
		}
		if ( nonHumanoidCreatures_ != nullptr ) {
			return studioOk<NonHumanoidCreatureRuntime*>( nonHumanoidCreatures_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<NonHumanoidCreatureRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.NonHumanoidCreatures",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::rigging::creatures::NonHumanoidRiggingAndAnimConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<NonHumanoidCreatureRuntime*>(
				"CharacterMotionAndBioStudio.NonHumanoidCreatures", std::move( cfg ).error() );
		}
		creatureCfg_ = cfg.value();
		nonHumanoidCreatures_ = std::make_unique<NonHumanoidCreatureRuntime>( creatureCfg_ );
		return studioOk<NonHumanoidCreatureRuntime*>( nonHumanoidCreatures_.get() );
	}

	[[nodiscard]] StudioResult<engine::biomechanics::GpuMuscleFasciaSkinSystem*>
	enableGpuMuscleFasciaSkin( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::biomechanics::GpuMuscleFasciaSkinSystem*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.GpuMuscleFasciaSkin",
				"CharacterMotionAndBioStudio is not initialized" } );
		}
		if ( gpuMuscleFasciaSkin_ != nullptr ) {
			return studioOk<engine::biomechanics::GpuMuscleFasciaSkinSystem*>( gpuMuscleFasciaSkin_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::biomechanics::GpuMuscleFasciaSkinSystem*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.GpuMuscleFasciaSkin",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::biomechanics::GpuMuscleFasciaSkinConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::biomechanics::GpuMuscleFasciaSkinSystem*>(
				"CharacterMotionAndBioStudio.GpuMuscleFasciaSkin", std::move( cfg ).error() );
		}
		gpuMuscleCfg_ = cfg.value();
		gpuMuscleFasciaSkin_ =
			std::make_unique<engine::biomechanics::GpuMuscleFasciaSkinSystem>( gpuMuscleCfg_ );
		return studioOk<engine::biomechanics::GpuMuscleFasciaSkinSystem*>( gpuMuscleFasciaSkin_.get() );
	}

	[[nodiscard]] StudioResult<AnimGraphRuntime*>
	enableAnimGraphCompiler( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<AnimGraphRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.AnimGraphCompiler",
				"CharacterMotionAndBioStudio is not initialized" } );
		}
		if ( animGraph_ != nullptr ) {
			return studioOk<AnimGraphRuntime*>( animGraph_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<AnimGraphRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.AnimGraphCompiler",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::animation::frontier::AnimGraphCompilerConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<AnimGraphRuntime*>( "CharacterMotionAndBioStudio.AnimGraphCompiler",
													   std::move( cfg ).error() );
		}
		animGraphCfg_ = cfg.value();
		animGraph_ = std::make_unique<AnimGraphRuntime>( animGraphCfg_ );
		return studioOk<AnimGraphRuntime*>( animGraph_.get() );
	}

	[[nodiscard]] StudioResult<ProceduralAnimModifiersRuntime*>
	enableProceduralAnimModifiers( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<ProceduralAnimModifiersRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.ProceduralAnimModifiers",
				"CharacterMotionAndBioStudio is not initialized" } );
		}
		if ( proceduralAnimModifiers_ != nullptr ) {
			return studioOk<ProceduralAnimModifiersRuntime*>( proceduralAnimModifiers_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<ProceduralAnimModifiersRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.ProceduralAnimModifiers",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::animation::frontier::ProceduralAnimationModifiersConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<ProceduralAnimModifiersRuntime*>(
				"CharacterMotionAndBioStudio.ProceduralAnimModifiers", std::move( cfg ).error() );
		}
		proceduralAnimCfg_ = cfg.value();
		proceduralAnimModifiers_ = std::make_unique<ProceduralAnimModifiersRuntime>( proceduralAnimCfg_ );
		return studioOk<ProceduralAnimModifiersRuntime*>( proceduralAnimModifiers_.get() );
	}

	[[nodiscard]] StudioResult<SyncedInteractionWarpRuntime*>
	enableSyncedInteractionWarp( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<SyncedInteractionWarpRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.SyncedInteractionWarp",
				"CharacterMotionAndBioStudio is not initialized" } );
		}
		if ( syncedInteractionWarp_ != nullptr ) {
			return studioOk<SyncedInteractionWarpRuntime*>( syncedInteractionWarp_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<SyncedInteractionWarpRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.SyncedInteractionWarp",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::animation::frontier::SyncedInteractionWarpConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<SyncedInteractionWarpRuntime*>(
				"CharacterMotionAndBioStudio.SyncedInteractionWarp", std::move( cfg ).error() );
		}
		syncedWarpCfg_ = cfg.value();
		syncedInteractionWarp_ = std::make_unique<SyncedInteractionWarpRuntime>( syncedWarpCfg_ );
		return studioOk<SyncedInteractionWarpRuntime*>( syncedInteractionWarp_.get() );
	}

	[[nodiscard]] StudioResult<engine::rigging::frontier::AutoRigBuilder*>
	enableAutoRigBuilder( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::rigging::frontier::AutoRigBuilder*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.AutoRigBuilder",
				"CharacterMotionAndBioStudio is not initialized" } );
		}
		if ( autoRigBuilder_ != nullptr ) {
			return studioOk<engine::rigging::frontier::AutoRigBuilder*>( autoRigBuilder_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::rigging::frontier::AutoRigBuilder*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.AutoRigBuilder",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::rigging::frontier::AutoRigBuilderConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::rigging::frontier::AutoRigBuilder*>(
				"CharacterMotionAndBioStudio.AutoRigBuilder", std::move( cfg ).error() );
		}
		autoRigCfg_ = cfg.value();
		autoRigBuilder_ = std::make_unique<engine::rigging::frontier::AutoRigBuilder>( autoRigCfg_ );
		return studioOk<engine::rigging::frontier::AutoRigBuilder*>( autoRigBuilder_.get() );
	}

	[[nodiscard]] StudioResult<engine::rigging::frontier::GpuSkinningMicroDeformSystem*>
	enableGpuSkinningAndMicroDeform( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::rigging::frontier::GpuSkinningMicroDeformSystem*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.GpuSkinningAndMicroDeform",
				"CharacterMotionAndBioStudio is not initialized" } );
		}
		if ( gpuSkinningMicroDeform_ != nullptr ) {
			return studioOk<engine::rigging::frontier::GpuSkinningMicroDeformSystem*>(
				gpuSkinningMicroDeform_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::rigging::frontier::GpuSkinningMicroDeformSystem*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.GpuSkinningAndMicroDeform",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::rigging::frontier::GpuSkinningAndMicroDeformConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::rigging::frontier::GpuSkinningMicroDeformSystem*>(
				"CharacterMotionAndBioStudio.GpuSkinningAndMicroDeform", std::move( cfg ).error() );
		}
		gpuSkinningCfg_ = cfg.value();
		gpuSkinningMicroDeform_ =
			std::make_unique<engine::rigging::frontier::GpuSkinningMicroDeformSystem>( gpuSkinningCfg_ );
		return studioOk<engine::rigging::frontier::GpuSkinningMicroDeformSystem*>(
			gpuSkinningMicroDeform_.get() );
	}

	[[nodiscard]] StudioResult<engine::rigging::frontier::NeuralTissueDeformer*>
	enableNeuralTissueDeformer( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::rigging::frontier::NeuralTissueDeformer*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.NeuralTissueDeformer",
				"CharacterMotionAndBioStudio is not initialized" } );
		}
		if ( neuralTissueDeformer_ != nullptr ) {
			return studioOk<engine::rigging::frontier::NeuralTissueDeformer*>( neuralTissueDeformer_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::rigging::frontier::NeuralTissueDeformer*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.NeuralTissueDeformer",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::rigging::frontier::NeuralTissueDeformerConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::rigging::frontier::NeuralTissueDeformer*>(
				"CharacterMotionAndBioStudio.NeuralTissueDeformer", std::move( cfg ).error() );
		}
		neuralTissueCfg_ = cfg.value();
		neuralTissueDeformer_ =
			std::make_unique<engine::rigging::frontier::NeuralTissueDeformer>( neuralTissueCfg_ );
		neuralTissueWorkspace_ = std::make_unique<engine::rigging::frontier::NeuralTissueWorkspace>();
		return studioOk<engine::rigging::frontier::NeuralTissueDeformer*>( neuralTissueDeformer_.get() );
	}

	[[nodiscard]] StudioResult<engine::rigging::frontier::PoweredAnimationRig*>
	enablePoweredAnimationRig( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::rigging::frontier::PoweredAnimationRig*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.PoweredAnimationRig",
				"CharacterMotionAndBioStudio is not initialized" } );
		}
		if ( poweredAnimationRig_ != nullptr ) {
			return studioOk<engine::rigging::frontier::PoweredAnimationRig*>( poweredAnimationRig_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::rigging::frontier::PoweredAnimationRig*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.PoweredAnimationRig",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::rigging::frontier::PoweredAnimationRigConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::rigging::frontier::PoweredAnimationRig*>(
				"CharacterMotionAndBioStudio.PoweredAnimationRig", std::move( cfg ).error() );
		}
		poweredRigCfg_ = cfg.value();
		poweredAnimationRig_ =
			std::make_unique<engine::rigging::frontier::PoweredAnimationRig>( poweredRigCfg_ );
		return studioOk<engine::rigging::frontier::PoweredAnimationRig*>( poweredAnimationRig_.get() );
	}

	[[nodiscard]] StudioResult<RbfCorrectivesRuntime*>
	enableRbfCorrectives( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<RbfCorrectivesRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.RbfCorrectives",
				"CharacterMotionAndBioStudio is not initialized" } );
		}
		if ( rbfCorrectives_ != nullptr ) {
			return studioOk<RbfCorrectivesRuntime*>( rbfCorrectives_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<RbfCorrectivesRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.RbfCorrectives",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::rigging::RbfCorrectivesConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<RbfCorrectivesRuntime*>( "CharacterMotionAndBioStudio.RbfCorrectives",
															std::move( cfg ).error() );
		}
		rbfCorrectivesCfg_ = cfg.value();
		rbfCorrectives_ = std::make_unique<RbfCorrectivesRuntime>( rbfCorrectivesCfg_ );
		return studioOk<RbfCorrectivesRuntime*>( rbfCorrectives_.get() );
	}

	[[nodiscard]] StudioResult<engine::rigging::AnimationRetargeter*>
	enableRetargeter( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::rigging::AnimationRetargeter*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.Retargeter",
				"CharacterMotionAndBioStudio is not initialized" } );
		}
		if ( retargeter_ != nullptr ) {
			return studioOk<engine::rigging::AnimationRetargeter*>( retargeter_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::rigging::AnimationRetargeter*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.Retargeter",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::rigging::RetargeterConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::rigging::AnimationRetargeter*>(
				"CharacterMotionAndBioStudio.Retargeter", std::move( cfg ).error() );
		}
		if ( !fullBodyIkCfgLoaded_ ) {
			auto ikCfg = engine::core::loadConfig<engine::rigging::FullBodyIKConfig>( *reg );
			if ( !ikCfg ) {
				return studioConfigErr<engine::rigging::AnimationRetargeter*>(
					"CharacterMotionAndBioStudio.Retargeter.FullBodyIK", std::move( ikCfg ).error() );
			}
			fullBodyIkCfg_ = ikCfg.value();
			fullBodyIkCfgLoaded_ = true;
		}
		retargeterCfg_ = cfg.value();
		retargeter_ = std::make_unique<engine::rigging::AnimationRetargeter>( retargeterCfg_, fullBodyIkCfg_ );
		retargetWorkspace_ = std::make_unique<engine::rigging::RetargetWorkspace>();
		return studioOk<engine::rigging::AnimationRetargeter*>( retargeter_.get() );
	}

	[[nodiscard]] StudioResult<AnimationModelingGraphRuntime*>
	enableAnimationModelingGraph( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<AnimationModelingGraphRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.AnimationModelingGraph",
				"CharacterMotionAndBioStudio is not initialized" } );
		}
		if ( animationModelingGraph_ != nullptr ) {
			return studioOk<AnimationModelingGraphRuntime*>( animationModelingGraph_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<AnimationModelingGraphRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.AnimationModelingGraph",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::tools::modeling::AnimationModelingGraphConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<AnimationModelingGraphRuntime*>(
				"CharacterMotionAndBioStudio.AnimationModelingGraph", std::move( cfg ).error() );
		}
		modelingGraphCfg_ = cfg.value();
		animationModelingGraph_ = std::make_unique<AnimationModelingGraphRuntime>( modelingGraphCfg_ );
		return studioOk<AnimationModelingGraphRuntime*>( animationModelingGraph_.get() );
	}

	[[nodiscard]] StudioResult<engine::tools::CharacterWorkbench*>
	enableCharacterWorkbench( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::tools::CharacterWorkbench*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.CharacterWorkbench",
				"CharacterMotionAndBioStudio is not initialized" } );
		}
		if ( characterWorkbench_ != nullptr ) {
			return studioOk<engine::tools::CharacterWorkbench*>( characterWorkbench_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::tools::CharacterWorkbench*>( StudioError{
				StudioErrorCode::NotInitialized, "CharacterMotionAndBioStudio.CharacterWorkbench",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::tools::CharacterWorkbenchConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::tools::CharacterWorkbench*>(
				"CharacterMotionAndBioStudio.CharacterWorkbench", std::move( cfg ).error() );
		}
		characterWorkbenchCfg_ = cfg.value();
		characterWorkbench_ = std::make_unique<engine::tools::CharacterWorkbench>( characterWorkbenchCfg_ );
		poseBook_ = std::make_unique<engine::tools::PoseBook>( characterWorkbenchCfg_ );
		return studioOk<engine::tools::CharacterWorkbench*>( characterWorkbench_.get() );
	}

	// ---- Unit-Safe Biomechanics & Physiology Ergonomics ----
	[[nodiscard]] StudioResult<engine::fx::Unit>
	loadHumanAthleticAtlas( engine::units::Kilograms unladenMass, engine::units::Kilograms carriedMass ) {
		if ( !initialized_ || !studioCfg_.enableMusculotendonBio ) {
			return studioErr<engine::fx::Unit>( StudioError{ StudioErrorCode::BiomechanicsFailure,
															 "CharacterMotionAndBioStudio.Biomechanics",
															 "Musculotendon biomechanics is not enabled" } );
		}
		if ( unladenMass.raw() <= 5.0f || carriedMass.raw() < 0.0f ) {
			return studioErr<engine::fx::Unit>( StudioError{ StudioErrorCode::InvalidArgument,
															 "CharacterMotionAndBioStudio.Biomechanics",
															 "Invalid unladen or carried mass" } );
		}
		atlas_ = std::make_unique<engine::biomechanics::BuiltAtlasPose>(
			engine::biomechanics::buildHumanAthleticAtlas( muscleBioCfg_, unladenMass.raw(),
														   carriedMass.raw() ) );
		if ( physiology_ != nullptr ) {
			physiology_->attachToMusculotendonRig( physiologyCfg_, atlas_->rig, unladenMass.raw() );
		}
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	// Zero steady-state heap allocations! Steps MusculotendonRig -> PhysiologyExertionSystem directly.
	[[nodiscard]] BiomechanicsStepReport
	stepBiomechanics( engine::units::Seconds dt, std::span<const float> excitations01 = {},
					  const engine::biomechanics::PhysiologyEnvironment& env = {},
					  uint32_t maxThreads = 1u ) noexcept {
		BiomechanicsStepReport rep{};
		const float dtSec = dt.raw();
		if ( !initialized_ || dtSec <= 0.0f ) {
			return rep;
		}
		if ( atlas_ != nullptr ) {
			engine::biomechanics::MusculotendonStepInput in{};
			in.segmentPoses = atlas_->restPoses;
			in.excitations01 = excitations01;
			if ( physiology_ != nullptr ) {
				in.fatigueForceScale01 = physiology_->forceCapacities();
			}
			rep.muscle = atlas_->rig.step( in, dtSec, maxThreads );
		}
		if ( physiology_ != nullptr ) {
			if ( atlas_ != nullptr ) {
				physiology_->stepFromMusculotendon( atlas_->rig, env, dtSec );
			} else {
				engine::biomechanics::PhysiologyStepInput pin{};
				pin.env = env;
				physiology_->step( pin, dtSec );
			}
			const auto& st = physiology_->state();
			rep.wholeBodyExertion01 = st.wholeBodyExertion01;
			rep.wholeBodyFatigue01 = st.wholeBodyFatigue01;
			rep.heartRateBpm = st.heartRateBpm;
			rep.minuteVentilationLPerMin = st.minuteVentilationLPerMin;
			rep.coreTempC = st.coreTempC;
			rep.physiologyStepped = true;
		}
		return rep;
	}

	// Direct downstream physiological drive exports (ready to pipe into AudioStudio / FacialRig / Skeleton!)
	[[nodiscard]] engine::biomechanics::SkeletonBreathDrive exportSkeletonBreathDrive() const noexcept {
		return physiology_ != nullptr ? physiology_->exportSkeletonBreathDrive()
									  : engine::biomechanics::SkeletonBreathDrive{};
	}
	[[nodiscard]] engine::biomechanics::FacialAutonomicDrive exportFacialAutonomicDrive() const noexcept {
		return physiology_ != nullptr ? physiology_->exportFacialAutonomicDrive()
									  : engine::biomechanics::FacialAutonomicDrive{};
	}
	[[nodiscard]] engine::biomechanics::VocalExertionDrive exportVocalExertionDrive() const noexcept {
		return physiology_ != nullptr ? physiology_->exportVocalExertionDrive()
									  : engine::biomechanics::VocalExertionDrive{};
	}

	// Coupled zero-allocation biomechanics + groom step: automatically streams wind & wetness
	// from PhysicalFieldBus into GroomAndHairEngine when enabled and bound!
	[[nodiscard]] MotionAndGroomStepReport
	stepMotionAndGroom( engine::units::Seconds dt,
						engine::units::Pos3Meters groomWorldPosM = engine::units::Pos3Meters{},
						bool stepBio = true, bool shadeGroom = false,
						std::span<const float> muscleExcitations01 = {},
						const engine::biomechanics::PhysiologyEnvironment& physEnv = {},
						uint32_t maxBioThreads = 1u ) noexcept {
		MotionAndGroomStepReport rep{};
		const float dtSec = dt.raw();
		if ( !initialized_ || dtSec <= 0.0f ) {
			return rep;
		}
		if ( stepBio ) {
			rep.biomechanics = stepBiomechanics( dt, muscleExcitations01, physEnv, maxBioThreads );
		}
		if ( groomAndHair_ != nullptr && groomAndHair_->isEnabled() ) {
			if ( fieldBus_ != nullptr ) {
				simd_float3 windMps{ 0.0f, 0.0f, 0.0f };
				float wetness01 = 0.0f;
				bool sampled = false;
				const bool hasVelProducers = fieldBus_->velocityPressure().hasProducers();
				if ( hasVelProducers ) {
					const auto vp = fieldBus_->velocityPressure().sampleVelocityPressure( groomWorldPosM );
					windMps = simd_float3{ vp.velX, vp.velY, vp.velZ };
					sampled = true;
				}
				if ( fieldBus_->thermalPhase().hasProducers() ) {
					const auto th = fieldBus_->thermalPhase().sampleThermal( groomWorldPosM );
					if ( th.rainRateMmHr > 0.0f ) {
						wetness01 = std::max( wetness01, std::clamp( th.rainRateMmHr / 12.0f, 0.0f, 1.0f ) );
					}
					if ( !hasVelProducers && th.ambientWindMps > 0.0f ) {
						windMps.x = th.ambientWindMps;
					}
					sampled = true;
				}
				if ( fieldBus_->surfaceLiquid().hasProducers() ) {
					const auto liq = fieldBus_->surfaceLiquid().sampleSurfaceLiquid( groomWorldPosM );
					const float surfWet =
						std::clamp( liq.poreSaturation01 + 0.25f * liq.filmThicknessMm, 0.0f, 1.0f );
					wetness01 = std::max( wetness01, surfWet );
					sampled = true;
				}
				if ( sampled ) {
					groomAndHair_->setWind( windMps );
					groomAndHair_->setUniformWetness( wetness01 );
					rep.sampledWindMps = windMps;
					rep.sampledWetness01 = wetness01;
					rep.fieldBusSampled = true;
				}
			}
			if ( groomAndHair_->guideCount() > 0u ) {
				if ( shadeGroom ) {
					groomAndHair_->stepAndShade( dtSec );
					rep.groomShaded = true;
				} else {
					groomAndHair_->step( dtSec );
				}
				rep.groomStepped = true;
			}
		}
		return rep;
	}

	// ---- Unit-Safe Facial & Anatomical Rigging Helpers (Zero Steady-State Allocs!) ----
	[[nodiscard]] const engine::rigging::frontier::FacialRigOutput*
	evaluateFace( engine::units::Seconds dt, engine::units::Degrees gazeYaw, engine::units::Degrees gazePitch,
				  float jawDrop01 = 0.0f, float exertion01 = -1.0f ) noexcept {
		if ( facialRig_ == nullptr || facialInputScratch_ == nullptr || facialOutputScratch_ == nullptr ) {
			return nullptr;
		}
		auto& in = *facialInputScratch_;
		in.clearAus();
		in.targetGazeYawDeg = gazeYaw.raw();
		in.targetGazePitchDeg = gazePitch.raw();
		in.exertion01 = ( exertion01 >= 0.0f )
							? std::clamp( exertion01, 0.0f, 1.0f )
							: ( physiology_ != nullptr ? physiology_->state().wholeBodyExertion01 : 0.0f );
		if ( jawDrop01 > 0.0f ) {
			in.setSymmetric( engine::rigging::frontier::FacsActionUnit::AU26_JawDrop, jawDrop01 );
		}
		facialRig_->evaluate( in, dt.raw(), *facialOutputScratch_ );
		return facialOutputScratch_.get();
	}

	[[nodiscard]] engine::rigging::frontier::ShoulderRigResult
	solveShoulder( bool isRightSide, engine::units::Degrees armElevation,
				   engine::units::Degrees horizontalAdduction = engine::units::Degrees( 0.0f ),
				   engine::units::Degrees humeralAxialRoll = engine::units::Degrees( 0.0f ) ) const noexcept {
		if ( anatomicalSkeleton_ == nullptr ) {
			return engine::rigging::frontier::ShoulderRigResult{};
		}
		engine::rigging::frontier::ShoulderRigInput in{};
		in.isRightSide = isRightSide;
		in.armElevationDeg = armElevation.raw();
		in.horizontalAdductionDeg = horizontalAdduction.raw();
		in.humeralAxialRollDeg = humeralAxialRoll.raw();
		return anatomicalSkeleton_->solveScapulothoracicShoulder( in );
	}

	// ---- Unit-Safe Wireframe Studio Camera Helper ----
	[[nodiscard]] engine::tools::modeling::StudioCamera
	makeWireframeCamera( engine::tools::modeling::StudioViewKind viewKind,
						 engine::units::Pos3Meters subjectCenterM,
						 float aspectRatio = 16.0f / 9.0f ) const noexcept {
		if ( wireframeStudio_ == nullptr ) {
			return engine::tools::modeling::StudioCamera{};
		}
		return wireframeStudio_->makeCamera( viewKind, subjectCenterM.toCm().raw(), aspectRatio );
	}

	// ---- Direct Raw Escape Hatches (nullptr when disabled -> zero-cost opt-in) ----
	[[nodiscard]] const CharacterMotionAndBioStudioConfig& config() const noexcept { return studioCfg_; }
	[[nodiscard]] const engine::animation::AnimationRuntimeConfig& animationRuntimeConfig() const noexcept {
		return animRuntimeCfg_;
	}
	[[nodiscard]] engine::animation::PoseInertializer& poseInertializer() noexcept { return poseInertializer_; }
	[[nodiscard]] const engine::animation::PoseInertializer& poseInertializer() const noexcept {
		return poseInertializer_;
	}

	[[nodiscard]] engine::animation::frontier::LearnedMotionNetwork* motionMatching() noexcept {
		return motionMatching_.get();
	}
	[[nodiscard]] const engine::animation::frontier::LearnedMotionNetwork* motionMatching() const noexcept {
		return motionMatching_.get();
	}
	[[nodiscard]] engine::animation::frontier::FootContactLocker* footContactLocker() noexcept {
		return footContactLocker_.get();
	}
	[[nodiscard]] const engine::animation::frontier::FootContactLocker* footContactLocker() const noexcept {
		return footContactLocker_.get();
	}
	[[nodiscard]] engine::animation::frontier::CrowdAnimBatcher* crowdAnimBatcher() noexcept {
		return crowdAnimBatcher_.get();
	}
	[[nodiscard]] const engine::animation::frontier::CrowdAnimBatcher* crowdAnimBatcher() const noexcept {
		return crowdAnimBatcher_.get();
	}
	[[nodiscard]] engine::rigging::ControlRigInstance* controlRig() noexcept { return controlRig_.get(); }
	[[nodiscard]] const engine::rigging::ControlRigInstance* controlRig() const noexcept {
		return controlRig_.get();
	}
	[[nodiscard]] engine::rigging::FullBodyIKSolver* fullBodyIk() noexcept { return fullBodyIk_.get(); }
	[[nodiscard]] const engine::rigging::FullBodyIKSolver* fullBodyIk() const noexcept {
		return fullBodyIk_.get();
	}
	[[nodiscard]] engine::rigging::FullBodyIKWorkspace* fullBodyIkWorkspace() noexcept {
		return fullBodyIkWorkspace_.get();
	}
	[[nodiscard]] engine::rigging::frontier::AnatomicalSkeletonRig* anatomicalSkeleton() noexcept {
		return anatomicalSkeleton_.get();
	}
	[[nodiscard]] const engine::rigging::frontier::AnatomicalSkeletonRig* anatomicalSkeleton() const noexcept {
		return anatomicalSkeleton_.get();
	}
	[[nodiscard]] engine::rigging::frontier::FacialRigSystem* facialRig() noexcept { return facialRig_.get(); }
	[[nodiscard]] const engine::rigging::frontier::FacialRigSystem* facialRig() const noexcept {
		return facialRig_.get();
	}
	[[nodiscard]] engine::rigging::frontier::FacialControlInput* facialInputScratch() noexcept {
		return facialInputScratch_.get();
	}
	[[nodiscard]] const engine::rigging::frontier::FacialRigOutput* lastFacialOutput() const noexcept {
		return facialOutputScratch_.get();
	}
	[[nodiscard]] engine::biomechanics::BuiltAtlasPose* atlas() noexcept { return atlas_.get(); }
	[[nodiscard]] const engine::biomechanics::BuiltAtlasPose* atlas() const noexcept { return atlas_.get(); }
	[[nodiscard]] engine::biomechanics::MusculotendonRig* musculotendonRig() noexcept {
		return atlas_ != nullptr ? &atlas_->rig : nullptr;
	}
	[[nodiscard]] const engine::biomechanics::MusculotendonRig* musculotendonRig() const noexcept {
		return atlas_ != nullptr ? &atlas_->rig : nullptr;
	}
	[[nodiscard]] engine::biomechanics::PhysiologyExertionSystem* physiology() noexcept {
		return physiology_.get();
	}
	[[nodiscard]] const engine::biomechanics::PhysiologyExertionSystem* physiology() const noexcept {
		return physiology_.get();
	}
	[[nodiscard]] engine::tools::modeling::AnatomicalWireframeStudio* wireframeStudio() noexcept {
		return wireframeStudio_.get();
	}
	[[nodiscard]] const engine::tools::modeling::AnatomicalWireframeStudio* wireframeStudio() const noexcept {
		return wireframeStudio_.get();
	}

	// ---- Opt-In Presence Checks (`has*()`) ----
	[[nodiscard]] bool hasGroomAndHair() const noexcept { return groomAndHair_ != nullptr; }
	[[nodiscard]] bool hasNonHumanoidCreatures() const noexcept { return nonHumanoidCreatures_ != nullptr; }
	[[nodiscard]] bool hasGpuMuscleFasciaSkin() const noexcept { return gpuMuscleFasciaSkin_ != nullptr; }
	[[nodiscard]] bool hasAnimGraphCompiler() const noexcept { return animGraph_ != nullptr; }
	[[nodiscard]] bool hasProceduralAnimModifiers() const noexcept { return proceduralAnimModifiers_ != nullptr; }
	[[nodiscard]] bool hasSyncedInteractionWarp() const noexcept { return syncedInteractionWarp_ != nullptr; }
	[[nodiscard]] bool hasAutoRigBuilder() const noexcept { return autoRigBuilder_ != nullptr; }
	[[nodiscard]] bool hasGpuSkinningAndMicroDeform() const noexcept { return gpuSkinningMicroDeform_ != nullptr; }
	[[nodiscard]] bool hasNeuralTissueDeformer() const noexcept { return neuralTissueDeformer_ != nullptr; }
	[[nodiscard]] bool hasPoweredAnimationRig() const noexcept { return poweredAnimationRig_ != nullptr; }
	[[nodiscard]] bool hasRbfCorrectives() const noexcept { return rbfCorrectives_ != nullptr; }
	[[nodiscard]] bool hasRetargeter() const noexcept { return retargeter_ != nullptr; }
	[[nodiscard]] bool hasAnimationModelingGraph() const noexcept { return animationModelingGraph_ != nullptr; }
	[[nodiscard]] bool hasCharacterWorkbench() const noexcept { return characterWorkbench_ != nullptr; }

	// ---- Opt-In Subsystem Config Accessors ----
	[[nodiscard]] const engine::rigging::groom::GroomAndHairEngineConfig& groomAndHairConfig() const noexcept {
		return groomCfg_;
	}
	[[nodiscard]] const engine::rigging::creatures::NonHumanoidRiggingAndAnimConfig&
	nonHumanoidCreaturesConfig() const noexcept {
		return creatureCfg_;
	}
	[[nodiscard]] const engine::biomechanics::GpuMuscleFasciaSkinConfig&
	gpuMuscleFasciaSkinConfig() const noexcept {
		return gpuMuscleCfg_;
	}
	[[nodiscard]] const engine::animation::frontier::AnimGraphCompilerConfig&
	animGraphCompilerConfig() const noexcept {
		return animGraphCfg_;
	}
	[[nodiscard]] const engine::animation::frontier::ProceduralAnimationModifiersConfig&
	proceduralAnimModifiersConfig() const noexcept {
		return proceduralAnimCfg_;
	}
	[[nodiscard]] const engine::animation::frontier::SyncedInteractionWarpConfig&
	syncedInteractionWarpConfig() const noexcept {
		return syncedWarpCfg_;
	}
	[[nodiscard]] const engine::rigging::frontier::AutoRigBuilderConfig& autoRigBuilderConfig() const noexcept {
		return autoRigCfg_;
	}
	[[nodiscard]] const engine::rigging::frontier::GpuSkinningAndMicroDeformConfig&
	gpuSkinningAndMicroDeformConfig() const noexcept {
		return gpuSkinningCfg_;
	}
	[[nodiscard]] const engine::rigging::frontier::NeuralTissueDeformerConfig&
	neuralTissueDeformerConfig() const noexcept {
		return neuralTissueCfg_;
	}
	[[nodiscard]] const engine::rigging::frontier::PoweredAnimationRigConfig&
	poweredAnimationRigConfig() const noexcept {
		return poweredRigCfg_;
	}
	[[nodiscard]] const engine::rigging::RbfCorrectivesConfig& rbfCorrectivesConfig() const noexcept {
		return rbfCorrectivesCfg_;
	}
	[[nodiscard]] const engine::rigging::RetargeterConfig& retargeterConfig() const noexcept {
		return retargeterCfg_;
	}
	[[nodiscard]] const engine::tools::modeling::AnimationModelingGraphConfig&
	animationModelingGraphConfig() const noexcept {
		return modelingGraphCfg_;
	}
	[[nodiscard]] const engine::tools::CharacterWorkbenchConfig& characterWorkbenchConfig() const noexcept {
		return characterWorkbenchCfg_;
	}

	// ---- Opt-In Frontier Groom, Creature, Muscle, AnimGraph, Rigging & Tooling Escape Hatches ----
	[[nodiscard]] engine::rigging::groom::GroomAndHairSimulator* groomAndHair() noexcept {
		return groomAndHair_.get();
	}
	[[nodiscard]] const engine::rigging::groom::GroomAndHairSimulator* groomAndHair() const noexcept {
		return groomAndHair_.get();
	}
	[[nodiscard]] NonHumanoidCreatureRuntime* nonHumanoidCreatures() noexcept {
		return nonHumanoidCreatures_.get();
	}
	[[nodiscard]] const NonHumanoidCreatureRuntime* nonHumanoidCreatures() const noexcept {
		return nonHumanoidCreatures_.get();
	}
	[[nodiscard]] engine::rigging::creatures::VatCrowdAtlas* vatCrowdAtlas() noexcept {
		return nonHumanoidCreatures_ != nullptr ? &nonHumanoidCreatures_->vatAtlas : nullptr;
	}
	[[nodiscard]] const engine::rigging::creatures::VatCrowdAtlas* vatCrowdAtlas() const noexcept {
		return nonHumanoidCreatures_ != nullptr ? &nonHumanoidCreatures_->vatAtlas : nullptr;
	}
	[[nodiscard]] engine::biomechanics::GpuMuscleFasciaSkinSystem* gpuMuscleFasciaSkin() noexcept {
		return gpuMuscleFasciaSkin_.get();
	}
	[[nodiscard]] const engine::biomechanics::GpuMuscleFasciaSkinSystem* gpuMuscleFasciaSkin() const noexcept {
		return gpuMuscleFasciaSkin_.get();
	}
	[[nodiscard]] AnimGraphRuntime* animGraph() noexcept { return animGraph_.get(); }
	[[nodiscard]] const AnimGraphRuntime* animGraph() const noexcept { return animGraph_.get(); }
	[[nodiscard]] engine::animation::frontier::AnimGraphBuilder* animGraphBuilder() noexcept {
		return animGraph_ != nullptr ? &animGraph_->builder : nullptr;
	}
	[[nodiscard]] const engine::animation::frontier::AnimGraphBuilder* animGraphBuilder() const noexcept {
		return animGraph_ != nullptr ? &animGraph_->builder : nullptr;
	}
	[[nodiscard]] engine::animation::frontier::AnimGraphInstance* animGraphInstance() noexcept {
		return animGraph_ != nullptr ? &animGraph_->instance : nullptr;
	}
	[[nodiscard]] const engine::animation::frontier::AnimGraphInstance* animGraphInstance() const noexcept {
		return animGraph_ != nullptr ? &animGraph_->instance : nullptr;
	}
	[[nodiscard]] ProceduralAnimModifiersRuntime* proceduralAnimModifiers() noexcept {
		return proceduralAnimModifiers_.get();
	}
	[[nodiscard]] const ProceduralAnimModifiersRuntime* proceduralAnimModifiers() const noexcept {
		return proceduralAnimModifiers_.get();
	}
	[[nodiscard]] engine::animation::frontier::TrajectoryPredictor* trajectoryPredictor() noexcept {
		return proceduralAnimModifiers_ != nullptr ? &proceduralAnimModifiers_->trajectoryPredictor : nullptr;
	}
	[[nodiscard]] const engine::animation::frontier::TrajectoryPredictor* trajectoryPredictor() const noexcept {
		return proceduralAnimModifiers_ != nullptr ? &proceduralAnimModifiers_->trajectoryPredictor : nullptr;
	}
	[[nodiscard]] engine::animation::frontier::ExertionPostureModifier* exertionPostureModifier() noexcept {
		return proceduralAnimModifiers_ != nullptr ? &proceduralAnimModifiers_->exertionPosture : nullptr;
	}
	[[nodiscard]] const engine::animation::frontier::ExertionPostureModifier*
	exertionPostureModifier() const noexcept {
		return proceduralAnimModifiers_ != nullptr ? &proceduralAnimModifiers_->exertionPosture : nullptr;
	}
	[[nodiscard]] engine::animation::frontier::AnimNotifyTrack* animNotifyTrack() noexcept {
		return proceduralAnimModifiers_ != nullptr ? &proceduralAnimModifiers_->notifyTrack : nullptr;
	}
	[[nodiscard]] const engine::animation::frontier::AnimNotifyTrack* animNotifyTrack() const noexcept {
		return proceduralAnimModifiers_ != nullptr ? &proceduralAnimModifiers_->notifyTrack : nullptr;
	}
	[[nodiscard]] SyncedInteractionWarpRuntime* syncedInteractionWarp() noexcept {
		return syncedInteractionWarp_.get();
	}
	[[nodiscard]] const SyncedInteractionWarpRuntime* syncedInteractionWarp() const noexcept {
		return syncedInteractionWarp_.get();
	}
	[[nodiscard]] engine::animation::frontier::MultiAnchorMotionWarper* multiAnchorMotionWarper() noexcept {
		return syncedInteractionWarp_ != nullptr ? &syncedInteractionWarp_->motionWarper : nullptr;
	}
	[[nodiscard]] const engine::animation::frontier::MultiAnchorMotionWarper*
	multiAnchorMotionWarper() const noexcept {
		return syncedInteractionWarp_ != nullptr ? &syncedInteractionWarp_->motionWarper : nullptr;
	}
	[[nodiscard]] engine::animation::frontier::SyncedInteractionSolver* syncedInteractionSolver() noexcept {
		return syncedInteractionWarp_ != nullptr ? &syncedInteractionWarp_->interactionSolver : nullptr;
	}
	[[nodiscard]] const engine::animation::frontier::SyncedInteractionSolver*
	syncedInteractionSolver() const noexcept {
		return syncedInteractionWarp_ != nullptr ? &syncedInteractionWarp_->interactionSolver : nullptr;
	}
	[[nodiscard]] engine::rigging::frontier::AutoRigBuilder* autoRigBuilder() noexcept {
		return autoRigBuilder_.get();
	}
	[[nodiscard]] const engine::rigging::frontier::AutoRigBuilder* autoRigBuilder() const noexcept {
		return autoRigBuilder_.get();
	}
	[[nodiscard]] engine::rigging::frontier::GpuSkinningMicroDeformSystem* gpuSkinningAndMicroDeform() noexcept {
		return gpuSkinningMicroDeform_.get();
	}
	[[nodiscard]] const engine::rigging::frontier::GpuSkinningMicroDeformSystem*
	gpuSkinningAndMicroDeform() const noexcept {
		return gpuSkinningMicroDeform_.get();
	}
	[[nodiscard]] engine::rigging::frontier::NeuralTissueDeformer* neuralTissueDeformer() noexcept {
		return neuralTissueDeformer_.get();
	}
	[[nodiscard]] const engine::rigging::frontier::NeuralTissueDeformer* neuralTissueDeformer() const noexcept {
		return neuralTissueDeformer_.get();
	}
	[[nodiscard]] engine::rigging::frontier::NeuralTissueWorkspace* neuralTissueWorkspace() noexcept {
		return neuralTissueWorkspace_.get();
	}
	[[nodiscard]] const engine::rigging::frontier::NeuralTissueWorkspace* neuralTissueWorkspace() const noexcept {
		return neuralTissueWorkspace_.get();
	}
	[[nodiscard]] engine::rigging::frontier::PoweredAnimationRig* poweredAnimationRig() noexcept {
		return poweredAnimationRig_.get();
	}
	[[nodiscard]] const engine::rigging::frontier::PoweredAnimationRig* poweredAnimationRig() const noexcept {
		return poweredAnimationRig_.get();
	}
	[[nodiscard]] RbfCorrectivesRuntime* rbfCorrectives() noexcept { return rbfCorrectives_.get(); }
	[[nodiscard]] const RbfCorrectivesRuntime* rbfCorrectives() const noexcept { return rbfCorrectives_.get(); }
	[[nodiscard]] engine::rigging::RbfCorrectiveSolver* rbfSolver() noexcept {
		return rbfCorrectives_ != nullptr ? &rbfCorrectives_->solver : nullptr;
	}
	[[nodiscard]] const engine::rigging::RbfCorrectiveSolver* rbfSolver() const noexcept {
		return rbfCorrectives_ != nullptr ? &rbfCorrectives_->solver : nullptr;
	}
	[[nodiscard]] engine::rigging::SparseDeltaMesh* sparseDeltaMesh() noexcept {
		return rbfCorrectives_ != nullptr ? &rbfCorrectives_->deltaMesh : nullptr;
	}
	[[nodiscard]] const engine::rigging::SparseDeltaMesh* sparseDeltaMesh() const noexcept {
		return rbfCorrectives_ != nullptr ? &rbfCorrectives_->deltaMesh : nullptr;
	}
	[[nodiscard]] engine::rigging::AnimationRetargeter* retargeter() noexcept { return retargeter_.get(); }
	[[nodiscard]] const engine::rigging::AnimationRetargeter* retargeter() const noexcept {
		return retargeter_.get();
	}
	[[nodiscard]] engine::rigging::RetargetWorkspace* retargetWorkspace() noexcept {
		return retargetWorkspace_.get();
	}
	[[nodiscard]] const engine::rigging::RetargetWorkspace* retargetWorkspace() const noexcept {
		return retargetWorkspace_.get();
	}
	[[nodiscard]] AnimationModelingGraphRuntime* animationModelingGraph() noexcept {
		return animationModelingGraph_.get();
	}
	[[nodiscard]] const AnimationModelingGraphRuntime* animationModelingGraph() const noexcept {
		return animationModelingGraph_.get();
	}
	[[nodiscard]] engine::tools::modeling::ApprovedPoseVault* approvedPoseVault() noexcept {
		return animationModelingGraph_ != nullptr ? &animationModelingGraph_->approvedPoseVault : nullptr;
	}
	[[nodiscard]] const engine::tools::modeling::ApprovedPoseVault* approvedPoseVault() const noexcept {
		return animationModelingGraph_ != nullptr ? &animationModelingGraph_->approvedPoseVault : nullptr;
	}
	[[nodiscard]] engine::tools::modeling::DefectAuditScratch* defectAuditScratch() noexcept {
		return animationModelingGraph_ != nullptr ? &animationModelingGraph_->auditScratch : nullptr;
	}
	[[nodiscard]] const engine::tools::modeling::DefectAuditScratch* defectAuditScratch() const noexcept {
		return animationModelingGraph_ != nullptr ? &animationModelingGraph_->auditScratch : nullptr;
	}
	[[nodiscard]] engine::tools::CharacterWorkbench* characterWorkbench() noexcept {
		return characterWorkbench_.get();
	}
	[[nodiscard]] const engine::tools::CharacterWorkbench* characterWorkbench() const noexcept {
		return characterWorkbench_.get();
	}
	[[nodiscard]] engine::tools::PoseBook* poseBook() noexcept { return poseBook_.get(); }
	[[nodiscard]] const engine::tools::PoseBook* poseBook() const noexcept { return poseBook_.get(); }
};

} // namespace engine::api
