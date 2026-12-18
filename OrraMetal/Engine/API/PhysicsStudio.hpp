#pragma once

#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/Combat/Ballistics/BallisticsAndFirearms.hpp"
#include "Engine/Combat/Ballistics/ExplosionsAndFragmentation.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/Physics/Collision/Frontier/GpuCollisionPipeline.hpp"
#include "Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp"
#include "Engine/Physics/Collision/GjkEpa.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.hpp"
#include "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.hpp"
#include "Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.hpp"
#include "Engine/Physics/Fields/CosseratRopesAndElectromagnetism.hpp"
#include "Engine/Physics/Fluids/FluidGasCompute.hpp"
#include "Engine/Physics/Fluids/Frontier/ApicFlipLiquid.hpp"
#include "Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.hpp"
#include "Engine/Physics/Fluids/Frontier/SparseFluidVdb.hpp"
#include "Engine/Physics/Fluids/Frontier/SurfaceLiquidField.hpp"
#include "Engine/Physics/Frontier/AeroVortexField.hpp"
#include "Engine/Physics/Frontier/CompressibleBlastField.hpp"
#include "Engine/Physics/Frontier/MpmContinuum.hpp"
#include "Engine/Physics/Frontier/XpbdSoftBodyCloth.hpp"
#include "Engine/Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.hpp"
#include "Engine/Physics/FrontierNext/DifferentiablePhysicsEngine.hpp"
#include "Engine/Physics/FrontierNext/ElectromechanicsAndCircuitPhysics.hpp"
#include "Engine/Physics/FrontierNext/ExactIslandAndSymplecticSolver.hpp"
#include "Engine/Physics/FrontierNext/FlightAndAeroSurfacePhysics.hpp"
#include "Engine/Physics/FrontierNext/GranularAndTerramechanicsEngine.hpp"
#include "Engine/Physics/FrontierNext/HyperelasticFemAndDynamicSlicing.hpp"
#include "Engine/Physics/FrontierNext/InteractiveBioAndSlicingPhysics.hpp"
#include "Engine/Physics/FrontierNext/IpcBarrierContactSolver.hpp"
#include "Engine/Physics/FrontierNext/ModalVibroAcoustics.hpp"
#include "Engine/Physics/FrontierNext/NavalAndSubmergedHydrodynamics.hpp"
#include "Engine/Physics/FrontierNext/NonEuclideanAndMultiFramePhysics.hpp"
#include "Engine/Physics/FrontierNext/ThermodynamicsAndFirePropagation.hpp"
#include "Engine/Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology.hpp"
#include "Engine/Physics/IK/TerrainIK.hpp"
#include "Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp"
#include "Engine/Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints.hpp"
#include "Engine/Physics/Ragdoll/Frontier/EuphoriaBalanceController.hpp"
#include "Engine/Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp"
#include "Engine/Physics/Rigid/Frontier/FeatherstoneArticulation.hpp"
#include "Engine/Physics/Rigid/Frontier/MeshSdfBuoyancyCollider.hpp"
#include "Engine/Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp"
#include "Engine/Physics/Rigid/Joints.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"
#include "Engine/Physics/Vehicles/VehicleAndMachineryDynamics.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::api {

// ============================================================================
// Mirrored Config Schema (`Engine/Config/API/physics_studio_config.json`)
// ============================================================================
struct PhysicsStudioConfig {
	uint32_t schemaVersion = 1u;
	uint32_t defaultBodyReserve = 256u;
	float defaultGravityMps2 = -9.80665f;
	uint32_t defaultSubsteps = 2u;
	bool useTgsSoftAsPrimary = true;
	bool enableParallelSolver = true;
	bool enableTgsSoftCcd = true;
	bool enableFeatherstone = false;
	bool enableXpbdSoftBody = false;
	bool enableMpmContinuum = false;
	bool enableSceneQueries = true;
	bool enableGpuCollision = false;
	bool enableRagdoll = false;
	bool enableTerrainIk = false;
	bool enableApicFluids = false;
	bool enableSurfaceLiquidField = false;
	bool enableDecayAndAging = false;
	bool enableNestedDeformationClipmap = false;
	bool enableSurfaceDentGouge = false;
	bool enableCompressibleBlastField = false;
	bool enableAeroVortexField = false;
	bool enableOceanSpectrumCoupler = false;
	bool enableSparseFluidVdb = false;
	bool enableCosseratRopesAndEm = false;
	bool enableVehiclesAndMachinery = false;
	bool enableBallisticsAndFirearms = false;
	bool enableExplosionsAndFragmentation = false;
	bool enableAnatomicalRagdoll = false;
	bool enableEuphoriaBalance = false;
	bool enableCrowdRagdollPool = false;
	bool enableMeshSdfBuoyancy = false;

	// Opt-in Physics/FrontierNext Waves A-C subsystems (all default false -> 0 B allocated!)
	bool enableIpcBarrierContact = false;
	bool enableUnifiedMultiphysicsCoupler = false;
	bool enableExactIslandSymplectic = false;
	bool enableDeterministicLargeWorld = false;
	bool enableHyperelasticFemSlicing = false;
	bool enableDifferentiablePhysics = false;
	bool enableModalVibroAcoustics = false;
	bool enableGranularTerramechanics = false;
	bool enableFlightAeroSurface = false;
	bool enableNavalHydrodynamics = false;
	bool enableThermodynamicsFire = false;
	bool enableElectromechanicsCircuit = false;
	bool enableInteractiveBioSlicing = false;
	bool enableNonEuclideanMultiFrame = false;

	[[nodiscard]] static engine::core::ConfigResult<PhysicsStudioConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		const auto optionalBool = [&]( std::string_view key, bool fallback ) -> bool {
			return obj.contains( key ) ? r.requireBool( key ) : fallback;
		};
		PhysicsStudioConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.defaultBodyReserve = r.requireUint( "default_body_reserve", 1u, 1000000u );
		cfg.defaultGravityMps2 = r.requireFloat( "default_gravity_mps2", -1000.0f, 1000.0f );
		cfg.defaultSubsteps = r.requireUint( "default_substeps", 1u, 64u );
		cfg.useTgsSoftAsPrimary = r.requireBool( "use_tgs_soft_as_primary" );
		cfg.enableParallelSolver = r.requireBool( "enable_parallel_solver" );
		cfg.enableTgsSoftCcd = r.requireBool( "enable_tgs_soft_ccd" );
		cfg.enableFeatherstone = r.requireBool( "enable_featherstone" );
		cfg.enableXpbdSoftBody = r.requireBool( "enable_xpbd_soft_body" );
		cfg.enableMpmContinuum = r.requireBool( "enable_mpm_continuum" );
		cfg.enableSceneQueries = r.requireBool( "enable_scene_queries" );
		cfg.enableGpuCollision = r.requireBool( "enable_gpu_collision" );
		cfg.enableRagdoll = r.requireBool( "enable_ragdoll" );
		cfg.enableTerrainIk = r.requireBool( "enable_terrain_ik" );
		cfg.enableApicFluids = r.requireBool( "enable_apic_fluids" );
		cfg.enableSurfaceLiquidField = optionalBool( "enable_surface_liquid_field", false );
		cfg.enableDecayAndAging = optionalBool( "enable_decay_and_aging", false );
		cfg.enableNestedDeformationClipmap = optionalBool( "enable_nested_deformation_clipmap", false );
		cfg.enableSurfaceDentGouge = optionalBool( "enable_surface_dent_gouge", false );
		cfg.enableCompressibleBlastField = optionalBool( "enable_compressible_blast_field", false );
		cfg.enableAeroVortexField = optionalBool( "enable_aero_vortex_field", false );
		cfg.enableOceanSpectrumCoupler = optionalBool( "enable_ocean_spectrum_coupler", false );
		cfg.enableSparseFluidVdb = optionalBool( "enable_sparse_fluid_vdb", false );
		cfg.enableCosseratRopesAndEm = optionalBool( "enable_cosserat_ropes_and_em", false );
		cfg.enableVehiclesAndMachinery = optionalBool( "enable_vehicles_and_machinery", false );
		cfg.enableBallisticsAndFirearms = optionalBool( "enable_ballistics_and_firearms", false );
		cfg.enableExplosionsAndFragmentation = optionalBool( "enable_explosions_and_fragmentation", false );
		cfg.enableAnatomicalRagdoll = optionalBool( "enable_anatomical_ragdoll", false );
		cfg.enableEuphoriaBalance = optionalBool( "enable_euphoria_balance", false );
		cfg.enableCrowdRagdollPool = optionalBool( "enable_crowd_ragdoll_pool", false );
		cfg.enableMeshSdfBuoyancy = optionalBool( "enable_mesh_sdf_buoyancy", false );
		cfg.enableIpcBarrierContact = optionalBool( "enable_ipc_barrier_contact", false );
		cfg.enableUnifiedMultiphysicsCoupler = optionalBool( "enable_unified_multiphysics_coupler", false );
		cfg.enableExactIslandSymplectic = optionalBool( "enable_exact_island_symplectic", false );
		cfg.enableDeterministicLargeWorld = optionalBool( "enable_deterministic_large_world", false );
		cfg.enableHyperelasticFemSlicing = optionalBool( "enable_hyperelastic_fem_slicing", false );
		cfg.enableDifferentiablePhysics = optionalBool( "enable_differentiable_physics", false );
		cfg.enableModalVibroAcoustics = optionalBool( "enable_modal_vibro_acoustics", false );
		cfg.enableGranularTerramechanics = optionalBool( "enable_granular_terramechanics", false );
		cfg.enableFlightAeroSurface = optionalBool( "enable_flight_aero_surface", false );
		cfg.enableNavalHydrodynamics = optionalBool( "enable_naval_hydrodynamics", false );
		cfg.enableThermodynamicsFire = optionalBool( "enable_thermodynamics_fire", false );
		cfg.enableElectromechanicsCircuit = optionalBool( "enable_electromechanics_circuit", false );
		cfg.enableInteractiveBioSlicing = optionalBool( "enable_interactive_bio_slicing", false );
		cfg.enableNonEuclideanMultiFrame = optionalBool( "enable_non_euclidean_multi_frame", false );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<PhysicsStudioConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<PhysicsStudioConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PhysicsStudioConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PhysicsStudioConfig>( "API/PhysicsStudio" );
	}
};

// ============================================================================
// Unit-Safe Physics Query & Body Handle Results
// ============================================================================
struct RigidBodyHandle {
	static constexpr uint32_t kInvalidSlot = UINT32_MAX;
	uint32_t slot = kInvalidSlot;
	bool inTgsSolver = true;

	[[nodiscard]] constexpr bool valid() const noexcept { return slot != kInvalidSlot; }
};

struct RaycastHitMeters {
	bool hit = false;
	bool startedPenetrating = false;
	uint64_t colliderId = 0u;
	uint32_t colliderIndex = UINT32_MAX;
	engine::units::Meters distance{ 0.0f };
	engine::units::Pos3Meters point{};
	simd_float3 normal{ 0.0f, 0.0f, 1.0f };
};

// Pure C++20 opt-in runtime state holders for GPU-driven fluid/buoyancy frontier subsystems.
struct OceanSpectrumCouplerRuntime {
	engine::physics::fluids::frontier::OceanSpectrumCouplerConfig config{};
	float simTimeSec = 0.0f;
	bool autoAdvanceTime = true;

	explicit OceanSpectrumCouplerRuntime(
		const engine::physics::fluids::frontier::OceanSpectrumCouplerConfig& cfg ) noexcept
		: config( cfg ) {}

	[[nodiscard]] float significantWaveHeightM() const noexcept {
		return engine::physics::fluids::frontier::jonswapAnalyticalHsM( config.windSpeedMps, config.fetchM );
	}

	[[nodiscard]] engine::physics::fluids::frontier::OceanMemoryFootprint memoryFootprint() const noexcept {
		return engine::physics::fluids::frontier::computeOceanMemoryFootprint( config );
	}

	[[nodiscard]] std::vector<engine::physics::fluids::frontier::OceanSpectrumParams> buildCascadeParams() const {
		return engine::physics::fluids::frontier::makeOceanCascadeParams( config, simTimeSec );
	}
};

struct SparseFluidVdbRuntime {
	engine::physics::fluids::frontier::SparseFluidVdbConfig config{};
	engine::physics::fluids::frontier::VdbVec3 originM{ 0.0f, 0.0f, 0.0f };
	uint32_t stepIndex = 0u;

	explicit SparseFluidVdbRuntime( const engine::physics::fluids::frontier::SparseFluidVdbConfig& cfg ) noexcept
		: config( cfg ) {}

	[[nodiscard]] engine::physics::fluids::frontier::VdbSimParams
	makeSimParams( uint32_t activeEmitters = 0u, uint32_t activeProbes = 0u ) const noexcept {
		return engine::physics::fluids::frontier::makeVdbSimParams( config, originM, activeEmitters, activeProbes,
																	stepIndex );
	}

	[[nodiscard]] engine::physics::fluids::frontier::SparseVdbMemoryFootprint
	memoryFootprint( uint32_t activeBricks = 0u ) const noexcept {
		return engine::physics::fluids::frontier::computeSparseVdbMemoryFootprint( config, activeBricks );
	}
};

struct MeshSdfBuoyancyRuntime {
	engine::physics::rigid::frontier::MeshSdfBuoyancyColliderConfig config{};
	engine::physics::rigid::frontier::ActiveEdgeTriMesh triMesh;
	engine::physics::rigid::frontier::VolumetricSdfField sdfField;
	engine::physics::rigid::frontier::DynamicWaveField waveField{};

	explicit MeshSdfBuoyancyRuntime(
		const engine::physics::rigid::frontier::MeshSdfBuoyancyColliderConfig& cfg ) noexcept
		: config( cfg ), triMesh( cfg ), sdfField( cfg ) {}
};

// Pure C++20 opt-in runtime bundle holders for multi-solver Physics/FrontierNext Wave B/C modules.
struct HyperelasticFemAndSlicingRuntime {
	engine::physics::frontier::HyperelasticFemAndDynamicSlicingConfig config{};
	engine::physics::frontier::HyperelasticFemSolver femSolver{};
	engine::physics::frontier::SweptBladeSlicer bladeSlicer{};

	explicit HyperelasticFemAndSlicingRuntime(
		const engine::physics::frontier::HyperelasticFemAndDynamicSlicingConfig& cfg )
		: config( cfg ) {
		femSolver.initialize( cfg );
		bladeSlicer.initialize( cfg );
	}
};

struct FlightAndAeroSurfaceRuntime {
	engine::physics::frontier::FlightAndAeroSurfacePhysicsConfig config{};
	engine::physics::frontier::FixedWingFlightSolver fixedWing{};
	engine::physics::frontier::RotorcraftBemtSolver rotorcraft{};
	engine::physics::frontier::AeroClothPatchSolver aeroCloth{};

	explicit FlightAndAeroSurfaceRuntime(
		const engine::physics::frontier::FlightAndAeroSurfacePhysicsConfig& cfg )
		: config( cfg ) {
		fixedWing.init( cfg );
		rotorcraft.init( cfg );
		aeroCloth.init( cfg );
	}

	void shutdown() noexcept { aeroCloth.shutdown(); }
};

struct InteractiveBioAndSlicingRuntime {
	engine::physics::frontier::InteractiveBioAndSlicingPhysicsConfig config{};
	engine::physics::frontier::TendonGraspSolver tendonGrasp{};
	engine::physics::frontier::BladeContactMechanics bladeContact{};

	explicit InteractiveBioAndSlicingRuntime(
		const engine::physics::frontier::InteractiveBioAndSlicingPhysicsConfig& cfg ) noexcept
		: config( cfg ), tendonGrasp( cfg ), bladeContact( cfg ) {}
};

struct DetonationRecipeResult {
	engine::combat::ballistics::DetonationResult explosion{};
	bool injectedIntoExplosionEngine = false;
	bool injectedIntoBlastField = false;
	bool triggeredAeroShockwave = false;
	bool pushedFallbackBusImpulse = false;
	uint32_t crowdRagdollsDisturbed = 0u;
	float estimatedPeakOverpressurePa = 0.0f;
};

struct SurfaceLiquidDepositResult {
	bool depositedDirect = false;
	bool pushedToFieldBus = false;
	uint32_t cellX = 0u;
	uint32_t cellY = 0u;
};

#ifndef ORRA_ENGINE_API_OPAQUE_GPU_SLOT_DEFINED
#define ORRA_ENGINE_API_OPAQUE_GPU_SLOT_DEFINED
struct OpaqueGpuSlot {
	void* ptr = nullptr;
	void ( *destroy )( void* ) noexcept = nullptr;

	OpaqueGpuSlot() noexcept = default;
	~OpaqueGpuSlot() noexcept { reset(); }
	OpaqueGpuSlot( const OpaqueGpuSlot& ) = delete;
	OpaqueGpuSlot& operator=( const OpaqueGpuSlot& ) = delete;
	OpaqueGpuSlot( OpaqueGpuSlot&& other ) noexcept
		: ptr( std::exchange( other.ptr, nullptr ) ), destroy( std::exchange( other.destroy, nullptr ) ) {}
	OpaqueGpuSlot& operator=( OpaqueGpuSlot&& other ) noexcept {
		if ( this != &other ) {
			reset();
			ptr = std::exchange( other.ptr, nullptr );
			destroy = std::exchange( other.destroy, nullptr );
		}
		return *this;
	}

	void reset() noexcept {
		if ( ptr != nullptr ) {
			void* const p = std::exchange( ptr, nullptr );
			void ( *const fn )( void* ) noexcept = std::exchange( destroy, nullptr );
			if ( fn != nullptr ) {
				fn( p );
			}
		} else {
			destroy = nullptr;
		}
	}

	[[nodiscard]] bool hasValue() const noexcept { return ptr != nullptr; }
};
static_assert( sizeof( OpaqueGpuSlot ) == 2u * sizeof( void* ),
			   "OpaqueGpuSlot must have identical 16-byte layout across C++ and ObjC++ TUs" );
#endif

// ============================================================================
// PhysicsStudio: Unified Unit-Safe Facade Over Rigid, Articulated, Soft-Body,
// Continuum, Scene Query, Ragdoll, Terrain-IK & Fluid Systems (Zero-Cost Opt-In)
// ============================================================================
class PhysicsStudio {
	PhysicsStudioConfig studioCfg_{};
	engine::core::ConfigRegistry* configRegistry_ = nullptr;
	engine::core::fields::PhysicalFieldBus* fieldBus_ = nullptr;
	engine::units::GravityVector gravity_ = engine::units::GravityVector::earthStandard();
	bool initialized_ = false;
	uint64_t nextBodyId_ = 1u;
	uint64_t nextColliderId_ = 1u;
	uint32_t nextDetonationSeed_ = 1u;
	uint32_t nextFirearmSeed_ = 1u;
	bool blastFieldHasActivity_ = false;
	bool anatomicalRagdollCfgLoaded_ = false;
	bool euphoriaCfgLoaded_ = false;

	// Core loaded configs
	engine::physics::rigid::ParallelSolverConfig parallelCfg_{};
	engine::physics::rigid::JointsConfig jointsCfg_{};
	engine::physics::collision::Qbvh4Config qbvhCfg_{};
	engine::physics::collision::GjkEpaConfig gjkEpaCfg_{};

	// Opt-in frontier / domain configs (loaded only when enabled!)
	engine::physics::rigid::frontier::TgsSoftCcdSolverConfig tgsCfg_{};
	engine::physics::rigid::frontier::FeatherstoneArticulationConfig featherstoneCfg_{};
	engine::physics::frontier::XpbdSoftBodyClothConfig xpbdCfg_{};
	engine::physics::frontier::MpmContinuumConfig mpmCfg_{};
	engine::physics::collision::frontier::ScrewCcdAndSceneQueriesConfig sceneQueryCfg_{};
	engine::physics::collision::frontier::GpuCollisionPipelineConfig gpuCollisionCfg_{};
	engine::physics::ragdoll::ArticulatedRagdollConfig ragdollCfg_{};
	engine::physics::ik::TerrainIkConfig terrainIkCfg_{};
	engine::physics::fluids::FluidGasComputeConfig fluidGasCfg_{};
	engine::physics::fluids::frontier::ApicFlipLiquidConfig apicCfg_{};
	engine::physics::fluids::frontier::SurfaceLiquidFieldConfig surfaceLiquidCfg_{};
	engine::physics::deformation::multiscale::DecayAndAgingDeformationConfig decayCfg_{};
	engine::physics::deformation::multiscale::NestedDeformationClipmapConfig nestedClipmapCfg_{};
	engine::physics::deformation::multiscale::SurfaceDentGougeConfig surfaceDentCfg_{};
	engine::physics::frontier::CompressibleBlastFieldConfig blastFieldCfg_{};
	engine::physics::frontier::AeroVortexFieldConfig aeroVortexCfg_{};
	engine::physics::fluids::frontier::OceanSpectrumCouplerConfig oceanSpectrumCfg_{};
	engine::physics::fluids::frontier::SparseFluidVdbConfig sparseFluidVdbCfg_{};
	engine::physics::fields::CosseratRopesAndElectromagnetismConfig cosseratCfg_{};
	engine::physics::vehicles::VehicleAndMachineryDynamicsConfig vehicleCfg_{};
	engine::combat::ballistics::BallisticsAndFirearmsConfig ballisticsCfg_{};
	engine::combat::ballistics::ExplosionsAndFragmentationConfig explosionsCfg_{};
	engine::physics::ragdoll::frontier::AnatomicalRagdollConstraintsConfig anatomicalRagdollCfg_{};
	engine::physics::ragdoll::frontier::EuphoriaBalanceControllerConfig euphoriaCfg_{};
	engine::physics::ragdoll::frontier::PoseMatchedGetUpAndCrowdConfig crowdRagdollCfg_{};
	engine::physics::rigid::frontier::MeshSdfBuoyancyColliderConfig meshSdfBuoyancyCfg_{};

	// Opt-in Physics/FrontierNext Waves A-C configs (loaded only when enabled!)
	engine::physics::frontier::IpcBarrierContactSolverConfig ipcBarrierCfg_{};
	engine::physics::frontier::UnifiedMultiphysicsCouplerAndTribologyConfig unifiedCouplerCfg_{};
	engine::physics::frontier::ExactIslandAndSymplecticSolverConfig exactIslandCfg_{};
	engine::physics::frontier::DeterministicLargeWorldGpuPhysicsConfig largeWorldCfg_{};
	engine::physics::frontier::HyperelasticFemAndDynamicSlicingConfig hyperelasticFemCfg_{};
	engine::physics::frontier::DifferentiablePhysicsEngineConfig differentiableCfg_{};
	engine::physics::frontier::ModalVibroAcousticsConfig modalAcousticsCfg_{};
	engine::physics::frontier::GranularAndTerramechanicsConfig granularCfg_{};
	engine::physics::frontier::FlightAndAeroSurfacePhysicsConfig flightAeroCfg_{};
	engine::physics::frontier::NavalAndSubmergedHydrodynamicsConfig navalHydroCfg_{};
	engine::physics::frontier::ThermodynamicsAndFirePropagationConfig thermoFireCfg_{};
	engine::physics::frontier::ElectromechanicsAndCircuitPhysicsConfig electromechanicsCfg_{};
	engine::physics::frontier::InteractiveBioAndSlicingPhysicsConfig interactiveBioCfg_{};
	engine::physics::frontier::NonEuclideanAndMultiFramePhysicsConfig nonEuclideanCfg_{};

	// Default environments for coupled decay and crowd ragdoll stepping
	engine::physics::deformation::multiscale::DecayEnvironmentCatalyst decayEnv_{};
	engine::physics::ragdoll::frontier::EnvironmentSurfaceQuery crowdRagdollEnv_{};

	// Strictly opt-in runtime subsystems (nullptr = 0 B allocated, 0 tick cycles!)
	struct TgsBodyImpulseMeta {
		simd_float3x3 localInvInertiaKgM2{};
		bool isDynamic = false;
	};
	std::vector<TgsBodyImpulseMeta> tgsBodyMeta_{};
	std::unique_ptr<engine::physics::rigid::ParallelPhysicsWorld> parallelWorld_{};
	std::unique_ptr<engine::physics::rigid::frontier::TgsSoftCcdSolver> tgsSolver_{};
	std::unique_ptr<engine::physics::rigid::frontier::FeatherstoneArticulationWorld> featherstoneWorld_{};
	std::unique_ptr<engine::physics::frontier::XpbdSoftBodyClothSolver> xpbdSolver_{};
	std::unique_ptr<engine::physics::frontier::MpmParticleBatch> mpmBatch_{};
	std::unique_ptr<engine::physics::collision::frontier::SceneQueryWorld> sceneQueries_{};
	std::unique_ptr<engine::physics::collision::frontier::CharacterMoveWorkspace> moveWorkspace_{};
	std::unique_ptr<engine::physics::ragdoll::ArticulatedRigSystem> ragdollSystem_{};
	std::unique_ptr<engine::physics::ik::TerrainIkSolver> terrainIkSolver_{};
	std::unique_ptr<engine::physics::ik::TerrainProbeScene> terrainProbeScene_{};
	std::unique_ptr<engine::physics::fluids::frontier::SurfaceLiquidField> surfaceLiquid_{};
	std::unique_ptr<engine::physics::deformation::multiscale::DecayMechanismCatalog> decayCatalog_{};
	std::unique_ptr<engine::physics::deformation::multiscale::DecayDeformationField> decayField_{};
	std::unique_ptr<engine::physics::deformation::multiscale::NestedDeformationClipmapSystem> nestedClipmap_{};
	std::unique_ptr<engine::physics::deformation::multiscale::ObjectSurfaceDentField> surfaceDentField_{};
	std::unique_ptr<engine::physics::frontier::CompressibleBlastFieldSolver> blastField_{};
	std::unique_ptr<engine::physics::frontier::AeroVortexFieldSolver> aeroVortex_{};
	std::unique_ptr<OceanSpectrumCouplerRuntime> oceanSpectrum_{};
	std::unique_ptr<SparseFluidVdbRuntime> sparseFluidVdb_{};
	std::unique_ptr<engine::physics::fields::CosseratAndElectromagnetismWorld> cosseratWorld_{};
	std::unique_ptr<engine::physics::vehicles::VehicleAndMachineryWorld> vehicleWorld_{};
	std::unique_ptr<engine::combat::ballistics::BallisticsEngine> ballistics_{};
	std::unique_ptr<engine::combat::ballistics::ExplosionEngine> explosionEngine_{};
	std::unique_ptr<engine::physics::ragdoll::frontier::BiomechanicalToneSolver> anatomicalRagdollTone_{};
	std::unique_ptr<engine::physics::ragdoll::frontier::EuphoriaBalanceController> euphoriaBalance_{};
	std::unique_ptr<engine::physics::ragdoll::frontier::CrowdRagdollPool> crowdRagdollPool_{};
	std::unique_ptr<MeshSdfBuoyancyRuntime> meshSdfBuoyancy_{};

	// Opt-in Physics/FrontierNext Waves A-C CPU runtime slots (nullptr = 0 B heap, 0 B VRAM, 0 tick cycles!)
	std::unique_ptr<engine::physics::frontier::IpcBarrierContactSolver> ipcBarrierSolver_{};
	std::unique_ptr<engine::physics::frontier::UnifiedMultiphysicsCouplerAndTribology> unifiedCoupler_{};
	std::unique_ptr<engine::physics::frontier::ExactIslandAndSymplecticSolver> exactIslandSolver_{};
	std::unique_ptr<engine::physics::frontier::LargeWorldIslandController> largeWorldIsland_{};
	std::unique_ptr<HyperelasticFemAndSlicingRuntime> hyperelasticFemSlicing_{};
	std::unique_ptr<engine::physics::frontier::DifferentiablePhysicsEngine> differentiablePhysics_{};
	std::unique_ptr<engine::physics::frontier::ModalVibroAcousticsEngine> modalAcoustics_{};
	std::unique_ptr<engine::physics::frontier::GranularAndTerramechanicsEngine> granularTerramechanics_{};
	std::unique_ptr<FlightAndAeroSurfaceRuntime> flightAeroSurface_{};
	std::unique_ptr<engine::physics::frontier::NavalAndSubmergedHydrodynamicsEngine> navalHydrodynamics_{};
	std::unique_ptr<engine::physics::frontier::ThermodynamicsFireSolver> thermoFire_{};
	std::unique_ptr<engine::physics::frontier::ElectromechanicsCircuitSolver> electromechanics_{};
	std::unique_ptr<InteractiveBioAndSlicingRuntime> interactiveBioSlicing_{};
	std::unique_ptr<engine::physics::frontier::NonEuclideanPhysicsWorld> nonEuclideanWorld_{};
	OpaqueGpuSlot metalGpu_{};

#if defined( __OBJC__ ) && defined( __APPLE__ )
	struct MetalGpuState {
		std::unique_ptr<engine::physics::fluids::frontier::ApicLiquidGpuRunner> apicGpuRunner{};
		std::unique_ptr<engine::physics::frontier::IpcBarrierGpuDispatcher> ipcBarrierGpu{};
		std::unique_ptr<engine::physics::frontier::UnifiedTribologyGpuDispatcher> unifiedTribologyGpu{};
		std::unique_ptr<engine::physics::frontier::DeterministicLargeWorldGpuRunner> largeWorldGpu{};
		std::unique_ptr<engine::physics::frontier::HyperelasticFemGpuRunner> hyperelasticFemGpu{};
		std::unique_ptr<engine::physics::frontier::ModalVibroAcousticsGpuRunner> modalAcousticsGpu{};
		std::unique_ptr<engine::physics::frontier::GranularAndTerramechanicsGpuEngine> granularGpu{};
		std::unique_ptr<engine::physics::frontier::NavalAndSubmergedHydrodynamicsGpuEngine> navalHydroGpu{};
		std::unique_ptr<engine::physics::frontier::ThermodynamicsFireGpuRunner> thermoFireGpu{};

		~MetalGpuState() noexcept {
			apicGpuRunner.reset();
			if ( ipcBarrierGpu != nullptr ) {
				ipcBarrierGpu->release();
			}
			ipcBarrierGpu.reset();
			if ( unifiedTribologyGpu != nullptr ) {
				unifiedTribologyGpu->release();
			}
			unifiedTribologyGpu.reset();
			largeWorldGpu.reset();
			hyperelasticFemGpu.reset();
			modalAcousticsGpu.reset();
			if ( granularGpu != nullptr ) {
				granularGpu->shutdown();
			}
			granularGpu.reset();
			if ( navalHydroGpu != nullptr ) {
				navalHydroGpu->shutdown();
			}
			navalHydroGpu.reset();
			thermoFireGpu.reset();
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

	void resetAllSubsystems() noexcept {
		blastFieldHasActivity_ = false;
		anatomicalRagdollCfgLoaded_ = false;
		euphoriaCfgLoaded_ = false;
		tgsBodyMeta_.clear();
		metalGpu_.reset();
		nonEuclideanWorld_.reset();
		interactiveBioSlicing_.reset();
		electromechanics_.reset();
		thermoFire_.reset();
		if ( navalHydrodynamics_ != nullptr ) {
			navalHydrodynamics_->shutdown();
		}
		navalHydrodynamics_.reset();
		if ( flightAeroSurface_ != nullptr ) {
			flightAeroSurface_->shutdown();
		}
		flightAeroSurface_.reset();
		if ( granularTerramechanics_ != nullptr ) {
			granularTerramechanics_->shutdown();
		}
		granularTerramechanics_.reset();
		modalAcoustics_.reset();
		differentiablePhysics_.reset();
		hyperelasticFemSlicing_.reset();
		largeWorldIsland_.reset();
		exactIslandSolver_.reset();
		if ( unifiedCoupler_ != nullptr ) {
			unifiedCoupler_->releaseStorage();
		}
		unifiedCoupler_.reset();
		ipcBarrierSolver_.reset();

		parallelWorld_.reset();
		tgsSolver_.reset();
		featherstoneWorld_.reset();
		xpbdSolver_.reset();
		mpmBatch_.reset();
		sceneQueries_.reset();
		moveWorkspace_.reset();
		ragdollSystem_.reset();
		terrainIkSolver_.reset();
		terrainProbeScene_.reset();
		surfaceLiquid_.reset();
		decayField_.reset();
		decayCatalog_.reset();
		nestedClipmap_.reset();
		surfaceDentField_.reset();
		blastField_.reset();
		aeroVortex_.reset();
		oceanSpectrum_.reset();
		sparseFluidVdb_.reset();
		cosseratWorld_.reset();
		vehicleWorld_.reset();
		ballistics_.reset();
		explosionEngine_.reset();
		anatomicalRagdollTone_.reset();
		euphoriaBalance_.reset();
		crowdRagdollPool_.reset();
		meshSdfBuoyancy_.reset();
	}

	[[nodiscard]] engine::core::ConfigRegistry*
	resolveRegistry( engine::core::ConfigRegistry* overrideReg ) const noexcept {
		return overrideReg != nullptr ? overrideReg : configRegistry_;
	}

	[[nodiscard]] bool hasActiveAeroShockwave() const noexcept {
		if ( aeroVortex_ == nullptr ) {
			return false;
		}
		for ( const auto& sw : aeroVortex_->shockwaves() ) {
			if ( sw.radiiAndActive.z > 0.0f ) {
				return true;
			}
		}
		return false;
	}

	void detachAllFromCurrentBus() noexcept {
		if ( surfaceLiquid_ != nullptr ) {
			surfaceLiquid_->detachFromBus();
		}
		if ( blastField_ != nullptr ) {
			blastField_->detachFromFieldBus();
		}
		if ( aeroVortex_ != nullptr ) {
			aeroVortex_->detachFromFieldBus();
		}
		if ( cosseratWorld_ != nullptr ) {
			cosseratWorld_->detachThermalProducer();
		}
		if ( vehicleWorld_ != nullptr ) {
			vehicleWorld_->attachPhysicalFieldBus( nullptr );
		}
		if ( explosionEngine_ != nullptr && fieldBus_ != nullptr ) {
			explosionEngine_->detachFromFieldBus( *fieldBus_ );
		}
	}

	void attachAllToCurrentBus() noexcept {
		if ( fieldBus_ == nullptr ) {
			return;
		}
		if ( surfaceLiquid_ != nullptr && surfaceLiquid_->isActive() ) {
			(void)surfaceLiquid_->attachToBus( *fieldBus_ );
		}
		if ( blastField_ != nullptr ) {
			(void)blastField_->attachToFieldBus( *fieldBus_ );
		}
		if ( aeroVortex_ != nullptr ) {
			(void)aeroVortex_->attachToFieldBus( *fieldBus_ );
		}
		if ( cosseratWorld_ != nullptr ) {
			(void)cosseratWorld_->attachThermalProducer( *fieldBus_ );
		}
		if ( vehicleWorld_ != nullptr ) {
			vehicleWorld_->attachPhysicalFieldBus( fieldBus_ );
		}
		if ( explosionEngine_ != nullptr ) {
			explosionEngine_->attachToFieldBus( *fieldBus_ );
		}
	}

public:
	class RigidBodyBuilder {
		PhysicsStudio* studio_ = nullptr;
		engine::physics::collision::ConvexShape shape_ =
			engine::physics::collision::ConvexShape::makeBox( simd_float3{ 50.0f, 50.0f, 50.0f } );
		engine::units::Pos3Meters posM_{};
		simd_float4 rot_ = engine::physics::rigid::identity;
		engine::units::Vel3Mps velMps_{};
		float densityKgM3_ = 1000.0f;
		float explicitMassKg_ = 0.0f;
		float friction_ = 0.6f;
		float restitution_ = 0.1f;
		bool isStatic_ = false;
		bool isKinematic_ = false;
		bool enableCcd_ = true;
		bool forceParallelWorld_ = false;
		bool forceTgsSolver_ = false;
		uint64_t explicitId_ = 0u;

	public:
		explicit RigidBodyBuilder( PhysicsStudio& studio ) noexcept : studio_( &studio ) {}

		RigidBodyBuilder& box( engine::units::Meters halfX, engine::units::Meters halfY,
							   engine::units::Meters halfZ ) noexcept {
			shape_ = engine::physics::collision::ConvexShape::makeBox( simd_float3{
				halfX.toCentimeters().raw(), halfY.toCentimeters().raw(), halfZ.toCentimeters().raw() } );
			return *this;
		}

		RigidBodyBuilder& sphere( engine::units::Meters radius ) noexcept {
			shape_ = engine::physics::collision::ConvexShape::makeSphere( radius.toCentimeters().raw() );
			return *this;
		}

		RigidBodyBuilder& capsule( engine::units::Meters radius, engine::units::Meters halfHeight,
								   simd_float3 localAxis = simd_float3{ 0.0f, 0.0f, 1.0f } ) noexcept {
			shape_ = engine::physics::collision::ConvexShape::makeCapsule(
				radius.toCentimeters().raw(), halfHeight.toCentimeters().raw(), localAxis );
			return *this;
		}

		RigidBodyBuilder& at( engine::units::Pos3Meters posM ) noexcept {
			posM_ = posM;
			return *this;
		}

		RigidBodyBuilder& withRotation( simd_float4 quatXYZW ) noexcept {
			rot_ = quatXYZW;
			return *this;
		}

		RigidBodyBuilder& withVelocity( engine::units::Vel3Mps velMps ) noexcept {
			velMps_ = velMps;
			return *this;
		}

		RigidBodyBuilder& withMass( engine::units::Kilograms massKg ) noexcept {
			explicitMassKg_ = std::max( 0.0f, massKg.raw() );
			return *this;
		}

		RigidBodyBuilder& withDensity( float densityKgM3 ) noexcept {
			densityKgM3_ = std::max( 1.0f, densityKgM3 );
			return *this;
		}

		RigidBodyBuilder& friction( float mu ) noexcept {
			friction_ = std::max( 0.0f, mu );
			return *this;
		}

		RigidBodyBuilder& restitution( float e ) noexcept {
			restitution_ = std::clamp( e, 0.0f, 1.0f );
			return *this;
		}

		RigidBodyBuilder& staticBody( bool v = true ) noexcept {
			isStatic_ = v;
			return *this;
		}

		RigidBodyBuilder& kinematicBody( bool v = true ) noexcept {
			isKinematic_ = v;
			return *this;
		}

		RigidBodyBuilder& withCcd( bool v = true ) noexcept {
			enableCcd_ = v;
			return *this;
		}

		RigidBodyBuilder& withId( uint64_t bodyId ) noexcept {
			explicitId_ = bodyId;
			return *this;
		}

		RigidBodyBuilder& inTgsSolver() noexcept {
			forceTgsSolver_ = true;
			forceParallelWorld_ = false;
			return *this;
		}

		RigidBodyBuilder& inParallelSolver() noexcept {
			forceParallelWorld_ = true;
			forceTgsSolver_ = false;
			return *this;
		}

		[[nodiscard]] StudioResult<RigidBodyHandle> finish() {
			if ( studio_ == nullptr || !studio_->initialized_ ) {
				return studioErr<RigidBodyHandle>( StudioError{
					StudioErrorCode::NotInitialized, "PhysicsStudio", "PhysicsStudio is not initialized" } );
			}
			const bool targetTgs = forceTgsSolver_ ||
								   ( !forceParallelWorld_ && studio_->studioCfg_.useTgsSoftAsPrimary &&
									 studio_->tgsSolver_ != nullptr ) ||
								   ( !forceParallelWorld_ && studio_->parallelWorld_ == nullptr &&
									 studio_->tgsSolver_ != nullptr );
			const uint64_t assignedId = explicitId_ != 0u ? explicitId_ : studio_->nextBodyId_++;
			const simd_float3 posCm = posM_.toCm().raw();

			if ( targetTgs ) {
				if ( studio_->tgsSolver_ == nullptr ) {
					return studioErr<RigidBodyHandle>(
						StudioError{ StudioErrorCode::PhysicsFailure, "PhysicsStudio.TgsSoftCcd",
									 "TgsSoftCcdSolver is not enabled in PhysicsStudioConfig" } );
				}
				engine::physics::rigid::frontier::TgsBodyDesc desc{};
				desc.id = assignedId;
				desc.shape = shape_;
				desc.positionCm = posCm;
				desc.rotation = rot_;
				desc.velocityMps = velMps_.raw();
				desc.densityKgM3 = densityKgM3_;
				desc.explicitMassKg = explicitMassKg_;
				desc.friction = friction_;
				desc.restitution = restitution_;
				desc.isStatic = isStatic_;
				desc.isKinematic = isKinematic_;
				desc.enableCcd = enableCcd_;
				const uint32_t slot = studio_->tgsSolver_->addBody( desc );
				engine::physics::collision::MassProperties mp = shape_.computeMassProperties( densityKgM3_ );
				if ( explicitMassKg_ > 0.0f ) {
					const float scale = explicitMassKg_ / std::max( 1e-6f, mp.massKg );
					mp.massKg = explicitMassKg_;
					for ( int c = 0; c < 3; ++c ) {
						mp.inertiaKgM2.columns[c] *= scale;
					}
					mp.invInertiaKgM2 = engine::physics::collision::gjk_math::safeInverse3x3( mp.inertiaKgM2 );
				}
				if ( studio_->tgsBodyMeta_.size() <= size_t( slot ) ) {
					studio_->tgsBodyMeta_.resize( size_t( slot ) + 1u );
				}
				studio_->tgsBodyMeta_[slot] =
					TgsBodyImpulseMeta{ mp.invInertiaKgM2, !isStatic_ && !isKinematic_ };
				return studioOk<RigidBodyHandle>( RigidBodyHandle{ slot, true } );
			}

			if ( studio_->parallelWorld_ == nullptr ) {
				return studioErr<RigidBodyHandle>(
					StudioError{ StudioErrorCode::PhysicsFailure, "PhysicsStudio.ParallelSolver",
								 "Neither TgsSoftCcdSolver nor ParallelPhysicsWorld is enabled" } );
			}
			const uint32_t slot =
				studio_->parallelWorld_->addBody( shape_, posCm, rot_, densityKgM3_, isStatic_, isKinematic_,
												  friction_, restitution_, assignedId );
			{
				auto& s = studio_->parallelWorld_->storage();
				if ( slot < s.count ) {
					if ( explicitMassKg_ > 0.0f ) {
						const float targetMass = std::max( 1e-4f, explicitMassKg_ );
						const float scale = targetMass / std::max( 1e-6f, s.massKg[slot] );
						s.massKg[slot] = targetMass;
						for ( int c = 0; c < 3; ++c ) {
							s.localInertia[slot].columns[c] *= scale;
						}
						s.localInvInertia[slot] =
							engine::physics::collision::gjk_math::safeInverse3x3( s.localInertia[slot] );
						if ( !isStatic_ && !isKinematic_ ) {
							s.invMass[slot] = 1.0f / targetMass;
						}
						s.refreshWorldInertia( slot );
					}
					if ( !isStatic_ && !isKinematic_ && simd_length_squared( velMps_.raw() ) > 0.0f ) {
						s.velX[slot] = velMps_.raw().x;
						s.velY[slot] = velMps_.raw().y;
						s.velZ[slot] = velMps_.raw().z;
					}
				}
			}
			return studioOk<RigidBodyHandle>( RigidBodyHandle{ slot, false } );
		}
	};

	PhysicsStudio() = default;
	~PhysicsStudio() noexcept {
		shutdown();
		unbindPhysicalFieldBus();
	}
	PhysicsStudio( const PhysicsStudio& ) = delete;
	PhysicsStudio& operator=( const PhysicsStudio& ) = delete;
	PhysicsStudio( PhysicsStudio&& ) = delete;
	PhysicsStudio& operator=( PhysicsStudio&& ) = delete;

	void shutdown() noexcept {
		detachAllFromCurrentBus();
		resetAllSubsystems();
		initialized_ = false;
	}

	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( engine::core::ConfigRegistry& registry ) {
		detachAllFromCurrentBus();
		initialized_ = false;
		configRegistry_ = &registry;
		resetAllSubsystems();

		auto bundle =
			engine::core::loadConfigBundle<PhysicsStudioConfig, engine::physics::rigid::ParallelSolverConfig,
										   engine::physics::rigid::JointsConfig,
										   engine::physics::collision::Qbvh4Config,
										   engine::physics::collision::GjkEpaConfig>( registry );
		if ( !bundle ) {
			return studioConfigErr<engine::fx::Unit>( "PhysicsStudio", std::move( bundle ).error() );
		}
		studioCfg_ = std::get<PhysicsStudioConfig>( bundle.value() );
		parallelCfg_ = std::get<engine::physics::rigid::ParallelSolverConfig>( bundle.value() );
		jointsCfg_ = std::get<engine::physics::rigid::JointsConfig>( bundle.value() );
		qbvhCfg_ = std::get<engine::physics::collision::Qbvh4Config>( bundle.value() );
		gjkEpaCfg_ = std::get<engine::physics::collision::GjkEpaConfig>( bundle.value() );
		gravity_ = engine::units::GravityVector::fromSignedZAccelMps2( studioCfg_.defaultGravityMps2 );

		if ( studioCfg_.enableParallelSolver ) {
			parallelWorld_ = std::make_unique<engine::physics::rigid::ParallelPhysicsWorld>( qbvhCfg_ );
			parallelWorld_->reserve( studioCfg_.defaultBodyReserve );
		}

		if ( studioCfg_.enableTgsSoftCcd ) {
			auto cfg =
				engine::core::loadConfig<engine::physics::rigid::frontier::TgsSoftCcdSolverConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "PhysicsStudio.TgsSoftCcd",
														  std::move( cfg ).error() );
			}
			tgsCfg_ = cfg.value();
			tgsCfg_.gravityMps2 = gravity_.signedMps2();
			tgsCfg_.substepsPerFrame = std::max<uint32_t>( 1u, studioCfg_.defaultSubsteps );
			tgsCfg_.initialBodyCapacity =
				std::max( tgsCfg_.initialBodyCapacity, studioCfg_.defaultBodyReserve );
			tgsSolver_ = std::make_unique<engine::physics::rigid::frontier::TgsSoftCcdSolver>( tgsCfg_ );
			tgsSolver_->reserveFromConfig();
			tgsBodyMeta_.reserve( tgsCfg_.initialBodyCapacity );
		}

		if ( studioCfg_.enableFeatherstone ) {
			auto cfg =
				engine::core::loadConfig<engine::physics::rigid::frontier::FeatherstoneArticulationConfig>(
					registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "PhysicsStudio.Featherstone",
														  std::move( cfg ).error() );
			}
			featherstoneCfg_ = cfg.value();
			featherstoneCfg_.gravityMps2 = gravity_.signedMps2();
			featherstoneWorld_ =
				std::make_unique<engine::physics::rigid::frontier::FeatherstoneArticulationWorld>(
					featherstoneCfg_ );
		}

		if ( studioCfg_.enableXpbdSoftBody ) {
			auto cfg = engine::core::loadConfig<engine::physics::frontier::XpbdSoftBodyClothConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "PhysicsStudio.XpbdSoftBody",
														  std::move( cfg ).error() );
			}
			xpbdCfg_ = cfg.value();
			xpbdCfg_.gravityMps2 = gravity_.signedMps2();
			xpbdSolver_ = std::make_unique<engine::physics::frontier::XpbdSoftBodyClothSolver>( xpbdCfg_ );
		}

		if ( studioCfg_.enableMpmContinuum ) {
			auto cfg = engine::core::loadConfig<engine::physics::frontier::MpmContinuumConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "PhysicsStudio.MpmContinuum",
														  std::move( cfg ).error() );
			}
			mpmCfg_ = cfg.value();
			mpmCfg_.gravityMps2 = gravity_.signedMps2();
			mpmBatch_ = std::make_unique<engine::physics::frontier::MpmParticleBatch>();
		}

		if ( studioCfg_.enableSceneQueries ) {
			auto cfg =
				engine::core::loadConfig<engine::physics::collision::frontier::ScrewCcdAndSceneQueriesConfig>(
					registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "PhysicsStudio.SceneQueries",
														  std::move( cfg ).error() );
			}
			sceneQueryCfg_ = cfg.value();
			sceneQueries_ =
				std::make_unique<engine::physics::collision::frontier::SceneQueryWorld>( sceneQueryCfg_ );
			moveWorkspace_ = std::make_unique<engine::physics::collision::frontier::CharacterMoveWorkspace>(
				sceneQueryCfg_ );
		}

		if ( studioCfg_.enableGpuCollision ) {
			auto cfg =
				engine::core::loadConfig<engine::physics::collision::frontier::GpuCollisionPipelineConfig>(
					registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "PhysicsStudio.GpuCollision",
														  std::move( cfg ).error() );
			}
			gpuCollisionCfg_ = cfg.value();
		}

		if ( studioCfg_.enableRagdoll ) {
			auto cfg = engine::core::loadConfig<engine::physics::ragdoll::ArticulatedRagdollConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "PhysicsStudio.Ragdoll", std::move( cfg ).error() );
			}
			ragdollCfg_ = cfg.value();
			ragdollSystem_ = std::make_unique<engine::physics::ragdoll::ArticulatedRigSystem>();
		}

		if ( studioCfg_.enableTerrainIk ) {
			auto cfg = engine::core::loadConfig<engine::physics::ik::TerrainIkConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "PhysicsStudio.TerrainIk", std::move( cfg ).error() );
			}
			terrainIkCfg_ = cfg.value();
			terrainIkSolver_ = std::make_unique<engine::physics::ik::TerrainIkSolver>();
			terrainProbeScene_ = std::make_unique<engine::physics::ik::TerrainProbeScene>();
		}

		if ( studioCfg_.enableApicFluids ) {
			auto flCfg = engine::core::loadConfig<engine::physics::fluids::FluidGasComputeConfig>( registry );
			if ( !flCfg ) {
				return studioConfigErr<engine::fx::Unit>( "PhysicsStudio.FluidGas",
														  std::move( flCfg ).error() );
			}
			fluidGasCfg_ = flCfg.value();
			auto apCfg =
				engine::core::loadConfig<engine::physics::fluids::frontier::ApicFlipLiquidConfig>( registry );
			if ( !apCfg ) {
				return studioConfigErr<engine::fx::Unit>( "PhysicsStudio.ApicFluids",
														  std::move( apCfg ).error() );
			}
			apicCfg_ = apCfg.value();
			apicCfg_.gravityMps2 = gravity_.signedMps2();
		}

		initialized_ = true;

		// Rollback helper guaranteeing stale bridges are detached and all opt-ins torn down on any init failure.
		auto failOptInInit = [&]( StudioError err ) -> StudioResult<engine::fx::Unit> {
			detachAllFromCurrentBus();
			resetAllSubsystems();
			initialized_ = false;
			return studioErr<engine::fx::Unit>( std::move( err ) );
		};

		// Config-driven opt-in activation of frontier fluid, decay, blast, rope/EM, vehicle,
		// ballistics, explosion, anatomical/crowd ragdoll, and buoyancy subsystems (all default false).
		if ( studioCfg_.enableSurfaceLiquidField ) {
			if ( auto res = enableSurfaceLiquidField( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableDecayAndAging ) {
			if ( auto res = enableDecayAndAging( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableNestedDeformationClipmap ) {
			if ( auto res = enableNestedDeformationClipmap( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableSurfaceDentGouge ) {
			if ( auto res = enableSurfaceDentGouge( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableCompressibleBlastField ) {
			if ( auto res = enableCompressibleBlastField( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableAeroVortexField ) {
			if ( auto res = enableAeroVortexField( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableOceanSpectrumCoupler ) {
			if ( auto res = enableOceanSpectrumCoupler( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableSparseFluidVdb ) {
			if ( auto res = enableSparseFluidVdb( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableCosseratRopesAndEm ) {
			if ( auto res = enableCosseratRopesAndEm( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableVehiclesAndMachinery ) {
			if ( auto res = enableVehiclesAndMachinery( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableBallisticsAndFirearms ) {
			if ( auto res = enableBallisticsAndFirearms( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableExplosionsAndFragmentation ) {
			if ( auto res = enableExplosionsAndFragmentation( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableAnatomicalRagdoll ) {
			if ( auto res = enableAnatomicalRagdoll( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableEuphoriaBalance ) {
			if ( auto res = enableEuphoriaBalance( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableCrowdRagdollPool ) {
			if ( auto res = enableCrowdRagdollPool( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableMeshSdfBuoyancy ) {
			if ( auto res = enableMeshSdfBuoyancy( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}

		// Config-driven opt-in activation of Physics/FrontierNext Waves A-C (all default false).
		if ( studioCfg_.enableIpcBarrierContact ) {
			if ( auto res = enableIpcBarrierContact( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableUnifiedMultiphysicsCoupler ) {
			if ( auto res = enableUnifiedMultiphysicsCoupler( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableExactIslandSymplectic ) {
			if ( auto res = enableExactIslandSymplectic( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableDeterministicLargeWorld ) {
			if ( auto res = enableDeterministicLargeWorld( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableHyperelasticFemSlicing ) {
			if ( auto res = enableHyperelasticFemSlicing( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableDifferentiablePhysics ) {
			if ( auto res = enableDifferentiablePhysics( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableModalVibroAcoustics ) {
			if ( auto res = enableModalVibroAcoustics( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableGranularTerramechanics ) {
			if ( auto res = enableGranularTerramechanics( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableFlightAeroSurface ) {
			if ( auto res = enableFlightAeroSurface( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableNavalHydrodynamics ) {
			if ( auto res = enableNavalHydrodynamics( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableThermodynamicsFire ) {
			if ( auto res = enableThermodynamicsFire( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableElectromechanicsCircuit ) {
			if ( auto res = enableElectromechanicsCircuit( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableInteractiveBioSlicing ) {
			if ( auto res = enableInteractiveBioSlicing( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}
		if ( studioCfg_.enableNonEuclideanMultiFrame ) {
			if ( auto res = enableNonEuclideanMultiFrame( &registry ); !res ) {
				return failOptInInit( std::move( res ).error() );
			}
		}

		attachAllToCurrentBus();
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( CoreStudio& core ) {
		return initialize( core.configs() );
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

	// ---- Shared PhysicalFieldBus Coupling (0 Overhead When Unbound) ----
	void unbindPhysicalFieldBus() noexcept {
		detachAllFromCurrentBus();
		fieldBus_ = nullptr;
	}

	void bindPhysicalFieldBus( engine::core::fields::PhysicalFieldBus* bus ) noexcept {
		if ( fieldBus_ == bus ) {
			return;
		}
		detachAllFromCurrentBus();
		fieldBus_ = bus;
		attachAllToCurrentBus();
	}

	[[nodiscard]] engine::core::fields::PhysicalFieldBus* physicalFieldBus() noexcept { return fieldBus_; }
	[[nodiscard]] const engine::core::fields::PhysicalFieldBus* physicalFieldBus() const noexcept {
		return fieldBus_;
	}

	// ---- Zero-Cost Runtime Opt-In Enablers (`-> StudioResult<T*>`) ----
	[[nodiscard]] StudioResult<engine::physics::fluids::frontier::SurfaceLiquidField*>
	enableSurfaceLiquidField( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::fluids::frontier::SurfaceLiquidField*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.SurfaceLiquidField",
				"PhysicsStudio is not initialized" } );
		}
		if ( surfaceLiquid_ != nullptr ) {
			return studioOk<engine::physics::fluids::frontier::SurfaceLiquidField*>( surfaceLiquid_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::fluids::frontier::SurfaceLiquidField*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.SurfaceLiquidField",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::physics::fluids::frontier::SurfaceLiquidFieldConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::fluids::frontier::SurfaceLiquidField*>(
				"PhysicsStudio.SurfaceLiquidField", std::move( cfg ).error() );
		}
		surfaceLiquidCfg_ = cfg.value();
		surfaceLiquidCfg_.enabled = true;
		surfaceLiquidCfg_.gravityMps2 = std::clamp( gravity_.positiveMagnitudeMps2(), 0.0f, 50.0f );
		auto field = std::make_unique<engine::physics::fluids::frontier::SurfaceLiquidField>();
		field->initialize( surfaceLiquidCfg_ );
		if ( fieldBus_ != nullptr ) {
			(void)field->attachToBus( *fieldBus_ );
		}
		surfaceLiquid_ = std::move( field );
		return studioOk<engine::physics::fluids::frontier::SurfaceLiquidField*>( surfaceLiquid_.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::deformation::multiscale::DecayDeformationField*>
	enableDecayAndAging( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::deformation::multiscale::DecayDeformationField*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.DecayAndAging",
				"PhysicsStudio is not initialized" } );
		}
		if ( decayField_ != nullptr && decayCatalog_ != nullptr ) {
			return studioOk<engine::physics::deformation::multiscale::DecayDeformationField*>(
				decayField_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::deformation::multiscale::DecayDeformationField*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.DecayAndAging", "No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<
			engine::physics::deformation::multiscale::DecayAndAgingDeformationConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::deformation::multiscale::DecayDeformationField*>(
				"PhysicsStudio.DecayAndAging", std::move( cfg ).error() );
		}
		decayCfg_ = cfg.value();
		decayCatalog_ = std::make_unique<engine::physics::deformation::multiscale::DecayMechanismCatalog>();
		decayField_ =
			std::make_unique<engine::physics::deformation::multiscale::DecayDeformationField>( decayCfg_ );
		return studioOk<engine::physics::deformation::multiscale::DecayDeformationField*>( decayField_.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::deformation::multiscale::NestedDeformationClipmapSystem*>
	enableNestedDeformationClipmap( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::deformation::multiscale::NestedDeformationClipmapSystem*>(
				StudioError{ StudioErrorCode::NotInitialized, "PhysicsStudio.NestedDeformationClipmap",
							 "PhysicsStudio is not initialized" } );
		}
		if ( nestedClipmap_ != nullptr ) {
			return studioOk<engine::physics::deformation::multiscale::NestedDeformationClipmapSystem*>(
				nestedClipmap_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::deformation::multiscale::NestedDeformationClipmapSystem*>(
				StudioError{ StudioErrorCode::NotInitialized, "PhysicsStudio.NestedDeformationClipmap",
							 "No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<
			engine::physics::deformation::multiscale::NestedDeformationClipmapConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::deformation::multiscale::NestedDeformationClipmapSystem*>(
				"PhysicsStudio.NestedDeformationClipmap", std::move( cfg ).error() );
		}
		nestedClipmapCfg_ = cfg.value();
		nestedClipmap_ =
			std::make_unique<engine::physics::deformation::multiscale::NestedDeformationClipmapSystem>(
				nestedClipmapCfg_ );
		return studioOk<engine::physics::deformation::multiscale::NestedDeformationClipmapSystem*>(
			nestedClipmap_.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::deformation::multiscale::ObjectSurfaceDentField*>
	enableSurfaceDentGouge( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::deformation::multiscale::ObjectSurfaceDentField*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.SurfaceDentGouge",
				"PhysicsStudio is not initialized" } );
		}
		if ( surfaceDentField_ != nullptr ) {
			return studioOk<engine::physics::deformation::multiscale::ObjectSurfaceDentField*>(
				surfaceDentField_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::deformation::multiscale::ObjectSurfaceDentField*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.SurfaceDentGouge",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::deformation::multiscale::SurfaceDentGougeConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::deformation::multiscale::ObjectSurfaceDentField*>(
				"PhysicsStudio.SurfaceDentGouge", std::move( cfg ).error() );
		}
		surfaceDentCfg_ = cfg.value();
		surfaceDentField_ =
			std::make_unique<engine::physics::deformation::multiscale::ObjectSurfaceDentField>( surfaceDentCfg_ );
		return studioOk<engine::physics::deformation::multiscale::ObjectSurfaceDentField*>(
			surfaceDentField_.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::frontier::CompressibleBlastFieldSolver*>
	enableCompressibleBlastField( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::frontier::CompressibleBlastFieldSolver*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.CompressibleBlastField",
				"PhysicsStudio is not initialized" } );
		}
		if ( blastField_ != nullptr ) {
			return studioOk<engine::physics::frontier::CompressibleBlastFieldSolver*>( blastField_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::frontier::CompressibleBlastFieldSolver*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.CompressibleBlastField",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::physics::frontier::CompressibleBlastFieldConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::frontier::CompressibleBlastFieldSolver*>(
				"PhysicsStudio.CompressibleBlastField", std::move( cfg ).error() );
		}
		blastFieldCfg_ = cfg.value();
		auto solver = std::make_unique<engine::physics::frontier::CompressibleBlastFieldSolver>( blastFieldCfg_ );
		if ( fieldBus_ != nullptr ) {
			(void)solver->attachToFieldBus( *fieldBus_ );
		}
		blastField_ = std::move( solver );
		blastFieldHasActivity_ = false;
		return studioOk<engine::physics::frontier::CompressibleBlastFieldSolver*>( blastField_.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::frontier::AeroVortexFieldSolver*>
	enableAeroVortexField( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::frontier::AeroVortexFieldSolver*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.AeroVortexField",
				"PhysicsStudio is not initialized" } );
		}
		if ( aeroVortex_ != nullptr ) {
			return studioOk<engine::physics::frontier::AeroVortexFieldSolver*>( aeroVortex_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::frontier::AeroVortexFieldSolver*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.AeroVortexField",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::physics::frontier::AeroVortexFieldConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::frontier::AeroVortexFieldSolver*>(
				"PhysicsStudio.AeroVortexField", std::move( cfg ).error() );
		}
		aeroVortexCfg_ = cfg.value();
		auto solver = std::make_unique<engine::physics::frontier::AeroVortexFieldSolver>( aeroVortexCfg_ );
		if ( fieldBus_ != nullptr ) {
			(void)solver->attachToFieldBus( *fieldBus_ );
		}
		aeroVortex_ = std::move( solver );
		return studioOk<engine::physics::frontier::AeroVortexFieldSolver*>( aeroVortex_.get() );
	}

	[[nodiscard]] StudioResult<OceanSpectrumCouplerRuntime*>
	enableOceanSpectrumCoupler( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<OceanSpectrumCouplerRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.OceanSpectrumCoupler",
				"PhysicsStudio is not initialized" } );
		}
		if ( oceanSpectrum_ != nullptr ) {
			return studioOk<OceanSpectrumCouplerRuntime*>( oceanSpectrum_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<OceanSpectrumCouplerRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.OceanSpectrumCoupler",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::fluids::frontier::OceanSpectrumCouplerConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<OceanSpectrumCouplerRuntime*>( "PhysicsStudio.OceanSpectrumCoupler",
																  std::move( cfg ).error() );
		}
		oceanSpectrumCfg_ = cfg.value();
		oceanSpectrum_ = std::make_unique<OceanSpectrumCouplerRuntime>( oceanSpectrumCfg_ );
		return studioOk<OceanSpectrumCouplerRuntime*>( oceanSpectrum_.get() );
	}

	[[nodiscard]] StudioResult<SparseFluidVdbRuntime*>
	enableSparseFluidVdb( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<SparseFluidVdbRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.SparseFluidVdb",
				"PhysicsStudio is not initialized" } );
		}
		if ( sparseFluidVdb_ != nullptr ) {
			return studioOk<SparseFluidVdbRuntime*>( sparseFluidVdb_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<SparseFluidVdbRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.SparseFluidVdb",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::physics::fluids::frontier::SparseFluidVdbConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<SparseFluidVdbRuntime*>( "PhysicsStudio.SparseFluidVdb",
															std::move( cfg ).error() );
		}
		sparseFluidVdbCfg_ = cfg.value();
		sparseFluidVdb_ = std::make_unique<SparseFluidVdbRuntime>( sparseFluidVdbCfg_ );
		return studioOk<SparseFluidVdbRuntime*>( sparseFluidVdb_.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::fields::CosseratAndElectromagnetismWorld*>
	enableCosseratRopesAndEm( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::fields::CosseratAndElectromagnetismWorld*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.CosseratRopesAndEm",
				"PhysicsStudio is not initialized" } );
		}
		if ( cosseratWorld_ != nullptr ) {
			return studioOk<engine::physics::fields::CosseratAndElectromagnetismWorld*>( cosseratWorld_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::fields::CosseratAndElectromagnetismWorld*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.CosseratRopesAndEm",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::fields::CosseratRopesAndElectromagnetismConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::fields::CosseratAndElectromagnetismWorld*>(
				"PhysicsStudio.CosseratRopesAndEm", std::move( cfg ).error() );
		}
		cosseratCfg_ = cfg.value();
		cosseratCfg_.enabled = true;
		cosseratCfg_.gravityMps2 = std::clamp( gravity_.signedMps2(), -50.0f, 50.0f );
		auto world = std::make_unique<engine::physics::fields::CosseratAndElectromagnetismWorld>( cosseratCfg_ );
		if ( fieldBus_ != nullptr ) {
			(void)world->attachThermalProducer( *fieldBus_ );
		}
		cosseratWorld_ = std::move( world );
		return studioOk<engine::physics::fields::CosseratAndElectromagnetismWorld*>( cosseratWorld_.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::vehicles::VehicleAndMachineryWorld*>
	enableVehiclesAndMachinery( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::vehicles::VehicleAndMachineryWorld*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.VehiclesAndMachinery",
				"PhysicsStudio is not initialized" } );
		}
		if ( vehicleWorld_ != nullptr ) {
			return studioOk<engine::physics::vehicles::VehicleAndMachineryWorld*>( vehicleWorld_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::vehicles::VehicleAndMachineryWorld*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.VehiclesAndMachinery",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::vehicles::VehicleAndMachineryDynamicsConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::vehicles::VehicleAndMachineryWorld*>(
				"PhysicsStudio.VehiclesAndMachinery", std::move( cfg ).error() );
		}
		vehicleCfg_ = cfg.value();
		vehicleCfg_.enabled = true;
		vehicleCfg_.gravityMps2 = std::clamp( gravity_.positiveMagnitudeMps2(), 0.1f, 50.0f );
		auto world = std::make_unique<engine::physics::vehicles::VehicleAndMachineryWorld>( vehicleCfg_ );
		if ( fieldBus_ != nullptr ) {
			world->attachPhysicalFieldBus( fieldBus_ );
		}
		vehicleWorld_ = std::move( world );
		return studioOk<engine::physics::vehicles::VehicleAndMachineryWorld*>( vehicleWorld_.get() );
	}

	[[nodiscard]] StudioResult<engine::combat::ballistics::BallisticsEngine*>
	enableBallisticsAndFirearms( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::combat::ballistics::BallisticsEngine*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.BallisticsAndFirearms",
				"PhysicsStudio is not initialized" } );
		}
		if ( ballistics_ != nullptr ) {
			return studioOk<engine::combat::ballistics::BallisticsEngine*>( ballistics_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::combat::ballistics::BallisticsEngine*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.BallisticsAndFirearms",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::combat::ballistics::BallisticsAndFirearmsConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::combat::ballistics::BallisticsEngine*>(
				"PhysicsStudio.BallisticsAndFirearms", std::move( cfg ).error() );
		}
		ballisticsCfg_ = cfg.value();
		ballisticsCfg_.gravityMps2 = gravity_.vectorMps2();
		ballistics_ = std::make_unique<engine::combat::ballistics::BallisticsEngine>( ballisticsCfg_ );
		return studioOk<engine::combat::ballistics::BallisticsEngine*>( ballistics_.get() );
	}

	[[nodiscard]] StudioResult<engine::combat::ballistics::ExplosionEngine*>
	enableExplosionsAndFragmentation( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::combat::ballistics::ExplosionEngine*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.ExplosionsAndFragmentation",
				"PhysicsStudio is not initialized" } );
		}
		if ( explosionEngine_ != nullptr ) {
			return studioOk<engine::combat::ballistics::ExplosionEngine*>( explosionEngine_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::combat::ballistics::ExplosionEngine*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.ExplosionsAndFragmentation",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::combat::ballistics::ExplosionsAndFragmentationConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::combat::ballistics::ExplosionEngine*>(
				"PhysicsStudio.ExplosionsAndFragmentation", std::move( cfg ).error() );
		}
		explosionsCfg_ = cfg.value();
		auto eng = std::make_unique<engine::combat::ballistics::ExplosionEngine>( explosionsCfg_ );
		if ( fieldBus_ != nullptr ) {
			eng->attachToFieldBus( *fieldBus_ );
		}
		explosionEngine_ = std::move( eng );
		return studioOk<engine::combat::ballistics::ExplosionEngine*>( explosionEngine_.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::ragdoll::frontier::BiomechanicalToneSolver*>
	enableAnatomicalRagdoll( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::ragdoll::frontier::BiomechanicalToneSolver*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.AnatomicalRagdoll",
				"PhysicsStudio is not initialized" } );
		}
		if ( anatomicalRagdollTone_ != nullptr ) {
			return studioOk<engine::physics::ragdoll::frontier::BiomechanicalToneSolver*>(
				anatomicalRagdollTone_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::ragdoll::frontier::BiomechanicalToneSolver*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.AnatomicalRagdoll",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<
			engine::physics::ragdoll::frontier::AnatomicalRagdollConstraintsConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::ragdoll::frontier::BiomechanicalToneSolver*>(
				"PhysicsStudio.AnatomicalRagdoll", std::move( cfg ).error() );
		}
		anatomicalRagdollCfg_ = cfg.value();
		anatomicalRagdollCfg_.gravityMps2 = gravity_.signedMps2();
		anatomicalRagdollCfgLoaded_ = true;
		anatomicalRagdollTone_ =
			std::make_unique<engine::physics::ragdoll::frontier::BiomechanicalToneSolver>();
		return studioOk<engine::physics::ragdoll::frontier::BiomechanicalToneSolver*>(
			anatomicalRagdollTone_.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::ragdoll::frontier::EuphoriaBalanceController*>
	enableEuphoriaBalance( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::ragdoll::frontier::EuphoriaBalanceController*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.EuphoriaBalance",
				"PhysicsStudio is not initialized" } );
		}
		if ( euphoriaBalance_ != nullptr ) {
			return studioOk<engine::physics::ragdoll::frontier::EuphoriaBalanceController*>(
				euphoriaBalance_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::ragdoll::frontier::EuphoriaBalanceController*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.EuphoriaBalance",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::ragdoll::frontier::EuphoriaBalanceControllerConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::ragdoll::frontier::EuphoriaBalanceController*>(
				"PhysicsStudio.EuphoriaBalance", std::move( cfg ).error() );
		}
		euphoriaCfg_ = cfg.value();
		euphoriaCfg_.gravityMps2 = gravity_.positiveMagnitudeMps2();
		euphoriaCfgLoaded_ = true;
		euphoriaBalance_ = std::make_unique<engine::physics::ragdoll::frontier::EuphoriaBalanceController>();
		return studioOk<engine::physics::ragdoll::frontier::EuphoriaBalanceController*>(
			euphoriaBalance_.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::ragdoll::frontier::CrowdRagdollPool*>
	enableCrowdRagdollPool( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::ragdoll::frontier::CrowdRagdollPool*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.CrowdRagdollPool",
				"PhysicsStudio is not initialized" } );
		}
		if ( crowdRagdollPool_ != nullptr ) {
			return studioOk<engine::physics::ragdoll::frontier::CrowdRagdollPool*>( crowdRagdollPool_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::ragdoll::frontier::CrowdRagdollPool*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.CrowdRagdollPool",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::ragdoll::frontier::PoseMatchedGetUpAndCrowdConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::ragdoll::frontier::CrowdRagdollPool*>(
				"PhysicsStudio.CrowdRagdollPool", std::move( cfg ).error() );
		}
		if ( !anatomicalRagdollCfgLoaded_ ) {
			auto aCfg = engine::core::loadConfig<
				engine::physics::ragdoll::frontier::AnatomicalRagdollConstraintsConfig>( *reg );
			if ( !aCfg ) {
				return studioConfigErr<engine::physics::ragdoll::frontier::CrowdRagdollPool*>(
					"PhysicsStudio.AnatomicalRagdoll", std::move( aCfg ).error() );
			}
			anatomicalRagdollCfg_ = aCfg.value();
			anatomicalRagdollCfg_.gravityMps2 = gravity_.signedMps2();
			anatomicalRagdollCfgLoaded_ = true;
		}
		if ( !euphoriaCfgLoaded_ ) {
			auto eCfg = engine::core::loadConfig<
				engine::physics::ragdoll::frontier::EuphoriaBalanceControllerConfig>( *reg );
			if ( !eCfg ) {
				return studioConfigErr<engine::physics::ragdoll::frontier::CrowdRagdollPool*>(
					"PhysicsStudio.EuphoriaBalance", std::move( eCfg ).error() );
			}
			euphoriaCfg_ = eCfg.value();
			euphoriaCfg_.gravityMps2 = gravity_.positiveMagnitudeMps2();
			euphoriaCfgLoaded_ = true;
		}
		crowdRagdollCfg_ = cfg.value();
		auto pool = std::make_unique<engine::physics::ragdoll::frontier::CrowdRagdollPool>();
		pool->configure( crowdRagdollCfg_, anatomicalRagdollCfg_, euphoriaCfg_ );
		crowdRagdollPool_ = std::move( pool );
		return studioOk<engine::physics::ragdoll::frontier::CrowdRagdollPool*>( crowdRagdollPool_.get() );
	}

	[[nodiscard]] StudioResult<MeshSdfBuoyancyRuntime*>
	enableMeshSdfBuoyancy( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<MeshSdfBuoyancyRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.MeshSdfBuoyancy",
				"PhysicsStudio is not initialized" } );
		}
		if ( meshSdfBuoyancy_ != nullptr ) {
			return studioOk<MeshSdfBuoyancyRuntime*>( meshSdfBuoyancy_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<MeshSdfBuoyancyRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.MeshSdfBuoyancy",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::rigid::frontier::MeshSdfBuoyancyColliderConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<MeshSdfBuoyancyRuntime*>( "PhysicsStudio.MeshSdfBuoyancy",
															 std::move( cfg ).error() );
		}
		meshSdfBuoyancyCfg_ = cfg.value();
		meshSdfBuoyancy_ = std::make_unique<MeshSdfBuoyancyRuntime>( meshSdfBuoyancyCfg_ );
		return studioOk<MeshSdfBuoyancyRuntime*>( meshSdfBuoyancy_.get() );
	}

	// ---- Zero-Cost Runtime Opt-In Enablers: Physics/FrontierNext Waves A-C ----

	// Wave A1: IPC Barrier Contact Solver (inversion-free CCD + C2 barrier + friction)
	[[nodiscard]] StudioResult<engine::physics::frontier::IpcBarrierContactSolver*>
	enableIpcBarrierContact( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::frontier::IpcBarrierContactSolver*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.IpcBarrierContact",
				"PhysicsStudio is not initialized" } );
		}
		if ( ipcBarrierSolver_ != nullptr ) {
			return studioOk<engine::physics::frontier::IpcBarrierContactSolver*>( ipcBarrierSolver_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::frontier::IpcBarrierContactSolver*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.IpcBarrierContact", "No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::physics::frontier::IpcBarrierContactSolverConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::frontier::IpcBarrierContactSolver*>(
				"PhysicsStudio.IpcBarrierContact", std::move( cfg ).error() );
		}
		ipcBarrierCfg_ = cfg.value();
		ipcBarrierCfg_.enabled = true;
		ipcBarrierSolver_ = std::make_unique<engine::physics::frontier::IpcBarrierContactSolver>( ipcBarrierCfg_ );
		return studioOk<engine::physics::frontier::IpcBarrierContactSolver*>( ipcBarrierSolver_.get() );
	}

	// Wave A2: Unified Multiphysics Coupler & Tribology (Schur complement + Stribeck/flash-temp friction)
	[[nodiscard]] StudioResult<engine::physics::frontier::UnifiedMultiphysicsCouplerAndTribology*>
	enableUnifiedMultiphysicsCoupler( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::frontier::UnifiedMultiphysicsCouplerAndTribology*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.UnifiedMultiphysicsCoupler",
				"PhysicsStudio is not initialized" } );
		}
		if ( unifiedCoupler_ != nullptr ) {
			return studioOk<engine::physics::frontier::UnifiedMultiphysicsCouplerAndTribology*>(
				unifiedCoupler_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::frontier::UnifiedMultiphysicsCouplerAndTribology*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.UnifiedMultiphysicsCoupler",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::frontier::UnifiedMultiphysicsCouplerAndTribologyConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::frontier::UnifiedMultiphysicsCouplerAndTribology*>(
				"PhysicsStudio.UnifiedMultiphysicsCoupler", std::move( cfg ).error() );
		}
		unifiedCouplerCfg_ = cfg.value();
		unifiedCouplerCfg_.enabled = true;
		unifiedCoupler_ =
			std::make_unique<engine::physics::frontier::UnifiedMultiphysicsCouplerAndTribology>( unifiedCouplerCfg_ );
		return studioOk<engine::physics::frontier::UnifiedMultiphysicsCouplerAndTribology*>( unifiedCoupler_.get() );
	}

	// Wave A3: Exact Island & Symplectic Solver (FP64 Schur/LDL + implicit-midpoint gyro)
	[[nodiscard]] StudioResult<engine::physics::frontier::ExactIslandAndSymplecticSolver*>
	enableExactIslandSymplectic( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::frontier::ExactIslandAndSymplecticSolver*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.ExactIslandSymplectic",
				"PhysicsStudio is not initialized" } );
		}
		if ( exactIslandSolver_ != nullptr ) {
			return studioOk<engine::physics::frontier::ExactIslandAndSymplecticSolver*>( exactIslandSolver_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::frontier::ExactIslandAndSymplecticSolver*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.ExactIslandSymplectic",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::frontier::ExactIslandAndSymplecticSolverConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::frontier::ExactIslandAndSymplecticSolver*>(
				"PhysicsStudio.ExactIslandSymplectic", std::move( cfg ).error() );
		}
		exactIslandCfg_ = cfg.value();
		exactIslandCfg_.gravityMps2 = static_cast<double>( gravity_.signedMps2() );
		exactIslandSolver_ =
			std::make_unique<engine::physics::frontier::ExactIslandAndSymplecticSolver>( exactIslandCfg_ );
		return studioOk<engine::physics::frontier::ExactIslandAndSymplecticSolver*>( exactIslandSolver_.get() );
	}

	// Wave A4: Deterministic Large-World GPU/Island Physics (int64 sector + FP64 origin + deterministic hash)
	[[nodiscard]] StudioResult<engine::physics::frontier::LargeWorldIslandController*>
	enableDeterministicLargeWorld( engine::core::ConfigRegistry* registryOverride = nullptr,
								   uint32_t reserveBodies = 256u, uint32_t reserveContacts = 2048u ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::frontier::LargeWorldIslandController*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.DeterministicLargeWorld",
				"PhysicsStudio is not initialized" } );
		}
		if ( largeWorldIsland_ != nullptr ) {
			return studioOk<engine::physics::frontier::LargeWorldIslandController*>( largeWorldIsland_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::frontier::LargeWorldIslandController*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.DeterministicLargeWorld",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::frontier::DeterministicLargeWorldGpuPhysicsConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::frontier::LargeWorldIslandController*>(
				"PhysicsStudio.DeterministicLargeWorld", std::move( cfg ).error() );
		}
		largeWorldCfg_ = cfg.value();
		largeWorldCfg_.gravityZ = gravity_.signedMps2();
		largeWorldIsland_ = std::make_unique<engine::physics::frontier::LargeWorldIslandController>(
			largeWorldCfg_, reserveBodies, reserveContacts );
		return studioOk<engine::physics::frontier::LargeWorldIslandController*>( largeWorldIsland_.get() );
	}

	// Wave B1: Hyperelastic FEM & Dynamic Swept-Blade Slicing
	[[nodiscard]] StudioResult<HyperelasticFemAndSlicingRuntime*>
	enableHyperelasticFemSlicing( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<HyperelasticFemAndSlicingRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.HyperelasticFemSlicing",
				"PhysicsStudio is not initialized" } );
		}
		if ( hyperelasticFemSlicing_ != nullptr ) {
			return studioOk<HyperelasticFemAndSlicingRuntime*>( hyperelasticFemSlicing_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<HyperelasticFemAndSlicingRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.HyperelasticFemSlicing",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::frontier::HyperelasticFemAndDynamicSlicingConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<HyperelasticFemAndSlicingRuntime*>( "PhysicsStudio.HyperelasticFemSlicing",
																	   std::move( cfg ).error() );
		}
		hyperelasticFemCfg_ = cfg.value();
		hyperelasticFemCfg_.enabled = true;
		hyperelasticFemCfg_.gravityMps2 = gravity_.signedMps2();
		hyperelasticFemSlicing_ = std::make_unique<HyperelasticFemAndSlicingRuntime>( hyperelasticFemCfg_ );
		return studioOk<HyperelasticFemAndSlicingRuntime*>( hyperelasticFemSlicing_.get() );
	}

	// Wave B2: Differentiable Physics Engine (reverse-mode adjoints + Adam / L-BFGS)
	[[nodiscard]] StudioResult<engine::physics::frontier::DifferentiablePhysicsEngine*>
	enableDifferentiablePhysics( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::frontier::DifferentiablePhysicsEngine*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.DifferentiablePhysics",
				"PhysicsStudio is not initialized" } );
		}
		if ( differentiablePhysics_ != nullptr ) {
			return studioOk<engine::physics::frontier::DifferentiablePhysicsEngine*>( differentiablePhysics_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::frontier::DifferentiablePhysicsEngine*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.DifferentiablePhysics",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::physics::frontier::DifferentiablePhysicsEngineConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::frontier::DifferentiablePhysicsEngine*>(
				"PhysicsStudio.DifferentiablePhysics", std::move( cfg ).error() );
		}
		differentiableCfg_ = cfg.value();
		differentiableCfg_.enabled = true;
		auto eng = std::make_unique<engine::physics::frontier::DifferentiablePhysicsEngine>();
		eng->initialize( differentiableCfg_ );
		differentiablePhysics_ = std::move( eng );
		return studioOk<engine::physics::frontier::DifferentiablePhysicsEngine*>( differentiablePhysics_.get() );
	}

	// Wave B3: Modal Vibro-Acoustics Engine (physical impact/scrape modal sound synthesis)
	[[nodiscard]] StudioResult<engine::physics::frontier::ModalVibroAcousticsEngine*>
	enableModalVibroAcoustics( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::frontier::ModalVibroAcousticsEngine*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.ModalVibroAcoustics",
				"PhysicsStudio is not initialized" } );
		}
		if ( modalAcoustics_ != nullptr ) {
			return studioOk<engine::physics::frontier::ModalVibroAcousticsEngine*>( modalAcoustics_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::frontier::ModalVibroAcousticsEngine*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.ModalVibroAcoustics",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::physics::frontier::ModalVibroAcousticsConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::frontier::ModalVibroAcousticsEngine*>(
				"PhysicsStudio.ModalVibroAcoustics", std::move( cfg ).error() );
		}
		modalAcousticsCfg_ = cfg.value();
		modalAcousticsCfg_.enabled = true;
		auto eng = std::make_unique<engine::physics::frontier::ModalVibroAcousticsEngine>();
		eng->initialize( modalAcousticsCfg_ );
		modalAcoustics_ = std::move( eng );
		return studioOk<engine::physics::frontier::ModalVibroAcousticsEngine*>( modalAcoustics_.get() );
	}

	// Wave B4: Granular & Terramechanics Engine (angle-of-repose sand/snow/mud + Bekker-Wong ruts)
	[[nodiscard]] StudioResult<engine::physics::frontier::GranularAndTerramechanicsEngine*>
	enableGranularTerramechanics( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::frontier::GranularAndTerramechanicsEngine*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.GranularTerramechanics",
				"PhysicsStudio is not initialized" } );
		}
		if ( granularTerramechanics_ != nullptr ) {
			return studioOk<engine::physics::frontier::GranularAndTerramechanicsEngine*>(
				granularTerramechanics_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::frontier::GranularAndTerramechanicsEngine*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.GranularTerramechanics",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::physics::frontier::GranularAndTerramechanicsConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::frontier::GranularAndTerramechanicsEngine*>(
				"PhysicsStudio.GranularTerramechanics", std::move( cfg ).error() );
		}
		granularCfg_ = cfg.value();
		granularCfg_.enabled = true;
		granularCfg_.gravityMps2 = std::clamp( gravity_.positiveMagnitudeMps2(), 0.1f, 50.0f );
		auto eng = std::make_unique<engine::physics::frontier::GranularAndTerramechanicsEngine>();
		eng->init( granularCfg_ );
		granularTerramechanics_ = std::move( eng );
		return studioOk<engine::physics::frontier::GranularAndTerramechanicsEngine*>(
			granularTerramechanics_.get() );
	}

	// Wave B5: Flight & Aero Surface Physics (6-DOF blade-element wings, BEMT rotorcraft, aero cloth)
	[[nodiscard]] StudioResult<FlightAndAeroSurfaceRuntime*>
	enableFlightAeroSurface( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<FlightAndAeroSurfaceRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.FlightAeroSurface",
				"PhysicsStudio is not initialized" } );
		}
		if ( flightAeroSurface_ != nullptr ) {
			return studioOk<FlightAndAeroSurfaceRuntime*>( flightAeroSurface_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<FlightAndAeroSurfaceRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.FlightAeroSurface", "No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<engine::physics::frontier::FlightAndAeroSurfacePhysicsConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<FlightAndAeroSurfaceRuntime*>( "PhysicsStudio.FlightAeroSurface",
																  std::move( cfg ).error() );
		}
		flightAeroCfg_ = cfg.value();
		flightAeroCfg_.enabled = true;
		flightAeroCfg_.gravityMps2 = std::clamp( gravity_.positiveMagnitudeMps2(), 0.1f, 50.0f );
		flightAeroSurface_ = std::make_unique<FlightAndAeroSurfaceRuntime>( flightAeroCfg_ );
		return studioOk<FlightAndAeroSurfaceRuntime*>( flightAeroSurface_.get() );
	}

	// Wave B6: Naval & Submerged Hydrodynamics (panel buoyancy, flooding, Kelvin wake, propellers)
	[[nodiscard]] StudioResult<engine::physics::frontier::NavalAndSubmergedHydrodynamicsEngine*>
	enableNavalHydrodynamics( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::frontier::NavalAndSubmergedHydrodynamicsEngine*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.NavalHydrodynamics",
				"PhysicsStudio is not initialized" } );
		}
		if ( navalHydrodynamics_ != nullptr ) {
			return studioOk<engine::physics::frontier::NavalAndSubmergedHydrodynamicsEngine*>(
				navalHydrodynamics_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::frontier::NavalAndSubmergedHydrodynamicsEngine*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.NavalHydrodynamics", "No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::frontier::NavalAndSubmergedHydrodynamicsConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::frontier::NavalAndSubmergedHydrodynamicsEngine*>(
				"PhysicsStudio.NavalHydrodynamics", std::move( cfg ).error() );
		}
		navalHydroCfg_ = cfg.value();
		navalHydroCfg_.enabled = true;
		navalHydroCfg_.gravityMps2 = std::clamp( gravity_.positiveMagnitudeMps2(), 0.1f, 50.0f );
		auto eng = std::make_unique<engine::physics::frontier::NavalAndSubmergedHydrodynamicsEngine>();
		eng->init( navalHydroCfg_ );
		navalHydrodynamics_ = std::move( eng );
		return studioOk<engine::physics::frontier::NavalAndSubmergedHydrodynamicsEngine*>(
			navalHydrodynamics_.get() );
	}

	// Wave C1: Thermodynamics & Fire Propagation (conduction/convection/radiation + pyrolysis/O2/plumes)
	[[nodiscard]] StudioResult<engine::physics::frontier::ThermodynamicsFireSolver*>
	enableThermodynamicsFire( engine::core::ConfigRegistry* registryOverride = nullptr,
							  simd_float3 gridOriginM = simd_make_float3( 0.0f, 0.0f, 0.0f ) ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::frontier::ThermodynamicsFireSolver*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.ThermodynamicsFire",
				"PhysicsStudio is not initialized" } );
		}
		if ( thermoFire_ != nullptr ) {
			return studioOk<engine::physics::frontier::ThermodynamicsFireSolver*>( thermoFire_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::frontier::ThermodynamicsFireSolver*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.ThermodynamicsFire", "No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::frontier::ThermodynamicsAndFirePropagationConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::frontier::ThermodynamicsFireSolver*>(
				"PhysicsStudio.ThermodynamicsFire", std::move( cfg ).error() );
		}
		thermoFireCfg_ = cfg.value();
		thermoFireCfg_.enabled = true;
		thermoFire_ = std::make_unique<engine::physics::frontier::ThermodynamicsFireSolver>( thermoFireCfg_,
																							 gridOriginM );
		return studioOk<engine::physics::frontier::ThermodynamicsFireSolver*>( thermoFire_.get() );
	}

	// Wave C2: Electromechanics & Circuit Physics (dipoles, dielectric arcs, wet-bridge conductance, power grid)
	[[nodiscard]] StudioResult<engine::physics::frontier::ElectromechanicsCircuitSolver*>
	enableElectromechanicsCircuit( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::frontier::ElectromechanicsCircuitSolver*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.ElectromechanicsCircuit",
				"PhysicsStudio is not initialized" } );
		}
		if ( electromechanics_ != nullptr ) {
			return studioOk<engine::physics::frontier::ElectromechanicsCircuitSolver*>( electromechanics_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::frontier::ElectromechanicsCircuitSolver*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.ElectromechanicsCircuit",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::frontier::ElectromechanicsAndCircuitPhysicsConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::frontier::ElectromechanicsCircuitSolver*>(
				"PhysicsStudio.ElectromechanicsCircuit", std::move( cfg ).error() );
		}
		electromechanicsCfg_ = cfg.value();
		electromechanicsCfg_.enabled = true;
		electromechanics_ =
			std::make_unique<engine::physics::frontier::ElectromechanicsCircuitSolver>( electromechanicsCfg_ );
		return studioOk<engine::physics::frontier::ElectromechanicsCircuitSolver*>( electromechanics_.get() );
	}

	// Wave C3: Interactive Bio & Blade-Contact Slicing Physics (5-finger tendon grasp + blade mechanics)
	[[nodiscard]] StudioResult<InteractiveBioAndSlicingRuntime*>
	enableInteractiveBioSlicing( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<InteractiveBioAndSlicingRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.InteractiveBioSlicing",
				"PhysicsStudio is not initialized" } );
		}
		if ( interactiveBioSlicing_ != nullptr ) {
			return studioOk<InteractiveBioAndSlicingRuntime*>( interactiveBioSlicing_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<InteractiveBioAndSlicingRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.InteractiveBioSlicing",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::frontier::InteractiveBioAndSlicingPhysicsConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<InteractiveBioAndSlicingRuntime*>( "PhysicsStudio.InteractiveBioSlicing",
																	  std::move( cfg ).error() );
		}
		interactiveBioCfg_ = cfg.value();
		interactiveBioCfg_.enabled = true;
		interactiveBioSlicing_ = std::make_unique<InteractiveBioAndSlicingRuntime>( interactiveBioCfg_ );
		return studioOk<InteractiveBioAndSlicingRuntime*>( interactiveBioSlicing_.get() );
	}

	// Wave C4: Non-Euclidean & Multi-Frame Physics (local gravity frames, mag-boots, portals, time-dilation)
	[[nodiscard]] StudioResult<engine::physics::frontier::NonEuclideanPhysicsWorld*>
	enableNonEuclideanMultiFrame( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<engine::physics::frontier::NonEuclideanPhysicsWorld*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.NonEuclideanMultiFrame",
				"PhysicsStudio is not initialized" } );
		}
		if ( nonEuclideanWorld_ != nullptr ) {
			return studioOk<engine::physics::frontier::NonEuclideanPhysicsWorld*>( nonEuclideanWorld_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<engine::physics::frontier::NonEuclideanPhysicsWorld*>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.NonEuclideanMultiFrame",
				"No ConfigRegistry available" } );
		}
		auto cfg =
			engine::core::loadConfig<engine::physics::frontier::NonEuclideanAndMultiFramePhysicsConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<engine::physics::frontier::NonEuclideanPhysicsWorld*>(
				"PhysicsStudio.NonEuclideanMultiFrame", std::move( cfg ).error() );
		}
		nonEuclideanCfg_ = cfg.value();
		nonEuclideanCfg_.enabled = true;
		nonEuclideanWorld_ =
			std::make_unique<engine::physics::frontier::NonEuclideanPhysicsWorld>( nonEuclideanCfg_ );
		return studioOk<engine::physics::frontier::NonEuclideanPhysicsWorld*>( nonEuclideanWorld_.get() );
	}

#if defined( __OBJC__ ) && defined( __APPLE__ )
	// ---- Zero-Cost Runtime Opt-In Metal GPU Runners for Physics/FrontierNext ----
	[[nodiscard]] StudioResult<engine::physics::frontier::IpcBarrierGpuDispatcher*>
	enableIpcBarrierGpu( id<MTLDevice> dev, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
						 engine::core::ConfigRegistry* registryOverride = nullptr ) {
		auto cpuRes = enableIpcBarrierContact( registryOverride );
		if ( !cpuRes ) {
			return studioErr<engine::physics::frontier::IpcBarrierGpuDispatcher*>( std::move( cpuRes ).error() );
		}
		auto& g = ensureMetalGpuState();
		if ( g.ipcBarrierGpu == nullptr ) {
			auto gpu = std::make_unique<engine::physics::frontier::IpcBarrierGpuDispatcher>();
			if ( !gpu->initialize( dev, queue, lib, ipcBarrierCfg_ ) ) {
				return studioErr<engine::physics::frontier::IpcBarrierGpuDispatcher*>( StudioError{
					StudioErrorCode::PhysicsFailure, "PhysicsStudio.IpcBarrierGpu",
					"IpcBarrierGpuDispatcher::initialize failed" } );
			}
			g.ipcBarrierGpu = std::move( gpu );
		}
		return studioOk<engine::physics::frontier::IpcBarrierGpuDispatcher*>( g.ipcBarrierGpu.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::frontier::UnifiedTribologyGpuDispatcher*>
	enableUnifiedTribologyGpu( id<MTLDevice> dev, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
							   engine::core::ConfigRegistry* registryOverride = nullptr ) {
		auto cpuRes = enableUnifiedMultiphysicsCoupler( registryOverride );
		if ( !cpuRes ) {
			return studioErr<engine::physics::frontier::UnifiedTribologyGpuDispatcher*>(
				std::move( cpuRes ).error() );
		}
		auto& g = ensureMetalGpuState();
		if ( g.unifiedTribologyGpu == nullptr ) {
			auto gpu = std::make_unique<engine::physics::frontier::UnifiedTribologyGpuDispatcher>();
			if ( !gpu->initialize( dev, queue, lib, unifiedCouplerCfg_ ) ) {
				return studioErr<engine::physics::frontier::UnifiedTribologyGpuDispatcher*>( StudioError{
					StudioErrorCode::PhysicsFailure, "PhysicsStudio.UnifiedTribologyGpu",
					"UnifiedTribologyGpuDispatcher::initialize failed" } );
			}
			g.unifiedTribologyGpu = std::move( gpu );
		}
		return studioOk<engine::physics::frontier::UnifiedTribologyGpuDispatcher*>( g.unifiedTribologyGpu.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::frontier::DeterministicLargeWorldGpuRunner*>
	enableDeterministicLargeWorldGpu( id<MTLDevice> dev, id<MTLLibrary> precompiledLib = nil,
									  engine::core::ConfigRegistry* registryOverride = nullptr ) {
		auto cpuRes = enableDeterministicLargeWorld( registryOverride );
		if ( !cpuRes ) {
			return studioErr<engine::physics::frontier::DeterministicLargeWorldGpuRunner*>(
				std::move( cpuRes ).error() );
		}
		auto& g = ensureMetalGpuState();
		if ( g.largeWorldGpu == nullptr ) {
			auto gpu = std::make_unique<engine::physics::frontier::DeterministicLargeWorldGpuRunner>();
			std::string errMsg;
			if ( !gpu->initialize( dev, largeWorldCfg_, precompiledLib, errMsg ) ) {
				return studioErr<engine::physics::frontier::DeterministicLargeWorldGpuRunner*>( StudioError{
					StudioErrorCode::PhysicsFailure, "PhysicsStudio.DeterministicLargeWorldGpu",
					errMsg.empty() ? "DeterministicLargeWorldGpuRunner::initialize failed" : errMsg } );
			}
			g.largeWorldGpu = std::move( gpu );
		}
		return studioOk<engine::physics::frontier::DeterministicLargeWorldGpuRunner*>( g.largeWorldGpu.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::frontier::HyperelasticFemGpuRunner*>
	enableHyperelasticFemGpu( id<MTLDevice> dev, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
							  engine::core::ConfigRegistry* registryOverride = nullptr ) {
		auto cpuRes = enableHyperelasticFemSlicing( registryOverride );
		if ( !cpuRes ) {
			return studioErr<engine::physics::frontier::HyperelasticFemGpuRunner*>( std::move( cpuRes ).error() );
		}
		auto& g = ensureMetalGpuState();
		if ( g.hyperelasticFemGpu == nullptr ) {
			auto gpu = std::make_unique<engine::physics::frontier::HyperelasticFemGpuRunner>();
			if ( !gpu->initialize( dev, queue, lib, hyperelasticFemCfg_ ) ) {
				return studioErr<engine::physics::frontier::HyperelasticFemGpuRunner*>( StudioError{
					StudioErrorCode::PhysicsFailure, "PhysicsStudio.HyperelasticFemGpu",
					"HyperelasticFemGpuRunner::initialize failed" } );
			}
			g.hyperelasticFemGpu = std::move( gpu );
		}
		return studioOk<engine::physics::frontier::HyperelasticFemGpuRunner*>( g.hyperelasticFemGpu.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::frontier::ModalVibroAcousticsGpuRunner*>
	enableModalVibroAcousticsGpu( id<MTLDevice> dev, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
								  engine::core::ConfigRegistry* registryOverride = nullptr ) {
		auto cpuRes = enableModalVibroAcoustics( registryOverride );
		if ( !cpuRes ) {
			return studioErr<engine::physics::frontier::ModalVibroAcousticsGpuRunner*>(
				std::move( cpuRes ).error() );
		}
		auto& g = ensureMetalGpuState();
		if ( g.modalAcousticsGpu == nullptr ) {
			auto gpu = std::make_unique<engine::physics::frontier::ModalVibroAcousticsGpuRunner>();
			if ( !gpu->initialize( dev, queue, lib, modalAcousticsCfg_ ) ) {
				return studioErr<engine::physics::frontier::ModalVibroAcousticsGpuRunner*>( StudioError{
					StudioErrorCode::PhysicsFailure, "PhysicsStudio.ModalVibroAcousticsGpu",
					"ModalVibroAcousticsGpuRunner::initialize failed" } );
			}
			g.modalAcousticsGpu = std::move( gpu );
		}
		return studioOk<engine::physics::frontier::ModalVibroAcousticsGpuRunner*>( g.modalAcousticsGpu.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::frontier::GranularAndTerramechanicsGpuEngine*>
	enableGranularTerramechanicsGpu( id<MTLDevice> dev, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
									 engine::core::ConfigRegistry* registryOverride = nullptr ) {
		auto cpuRes = enableGranularTerramechanics( registryOverride );
		if ( !cpuRes ) {
			return studioErr<engine::physics::frontier::GranularAndTerramechanicsGpuEngine*>(
				std::move( cpuRes ).error() );
		}
		auto& g = ensureMetalGpuState();
		if ( g.granularGpu == nullptr ) {
			auto gpu = std::make_unique<engine::physics::frontier::GranularAndTerramechanicsGpuEngine>();
			try {
				gpu->init( dev, queue, lib, granularCfg_ );
			} catch ( const std::exception& ex ) {
				gpu->shutdown();
				return studioErr<engine::physics::frontier::GranularAndTerramechanicsGpuEngine*>( StudioError{
					StudioErrorCode::PhysicsFailure, "PhysicsStudio.GranularTerramechanicsGpu", ex.what() } );
			}
			g.granularGpu = std::move( gpu );
		}
		return studioOk<engine::physics::frontier::GranularAndTerramechanicsGpuEngine*>( g.granularGpu.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::frontier::NavalAndSubmergedHydrodynamicsGpuEngine*>
	enableNavalHydrodynamicsGpu( id<MTLDevice> dev, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
								 engine::core::ConfigRegistry* registryOverride = nullptr ) {
		auto cpuRes = enableNavalHydrodynamics( registryOverride );
		if ( !cpuRes ) {
			return studioErr<engine::physics::frontier::NavalAndSubmergedHydrodynamicsGpuEngine*>(
				std::move( cpuRes ).error() );
		}
		auto& g = ensureMetalGpuState();
		if ( g.navalHydroGpu == nullptr ) {
			auto gpu = std::make_unique<engine::physics::frontier::NavalAndSubmergedHydrodynamicsGpuEngine>();
			try {
				gpu->init( dev, queue, lib, navalHydroCfg_ );
			} catch ( const std::exception& ex ) {
				gpu->shutdown();
				return studioErr<engine::physics::frontier::NavalAndSubmergedHydrodynamicsGpuEngine*>( StudioError{
					StudioErrorCode::PhysicsFailure, "PhysicsStudio.NavalHydrodynamicsGpu", ex.what() } );
			}
			g.navalHydroGpu = std::move( gpu );
		}
		return studioOk<engine::physics::frontier::NavalAndSubmergedHydrodynamicsGpuEngine*>( g.navalHydroGpu.get() );
	}

	[[nodiscard]] StudioResult<engine::physics::frontier::ThermodynamicsFireGpuRunner*>
	enableThermodynamicsFireGpu( id<MTLDevice> dev, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
								 engine::core::ConfigRegistry* registryOverride = nullptr ) {
		auto cpuRes = enableThermodynamicsFire( registryOverride );
		if ( !cpuRes ) {
			return studioErr<engine::physics::frontier::ThermodynamicsFireGpuRunner*>(
				std::move( cpuRes ).error() );
		}
		auto& g = ensureMetalGpuState();
		if ( g.thermoFireGpu == nullptr ) {
			auto gpu = std::make_unique<engine::physics::frontier::ThermodynamicsFireGpuRunner>();
			try {
				gpu->init( dev, queue, lib, thermoFireCfg_ );
			} catch ( const std::exception& ex ) {
				return studioErr<engine::physics::frontier::ThermodynamicsFireGpuRunner*>( StudioError{
					StudioErrorCode::PhysicsFailure, "PhysicsStudio.ThermodynamicsFireGpu", ex.what() } );
			}
			g.thermoFireGpu = std::move( gpu );
		}
		return studioOk<engine::physics::frontier::ThermodynamicsFireGpuRunner*>( g.thermoFireGpu.get() );
	}
#endif

	// ---- Unit-Safe Gravity & Simulation Controls ----
	void setGravity( engine::units::GravityVector g ) noexcept {
		gravity_ = g;
		tgsCfg_.gravityMps2 = g.signedMps2();
		if ( tgsSolver_ != nullptr ) {
			tgsSolver_->setConfig( tgsCfg_ );
		}
		featherstoneCfg_.gravityMps2 = g.signedMps2();
		if ( featherstoneWorld_ != nullptr ) {
			featherstoneWorld_->setConfig( featherstoneCfg_ );
		}
		xpbdCfg_.gravityMps2 = g.signedMps2();
		if ( xpbdSolver_ != nullptr ) {
			xpbdSolver_->setConfig( xpbdCfg_ );
		}
		mpmCfg_.gravityMps2 = g.signedMps2();
		apicCfg_.gravityMps2 = g.signedMps2();
		surfaceLiquidCfg_.gravityMps2 = std::clamp( g.positiveMagnitudeMps2(), 0.0f, 50.0f );
		if ( surfaceLiquid_ != nullptr ) {
			surfaceLiquid_->mutableConfig().gravityMps2 = surfaceLiquidCfg_.gravityMps2;
		}
		cosseratCfg_.gravityMps2 = std::clamp( g.signedMps2(), -50.0f, 50.0f );
		vehicleCfg_.gravityMps2 = std::clamp( g.positiveMagnitudeMps2(), 0.1f, 50.0f );
		ballisticsCfg_.gravityMps2 = g.vectorMps2();
		anatomicalRagdollCfg_.gravityMps2 = g.signedMps2();
		euphoriaCfg_.gravityMps2 = g.positiveMagnitudeMps2();
		exactIslandCfg_.gravityMps2 = static_cast<double>( g.signedMps2() );
		largeWorldCfg_.gravityZ = g.signedMps2();
		hyperelasticFemCfg_.gravityMps2 = g.signedMps2();
		if ( hyperelasticFemSlicing_ != nullptr ) {
			hyperelasticFemSlicing_->config.gravityMps2 = g.signedMps2();
			hyperelasticFemSlicing_->femSolver.setGravityZ( g.signedMps2() );
		}
		flightAeroCfg_.gravityMps2 = std::clamp( g.positiveMagnitudeMps2(), 0.1f, 50.0f );
		granularCfg_.gravityMps2 = std::clamp( g.positiveMagnitudeMps2(), 0.1f, 50.0f );
		navalHydroCfg_.gravityMps2 = std::clamp( g.positiveMagnitudeMps2(), 0.1f, 50.0f );
	}

	void setDecayEnvironment( const engine::physics::deformation::multiscale::DecayEnvironmentCatalyst& env ) noexcept {
		decayEnv_ = env;
	}
	[[nodiscard]] const engine::physics::deformation::multiscale::DecayEnvironmentCatalyst&
	decayEnvironment() const noexcept {
		return decayEnv_;
	}

	void setCrowdRagdollEnvironment(
		const engine::physics::ragdoll::frontier::EnvironmentSurfaceQuery& env ) noexcept {
		crowdRagdollEnv_ = env;
	}
	[[nodiscard]] const engine::physics::ragdoll::frontier::EnvironmentSurfaceQuery&
	crowdRagdollEnvironment() const noexcept {
		return crowdRagdollEnv_;
	}

	void markBlastFieldActive( bool active = true ) noexcept { blastFieldHasActivity_ = active; }

	[[nodiscard]] engine::units::GravityVector gravity() const noexcept { return gravity_; }

	// ---- Fluent Rigid Body Composition & Unit-Safe Inspection ----
	[[nodiscard]] RigidBodyBuilder spawnRigidBody() noexcept { return RigidBodyBuilder( *this ); }

	[[nodiscard]] engine::units::Pos3Meters bodyPosition( RigidBodyHandle handle ) const noexcept {
		if ( !handle.valid() ) {
			return engine::units::Pos3Meters{};
		}
		if ( handle.inTgsSolver ) {
			if ( tgsSolver_ != nullptr && handle.slot < tgsSolver_->bodyCount() ) {
				return engine::units::Pos3Cm( tgsSolver_->positionCm( handle.slot ) ).toMeters();
			}
			return engine::units::Pos3Meters{};
		}
		if ( parallelWorld_ != nullptr && handle.slot < parallelWorld_->storage().count ) {
			return engine::units::Pos3Cm( parallelWorld_->storage().position( handle.slot ) ).toMeters();
		}
		return engine::units::Pos3Meters{};
	}

	[[nodiscard]] engine::units::Vel3Mps bodyVelocity( RigidBodyHandle handle ) const noexcept {
		if ( !handle.valid() ) {
			return engine::units::Vel3Mps::zero();
		}
		if ( handle.inTgsSolver ) {
			if ( tgsSolver_ != nullptr && handle.slot < tgsSolver_->bodyCount() ) {
				return engine::units::Vel3Mps( tgsSolver_->velocityMps( handle.slot ) );
			}
			return engine::units::Vel3Mps::zero();
		}
		if ( parallelWorld_ != nullptr && handle.slot < parallelWorld_->storage().count ) {
			return engine::units::Vel3Mps( parallelWorld_->storage().velocity( handle.slot ) );
		}
		return engine::units::Vel3Mps::zero();
	}

	void applyImpulse( RigidBodyHandle handle, simd_float3 impulseNs,
					   engine::units::Pos3Meters worldPointM ) noexcept {
		if ( !handle.valid() ) {
			return;
		}
		if ( handle.inTgsSolver ) {
			if ( tgsSolver_ != nullptr && handle.slot < tgsSolver_->bodyCount() ) {
				tgsSolver_->applyImpulseNs( handle.slot, impulseNs );
				if ( handle.slot < tgsBodyMeta_.size() && tgsBodyMeta_[handle.slot].isDynamic ) {
					const simd_float3 posM =
						engine::units::Pos3Cm( tgsSolver_->positionCm( handle.slot ) ).toMeters().raw();
					const simd_float3 armM = worldPointM.raw() - posM;
					const simd_float3 torqueImpulse = simd_cross( armM, impulseNs );
					if ( simd_length_squared( torqueImpulse ) > 0.0f ) {
						const simd_float4 q = tgsSolver_->rotation( handle.slot );
						const simd_float3 localTorque =
							engine::physics::collision::gjk_math::quatRotateInv( q, torqueImpulse );
						const simd_float3 localDeltaW =
							simd_mul( tgsBodyMeta_[handle.slot].localInvInertiaKgM2, localTorque );
						const simd_float3 worldDeltaW =
							engine::physics::collision::gjk_math::quatRotate( q, localDeltaW );
						tgsSolver_->setAngularVelocityRadS(
							handle.slot, tgsSolver_->angularVelocityRadS( handle.slot ) + worldDeltaW );
					}
				}
			}
			return;
		}
		if ( parallelWorld_ != nullptr && handle.slot < parallelWorld_->storage().count ) {
			parallelWorld_->applyImpulse( handle.slot, impulseNs, worldPointM.toCm().raw() );
		}
	}

	// Zero steady-state heap allocations: steps ONLY enabled & populated physics solvers!
	void step( engine::units::Seconds dt ) {
		const float dtSec = dt.raw();
		if ( !initialized_ || dtSec <= 0.0f ) {
			return;
		}
		if ( tgsSolver_ != nullptr && tgsSolver_->bodyCount() > 0u ) {
			tgsSolver_->step( dtSec );
		}
		if ( parallelWorld_ != nullptr && parallelWorld_->storage().count > 0u ) {
			const uint32_t substeps = std::max<uint32_t>( 1u, studioCfg_.defaultSubsteps );
			const float subDt = dtSec / static_cast<float>( substeps );
			for ( uint32_t s = 0u; s < substeps; ++s ) {
				parallelWorld_->step( subDt, gravity_.vectorMps2(), parallelCfg_ );
				if ( ragdollSystem_ != nullptr ) {
					ragdollSystem_->stepAll( *parallelWorld_, subDt );
				}
			}
		}
		if ( featherstoneWorld_ != nullptr && featherstoneWorld_->articulationCount() > 0u ) {
			featherstoneWorld_->step( static_cast<double>( dtSec ) );
		}
		if ( xpbdSolver_ != nullptr && xpbdSolver_->particleCount() > 0u ) {
			xpbdSolver_->step( dtSec );
		}
		if ( vehicleWorld_ != nullptr && vehicleWorld_->isEnabled() ) {
			(void)vehicleWorld_->step( dtSec );
		}
		if ( cosseratWorld_ != nullptr && cosseratWorld_->isInitialized() ) {
			cosseratWorld_->step( dtSec, fieldBus_ );
		}
		if ( aeroVortex_ != nullptr && ( aeroVortex_->activeVortexCount() > 0u || hasActiveAeroShockwave() ) ) {
			aeroVortex_->stepCpu( dtSec );
		}
		if ( blastField_ != nullptr && blastFieldHasActivity_ ) {
			(void)blastField_->stepCpu( dtSec );
		}
		if ( explosionEngine_ != nullptr && explosionEngine_->isInitialized() ) {
			explosionEngine_->step( dtSec, ballistics_.get(), fieldBus_ );
		}
		if ( ballistics_ != nullptr && ballistics_->isInitialized() ) {
			ballistics_->step( dtSec, fieldBus_ );
		}
		if ( surfaceLiquid_ != nullptr && surfaceLiquid_->isActive() ) {
			if ( fieldBus_ != nullptr ) {
				(void)surfaceLiquid_->ingestBusDeposits( *fieldBus_ );
				surfaceLiquid_->syncForcingFromBus( *fieldBus_ );
			}
			surfaceLiquid_->stepCpu( dtSec );
			if ( fieldBus_ != nullptr ) {
				(void)surfaceLiquid_->emitBusSubstrateFeedback( *fieldBus_ );
			}
		}
		if ( crowdRagdollPool_ != nullptr && crowdRagdollPool_->ragdollCount() > 0u ) {
			(void)crowdRagdollPool_->step( crowdRagdollEnv_, dtSec );
		}
		if ( decayField_ != nullptr && decayCatalog_ != nullptr && decayField_->stampCount() > 0u ) {
			decayField_->advanceAge( dtSec, decayEnv_, *decayCatalog_ );
		}
		if ( oceanSpectrum_ != nullptr && oceanSpectrum_->autoAdvanceTime ) {
			oceanSpectrum_->simTimeSec += dtSec;
		}
		if ( largeWorldIsland_ != nullptr && largeWorldIsland_->bodyCount() > 0u ) {
			largeWorldIsland_->stepIslandLocal( dtSec );
		}
	}

	// ---- Fluent Unit-Safe Cross-Subsystem Physics Recipes ----

	// Single-call detonation coupling ExplosionEngine + CompressibleBlastField + AeroVortexField
	// + BallisticsEngine shrapnel + CrowdRagdollPool + PhysicalFieldBus!
	[[nodiscard]] StudioResult<DetonationRecipeResult>
	detonate( engine::units::Pos3Meters origin, engine::units::Kilograms tntEquivalent,
			  engine::combat::ballistics::ExplosiveRegime regime = engine::combat::ballistics::kExplosiveTNT,
			  engine::combat::ballistics::CasingGeometry casingGeometry =
				  engine::combat::ballistics::kCasingBareCharge,
			  engine::units::Kilograms casingMass = engine::units::Kilograms( 0.0f ),
			  uint32_t requestedFragments = 0u, simd_float3 direction = simd_float3{ 0.0f, 0.0f, 1.0f },
			  engine::combat::ballistics::CraterMediumKind craterMedium =
				  engine::combat::ballistics::kCraterLooseSoil ) {
		if ( !initialized_ ) {
			return studioErr<DetonationRecipeResult>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.Detonate", "PhysicsStudio is not initialized" } );
		}
		const float massKg = tntEquivalent.raw();
		if ( !std::isfinite( massKg ) || massKg <= 0.0f ) {
			return studioErr<DetonationRecipeResult>( StudioError{
				StudioErrorCode::InvalidArgument, "PhysicsStudio.Detonate",
				"tntEquivalent must be finite and > 0 kg" } );
		}

		DetonationRecipeResult out{};
		const float cubeRootMass = std::cbrt( massKg );
		const float coreRadiusM = std::clamp( 0.45f * cubeRootMass, 0.25f, 6.0f );
		const float peakOverpressurePa = std::clamp( 1.2e5f * std::pow( massKg, 0.45f ), 2.5e4f, 4.0e6f );
		out.estimatedPeakOverpressurePa = peakOverpressurePa;

		if ( explosionEngine_ != nullptr ) {
			engine::combat::ballistics::DetonationDesc desc{};
			desc.posM = origin.raw();
			desc.dir = direction;
			desc.regime = regime;
			desc.casingGeometry = casingGeometry;
			desc.craterMedium = craterMedium;
			desc.chargeMassKg = massKg;
			desc.casingMassKg = std::max( 0.0f, casingMass.raw() );
			desc.requestedFragmentCount = requestedFragments;
			desc.deterministicSeed = nextDetonationSeed_++;
			out.explosion = explosionEngine_->detonate( desc, ballistics_.get(), fieldBus_ );
			out.injectedIntoExplosionEngine = true;
		}

		if ( blastField_ != nullptr ) {
			const auto src = engine::physics::frontier::makeBlastDetonation(
				origin.raw(), coreRadiusM, peakOverpressurePa, 1600.0f, 220.0f );
			blastField_->injectDetonation( src );
			blastFieldHasActivity_ = true;
			out.injectedIntoBlastField = true;
		}

		if ( aeroVortex_ != nullptr ) {
			const float posDurS = std::clamp( 0.025f * cubeRootMass, 0.01f, 0.5f );
			const float maxRangeM = std::clamp( 25.0f * cubeRootMass, 15.0f, 250.0f );
			(void)aeroVortex_->triggerShockwave( origin.raw(), peakOverpressurePa, posDurS, maxRangeM );
			out.triggeredAeroShockwave = true;
		}

		if ( fieldBus_ != nullptr && !out.injectedIntoExplosionEngine &&
			 fieldBus_->velocityPressure().isEnabled() ) {
			engine::core::fields::PressureImpulseEventGpu ev{};
			ev.worldX = origin.raw().x;
			ev.worldY = origin.raw().y;
			ev.worldZ = origin.raw().z;
			ev.overpressurePa = peakOverpressurePa;
			const float dLen = simd_length( direction );
			const simd_float3 dUnit = ( dLen > 1.0e-5f ) ? ( direction / dLen ) : simd_float3{ 0.0f, 0.0f, 1.0f };
			ev.impulseDirX = dUnit.x;
			ev.impulseDirY = dUnit.y;
			ev.impulseDirZ = dUnit.z;
			uint32_t flags = engine::core::fields::kPressureFlagSupersonicShock;
			if ( peakOverpressurePa >= 35000.0f ) {
				flags |= engine::core::fields::kPressureFlagStructuralHazard;
			}
			ev.sourceAndFlags = engine::core::fields::packPressureImpulseMeta(
				engine::core::fields::kPressureSourceBlastShock, flags );
			out.pushedFallbackBusImpulse = fieldBus_->velocityPressure().pushPressureImpulse( ev );
		}

		if ( crowdRagdollPool_ != nullptr && crowdRagdollPool_->ragdollCount() > 0u ) {
			const float disturbRadiusCm = std::clamp( 8.0f * cubeRootMass, 4.0f, 40.0f ) * 100.0f;
			const float radialImpulseNs = std::clamp( 180.0f * cubeRootMass, 50.0f, 2500.0f );
			out.crowdRagdollsDisturbed =
				crowdRagdollPool_->disturbInRadius( origin.toCm().raw(), disturbRadiusCm, radialImpulseNs );
		}

		return studioOk<DetonationRecipeResult>( out );
	}

	// Unit-safe liquid deposition into SurfaceLiquidField and/or PhysicalFieldBus.
	[[nodiscard]] StudioResult<SurfaceLiquidDepositResult>
	depositSurfaceLiquid( engine::units::Pos3Meters worldPosM, uint32_t thermoSpeciesId, float volumeMl,
						  engine::units::Meters splashRadius = engine::units::Meters( 0.0f ),
						  float impactSpeedMps = 1.5f, float tempC = 20.0f, float soluteConcentration01 = -1.0f,
						  uint32_t sourceKind = engine::core::fields::kDepositSourceCustom,
						  uint32_t depositFlags = engine::core::fields::kDepositFlagNone,
						  bool emitToBusEvenIfDirect = false ) noexcept {
		if ( !initialized_ ) {
			return studioErr<SurfaceLiquidDepositResult>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.SurfaceLiquid",
				"PhysicsStudio is not initialized" } );
		}
		if ( !std::isfinite( volumeMl ) || volumeMl <= 0.0f ) {
			return studioErr<SurfaceLiquidDepositResult>( StudioError{
				StudioErrorCode::InvalidArgument, "PhysicsStudio.SurfaceLiquid",
				"volumeMl must be finite and > 0" } );
		}

		SurfaceLiquidDepositResult out{};
		if ( surfaceLiquid_ != nullptr && surfaceLiquid_->isActive() ) {
			const float dx = surfaceLiquid_->config().cellSizeM;
			uint32_t cx = 0u;
			uint32_t cy = 0u;
			if ( dx > 0.0f && surfaceLiquid_->patchFrame().worldToCell(
								  worldPosM.raw(), surfaceLiquid_->dimX(), surfaceLiquid_->dimY(), dx, cx, cy ) ) {
				const float volM3 = volumeMl * 1.0e-6f;
				const float radM = std::max( 0.0f, splashRadius.raw() );
				if ( radM > dx * 0.5f ) {
					const float radCells = radM / dx;
					const float areaM2 = std::max( dx * dx, 3.14159265f * radM * radM );
					surfaceLiquid_->depositCircle( static_cast<float>( cx ), static_cast<float>( cy ), radCells,
												   thermoSpeciesId, volM3 / areaM2, soluteConcentration01, 0.0f );
				} else {
					surfaceLiquid_->depositCell( cx, cy, thermoSpeciesId, volM3 / ( dx * dx ),
												 soluteConcentration01, 0.0f );
				}
				out.depositedDirect = true;
				out.cellX = cx;
				out.cellY = cy;
			}
		}

		if ( fieldBus_ != nullptr && fieldBus_->surfaceLiquid().isEnabled() &&
			 ( !out.depositedDirect || emitToBusEvenIfDirect ) ) {
			const uint32_t busSpeciesId =
				engine::physics::fluids::frontier::toBusLiquidSpeciesId( thermoSpeciesId );
			engine::core::fields::SurfaceDepositEventGpu ev{};
			ev.worldX = worldPosM.raw().x;
			ev.worldY = worldPosM.raw().y;
			ev.worldZ = worldPosM.raw().z;
			ev.volumeMl = volumeMl;
			ev.speciesAndFlags =
				engine::core::fields::packSurfaceDepositMeta( busSpeciesId, sourceKind, depositFlags );
			ev.impactSpeedMps = std::max( 0.0f, impactSpeedMps );
			ev.tempC = tempC;
			ev.soluteConcentration01 = ( soluteConcentration01 >= 0.0f ) ? soluteConcentration01 : 0.0f;
			out.pushedToFieldBus = fieldBus_->surfaceLiquid().pushSurfaceDeposit( ev );
		}

		return studioOk<SurfaceLiquidDepositResult>( out );
	}

	// Advances 48-mode physical decay (optionally enriching environmental catalyst from PhysicalFieldBus!).
	[[nodiscard]] StudioResult<uint32_t>
	advancePhysicalDecay( engine::units::Seconds dt,
						  const engine::physics::deformation::multiscale::DecayEnvironmentCatalyst* envOverride =
							  nullptr,
						  engine::units::Pos3Meters sampleBusPosM = engine::units::Pos3Meters{} ) noexcept {
		if ( !initialized_ ) {
			return studioErr<uint32_t>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.DecayAndAging",
				"PhysicsStudio is not initialized" } );
		}
		if ( decayField_ == nullptr || decayCatalog_ == nullptr ) {
			return studioErr<uint32_t>( StudioError{
				StudioErrorCode::PhysicsFailure, "PhysicsStudio.DecayAndAging",
				"DecayAndAgingDeformation is not enabled; call enableDecayAndAging() first" } );
		}
		if ( !std::isfinite( dt.raw() ) || dt.raw() < 0.0f ) {
			return studioErr<uint32_t>( StudioError{
				StudioErrorCode::InvalidArgument, "PhysicsStudio.DecayAndAging",
				"dt must be finite and >= 0" } );
		}

		engine::physics::deformation::multiscale::DecayEnvironmentCatalyst env =
			( envOverride != nullptr ) ? *envOverride : decayEnv_;
		if ( envOverride == nullptr && fieldBus_ != nullptr ) {
			if ( fieldBus_->thermalPhase().hasProducers() ) {
				const auto th = fieldBus_->thermalPhase().sampleThermal( sampleBusPosM.raw() );
				env.temperatureC = th.temperatureK - 273.15f;
				if ( th.rainRateMmHr > 0.0f ) {
					env.wetness01 = std::max( env.wetness01, std::clamp( th.rainRateMmHr / 12.0f, 0.0f, 1.0f ) );
				}
			}
			if ( fieldBus_->surfaceLiquid().hasProducers() ) {
				const auto liq = fieldBus_->surfaceLiquid().sampleSurfaceLiquid( sampleBusPosM.raw() );
				const float surfWet = std::clamp( liq.poreSaturation01 + 0.25f * liq.filmThicknessMm, 0.0f, 1.0f );
				env.wetness01 = std::max( env.wetness01, surfWet );
				if ( liq.primarySpeciesId == engine::core::fields::kLiquidSpeciesSaltBrine ) {
					env.salinity01 = std::max( env.salinity01, surfWet );
				}
				if ( liq.primarySpeciesId == engine::core::fields::kLiquidSpeciesAcidCorrosive ||
					 ( liq.surfaceFlags & engine::core::fields::kSurfFlagCorrosive ) != 0u ) {
					env.acidity01 = std::max( env.acidity01, std::max( 0.5f, surfWet ) );
				}
			}
		}

		decayField_->advanceAge( dt.raw(), env, *decayCatalog_ );
		return studioOk<uint32_t>( decayField_->stampCount() );
	}

	// Unit-safe ballistic round firing helpers (automatically coupled to PhysicalFieldBus wind/wetness!).
	[[nodiscard]] StudioResult<engine::combat::ballistics::WeaponFireResult>
	fireBallisticRound( engine::combat::ballistics::FirearmPresetId preset, engine::units::Pos3Meters muzzlePosM,
						simd_float3 aimDir, uint32_t guidedTargetId = 0u, uint32_t deterministicSeed = 0u,
						bool flushBlackPowderDelay = true ) noexcept {
		if ( !initialized_ ) {
			return studioErr<engine::combat::ballistics::WeaponFireResult>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.Ballistics",
				"PhysicsStudio is not initialized" } );
		}
		if ( ballistics_ == nullptr ) {
			return studioErr<engine::combat::ballistics::WeaponFireResult>( StudioError{
				StudioErrorCode::PhysicsFailure, "PhysicsStudio.Ballistics",
				"BallisticsEngine is not enabled; call enableBallisticsAndFirearms() first" } );
		}
		const auto spec = engine::combat::ballistics::makeFirearmPreset( preset );
		engine::combat::ballistics::WeaponRuntimeState state{};
		state.ammoInMagazine = std::max<uint32_t>( 1u, spec.magazineCapacity );
		state.rngState = ( deterministicSeed != 0u ) ? deterministicSeed : ( 0x51a7c3d1u ^ ( nextFirearmSeed_++ * 2654435761u ) );
		auto fireRes = ballistics_->triggerWeapon( spec, state, muzzlePosM.raw(), aimDir, fieldBus_, guidedTargetId );
		if ( flushBlackPowderDelay && fireRes.panFlashQueued ) {
			const float delaySec = fireRes.panIgnitionDelaySec;
			for ( uint32_t iter = 0u; iter < 16u && state.panFlashPending; ++iter ) {
				const float stepDt = std::clamp( state.ignitionDelayRemainingSec + 1.0e-3f, 1.0e-3f, 0.05f );
				fireRes = ballistics_->stepWeaponState( spec, state, stepDt, fieldBus_ );
			}
			fireRes.panIgnitionDelaySec = delaySec;
		}
		return studioOk<engine::combat::ballistics::WeaponFireResult>( fireRes );
	}

	[[nodiscard]] StudioResult<engine::combat::ballistics::WeaponFireResult>
	fireBallisticRound( const engine::combat::ballistics::FirearmSpec& spec,
						engine::combat::ballistics::WeaponRuntimeState& state,
						engine::units::Pos3Meters muzzlePosM, simd_float3 aimDir,
						uint32_t guidedTargetId = 0u ) noexcept {
		if ( !initialized_ ) {
			return studioErr<engine::combat::ballistics::WeaponFireResult>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.Ballistics",
				"PhysicsStudio is not initialized" } );
		}
		if ( ballistics_ == nullptr ) {
			return studioErr<engine::combat::ballistics::WeaponFireResult>( StudioError{
				StudioErrorCode::PhysicsFailure, "PhysicsStudio.Ballistics",
				"BallisticsEngine is not enabled; call enableBallisticsAndFirearms() first" } );
		}
		return studioOk<engine::combat::ballistics::WeaponFireResult>(
			ballistics_->triggerWeapon( spec, state, muzzlePosM.raw(), aimDir, fieldBus_, guidedTargetId ) );
	}

	[[nodiscard]] StudioResult<engine::combat::ballistics::WeaponFireResult>
	fireBallisticRound( uint32_t weaponInstanceId, engine::units::Pos3Meters muzzlePosM, simd_float3 aimDir,
						uint32_t guidedTargetId = 0u ) noexcept {
		if ( !initialized_ ) {
			return studioErr<engine::combat::ballistics::WeaponFireResult>( StudioError{
				StudioErrorCode::NotInitialized, "PhysicsStudio.Ballistics",
				"PhysicsStudio is not initialized" } );
		}
		if ( ballistics_ == nullptr ) {
			return studioErr<engine::combat::ballistics::WeaponFireResult>( StudioError{
				StudioErrorCode::PhysicsFailure, "PhysicsStudio.Ballistics",
				"BallisticsEngine is not enabled; call enableBallisticsAndFirearms() first" } );
		}
		return studioOk<engine::combat::ballistics::WeaponFireResult>(
			ballistics_->triggerWeaponInstance( weaponInstanceId, muzzlePosM.raw(), aimDir, fieldBus_,
												guidedTargetId ) );
	}

	// ---- Unit-Safe Scene Queries (0 steady-state allocs after rebuildQueryIndex!) ----
	[[nodiscard]] uint32_t addStaticQueryBox( engine::units::Pos3Meters centerM, engine::units::Meters halfX,
											  engine::units::Meters halfY, engine::units::Meters halfZ,
											  simd_float4 rot = engine::physics::rigid::identity,
											  uint32_t layerMask = ~0u, uint64_t explicitId = 0u ) {
		if ( sceneQueries_ == nullptr ) {
			return UINT32_MAX;
		}
		const uint64_t cid = explicitId != 0u ? explicitId : nextColliderId_++;
		return sceneQueries_->addBox( cid, centerM.toCm().raw(), rot,
									  simd_float3{ halfX.toCentimeters().raw(), halfY.toCentimeters().raw(),
												   halfZ.toCentimeters().raw() },
									  layerMask );
	}

	[[nodiscard]] uint32_t addStaticQuerySphere( engine::units::Pos3Meters centerM,
												 engine::units::Meters radius, uint32_t layerMask = ~0u,
												 uint64_t explicitId = 0u ) {
		if ( sceneQueries_ == nullptr ) {
			return UINT32_MAX;
		}
		const uint64_t cid = explicitId != 0u ? explicitId : nextColliderId_++;
		return sceneQueries_->addSphere( cid, centerM.toCm().raw(), radius.toCentimeters().raw(), layerMask );
	}

	void rebuildQueryIndex() {
		if ( sceneQueries_ != nullptr ) {
			sceneQueries_->rebuildSpatialIndex();
		}
	}

	[[nodiscard]] RaycastHitMeters raycastClosest( engine::units::Pos3Meters originM, simd_float3 unitDir,
												   engine::units::Meters maxDistance,
												   uint32_t layerMask = ~0u ) const noexcept {
		RaycastHitMeters out{};
		if ( sceneQueries_ == nullptr ) {
			return out;
		}
		engine::physics::collision::frontier::RayQuery q{};
		q.originCm = originM.toCm().raw();
		q.dir = unitDir;
		q.maxDistCm = maxDistance.toCentimeters().raw();
		q.layerMask = layerMask;
		const auto raw = sceneQueries_->raycastClosest( q );
		out.hit = raw.hit;
		out.startedPenetrating = raw.startedPenetrating;
		out.colliderId = raw.colliderId;
		out.colliderIndex = raw.colliderIndex;
		out.distance = engine::units::Centimeters( raw.t ).toMeters();
		out.point = engine::units::Pos3Cm( raw.pointCm ).toMeters();
		out.normal = raw.normal;
		return out;
	}

	[[nodiscard]] engine::physics::collision::frontier::CharacterMoveResult
	moveCharacterCapsule( engine::units::Pos3Meters centerM, engine::units::Meters radius,
						  engine::units::Meters halfHeight, simd_float3 requestedDeltaM,
						  bool wasGrounded = true, uint32_t layerMask = ~0u ) {
		if ( sceneQueries_ == nullptr || moveWorkspace_ == nullptr ) {
			return engine::physics::collision::frontier::CharacterMoveResult{};
		}
		engine::physics::collision::frontier::CharacterCapsule cap{};
		cap.centerCm = centerM.toCm().raw();
		cap.radiusCm = radius.toCentimeters().raw();
		cap.halfHeightCm = halfHeight.toCentimeters().raw();
		const simd_float3 deltaCm = engine::units::Pos3Meters( requestedDeltaM ).toCm().raw();
		return sceneQueries_->moveCharacterCapsule( cap, deltaCm, wasGrounded, *moveWorkspace_, layerMask );
	}

	// ---- Direct Raw Escape Hatches (nullptr when disabled -> zero-cost opt-in) ----
	[[nodiscard]] const PhysicsStudioConfig& config() const noexcept { return studioCfg_; }
	[[nodiscard]] const engine::physics::rigid::ParallelSolverConfig& parallelSolverConfig() const noexcept {
		return parallelCfg_;
	}
	[[nodiscard]] const engine::physics::rigid::JointsConfig& jointsConfig() const noexcept {
		return jointsCfg_;
	}
	[[nodiscard]] const engine::physics::collision::Qbvh4Config& qbvhConfig() const noexcept {
		return qbvhCfg_;
	}
	[[nodiscard]] const engine::physics::collision::GjkEpaConfig& gjkEpaConfig() const noexcept {
		return gjkEpaCfg_;
	}
	[[nodiscard]] const engine::physics::collision::frontier::GpuCollisionPipelineConfig&
	gpuCollisionConfig() const noexcept {
		return gpuCollisionCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::MpmContinuumConfig& mpmConfig() const noexcept {
		return mpmCfg_;
	}
	[[nodiscard]] const engine::physics::fluids::FluidGasComputeConfig& fluidGasConfig() const noexcept {
		return fluidGasCfg_;
	}
	[[nodiscard]] const engine::physics::fluids::frontier::ApicFlipLiquidConfig& apicConfig() const noexcept {
		return apicCfg_;
	}
	[[nodiscard]] const engine::physics::fluids::frontier::SurfaceLiquidFieldConfig&
	surfaceLiquidConfig() const noexcept {
		return surfaceLiquidCfg_;
	}
	[[nodiscard]] const engine::physics::deformation::multiscale::DecayAndAgingDeformationConfig&
	decayConfig() const noexcept {
		return decayCfg_;
	}
	[[nodiscard]] const engine::physics::deformation::multiscale::NestedDeformationClipmapConfig&
	nestedDeformationClipmapConfig() const noexcept {
		return nestedClipmapCfg_;
	}
	[[nodiscard]] const engine::physics::deformation::multiscale::SurfaceDentGougeConfig&
	surfaceDentGougeConfig() const noexcept {
		return surfaceDentCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::CompressibleBlastFieldConfig&
	compressibleBlastFieldConfig() const noexcept {
		return blastFieldCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::AeroVortexFieldConfig&
	aeroVortexFieldConfig() const noexcept {
		return aeroVortexCfg_;
	}
	[[nodiscard]] const engine::physics::fluids::frontier::OceanSpectrumCouplerConfig&
	oceanSpectrumCouplerConfig() const noexcept {
		return oceanSpectrumCfg_;
	}
	[[nodiscard]] const engine::physics::fluids::frontier::SparseFluidVdbConfig&
	sparseFluidVdbConfig() const noexcept {
		return sparseFluidVdbCfg_;
	}
	[[nodiscard]] const engine::physics::fields::CosseratRopesAndElectromagnetismConfig&
	cosseratRopesAndEmConfig() const noexcept {
		return cosseratCfg_;
	}
	[[nodiscard]] const engine::physics::vehicles::VehicleAndMachineryDynamicsConfig&
	vehiclesAndMachineryConfig() const noexcept {
		return vehicleCfg_;
	}
	[[nodiscard]] const engine::combat::ballistics::BallisticsAndFirearmsConfig&
	ballisticsConfig() const noexcept {
		return ballisticsCfg_;
	}
	[[nodiscard]] const engine::combat::ballistics::ExplosionsAndFragmentationConfig&
	explosionsConfig() const noexcept {
		return explosionsCfg_;
	}
	[[nodiscard]] const engine::physics::ragdoll::frontier::AnatomicalRagdollConstraintsConfig&
	anatomicalRagdollConfig() const noexcept {
		return anatomicalRagdollCfg_;
	}
	[[nodiscard]] const engine::physics::ragdoll::frontier::EuphoriaBalanceControllerConfig&
	euphoriaBalanceConfig() const noexcept {
		return euphoriaCfg_;
	}
	[[nodiscard]] const engine::physics::ragdoll::frontier::PoseMatchedGetUpAndCrowdConfig&
	crowdRagdollConfig() const noexcept {
		return crowdRagdollCfg_;
	}
	[[nodiscard]] const engine::physics::rigid::frontier::MeshSdfBuoyancyColliderConfig&
	meshSdfBuoyancyConfig() const noexcept {
		return meshSdfBuoyancyCfg_;
	}

	// ---- Physics/FrontierNext Waves A-C Config Getters ----
	[[nodiscard]] const engine::physics::frontier::IpcBarrierContactSolverConfig&
	ipcBarrierContactConfig() const noexcept {
		return ipcBarrierCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::UnifiedMultiphysicsCouplerAndTribologyConfig&
	unifiedMultiphysicsCouplerConfig() const noexcept {
		return unifiedCouplerCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::ExactIslandAndSymplecticSolverConfig&
	exactIslandSymplecticConfig() const noexcept {
		return exactIslandCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::DeterministicLargeWorldGpuPhysicsConfig&
	deterministicLargeWorldConfig() const noexcept {
		return largeWorldCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::HyperelasticFemAndDynamicSlicingConfig&
	hyperelasticFemSlicingConfig() const noexcept {
		return hyperelasticFemCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::DifferentiablePhysicsEngineConfig&
	differentiablePhysicsConfig() const noexcept {
		return differentiableCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::ModalVibroAcousticsConfig&
	modalVibroAcousticsConfig() const noexcept {
		return modalAcousticsCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::GranularAndTerramechanicsConfig&
	granularTerramechanicsConfig() const noexcept {
		return granularCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::FlightAndAeroSurfacePhysicsConfig&
	flightAeroSurfaceConfig() const noexcept {
		return flightAeroCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::NavalAndSubmergedHydrodynamicsConfig&
	navalHydrodynamicsConfig() const noexcept {
		return navalHydroCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::ThermodynamicsAndFirePropagationConfig&
	thermodynamicsFireConfig() const noexcept {
		return thermoFireCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::ElectromechanicsAndCircuitPhysicsConfig&
	electromechanicsCircuitConfig() const noexcept {
		return electromechanicsCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::InteractiveBioAndSlicingPhysicsConfig&
	interactiveBioSlicingConfig() const noexcept {
		return interactiveBioCfg_;
	}
	[[nodiscard]] const engine::physics::frontier::NonEuclideanAndMultiFramePhysicsConfig&
	nonEuclideanMultiFrameConfig() const noexcept {
		return nonEuclideanCfg_;
	}

	// ---- Opt-In Presence Checks (`has*()`) ----
	[[nodiscard]] bool hasSurfaceLiquidField() const noexcept { return surfaceLiquid_ != nullptr; }
	[[nodiscard]] bool hasDecayAndAging() const noexcept {
		return decayField_ != nullptr && decayCatalog_ != nullptr;
	}
	[[nodiscard]] bool hasNestedDeformationClipmap() const noexcept { return nestedClipmap_ != nullptr; }
	[[nodiscard]] bool hasSurfaceDentGouge() const noexcept { return surfaceDentField_ != nullptr; }
	[[nodiscard]] bool hasCompressibleBlastField() const noexcept { return blastField_ != nullptr; }
	[[nodiscard]] bool hasAeroVortexField() const noexcept { return aeroVortex_ != nullptr; }
	[[nodiscard]] bool hasOceanSpectrumCoupler() const noexcept { return oceanSpectrum_ != nullptr; }
	[[nodiscard]] bool hasSparseFluidVdb() const noexcept { return sparseFluidVdb_ != nullptr; }
	[[nodiscard]] bool hasCosseratRopesAndEm() const noexcept { return cosseratWorld_ != nullptr; }
	[[nodiscard]] bool hasVehiclesAndMachinery() const noexcept { return vehicleWorld_ != nullptr; }
	[[nodiscard]] bool hasBallisticsAndFirearms() const noexcept { return ballistics_ != nullptr; }
	[[nodiscard]] bool hasExplosionsAndFragmentation() const noexcept { return explosionEngine_ != nullptr; }
	[[nodiscard]] bool hasAnatomicalRagdoll() const noexcept { return anatomicalRagdollTone_ != nullptr; }
	[[nodiscard]] bool hasEuphoriaBalance() const noexcept { return euphoriaBalance_ != nullptr; }
	[[nodiscard]] bool hasCrowdRagdollPool() const noexcept { return crowdRagdollPool_ != nullptr; }
	[[nodiscard]] bool hasMeshSdfBuoyancy() const noexcept { return meshSdfBuoyancy_ != nullptr; }
	[[nodiscard]] bool hasIpcBarrierContact() const noexcept { return ipcBarrierSolver_ != nullptr; }
	[[nodiscard]] bool hasUnifiedMultiphysicsCoupler() const noexcept { return unifiedCoupler_ != nullptr; }
	[[nodiscard]] bool hasExactIslandSymplectic() const noexcept { return exactIslandSolver_ != nullptr; }
	[[nodiscard]] bool hasDeterministicLargeWorld() const noexcept { return largeWorldIsland_ != nullptr; }
	[[nodiscard]] bool hasHyperelasticFemSlicing() const noexcept { return hyperelasticFemSlicing_ != nullptr; }
	[[nodiscard]] bool hasDifferentiablePhysics() const noexcept { return differentiablePhysics_ != nullptr; }
	[[nodiscard]] bool hasModalVibroAcoustics() const noexcept { return modalAcoustics_ != nullptr; }
	[[nodiscard]] bool hasGranularTerramechanics() const noexcept { return granularTerramechanics_ != nullptr; }
	[[nodiscard]] bool hasFlightAeroSurface() const noexcept { return flightAeroSurface_ != nullptr; }
	[[nodiscard]] bool hasNavalHydrodynamics() const noexcept { return navalHydrodynamics_ != nullptr; }
	[[nodiscard]] bool hasThermodynamicsFire() const noexcept { return thermoFire_ != nullptr; }
	[[nodiscard]] bool hasElectromechanicsCircuit() const noexcept { return electromechanics_ != nullptr; }
	[[nodiscard]] bool hasInteractiveBioSlicing() const noexcept { return interactiveBioSlicing_ != nullptr; }
	[[nodiscard]] bool hasNonEuclideanMultiFrame() const noexcept { return nonEuclideanWorld_ != nullptr; }

	[[nodiscard]] engine::physics::rigid::ParallelPhysicsWorld* parallelWorld() noexcept {
		return parallelWorld_.get();
	}
	[[nodiscard]] const engine::physics::rigid::ParallelPhysicsWorld* parallelWorld() const noexcept {
		return parallelWorld_.get();
	}
	[[nodiscard]] engine::physics::rigid::frontier::TgsSoftCcdSolver* tgsSolver() noexcept {
		return tgsSolver_.get();
	}
	[[nodiscard]] const engine::physics::rigid::frontier::TgsSoftCcdSolver* tgsSolver() const noexcept {
		return tgsSolver_.get();
	}
	[[nodiscard]] engine::physics::rigid::frontier::FeatherstoneArticulationWorld* featherstone() noexcept {
		return featherstoneWorld_.get();
	}
	[[nodiscard]] const engine::physics::rigid::frontier::FeatherstoneArticulationWorld*
	featherstone() const noexcept {
		return featherstoneWorld_.get();
	}
	[[nodiscard]] engine::physics::frontier::XpbdSoftBodyClothSolver* xpbdSoftBody() noexcept {
		return xpbdSolver_.get();
	}
	[[nodiscard]] const engine::physics::frontier::XpbdSoftBodyClothSolver* xpbdSoftBody() const noexcept {
		return xpbdSolver_.get();
	}
	[[nodiscard]] engine::physics::frontier::MpmParticleBatch* mpmBatch() noexcept { return mpmBatch_.get(); }
	[[nodiscard]] const engine::physics::frontier::MpmParticleBatch* mpmBatch() const noexcept {
		return mpmBatch_.get();
	}
	[[nodiscard]] engine::physics::collision::frontier::SceneQueryWorld* sceneQueries() noexcept {
		return sceneQueries_.get();
	}
	[[nodiscard]] const engine::physics::collision::frontier::SceneQueryWorld* sceneQueries() const noexcept {
		return sceneQueries_.get();
	}
	[[nodiscard]] engine::physics::ragdoll::ArticulatedRigSystem* ragdoll() noexcept {
		return ragdollSystem_.get();
	}
	[[nodiscard]] const engine::physics::ragdoll::ArticulatedRigSystem* ragdoll() const noexcept {
		return ragdollSystem_.get();
	}
	[[nodiscard]] engine::physics::ik::TerrainIkSolver* terrainIk() noexcept { return terrainIkSolver_.get(); }
	[[nodiscard]] const engine::physics::ik::TerrainIkSolver* terrainIk() const noexcept {
		return terrainIkSolver_.get();
	}
	[[nodiscard]] engine::physics::ik::TerrainProbeScene* terrainProbeScene() noexcept {
		return terrainProbeScene_.get();
	}
	[[nodiscard]] const engine::physics::ik::TerrainProbeScene* terrainProbeScene() const noexcept {
		return terrainProbeScene_.get();
	}
	[[nodiscard]] engine::physics::fluids::frontier::SurfaceLiquidField* surfaceLiquid() noexcept {
		return surfaceLiquid_.get();
	}
	[[nodiscard]] const engine::physics::fluids::frontier::SurfaceLiquidField* surfaceLiquid() const noexcept {
		return surfaceLiquid_.get();
	}
	[[nodiscard]] engine::physics::deformation::multiscale::DecayDeformationField* decayField() noexcept {
		return decayField_.get();
	}
	[[nodiscard]] const engine::physics::deformation::multiscale::DecayDeformationField*
	decayField() const noexcept {
		return decayField_.get();
	}
	[[nodiscard]] engine::physics::deformation::multiscale::DecayMechanismCatalog* decayCatalog() noexcept {
		return decayCatalog_.get();
	}
	[[nodiscard]] const engine::physics::deformation::multiscale::DecayMechanismCatalog*
	decayCatalog() const noexcept {
		return decayCatalog_.get();
	}
	[[nodiscard]] engine::physics::deformation::multiscale::NestedDeformationClipmapSystem*
	nestedDeformationClipmap() noexcept {
		return nestedClipmap_.get();
	}
	[[nodiscard]] const engine::physics::deformation::multiscale::NestedDeformationClipmapSystem*
	nestedDeformationClipmap() const noexcept {
		return nestedClipmap_.get();
	}
	[[nodiscard]] engine::physics::deformation::multiscale::ObjectSurfaceDentField* surfaceDentField() noexcept {
		return surfaceDentField_.get();
	}
	[[nodiscard]] const engine::physics::deformation::multiscale::ObjectSurfaceDentField*
	surfaceDentField() const noexcept {
		return surfaceDentField_.get();
	}
	[[nodiscard]] engine::physics::frontier::CompressibleBlastFieldSolver* compressibleBlastField() noexcept {
		return blastField_.get();
	}
	[[nodiscard]] const engine::physics::frontier::CompressibleBlastFieldSolver*
	compressibleBlastField() const noexcept {
		return blastField_.get();
	}
	[[nodiscard]] engine::physics::frontier::AeroVortexFieldSolver* aeroVortexField() noexcept {
		return aeroVortex_.get();
	}
	[[nodiscard]] const engine::physics::frontier::AeroVortexFieldSolver* aeroVortexField() const noexcept {
		return aeroVortex_.get();
	}
	[[nodiscard]] OceanSpectrumCouplerRuntime* oceanSpectrumCoupler() noexcept { return oceanSpectrum_.get(); }
	[[nodiscard]] const OceanSpectrumCouplerRuntime* oceanSpectrumCoupler() const noexcept {
		return oceanSpectrum_.get();
	}
	[[nodiscard]] SparseFluidVdbRuntime* sparseFluidVdb() noexcept { return sparseFluidVdb_.get(); }
	[[nodiscard]] const SparseFluidVdbRuntime* sparseFluidVdb() const noexcept { return sparseFluidVdb_.get(); }
	[[nodiscard]] engine::physics::fields::CosseratAndElectromagnetismWorld* cosseratRopesAndEm() noexcept {
		return cosseratWorld_.get();
	}
	[[nodiscard]] const engine::physics::fields::CosseratAndElectromagnetismWorld*
	cosseratRopesAndEm() const noexcept {
		return cosseratWorld_.get();
	}
	[[nodiscard]] engine::physics::vehicles::VehicleAndMachineryWorld* vehiclesAndMachinery() noexcept {
		return vehicleWorld_.get();
	}
	[[nodiscard]] const engine::physics::vehicles::VehicleAndMachineryWorld*
	vehiclesAndMachinery() const noexcept {
		return vehicleWorld_.get();
	}
	[[nodiscard]] engine::combat::ballistics::BallisticsEngine* ballistics() noexcept { return ballistics_.get(); }
	[[nodiscard]] const engine::combat::ballistics::BallisticsEngine* ballistics() const noexcept {
		return ballistics_.get();
	}
	[[nodiscard]] engine::combat::ballistics::ExplosionEngine* explosions() noexcept {
		return explosionEngine_.get();
	}
	[[nodiscard]] const engine::combat::ballistics::ExplosionEngine* explosions() const noexcept {
		return explosionEngine_.get();
	}
	[[nodiscard]] engine::physics::ragdoll::frontier::BiomechanicalToneSolver* anatomicalRagdollTone() noexcept {
		return anatomicalRagdollTone_.get();
	}
	[[nodiscard]] const engine::physics::ragdoll::frontier::BiomechanicalToneSolver*
	anatomicalRagdollTone() const noexcept {
		return anatomicalRagdollTone_.get();
	}
	[[nodiscard]] engine::physics::ragdoll::frontier::EuphoriaBalanceController* euphoriaBalance() noexcept {
		return euphoriaBalance_.get();
	}
	[[nodiscard]] const engine::physics::ragdoll::frontier::EuphoriaBalanceController*
	euphoriaBalance() const noexcept {
		return euphoriaBalance_.get();
	}
	[[nodiscard]] engine::physics::ragdoll::frontier::CrowdRagdollPool* crowdRagdollPool() noexcept {
		return crowdRagdollPool_.get();
	}
	[[nodiscard]] const engine::physics::ragdoll::frontier::CrowdRagdollPool* crowdRagdollPool() const noexcept {
		return crowdRagdollPool_.get();
	}
	[[nodiscard]] MeshSdfBuoyancyRuntime* meshSdfBuoyancy() noexcept { return meshSdfBuoyancy_.get(); }
	[[nodiscard]] const MeshSdfBuoyancyRuntime* meshSdfBuoyancy() const noexcept {
		return meshSdfBuoyancy_.get();
	}
	[[nodiscard]] engine::physics::rigid::frontier::ActiveEdgeTriMesh* activeEdgeTriMesh() noexcept {
		return meshSdfBuoyancy_ != nullptr ? &meshSdfBuoyancy_->triMesh : nullptr;
	}
	[[nodiscard]] const engine::physics::rigid::frontier::ActiveEdgeTriMesh* activeEdgeTriMesh() const noexcept {
		return meshSdfBuoyancy_ != nullptr ? &meshSdfBuoyancy_->triMesh : nullptr;
	}
	[[nodiscard]] engine::physics::rigid::frontier::VolumetricSdfField* volumetricSdfField() noexcept {
		return meshSdfBuoyancy_ != nullptr ? &meshSdfBuoyancy_->sdfField : nullptr;
	}
	[[nodiscard]] const engine::physics::rigid::frontier::VolumetricSdfField* volumetricSdfField() const noexcept {
		return meshSdfBuoyancy_ != nullptr ? &meshSdfBuoyancy_->sdfField : nullptr;
	}
	[[nodiscard]] engine::physics::rigid::frontier::DynamicWaveField* buoyancyWaveField() noexcept {
		return meshSdfBuoyancy_ != nullptr ? &meshSdfBuoyancy_->waveField : nullptr;
	}
	[[nodiscard]] const engine::physics::rigid::frontier::DynamicWaveField* buoyancyWaveField() const noexcept {
		return meshSdfBuoyancy_ != nullptr ? &meshSdfBuoyancy_->waveField : nullptr;
	}

	// ---- Physics/FrontierNext Waves A-C Raw Escape Hatches (nullptr when disabled) ----
	[[nodiscard]] engine::physics::frontier::IpcBarrierContactSolver* ipcBarrierContact() noexcept {
		return ipcBarrierSolver_.get();
	}
	[[nodiscard]] const engine::physics::frontier::IpcBarrierContactSolver* ipcBarrierContact() const noexcept {
		return ipcBarrierSolver_.get();
	}
	[[nodiscard]] engine::physics::frontier::UnifiedMultiphysicsCouplerAndTribology*
	unifiedMultiphysicsCoupler() noexcept {
		return unifiedCoupler_.get();
	}
	[[nodiscard]] const engine::physics::frontier::UnifiedMultiphysicsCouplerAndTribology*
	unifiedMultiphysicsCoupler() const noexcept {
		return unifiedCoupler_.get();
	}
	[[nodiscard]] engine::physics::frontier::ExactIslandAndSymplecticSolver* exactIslandSymplectic() noexcept {
		return exactIslandSolver_.get();
	}
	[[nodiscard]] const engine::physics::frontier::ExactIslandAndSymplecticSolver*
	exactIslandSymplectic() const noexcept {
		return exactIslandSolver_.get();
	}
	[[nodiscard]] engine::physics::frontier::LargeWorldIslandController* deterministicLargeWorld() noexcept {
		return largeWorldIsland_.get();
	}
	[[nodiscard]] const engine::physics::frontier::LargeWorldIslandController*
	deterministicLargeWorld() const noexcept {
		return largeWorldIsland_.get();
	}
	[[nodiscard]] HyperelasticFemAndSlicingRuntime* hyperelasticFemSlicing() noexcept {
		return hyperelasticFemSlicing_.get();
	}
	[[nodiscard]] const HyperelasticFemAndSlicingRuntime* hyperelasticFemSlicing() const noexcept {
		return hyperelasticFemSlicing_.get();
	}
	[[nodiscard]] engine::physics::frontier::DifferentiablePhysicsEngine* differentiablePhysics() noexcept {
		return differentiablePhysics_.get();
	}
	[[nodiscard]] const engine::physics::frontier::DifferentiablePhysicsEngine*
	differentiablePhysics() const noexcept {
		return differentiablePhysics_.get();
	}
	[[nodiscard]] engine::physics::frontier::ModalVibroAcousticsEngine* modalVibroAcoustics() noexcept {
		return modalAcoustics_.get();
	}
	[[nodiscard]] const engine::physics::frontier::ModalVibroAcousticsEngine* modalVibroAcoustics() const noexcept {
		return modalAcoustics_.get();
	}
	[[nodiscard]] engine::physics::frontier::GranularAndTerramechanicsEngine* granularTerramechanics() noexcept {
		return granularTerramechanics_.get();
	}
	[[nodiscard]] const engine::physics::frontier::GranularAndTerramechanicsEngine*
	granularTerramechanics() const noexcept {
		return granularTerramechanics_.get();
	}
	[[nodiscard]] FlightAndAeroSurfaceRuntime* flightAeroSurface() noexcept { return flightAeroSurface_.get(); }
	[[nodiscard]] const FlightAndAeroSurfaceRuntime* flightAeroSurface() const noexcept {
		return flightAeroSurface_.get();
	}
	[[nodiscard]] engine::physics::frontier::NavalAndSubmergedHydrodynamicsEngine* navalHydrodynamics() noexcept {
		return navalHydrodynamics_.get();
	}
	[[nodiscard]] const engine::physics::frontier::NavalAndSubmergedHydrodynamicsEngine*
	navalHydrodynamics() const noexcept {
		return navalHydrodynamics_.get();
	}
	[[nodiscard]] engine::physics::frontier::ThermodynamicsFireSolver* thermodynamicsFire() noexcept {
		return thermoFire_.get();
	}
	[[nodiscard]] const engine::physics::frontier::ThermodynamicsFireSolver* thermodynamicsFire() const noexcept {
		return thermoFire_.get();
	}
	[[nodiscard]] engine::physics::frontier::ElectromechanicsCircuitSolver* electromechanicsCircuit() noexcept {
		return electromechanics_.get();
	}
	[[nodiscard]] const engine::physics::frontier::ElectromechanicsCircuitSolver*
	electromechanicsCircuit() const noexcept {
		return electromechanics_.get();
	}
	[[nodiscard]] InteractiveBioAndSlicingRuntime* interactiveBioSlicing() noexcept {
		return interactiveBioSlicing_.get();
	}
	[[nodiscard]] const InteractiveBioAndSlicingRuntime* interactiveBioSlicing() const noexcept {
		return interactiveBioSlicing_.get();
	}
	[[nodiscard]] engine::physics::frontier::NonEuclideanPhysicsWorld* nonEuclideanMultiFrame() noexcept {
		return nonEuclideanWorld_.get();
	}
	[[nodiscard]] const engine::physics::frontier::NonEuclideanPhysicsWorld* nonEuclideanMultiFrame() const noexcept {
		return nonEuclideanWorld_.get();
	}

	[[nodiscard]] bool hasIpcBarrierGpu() const noexcept {
#if defined( __OBJC__ ) && defined( __APPLE__ )
		const auto* g = metalGpuState();
		return g != nullptr && g->ipcBarrierGpu != nullptr;
#else
		return false;
#endif
	}
	[[nodiscard]] bool hasUnifiedTribologyGpu() const noexcept {
#if defined( __OBJC__ ) && defined( __APPLE__ )
		const auto* g = metalGpuState();
		return g != nullptr && g->unifiedTribologyGpu != nullptr;
#else
		return false;
#endif
	}
	[[nodiscard]] bool hasDeterministicLargeWorldGpu() const noexcept {
#if defined( __OBJC__ ) && defined( __APPLE__ )
		const auto* g = metalGpuState();
		return g != nullptr && g->largeWorldGpu != nullptr;
#else
		return false;
#endif
	}
	[[nodiscard]] bool hasHyperelasticFemGpu() const noexcept {
#if defined( __OBJC__ ) && defined( __APPLE__ )
		const auto* g = metalGpuState();
		return g != nullptr && g->hyperelasticFemGpu != nullptr;
#else
		return false;
#endif
	}
	[[nodiscard]] bool hasModalVibroAcousticsGpu() const noexcept {
#if defined( __OBJC__ ) && defined( __APPLE__ )
		const auto* g = metalGpuState();
		return g != nullptr && g->modalAcousticsGpu != nullptr;
#else
		return false;
#endif
	}
	[[nodiscard]] bool hasGranularTerramechanicsGpu() const noexcept {
#if defined( __OBJC__ ) && defined( __APPLE__ )
		const auto* g = metalGpuState();
		return g != nullptr && g->granularGpu != nullptr;
#else
		return false;
#endif
	}
	[[nodiscard]] bool hasNavalHydrodynamicsGpu() const noexcept {
#if defined( __OBJC__ ) && defined( __APPLE__ )
		const auto* g = metalGpuState();
		return g != nullptr && g->navalHydroGpu != nullptr;
#else
		return false;
#endif
	}
	[[nodiscard]] bool hasThermodynamicsFireGpu() const noexcept {
#if defined( __OBJC__ ) && defined( __APPLE__ )
		const auto* g = metalGpuState();
		return g != nullptr && g->thermoFireGpu != nullptr;
#else
		return false;
#endif
	}

#if defined( __OBJC__ ) && defined( __APPLE__ )
	[[nodiscard]] engine::physics::fluids::frontier::ApicLiquidGpuRunner* apicGpuRunner() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->apicGpuRunner.get() : nullptr;
	}
	[[nodiscard]] const engine::physics::fluids::frontier::ApicLiquidGpuRunner* apicGpuRunner() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->apicGpuRunner.get() : nullptr;
	}
	[[nodiscard]] engine::physics::frontier::IpcBarrierGpuDispatcher* ipcBarrierGpu() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->ipcBarrierGpu.get() : nullptr;
	}
	[[nodiscard]] const engine::physics::frontier::IpcBarrierGpuDispatcher* ipcBarrierGpu() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->ipcBarrierGpu.get() : nullptr;
	}
	[[nodiscard]] engine::physics::frontier::UnifiedTribologyGpuDispatcher* unifiedTribologyGpu() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->unifiedTribologyGpu.get() : nullptr;
	}
	[[nodiscard]] const engine::physics::frontier::UnifiedTribologyGpuDispatcher*
	unifiedTribologyGpu() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->unifiedTribologyGpu.get() : nullptr;
	}
	[[nodiscard]] engine::physics::frontier::DeterministicLargeWorldGpuRunner*
	deterministicLargeWorldGpu() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->largeWorldGpu.get() : nullptr;
	}
	[[nodiscard]] const engine::physics::frontier::DeterministicLargeWorldGpuRunner*
	deterministicLargeWorldGpu() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->largeWorldGpu.get() : nullptr;
	}
	[[nodiscard]] engine::physics::frontier::HyperelasticFemGpuRunner* hyperelasticFemGpu() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->hyperelasticFemGpu.get() : nullptr;
	}
	[[nodiscard]] const engine::physics::frontier::HyperelasticFemGpuRunner* hyperelasticFemGpu() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->hyperelasticFemGpu.get() : nullptr;
	}
	[[nodiscard]] engine::physics::frontier::ModalVibroAcousticsGpuRunner* modalVibroAcousticsGpu() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->modalAcousticsGpu.get() : nullptr;
	}
	[[nodiscard]] const engine::physics::frontier::ModalVibroAcousticsGpuRunner*
	modalVibroAcousticsGpu() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->modalAcousticsGpu.get() : nullptr;
	}
	[[nodiscard]] engine::physics::frontier::GranularAndTerramechanicsGpuEngine*
	granularTerramechanicsGpu() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->granularGpu.get() : nullptr;
	}
	[[nodiscard]] const engine::physics::frontier::GranularAndTerramechanicsGpuEngine*
	granularTerramechanicsGpu() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->granularGpu.get() : nullptr;
	}
	[[nodiscard]] engine::physics::frontier::NavalAndSubmergedHydrodynamicsGpuEngine*
	navalHydrodynamicsGpu() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->navalHydroGpu.get() : nullptr;
	}
	[[nodiscard]] const engine::physics::frontier::NavalAndSubmergedHydrodynamicsGpuEngine*
	navalHydrodynamicsGpu() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->navalHydroGpu.get() : nullptr;
	}
	[[nodiscard]] engine::physics::frontier::ThermodynamicsFireGpuRunner* thermodynamicsFireGpu() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->thermoFireGpu.get() : nullptr;
	}
	[[nodiscard]] const engine::physics::frontier::ThermodynamicsFireGpuRunner*
	thermodynamicsFireGpu() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->thermoFireGpu.get() : nullptr;
	}
#endif
};

} // namespace engine::api
