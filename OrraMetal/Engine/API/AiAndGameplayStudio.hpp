#pragma once

#include "Engine/AI/ArchetypeBuilder.hpp"
#include "Engine/AI/Choreography/EncounterChoreographer.hpp"
#include "Engine/AI/Choreography/EncounterTemplatesAndAuditor.hpp"
#include "Engine/AI/Choreography/NpcPathAndBlockingSystem.hpp"
#include "Engine/AI/Choreography/UniversalTriggerSystem.hpp"
#include "Engine/AI/Crowds/CrowdsSwarmsAndMultiModalNav.hpp"
#include "Engine/AI/EnvironmentalAffordances.hpp"
#include "Engine/AI/Frontier/EmergentDialogueAndCampaignAdaptation.hpp"
#include "Engine/AI/Frontier/GpuMassiveCrowdSim.hpp"
#include "Engine/AI/HtnRelationRegistry.hpp"
#include "Engine/AI/InfluenceMap.hpp"
#include "Engine/AI/PacingAndResponse.hpp"
#include "Engine/AI/SmartObjects.hpp"
#include "Engine/AI/SocialMemory.hpp"
#include "Engine/AI/SquadDirector.hpp"
#include "Engine/AI/TacticalLookahead.hpp"
#include "Engine/AI/TacticalQuery.hpp"
#include "Engine/AI/TinyNeuralAI.hpp"
#include "Engine/AI/UtilityAdaptiveAI.hpp"
#include "Engine/API/CharacterMindComposer.hpp"
#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/Combat/ActionTimeline.hpp"
#include "Engine/Combat/CombatInspector.hpp"
#include "Engine/Combat/DamageModel.hpp"
#include "Engine/Combat/PartBreakSystem.hpp"
#include "Engine/Combat/PostureAndClash.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/Gameplay/AbilitySystem.hpp"
#include "Engine/Gameplay/GameplayFramework.hpp"
#include "Engine/Gameplay/Systems/BroadGameplaySystems.hpp"
#include "Engine/Navigation/DynamicNavMesh.hpp"
#include "Engine/Navigation/Frontier/MovingPlatformAndFlowField.hpp"
#include "Engine/Navigation/Frontier/MultiRadiusHpaNav.hpp"
#include "Engine/Navigation/Frontier/VolumetricNavOctree.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace engine::api {

// ============================================================================
// Mirrored Config Schema (`Engine/Config/API/ai_and_gameplay_studio_config.json`)
// ============================================================================
struct AiAndGameplayStudioConfig {
	uint32_t schemaVersion = 1u;
	uint32_t defaultAgentReserve = 64u;
	uint32_t defaultNavTilesX = 4u;
	uint32_t defaultNavTilesY = 4u;
	float defaultNavTileExtentM = 16.0f;

	bool enableSight = true;
	bool enableHearing = true;
	bool enableTouch = false;
	bool enableSmell = false;
	bool enableTaste = false;
	bool enableSensoryCortex = true;

	bool enablePersonality = true;
	bool enableBeliefs = false;
	bool enableDrives = false;
	bool enableRelationships = false;
	bool enableCombatStyle = false;
	bool enableMicroPresence = false;

	bool enableSquadDirector = false;
	bool enableSocialMemory = false;
	bool enableEmergentDialogue = false;
	bool enableCampaignDirector = false;
	bool enableChoreography = false;
	bool enableNavMesh = false;
	bool enableCrowdSteering = false;
	bool enableCombatPosture = true;
	bool enableGameplayFramework = true;
	bool enableAbilitySystem = false;

	// Opt-in Broad Gameplay, Crowds, Choreography, Frontier Navigation, Combat & Tactical AI
	bool enableBroadGameplaySystems = false;
	bool enableCrowdsAndMultiModalNav = false;
	bool enableGpuMassiveCrowd = false;
	bool enableEncounterAuditor = false;
	bool enableNpcPathBlocking = false;
	bool enableUniversalTriggers = false;
	bool enableMultiRadiusHpaNav = false;
	bool enableVolumetricNavOctree = false;
	bool enableMovingPlatformsAndFlowField = false;
	bool enablePartBreakSystem = false;
	bool enableActionTimeline = false;
	bool enableCombatInspector = false;
	bool enableSmartObjects = false;
	bool enableInfluenceMap = false;
	bool enablePacingAndResponse = false;
	bool enableTacticalLookahead = false;
	bool enableTacticalQuery = false;
	bool enableTinyNeuralAi = false;
	bool enableUtilityAdaptiveAi = false;
	bool enableEnvironmentalAffordances = false;
	bool enableArchetypeBuilder = false;

	[[nodiscard]] MindFeatures toMindFeatures() const noexcept {
		MindFeatures f{};
		f.enableSight = enableSight;
		f.enableHearing = enableHearing;
		f.enableTouch = enableTouch;
		f.enableSmell = enableSmell;
		f.enableTaste = enableTaste;
		f.enableSensoryCortex = enableSensoryCortex;
		f.enablePersonality = enablePersonality;
		f.enableBeliefs = enableBeliefs;
		f.enableDrives = enableDrives;
		f.enableRelationships = enableRelationships;
		f.enableCombatStyle = enableCombatStyle;
		f.enableMicroPresence = enableMicroPresence;
		f.agentReserve = defaultAgentReserve;
		return f;
	}

	[[nodiscard]] static engine::core::ConfigResult<AiAndGameplayStudioConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		AiAndGameplayStudioConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.defaultAgentReserve = r.requireUint( "default_agent_reserve", 1u, 1000000u );
		cfg.defaultNavTilesX = r.requireUint( "default_nav_tiles_x", 1u, 1024u );
		cfg.defaultNavTilesY = r.requireUint( "default_nav_tiles_y", 1u, 1024u );
		cfg.defaultNavTileExtentM = r.requireFloat( "default_nav_tile_extent_m", 1.0f, 1024.0f );
		cfg.enableSight = r.requireBool( "enable_sight" );
		cfg.enableHearing = r.requireBool( "enable_hearing" );
		cfg.enableTouch = r.requireBool( "enable_touch" );
		cfg.enableSmell = r.requireBool( "enable_smell" );
		cfg.enableTaste = r.requireBool( "enable_taste" );
		cfg.enableSensoryCortex = r.requireBool( "enable_sensory_cortex" );
		cfg.enablePersonality = r.requireBool( "enable_personality" );
		cfg.enableBeliefs = r.requireBool( "enable_beliefs" );
		cfg.enableDrives = r.requireBool( "enable_drives" );
		cfg.enableRelationships = r.requireBool( "enable_relationships" );
		cfg.enableCombatStyle = r.requireBool( "enable_combat_style" );
		cfg.enableMicroPresence = r.requireBool( "enable_micro_presence" );
		cfg.enableSquadDirector = r.requireBool( "enable_squad_director" );
		cfg.enableSocialMemory = r.requireBool( "enable_social_memory" );
		cfg.enableEmergentDialogue = r.requireBool( "enable_emergent_dialogue" );
		cfg.enableCampaignDirector = r.requireBool( "enable_campaign_director" );
		cfg.enableChoreography = r.requireBool( "enable_choreography" );
		cfg.enableNavMesh = r.requireBool( "enable_nav_mesh" );
		cfg.enableCrowdSteering = r.requireBool( "enable_crowd_steering" );
		cfg.enableCombatPosture = r.requireBool( "enable_combat_posture" );
		cfg.enableGameplayFramework = r.requireBool( "enable_gameplay_framework" );
		cfg.enableAbilitySystem = r.requireBool( "enable_ability_system" );
		if ( obj.contains( "enable_broad_gameplay_systems" ) )
			cfg.enableBroadGameplaySystems = r.requireBool( "enable_broad_gameplay_systems" );
		if ( obj.contains( "enable_crowds_and_multimodal_nav" ) )
			cfg.enableCrowdsAndMultiModalNav = r.requireBool( "enable_crowds_and_multimodal_nav" );
		if ( obj.contains( "enable_gpu_massive_crowd" ) )
			cfg.enableGpuMassiveCrowd = r.requireBool( "enable_gpu_massive_crowd" );
		if ( obj.contains( "enable_encounter_auditor" ) )
			cfg.enableEncounterAuditor = r.requireBool( "enable_encounter_auditor" );
		if ( obj.contains( "enable_npc_path_blocking" ) )
			cfg.enableNpcPathBlocking = r.requireBool( "enable_npc_path_blocking" );
		if ( obj.contains( "enable_universal_triggers" ) )
			cfg.enableUniversalTriggers = r.requireBool( "enable_universal_triggers" );
		if ( obj.contains( "enable_multi_radius_hpa_nav" ) )
			cfg.enableMultiRadiusHpaNav = r.requireBool( "enable_multi_radius_hpa_nav" );
		if ( obj.contains( "enable_volumetric_nav_octree" ) )
			cfg.enableVolumetricNavOctree = r.requireBool( "enable_volumetric_nav_octree" );
		if ( obj.contains( "enable_moving_platforms_and_flow_field" ) )
			cfg.enableMovingPlatformsAndFlowField = r.requireBool( "enable_moving_platforms_and_flow_field" );
		if ( obj.contains( "enable_part_break_system" ) )
			cfg.enablePartBreakSystem = r.requireBool( "enable_part_break_system" );
		if ( obj.contains( "enable_action_timeline" ) )
			cfg.enableActionTimeline = r.requireBool( "enable_action_timeline" );
		if ( obj.contains( "enable_combat_inspector" ) )
			cfg.enableCombatInspector = r.requireBool( "enable_combat_inspector" );
		if ( obj.contains( "enable_smart_objects" ) )
			cfg.enableSmartObjects = r.requireBool( "enable_smart_objects" );
		if ( obj.contains( "enable_influence_map" ) )
			cfg.enableInfluenceMap = r.requireBool( "enable_influence_map" );
		if ( obj.contains( "enable_pacing_and_response" ) )
			cfg.enablePacingAndResponse = r.requireBool( "enable_pacing_and_response" );
		if ( obj.contains( "enable_tactical_lookahead" ) )
			cfg.enableTacticalLookahead = r.requireBool( "enable_tactical_lookahead" );
		if ( obj.contains( "enable_tactical_query" ) )
			cfg.enableTacticalQuery = r.requireBool( "enable_tactical_query" );
		if ( obj.contains( "enable_tiny_neural_ai" ) )
			cfg.enableTinyNeuralAi = r.requireBool( "enable_tiny_neural_ai" );
		if ( obj.contains( "enable_utility_adaptive_ai" ) )
			cfg.enableUtilityAdaptiveAi = r.requireBool( "enable_utility_adaptive_ai" );
		if ( obj.contains( "enable_environmental_affordances" ) )
			cfg.enableEnvironmentalAffordances = r.requireBool( "enable_environmental_affordances" );
		if ( obj.contains( "enable_archetype_builder" ) )
			cfg.enableArchetypeBuilder = r.requireBool( "enable_archetype_builder" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AiAndGameplayStudioConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<AiAndGameplayStudioConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AiAndGameplayStudioConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AiAndGameplayStudioConfig>( "API/AiAndGameplayStudio" );
	}
};

struct AiStudioTickSummary {
	MindTickSummary mind{};
	bool squadStepped = false;
	bool crowdStepped = false;
	bool syncedToHtn = false;
	bool triggersStepped = false;
	bool npcPathingStepped = false;
	bool broadGameplayStepped = false;
	bool crowdsWorldStepped = false;
	uint32_t firedTriggerActions = 0u;
};

// ============================================================================
// Opt-In Runtime Bundles for Multi-Component Subsystems
// ============================================================================
struct GpuMassiveCrowdWakeEvent {
	uint32_t agentCount = 0u;
	uint32_t threatCount = 0u;
	float cameraXCm = 0.0f;
	float cameraZCm = 0.0f;
	uint32_t flags = 0u;
};

struct GpuMassiveCrowdStepCompletedEvent {
	uint64_t stepIndex = 0ull;
	uint32_t activeGpuAgents = 0u;
	uint32_t activeCpuHeroes = 0u;
	uint32_t promotedCount = 0u;
	uint32_t demotedCount = 0u;
	uint32_t dualOwnedCount = 0u;
	float gpuStepMs = 0.0f;
};

struct GpuMassiveCrowdStepReport {
	double gpuStepMs = 0.0;
	uint32_t activeGpuAgents = 0u;
	uint32_t activeCpuHeroes = 0u;
	uint32_t promotedThisStep = 0u;
	uint32_t demotedThisStep = 0u;
	uint32_t gpuPromotedMaskCount = 0u;
	uint32_t dualOwnedCount = 0u;
	bool oneOwnerInvariantVerified = false;
	uint64_t totalGpuDispatches = 0ull;
};

struct GpuMassiveCrowdRuntime {
	engine::ai::frontier::GpuMassiveCrowdSimConfig config{};
	engine::ai::frontier::CrowdHeroBridge heroBridge;
#if defined( __OBJC__ ) && defined( __APPLE__ )
	engine::ai::frontier::GpuMassiveCrowdSimRunner gpuRunner{};
#endif
	bool gpuInitialized = false;
	uint32_t activeGpuAgentCount = 0u;
	uint32_t pendingThreatCount = 0u;
	engine::ai::frontier::CrowdFloat2 cameraPosXZ{ 0.0f, 0.0f };
	float heroMassKg = 75.0f;
	uint64_t gpuDispatchesCompleted = 0ull;
	GpuMassiveCrowdStepReport lastStepReport{};
	engine::ai::CrowdSteeringSystem* boundCpuCrowd = nullptr;
	engine::tick::DomainId workerDomainId = engine::events::kGlobalDomain;
	engine::events::EventCursor<GpuMassiveCrowdWakeEvent> wakeCursor{};
	uint64_t workerTicksExecuted = 0ull;

	explicit GpuMassiveCrowdRuntime( const engine::ai::frontier::GpuMassiveCrowdSimConfig& cfg )
		: config( cfg ), heroBridge( cfg ) {}

	[[nodiscard]] bool isGpuReady() const noexcept {
#if defined( __OBJC__ ) && defined( __APPLE__ )
		return gpuInitialized && gpuRunner.isReady();
#else
		return false;
#endif
	}

	void setCameraAndCrowdTarget( engine::ai::frontier::CrowdFloat2 camXZ,
								  engine::ai::CrowdSteeringSystem* cpuCrowd,
								  float massKg = 75.0f ) noexcept {
		cameraPosXZ = camXZ;
		boundCpuCrowd = cpuCrowd;
		heroMassKg = massKg;
	}

#if defined( __OBJC__ ) && defined( __APPLE__ )
	[[nodiscard]] StudioResult<bool> initializeGpu( id<MTLDevice> device, id<MTLCommandQueue> queue = nil,
													id<MTLLibrary> crowdLibrary = nil,
													uint32_t maxAgentsOverride = 0u,
													std::string_view engineRoot = "OrraMetal" ) {
		if ( device == nil ) {
			return studioErr<bool>( StudioError{ StudioErrorCode::InvalidArgument,
												 "AiAndGameplayStudio.GpuMassiveCrowd",
												 "initializeGpu requires a non-nil MTLDevice" } );
		}
		id<MTLCommandQueue> effQueue = ( queue != nil ) ? queue : [device newCommandQueue];
		if ( effQueue == nil ) {
			return studioErr<bool>( StudioError{ StudioErrorCode::AiFailure,
												 "AiAndGameplayStudio.GpuMassiveCrowd",
												 "Failed to create MTLCommandQueue for GpuMassiveCrowdSimRunner" } );
		}
		id<MTLLibrary> effLib = crowdLibrary;
		if ( effLib == nil ) {
			const std::string hdrPath =
				std::string( engineRoot ) + "/Engine/AI/Frontier/GpuMassiveCrowdSim.h";
			const std::string mtlPath =
				std::string( engineRoot ) + "/Engine/AI/Frontier/GpuMassiveCrowdSim.metal";
			NSError* readErr = nil;
			NSString* hdrSrc = [NSString stringWithContentsOfFile:[NSString stringWithUTF8String:hdrPath.c_str()]
														 encoding:NSUTF8StringEncoding
															error:&readErr];
			NSString* mtlSrc = [NSString stringWithContentsOfFile:[NSString stringWithUTF8String:mtlPath.c_str()]
														 encoding:NSUTF8StringEncoding
															error:&readErr];
			if ( hdrSrc == nil || mtlSrc == nil ) {
				return studioErr<bool>( StudioError{
					StudioErrorCode::AiFailure, "AiAndGameplayStudio.GpuMassiveCrowd",
					"Failed to read GpuMassiveCrowdSim.{h,metal} under " + std::string( engineRoot ) } );
			}
			NSString* combined = [NSString
				stringWithFormat:@"#define ORRA_GPU_MASSIVE_CROWD_SIM_H_INCLUDED 1\n%@\n%@", hdrSrc, mtlSrc];
			MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
			opts.languageVersion = MTLLanguageVersion3_1;
			NSError* compileErr = nil;
			effLib = [device newLibraryWithSource:combined options:opts error:&compileErr];
			if ( effLib == nil ) {
				const char* msg = ( compileErr != nil && compileErr.localizedDescription != nil )
									  ? compileErr.localizedDescription.UTF8String
									  : "Metal compilation error";
				return studioErr<bool>( StudioError{ StudioErrorCode::AiFailure,
													 "AiAndGameplayStudio.GpuMassiveCrowd",
													 std::string( "Failed to compile GpuMassiveCrowdSim.metal: " ) +
														 msg } );
			}
		}
		if ( !gpuRunner.init( device, effQueue, effLib, config, maxAgentsOverride ) ) {
			gpuInitialized = false;
			return studioErr<bool>( StudioError{ StudioErrorCode::AiFailure,
												 "AiAndGameplayStudio.GpuMassiveCrowd",
												 "GpuMassiveCrowdSimRunner::init failed" } );
		}
		gpuInitialized = true;
		return studioOk<bool>( true );
	}

	[[nodiscard]] StudioResult<uint32_t>
	uploadAgents( std::span<const engine::ai::frontier::FrontierCrowdAgent> agents ) {
		if ( !isGpuReady() ) {
			return studioErr<uint32_t>( StudioError{ StudioErrorCode::NotInitialized,
													 "AiAndGameplayStudio.GpuMassiveCrowd",
													 "Call initializeGpu() before uploadAgents()" } );
		}
		if ( !gpuRunner.uploadAgents( agents ) ) {
			return studioErr<uint32_t>( StudioError{ StudioErrorCode::InvalidArgument,
													 "AiAndGameplayStudio.GpuMassiveCrowd",
													 "Agent count exceeds GpuMassiveCrowdSimRunner capacity" } );
		}
		activeGpuAgentCount = static_cast<uint32_t>( agents.size() );
		return studioOk<uint32_t>( activeGpuAgentCount );
	}

	[[nodiscard]] StudioResult<bool> uploadFlowField( std::span<const uint32_t> packedHalf2 ) {
		if ( !isGpuReady() ) {
			return studioErr<bool>( StudioError{ StudioErrorCode::NotInitialized,
												 "AiAndGameplayStudio.GpuMassiveCrowd",
												 "Call initializeGpu() before uploadFlowField()" } );
		}
		if ( !gpuRunner.uploadFlowField( packedHalf2 ) ) {
			return studioErr<bool>( StudioError{ StudioErrorCode::InvalidArgument,
												 "AiAndGameplayStudio.GpuMassiveCrowd",
												 "Flow field span size does not match flowGridWidth * flowGridHeight" } );
		}
		return studioOk<bool>( true );
	}

	[[nodiscard]] StudioResult<uint32_t>
	uploadThreats( std::span<const engine::ai::frontier::CrowdThreatImpulse> threats ) {
		if ( !isGpuReady() ) {
			return studioErr<uint32_t>( StudioError{ StudioErrorCode::NotInitialized,
													 "AiAndGameplayStudio.GpuMassiveCrowd",
													 "Call initializeGpu() before uploadThreats()" } );
		}
		if ( !gpuRunner.uploadThreats( threats ) ) {
			return studioErr<uint32_t>( StudioError{ StudioErrorCode::InvalidArgument,
													 "AiAndGameplayStudio.GpuMassiveCrowd",
													 "Threat count exceeds configured max_threat_impulses" } );
		}
		pendingThreatCount = static_cast<uint32_t>( threats.size() );
		return studioOk<uint32_t>( pendingThreatCount );
	}

	// Executes live Metal 3.1 GPU massive crowd simulation, applies CPU->GPU demotions,
	// synchronizes GPU->CPU promotions into `cpuCrowd` via `CrowdHeroBridge`, and verifies
	// the strict one-owner-per-agent invariant (zero agents simulated by both GPU and CPU!).
	[[nodiscard]] StudioResult<GpuMassiveCrowdStepReport>
	stepGpuAndSyncHeroes( float dtSec, engine::ai::frontier::CrowdFloat2 camXZ,
						  engine::ai::CrowdSteeringSystem& cpuCrowd, float massKg = 75.0f,
						  uint32_t threatCountOverride = 0xFFFFFFFFu ) {
		if ( !isGpuReady() ) {
			return studioErr<GpuMassiveCrowdStepReport>( StudioError{
				StudioErrorCode::NotInitialized, "AiAndGameplayStudio.GpuMassiveCrowd",
				"GpuMassiveCrowdSimRunner is not initialized; call enableGpuMassiveCrowdGpu() or initializeGpu()" } );
		}
		cameraPosXZ = camXZ;
		boundCpuCrowd = &cpuCrowd;
		heroMassKg = massKg;

		// 1. Hand demoted CPU heroes cleanly back to GPU ownership before this step runs.
		const auto pendingDemotes = heroBridge.pendingDemotions();
		const uint32_t demoteCount = static_cast<uint32_t>( pendingDemotes.size() );
		if ( demoteCount > 0u ) {
			if ( !gpuRunner.uploadDemotions( pendingDemotes, true ) ) {
				return studioErr<GpuMassiveCrowdStepReport>( StudioError{
					StudioErrorCode::AiFailure, "AiAndGameplayStudio.GpuMassiveCrowd",
					"Failed to upload pending hero demotions to GPU crowd runner" } );
			}
			heroBridge.clearPendingDemotions();
		}

		const uint32_t effThreats =
			( threatCountOverride == 0xFFFFFFFFu ) ? pendingThreatCount : threatCountOverride;
		const auto params = engine::ai::frontier::makeGpuCrowdSimParams(
			config, activeGpuAgentCount, dtSec, camXZ, effThreats, demoteCount,
			engine::ai::frontier::CrowdCorridorBounds{}, engine::ai::frontier::CrowdFloat2{ 0.0f, 0.0f },
			gpuRunner.maxAgents() );

		// 2. Live Metal 3.1 GPU dispatch (all 8 deterministic crowd passes).
		const double gpuMs = gpuRunner.stepGpu( params );
		if ( gpuMs < 0.0 ) {
			return studioErr<GpuMassiveCrowdStepReport>( StudioError{
				StudioErrorCode::AiFailure, "AiAndGameplayStudio.GpuMassiveCrowd",
				"GpuMassiveCrowdSimRunner::stepGpu failed to execute Metal command buffer" } );
		}
		++gpuDispatchesCompleted;
		if ( effThreats > 0u && gpuRunner.submissionStats().lastThreatConsumedCount >= effThreats ) {
			pendingThreatCount = 0u;
		}

		// 3. Observable GPU -> CPU promotion handoff and CPU -> GPU demotion staging.
		const uint32_t promotedBefore = static_cast<uint32_t>( heroBridge.activeHeroes().size() );
		gpuRunner.syncHeroBridge( heroBridge, cpuCrowd, camXZ, massKg );
		const uint32_t activeCpuHeroes = static_cast<uint32_t>( heroBridge.activeHeroes().size() );
		const uint32_t newlyPromoted =
			( activeCpuHeroes > promotedBefore ) ? ( activeCpuHeroes - promotedBefore ) : 0u;

		// 4. Verify strict one-owner-per-agent invariant in O(activeCpuHeroes) on normal play:
		//    every CPU-owned hero MUST have kCrowdFlagPromotedHero set in GPU state so GPU skips simulating it!
		uint32_t dualOwned = 0u;
		uint32_t gpuMasked = 0u;
		const auto* gpuAgents = gpuRunner.agentsPtr();
		const auto* idToSlot = gpuRunner.agentIdToSlotPtr();
		if ( gpuAgents != nullptr && idToSlot != nullptr ) {
			for ( const auto& h : heroBridge.activeHeroes() ) {
				if ( h.agentId < gpuRunner.maxAgents() ) {
					const uint32_t slot = idToSlot[h.agentId];
					if ( slot < activeGpuAgentCount &&
						 ( gpuAgents[slot].flags & engine::ai::frontier::kCrowdFlagPromotedHero ) != 0u ) {
						++gpuMasked;
					} else {
						++dualOwned;
					}
				} else {
					++dualOwned;
				}
			}
		}

		GpuMassiveCrowdStepReport rep{};
		rep.gpuStepMs = gpuMs;
		rep.activeGpuAgents = activeGpuAgentCount;
		rep.activeCpuHeroes = activeCpuHeroes;
		rep.promotedThisStep = newlyPromoted;
		rep.demotedThisStep = demoteCount;
		rep.gpuPromotedMaskCount = gpuMasked;
		rep.dualOwnedCount = dualOwned;
		rep.oneOwnerInvariantVerified = ( dualOwned == 0u );
		rep.totalGpuDispatches = gpuDispatchesCompleted;
		lastStepReport = rep;
		return studioOk<GpuMassiveCrowdStepReport>( rep );
	}

	// Explicit O(N) diagnostic audit scanning every GPU agent slot (kept off normal play hot path!).
	[[nodiscard]] bool auditAllGpuAgentsOneOwner( uint32_t* outTotalGpuMasked = nullptr,
												  uint32_t* outDualOwned = nullptr ) const noexcept {
		uint32_t totalMasked = 0u;
		uint32_t dualOwned = 0u;
		const auto* gpuAgents = gpuRunner.agentsPtr();
		const auto* idToSlot = gpuRunner.agentIdToSlotPtr();
		if ( gpuAgents != nullptr && idToSlot != nullptr ) {
			for ( uint32_t i = 0u; i < activeGpuAgentCount; ++i ) {
				if ( ( gpuAgents[i].flags & engine::ai::frontier::kCrowdFlagPromotedHero ) != 0u ) {
					++totalMasked;
				}
			}
			for ( const auto& h : heroBridge.activeHeroes() ) {
				if ( h.agentId < gpuRunner.maxAgents() ) {
					const uint32_t slot = idToSlot[h.agentId];
					if ( slot >= activeGpuAgentCount ||
						 ( gpuAgents[slot].flags & engine::ai::frontier::kCrowdFlagPromotedHero ) == 0u ) {
						++dualOwned;
					}
				} else {
					++dualOwned;
				}
			}
		}
		if ( outTotalGpuMasked != nullptr ) {
			*outTotalGpuMasked = totalMasked;
		}
		if ( outDualOwned != nullptr ) {
			*outDualOwned = dualOwned;
		}
		return dualOwned == 0u && totalMasked == static_cast<uint32_t>( heroBridge.activeHeroes().size() );
	}
#endif

	// Registers a paced, wake-on-work SystemScheduler worker using the shared application domain allocator.
	// Sleeps with 0 idle ticks when no GPU agents are active or GPU runner is uninitialized.
	engine::tick::DomainId registerWorkerWithScheduler(
		engine::tick::SystemScheduler& scheduler, engine::events::EventBus& bus,
		engine::ai::CrowdSteeringSystem* cpuCrowd,
		engine::tick::DomainId domainId = engine::events::kGlobalDomain, uint32_t pumpHz = 60u ) {
		domainId = scheduler.resolveApplicationDomain( "GpuMassiveCrowdWorker", domainId );
		workerDomainId = domainId;
		boundCpuCrowd = cpuCrowd;
		bus.registerEvent<GpuMassiveCrowdWakeEvent>();
		bus.registerEvent<GpuMassiveCrowdStepCompletedEvent>();
		wakeCursor = bus.subscribe<GpuMassiveCrowdWakeEvent>();
		bus.wakeDomainOn<GpuMassiveCrowdWakeEvent>( domainId );

		engine::tick::DomainConfig dc{};
		dc.id = domainId;
		dc.name = "GpuMassiveCrowdWorker";
		dc.mode = engine::tick::TickMode::FixedRate;
		dc.rate = engine::tick::TickRate::hz( std::max<uint32_t>( 1u, pumpHz ) );
		dc.substeps = 1u;
		dc.maxCatchUpSteps = 2u;
		dc.priority = 42u;
		dc.reads = engine::tick::mask( engine::tick::Resource::EntityStructure );
		dc.writes = engine::tick::mask( engine::tick::Resource::AiWorldState );
		dc.startAsleep = true;
		dc.parallelSafe = false;

		GpuMassiveCrowdRuntime* self = this;
		scheduler.registerEffectDomain(
			dc, engine::fx::defer<engine::tick::TickOutcome, engine::tick::TickError, engine::tick::TickEnv>(
					[self]( const engine::tick::TickEnv& env )
						-> engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError> {
						const auto& clk = env.template get<engine::tick::TickClockView>();
						const auto& evRt = env.template get<engine::events::EventRuntime>();
						(void)clk;
						if ( evRt.bus != nullptr ) {
							(void)evRt.bus->drainEach(
								self->wakeCursor,
								[self]( const engine::events::EventEnvelope<GpuMassiveCrowdWakeEvent>& w ) noexcept {
									self->cameraPosXZ = engine::ai::frontier::CrowdFloat2{ w.payload.cameraXCm,
																						   w.payload.cameraZCm };
									if ( w.payload.threatCount > 0u ) {
										self->pendingThreatCount = w.payload.threatCount;
									}
								} );
						}
						++self->workerTicksExecuted;
#if defined( __OBJC__ ) && defined( __APPLE__ )
						if ( !self->isGpuReady() || self->activeGpuAgentCount == 0u ||
							 self->boundCpuCrowd == nullptr ) {
							return engine::fx::Result<engine::tick::TickOutcome,
													  engine::tick::TickError>::success(
								engine::tick::TickOutcome::sleepUntilEvent() );
						}
						const float dtSec = static_cast<float>( clk.dtNs ) * 1e-9f;
						auto stepRes = self->stepGpuAndSyncHeroes( dtSec, self->cameraPosXZ, *self->boundCpuCrowd,
																   self->heroMassKg );
						if ( !stepRes ) {
							return engine::fx::Result<engine::tick::TickOutcome,
													  engine::tick::TickError>::failure(
								engine::tick::TickError::domainFault( self->workerDomainId, 1u ) );
						}
						const auto& rep = stepRes.value();
						if ( evRt.bus != nullptr ) {
							(void)engine::events::emit<GpuMassiveCrowdStepCompletedEvent>(
								GpuMassiveCrowdStepCompletedEvent{
									rep.totalGpuDispatches, rep.activeGpuAgents, rep.activeCpuHeroes,
									rep.promotedThisStep, rep.demotedThisStep, rep.dualOwnedCount,
									static_cast<float>( rep.gpuStepMs ) } )
								.run( evRt );
						}
						return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::success(
							engine::tick::TickOutcome::keepRunning() );
#else
						return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::success(
							engine::tick::TickOutcome::sleepUntilEvent() );
#endif
					} ) );
		return domainId;
	}
};

struct EncounterAuditorRuntime {
	engine::ai::choreography::EncounterTemplatesAndAuditorConfig config{};

	explicit EncounterAuditorRuntime(
		const engine::ai::choreography::EncounterTemplatesAndAuditorConfig& cfg ) noexcept
		: config( cfg ) {}

	[[nodiscard]] engine::ai::choreography::EncounterAuditReport
	audit( const engine::ai::choreography::EncounterChoreographer& choreo ) const {
		return engine::ai::choreography::auditEncounterChoreography( choreo, config );
	}
};

struct MovingPlatformAndFlowFieldBundle {
	engine::navigation::frontier::MovingPlatformAndFlowFieldConfig config{};
	engine::navigation::frontier::MovingPlatformManager platforms;
	engine::navigation::frontier::SwarmFlowField flowField;

	explicit MovingPlatformAndFlowFieldBundle(
		const engine::navigation::frontier::MovingPlatformAndFlowFieldConfig& cfg )
		: config( cfg ), platforms( cfg ), flowField( cfg ) {}
};

struct ActionTimelineBundle {
	engine::combat::ActionTimelineConfig config{};
	engine::combat::ActionMoveSet moveSet;
	engine::combat::ActionTimelineInstance timeline{};

	explicit ActionTimelineBundle( const engine::combat::ActionTimelineConfig& cfg )
		: config( cfg ), moveSet( cfg ) {
		timeline.configure( cfg );
	}
};

struct PacingAndResponseBundle {
	engine::ai::PacingAndResponseConfig config{};
	engine::ai::PacingDirector director;
	engine::ai::ContextualResponseDatabase responses;

	explicit PacingAndResponseBundle( const engine::ai::PacingAndResponseConfig& cfg )
		: config( cfg ), director( cfg ), responses( cfg ) {}
};

// ============================================================================
// AiAndGameplayStudio: Unified Facade Over CharacterMindComposer, Collision-Free
// HTN Relation Registry, Tactical/Social/Dialogue/Choreography, NavMesh/Crowd,
// Gameplay Tags/Abilities & Combat Posture/Clash (Strictly Zero-Cost Opt-In!)
// ============================================================================
class AiAndGameplayStudio {
	engine::core::ConfigRegistry* configRegistry_ = nullptr;
	AiAndGameplayStudioConfig studioCfg_{};
	bool initialized_ = false;

	// Core Mind + Guaranteed Collision-Free HTN WorldState & Relation Registry
	CharacterMindComposer mind_{};
	engine::ai::UnifiedHtnWorldState htnWorld_{};
	engine::ai::UnifiedHtnRelationSet htnRelations_ = engine::ai::makeUnifiedHtnRelationSet();
	engine::ai::HtnCustomRelationAllocator customHtnAlloc_{};

	// Opt-in subsystem configs
	engine::ai::SquadDirectorConfig squadCfg_{};
	engine::ai::SocialMemoryConfig socialCfg_{};
	engine::ai::frontier::EmergentDialogueAndCampaignAdaptationConfig dialogueCampaignCfg_{};
	engine::ai::choreography::ChoreographyBundleConfig choreographyCfg_{};
	engine::navigation::DynamicNavMeshConfig navCfg_{};
	engine::combat::PostureAndClashConfig postureCfg_{};
	engine::combat::DamageModelConfig damageCfg_{};
	engine::gameplay::GameplayFrameworkConfig gameplayCfg_{};
	engine::gameplay::AbilitySystemConfig abilityCfg_{};

	// Opt-in runtime systems (nullptr when disabled -> 0 B allocated, 0 tick cycles!)
	std::unique_ptr<engine::ai::SquadDirector> squadDirector_{};
	std::unique_ptr<engine::ai::SocialMemoryWorld> socialMemory_{};
	std::unique_ptr<engine::ai::frontier::EmergentDialogueSystem> dialogue_{};
	std::unique_ptr<engine::ai::frontier::CampaignAdaptationDirector> campaignDirector_{};
	std::unique_ptr<engine::ai::choreography::EncounterChoreographer> choreographer_{};
	std::unique_ptr<engine::navigation::NavMeshWorld> navMesh_{};
	std::unique_ptr<engine::navigation::NavQueryContext> navQueryCtx_{};
	std::unique_ptr<engine::navigation::CrowdManager> crowd_{};
	std::unique_ptr<engine::combat::PostureAndClashSolver> combatSolver_{};
	std::unique_ptr<engine::gameplay::GameplayTagRegistry> tagRegistry_{};
	std::unique_ptr<engine::gameplay::AbilityCatalog> abilityCatalog_{};

	// Opt-in Broad Gameplay, Crowds, Choreography, Frontier Navigation, Combat & Tactical AI slots
	std::unique_ptr<engine::gameplay::systems::BroadGameplaySystemsWorld> broadGameplay_{};
	std::unique_ptr<engine::ai::crowds::CrowdsSwarmsAndMultiModalNavWorld> crowdsWorld_{};
	std::unique_ptr<GpuMassiveCrowdRuntime> gpuMassiveCrowd_{};
	std::unique_ptr<EncounterAuditorRuntime> encounterAuditor_{};
	std::unique_ptr<engine::ai::choreography::NpcPathAndBlockingSystem> npcPathBlocking_{};
	std::unique_ptr<engine::ai::choreography::TriggerWorld> triggerWorld_{};
	std::unique_ptr<engine::ai::choreography::FiredActionBuffer> triggerFiredScratch_{};
	std::unique_ptr<engine::navigation::frontier::MultiRadiusHpaNav> multiRadiusHpaNav_{};
	std::unique_ptr<engine::navigation::frontier::VolumetricNavOctree> volumetricNavOctree_{};
	std::unique_ptr<MovingPlatformAndFlowFieldBundle> movingPlatformsAndFlow_{};
	std::unique_ptr<engine::combat::PartBreakWorld> partBreakWorld_{};
	std::unique_ptr<ActionTimelineBundle> actionTimeline_{};
	std::unique_ptr<engine::combat::CombatTimelineRecorder> combatInspector_{};
	std::unique_ptr<engine::ai::SmartObjectRegistry> smartObjects_{};
	std::unique_ptr<engine::ai::InfluenceMapDistrict> influenceMap_{};
	std::unique_ptr<PacingAndResponseBundle> pacingAndResponse_{};
	std::unique_ptr<engine::ai::TacticalLookaheadPlanner> tacticalLookahead_{};
	std::unique_ptr<engine::ai::TacticalQuerySystem> tacticalQuery_{};
	std::unique_ptr<engine::ai::TinyNeuralEngine> tinyNeuralAi_{};
	std::unique_ptr<engine::ai::UtilityScorer> utilityScorer_{};
	std::unique_ptr<engine::ai::EnvironmentalAffordanceRegistry> environmentalAffordances_{};
	std::unique_ptr<engine::ai::ArchetypeRegistry> archetypeRegistry_{};

	[[nodiscard]] static float tensionFromEncounterPhase( engine::ai::choreography::EncounterPhaseId p ) noexcept {
		using engine::ai::choreography::EncounterPhaseId;
		switch ( p ) {
			case EncounterPhaseId::Suspicious:
				return 0.25f;
			case EncounterPhaseId::Escalation:
				return 0.50f;
			case EncounterPhaseId::Ambush:
				return 0.80f;
			case EncounterPhaseId::Combat:
			case EncounterPhaseId::CombatPhase1:
				return 0.70f;
			case EncounterPhaseId::CombatPhase2:
				return 0.85f;
			case EncounterPhaseId::CombatPhase3:
				return 1.00f;
			case EncounterPhaseId::Rout:
				return 0.45f;
			case EncounterPhaseId::Aftermath:
				return 0.15f;
			case EncounterPhaseId::Any:
			case EncounterPhaseId::Ambient:
			case EncounterPhaseId::CustomBase:
				return 0.0f;
		}
		return 0.0f;
	}

	void resetAllSlots() noexcept {
		squadDirector_.reset();
		socialMemory_.reset();
		dialogue_.reset();
		campaignDirector_.reset();
		choreographer_.reset();
		navMesh_.reset();
		navQueryCtx_.reset();
		crowd_.reset();
		combatSolver_.reset();
		tagRegistry_.reset();
		abilityCatalog_.reset();
		broadGameplay_.reset();
		crowdsWorld_.reset();
		gpuMassiveCrowd_.reset();
		encounterAuditor_.reset();
		npcPathBlocking_.reset();
		triggerWorld_.reset();
		triggerFiredScratch_.reset();
		multiRadiusHpaNav_.reset();
		volumetricNavOctree_.reset();
		movingPlatformsAndFlow_.reset();
		partBreakWorld_.reset();
		actionTimeline_.reset();
		combatInspector_.reset();
		smartObjects_.reset();
		influenceMap_.reset();
		pacingAndResponse_.reset();
		tacticalLookahead_.reset();
		tacticalQuery_.reset();
		tinyNeuralAi_.reset();
		utilityScorer_.reset();
		environmentalAffordances_.reset();
		archetypeRegistry_.reset();
	}

public:
	AiAndGameplayStudio() = default;

	[[nodiscard]] StudioResult<engine::fx::Unit>
	initialize( engine::core::ConfigRegistry& registry,
				std::optional<MindFeatures> mindOverride = std::nullopt ) {
		initialized_ = false;
		configRegistry_ = &registry;
		resetAllSlots();
		htnWorld_.clear();
		customHtnAlloc_.reset();

		auto studioRes = engine::core::loadConfig<AiAndGameplayStudioConfig>( registry );
		if ( !studioRes ) {
			return studioConfigErr<engine::fx::Unit>( "AiAndGameplayStudio", std::move( studioRes ).error() );
		}
		studioCfg_ = studioRes.value();

		const MindFeatures mindFeatures =
			mindOverride.has_value() ? *mindOverride : studioCfg_.toMindFeatures();
		if ( auto mindRes = mind_.initialize( registry, mindFeatures ); !mindRes ) {
			return mindRes;
		}

		if ( studioCfg_.enableSquadDirector ) {
			auto cfg = engine::core::loadConfig<engine::ai::SquadDirectorConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "AiAndGameplayStudio.SquadDirector",
														  std::move( cfg ).error() );
			}
			squadCfg_ = cfg.value();
			squadDirector_ = std::make_unique<engine::ai::SquadDirector>( squadCfg_ );
		}

		if ( studioCfg_.enableSocialMemory ) {
			auto cfg = engine::core::loadConfig<engine::ai::SocialMemoryConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "AiAndGameplayStudio.SocialMemory",
														  std::move( cfg ).error() );
			}
			socialCfg_ = cfg.value();
			socialMemory_ = std::make_unique<engine::ai::SocialMemoryWorld>( socialCfg_ );
		}

		if ( studioCfg_.enableEmergentDialogue || studioCfg_.enableCampaignDirector ) {
			auto cfg =
				engine::core::loadConfig<engine::ai::frontier::EmergentDialogueAndCampaignAdaptationConfig>(
					registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "AiAndGameplayStudio.DialogueAndCampaign",
														  std::move( cfg ).error() );
			}
			dialogueCampaignCfg_ = cfg.value();
			if ( studioCfg_.enableEmergentDialogue ) {
				dialogue_ = std::make_unique<engine::ai::frontier::EmergentDialogueSystem>(
					dialogueCampaignCfg_.dialogue );
			}
			if ( studioCfg_.enableCampaignDirector ) {
				campaignDirector_ = std::make_unique<engine::ai::frontier::CampaignAdaptationDirector>(
					dialogueCampaignCfg_.campaignDirector );
			}
		}

		if ( studioCfg_.enableChoreography ) {
			auto bundle = engine::ai::choreography::ChoreographyBundleConfig::loadAllFromRegistry( registry );
			if ( !bundle ) {
				return studioConfigErr<engine::fx::Unit>( "AiAndGameplayStudio.Choreography",
														  std::move( bundle ).error() );
			}
			choreographyCfg_ = bundle.value();
			choreographer_ =
				std::make_unique<engine::ai::choreography::EncounterChoreographer>( choreographyCfg_ );
		}

		if ( studioCfg_.enableNavMesh || studioCfg_.enableCrowdSteering ) {
			auto cfg = engine::core::loadConfig<engine::navigation::DynamicNavMeshConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "AiAndGameplayStudio.Navigation",
														  std::move( cfg ).error() );
			}
			navCfg_ = cfg.value();
			navCfg_.tilesX = studioCfg_.defaultNavTilesX;
			navCfg_.tilesY = studioCfg_.defaultNavTilesY;
			navCfg_.tileExtentM = studioCfg_.defaultNavTileExtentM;
			if ( studioCfg_.enableNavMesh ) {
				navMesh_ = std::make_unique<engine::navigation::NavMeshWorld>( navCfg_ );
				auto initRes = navMesh_->initialize( navCfg_ );
				if ( !initRes ) {
					return studioErr<engine::fx::Unit>( StudioError{ StudioErrorCode::AiFailure,
																	 "AiAndGameplayStudio.NavMesh",
																	 "NavMeshWorld::initialize failed" } );
				}
				navQueryCtx_ = std::make_unique<engine::navigation::NavQueryContext>();
				navQueryCtx_->prepare( navMesh_->maxPolySlots() );
			}
			if ( studioCfg_.enableCrowdSteering ) {
				crowd_ = std::make_unique<engine::navigation::CrowdManager>( navCfg_ );
				crowd_->reserve( studioCfg_.defaultAgentReserve );
			}
		}

		if ( studioCfg_.enableCombatPosture ) {
			auto bundle = engine::core::loadConfigBundle<engine::combat::PostureAndClashConfig,
														 engine::combat::DamageModelConfig>( registry );
			if ( !bundle ) {
				return studioConfigErr<engine::fx::Unit>( "AiAndGameplayStudio.Combat",
														  std::move( bundle ).error() );
			}
			postureCfg_ = std::get<engine::combat::PostureAndClashConfig>( bundle.value() );
			damageCfg_ = std::get<engine::combat::DamageModelConfig>( bundle.value() );
			combatSolver_ = std::make_unique<engine::combat::PostureAndClashSolver>();
		}

		if ( studioCfg_.enableGameplayFramework ) {
			auto cfg = engine::core::loadConfig<engine::gameplay::GameplayFrameworkConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "AiAndGameplayStudio.GameplayFramework",
														  std::move( cfg ).error() );
			}
			gameplayCfg_ = cfg.value();
			tagRegistry_ = std::make_unique<engine::gameplay::GameplayTagRegistry>( gameplayCfg_ );
		}

		if ( studioCfg_.enableAbilitySystem ) {
			auto cfg = engine::core::loadConfig<engine::gameplay::AbilitySystemConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "AiAndGameplayStudio.AbilitySystem",
														  std::move( cfg ).error() );
			}
			abilityCfg_ = cfg.value();
			abilityCatalog_ = std::make_unique<engine::gameplay::AbilityCatalog>();
		}

		// Mark initialized before running opt-in enable*() hooks so config-driven opt-ins share one path.
		initialized_ = true;
		auto tryOptIn = [this]( bool enabled, auto&& fn ) -> StudioResult<engine::fx::Unit> {
			if ( !enabled ) {
				return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
			}
			auto r = fn();
			if ( !r ) {
				initialized_ = false;
				resetAllSlots();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
			return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
		};

		if ( auto st = tryOptIn( studioCfg_.enableBroadGameplaySystems,
								 [this]() { return enableBroadGameplaySystems(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableCrowdsAndMultiModalNav,
								 [this]() { return enableCrowdsAndMultiModalNav(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableGpuMassiveCrowd,
								 [this]() { return enableGpuMassiveCrowd(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableEncounterAuditor,
								 [this]() { return enableEncounterAuditor(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableNpcPathBlocking,
								 [this]() { return enableNpcPathAndBlocking(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableUniversalTriggers,
								 [this]() { return enableUniversalTriggers(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableMultiRadiusHpaNav,
								 [this]() { return enableMultiRadiusHpaNav(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableVolumetricNavOctree,
								 [this]() { return enableVolumetricNavOctree(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableMovingPlatformsAndFlowField,
								 [this]() { return enableMovingPlatformsAndFlowField(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enablePartBreakSystem,
								 [this]() { return enablePartBreakSystem(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableActionTimeline,
								 [this]() { return enableActionTimeline(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableCombatInspector,
								 [this]() { return enableCombatInspector(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableSmartObjects, [this]() { return enableSmartObjects(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableInfluenceMap, [this]() { return enableInfluenceMap(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enablePacingAndResponse,
								 [this]() { return enablePacingAndResponse(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableTacticalLookahead,
								 [this]() { return enableTacticalLookahead(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableTacticalQuery, [this]() { return enableTacticalQuery(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableTinyNeuralAi, [this]() { return enableTinyNeuralAi(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableUtilityAdaptiveAi,
								 [this]() { return enableUtilityAdaptiveAi(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableEnvironmentalAffordances,
								 [this]() { return enableEnvironmentalAffordances(); } );
			 !st )
			return st;
		if ( auto st = tryOptIn( studioCfg_.enableArchetypeBuilder,
								 [this]() { return enableArchetypeBuilder(); } );
			 !st )
			return st;

		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] StudioResult<engine::fx::Unit>
	initialize( CoreStudio& core, std::optional<MindFeatures> mindOverride = std::nullopt ) {
		return initialize( core.configs(), std::move( mindOverride ) );
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

	// ---- Fluent Mind Composition & HTN Bridge ----
	[[nodiscard]] CharacterMindComposer::AgentBuilder composeMind( engine::ecs::Registry& registry,
																   engine::ecs::Entity entity ) noexcept {
		return mind_.composeAgent( registry, entity );
	}

	[[nodiscard]] std::optional<uint16_t> allocateCustomHtnRelation() noexcept {
		return customHtnAlloc_.allocate();
	}

	void syncMindToHtn( const engine::ecs::Registry& registry ) noexcept {
		mind_.syncCortexToHtn( registry, htnWorld_, htnRelations_.cortex );
	}

	// Zero-allocation steady-state studio tick stepping ONLY enabled modules!
	[[nodiscard]] AiStudioTickSummary tick( engine::ecs::Registry& registry, engine::units::Seconds dt,
											const MindTickContext& ctx = {}, bool syncToHtn = true ) noexcept {
		AiStudioTickSummary out{};
		const float dtSec = dt.raw();
		if ( !initialized_ || dtSec <= 0.0f ) {
			return out;
		}

		out.mind = mind_.tick( registry, dt, ctx );

		if ( syncToHtn && mind_.cortex() != nullptr ) {
			syncMindToHtn( registry );
			out.syncedToHtn = true;
		}
		if ( squadDirector_ != nullptr ) {
			squadDirector_->tick( dtSec, ctx.eventBus, ctx.simTimeNs, ctx.sourceDomain );
			out.squadStepped = true;
		}
		if ( crowd_ != nullptr ) {
			crowd_->step( dtSec );
			out.crowdStepped = true;
		}
		if ( npcPathBlocking_ != nullptr ) {
			engine::ai::choreography::DynamicStagingContext stagingCtx{};
			stagingCtx.windVelocityMps = ctx.sensoryEnv.windVelocityMps;
			stagingCtx.rainIntensity01 = ctx.sensoryEnv.rainIntensity01;
			npcPathBlocking_->step( dtSec, stagingCtx, std::max<uint32_t>( 1u, ctx.maxThreads ) );
			out.npcPathingStepped = true;
		}
		if ( triggerWorld_ != nullptr && triggerFiredScratch_ != nullptr ) {
			engine::ai::choreography::TriggerEvalContext trigCtx{};
			trigCtx.weather.rainIntensity01 = ctx.sensoryEnv.rainIntensity01;
			trigCtx.weather.temperatureK = ctx.sensoryEnv.ambientTempC + 273.15f;
			trigCtx.weather.windSpeedMps = simd_length( ctx.sensoryEnv.windVelocityMps );
			trigCtx.weather.fogDensity01 = ctx.sensoryEnv.fogDensity01;
			if ( npcPathBlocking_ != nullptr ) {
				trigCtx.waypointArrivals = npcPathBlocking_->waypointArrivals();
				trigCtx.blockingMarkArrivals = npcPathBlocking_->markArrivals();
				trigCtx.activeSignals = npcPathBlocking_->emittedSignals();
				trigCtx.formationsInPosition = npcPathBlocking_->formationsInPosition();
			}
			triggerWorld_->step( dtSec, trigCtx, *triggerFiredScratch_,
								 std::max<uint32_t>( 1u, ctx.maxThreads ) );
			out.triggersStepped = true;
			out.firedTriggerActions = static_cast<uint32_t>( triggerFiredScratch_->size() );
		}
		if ( broadGameplay_ != nullptr ) {
			broadGameplay_->tick( dtSec );
			out.broadGameplayStepped = true;
		}
		if ( crowdsWorld_ != nullptr && crowdsWorld_->isReady() ) {
			crowdsWorld_->step( dtSec, 1u, ctx.maxThreads );
			out.crowdsWorldStepped = true;
		}
		return out;
	}

	// ---- Cinema & Automation Bridge (Narrative Tension & Cross-Domain Trigger Signaling) ----

	// Samples normalized narrative tension in [0, 1] across enabled PacingDirector,
	// UniversalTriggerSystem, and EncounterChoreographer subsystems (0 allocs!).
	[[nodiscard]] float sampleNarrativeTension() const noexcept {
		float tension = 0.0f;
		if ( pacingAndResponse_ != nullptr ) {
			tension = std::max( tension, std::clamp( pacingAndResponse_->director.intensity01(), 0.0f, 1.0f ) );
		}
		if ( triggerWorld_ != nullptr ) {
			const float bbTension = triggerWorld_->getBlackboardFloat( "narrative.tension", -1.0f );
			if ( bbTension >= 0.0f && std::isfinite( bbTension ) ) {
				tension = std::max( tension, std::clamp( bbTension, 0.0f, 1.0f ) );
			}
			tension = std::max( tension, tensionFromEncounterPhase( triggerWorld_->currentPhase() ) );
		}
		if ( choreographer_ != nullptr ) {
			const float bbTension = choreographer_->triggers().getBlackboardFloat( "narrative.tension", -1.0f );
			if ( bbTension >= 0.0f && std::isfinite( bbTension ) ) {
				tension = std::max( tension, std::clamp( bbTension, 0.0f, 1.0f ) );
			}
			tension = std::max( tension, tensionFromEncounterPhase( choreographer_->triggers().currentPhase() ) );
		}
		return std::clamp( tension, 0.0f, 1.0f );
	}

	// Fires a named trigger signal + optional analog payload into enabled TriggerWorld and/or
	// EncounterChoreographer so CinemaAndAutomationStudio cues drive AI & encounter beats seamlessly.
	bool fireTriggerEvent( std::string_view signalName, float payloadValue = 1.0f ) {
		return fireTriggerEvent( engine::ai::choreography::hashId( signalName ), payloadValue );
	}

	bool fireTriggerEvent( uint64_t signalHash, float payloadValue = 1.0f ) {
		if ( signalHash == 0ull ) {
			return false;
		}
		bool delivered = false;
		if ( triggerWorld_ != nullptr ) {
			triggerWorld_->pushSignal( signalHash );
			triggerWorld_->setBlackboardFloat( signalHash, payloadValue );
			delivered = true;
		}
		if ( choreographer_ != nullptr ) {
			choreographer_->emitSignalHash( signalHash );
			choreographer_->triggers().setBlackboardFloat( signalHash, payloadValue );
			delivered = true;
		}
		return delivered;
	}

	// ---- Unit-Safe Navigation & Gameplay Tag Helpers ----
	[[nodiscard]] StudioResult<engine::fx::Unit>
	findPath( engine::units::Pos3Meters startM, engine::units::Pos3Meters goalM,
			  engine::navigation::NavPath& outPath,
			  const engine::navigation::NavQueryFilter& filter = {} ) const {
		if ( navMesh_ == nullptr || navQueryCtx_ == nullptr ) {
			return studioErr<engine::fx::Unit>(
				StudioError{ StudioErrorCode::AiFailure, "AiAndGameplayStudio.NavMesh",
							 "NavMesh is not enabled in AiAndGameplayStudioConfig" } );
		}
		auto res = navMesh_->findPath( startM.raw(), goalM.raw(), *navQueryCtx_, outPath, filter );
		if ( !res ) {
			return studioErr<engine::fx::Unit>( StudioError{
				StudioErrorCode::AiFailure, "AiAndGameplayStudio.NavMesh", "NavMeshWorld::findPath failed" } );
		}
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] StudioResult<engine::gameplay::TagHandle> registerGameplayTag( std::string_view tagPath ) {
		if ( tagRegistry_ == nullptr ) {
			return studioErr<engine::gameplay::TagHandle>(
				StudioError{ StudioErrorCode::AiFailure, "AiAndGameplayStudio.GameplayFramework",
							 "GameplayTagRegistry is not enabled" } );
		}
		auto res = tagRegistry_->registerTag( tagPath );
		if ( !res ) {
			return studioErr<engine::gameplay::TagHandle>(
				StudioError{ StudioErrorCode::AiFailure, "AiAndGameplayStudio.GameplayFramework",
							 "GameplayTagRegistry::registerTag rejected tag path" } );
		}
		return studioOk<engine::gameplay::TagHandle>( res.value() );
	}

	// ---- Direct Raw Escape Hatches ----
	[[nodiscard]] const AiAndGameplayStudioConfig& config() const noexcept { return studioCfg_; }
	[[nodiscard]] CharacterMindComposer& mind() noexcept { return mind_; }
	[[nodiscard]] const CharacterMindComposer& mind() const noexcept { return mind_; }

	[[nodiscard]] engine::ai::UnifiedHtnWorldState& htnWorldState() noexcept { return htnWorld_; }
	[[nodiscard]] const engine::ai::UnifiedHtnWorldState& htnWorldState() const noexcept { return htnWorld_; }
	[[nodiscard]] const engine::ai::UnifiedHtnRelationSet& htnRelations() const noexcept {
		return htnRelations_;
	}

	[[nodiscard]] engine::ai::SquadDirector* squadDirector() noexcept { return squadDirector_.get(); }
	[[nodiscard]] const engine::ai::SquadDirector* squadDirector() const noexcept {
		return squadDirector_.get();
	}
	[[nodiscard]] engine::ai::SocialMemoryWorld* socialMemory() noexcept { return socialMemory_.get(); }
	[[nodiscard]] const engine::ai::SocialMemoryWorld* socialMemory() const noexcept {
		return socialMemory_.get();
	}
	[[nodiscard]] engine::ai::frontier::EmergentDialogueSystem* dialogue() noexcept { return dialogue_.get(); }
	[[nodiscard]] const engine::ai::frontier::EmergentDialogueSystem* dialogue() const noexcept {
		return dialogue_.get();
	}
	[[nodiscard]] engine::ai::frontier::CampaignAdaptationDirector* campaignDirector() noexcept {
		return campaignDirector_.get();
	}
	[[nodiscard]] const engine::ai::frontier::CampaignAdaptationDirector* campaignDirector() const noexcept {
		return campaignDirector_.get();
	}
	[[nodiscard]] engine::ai::choreography::EncounterChoreographer* choreographer() noexcept {
		return choreographer_.get();
	}
	[[nodiscard]] const engine::ai::choreography::EncounterChoreographer* choreographer() const noexcept {
		return choreographer_.get();
	}
	[[nodiscard]] engine::navigation::NavMeshWorld* navMesh() noexcept { return navMesh_.get(); }
	[[nodiscard]] const engine::navigation::NavMeshWorld* navMesh() const noexcept { return navMesh_.get(); }
	[[nodiscard]] engine::navigation::CrowdManager* crowd() noexcept { return crowd_.get(); }
	[[nodiscard]] const engine::navigation::CrowdManager* crowd() const noexcept { return crowd_.get(); }
	[[nodiscard]] engine::combat::PostureAndClashSolver* combatSolver() noexcept { return combatSolver_.get(); }
	[[nodiscard]] const engine::combat::PostureAndClashSolver* combatSolver() const noexcept {
		return combatSolver_.get();
	}
	[[nodiscard]] const engine::combat::PostureAndClashConfig& postureConfig() const noexcept {
		return postureCfg_;
	}
	[[nodiscard]] const engine::combat::DamageModelConfig& damageConfig() const noexcept { return damageCfg_; }
	[[nodiscard]] engine::gameplay::GameplayTagRegistry* tagRegistry() noexcept { return tagRegistry_.get(); }
	[[nodiscard]] const engine::gameplay::GameplayTagRegistry* tagRegistry() const noexcept {
		return tagRegistry_.get();
	}
	[[nodiscard]] engine::gameplay::AbilityCatalog* abilityCatalog() noexcept { return abilityCatalog_.get(); }
	[[nodiscard]] const engine::gameplay::AbilityCatalog* abilityCatalog() const noexcept {
		return abilityCatalog_.get();
	}

	// ---- Zero-Cost Runtime Opt-In Enable Helpers (`-> StudioResult<T*>`), `has*()` & Escape Hatches ----

	[[nodiscard]] StudioResult<engine::gameplay::systems::BroadGameplaySystemsWorld*>
	enableBroadGameplaySystems( uint32_t initialGasActors = 0u ) {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::gameplay::systems::BroadGameplaySystemsWorld*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.BroadGameplaySystems",
							 "AiAndGameplayStudio must be initialized before enableBroadGameplaySystems()" } );
		}
		if ( broadGameplay_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::gameplay::systems::BroadGameplaySystemsConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::gameplay::systems::BroadGameplaySystemsWorld*>(
					"AiAndGameplayStudio.BroadGameplaySystems", std::move( cfg ).error() );
			}
			broadGameplay_ = std::make_unique<engine::gameplay::systems::BroadGameplaySystemsWorld>(
				cfg.value(), initialGasActors );
		}
		return studioOk<engine::gameplay::systems::BroadGameplaySystemsWorld*>( broadGameplay_.get() );
	}
	[[nodiscard]] bool hasBroadGameplaySystems() const noexcept { return broadGameplay_ != nullptr; }
	[[nodiscard]] engine::gameplay::systems::BroadGameplaySystemsWorld* broadGameplaySystems() noexcept {
		return broadGameplay_.get();
	}
	[[nodiscard]] const engine::gameplay::systems::BroadGameplaySystemsWorld*
	broadGameplaySystems() const noexcept {
		return broadGameplay_.get();
	}

	[[nodiscard]] StudioResult<engine::ai::crowds::CrowdsSwarmsAndMultiModalNavWorld*>
	enableCrowdsAndMultiModalNav() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::ai::crowds::CrowdsSwarmsAndMultiModalNavWorld*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.CrowdsAndMultiModalNav",
							 "AiAndGameplayStudio must be initialized before enableCrowdsAndMultiModalNav()" } );
		}
		if ( crowdsWorld_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::ai::crowds::CrowdsSwarmsAndMultiModalNavConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::ai::crowds::CrowdsSwarmsAndMultiModalNavWorld*>(
					"AiAndGameplayStudio.CrowdsAndMultiModalNav", std::move( cfg ).error() );
			}
			crowdsWorld_ = std::make_unique<engine::ai::crowds::CrowdsSwarmsAndMultiModalNavWorld>( cfg.value() );
		}
		return studioOk<engine::ai::crowds::CrowdsSwarmsAndMultiModalNavWorld*>( crowdsWorld_.get() );
	}
	[[nodiscard]] bool hasCrowdsAndMultiModalNav() const noexcept { return crowdsWorld_ != nullptr; }
	[[nodiscard]] engine::ai::crowds::CrowdsSwarmsAndMultiModalNavWorld* crowdsAndMultiModalNav() noexcept {
		return crowdsWorld_.get();
	}
	[[nodiscard]] const engine::ai::crowds::CrowdsSwarmsAndMultiModalNavWorld*
	crowdsAndMultiModalNav() const noexcept {
		return crowdsWorld_.get();
	}

	[[nodiscard]] StudioResult<GpuMassiveCrowdRuntime*> enableGpuMassiveCrowd() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<GpuMassiveCrowdRuntime*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.GpuMassiveCrowd",
							 "AiAndGameplayStudio must be initialized before enableGpuMassiveCrowd()" } );
		}
		if ( gpuMassiveCrowd_ == nullptr ) {
			auto cfg =
				engine::core::loadConfig<engine::ai::frontier::GpuMassiveCrowdSimConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<GpuMassiveCrowdRuntime*>( "AiAndGameplayStudio.GpuMassiveCrowd",
																 std::move( cfg ).error() );
			}
			gpuMassiveCrowd_ = std::make_unique<GpuMassiveCrowdRuntime>( cfg.value() );
		}
		return studioOk<GpuMassiveCrowdRuntime*>( gpuMassiveCrowd_.get() );
	}
#if defined( __OBJC__ ) && defined( __APPLE__ )
	// Supported Metal 3.1 GPU opt-in: constructs GpuMassiveCrowdRuntime AND initializes live
	// GpuMassiveCrowdSimRunner on `device`, failing explicitly if Metal compilation/allocation fails.
	[[nodiscard]] StudioResult<GpuMassiveCrowdRuntime*>
	enableGpuMassiveCrowdGpu( id<MTLDevice> device, id<MTLCommandQueue> queue = nil,
							  id<MTLLibrary> crowdLibrary = nil, uint32_t maxAgentsOverride = 0u,
							  std::string_view engineRoot = "OrraMetal" ) {
		auto base = enableGpuMassiveCrowd();
		if ( !base ) {
			return base;
		}
		if ( !base.value()->isGpuReady() ) {
			auto initRes =
				base.value()->initializeGpu( device, queue, crowdLibrary, maxAgentsOverride, engineRoot );
			if ( !initRes ) {
				return studioErr<GpuMassiveCrowdRuntime*>( std::move( initRes ).error() );
			}
		}
		return base;
	}
#endif
	[[nodiscard]] bool hasGpuMassiveCrowd() const noexcept { return gpuMassiveCrowd_ != nullptr; }
	[[nodiscard]] GpuMassiveCrowdRuntime* gpuMassiveCrowd() noexcept { return gpuMassiveCrowd_.get(); }
	[[nodiscard]] const GpuMassiveCrowdRuntime* gpuMassiveCrowd() const noexcept {
		return gpuMassiveCrowd_.get();
	}
	[[nodiscard]] engine::ai::frontier::CrowdHeroBridge* crowdHeroBridge() noexcept {
		return gpuMassiveCrowd_ != nullptr ? &gpuMassiveCrowd_->heroBridge : nullptr;
	}
	[[nodiscard]] const engine::ai::frontier::CrowdHeroBridge* crowdHeroBridge() const noexcept {
		return gpuMassiveCrowd_ != nullptr ? &gpuMassiveCrowd_->heroBridge : nullptr;
	}

	[[nodiscard]] StudioResult<EncounterAuditorRuntime*> enableEncounterAuditor() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<EncounterAuditorRuntime*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.EncounterAuditor",
							 "AiAndGameplayStudio must be initialized before enableEncounterAuditor()" } );
		}
		if ( encounterAuditor_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::ai::choreography::EncounterTemplatesAndAuditorConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<EncounterAuditorRuntime*>( "AiAndGameplayStudio.EncounterAuditor",
																  std::move( cfg ).error() );
			}
			encounterAuditor_ = std::make_unique<EncounterAuditorRuntime>( cfg.value() );
		}
		return studioOk<EncounterAuditorRuntime*>( encounterAuditor_.get() );
	}
	[[nodiscard]] bool hasEncounterAuditor() const noexcept { return encounterAuditor_ != nullptr; }
	[[nodiscard]] EncounterAuditorRuntime* encounterAuditor() noexcept { return encounterAuditor_.get(); }
	[[nodiscard]] const EncounterAuditorRuntime* encounterAuditor() const noexcept {
		return encounterAuditor_.get();
	}
	[[nodiscard]] StudioResult<engine::ai::choreography::EncounterAuditReport> auditChoreography() {
		if ( choreographer_ == nullptr ) {
			return studioErr<engine::ai::choreography::EncounterAuditReport>(
				StudioError{ StudioErrorCode::AiFailure, "AiAndGameplayStudio.EncounterAuditor",
							 "EncounterChoreographer is not enabled" } );
		}
		auto audRes = enableEncounterAuditor();
		if ( !audRes ) {
			return studioErr<engine::ai::choreography::EncounterAuditReport>( std::move( audRes ).error() );
		}
		return studioOk<engine::ai::choreography::EncounterAuditReport>(
			audRes.value()->audit( *choreographer_ ) );
	}

	[[nodiscard]] StudioResult<engine::ai::choreography::NpcPathAndBlockingSystem*>
	enableNpcPathAndBlocking() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::ai::choreography::NpcPathAndBlockingSystem*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.NpcPathAndBlocking",
							 "AiAndGameplayStudio must be initialized before enableNpcPathAndBlocking()" } );
		}
		if ( npcPathBlocking_ == nullptr ) {
			auto cfg =
				engine::core::loadConfig<engine::ai::choreography::NpcPathAndBlockingConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::ai::choreography::NpcPathAndBlockingSystem*>(
					"AiAndGameplayStudio.NpcPathAndBlocking", std::move( cfg ).error() );
			}
			npcPathBlocking_ = std::make_unique<engine::ai::choreography::NpcPathAndBlockingSystem>( cfg.value() );
		}
		return studioOk<engine::ai::choreography::NpcPathAndBlockingSystem*>( npcPathBlocking_.get() );
	}
	[[nodiscard]] bool hasNpcPathAndBlocking() const noexcept { return npcPathBlocking_ != nullptr; }
	[[nodiscard]] engine::ai::choreography::NpcPathAndBlockingSystem* npcPathAndBlocking() noexcept {
		return npcPathBlocking_.get();
	}
	[[nodiscard]] const engine::ai::choreography::NpcPathAndBlockingSystem* npcPathAndBlocking() const noexcept {
		return npcPathBlocking_.get();
	}

	[[nodiscard]] StudioResult<engine::ai::choreography::TriggerWorld*> enableUniversalTriggers() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::ai::choreography::TriggerWorld*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.UniversalTriggers",
							 "AiAndGameplayStudio must be initialized before enableUniversalTriggers()" } );
		}
		if ( triggerWorld_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::ai::choreography::UniversalTriggerSystemConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::ai::choreography::TriggerWorld*>(
					"AiAndGameplayStudio.UniversalTriggers", std::move( cfg ).error() );
			}
			auto tw = std::make_unique<engine::ai::choreography::TriggerWorld>( cfg.value() );
			tw->prepareForExecution();
			triggerFiredScratch_ = std::make_unique<engine::ai::choreography::FiredActionBuffer>(
				std::max<uint32_t>( 64u, cfg.value().maxFiredActionsPerStep ) );
			triggerWorld_ = std::move( tw );
		}
		return studioOk<engine::ai::choreography::TriggerWorld*>( triggerWorld_.get() );
	}
	[[nodiscard]] bool hasUniversalTriggers() const noexcept { return triggerWorld_ != nullptr; }
	[[nodiscard]] engine::ai::choreography::TriggerWorld* universalTriggers() noexcept {
		return triggerWorld_.get();
	}
	[[nodiscard]] const engine::ai::choreography::TriggerWorld* universalTriggers() const noexcept {
		return triggerWorld_.get();
	}
	[[nodiscard]] std::span<const engine::ai::choreography::FiredActionRecord>
	lastFiredTriggerActions() const noexcept {
		return triggerFiredScratch_ != nullptr ? triggerFiredScratch_->span()
											   : std::span<const engine::ai::choreography::FiredActionRecord>{};
	}

	[[nodiscard]] StudioResult<engine::navigation::frontier::MultiRadiusHpaNav*> enableMultiRadiusHpaNav() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::navigation::frontier::MultiRadiusHpaNav*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.MultiRadiusHpaNav",
							 "AiAndGameplayStudio must be initialized before enableMultiRadiusHpaNav()" } );
		}
		if ( multiRadiusHpaNav_ == nullptr ) {
			auto cfg =
				engine::core::loadConfig<engine::navigation::frontier::MultiRadiusHpaNavConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::navigation::frontier::MultiRadiusHpaNav*>(
					"AiAndGameplayStudio.MultiRadiusHpaNav", std::move( cfg ).error() );
			}
			auto nav = std::make_unique<engine::navigation::frontier::MultiRadiusHpaNav>( cfg.value() );
			if ( auto initRes = nav->initializeFromConfig(); !initRes ) {
				return studioErr<engine::navigation::frontier::MultiRadiusHpaNav*>(
					StudioError{ StudioErrorCode::AiFailure, "AiAndGameplayStudio.MultiRadiusHpaNav",
								 "MultiRadiusHpaNav::initializeFromConfig failed" } );
			}
			multiRadiusHpaNav_ = std::move( nav );
		}
		return studioOk<engine::navigation::frontier::MultiRadiusHpaNav*>( multiRadiusHpaNav_.get() );
	}
	[[nodiscard]] bool hasMultiRadiusHpaNav() const noexcept { return multiRadiusHpaNav_ != nullptr; }
	[[nodiscard]] engine::navigation::frontier::MultiRadiusHpaNav* multiRadiusHpaNav() noexcept {
		return multiRadiusHpaNav_.get();
	}
	[[nodiscard]] const engine::navigation::frontier::MultiRadiusHpaNav* multiRadiusHpaNav() const noexcept {
		return multiRadiusHpaNav_.get();
	}

	[[nodiscard]] StudioResult<engine::navigation::frontier::VolumetricNavOctree*> enableVolumetricNavOctree() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::navigation::frontier::VolumetricNavOctree*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.VolumetricNavOctree",
							 "AiAndGameplayStudio must be initialized before enableVolumetricNavOctree()" } );
		}
		if ( volumetricNavOctree_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::navigation::frontier::VolumetricNavOctreeConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::navigation::frontier::VolumetricNavOctree*>(
					"AiAndGameplayStudio.VolumetricNavOctree", std::move( cfg ).error() );
			}
			volumetricNavOctree_ =
				std::make_unique<engine::navigation::frontier::VolumetricNavOctree>( cfg.value() );
		}
		return studioOk<engine::navigation::frontier::VolumetricNavOctree*>( volumetricNavOctree_.get() );
	}
	[[nodiscard]] bool hasVolumetricNavOctree() const noexcept { return volumetricNavOctree_ != nullptr; }
	[[nodiscard]] engine::navigation::frontier::VolumetricNavOctree* volumetricNavOctree() noexcept {
		return volumetricNavOctree_.get();
	}
	[[nodiscard]] const engine::navigation::frontier::VolumetricNavOctree* volumetricNavOctree() const noexcept {
		return volumetricNavOctree_.get();
	}

	[[nodiscard]] StudioResult<MovingPlatformAndFlowFieldBundle*> enableMovingPlatformsAndFlowField() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<MovingPlatformAndFlowFieldBundle*>( StudioError{
				StudioErrorCode::NotInitialized, "AiAndGameplayStudio.MovingPlatformsAndFlowField",
				"AiAndGameplayStudio must be initialized before enableMovingPlatformsAndFlowField()" } );
		}
		if ( movingPlatformsAndFlow_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::navigation::frontier::MovingPlatformAndFlowFieldConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<MovingPlatformAndFlowFieldBundle*>(
					"AiAndGameplayStudio.MovingPlatformsAndFlowField", std::move( cfg ).error() );
			}
			auto bundle = std::make_unique<MovingPlatformAndFlowFieldBundle>( cfg.value() );
			if ( auto ffRes = bundle->flowField.initializeFromConfig(); !ffRes ) {
				return studioErr<MovingPlatformAndFlowFieldBundle*>(
					StudioError{ StudioErrorCode::AiFailure, "AiAndGameplayStudio.MovingPlatformsAndFlowField",
								 "SwarmFlowField::initializeFromConfig failed" } );
			}
			movingPlatformsAndFlow_ = std::move( bundle );
		}
		return studioOk<MovingPlatformAndFlowFieldBundle*>( movingPlatformsAndFlow_.get() );
	}
	[[nodiscard]] bool hasMovingPlatformsAndFlowField() const noexcept {
		return movingPlatformsAndFlow_ != nullptr;
	}
	[[nodiscard]] MovingPlatformAndFlowFieldBundle* movingPlatformsAndFlowField() noexcept {
		return movingPlatformsAndFlow_.get();
	}
	[[nodiscard]] const MovingPlatformAndFlowFieldBundle* movingPlatformsAndFlowField() const noexcept {
		return movingPlatformsAndFlow_.get();
	}
	[[nodiscard]] engine::navigation::frontier::MovingPlatformManager* movingPlatformManager() noexcept {
		return movingPlatformsAndFlow_ != nullptr ? &movingPlatformsAndFlow_->platforms : nullptr;
	}
	[[nodiscard]] const engine::navigation::frontier::MovingPlatformManager*
	movingPlatformManager() const noexcept {
		return movingPlatformsAndFlow_ != nullptr ? &movingPlatformsAndFlow_->platforms : nullptr;
	}
	[[nodiscard]] engine::navigation::frontier::SwarmFlowField* swarmFlowField() noexcept {
		return movingPlatformsAndFlow_ != nullptr ? &movingPlatformsAndFlow_->flowField : nullptr;
	}
	[[nodiscard]] const engine::navigation::frontier::SwarmFlowField* swarmFlowField() const noexcept {
		return movingPlatformsAndFlow_ != nullptr ? &movingPlatformsAndFlow_->flowField : nullptr;
	}

	[[nodiscard]] StudioResult<engine::combat::PartBreakWorld*> enablePartBreakSystem() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::combat::PartBreakWorld*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.PartBreakSystem",
							 "AiAndGameplayStudio must be initialized before enablePartBreakSystem()" } );
		}
		if ( partBreakWorld_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::combat::PartBreakSystemConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::combat::PartBreakWorld*>( "AiAndGameplayStudio.PartBreakSystem",
																		 std::move( cfg ).error() );
			}
			partBreakWorld_ = std::make_unique<engine::combat::PartBreakWorld>( cfg.value() );
		}
		return studioOk<engine::combat::PartBreakWorld*>( partBreakWorld_.get() );
	}
	[[nodiscard]] bool hasPartBreakSystem() const noexcept { return partBreakWorld_ != nullptr; }
	[[nodiscard]] engine::combat::PartBreakWorld* partBreakWorld() noexcept { return partBreakWorld_.get(); }
	[[nodiscard]] const engine::combat::PartBreakWorld* partBreakWorld() const noexcept {
		return partBreakWorld_.get();
	}

	[[nodiscard]] StudioResult<ActionTimelineBundle*> enableActionTimeline() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<ActionTimelineBundle*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.ActionTimeline",
							 "AiAndGameplayStudio must be initialized before enableActionTimeline()" } );
		}
		if ( actionTimeline_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::combat::ActionTimelineConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<ActionTimelineBundle*>( "AiAndGameplayStudio.ActionTimeline",
															   std::move( cfg ).error() );
			}
			actionTimeline_ = std::make_unique<ActionTimelineBundle>( cfg.value() );
		}
		return studioOk<ActionTimelineBundle*>( actionTimeline_.get() );
	}
	[[nodiscard]] bool hasActionTimeline() const noexcept { return actionTimeline_ != nullptr; }
	[[nodiscard]] ActionTimelineBundle* actionTimelineBundle() noexcept { return actionTimeline_.get(); }
	[[nodiscard]] const ActionTimelineBundle* actionTimelineBundle() const noexcept {
		return actionTimeline_.get();
	}
	[[nodiscard]] engine::combat::ActionTimelineInstance* actionTimeline() noexcept {
		return actionTimeline_ != nullptr ? &actionTimeline_->timeline : nullptr;
	}
	[[nodiscard]] const engine::combat::ActionTimelineInstance* actionTimeline() const noexcept {
		return actionTimeline_ != nullptr ? &actionTimeline_->timeline : nullptr;
	}
	[[nodiscard]] engine::combat::ActionMoveSet* actionMoveSet() noexcept {
		return actionTimeline_ != nullptr ? &actionTimeline_->moveSet : nullptr;
	}
	[[nodiscard]] const engine::combat::ActionMoveSet* actionMoveSet() const noexcept {
		return actionTimeline_ != nullptr ? &actionTimeline_->moveSet : nullptr;
	}

	[[nodiscard]] StudioResult<engine::combat::CombatTimelineRecorder*> enableCombatInspector() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::combat::CombatTimelineRecorder*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.CombatInspector",
							 "AiAndGameplayStudio must be initialized before enableCombatInspector()" } );
		}
		if ( combatInspector_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::combat::CombatInspectorConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::combat::CombatTimelineRecorder*>(
					"AiAndGameplayStudio.CombatInspector", std::move( cfg ).error() );
			}
			combatInspector_ = std::make_unique<engine::combat::CombatTimelineRecorder>( cfg.value() );
		}
		return studioOk<engine::combat::CombatTimelineRecorder*>( combatInspector_.get() );
	}
	[[nodiscard]] bool hasCombatInspector() const noexcept { return combatInspector_ != nullptr; }
	[[nodiscard]] engine::combat::CombatTimelineRecorder* combatInspector() noexcept {
		return combatInspector_.get();
	}
	[[nodiscard]] const engine::combat::CombatTimelineRecorder* combatInspector() const noexcept {
		return combatInspector_.get();
	}

	[[nodiscard]] StudioResult<engine::ai::SmartObjectRegistry*> enableSmartObjects() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::ai::SmartObjectRegistry*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.SmartObjects",
							 "AiAndGameplayStudio must be initialized before enableSmartObjects()" } );
		}
		if ( smartObjects_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::ai::SmartObjectsConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::ai::SmartObjectRegistry*>( "AiAndGameplayStudio.SmartObjects",
																		  std::move( cfg ).error() );
			}
			smartObjects_ = std::make_unique<engine::ai::SmartObjectRegistry>( cfg.value() );
		}
		return studioOk<engine::ai::SmartObjectRegistry*>( smartObjects_.get() );
	}
	[[nodiscard]] bool hasSmartObjects() const noexcept { return smartObjects_ != nullptr; }
	[[nodiscard]] engine::ai::SmartObjectRegistry* smartObjects() noexcept { return smartObjects_.get(); }
	[[nodiscard]] const engine::ai::SmartObjectRegistry* smartObjects() const noexcept {
		return smartObjects_.get();
	}

	[[nodiscard]] StudioResult<engine::ai::InfluenceMapDistrict*> enableInfluenceMap() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::ai::InfluenceMapDistrict*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.InfluenceMap",
							 "AiAndGameplayStudio must be initialized before enableInfluenceMap()" } );
		}
		if ( influenceMap_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::ai::InfluenceMapConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::ai::InfluenceMapDistrict*>( "AiAndGameplayStudio.InfluenceMap",
																		   std::move( cfg ).error() );
			}
			influenceMap_ = std::make_unique<engine::ai::InfluenceMapDistrict>( cfg.value() );
		}
		return studioOk<engine::ai::InfluenceMapDistrict*>( influenceMap_.get() );
	}
	[[nodiscard]] bool hasInfluenceMap() const noexcept { return influenceMap_ != nullptr; }
	[[nodiscard]] engine::ai::InfluenceMapDistrict* influenceMap() noexcept { return influenceMap_.get(); }
	[[nodiscard]] const engine::ai::InfluenceMapDistrict* influenceMap() const noexcept {
		return influenceMap_.get();
	}

	[[nodiscard]] StudioResult<PacingAndResponseBundle*> enablePacingAndResponse() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<PacingAndResponseBundle*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.PacingAndResponse",
							 "AiAndGameplayStudio must be initialized before enablePacingAndResponse()" } );
		}
		if ( pacingAndResponse_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::ai::PacingAndResponseConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<PacingAndResponseBundle*>( "AiAndGameplayStudio.PacingAndResponse",
																  std::move( cfg ).error() );
			}
			pacingAndResponse_ = std::make_unique<PacingAndResponseBundle>( cfg.value() );
		}
		return studioOk<PacingAndResponseBundle*>( pacingAndResponse_.get() );
	}
	[[nodiscard]] bool hasPacingAndResponse() const noexcept { return pacingAndResponse_ != nullptr; }
	[[nodiscard]] PacingAndResponseBundle* pacingAndResponse() noexcept { return pacingAndResponse_.get(); }
	[[nodiscard]] const PacingAndResponseBundle* pacingAndResponse() const noexcept {
		return pacingAndResponse_.get();
	}
	[[nodiscard]] engine::ai::PacingDirector* pacingDirector() noexcept {
		return pacingAndResponse_ != nullptr ? &pacingAndResponse_->director : nullptr;
	}
	[[nodiscard]] const engine::ai::PacingDirector* pacingDirector() const noexcept {
		return pacingAndResponse_ != nullptr ? &pacingAndResponse_->director : nullptr;
	}
	[[nodiscard]] engine::ai::ContextualResponseDatabase* contextualResponses() noexcept {
		return pacingAndResponse_ != nullptr ? &pacingAndResponse_->responses : nullptr;
	}
	[[nodiscard]] const engine::ai::ContextualResponseDatabase* contextualResponses() const noexcept {
		return pacingAndResponse_ != nullptr ? &pacingAndResponse_->responses : nullptr;
	}

	[[nodiscard]] StudioResult<engine::ai::TacticalLookaheadPlanner*> enableTacticalLookahead() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::ai::TacticalLookaheadPlanner*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.TacticalLookahead",
							 "AiAndGameplayStudio must be initialized before enableTacticalLookahead()" } );
		}
		if ( tacticalLookahead_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::ai::TacticalLookaheadConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::ai::TacticalLookaheadPlanner*>(
					"AiAndGameplayStudio.TacticalLookahead", std::move( cfg ).error() );
			}
			tacticalLookahead_ = std::make_unique<engine::ai::TacticalLookaheadPlanner>( cfg.value() );
		}
		return studioOk<engine::ai::TacticalLookaheadPlanner*>( tacticalLookahead_.get() );
	}
	[[nodiscard]] bool hasTacticalLookahead() const noexcept { return tacticalLookahead_ != nullptr; }
	[[nodiscard]] engine::ai::TacticalLookaheadPlanner* tacticalLookahead() noexcept {
		return tacticalLookahead_.get();
	}
	[[nodiscard]] const engine::ai::TacticalLookaheadPlanner* tacticalLookahead() const noexcept {
		return tacticalLookahead_.get();
	}

	[[nodiscard]] StudioResult<engine::ai::TacticalQuerySystem*> enableTacticalQuery() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::ai::TacticalQuerySystem*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.TacticalQuery",
							 "AiAndGameplayStudio must be initialized before enableTacticalQuery()" } );
		}
		if ( tacticalQuery_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::ai::TacticalQueryConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::ai::TacticalQuerySystem*>( "AiAndGameplayStudio.TacticalQuery",
																		  std::move( cfg ).error() );
			}
			tacticalQuery_ = std::make_unique<engine::ai::TacticalQuerySystem>( cfg.value() );
		}
		return studioOk<engine::ai::TacticalQuerySystem*>( tacticalQuery_.get() );
	}
	[[nodiscard]] bool hasTacticalQuery() const noexcept { return tacticalQuery_ != nullptr; }
	[[nodiscard]] engine::ai::TacticalQuerySystem* tacticalQuery() noexcept { return tacticalQuery_.get(); }
	[[nodiscard]] const engine::ai::TacticalQuerySystem* tacticalQuery() const noexcept {
		return tacticalQuery_.get();
	}

	[[nodiscard]] StudioResult<engine::ai::TinyNeuralEngine*> enableTinyNeuralAi() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::ai::TinyNeuralEngine*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.TinyNeuralAI",
							 "AiAndGameplayStudio must be initialized before enableTinyNeuralAi()" } );
		}
		if ( tinyNeuralAi_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::ai::TinyNeuralAiConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::ai::TinyNeuralEngine*>( "AiAndGameplayStudio.TinyNeuralAI",
																	   std::move( cfg ).error() );
			}
			tinyNeuralAi_ = std::make_unique<engine::ai::TinyNeuralEngine>( cfg.value() );
		}
		return studioOk<engine::ai::TinyNeuralEngine*>( tinyNeuralAi_.get() );
	}
	[[nodiscard]] bool hasTinyNeuralAi() const noexcept { return tinyNeuralAi_ != nullptr; }
	[[nodiscard]] engine::ai::TinyNeuralEngine* tinyNeuralAi() noexcept { return tinyNeuralAi_.get(); }
	[[nodiscard]] const engine::ai::TinyNeuralEngine* tinyNeuralAi() const noexcept {
		return tinyNeuralAi_.get();
	}

	[[nodiscard]] StudioResult<engine::ai::UtilityScorer*> enableUtilityAdaptiveAi() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::ai::UtilityScorer*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.UtilityAdaptiveAI",
							 "AiAndGameplayStudio must be initialized before enableUtilityAdaptiveAi()" } );
		}
		if ( utilityScorer_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::ai::UtilityAdaptiveAiConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::ai::UtilityScorer*>( "AiAndGameplayStudio.UtilityAdaptiveAI",
																	std::move( cfg ).error() );
			}
			utilityScorer_ = std::make_unique<engine::ai::UtilityScorer>( cfg.value() );
		}
		return studioOk<engine::ai::UtilityScorer*>( utilityScorer_.get() );
	}
	[[nodiscard]] bool hasUtilityAdaptiveAi() const noexcept { return utilityScorer_ != nullptr; }
	[[nodiscard]] engine::ai::UtilityScorer* utilityScorer() noexcept { return utilityScorer_.get(); }
	[[nodiscard]] const engine::ai::UtilityScorer* utilityScorer() const noexcept { return utilityScorer_.get(); }

	[[nodiscard]] StudioResult<engine::ai::EnvironmentalAffordanceRegistry*> enableEnvironmentalAffordances() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::ai::EnvironmentalAffordanceRegistry*>( StudioError{
				StudioErrorCode::NotInitialized, "AiAndGameplayStudio.EnvironmentalAffordances",
				"AiAndGameplayStudio must be initialized before enableEnvironmentalAffordances()" } );
		}
		if ( environmentalAffordances_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::ai::EnvironmentalAffordancesConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::ai::EnvironmentalAffordanceRegistry*>(
					"AiAndGameplayStudio.EnvironmentalAffordances", std::move( cfg ).error() );
			}
			environmentalAffordances_ =
				std::make_unique<engine::ai::EnvironmentalAffordanceRegistry>( cfg.value() );
		}
		return studioOk<engine::ai::EnvironmentalAffordanceRegistry*>( environmentalAffordances_.get() );
	}
	[[nodiscard]] bool hasEnvironmentalAffordances() const noexcept {
		return environmentalAffordances_ != nullptr;
	}
	[[nodiscard]] engine::ai::EnvironmentalAffordanceRegistry* environmentalAffordances() noexcept {
		return environmentalAffordances_.get();
	}
	[[nodiscard]] const engine::ai::EnvironmentalAffordanceRegistry* environmentalAffordances() const noexcept {
		return environmentalAffordances_.get();
	}

	[[nodiscard]] StudioResult<engine::ai::ArchetypeRegistry*> enableArchetypeBuilder() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::ai::ArchetypeRegistry*>(
				StudioError{ StudioErrorCode::NotInitialized, "AiAndGameplayStudio.ArchetypeBuilder",
							 "AiAndGameplayStudio must be initialized before enableArchetypeBuilder()" } );
		}
		if ( archetypeRegistry_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::ai::ArchetypeBuilderConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::ai::ArchetypeRegistry*>( "AiAndGameplayStudio.ArchetypeBuilder",
																		std::move( cfg ).error() );
			}
			archetypeRegistry_ = std::make_unique<engine::ai::ArchetypeRegistry>( cfg.value().maxArchetypes );
		}
		return studioOk<engine::ai::ArchetypeRegistry*>( archetypeRegistry_.get() );
	}
	[[nodiscard]] bool hasArchetypeBuilder() const noexcept { return archetypeRegistry_ != nullptr; }
	[[nodiscard]] engine::ai::ArchetypeRegistry* archetypeRegistry() noexcept { return archetypeRegistry_.get(); }
	[[nodiscard]] const engine::ai::ArchetypeRegistry* archetypeRegistry() const noexcept {
		return archetypeRegistry_.get();
	}

	// Consistent `has*()` helpers for original opt-in slots too
	[[nodiscard]] bool hasSquadDirector() const noexcept { return squadDirector_ != nullptr; }
	[[nodiscard]] bool hasSocialMemory() const noexcept { return socialMemory_ != nullptr; }
	[[nodiscard]] bool hasDialogue() const noexcept { return dialogue_ != nullptr; }
	[[nodiscard]] bool hasCampaignDirector() const noexcept { return campaignDirector_ != nullptr; }
	[[nodiscard]] bool hasChoreographer() const noexcept { return choreographer_ != nullptr; }
	[[nodiscard]] bool hasNavMesh() const noexcept { return navMesh_ != nullptr; }
	[[nodiscard]] bool hasCrowd() const noexcept { return crowd_ != nullptr; }
	[[nodiscard]] bool hasCombatSolver() const noexcept { return combatSolver_ != nullptr; }
	[[nodiscard]] bool hasTagRegistry() const noexcept { return tagRegistry_ != nullptr; }
	[[nodiscard]] bool hasAbilityCatalog() const noexcept { return abilityCatalog_ != nullptr; }
};

} // namespace engine::api
