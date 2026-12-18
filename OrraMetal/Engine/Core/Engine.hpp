#pragma once

// ============================================================================
// OrraMetal Decima-Class Modular Engine Composition Facade
//
// Unites the 8 cleanly separated subsystems under strict Decima principles:
//   1. Core/     : Resources vs Instances (OCF1 CoreFile, UUID GlobalUuidTable,
//                  Slab/Arena/RelocatableHeap, StaticTileBlob, EventBus, SystemScheduler)
//   2. AI/       : Stack-only goto-backtracking HTN Planner + Named-Tuple WorldState
//                  + Utility/Hysteresis + Incremental Subtree Repair + ByrdTrace
//   3. Graph/    : AOT-compiled NodeGraph (ASG/SSA IR, ARM64 NEON, Dual-AD,
//                  live state-preserving .dylib hot-reload)
//   4. Material/ : 73 Unified Physical Materials + NEON Thermodynamic Equations +
//                  Washburn Imbibition + Stylization Hooks
//   5. Physics/  : ParallelPhysicsWorld (QBVH4, GJK/EPA+CCD, ArticulatedRagdoll,
//                  Ballet TerrainIK, Fused NEON ManifoldBatch4 + SpinBarrier) &
//                  GPU Fluid-Gas + XPBD Cloth + Material Deformation
//   6. Combat/   : Biomechanical DamageModel (8 impact modalities, CoP parry/wall,
//                  StylizationProfile, Decima Entity::dispatch + pure fx::Effect)
//   7. World/    : DestructionSystem (anisotropic fracture + structural cantilever
//                  collapse), GPU Visibility & Procedural Placement, Nubis^3 Clouds,
//                  Skirtless Terrain Clipmaps, Cascaded Sparse Voxel GI & Hillaire 2020
//   8. Render/   : 45-deg Rotated Checkerboard 2x MSAA + YCoCg Catmull-Rom TAA +
//                  PID DRS + Native-4K UI + TBDR 64B K-Buffer Hair OIT + Half-Res SSR
//
// Every subsystem owns its explicit independent tick cadence (FixedRate,
// EventDriven 0 Hz, or VariableFrame with domain alpha()) interconnected
// strictly via typed algebraic effects (fx::Effect) and Decima Entity routing.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/FlatMap.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Core/Entity.hpp"

#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace engine::core {

// Standard Decima-class multi-rate domain schedule for OrraMetal.
// Conflict-free domains run in parallel DAG waves inside engine::tick::SystemScheduler;
// inter-domain communication flows solely through typed engine::fx::Effect EventBus channels.
struct EngineFramePlan {
	static constexpr engine::tick::TickRate kPhysicsRigidHz = engine::tick::TickRate::hz( 120 );
	static constexpr engine::tick::TickRate kCombatHz = engine::tick::TickRate::hz( 120 );
	static constexpr engine::tick::TickRate kAnimationIkHz = engine::tick::TickRate::hz( 120 );
	static constexpr engine::tick::TickRate kVisibilityPlacementHz = engine::tick::TickRate::hz( 60 );
	static constexpr engine::tick::TickRate kFluidGasHz = engine::tick::TickRate::hz( 30 );
	static constexpr engine::tick::TickRate kHtnAiHz = engine::tick::TickRate::hz( 20 );
	static constexpr engine::tick::TickRate kEnvironmentWeatherHz = engine::tick::TickRate::hz( 10 );
	static constexpr engine::tick::TickRate kStreamingDefragHz = engine::tick::TickRate::hz( 2 );
};

struct EngineConfig {
	size_t streamingHeapBytes = 16u * 1024u * 1024u;
	bool enableParallel = true;
	size_t defragCopyBudgetBytes = 64u * 1024u;
	uint32_t physicsRigidHz = 120u;
	uint32_t combatHz = 120u;
	uint32_t animationIkHz = 120u;
	uint32_t visibilityPlacementHz = 60u;
	uint32_t fluidGasHz = 30u;
	uint32_t htnAiHz = 20u;
	uint32_t environmentWeatherHz = 10u;
	uint32_t streamingDefragHz = 2u;

	[[nodiscard]] static ConfigResult<EngineConfig> fromConfig( const ConfigObject& obj,
																std::string_view filePath ) {
		ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		EngineConfig cfg{};
		constexpr uint32_t kMaxHz = 1'000'000'000u;
		cfg.streamingHeapBytes = r.requireSizeAtLeast( "streaming_heap_bytes", 65536u );
		cfg.enableParallel = r.requireBool( "enable_parallel" );
		cfg.defragCopyBudgetBytes = r.requireSizeAtLeast( "defrag_copy_budget_bytes", 0u );
		cfg.physicsRigidHz = r.requireUintAtLeast( "physics_rigid_hz", 1u, kMaxHz );
		cfg.combatHz = r.requireUintAtLeast( "combat_hz", 1u, kMaxHz );
		cfg.animationIkHz = r.requireUintAtLeast( "animation_ik_hz", 1u, kMaxHz );
		cfg.visibilityPlacementHz = r.requireUintAtLeast( "visibility_placement_hz", 1u, kMaxHz );
		cfg.fluidGasHz = r.requireUintAtLeast( "fluid_gas_hz", 1u, kMaxHz );
		cfg.htnAiHz = r.requireUintAtLeast( "htn_ai_hz", 1u, kMaxHz );
		cfg.environmentWeatherHz = r.requireUintAtLeast( "environment_weather_hz", 1u, kMaxHz );
		cfg.streamingDefragHz = r.requireUintAtLeast( "streaming_defrag_hz", 1u, kMaxHz );
		if ( auto st = r.finishStrict(); !st )
			return configErr<EngineConfig>( std::move( st ).error() );
		return configOk<EngineConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static ConfigResult<const EngineConfig*> loadDefaultConfig( ConfigRegistry& registry ) {
		return registry.loadEngine<EngineConfig>( "Core/Engine" );
	}
};

// Typed cross-subsystem engine messages (zero untyped callbacks).
struct FractureWakeMessage {
	uint64_t structureId = 0;
	float impactEnergyJ = 0.f;
	float impulseNs = 0.f;
};

struct WeatherTransitionMessage {
	uint64_t climateEpoch = 0;
	float precipitationMmH = 0.f;
	float windMps = 0.f;
};

struct AiTacticalPerceptMessage {
	uint32_t actorId = 0;
	uint32_t threatActorId = 0;
	float urgency = 0.f;
};

// Lightweight modular engine host owning immutable Resources (CoreStreamer),
// mutable Entity Registry, typed algebraic-effect EventBus, independent-rate
// SystemScheduler, and incrementally defragmented RelocatableHeap.
class DecimaEngineHost {
	VTableRegistry vtables;
	GlobalUuidTable uuidTable;
	RelocatableHeap streamingHeap;
	CoreStreamer streamer;
	engine::ecs::Registry entityRegistry;
	engine::events::EventBus typedBus;
	engine::tick::SystemScheduler tickScheduler;
	size_t defaultDefragCopyBudgetBytes = 64u * 1024u;
	uint64_t frameIndex = 0;

	static engine::tick::SystemSchedulerConfig makeSchedulerConfig( const EngineConfig& cfg ) noexcept {
		engine::tick::SystemSchedulerConfig scfg{};
		scfg.allowParallel = cfg.enableParallel;
		scfg.rigidPhysicsHz = cfg.physicsRigidHz;
		scfg.inputControlHz = cfg.combatHz;
		scfg.animationIkHz = cfg.animationIkHz;
		scfg.fluidSimulationHz = cfg.visibilityPlacementHz;
		scfg.gasAtmosphereHz = cfg.fluidGasHz;
		scfg.aiHtnPlanningHz = cfg.htnAiHz;
		scfg.weatherCloudsHz = cfg.environmentWeatherHz;
		scfg.thermalTransferHz = cfg.streamingDefragHz;
		scfg.proceduralStreamingHz = cfg.streamingDefragHz;
		return scfg;
	}

public:
	explicit DecimaEngineHost( size_t streamingHeapBytes = 16u * 1024u * 1024u, bool enableParallel = true )
		: streamingHeap( streamingHeapBytes ), streamer( streamingHeap, uuidTable, vtables ),
		  tickScheduler( typedBus, enableParallel ) {}

	explicit DecimaEngineHost( const EngineConfig& cfg )
		: streamingHeap( cfg.streamingHeapBytes ), streamer( streamingHeap, uuidTable, vtables ),
		  tickScheduler( typedBus, makeSchedulerConfig( cfg ) ),
		  defaultDefragCopyBudgetBytes( cfg.defragCopyBudgetBytes ) {}

	VTableRegistry& vtableRegistry() noexcept { return vtables; }
	const VTableRegistry& vtableRegistry() const noexcept { return vtables; }

	GlobalUuidTable& uuids() noexcept { return uuidTable; }
	const GlobalUuidTable& uuids() const noexcept { return uuidTable; }

	CoreStreamer& resources() noexcept { return streamer; }
	const CoreStreamer& resources() const noexcept { return streamer; }

	engine::ecs::Registry& entities() noexcept { return entityRegistry; }
	const engine::ecs::Registry& entities() const noexcept { return entityRegistry; }

	engine::events::EventBus& events() noexcept { return typedBus; }
	const engine::events::EventBus& events() const noexcept { return typedBus; }

	engine::tick::SystemScheduler& scheduler() noexcept { return tickScheduler; }
	const engine::tick::SystemScheduler& scheduler() const noexcept { return tickScheduler; }

	RelocatableHeap& heap() noexcept { return streamingHeap; }
	const RelocatableHeap& heap() const noexcept { return streamingHeap; }

	size_t defragCopyBudgetBytes() const noexcept { return defaultDefragCopyBudgetBytes; }
	uint64_t currentFrame() const noexcept { return frameIndex; }

	// Registers a typed effect-driven system domain with explicit cadence and
	// resource read/write sets for conflict-free parallel DAG wave scheduling.
	template <class EffectOrFn>
	void registerDomain( engine::tick::Domain d, engine::tick::DomainConfig cfg, EffectOrFn&& tickEffect ) {
		tickScheduler.registerEffectDomain( d, std::move( cfg ), std::forward<EffectOrFn>( tickEffect ) );
	}

	// Advances all independent-rate systems by `frameDtSeconds`, drains typed
	// fx::Effect events deterministically between waves, and budgets incremental
	// streaming-heap defragmentation without stalling simulation.
	engine::tick::AdvanceSummary advanceFrame( double frameDtSeconds ) {
		return advanceFrame( frameDtSeconds, defaultDefragCopyBudgetBytes );
	}

	engine::tick::AdvanceSummary advanceFrame( double frameDtSeconds, size_t defragCopyBudgetBytes ) {
		if ( !std::isfinite( frameDtSeconds ) || !( frameDtSeconds >= 0.0 ) )
			throw std::invalid_argument( "DecimaEngineHost::advanceFrame requires non-negative finite dt" );
		const engine::events::SimTimeNs beforeNs = tickScheduler.nowNs();
		const auto summary = tickScheduler.advanceBySeconds( frameDtSeconds );
		const engine::events::SimTimeNs frameDtNs =
			summary.simTimeNs >= beforeNs ? ( summary.simTimeNs - beforeNs ) : 0u;
		tickScheduler.runPresentation( frameDtNs );
		if ( defragCopyBudgetBytes > 0u )
			streamingHeap.defragmentStep( defragCopyBudgetBytes, []( RelocatableHandle, void*, ptrdiff_t ) {} );
		++frameIndex;
		return summary;
	}
};

} // namespace engine::core
