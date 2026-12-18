#pragma once

#include "Engine/AI/Crowds/CrowdsSwarmsAndMultiModalNav.h"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#if defined( __ARM_NEON ) && defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::ai::crowds {

using engine::core::V2;
using engine::core::V3;

// Opt-in Decima ECS traits: 0 bytes and 0 cycles for entities without these components.
struct CrowdSwarmAgentTag {};
struct TrafficVehicleTag {};
struct StrategicUnitTag {};
struct MultiModalNavigatorTag {};

struct CrowdSwarmAgentComponent {
	using Traits = engine::ecs::TraitsList<CrowdSwarmAgentTag>;
	uint32_t agentSlot = kInvalidSlot;
	CrowdMode mode = CrowdMode::Orca;
	uint8_t reserved0 = 0u;
	uint16_t groupId = 0u;
};
static_assert( sizeof( CrowdSwarmAgentComponent ) == 8u );

struct TrafficVehicleComponent {
	using Traits = engine::ecs::TraitsList<TrafficVehicleTag>;
	uint32_t vehicleSlot = kInvalidSlot;
	uint32_t preferredRouteTag = 0u;
};
static_assert( sizeof( TrafficVehicleComponent ) == 8u );

struct StrategicUnitComponent {
	using Traits = engine::ecs::TraitsList<StrategicUnitTag>;
	uint32_t squadSlot = kInvalidSlot;
	uint32_t factionId = 0u;
};
static_assert( sizeof( StrategicUnitComponent ) == 8u );

struct MultiModalNavigatorComponent {
	using Traits = engine::ecs::TraitsList<MultiModalNavigatorTag>;
	uint32_t capabilityMask = kNavCapPedestrian;
	float clearanceM = 0.4f;
};
static_assert( sizeof( MultiModalNavigatorComponent ) == 8u );

namespace detail {

[[nodiscard]] inline float finiteOr( float v, float fallback ) noexcept {
	return std::isfinite( v ) ? v : fallback;
}

[[nodiscard]] inline float clamp01( float v ) noexcept {
	return std::clamp( finiteOr( v, 0.0f ), 0.0f, 1.0f );
}

[[nodiscard]] inline float dot2( V2 a, V2 b ) noexcept {
	return a.x * b.x + a.y * b.y;
}

[[nodiscard]] inline float det2( V2 a, V2 b ) noexcept {
	return a.x * b.y - a.y * b.x;
}

[[nodiscard]] inline float lenSq2( V2 a ) noexcept {
	return a.x * a.x + a.y * a.y;
}

[[nodiscard]] inline V2 safeNorm2( V2 v, V2 fallback = V2{ 1.0f, 0.0f } ) noexcept {
	const float l2 = lenSq2( v );
	if ( !std::isfinite( l2 ) || l2 <= 1e-10f ) {
		return fallback;
	}
	const float inv = 1.0f / std::sqrt( l2 );
	return V2{ v.x * inv, v.y * inv };
}

[[nodiscard]] inline float dot3( V3 a, V3 b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] inline float lenSq3( V3 a ) noexcept {
	return a.x * a.x + a.y * a.y + a.z * a.z;
}

[[nodiscard]] inline float dist3( V3 a, V3 b ) noexcept {
	const float dx = a.x - b.x;
	const float dy = a.y - b.y;
	const float dz = a.z - b.z;
	return std::sqrt( dx * dx + dy * dy + dz * dz );
}

[[nodiscard]] inline V3 safeNorm3( V3 v, V3 fallback = V3{ 1.0f, 0.0f, 0.0f } ) noexcept {
	const float l2 = lenSq3( v );
	if ( !std::isfinite( l2 ) || l2 <= 1e-10f ) {
		return fallback;
	}
	const float inv = 1.0f / std::sqrt( l2 );
	return V3{ v.x * inv, v.y * inv, v.z * inv };
}

[[nodiscard]] inline V3 clampFiniteV3( V3 v ) noexcept {
	return V3{ finiteOr( v.x, 0.0f ), finiteOr( v.y, 0.0f ), finiteOr( v.z, 0.0f ) };
}

[[nodiscard]] inline int32_t fastFloorCell( float coord, float invCellSize ) noexcept {
	const float scaled = finiteOr( coord, 0.0f ) * invCellSize;
	const float clamped = std::clamp( scaled, -1.0e6f, 1.0e6f );
	return static_cast<int32_t>( std::floor( clamped ) );
}

[[nodiscard]] inline uint32_t hashCell3D( int32_t cx, int32_t cy, int32_t cz, uint32_t mask ) noexcept {
	const uint32_t ux = static_cast<uint32_t>( cx ) * 73856093u;
	const uint32_t uy = static_cast<uint32_t>( cy ) * 19349663u;
	const uint32_t uz = static_cast<uint32_t>( cz ) * 83492791u;
	return ( ux ^ uy ^ uz ) & mask;
}

template <class T> [[nodiscard]] inline size_t vectorHeapBytes( const std::vector<T>& v ) noexcept {
	return v.capacity() * sizeof( T );
}

} // namespace detail

// Strict mirrored config schema for:
// OrraMetal/Engine/Config/AI/Crowds/crowds_swarms_and_multi_modal_nav_config.json
struct CrowdsSwarmsAndMultiModalNavConfig {
	bool enabled = true;
	bool enableCrowdEngine = true;
	bool enableTrafficSim = true;
	bool enableStrategicDirector = true;
	bool enableMultiModalNav = true;
	bool strictZeroAllocSteadyState = true;

	uint32_t maxCrowdAgents = 16384u;
	uint32_t crowdHashBuckets = 32768u;
	float crowdSpatialCellSizeM = 2.5f;
	uint32_t crowdMaxNeighbors = 12u;
	uint32_t crowdMaxGatherCandidates = 48u;
	uint32_t crowdParallelMinAgents = 256u;

	float orcaTimeHorizonSec = 2.0f;
	float orcaSafetyMarginScale = 1.03f;
	float orcaRightHandBias = 0.03f;
	float orcaMinMassResponsibility = 0.08f;
	uint32_t orcaSeparationIterations = 4u;
	float orcaSeparationPaddingM = 0.005f;

	uint32_t continuumGridWidth = 64u;
	uint32_t continuumGridHeight = 64u;
	float continuumCellSizeM = 2.0f;
	float continuumDensityMin = 0.5f;
	float continuumDensityMax = 4.0f;
	float continuumMinSpeedMps = 0.35f;
	float continuumDiscomfortWeight = 3.0f;
	float continuumDensityCostWeight = 2.0f;
	float continuumBlendWeight = 0.85f;

	float boidsNeighborRadiusM = 5.0f;
	float boidsSeparationRadiusM = 1.6f;
	float boidsSeparationWeight = 2.4f;
	float boidsAlignmentWeight = 1.2f;
	float boidsCohesionWeight = 0.9f;
	float boidsGoalWeight = 0.45f;
	float boidsMinSpeedMps = 2.0f;

	float predatorScatterRadiusM = 12.0f;
	float predatorScatterStrength = 18.0f;
	float panicContagionRadiusM = 6.0f;
	float panicContagionRate = 3.5f;
	float panicDecayRate = 0.15f;
	float panicFleeThreshold = 0.25f;
	float panicSpeedBoostScale = 0.65f;

	uint32_t maxRoadLanes = 256u;
	uint32_t maxIntersections = 64u;
	uint32_t maxTrafficVehicles = 1024u;
	uint32_t maxTrafficPedestrians = 1024u;
	float idmDelta = 4.0f;
	float idmMinGapM = 2.0f;
	float idmTimeHeadwaySec = 1.4f;
	float idmMaxAccelMps2 = 2.4f;
	float idmComfortDecelMps2 = 3.2f;
	float idmMaxDecelMps2 = 9.0f;
	float mobilPoliteness = 0.3f;
	float mobilSafeDecelMps2 = 4.0f;
	float mobilAccelThresholdMps2 = 0.25f;
	float mobilCooldownSec = 1.5f;
	float laneChangeDurationSec = 1.2f;
	float stopSignDwellSec = 0.6f;
	float stopSpeedThresholdMps = 0.2f;
	float intersectionBoxRadiusM = 6.0f;
	float crosswalkYieldMarginM = 1.5f;
	float signalStopMarginM = 0.6f;

	uint32_t maxStrategicSectors = 64u;
	uint32_t maxStrategicSquads = 128u;
	float strategicDiffusionRate = 0.35f;
	float strategicThreatDecayPerSec = 0.08f;
	float strategicControlDecayPerSec = 0.02f;
	float strategicSupplyDecayPerSec = 0.05f;
	float strategicVisibilityDecayPerSec = 0.25f;
	float strategicSupplyCutDepletionPerSec = 0.2f;
	float strategicReinforceThreatWeight = 2.8f;
	float strategicFlankBonus = 1.8f;
	float strategicEncircleBonus = 2.4f;
	float strategicRetreatOvermatchRatio = 2.0f;
	float strategicRetreatSupplyThreshold = 0.25f;
	float strategicReconnectSupplyBonus = 2.6f;
	float strategicOrderHysteresisBonus = 0.35f;

	float octreeWorldExtentM = 128.0f;
	uint32_t octreeMaxDepth = 5u;
	uint32_t octreeMaxNodes = 16384u;
	uint32_t octreeMaxPathWaypoints = 512u;
	uint32_t multiModalMaxNodes = 2048u;
	uint32_t multiModalMaxEdges = 8192u;
	uint32_t multiModalMaxPathSteps = 256u;

	float costMultGroundWalk = 1.0f;
	float costMultLadderClimb = 1.6f;
	float costMultLedgeClimb = 1.4f;
	float costMultWallRun = 1.25f;
	float costMultSwim = 2.2f;
	float costMultDive = 2.6f;
	float costMultFlight = 0.8f;
	float costMultPortalJump = 0.5f;
	float costMultVehicleEmbark = 0.9f;
	float costMultVehicleDisembark = 0.9f;

	[[nodiscard]] bool operator==( const CrowdsSwarmsAndMultiModalNavConfig& ) const noexcept = default;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		return maxCrowdAgents >= 1u && crowdHashBuckets >= 64u &&
			   ( crowdHashBuckets & ( crowdHashBuckets - 1u ) ) == 0u &&
			   continuumDensityMax > continuumDensityMin && boidsNeighborRadiusM >= boidsSeparationRadiusM &&
			   idmMaxDecelMps2 >= idmComfortDecelMps2 && octreeMaxDepth >= 1u &&
			   octreeMaxDepth <= kMaxOctreeDepthBound;
	}

	[[nodiscard]] static engine::core::ConfigResult<CrowdsSwarmsAndMultiModalNavConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CrowdsSwarmsAndMultiModalNavConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.enableCrowdEngine = r.requireBool( "enable_crowd_engine" );
		c.enableTrafficSim = r.requireBool( "enable_traffic_sim" );
		c.enableStrategicDirector = r.requireBool( "enable_strategic_director" );
		c.enableMultiModalNav = r.requireBool( "enable_multimodal_nav" );
		c.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );

		c.maxCrowdAgents = r.requireUint( "max_crowd_agents", 1u, 1048576u );
		c.crowdHashBuckets = r.requirePowerOfTwoUint( "crowd_hash_buckets", 64u, 1048576u );
		c.crowdSpatialCellSizeM = r.requireFloat( "crowd_spatial_cell_size_m", 0.25f, 256.0f );
		c.crowdMaxNeighbors = r.requireUint( "crowd_max_neighbors", 1u, 128u );
		c.crowdMaxGatherCandidates = r.requireUint( "crowd_max_gather_candidates", 4u, 1024u );
		c.crowdParallelMinAgents = r.requireUint( "crowd_parallel_min_agents", 1u, 1048576u );

		c.orcaTimeHorizonSec = r.requireFloat( "orca_time_horizon_sec", 0.05f, 30.0f );
		c.orcaSafetyMarginScale = r.requireFloat( "orca_safety_margin_scale", 1.0f, 2.5f );
		c.orcaRightHandBias = r.requireFloat( "orca_right_hand_bias", 0.0f, 0.5f );
		c.orcaMinMassResponsibility = r.requireFloat( "orca_min_mass_responsibility", 0.0f, 0.5f );
		c.orcaSeparationIterations = r.requireUint( "orca_separation_iterations", 0u, 32u );
		c.orcaSeparationPaddingM = r.requireFloat( "orca_separation_padding_m", 0.0f, 0.5f );

		c.continuumGridWidth = r.requireUint( "continuum_grid_width", 4u, 512u );
		c.continuumGridHeight = r.requireUint( "continuum_grid_height", 4u, 512u );
		c.continuumCellSizeM = r.requireFloat( "continuum_cell_size_m", 0.25f, 64.0f );
		c.continuumDensityMin = r.requireFloat( "continuum_density_min", 0.01f, 50.0f );
		c.continuumDensityMax = r.requireFloat( "continuum_density_max", 0.05f, 100.0f );
		c.continuumMinSpeedMps = r.requireFloat( "continuum_min_speed_mps", 0.05f, 20.0f );
		c.continuumDiscomfortWeight = r.requireFloat( "continuum_discomfort_weight", 0.0f, 100.0f );
		c.continuumDensityCostWeight = r.requireFloat( "continuum_density_cost_weight", 0.0f, 100.0f );
		c.continuumBlendWeight = r.requireFloat( "continuum_blend_weight", 0.0f, 1.0f );

		c.boidsNeighborRadiusM = r.requireFloat( "boids_neighbor_radius_m", 0.25f, 128.0f );
		c.boidsSeparationRadiusM = r.requireFloat( "boids_separation_radius_m", 0.1f, 64.0f );
		c.boidsSeparationWeight = r.requireFloat( "boids_separation_weight", 0.0f, 50.0f );
		c.boidsAlignmentWeight = r.requireFloat( "boids_alignment_weight", 0.0f, 50.0f );
		c.boidsCohesionWeight = r.requireFloat( "boids_cohesion_weight", 0.0f, 50.0f );
		c.boidsGoalWeight = r.requireFloat( "boids_goal_weight", 0.0f, 50.0f );
		c.boidsMinSpeedMps = r.requireFloat( "boids_min_speed_mps", 0.0f, 100.0f );

		c.predatorScatterRadiusM = r.requireFloat( "predator_scatter_radius_m", 0.5f, 256.0f );
		c.predatorScatterStrength = r.requireFloat( "predator_scatter_strength", 0.0f, 200.0f );
		c.panicContagionRadiusM = r.requireFloat( "panic_contagion_radius_m", 0.25f, 128.0f );
		c.panicContagionRate = r.requireFloat( "panic_contagion_rate", 0.0f, 50.0f );
		c.panicDecayRate = r.requireFloat( "panic_decay_rate", 0.0f, 20.0f );
		c.panicFleeThreshold = r.requireFloat( "panic_flee_threshold", 0.01f, 1.0f );
		c.panicSpeedBoostScale = r.requireFloat( "panic_speed_boost_scale", 0.0f, 3.0f );

		c.maxRoadLanes = r.requireUint( "max_road_lanes", 1u, 65536u );
		c.maxIntersections = r.requireUint( "max_intersections", 1u, 16384u );
		c.maxTrafficVehicles = r.requireUint( "max_traffic_vehicles", 1u, 65536u );
		c.maxTrafficPedestrians = r.requireUint( "max_traffic_pedestrians", 1u, 65536u );
		c.idmDelta = r.requireFloat( "idm_delta", 1.0f, 10.0f );
		c.idmMinGapM = r.requireFloat( "idm_min_gap_m", 0.2f, 20.0f );
		c.idmTimeHeadwaySec = r.requireFloat( "idm_time_headway_sec", 0.1f, 10.0f );
		c.idmMaxAccelMps2 = r.requireFloat( "idm_max_accel_mps2", 0.1f, 30.0f );
		c.idmComfortDecelMps2 = r.requireFloat( "idm_comfort_decel_mps2", 0.1f, 30.0f );
		c.idmMaxDecelMps2 = r.requireFloat( "idm_max_decel_mps2", 0.5f, 50.0f );
		c.mobilPoliteness = r.requireFloat( "mobil_politeness", 0.0f, 2.0f );
		c.mobilSafeDecelMps2 = r.requireFloat( "mobil_safe_decel_mps2", 0.2f, 30.0f );
		c.mobilAccelThresholdMps2 = r.requireFloat( "mobil_accel_threshold_mps2", 0.0f, 10.0f );
		c.mobilCooldownSec = r.requireFloat( "mobil_cooldown_sec", 0.0f, 30.0f );
		c.laneChangeDurationSec = r.requireFloat( "lane_change_duration_sec", 0.1f, 10.0f );
		c.stopSignDwellSec = r.requireFloat( "stop_sign_dwell_sec", 0.0f, 10.0f );
		c.stopSpeedThresholdMps = r.requireFloat( "stop_speed_threshold_mps", 0.01f, 2.0f );
		c.intersectionBoxRadiusM = r.requireFloat( "intersection_box_radius_m", 1.0f, 64.0f );
		c.crosswalkYieldMarginM = r.requireFloat( "crosswalk_yield_margin_m", 0.1f, 15.0f );
		c.signalStopMarginM = r.requireFloat( "signal_stop_margin_m", 0.05f, 10.0f );

		c.maxStrategicSectors = r.requireUint( "max_strategic_sectors", 1u, 4096u );
		c.maxStrategicSquads = r.requireUint( "max_strategic_squads", 1u, 8192u );
		c.strategicDiffusionRate = r.requireFloat( "strategic_diffusion_rate", 0.0f, 1.0f );
		c.strategicThreatDecayPerSec = r.requireFloat( "strategic_threat_decay_per_sec", 0.0f, 10.0f );
		c.strategicControlDecayPerSec = r.requireFloat( "strategic_control_decay_per_sec", 0.0f, 10.0f );
		c.strategicSupplyDecayPerSec = r.requireFloat( "strategic_supply_decay_per_sec", 0.0f, 10.0f );
		c.strategicVisibilityDecayPerSec = r.requireFloat( "strategic_visibility_decay_per_sec", 0.0f, 10.0f );
		c.strategicSupplyCutDepletionPerSec =
			r.requireFloat( "strategic_supply_cut_depletion_per_sec", 0.0f, 10.0f );
		c.strategicReinforceThreatWeight = r.requireFloat( "strategic_reinforce_threat_weight", 0.0f, 50.0f );
		c.strategicFlankBonus = r.requireFloat( "strategic_flank_bonus", 0.0f, 50.0f );
		c.strategicEncircleBonus = r.requireFloat( "strategic_encircle_bonus", 0.0f, 50.0f );
		c.strategicRetreatOvermatchRatio = r.requireFloat( "strategic_retreat_overmatch_ratio", 1.0f, 20.0f );
		c.strategicRetreatSupplyThreshold = r.requireFloat( "strategic_retreat_supply_threshold", 0.0f, 1.0f );
		c.strategicReconnectSupplyBonus = r.requireFloat( "strategic_reconnect_supply_bonus", 0.0f, 50.0f );
		c.strategicOrderHysteresisBonus = r.requireFloat( "strategic_order_hysteresis_bonus", 0.0f, 10.0f );

		c.octreeWorldExtentM = r.requireFloat( "octree_world_extent_m", 4.0f, 16384.0f );
		c.octreeMaxDepth = r.requireUint( "octree_max_depth", 1u, kMaxOctreeDepthBound );
		c.octreeMaxNodes = r.requireUint( "octree_max_nodes", 64u, 1048576u );
		c.octreeMaxPathWaypoints = r.requireUint( "octree_max_path_waypoints", 8u, 16384u );
		c.multiModalMaxNodes = r.requireUint( "multimodal_max_nodes", 8u, 262144u );
		c.multiModalMaxEdges = r.requireUint( "multimodal_max_edges", 8u, 1048576u );
		c.multiModalMaxPathSteps = r.requireUint( "multimodal_max_path_steps", 8u, 16384u );

		c.costMultGroundWalk = r.requireFloat( "cost_mult_ground_walk", 0.05f, 100.0f );
		c.costMultLadderClimb = r.requireFloat( "cost_mult_ladder_climb", 0.05f, 100.0f );
		c.costMultLedgeClimb = r.requireFloat( "cost_mult_ledge_climb", 0.05f, 100.0f );
		c.costMultWallRun = r.requireFloat( "cost_mult_wall_run", 0.05f, 100.0f );
		c.costMultSwim = r.requireFloat( "cost_mult_swim", 0.05f, 100.0f );
		c.costMultDive = r.requireFloat( "cost_mult_dive", 0.05f, 100.0f );
		c.costMultFlight = r.requireFloat( "cost_mult_flight", 0.05f, 100.0f );
		c.costMultPortalJump = r.requireFloat( "cost_mult_portal_jump", 0.01f, 100.0f );
		c.costMultVehicleEmbark = r.requireFloat( "cost_mult_vehicle_embark", 0.05f, 100.0f );
		c.costMultVehicleDisembark = r.requireFloat( "cost_mult_vehicle_disembark", 0.05f, 100.0f );

		if ( r.ok() && c.continuumDensityMax <= c.continuumDensityMin ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "continuum_density_max",
					"must exceed continuum_density_min" );
		}
		if ( r.ok() && c.boidsNeighborRadiusM < c.boidsSeparationRadiusM ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "boids_neighbor_radius_m",
					"must be >= boids_separation_radius_m" );
		}
		if ( r.ok() && c.idmMaxDecelMps2 < c.idmComfortDecelMps2 ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "idm_max_decel_mps2",
					"must be >= idm_comfort_decel_mps2" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CrowdsSwarmsAndMultiModalNavConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CrowdsSwarmsAndMultiModalNavConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CrowdsSwarmsAndMultiModalNavConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CrowdsSwarmsAndMultiModalNavConfig>(
			"AI/Crowds/CrowdsSwarmsAndMultiModalNav" );
	}
};

// 1. 10,000+ Zero-Alloc SoA Crowd, Hybrid ORCA + Continuum + 3D Boids Engine

struct CrowdAgentSpawnDesc {
	V3 posM{ 0.0f, 0.0f, 0.0f };
	V3 velMps{ 0.0f, 0.0f, 0.0f };
	V3 prefVelMps{ 0.0f, 0.0f, 0.0f };
	float radiusM = 0.35f;
	float massKg = 75.0f;
	float maxSpeedMps = 4.0f;
	float maxAccelMps2 = 12.0f;
	float neighborDistM = 4.5f;
	float panic01 = 0.0f;
	CrowdMode mode = CrowdMode::Orca;
	uint32_t flags = kAgentFlagActive;
	uint32_t groupId = 0u;
	uint32_t flockId = 0u;
};

struct PredatorStimulus {
	V3 posM{ 0.0f, 0.0f, 0.0f };
	float radiusM = 0.0f;  // 0 = use config predatorScatterRadiusM
	float strength = 0.0f; // 0 = use config predatorScatterStrength
};

struct CrowdStepStats {
	uint32_t activeAgents = 0u;
	uint32_t orcaAgents = 0u;
	uint32_t boids3DAgents = 0u;
	uint32_t continuumAgents = 0u;
	uint32_t panickingAgents = 0u;
	float maxPenetrationM = 0.0f;
	float meanSpeedMps = 0.0f;
};

class MassiveCrowdSwarmEngine {
	struct OrcaLine {
		V2 point;
		V2 direction;
	};

	struct NeighCand {
		float distSq;
		uint32_t sortedIdx;
		uint32_t agentIdx;
	};

	struct alignas( 64 ) SortedAgentEntry {
		int32_t cellX = 0;
		int32_t cellY = 0;
		int32_t cellZ = 0;
		uint32_t agentIdx = 0u;
		float posX = 0.0f;
		float posY = 0.0f;
		float velX = 0.0f;
		float velY = 0.0f;
		float radius = 0.35f;
		float invMass = 1.0f / 75.0f;
		float panic = 0.0f;
		float posZ = 0.0f;
		float velZ = 0.0f;
		uint32_t flags = 0u;
		uint32_t modeGroup = 0u;
		uint32_t pad = 0u;
	};
	static_assert( sizeof( SortedAgentEntry ) == 64u );

	struct WorkerScratch {
		std::vector<NeighCand> neighbors{};
		std::vector<OrcaLine> lines{};
		std::vector<OrcaLine> projLines{};

		void reserve( uint32_t maxLines ) {
			neighbors.resize( maxLines );
			lines.resize( maxLines );
			projLines.resize( maxLines );
		}
	};

	CrowdsSwarmsAndMultiModalNavConfig cfg_{};
	bool initialized_ = false;
	bool anyPanicActive_ = false;
	uint32_t agentCount_ = 0u;
	uint32_t activeCount_ = 0u;
	uint32_t bucketCount_ = 0u;
	uint32_t bucketMask_ = 0u;
	float invCellSize_ = 0.4f;
	float maxAgentRadiusM_ = 0.35f;

	// Primary SoA buffers (pre-sized to cfg_.maxCrowdAgents in initialize()).
	std::vector<float> posX_{};
	std::vector<float> posY_{};
	std::vector<float> posZ_{};
	std::vector<float> velX_{};
	std::vector<float> velY_{};
	std::vector<float> velZ_{};
	std::vector<float> prefVelX_{};
	std::vector<float> prefVelY_{};
	std::vector<float> prefVelZ_{};
	std::vector<float> newVelX_{};
	std::vector<float> newVelY_{};
	std::vector<float> newVelZ_{};
	std::vector<float> corrX_{};
	std::vector<float> corrY_{};
	std::vector<float> headingX_{};
	std::vector<float> headingY_{};
	std::vector<float> radius_{};
	std::vector<float> invMass_{};
	std::vector<float> maxSpeed_{};
	std::vector<float> maxAccel_{};
	std::vector<float> neighborDist_{};
	std::vector<float> panic_{};
	std::vector<float> nextPanic_{};
	std::vector<uint32_t> flags_{};
	std::vector<uint32_t> modeGroup_{};

	// Counting prefix-sum flat spatial hash + cache-compacted 64 B AoS sorted view (1 cache line/neighbor).
	std::vector<uint32_t> cellCount_{};
	std::vector<uint32_t> cellStart_{};
	std::vector<uint32_t> cellWriteCursor_{};
	std::vector<uint32_t> agentHash_{};
	std::vector<int32_t> agentCellX_{};
	std::vector<int32_t> agentCellY_{};
	std::vector<int32_t> agentCellZ_{};
	std::vector<SortedAgentEntry> sortedEntries_{};

	// Treuille Continuum Flow-Field grid (pre-allocated, zero-alloc Eikonal FMM).
	uint32_t contW_ = 0u;
	uint32_t contH_ = 0u;
	float contOriginX_ = 0.0f;
	float contOriginY_ = 0.0f;
	float contCellSizeM_ = 2.0f;
	float contInvCellSize_ = 0.5f;
	uint32_t contGoalCount_ = 0u;
	std::vector<float> contDensity_{};
	std::vector<float> contDiscomfort_{};
	std::vector<uint8_t> contBlocked_{};
	std::vector<uint8_t> contGoalMask_{};
	std::vector<float> contCost_{};
	std::vector<float> contPotential_{};
	std::vector<float> contFlowX_{};
	std::vector<float> contFlowY_{};
	std::vector<uint8_t> contFmmState_{};
	std::vector<uint32_t> contHeapCells_{};
	std::vector<float> contHeapKeys_{};
	std::vector<uint32_t> contHeapPos_{};

	// Fixed predator stimuli buffer.
	std::array<PredatorStimulus, kMaxPredatorsPerStep> predators_{};
	uint32_t predatorCount_ = 0u;

	std::vector<WorkerScratch> workerScratch_{};

	[[nodiscard]] float massResponsibility( float invMi, float invMj ) const noexcept {
		if ( invMi <= 0.0f ) {
			return 0.0f;
		}
		if ( invMj <= 0.0f ) {
			return 1.0f;
		}
		const float sum = invMi + invMj;
		if ( sum <= 1e-10f ) {
			return 0.5f;
		}
		return std::clamp( invMi / sum, cfg_.orcaMinMassResponsibility, 1.0f - cfg_.orcaMinMassResponsibility );
	}

	static bool linearProgram1( const OrcaLine* lines, uint32_t lineNo, float radius, V2 optVel,
								bool directionOpt, V2& result ) noexcept {
		const float dotProd = detail::dot2( lines[lineNo].point, lines[lineNo].direction );
		const float disc = dotProd * dotProd + radius * radius - detail::lenSq2( lines[lineNo].point );
		if ( disc < 0.0f ) {
			return false;
		}
		const float sqrtDisc = std::sqrt( disc );
		float tLeft = -dotProd - sqrtDisc;
		float tRight = -dotProd + sqrtDisc;

		for ( uint32_t i = 0u; i < lineNo; ++i ) {
			const float denom = detail::det2( lines[lineNo].direction, lines[i].direction );
			const float numer = detail::det2( lines[i].direction, lines[lineNo].point - lines[i].point );
			if ( std::fabs( denom ) <= 1e-6f ) {
				if ( numer < 0.0f ) {
					return false;
				}
				continue;
			}
			const float t = numer / denom;
			if ( denom >= 0.0f ) {
				tRight = std::min( tRight, t );
			} else {
				tLeft = std::max( tLeft, t );
			}
			if ( tLeft > tRight ) {
				return false;
			}
		}

		if ( directionOpt ) {
			if ( detail::dot2( optVel, lines[lineNo].direction ) > 0.0f ) {
				result = lines[lineNo].point + lines[lineNo].direction * tRight;
			} else {
				result = lines[lineNo].point + lines[lineNo].direction * tLeft;
			}
		} else {
			const float t = std::clamp( detail::dot2( lines[lineNo].direction, optVel - lines[lineNo].point ),
										tLeft, tRight );
			result = lines[lineNo].point + lines[lineNo].direction * t;
		}
		return true;
	}

	static uint32_t linearProgram2( const OrcaLine* lines, uint32_t numLines, float radius, V2 optVel,
									bool directionOpt, V2& result ) noexcept {
		if ( directionOpt ) {
			result = optVel * radius;
		} else if ( detail::lenSq2( optVel ) > radius * radius ) {
			result = detail::safeNorm2( optVel, V2{ 0.0f, 0.0f } ) * radius;
		} else {
			result = optVel;
		}

		for ( uint32_t i = 0u; i < numLines; ++i ) {
			if ( detail::det2( lines[i].direction, lines[i].point - result ) > 0.0f ) {
				const V2 tempResult = result;
				if ( !linearProgram1( lines, i, radius, optVel, directionOpt, result ) ) {
					result = tempResult;
					return i;
				}
			}
		}
		return numLines;
	}

	static void linearProgram3( const OrcaLine* lines, uint32_t numLines, uint32_t beginLine, float radius,
								V2& result, OrcaLine* projLines ) noexcept {
		float distance = 0.0f;
		for ( uint32_t i = beginLine; i < numLines; ++i ) {
			if ( detail::det2( lines[i].direction, lines[i].point - result ) > distance ) {
				uint32_t projCount = 0u;
				for ( uint32_t j = 0u; j < i; ++j ) {
					OrcaLine line{};
					const float determinant = detail::det2( lines[i].direction, lines[j].direction );
					if ( std::fabs( determinant ) <= 1e-6f ) {
						if ( detail::dot2( lines[i].direction, lines[j].direction ) > 0.0f ) {
							continue;
						}
						line.point = ( lines[i].point + lines[j].point ) * 0.5f;
					} else {
						const float s =
							detail::det2( lines[j].direction, lines[i].point - lines[j].point ) / determinant;
						line.point = lines[i].point + lines[i].direction * s;
					}
					line.direction = detail::safeNorm2( lines[j].direction - lines[i].direction );
					projLines[projCount++] = line;
				}
				const V2 tempResult = result;
				const V2 dirOpt{ -lines[i].direction.y, lines[i].direction.x };
				if ( linearProgram2( projLines, projCount, radius, dirOpt, true, result ) < projCount ) {
					result = tempResult;
				}
				distance = detail::det2( lines[i].direction, lines[i].point - result );
			}
		}
	}

	[[nodiscard]] bool hashAgentsRange( size_t start, size_t end ) noexcept {
		bool localPanic = false;
		const float invCell = invCellSize_;
		const uint32_t mask = bucketMask_;
		for ( size_t idx = start; idx < end; ++idx ) {
			const uint32_t i = static_cast<uint32_t>( idx );
			const uint32_t fl = flags_[i];
			if ( ( fl & kAgentFlagActive ) == 0u ) {
				agentHash_[i] = kInvalidSlot;
				continue;
			}
			if ( panic_[i] > 0.0f ) {
				localPanic = true;
			}
			const bool is3D = ( ( fl & kAgentFlag3D ) != 0u ) ||
							  ( unpackCrowdMode( modeGroup_[i] ) == CrowdMode::Boids3D );
			const int32_t cx = detail::fastFloorCell( posX_[i], invCell );
			const int32_t cy = detail::fastFloorCell( posY_[i], invCell );
			const int32_t cz = is3D ? detail::fastFloorCell( posZ_[i], invCell ) : 0;
			agentCellX_[i] = cx;
			agentCellY_[i] = cy;
			agentCellZ_[i] = cz;
			agentHash_[i] = detail::hashCell3D( cx, cy, cz, mask );
		}
		return localPanic;
	}

	void buildBucketsSerial() noexcept {
		std::memset( cellCount_.data(), 0, static_cast<size_t>( bucketCount_ ) * sizeof( uint32_t ) );
		const uint32_t n = agentCount_;
		const uint32_t* hashes = agentHash_.data();
		uint32_t* counts = cellCount_.data();
		for ( uint32_t i = 0u; i < n; ++i ) {
			const uint32_t b = hashes[i];
			if ( b != kInvalidSlot ) {
				++counts[b];
			}
		}

		uint32_t running = 0u;
		uint32_t* starts = cellStart_.data();
		uint32_t* cursors = cellWriteCursor_.data();
		for ( uint32_t b = 0u; b < bucketCount_; ++b ) {
			starts[b] = running;
			cursors[b] = running;
			running += counts[b];
		}
		starts[bucketCount_] = running;
		activeCount_ = running;

		// Scatter in deterministic ascending agentIdx order (guarantees exact 1T == NT bucket ordering).
		SortedAgentEntry* entries = sortedEntries_.data();
		for ( uint32_t i = 0u; i < n; ++i ) {
			const uint32_t b = hashes[i];
			if ( b != kInvalidSlot ) {
				entries[cursors[b]++].agentIdx = i;
			}
		}
	}

	void fillSortedEntriesRange( size_t start, size_t end ) noexcept {
		SortedAgentEntry* entries = sortedEntries_.data();
		for ( size_t dst = start; dst < end; ++dst ) {
			SortedAgentEntry& e = entries[dst];
			const uint32_t i = e.agentIdx;
			e.cellX = agentCellX_[i];
			e.cellY = agentCellY_[i];
			e.cellZ = agentCellZ_[i];
			e.posX = posX_[i];
			e.posY = posY_[i];
			e.velX = velX_[i];
			e.velY = velY_[i];
			e.radius = radius_[i];
			e.invMass = invMass_[i];
			e.panic = panic_[i];
			e.posZ = posZ_[i];
			e.velZ = velZ_[i];
			e.flags = flags_[i];
			e.modeGroup = modeGroup_[i];
			e.pad = 0u;
		}
	}

	void refreshSortedPositionsRange( size_t start, size_t end ) noexcept {
		SortedAgentEntry* entries = sortedEntries_.data();
		for ( size_t dst = start; dst < end; ++dst ) {
			SortedAgentEntry& e = entries[dst];
			const uint32_t i = e.agentIdx;
			e.posX = posX_[i];
			e.posY = posY_[i];
		}
	}

	[[nodiscard]] bool integrateRange( size_t start, size_t end, float safeDt, float headingBlend ) noexcept {
		constexpr float kMinHeadingSpeedSq = 1e-2f;
		bool localCrossed = false;
		for ( size_t idx = start; idx < end; ++idx ) {
			const uint32_t i = static_cast<uint32_t>( idx );
			if ( ( flags_[i] & kAgentFlagActive ) == 0u ) {
				continue;
			}
			velX_[i] = newVelX_[i];
			velY_[i] = newVelY_[i];
			velZ_[i] = newVelZ_[i];
			posX_[i] = detail::finiteOr( posX_[i] + velX_[i] * safeDt, posX_[i] );
			posY_[i] = detail::finiteOr( posY_[i] + velY_[i] * safeDt, posY_[i] );
			const bool is3D = ( flags_[i] & kAgentFlag3D ) != 0u;
			if ( is3D ) {
				posZ_[i] = detail::finiteOr( posZ_[i] + velZ_[i] * safeDt, posZ_[i] );
			}
			if ( !localCrossed && !is3D && unpackCrowdMode( modeGroup_[i] ) != CrowdMode::Boids3D ) {
				const int32_t ncx = detail::fastFloorCell( posX_[i], invCellSize_ );
				const int32_t ncy = detail::fastFloorCell( posY_[i], invCellSize_ );
				if ( ncx != agentCellX_[i] || ncy != agentCellY_[i] ) {
					localCrossed = true;
				}
			}
			panic_[i] = nextPanic_[i];
			if ( panic_[i] >= cfg_.panicFleeThreshold ) {
				flags_[i] |= kAgentFlagPanicking;
			} else {
				flags_[i] &= ~kAgentFlagPanicking;
			}
			const float sp2 = velX_[i] * velX_[i] + velY_[i] * velY_[i];
			if ( sp2 > kMinHeadingSpeedSq ) {
				const float inv = 1.0f / std::sqrt( sp2 );
				const float tx = velX_[i] * inv;
				const float ty = velY_[i] * inv;
				const float hx = headingX_[i];
				const float hy = headingY_[i];
				const float dot = hx * tx + hy * ty;
				float bx = hx + ( tx - hx ) * headingBlend;
				float by = hy + ( ty - hy ) * headingBlend;
				if ( dot <= -0.9995f ) {
					bx -= hy * ( headingBlend * 0.25f );
					by += hx * ( headingBlend * 0.25f );
				}
				const float bLenSq = bx * bx + by * by;
				if ( std::isfinite( bLenSq ) && bLenSq > 1e-8f ) {
					const float invB = 1.0f / std::sqrt( bLenSq );
					headingX_[i] = bx * invB;
					headingY_[i] = by * invB;
				} else {
					headingX_[i] = tx;
					headingY_[i] = ty;
				}
			}
		}
		return localCrossed;
	}

	[[nodiscard]] bool applyJacobiRange( size_t start, size_t end, bool checkCrossed ) noexcept {
		bool localCrossed = false;
		for ( size_t idx = start; idx < end; ++idx ) {
			const uint32_t i = static_cast<uint32_t>( idx );
			posX_[i] += corrX_[i];
			posY_[i] += corrY_[i];
			if ( checkCrossed && !localCrossed && ( flags_[i] & kAgentFlagActive ) != 0u &&
				 ( flags_[i] & kAgentFlag3D ) == 0u &&
				 unpackCrowdMode( modeGroup_[i] ) != CrowdMode::Boids3D ) {
				if ( detail::fastFloorCell( posX_[i], invCellSize_ ) != agentCellX_[i] ||
					 detail::fastFloorCell( posY_[i], invCellSize_ ) != agentCellY_[i] ) {
					localCrossed = true;
				}
			}
		}
		return localCrossed;
	}

	void fmmHeapSiftUp( uint32_t pos ) noexcept {
		while ( pos > 0u ) {
			const uint32_t parent = ( pos - 1u ) >> 1u;
			if ( contHeapKeys_[parent] <= contHeapKeys_[pos] ) {
				break;
			}
			std::swap( contHeapCells_[parent], contHeapCells_[pos] );
			std::swap( contHeapKeys_[parent], contHeapKeys_[pos] );
			contHeapPos_[contHeapCells_[parent]] = parent;
			contHeapPos_[contHeapCells_[pos]] = pos;
			pos = parent;
		}
	}

	void fmmHeapSiftDown( uint32_t pos, uint32_t heapSize ) noexcept {
		for ( ;; ) {
			const uint32_t left = ( pos << 1u ) + 1u;
			const uint32_t right = left + 1u;
			uint32_t smallest = pos;
			if ( left < heapSize && contHeapKeys_[left] < contHeapKeys_[smallest] ) {
				smallest = left;
			}
			if ( right < heapSize && contHeapKeys_[right] < contHeapKeys_[smallest] ) {
				smallest = right;
			}
			if ( smallest == pos ) {
				break;
			}
			std::swap( contHeapCells_[smallest], contHeapCells_[pos] );
			std::swap( contHeapKeys_[smallest], contHeapKeys_[pos] );
			contHeapPos_[contHeapCells_[smallest]] = smallest;
			contHeapPos_[contHeapCells_[pos]] = pos;
			pos = smallest;
		}
	}

	[[nodiscard]] float continuumSpeedForDensity( float rho, float cruiseSpeed ) const noexcept {
		const float denom = std::max( 1e-4f, cfg_.continuumDensityMax - cfg_.continuumDensityMin );
		const float t = std::clamp( ( rho - cfg_.continuumDensityMin ) / denom, 0.0f, 1.0f );
		return std::max( cfg_.continuumMinSpeedMps,
						 cruiseSpeed * ( 1.0f - t ) + cfg_.continuumMinSpeedMps * t );
	}

	void updateContinuumField() noexcept {
		if ( contGoalCount_ == 0u || contW_ == 0u || contH_ == 0u ) {
			return;
		}
		const uint32_t totalCells = contW_ * contH_;
		std::fill( contDensity_.begin(), contDensity_.end(), 0.0f );

		const float invCellArea = contInvCellSize_ * contInvCellSize_;
		const float maxGx = static_cast<float>( std::min<uint32_t>( contW_, 1000000u ) );
		const float maxGy = static_cast<float>( std::min<uint32_t>( contH_, 1000000u ) );
		for ( uint32_t i = 0u; i < agentCount_; ++i ) {
			if ( ( flags_[i] & kAgentFlagActive ) == 0u ) {
				continue;
			}
			if ( ( flags_[i] & kAgentFlag3D ) != 0u ) {
				continue;
			}
			const float gx = ( posX_[i] - contOriginX_ ) * contInvCellSize_ - 0.5f;
			const float gy = ( posY_[i] - contOriginY_ ) * contInvCellSize_ - 0.5f;
			if ( !std::isfinite( gx ) || !std::isfinite( gy ) || gx < -1.0f || gx >= maxGx || gy < -1.0f ||
				 gy >= maxGy ) {
				continue;
			}
			const int32_t x0 = static_cast<int32_t>( std::floor( gx ) );
			const int32_t y0 = static_cast<int32_t>( std::floor( gy ) );
			const float fx = std::clamp( gx - static_cast<float>( x0 ), 0.0f, 1.0f );
			const float fy = std::clamp( gy - static_cast<float>( y0 ), 0.0f, 1.0f );
			const float w[4] = { ( 1.0f - fx ) * ( 1.0f - fy ), fx * ( 1.0f - fy ), ( 1.0f - fx ) * fy,
								 fx * fy };
			const int32_t cx[4] = { x0, x0 + 1, x0, x0 + 1 };
			const int32_t cy[4] = { y0, y0, y0 + 1, y0 + 1 };
			for ( uint32_t k = 0u; k < 4u; ++k ) {
				if ( cx[k] >= 0 && cx[k] < static_cast<int32_t>( contW_ ) && cy[k] >= 0 &&
					 cy[k] < static_cast<int32_t>( contH_ ) ) {
					contDensity_[static_cast<uint32_t>( cy[k] ) * contW_ + static_cast<uint32_t>( cx[k] )] +=
						w[k] * invCellArea;
				}
			}
		}

		static constexpr float kContinuumRefCruiseMps = 3.0f;
		const float refCruise = kContinuumRefCruiseMps;
		constexpr float kInfPotential = 1.0e30f;
		uint32_t heapSize = 0u;

		for ( uint32_t idx = 0u; idx < totalCells; ++idx ) {
			contFmmState_[idx] = 0u;
			contHeapPos_[idx] = kInvalidSlot;
			if ( contBlocked_[idx] != 0u ) {
				contCost_[idx] = kInfPotential;
				contPotential_[idx] = kInfPotential;
				continue;
			}
			const float rho = contDensity_[idx];
			const float vEff = continuumSpeedForDensity( rho, refCruise );
			contCost_[idx] = ( 1.0f + cfg_.continuumDiscomfortWeight * contDiscomfort_[idx] +
							   cfg_.continuumDensityCostWeight * rho ) /
							 std::max( vEff, cfg_.continuumMinSpeedMps );

			if ( contGoalMask_[idx] != 0u ) {
				contPotential_[idx] = 0.0f;
				contFmmState_[idx] = 1u;
				contHeapCells_[heapSize] = idx;
				contHeapKeys_[heapSize] = 0.0f;
				contHeapPos_[idx] = heapSize;
				fmmHeapSiftUp( heapSize );
				++heapSize;
			} else {
				contPotential_[idx] = kInfPotential;
			}
		}

		while ( heapSize > 0u ) {
			const uint32_t u = contHeapCells_[0];
			contHeapPos_[u] = kInvalidSlot;
			--heapSize;
			if ( heapSize > 0u ) {
				contHeapCells_[0] = contHeapCells_[heapSize];
				contHeapKeys_[0] = contHeapKeys_[heapSize];
				contHeapPos_[contHeapCells_[0]] = 0u;
				fmmHeapSiftDown( 0u, heapSize );
			}
			contFmmState_[u] = 2u;

			const uint32_t ux = u % contW_;
			const uint32_t uy = u / contW_;
			const int32_t dx4[4] = { -1, 1, 0, 0 };
			const int32_t dy4[4] = { 0, 0, -1, 1 };

			for ( uint32_t d = 0u; d < 4u; ++d ) {
				const int32_t nx = static_cast<int32_t>( ux ) + dx4[d];
				const int32_t ny = static_cast<int32_t>( uy ) + dy4[d];
				if ( nx < 0 || nx >= static_cast<int32_t>( contW_ ) || ny < 0 ||
					 ny >= static_cast<int32_t>( contH_ ) ) {
					continue;
				}
				const uint32_t v = static_cast<uint32_t>( ny ) * contW_ + static_cast<uint32_t>( nx );
				if ( contBlocked_[v] != 0u || contFmmState_[v] == 2u ) {
					continue;
				}
				float px = kInfPotential;
				if ( nx > 0 ) {
					px = std::min( px, contPotential_[v - 1u] );
				}
				if ( nx + 1 < static_cast<int32_t>( contW_ ) ) {
					px = std::min( px, contPotential_[v + 1u] );
				}
				float py = kInfPotential;
				if ( ny > 0 ) {
					py = std::min( py, contPotential_[v - contW_] );
				}
				if ( ny + 1 < static_cast<int32_t>( contH_ ) ) {
					py = std::min( py, contPotential_[v + contW_] );
				}
				const float hc = contCellSizeM_ * contCost_[v];
				float cand = kInfPotential;
				if ( px >= kInfPotential * 0.5f ) {
					cand = py + hc;
				} else if ( py >= kInfPotential * 0.5f ) {
					cand = px + hc;
				} else if ( std::fabs( px - py ) >= hc ) {
					cand = std::min( px, py ) + hc;
				} else {
					const float disc = std::max( 0.0f, 2.0f * hc * hc - ( px - py ) * ( px - py ) );
					cand = 0.5f * ( px + py + std::sqrt( disc ) );
				}

				if ( cand < contPotential_[v] ) {
					contPotential_[v] = cand;
					if ( contFmmState_[v] == 0u ) {
						contFmmState_[v] = 1u;
						contHeapCells_[heapSize] = v;
						contHeapKeys_[heapSize] = cand;
						contHeapPos_[v] = heapSize;
						fmmHeapSiftUp( heapSize );
						++heapSize;
					} else {
						const uint32_t pos = contHeapPos_[v];
						if ( pos != kInvalidSlot ) {
							contHeapKeys_[pos] = cand;
							fmmHeapSiftUp( pos );
						}
					}
				}
			}
		}

		for ( uint32_t y = 0u; y < contH_; ++y ) {
			for ( uint32_t x = 0u; x < contW_; ++x ) {
				const uint32_t idx = y * contW_ + x;
				if ( contBlocked_[idx] != 0u || contPotential_[idx] >= kInfPotential * 0.5f ||
					 contGoalMask_[idx] != 0u ) {
					contFlowX_[idx] = 0.0f;
					contFlowY_[idx] = 0.0f;
					continue;
				}
				const float pC = contPotential_[idx];
				const float pL = ( x > 0u ) ? contPotential_[idx - 1u] : pC;
				const float pR = ( x + 1u < contW_ ) ? contPotential_[idx + 1u] : pC;
				const float pD = ( y > 0u ) ? contPotential_[idx - contW_] : pC;
				const float pU = ( y + 1u < contH_ ) ? contPotential_[idx + contW_] : pC;

				float gx = 0.0f;
				if ( pL < pC || pR < pC ) {
					gx = ( pL <= pR ) ? ( pC - pL ) : ( pR - pC );
				}
				float gy = 0.0f;
				if ( pD < pC || pU < pC ) {
					gy = ( pD <= pU ) ? ( pC - pD ) : ( pU - pC );
				}
				const V2 dir = detail::safeNorm2( V2{ -gx, -gy }, V2{ 0.0f, 0.0f } );
				const float vEff = continuumSpeedForDensity( contDensity_[idx], refCruise );
				contFlowX_[idx] = dir.x * vEff;
				contFlowY_[idx] = dir.y * vEff;
			}
		}
	}

	[[nodiscard]] V2 sampleContinuumVelocity( float px, float py, float agentMaxSpeed ) const noexcept {
		if ( contGoalCount_ == 0u || contW_ == 0u || contH_ == 0u ) {
			return V2{ 0.0f, 0.0f };
		}
		const float maxX = static_cast<float>( contW_ - 1u );
		const float maxY = static_cast<float>( contH_ - 1u );
		const float rawGx = ( detail::finiteOr( px, contOriginX_ ) - contOriginX_ ) * contInvCellSize_ - 0.5f;
		const float rawGy = ( detail::finiteOr( py, contOriginY_ ) - contOriginY_ ) * contInvCellSize_ - 0.5f;
		const float gx = std::clamp( detail::finiteOr( rawGx, 0.0f ), 0.0f, maxX );
		const float gy = std::clamp( detail::finiteOr( rawGy, 0.0f ), 0.0f, maxY );
		const uint32_t x0 = static_cast<uint32_t>( gx );
		const uint32_t y0 = static_cast<uint32_t>( gy );
		const uint32_t x1 = std::min( x0 + 1u, contW_ - 1u );
		const uint32_t y1 = std::min( y0 + 1u, contH_ - 1u );
		const float fx = gx - static_cast<float>( x0 );
		const float fy = gy - static_cast<float>( y0 );

		const uint32_t i00 = y0 * contW_ + x0;
		const uint32_t i10 = y0 * contW_ + x1;
		const uint32_t i01 = y1 * contW_ + x0;
		const uint32_t i11 = y1 * contW_ + x1;
		const float vx = ( 1.0f - fx ) * ( 1.0f - fy ) * contFlowX_[i00] +
						 fx * ( 1.0f - fy ) * contFlowX_[i10] + ( 1.0f - fx ) * fy * contFlowX_[i01] +
						 fx * fy * contFlowX_[i11];
		const float vy = ( 1.0f - fx ) * ( 1.0f - fy ) * contFlowY_[i00] +
						 fx * ( 1.0f - fy ) * contFlowY_[i10] + ( 1.0f - fx ) * fy * contFlowY_[i01] +
						 fx * fy * contFlowY_[i11];
		constexpr float kContinuumRefCruiseMps = 3.0f;
		const float speedScale = ( agentMaxSpeed > 0.0f ) ? ( agentMaxSpeed / kContinuumRefCruiseMps ) : 0.0f;
		V2 out{ vx * speedScale, vy * speedScale };
		const float l2 = detail::lenSq2( out );
		if ( l2 > agentMaxSpeed * agentMaxSpeed && l2 > 1e-8f ) {
			const float s = agentMaxSpeed / std::sqrt( l2 );
			out = V2{ out.x * s, out.y * s };
		}
		return out;
	}

	void computePredatorFlee( V3 pos, bool is3D, V3& outFleeAccel, float& outPanicImpulse ) const noexcept {
		outFleeAccel = V3{ 0.0f, 0.0f, 0.0f };
		outPanicImpulse = 0.0f;
		for ( uint32_t p = 0u; p < predatorCount_; ++p ) {
			const float rad =
				( predators_[p].radiusM > 0.0f ) ? predators_[p].radiusM : cfg_.predatorScatterRadiusM;
			const float str =
				( predators_[p].strength > 0.0f ) ? predators_[p].strength : cfg_.predatorScatterStrength;
			const float dx = pos.x - predators_[p].posM.x;
			const float dy = pos.y - predators_[p].posM.y;
			const float dz = is3D ? ( pos.z - predators_[p].posM.z ) : 0.0f;
			const float d2 = dx * dx + dy * dy + dz * dz;
			if ( d2 >= rad * rad ) {
				continue;
			}
			const float d = std::sqrt( std::max( d2, 1e-8f ) );
			const float falloff = 1.0f - ( d / rad );
			const V3 away = detail::safeNorm3( V3{ dx, dy, dz }, V3{ 1.0f, 0.0f, 0.0f } );
			outFleeAccel.x += away.x * ( str * falloff );
			outFleeAccel.y += away.y * ( str * falloff );
			outFleeAccel.z += is3D ? ( away.z * ( str * falloff ) ) : 0.0f;
			outPanicImpulse = std::max( outPanicImpulse, falloff );
		}
	}

	void solveAgent( uint32_t i, float dtSec, WorkerScratch* ws ) noexcept {
		if ( ( flags_[i] & kAgentFlagActive ) == 0u ) {
			newVelX_[i] = 0.0f;
			newVelY_[i] = 0.0f;
			newVelZ_[i] = 0.0f;
			nextPanic_[i] = 0.0f;
			return;
		}
		if ( ( flags_[i] & kAgentFlagKinematic ) != 0u ) {
			newVelX_[i] = velX_[i];
			newVelY_[i] = velY_[i];
			newVelZ_[i] = velZ_[i];
			nextPanic_[i] = panic_[i];
			return;
		}

		const CrowdMode mode = unpackCrowdMode( modeGroup_[i] );
		const bool is3D = ( mode == CrowdMode::Boids3D ) || ( ( flags_[i] & kAgentFlag3D ) != 0u );
		const float px = posX_[i];
		const float py = posY_[i];
		const float pz = posZ_[i];
		const float vx = velX_[i];
		const float vy = velY_[i];
		const float vz = velZ_[i];
		const float myPanic = panic_[i];
		const float myMaxSpeed = maxSpeed_[i];
		const float myMaxAccel = maxAccel_[i];
		const float myRad = radius_[i];
		const float myInvMass = invMass_[i];

		V3 predFlee{ 0.0f, 0.0f, 0.0f };
		float predPanic = 0.0f;
		if ( predatorCount_ > 0u && ( flags_[i] & kAgentFlagPredator ) == 0u ) {
			computePredatorFlee( V3{ px, py, pz }, is3D, predFlee, predPanic );
		}

		const int32_t cx = agentCellX_[i];
		const int32_t cy = agentCellY_[i];
		const int32_t cz = agentCellZ_[i];
		const float panicRadSq = cfg_.panicContagionRadiusM * cfg_.panicContagionRadiusM;
		const float invPanicRad = 1.0f / cfg_.panicContagionRadiusM;
		const float panicRateDt = cfg_.panicContagionRate * dtSec;
		const SortedAgentEntry* entries = sortedEntries_.data();
		const uint32_t* starts = cellStart_.data();
		float panicGain = 0.0f;
		V3 panicFleeDir{ 0.0f, 0.0f, 0.0f };

		if ( mode == CrowdMode::Boids3D ) {
			const uint32_t myFlock = unpackCrowdFlock( modeGroup_[i] );
			const float nRad = std::max( neighborDist_[i], cfg_.boidsNeighborRadiusM );
			const float nRadSq = nRad * nRad;
			const float sRadSq = cfg_.boidsSeparationRadiusM * cfg_.boidsSeparationRadiusM;
			const float searchRad = std::max( nRad, cfg_.panicContagionRadiusM );
			const int32_t cellSpan =
				std::clamp( static_cast<int32_t>( std::ceil( searchRad * invCellSize_ ) ), 1, 3 );
			const float predScatterRadSq = cfg_.predatorScatterRadiusM * cfg_.predatorScatterRadiusM;
			const float invPredScatterRad = 1.0f / cfg_.predatorScatterRadiusM;

			V3 sepAcc{ 0.0f, 0.0f, 0.0f };
			V3 alignSum{ 0.0f, 0.0f, 0.0f };
			V3 cohSum{ 0.0f, 0.0f, 0.0f };
			uint32_t flockNeighbors = 0u;
			uint32_t visited = 0u;

			// Expanding Chebyshev ring order: ring 0 (self cell) -> ring 1 (26 adjacent cells) -> outer rings.
			// Never abort rings 0..1 so immediate colliding flockmates, predators, and panic are never dropped.
			for ( int32_t ring = 0; ring <= cellSpan; ++ring ) {
				const bool enforceCap = ( ring >= 2 );
				if ( enforceCap && visited >= cfg_.crowdMaxGatherCandidates ) {
					break;
				}
				for ( int32_t dz = -ring; dz <= ring; ++dz ) {
					if ( enforceCap && visited >= cfg_.crowdMaxGatherCandidates ) {
						break;
					}
					const bool dzOnShell = ( dz == -ring || dz == ring );
					for ( int32_t dy = -ring; dy <= ring; ++dy ) {
						if ( enforceCap && visited >= cfg_.crowdMaxGatherCandidates ) {
							break;
						}
						const bool dyOnShell = ( dy == -ring || dy == ring );
						const int32_t dxStep = ( dzOnShell || dyOnShell || ring == 0 ) ? 1 : ( 2 * ring );
						for ( int32_t dx = -ring; dx <= ring; dx += dxStep ) {
							if ( enforceCap && visited >= cfg_.crowdMaxGatherCandidates ) {
								break;
							}
							const int32_t ncx = cx + dx;
							const int32_t ncy = cy + dy;
							const int32_t ncz = cz + dz;
							const uint32_t b = detail::hashCell3D( ncx, ncy, ncz, bucketMask_ );
							const uint32_t beg = starts[b];
							const uint32_t end = starts[b + 1u];
							for ( uint32_t k = beg; k < end; ++k ) {
								if ( enforceCap && visited >= cfg_.crowdMaxGatherCandidates ) {
									break;
								}
								const SortedAgentEntry& e = entries[k];
								if ( e.cellX != ncx || e.cellY != ncy || e.cellZ != ncz ) {
									continue;
								}
								if ( e.agentIdx == i ) {
									continue;
								}
								const float rx = px - e.posX;
								const float ry = py - e.posY;
								const float rz = pz - e.posZ;
								const float d2 = rx * rx + ry * ry + rz * rz;
								if ( d2 <= 1e-8f ) {
									continue;
								}
								if ( ( e.flags & kAgentFlagPredator ) != 0u &&
									 ( flags_[i] & kAgentFlagPredator ) == 0u && d2 < predScatterRadSq ) {
									const float d = std::sqrt( d2 );
									const float falloff = 1.0f - ( d * invPredScatterRad );
									const float s = cfg_.predatorScatterStrength * falloff / d;
									predFlee.x += rx * s;
									predFlee.y += ry * s;
									predFlee.z += rz * s;
									predPanic = std::max( predPanic, falloff );
								}
								if ( anyPanicActive_ && d2 < panicRadSq && e.panic > myPanic ) {
									const float d = std::sqrt( d2 );
									const float w = ( e.panic - myPanic ) * ( 1.0f - d * invPanicRad );
									panicGain += panicRateDt * w;
									const float wOverD = w / d;
									panicFleeDir.x += rx * wOverD;
									panicFleeDir.y += ry * wOverD;
									panicFleeDir.z += rz * wOverD;
								}
								if ( d2 < nRadSq ) {
									++visited;
									if ( d2 < sRadSq ) {
										const float invD2 = 1.0f / std::max( d2, 0.01f );
										sepAcc.x += rx * invD2;
										sepAcc.y += ry * invD2;
										sepAcc.z += rz * invD2;
									}
									if ( unpackCrowdFlock( e.modeGroup ) == myFlock &&
										 ( e.flags & kAgentFlagPredator ) == 0u ) {
										alignSum.x += e.velX;
										alignSum.y += e.velY;
										alignSum.z += e.velZ;
										cohSum.x += e.posX;
										cohSum.y += e.posY;
										cohSum.z += e.posZ;
										++flockNeighbors;
									}
								}
							}
						}
					}
				}
			}

			float updatedPanic = std::clamp(
				std::max( myPanic + panicGain - cfg_.panicDecayRate * dtSec, predPanic ), 0.0f, 1.0f );
			nextPanic_[i] = updatedPanic;

			V3 steer{ sepAcc.x * cfg_.boidsSeparationWeight, sepAcc.y * cfg_.boidsSeparationWeight,
					  sepAcc.z * cfg_.boidsSeparationWeight };
			if ( flockNeighbors > 0u ) {
				const float invN = 1.0f / static_cast<float>( flockNeighbors );
				const V3 avgVel{ alignSum.x * invN, alignSum.y * invN, alignSum.z * invN };
				const V3 com{ cohSum.x * invN - px, cohSum.y * invN - py, cohSum.z * invN - pz };
				steer.x += ( avgVel.x - vx ) * cfg_.boidsAlignmentWeight + com.x * cfg_.boidsCohesionWeight;
				steer.y += ( avgVel.y - vy ) * cfg_.boidsAlignmentWeight + com.y * cfg_.boidsCohesionWeight;
				steer.z += ( avgVel.z - vz ) * cfg_.boidsAlignmentWeight + com.z * cfg_.boidsCohesionWeight;
			}
			steer.x += ( prefVelX_[i] - vx ) * cfg_.boidsGoalWeight + predFlee.x;
			steer.y += ( prefVelY_[i] - vy ) * cfg_.boidsGoalWeight + predFlee.y;
			steer.z += ( prefVelZ_[i] - vz ) * cfg_.boidsGoalWeight + predFlee.z;

			if ( updatedPanic > cfg_.panicFleeThreshold && detail::lenSq3( panicFleeDir ) > 1e-6f ) {
				const V3 pf = detail::safeNorm3( panicFleeDir );
				const float boost = myMaxAccel * 0.5f * updatedPanic;
				steer.x += pf.x * boost;
				steer.y += pf.y * boost;
				steer.z += pf.z * boost;
			}

			const float s2 = detail::lenSq3( steer );
			if ( s2 > myMaxAccel * myMaxAccel && s2 > 1e-8f ) {
				const float inv = myMaxAccel / std::sqrt( s2 );
				steer = V3{ steer.x * inv, steer.y * inv, steer.z * inv };
			}
			V3 nv{ vx + steer.x * dtSec, vy + steer.y * dtSec, vz + steer.z * dtSec };
			const float effMax = myMaxSpeed * ( 1.0f + updatedPanic * cfg_.panicSpeedBoostScale );
			const float nv2 = detail::lenSq3( nv );
			if ( nv2 > effMax * effMax && nv2 > 1e-8f ) {
				const float sc = effMax / std::sqrt( nv2 );
				nv = V3{ nv.x * sc, nv.y * sc, nv.z * sc };
			} else if ( nv2 > 1e-8f && nv2 < cfg_.boidsMinSpeedMps * cfg_.boidsMinSpeedMps &&
						effMax >= cfg_.boidsMinSpeedMps ) {
				const float sc = cfg_.boidsMinSpeedMps / std::sqrt( nv2 );
				nv = V3{ nv.x * sc, nv.y * sc, nv.z * sc };
			}
			nv = detail::clampFiniteV3( nv );
			newVelX_[i] = nv.x;
			newVelY_[i] = nv.y;
			newVelZ_[i] = nv.z;
			return;
		}

		// 2D Crowd modes: Orca, Continuum, HybridOrcaContinuum.
		V2 pref2{ prefVelX_[i], prefVelY_[i] };
		if ( ( mode == CrowdMode::Continuum || mode == CrowdMode::HybridOrcaContinuum ) &&
			 contGoalCount_ > 0u ) {
			const V2 contV = sampleContinuumVelocity( px, py, myMaxSpeed );
			if ( mode == CrowdMode::Continuum || detail::lenSq2( pref2 ) <= 1e-6f ) {
				pref2 = contV;
			} else {
				const float b = cfg_.continuumBlendWeight;
				pref2 = V2{ pref2.x * ( 1.0f - b ) + contV.x * b, pref2.y * ( 1.0f - b ) + contV.y * b };
			}
		}

		// Gather closest 2D neighbors via single-cache-line spatial hash + optional panic contagion.
		// Stack arrays are uninitialized (zero memset overhead per agent; only 0..count-1 are read).
		std::array<NeighCand, kMaxOrcaLocalLines> stackNeighbors;
		std::array<OrcaLine, kMaxOrcaLocalLines> stackLines;
		std::array<OrcaLine, kMaxOrcaLocalLines> stackProj;
		const uint32_t maxN = cfg_.crowdMaxNeighbors;
		const bool useStack = ( maxN <= kMaxOrcaLocalLines ) || ( ws == nullptr );
		NeighCand* neighBuf = useStack ? stackNeighbors.data() : ws->neighbors.data();
		OrcaLine* lineBuf = useStack ? stackLines.data() : ws->lines.data();
		OrcaLine* projBuf = useStack ? stackProj.data() : ws->projLines.data();
		const uint32_t neighCap = useStack ? std::min( maxN, kMaxOrcaLocalLines ) : maxN;

		uint32_t neighCount = 0u;
		const float myNeighborDist = neighborDist_[i];
		float worstDistSq = myNeighborDist * myNeighborDist;
		const bool checkPanic = anyPanicActive_;
		const bool wantOrca = ( mode != CrowdMode::Continuum );
		const float searchRad = checkPanic ? std::max( myNeighborDist, cfg_.panicContagionRadiusM ) : myNeighborDist;
		const float searchRadSq = searchRad * searchRad;
		const int32_t cellSpan =
			std::clamp( static_cast<int32_t>( std::ceil( searchRad * invCellSize_ ) ), 1, 3 );
		const uint32_t maxGather = cfg_.crowdMaxGatherCandidates;
		uint32_t gathered = 0u;

		// Expanding Chebyshev ring order: ring 0 (self cell) -> ring 1 (8 adjacent cells) -> outer rings.
		// Rings 0..1 are never aborted so immediate colliding agents and adjacent panic are never dropped.
		const float cellSizeM = std::max( 0.25f, cfg_.crowdSpatialCellSizeM );
		for ( int32_t ring = 0; ring <= cellSpan; ++ring ) {
			const bool enforceCap = ( ring >= 2 );
			if ( enforceCap && gathered >= maxGather ) {
				break;
			}
			if ( ring >= 2 && !checkPanic && wantOrca && neighCount == neighCap ) {
				const float minRingDist = static_cast<float>( ring - 1 ) * cellSizeM;
				if ( minRingDist * minRingDist >= worstDistSq ) {
					break;
				}
			}
			for ( int32_t dy = -ring; dy <= ring; ++dy ) {
				if ( enforceCap && gathered >= maxGather ) {
					break;
				}
				const int32_t dxStep = ( dy == -ring || dy == ring || ring == 0 ) ? 1 : ( 2 * ring );
				const int32_t ncy = cy + dy;
				for ( int32_t dx = -ring; dx <= ring; dx += dxStep ) {
					if ( enforceCap && gathered >= maxGather ) {
						break;
					}
					const int32_t ncx = cx + dx;
					const uint32_t b = detail::hashCell3D( ncx, ncy, 0, bucketMask_ );
					const uint32_t beg = starts[b];
					const uint32_t end = starts[b + 1u];
					for ( uint32_t k = beg; k < end; ++k ) {
						if ( enforceCap && gathered >= maxGather ) {
							break;
						}
						const SortedAgentEntry& e = entries[k];
						if ( e.cellX != ncx || e.cellY != ncy || e.cellZ != 0 ) {
							continue;
						}
						const uint32_t j = e.agentIdx;
						if ( j == i ) {
							continue;
						}
						const float rx = e.posX - px;
						const float ry = e.posY - py;
						const float d2 = rx * rx + ry * ry;
						if ( !checkPanic ) {
							if ( !wantOrca || d2 >= worstDistSq ) {
								continue;
							}
						} else {
							if ( d2 >= searchRadSq ) {
								continue;
							}
							if ( d2 < panicRadSq && e.panic > myPanic && d2 > 1e-8f ) {
								const float d = std::sqrt( d2 );
								const float w = ( e.panic - myPanic ) * ( 1.0f - d * invPanicRad );
								panicGain += panicRateDt * w;
								const float wOverD = w / d;
								panicFleeDir.x -= rx * wOverD;
								panicFleeDir.y -= ry * wOverD;
							}
							if ( !wantOrca || d2 >= worstDistSq ) {
								continue;
							}
						}
						++gathered;
						if ( neighCount < neighCap ) {
							neighBuf[neighCount++] = NeighCand{ d2, k, j };
							if ( neighCount == neighCap ) {
								uint32_t maxIdx = 0u;
								for ( uint32_t m = 1u; m < neighCount; ++m ) {
									if ( neighBuf[m].distSq > neighBuf[maxIdx].distSq ) {
										maxIdx = m;
									}
								}
								std::swap( neighBuf[maxIdx], neighBuf[neighCount - 1u] );
								worstDistSq = neighBuf[neighCount - 1u].distSq;
							}
						} else {
							neighBuf[neighCount - 1u] = NeighCand{ d2, k, j };
							uint32_t maxIdx = 0u;
							for ( uint32_t m = 1u; m < neighCount; ++m ) {
								if ( neighBuf[m].distSq > neighBuf[maxIdx].distSq ) {
									maxIdx = m;
								}
							}
							std::swap( neighBuf[maxIdx], neighBuf[neighCount - 1u] );
							worstDistSq = neighBuf[neighCount - 1u].distSq;
						}
					}
				}
			}
		}

		const float updatedPanic =
			std::clamp( std::max( myPanic + panicGain - cfg_.panicDecayRate * dtSec, predPanic ), 0.0f, 1.0f );
		nextPanic_[i] = updatedPanic;

		const float effMaxSpeed = myMaxSpeed * ( 1.0f + updatedPanic * cfg_.panicSpeedBoostScale );
		if ( detail::lenSq2( V2{ predFlee.x, predFlee.y } ) > 1e-6f ) {
			const V2 fleeDir = detail::safeNorm2( V2{ predFlee.x, predFlee.y } );
			pref2 = fleeDir * effMaxSpeed;
		} else if ( updatedPanic > cfg_.panicFleeThreshold &&
					detail::lenSq2( V2{ panicFleeDir.x, panicFleeDir.y } ) > 1e-6f ) {
			const V2 pf = detail::safeNorm2( V2{ panicFleeDir.x, panicFleeDir.y } );
			pref2 =
				V2{ pref2.x * ( 1.0f - updatedPanic * 0.6f ) + pf.x * effMaxSpeed * ( updatedPanic * 0.6f ),
					pref2.y * ( 1.0f - updatedPanic * 0.6f ) + pf.y * effMaxSpeed * ( updatedPanic * 0.6f ) };
		}

		V2 optVel = pref2;
		if ( wantOrca && neighCount > 0u ) {
			const float prefSpeedSq = detail::lenSq2( optVel );
			if ( prefSpeedSq > 1e-6f && cfg_.orcaRightHandBias > 0.0f ) {
				const float prefSpeed = std::sqrt( prefSpeedSq );
				const V2 pNorm = optVel * ( 1.0f / prefSpeed );
				optVel = V2{ optVel.x + pNorm.y * ( cfg_.orcaRightHandBias * prefSpeed ),
							 optVel.y - pNorm.x * ( cfg_.orcaRightHandBias * prefSpeed ) };
			}

			// Sort closest neighbors deterministically for invariant LP construction.
			if ( neighCount <= 16u ) {
				for ( uint32_t a = 1u; a < neighCount; ++a ) {
					const NeighCand key = neighBuf[a];
					uint32_t b = a;
					while ( b > 0u && ( key.distSq < neighBuf[b - 1u].distSq ||
										( key.distSq == neighBuf[b - 1u].distSq &&
										  key.agentIdx < neighBuf[b - 1u].agentIdx ) ) ) {
						neighBuf[b] = neighBuf[b - 1u];
						--b;
					}
					neighBuf[b] = key;
				}
			} else {
				std::sort( neighBuf, neighBuf + neighCount,
						   []( const NeighCand& a, const NeighCand& b ) noexcept {
							   if ( a.distSq != b.distSq ) {
								   return a.distSq < b.distSq;
							   }
							   return a.agentIdx < b.agentIdx;
						   } );
			}

			const float invTau = 1.0f / cfg_.orcaTimeHorizonSec;
			const float invDt = 1.0f / dtSec;
			uint32_t lineCount = 0u;
			const V2 myVel2{ vx, vy };

			for ( uint32_t n = 0u; n < neighCount; ++n ) {
				const SortedAgentEntry& e = entries[neighBuf[n].sortedIdx];
				const V2 relPos{ e.posX - px, e.posY - py };
				const V2 relVel{ vx - e.velX, vy - e.velY };
				const float distSq = detail::lenSq2( relPos );
				const float combRad = ( myRad + e.radius ) * cfg_.orcaSafetyMarginScale;
				const float combRadSq = combRad * combRad;

				OrcaLine line;
				V2 u;

				if ( distSq > combRadSq ) {
					const V2 w = relVel - relPos * invTau;
					const float wLenSq = detail::lenSq2( w );
					const float dotProduct1 = detail::dot2( w, relPos );
					if ( dotProduct1 < 0.0f && dotProduct1 * dotProduct1 > combRadSq * wLenSq ) {
						const float wLen = std::sqrt( std::max( wLenSq, 1e-10f ) );
						const V2 unitW = w * ( 1.0f / wLen );
						line.direction = V2{ unitW.y, -unitW.x };
						u = unitW * ( combRad * invTau - wLen );
					} else {
						const float leg = std::sqrt( std::max( 0.0f, distSq - combRadSq ) );
						const float invDistSq = 1.0f / distSq;
						if ( detail::det2( relPos, w ) > 0.0f ) {
							line.direction =
								V2{ relPos.x * leg - relPos.y * combRad, relPos.x * combRad + relPos.y * leg } *
								invDistSq;
						} else {
							line.direction = V2{ -( relPos.x * leg + relPos.y * combRad ),
												 -( -relPos.x * combRad + relPos.y * leg ) } *
											 invDistSq;
						}
						const float dotProduct2 = detail::dot2( relVel, line.direction );
						u = line.direction * dotProduct2 - relVel;
					}
				} else {
					const V2 w = relVel - relPos * invDt;
					const float wLen = std::sqrt( std::max( detail::lenSq2( w ), 1e-10f ) );
					const V2 unitW = w * ( 1.0f / wLen );
					line.direction = V2{ unitW.y, -unitW.x };
					u = unitW * ( combRad * invDt - wLen );
				}

				const float alpha = massResponsibility( myInvMass, e.invMass );
				line.point = myVel2 + u * alpha;
				lineBuf[lineCount++] = line;
			}

			V2 solvedVel = optVel;
			const uint32_t failLine =
				linearProgram2( lineBuf, lineCount, effMaxSpeed, optVel, false, solvedVel );
			if ( failLine < lineCount ) {
				linearProgram3( lineBuf, lineCount, failLine, effMaxSpeed, solvedVel, projBuf );
			}
			optVel = solvedVel;
		} else {
			const float l2 = detail::lenSq2( optVel );
			if ( l2 > effMaxSpeed * effMaxSpeed && l2 > 1e-8f ) {
				optVel = optVel * ( effMaxSpeed / std::sqrt( l2 ) );
			}
		}

		// Clamp acceleration toward solved ORCA/continuum target velocity.
		V2 dv{ optVel.x - vx, optVel.y - vy };
		const float maxDv = myMaxAccel * dtSec;
		const float dv2 = detail::lenSq2( dv );
		if ( dv2 > maxDv * maxDv && dv2 > 1e-10f ) {
			dv = dv * ( maxDv / std::sqrt( dv2 ) );
		}
		V2 finalVel{ detail::finiteOr( vx + dv.x, 0.0f ), detail::finiteOr( vy + dv.y, 0.0f ) };
		const float fv2 = detail::lenSq2( finalVel );
		if ( fv2 > effMaxSpeed * effMaxSpeed && fv2 > 1e-8f ) {
			finalVel = finalVel * ( effMaxSpeed / std::sqrt( fv2 ) );
		}
		newVelX_[i] = finalVel.x;
		newVelY_[i] = finalVel.y;
		newVelZ_[i] = 0.0f;
	}

	[[nodiscard]] bool computeJacobiSeparation( uint32_t i ) noexcept {
		corrX_[i] = 0.0f;
		corrY_[i] = 0.0f;
		if ( ( flags_[i] & kAgentFlagActive ) == 0u || ( flags_[i] & kAgentFlagKinematic ) != 0u ||
			 ( flags_[i] & kAgentFlag3D ) != 0u || unpackCrowdMode( modeGroup_[i] ) == CrowdMode::Boids3D ) {
			return false;
		}
		const float px = posX_[i];
		const float py = posY_[i];
		const float myRad = radius_[i];
		const float myInvMass = invMass_[i];
		const int32_t cx = agentCellX_[i];
		const int32_t cy = agentCellY_[i];
		const float baseMinDist = myRad + cfg_.orcaSeparationPaddingM;
		const float maxPairDist = baseMinDist + maxAgentRadiusM_;
		const float maxPairDistSq = maxPairDist * maxPairDist;
		const SortedAgentEntry* entries = sortedEntries_.data();
		const uint32_t* starts = cellStart_.data();

		float accX = 0.0f;
		float accY = 0.0f;
		uint32_t hits = 0u;

		const int32_t sepSpan = std::clamp( static_cast<int32_t>( std::ceil( maxPairDist * invCellSize_ ) ), 1, 3 );

		for ( int32_t dy = -sepSpan; dy <= sepSpan; ++dy ) {
			const int32_t ncy = cy + dy;
			for ( int32_t dx = -sepSpan; dx <= sepSpan; ++dx ) {
				const int32_t ncx = cx + dx;
				const uint32_t b = detail::hashCell3D( ncx, ncy, 0, bucketMask_ );
				const uint32_t beg = starts[b];
				const uint32_t end = starts[b + 1u];
				for ( uint32_t k = beg; k < end; ++k ) {
					const SortedAgentEntry& e = entries[k];
					if ( e.cellX != ncx || e.cellY != ncy || e.cellZ != 0 ) {
						continue;
					}
					const uint32_t j = e.agentIdx;
					if ( j == i || ( e.flags & kAgentFlag3D ) != 0u ) {
						continue;
					}
					const float rx = px - e.posX;
					const float ry = py - e.posY;
					const float d2 = rx * rx + ry * ry;
					if ( d2 >= maxPairDistSq ) {
						continue;
					}
					const float minDist = baseMinDist + e.radius;
					if ( d2 < minDist * minDist ) {
						const float d = std::sqrt( d2 );
						float nx = 1.0f;
						float ny = 0.0f;
						if ( d > 1e-6f ) {
							const float invD = 1.0f / d;
							nx = rx * invD;
							ny = ry * invD;
						} else {
							const float ang =
								static_cast<float>( ( i < j ) ? ( i * 31u + j ) : ( j * 31u + i ) ) *
								2.3999632f;
							const float sgn = ( i < j ) ? -1.0f : 1.0f;
							nx = sgn * std::cos( ang );
							ny = sgn * std::sin( ang );
						}
						const float overlap = minDist - d;
						const float alpha = massResponsibility( myInvMass, e.invMass );
						accX += nx * overlap * alpha;
						accY += ny * overlap * alpha;
						++hits;
					}
				}
			}
		}

		if ( hits > 1u ) {
			const float damp = std::min( 1.0f, 1.35f / static_cast<float>( hits ) );
			accX *= damp;
			accY *= damp;
		}
		corrX_[i] = accX;
		corrY_[i] = accY;
		return hits > 0u;
	}

public:
	MassiveCrowdSwarmEngine() noexcept = default;

	void initialize( const CrowdsSwarmsAndMultiModalNavConfig& cfg ) {
		cfg_ = cfg;
		agentCount_ = 0u;
		activeCount_ = 0u;
		predatorCount_ = 0u;
		contGoalCount_ = 0u;
		maxAgentRadiusM_ = 0.35f;

		if ( !cfg_.enabled || !cfg_.enableCrowdEngine ) {
			initialized_ = false;
			return;
		}

		const uint32_t maxA = cfg_.maxCrowdAgents;
		bucketCount_ = cfg_.crowdHashBuckets;
		bucketMask_ = bucketCount_ - 1u;
		invCellSize_ = 1.0f / std::max( 0.25f, cfg_.crowdSpatialCellSizeM );

		posX_.assign( maxA, 0.0f );
		posY_.assign( maxA, 0.0f );
		posZ_.assign( maxA, 0.0f );
		velX_.assign( maxA, 0.0f );
		velY_.assign( maxA, 0.0f );
		velZ_.assign( maxA, 0.0f );
		prefVelX_.assign( maxA, 0.0f );
		prefVelY_.assign( maxA, 0.0f );
		prefVelZ_.assign( maxA, 0.0f );
		newVelX_.assign( maxA, 0.0f );
		newVelY_.assign( maxA, 0.0f );
		newVelZ_.assign( maxA, 0.0f );
		corrX_.assign( maxA, 0.0f );
		corrY_.assign( maxA, 0.0f );
		headingX_.assign( maxA, 1.0f );
		headingY_.assign( maxA, 0.0f );
		radius_.assign( maxA, 0.35f );
		invMass_.assign( maxA, 1.0f / 75.0f );
		maxSpeed_.assign( maxA, 4.0f );
		maxAccel_.assign( maxA, 12.0f );
		neighborDist_.assign( maxA, 4.5f );
		panic_.assign( maxA, 0.0f );
		nextPanic_.assign( maxA, 0.0f );
		flags_.assign( maxA, 0u );
		modeGroup_.assign( maxA, 0u );

		cellCount_.assign( bucketCount_, 0u );
		cellStart_.assign( bucketCount_ + 1u, 0u );
		cellWriteCursor_.assign( bucketCount_, 0u );
		agentHash_.assign( maxA, kInvalidSlot );
		agentCellX_.assign( maxA, 0 );
		agentCellY_.assign( maxA, 0 );
		agentCellZ_.assign( maxA, 0 );
		sortedEntries_.assign( maxA, SortedAgentEntry{} );

		contW_ = cfg_.continuumGridWidth;
		contH_ = cfg_.continuumGridHeight;
		contCellSizeM_ = cfg_.continuumCellSizeM;
		contInvCellSize_ = 1.0f / contCellSizeM_;
		const uint32_t totalCells = contW_ * contH_;
		contDensity_.assign( totalCells, 0.0f );
		contDiscomfort_.assign( totalCells, 0.0f );
		contBlocked_.assign( totalCells, 0u );
		contGoalMask_.assign( totalCells, 0u );
		contCost_.assign( totalCells, 1.0f );
		contPotential_.assign( totalCells, 1.0e30f );
		contFlowX_.assign( totalCells, 0.0f );
		contFlowY_.assign( totalCells, 0.0f );
		contFmmState_.assign( totalCells, 0u );
		contHeapCells_.assign( totalCells, 0u );
		contHeapKeys_.assign( totalCells, 0.0f );
		contHeapPos_.assign( totalCells, kInvalidSlot );

		// Touch AllCoreTeam once during initialize() so steady-state parallel steps do 0 allocations.
		const uint32_t nThreads = std::max<uint32_t>( 1u, engine::core::allCoreTeam().maxThreads() );
		if ( cfg_.crowdMaxNeighbors > kMaxOrcaLocalLines ) {
			workerScratch_.resize( static_cast<size_t>( nThreads ) + 1u );
			for ( auto& ws : workerScratch_ ) {
				ws.reserve( cfg_.crowdMaxNeighbors );
			}
		} else {
			workerScratch_.clear();
		}

		initialized_ = true;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] uint32_t agentCount() const noexcept { return agentCount_; }
	[[nodiscard]] uint32_t activeAgentCount() const noexcept { return activeCount_; }
	[[nodiscard]] uint32_t capacity() const noexcept { return initialized_ ? cfg_.maxCrowdAgents : 0u; }

	[[nodiscard]] size_t allocatedBytes() const noexcept {
		using detail::vectorHeapBytes;
		size_t bytes =
			vectorHeapBytes( posX_ ) + vectorHeapBytes( posY_ ) + vectorHeapBytes( posZ_ ) +
			vectorHeapBytes( velX_ ) + vectorHeapBytes( velY_ ) + vectorHeapBytes( velZ_ ) +
			vectorHeapBytes( prefVelX_ ) + vectorHeapBytes( prefVelY_ ) + vectorHeapBytes( prefVelZ_ ) +
			vectorHeapBytes( newVelX_ ) + vectorHeapBytes( newVelY_ ) + vectorHeapBytes( newVelZ_ ) +
			vectorHeapBytes( corrX_ ) + vectorHeapBytes( corrY_ ) + vectorHeapBytes( headingX_ ) +
			vectorHeapBytes( headingY_ ) + vectorHeapBytes( radius_ ) + vectorHeapBytes( invMass_ ) +
			vectorHeapBytes( maxSpeed_ ) + vectorHeapBytes( maxAccel_ ) + vectorHeapBytes( neighborDist_ ) +
			vectorHeapBytes( panic_ ) + vectorHeapBytes( nextPanic_ ) + vectorHeapBytes( flags_ ) +
			vectorHeapBytes( modeGroup_ ) + vectorHeapBytes( cellCount_ ) + vectorHeapBytes( cellStart_ ) +
			vectorHeapBytes( cellWriteCursor_ ) + vectorHeapBytes( agentHash_ ) +
			vectorHeapBytes( agentCellX_ ) + vectorHeapBytes( agentCellY_ ) + vectorHeapBytes( agentCellZ_ ) +
			vectorHeapBytes( sortedEntries_ ) +
			vectorHeapBytes( contDensity_ ) + vectorHeapBytes( contDiscomfort_ ) +
			vectorHeapBytes( contBlocked_ ) + vectorHeapBytes( contGoalMask_ ) + vectorHeapBytes( contCost_ ) +
			vectorHeapBytes( contPotential_ ) + vectorHeapBytes( contFlowX_ ) + vectorHeapBytes( contFlowY_ ) +
			vectorHeapBytes( contFmmState_ ) + vectorHeapBytes( contHeapCells_ ) +
			vectorHeapBytes( contHeapKeys_ ) + vectorHeapBytes( contHeapPos_ ) +
			vectorHeapBytes( workerScratch_ );
		for ( const auto& ws : workerScratch_ ) {
			bytes += vectorHeapBytes( ws.neighbors ) + vectorHeapBytes( ws.lines ) +
					 vectorHeapBytes( ws.projLines );
		}
		return bytes;
	}

	void clearAgents() noexcept {
		agentCount_ = 0u;
		activeCount_ = 0u;
		predatorCount_ = 0u;
	}

	[[nodiscard]] uint32_t addAgent( const CrowdAgentSpawnDesc& d ) noexcept {
		if ( !initialized_ || agentCount_ >= cfg_.maxCrowdAgents ) {
			return kInvalidSlot;
		}
		const uint32_t i = agentCount_++;
		const V3 p = detail::clampFiniteV3( d.posM );
		const V3 v = detail::clampFiniteV3( d.velMps );
		const V3 pv = detail::clampFiniteV3( d.prefVelMps );
		const float rad = std::max( 0.05f, detail::finiteOr( d.radiusM, 0.35f ) );
		const float mass = std::max( 0.0f, detail::finiteOr( d.massKg, 75.0f ) );

		posX_[i] = p.x;
		posY_[i] = p.y;
		posZ_[i] = p.z;
		velX_[i] = v.x;
		velY_[i] = v.y;
		velZ_[i] = v.z;
		prefVelX_[i] = pv.x;
		prefVelY_[i] = pv.y;
		prefVelZ_[i] = pv.z;
		newVelX_[i] = v.x;
		newVelY_[i] = v.y;
		newVelZ_[i] = v.z;
		corrX_[i] = 0.0f;
		corrY_[i] = 0.0f;
		const V2 h = detail::safeNorm2( V2{ v.x, v.y }, V2{ 1.0f, 0.0f } );
		headingX_[i] = h.x;
		headingY_[i] = h.y;
		radius_[i] = rad;
		invMass_[i] = ( ( d.flags & kAgentFlagKinematic ) != 0u || mass <= 1e-4f ) ? 0.0f : ( 1.0f / mass );
		maxSpeed_[i] = std::max( 0.0f, detail::finiteOr( d.maxSpeedMps, 4.0f ) );
		maxAccel_[i] = std::max( 0.1f, detail::finiteOr( d.maxAccelMps2, 12.0f ) );
		neighborDist_[i] = std::max( rad * 2.0f, detail::finiteOr( d.neighborDistM, 4.5f ) );
		panic_[i] = detail::clamp01( d.panic01 );
		nextPanic_[i] = panic_[i];
		flags_[i] = d.flags | ( ( d.mode == CrowdMode::Boids3D ) ? kAgentFlag3D : 0u );
		modeGroup_[i] = packCrowdModeGroup( d.mode, d.groupId, d.flockId );
		maxAgentRadiusM_ = std::max( maxAgentRadiusM_, rad );
		return i;
	}

	void setPreferredVelocity( uint32_t slot, V3 prefVel ) noexcept {
		if ( slot < agentCount_ ) {
			const V3 pv = detail::clampFiniteV3( prefVel );
			prefVelX_[slot] = pv.x;
			prefVelY_[slot] = pv.y;
			prefVelZ_[slot] = pv.z;
		}
	}

	void setPanic( uint32_t slot, float panic01 ) noexcept {
		if ( slot < agentCount_ ) {
			panic_[slot] = detail::clamp01( panic01 );
		}
	}

	void setPosition( uint32_t slot, V3 posM ) noexcept {
		if ( slot < agentCount_ ) {
			const V3 p = detail::clampFiniteV3( posM );
			posX_[slot] = p.x;
			posY_[slot] = p.y;
			posZ_[slot] = p.z;
		}
	}

	void clearPredators() noexcept { predatorCount_ = 0u; }

	bool addPredatorStimulus( const PredatorStimulus& stim ) noexcept {
		if ( !initialized_ || predatorCount_ >= kMaxPredatorsPerStep ) {
			return false;
		}
		PredatorStimulus clean = stim;
		clean.posM = detail::clampFiniteV3( stim.posM );
		clean.radiusM = std::max( 0.0f, detail::finiteOr( stim.radiusM, 0.0f ) );
		clean.strength = std::max( 0.0f, detail::finiteOr( stim.strength, 0.0f ) );
		predators_[predatorCount_++] = clean;
		return true;
	}

	void setContinuumOrigin( float originXM, float originYM ) noexcept {
		contOriginX_ = detail::finiteOr( originXM, 0.0f );
		contOriginY_ = detail::finiteOr( originYM, 0.0f );
	}

	void clearContinuumField() noexcept {
		if ( !initialized_ ) {
			return;
		}
		std::fill( contDiscomfort_.begin(), contDiscomfort_.end(), 0.0f );
		std::fill( contBlocked_.begin(), contBlocked_.end(), 0u );
		std::fill( contGoalMask_.begin(), contGoalMask_.end(), 0u );
		contGoalCount_ = 0u;
	}

	void setContinuumGoalCell( uint32_t cx, uint32_t cy, bool isGoal = true ) noexcept {
		if ( !initialized_ || cx >= contW_ || cy >= contH_ ) {
			return;
		}
		const uint32_t idx = cy * contW_ + cx;
		const uint8_t nv = isGoal ? 1u : 0u;
		if ( contGoalMask_[idx] != nv ) {
			contGoalMask_[idx] = nv;
			if ( isGoal ) {
				++contGoalCount_;
			} else if ( contGoalCount_ > 0u ) {
				--contGoalCount_;
			}
		}
	}

	void setContinuumDiscomfort( uint32_t cx, uint32_t cy, float discomfort ) noexcept {
		if ( !initialized_ || cx >= contW_ || cy >= contH_ ) {
			return;
		}
		contDiscomfort_[cy * contW_ + cx] = std::max( 0.0f, detail::finiteOr( discomfort, 0.0f ) );
	}

	void setContinuumBlocked( uint32_t cx, uint32_t cy, bool blocked ) noexcept {
		if ( !initialized_ || cx >= contW_ || cy >= contH_ ) {
			return;
		}
		contBlocked_[cy * contW_ + cx] = blocked ? 1u : 0u;
	}

	[[nodiscard]] float continuumPotentialAt( uint32_t cx, uint32_t cy ) const noexcept {
		if ( !initialized_ || cx >= contW_ || cy >= contH_ ) {
			return 1.0e30f;
		}
		return contPotential_[cy * contW_ + cx];
	}

	[[nodiscard]] V2 continuumFlowAt( uint32_t cx, uint32_t cy ) const noexcept {
		if ( !initialized_ || cx >= contW_ || cy >= contH_ ) {
			return V2{ 0.0f, 0.0f };
		}
		const uint32_t idx = cy * contW_ + cx;
		return V2{ contFlowX_[idx], contFlowY_[idx] };
	}

	[[nodiscard]] V3 agentPosition( uint32_t slot ) const noexcept {
		return ( slot < agentCount_ ) ? V3{ posX_[slot], posY_[slot], posZ_[slot] } : V3{ 0.0f, 0.0f, 0.0f };
	}

	[[nodiscard]] V3 agentVelocity( uint32_t slot ) const noexcept {
		return ( slot < agentCount_ ) ? V3{ velX_[slot], velY_[slot], velZ_[slot] } : V3{ 0.0f, 0.0f, 0.0f };
	}

	[[nodiscard]] float agentPanic( uint32_t slot ) const noexcept {
		return ( slot < agentCount_ ) ? panic_[slot] : 0.0f;
	}

	[[nodiscard]] float agentRadius( uint32_t slot ) const noexcept {
		return ( slot < agentCount_ ) ? radius_[slot] : 0.0f;
	}

	[[nodiscard]] uint32_t agentFlags( uint32_t slot ) const noexcept {
		return ( slot < agentCount_ ) ? flags_[slot] : 0u;
	}

	[[nodiscard]] CrowdAgentSnapshotGpu snapshotAgent( uint32_t slot ) const noexcept {
		CrowdAgentSnapshotGpu s{};
		if ( slot >= agentCount_ ) {
			return s;
		}
		s.posX = posX_[slot];
		s.posY = posY_[slot];
		s.posZ = posZ_[slot];
		s.radiusM = radius_[slot];
		s.velX = velX_[slot];
		s.velY = velY_[slot];
		s.velZ = velZ_[slot];
		s.panic01 = panic_[slot];
		s.headingX = headingX_[slot];
		s.headingY = headingY_[slot];
		s.flags = flags_[slot];
		s.modeAndGroup = modeGroup_[slot];
		return s;
	}

	// Deterministic 1T == NT step with 0 steady-state heap allocations.
	void step( float dtSec, uint32_t maxThreads = 0u ) noexcept {
		if ( !initialized_ || agentCount_ == 0u || !std::isfinite( dtSec ) || dtSec <= 1e-6f ) {
			return;
		}
		const float safeDt = std::min( dtSec, 0.25f );

		const uint32_t effThreads = ( agentCount_ >= cfg_.crowdParallelMinAgents ) ? maxThreads : 1u;
		const uint32_t resolvedThreads =
			( effThreads == 1u ) ? 1u : engine::core::allCoreTeam().resolveThreads( effThreads );

		constexpr float kHeadingTurnRateRadps = 10.0f;
		const float headingBlend = 1.0f - std::exp( -kHeadingTurnRateRadps * safeDt );

		if ( resolvedThreads <= 1u ) {
			anyPanicActive_ = hashAgentsRange( 0u, agentCount_ );
			buildBucketsSerial();
			fillSortedEntriesRange( 0u, activeCount_ );
			if ( contGoalCount_ > 0u ) {
				updateContinuumField();
			}

			WorkerScratch* ws = workerScratch_.empty() ? nullptr : &workerScratch_[0];
			for ( uint32_t i = 0u; i < agentCount_; ++i ) {
				solveAgent( i, safeDt, ws );
			}

			const bool anyCellCrossed = integrateRange( 0u, agentCount_, safeDt, headingBlend );
			if ( cfg_.orcaSeparationIterations > 0u ) {
				if ( anyCellCrossed ) {
					(void)hashAgentsRange( 0u, agentCount_ );
					buildBucketsSerial();
					fillSortedEntriesRange( 0u, activeCount_ );
				} else {
					refreshSortedPositionsRange( 0u, activeCount_ );
				}
				for ( uint32_t iter = 0u; iter < cfg_.orcaSeparationIterations; ++iter ) {
					bool anyHit = false;
					for ( uint32_t i = 0u; i < agentCount_; ++i ) {
						if ( computeJacobiSeparation( i ) ) {
							anyHit = true;
						}
					}
					if ( !anyHit ) {
						break;
					}
					const bool needRefreshNext = ( iter + 1u < cfg_.orcaSeparationIterations );
					const bool iterCrossed = applyJacobiRange( 0u, agentCount_, needRefreshNext );
					if ( needRefreshNext ) {
						if ( iterCrossed ) {
							(void)hashAgentsRange( 0u, agentCount_ );
							buildBucketsSerial();
							fillSortedEntriesRange( 0u, activeCount_ );
						} else {
							refreshSortedPositionsRange( 0u, activeCount_ );
						}
					}
				}
			}
			return;
		}

		// Single-dispatch barriered parallel step across all leased cores (1 worker-pool wake instead of
		// up to 18 separate dispatches, 0 steady-state heap allocations, 100% bitwise identical to 1T!).
		struct alignas( engine::core::kAllCoreCacheLine ) AlignedCursor {
			std::atomic<size_t> val{ 0u };
		};
		AlignedCursor cursors[2]{};
		alignas( engine::core::kAllCoreCacheLine ) std::atomic<uint8_t> panicAtomic{ 0u };
		alignas( engine::core::kAllCoreCacheLine ) std::atomic<uint8_t> integrateCrossedAtomic{ 0u };
		alignas( engine::core::kAllCoreCacheLine ) std::atomic<uint8_t> jacobiHitAtomics[2];
		alignas( engine::core::kAllCoreCacheLine ) std::atomic<uint8_t> jacobiCrossedAtomics[2];
		jacobiHitAtomics[0].store( 0u, std::memory_order_relaxed );
		jacobiHitAtomics[1].store( 0u, std::memory_order_relaxed );
		jacobiCrossedAtomics[0].store( 0u, std::memory_order_relaxed );
		jacobiCrossedAtomics[1].store( 0u, std::memory_order_relaxed );
		const uint32_t chunkDivisor = engine::core::allCoreTeam().dynamicChunkDivisorPerWorker();

		engine::core::allCoreTeam().runWithBarrier(
			resolvedThreads,
			[&]( uint32_t workerId, uint32_t active, engine::core::FutexBarrier& barrier ) noexcept {
				uint32_t localEpoch = 0u;
				uint32_t cSlot = 0u;
				const size_t divisor = size_t( active ) * size_t( std::max<uint32_t>( 1u, chunkDivisor ) );

				auto runGuided = [&]( size_t count, size_t minChunk, auto&& rangeFn ) noexcept {
					const uint32_t curSlot = cSlot;
					const uint32_t nextSlot = curSlot ^ 1u;
					if ( workerId == 0u ) {
						cursors[nextSlot].val.store( 0u, std::memory_order_relaxed );
					}
					for ( ;; ) {
						const size_t cur = cursors[curSlot].val.load( std::memory_order_relaxed );
						if ( cur >= count ) {
							break;
						}
						const size_t rem = count - cur;
						const size_t chunk = std::max<size_t>( minChunk, rem / divisor );
						const size_t start = cursors[curSlot].val.fetch_add( chunk, std::memory_order_relaxed );
						if ( start >= count ) {
							break;
						}
						const size_t end = ( count - start > chunk ) ? ( start + chunk ) : count;
						rangeFn( start, end );
					}
					cSlot = nextSlot;
				};

				auto parallelRebuildHash = [&]( bool updatePanicFlag, bool runContinuum ) noexcept -> bool {
					bool localPanic = false;
					runGuided( agentCount_, 128u, [&]( size_t s, size_t e ) noexcept {
						if ( hashAgentsRange( s, e ) ) {
							localPanic = true;
						}
					} );
					if ( updatePanicFlag && localPanic ) {
						panicAtomic.store( 1u, std::memory_order_relaxed );
					}
					if ( !barrier.wait( localEpoch ) ) {
						return false;
					}
					if ( workerId == 0u ) {
						if ( updatePanicFlag ) {
							anyPanicActive_ = ( panicAtomic.load( std::memory_order_relaxed ) != 0u );
						}
						buildBucketsSerial();
						if ( runContinuum && contGoalCount_ > 0u ) {
							updateContinuumField();
						}
					}
					if ( !barrier.wait( localEpoch ) ) {
						return false;
					}
					runGuided( activeCount_, 128u,
							   [&]( size_t s, size_t e ) noexcept { fillSortedEntriesRange( s, e ); } );
					return barrier.wait( localEpoch );
				};

				// Phase 1: Spatial hash build + optional continuum flow-field.
				if ( !parallelRebuildHash( true, true ) ) {
					return;
				}

				// Phase 2: Parallel ORCA / Continuum / 3D Boids velocity solve.
				WorkerScratch* ws =
					workerScratch_.empty() ? nullptr : &workerScratch_[workerId % workerScratch_.size()];
				runGuided( agentCount_, 64u, [&]( size_t s, size_t e ) noexcept {
					for ( size_t idx = s; idx < e; ++idx ) {
						solveAgent( static_cast<uint32_t>( idx ), safeDt, ws );
					}
				} );
				if ( !barrier.wait( localEpoch ) ) {
					return;
				}

				// Phase 3: Parallel velocity, position, heading, and panic integration.
				bool localCrossed = false;
				runGuided( agentCount_, 128u, [&]( size_t s, size_t e ) noexcept {
					if ( integrateRange( s, e, safeDt, headingBlend ) ) {
						localCrossed = true;
					}
				} );
				if ( localCrossed ) {
					integrateCrossedAtomic.store( 1u, std::memory_order_relaxed );
				}
				if ( !barrier.wait( localEpoch ) ) {
					return;
				}

				// Phase 4: Jacobi PBD non-penetration iterations with bit-exact zero-hit early exit.
				if ( cfg_.orcaSeparationIterations > 0u ) {
					const bool anyCellCrossed =
						( integrateCrossedAtomic.load( std::memory_order_acquire ) != 0u );
					if ( anyCellCrossed ) {
						if ( !parallelRebuildHash( false, false ) ) {
							return;
						}
					} else {
						runGuided( activeCount_, 128u,
								   [&]( size_t s, size_t e ) noexcept { refreshSortedPositionsRange( s, e ); } );
						if ( !barrier.wait( localEpoch ) ) {
							return;
						}
					}

					for ( uint32_t iter = 0u; iter < cfg_.orcaSeparationIterations; ++iter ) {
						const uint32_t p = iter & 1u;
						const uint32_t np = p ^ 1u;
						if ( workerId == 0u ) {
							jacobiHitAtomics[np].store( 0u, std::memory_order_relaxed );
							jacobiCrossedAtomics[p].store( 0u, std::memory_order_relaxed );
						}
						bool localHit = false;
						runGuided( agentCount_, 64u, [&]( size_t s, size_t e ) noexcept {
							for ( size_t idx = s; idx < e; ++idx ) {
								if ( computeJacobiSeparation( static_cast<uint32_t>( idx ) ) ) {
									localHit = true;
								}
							}
						} );
						if ( localHit ) {
							jacobiHitAtomics[p].store( 1u, std::memory_order_relaxed );
						}
						if ( !barrier.wait( localEpoch ) ) {
							return;
						}
						if ( jacobiHitAtomics[p].load( std::memory_order_acquire ) == 0u ) {
							break;
						}

						const bool needRefreshNext = ( iter + 1u < cfg_.orcaSeparationIterations );
						bool localIterCrossed = false;
						runGuided( agentCount_, 128u, [&]( size_t s, size_t e ) noexcept {
							if ( applyJacobiRange( s, e, needRefreshNext ) ) {
								localIterCrossed = true;
							}
						} );
						if ( localIterCrossed ) {
							jacobiCrossedAtomics[p].store( 1u, std::memory_order_relaxed );
						}
						if ( !barrier.wait( localEpoch ) ) {
							return;
						}

						if ( needRefreshNext ) {
							const bool iterCrossed =
								( jacobiCrossedAtomics[p].load( std::memory_order_acquire ) != 0u );
							if ( iterCrossed ) {
								if ( !parallelRebuildHash( false, false ) ) {
									return;
								}
							} else {
								runGuided( activeCount_, 128u, [&]( size_t s, size_t e ) noexcept {
									refreshSortedPositionsRange( s, e );
								} );
								if ( !barrier.wait( localEpoch ) ) {
									return;
								}
							}
						}
					}
				}
			} );
	}

	[[nodiscard]] CrowdStepStats computeStats() const noexcept {
		CrowdStepStats st{};
		if ( !initialized_ ) {
			return st;
		}
		double speedSum = 0.0;
		for ( uint32_t i = 0u; i < agentCount_; ++i ) {
			if ( ( flags_[i] & kAgentFlagActive ) == 0u ) {
				continue;
			}
			++st.activeAgents;
			const CrowdMode m = unpackCrowdMode( modeGroup_[i] );
			switch ( m ) {
				case CrowdMode::Orca:
					++st.orcaAgents;
					break;
				case CrowdMode::Continuum:
				case CrowdMode::HybridOrcaContinuum:
					++st.continuumAgents;
					break;
				case CrowdMode::Boids3D:
					++st.boids3DAgents;
					break;
				case CrowdMode::Count:
					break;
			}
			if ( ( flags_[i] & kAgentFlagPanicking ) != 0u ) {
				++st.panickingAgents;
			}
			speedSum += std::sqrt( velX_[i] * velX_[i] + velY_[i] * velY_[i] + velZ_[i] * velZ_[i] );
		}
		if ( st.activeAgents > 0u ) {
			st.meanSpeedMps = static_cast<float>( speedSum / static_cast<double>( st.activeAgents ) );
		}
		return st;
	}
};

// 2. Road, Intersection & Pedestrian Traffic Simulation (IDM + MOBIL)

struct RoadLaneDesc {
	V3 startPosM{ 0.0f, 0.0f, 0.0f };
	V3 endPosM{ 50.0f, 0.0f, 0.0f };
	float speedLimitMps = 13.9f; // ~50 km/h
	float widthM = 3.5f;
	uint32_t leftAdjacentLaneId = kInvalidSlot;
	uint32_t rightAdjacentLaneId = kInvalidSlot;
	uint32_t intersectionId = kInvalidSlot;
	uint32_t signalGroupIndex = 0u;
	float crosswalkDistM = -1.0f;
	float crosswalkHalfWidthM = 2.0f;
};

struct TrafficSignalPhase {
	uint32_t greenGroupMask = 1u;
	float greenDurationSec = 10.0f;
	float yellowDurationSec = 2.5f;
	float allRedClearanceSec = 1.0f;
};

struct TrafficIntersectionDesc {
	V3 centerPosM{ 0.0f, 0.0f, 0.0f };
	float boxRadiusM = 0.0f; // 0 = use config intersectionBoxRadiusM
	IntersectionControlKind controlKind = IntersectionControlKind::TrafficSignal;
};

struct TrafficVehicleDesc {
	uint32_t laneId = 0u;
	float distAlongLaneM = 6.0f;
	float speedMps = 0.0f;
	float desiredSpeedMps = 13.9f;
	float lengthM = 4.5f;
	float widthM = 2.0f;
	uint32_t outgoingChoiceIndex = 0u;
};

struct TrafficPedestrian {
	V3 posM{ 0.0f, 0.0f, 0.0f };
	V3 velMps{ 0.0f, 0.0f, 0.0f };
	float radiusM = 0.4f;
	bool active = true;
};

class RoadTrafficSimulation {
	struct RoadLane {
		V3 startPosM{ 0.0f, 0.0f, 0.0f };
		V3 endPosM{ 0.0f, 0.0f, 0.0f };
		V3 dir{ 1.0f, 0.0f, 0.0f };
		V3 rightDir{ 0.0f, -1.0f, 0.0f };
		float lengthM = 1.0f;
		float speedLimitMps = 13.9f;
		float widthM = 3.5f;
		uint32_t leftAdjacentLaneId = kInvalidSlot;
		uint32_t rightAdjacentLaneId = kInvalidSlot;
		std::array<uint32_t, kMaxOutgoingLanesPerLane> outgoingLanes{ kInvalidSlot, kInvalidSlot, kInvalidSlot,
																	  kInvalidSlot };
		uint32_t outgoingCount = 0u;
		uint32_t intersectionId = kInvalidSlot;
		uint32_t signalGroupIndex = 0u;
		float crosswalkDistM = -1.0f;
		float crosswalkHalfWidthM = 2.0f;
		bool active = false;
	};

	struct Intersection {
		V3 centerPosM{ 0.0f, 0.0f, 0.0f };
		float boxRadiusM = 6.0f;
		IntersectionControlKind controlKind = IntersectionControlKind::TrafficSignal;
		std::array<TrafficSignalPhase, kMaxPhasesPerIntersection> phases{};
		uint32_t phaseCount = 0u;
		uint32_t currentPhaseIndex = 0u;
		float phaseElapsedSec = 0.0f;
		uint32_t reservedByVehicleId = kInvalidSlot;
		uint32_t activeCrossingGroupMask = 0u;
		uint32_t activeCrossingCount = 0u;
		uint64_t nextArrivalTicket = 0ull;
		bool active = false;
	};

	struct Vehicle {
		uint32_t laneId = kInvalidSlot;
		float distAlongLaneM = 0.0f;
		float speedMps = 0.0f;
		float desiredSpeedMps = 13.9f;
		float lengthM = 4.5f;
		float widthM = 2.0f;
		float lateralOffsetM = 0.0f;
		float laneChangeCooldownSec = 0.0f;
		float stopDwellTimerSec = 0.0f;
		uint64_t arrivalTicket = 0ull;
		uint32_t outgoingChoiceIndex = 0u;
		uint32_t crossingIntersectionId = kInvalidSlot;
		uint32_t crossingGroupIndex = 0u;
		float crossingClearDistM = 0.0f;
		VehicleState state = VehicleState::Cruising;
		bool active = false;
	};

	struct LeaderInfo {
		uint32_t vehicleId = kInvalidSlot;
		float gapM = 1.0e9f;
		float speedMps = 0.0f;
	};

	CrowdsSwarmsAndMultiModalNavConfig cfg_{};
	bool initialized_ = false;
	std::vector<RoadLane> lanes_{};
	uint32_t laneCount_ = 0u;
	std::vector<Intersection> intersections_{};
	uint32_t intersectionCount_ = 0u;
	std::vector<Vehicle> vehicles_{};
	uint32_t vehicleCount_ = 0u;
	std::vector<TrafficPedestrian> pedestrians_{};
	uint32_t pedestrianCount_ = 0u;

	struct CrosswalkProximityBox {
		float centerX = 0.0f;
		float centerY = 0.0f;
		float radiusSq = 0.0f;
	};

	// Pre-allocated scratch for synchronous step evaluation (0 allocs!).
	std::vector<float> nextAccel_{};
	std::vector<float> hardStopLimitM_{};
	std::vector<float> leaderHardLimitM_{};
	std::vector<float> leaderSpeedLimitMps_{};
	std::vector<VehicleState> nextState_{};

	// Counting-sort per-lane vehicle index (O(1) same-lane, O(log K_lane) adjacent-lane lookup).
	std::vector<uint32_t> laneVehicleCount_{};
	std::vector<uint32_t> laneStart_{};
	std::vector<uint32_t> laneWriteCursor_{};
	std::vector<uint32_t> laneSortedVehicles_{};
	std::vector<uint32_t> vehicleRankInLane_{};
	std::vector<float> laneMaxVehicleLenM_{};
	std::vector<uint32_t> laneChangedHead_{};
	std::vector<uint32_t> vehChangedNext_{};
	std::vector<uint32_t> touchedChangedLanes_{};
	uint32_t touchedChangedLaneCount_ = 0u;

	// O(I + V) AllWayStop reservation scratch.
	std::vector<uint32_t> interBestVeh_{};
	std::vector<uint64_t> interBestTicket_{};

	// O(P + C) crosswalk occupancy precomputation + crosswalk-prioritized pedestrian sync.
	std::vector<uint8_t> laneCrosswalkOccupied_{};
	std::vector<uint32_t> crosswalkLanes_{};
	std::vector<CrosswalkProximityBox> crosswalkBoxes_{};
	uint32_t crosswalkLaneCount_ = 0u;
	std::array<uint64_t, 64> cwCellBloom_{};
	bool cwBloomSaturated_ = false;
	std::vector<uint8_t> pedIsPriority_{};
	uint64_t pedestrianOverflowCount_ = 0ull;

	uint32_t pedBucketCount_ = 0u;
	uint32_t pedBucketMask_ = 0u;
	std::vector<uint32_t> pedCellCount_{};
	std::vector<uint32_t> pedCellStart_{};
	std::vector<uint32_t> pedWriteCursor_{};
	std::vector<uint32_t> pedSortedIdx_{};
	std::vector<int32_t> pedCellX_{};
	std::vector<int32_t> pedCellY_{};
	std::vector<uint32_t> pedHash_{};

	// Clean kinematic braking to a stationary target (stop line, crosswalk, or stopped leader)
	// without raw IDM's asymptotic exponential standstill creep.
	[[nodiscard]] float computeStopTargetAccel( float v, float v0, float remGapM ) const noexcept {
		const float speed = std::max( 0.0f, detail::finiteOr( v, 0.0f ) );
		if ( remGapM <= 0.08f ) {
			return ( speed > 0.0f ) ? -cfg_.idmMaxDecelMps2 : 0.0f;
		}
		const float comfortDecel = std::max( 0.1f, cfg_.idmComfortDecelMps2 );
		const float reqDecel = ( speed * speed ) / ( 2.0f * remGapM );
		const float vSafe = std::sqrt( 2.0f * comfortDecel * remGapM );
		if ( speed >= vSafe ) {
			return std::clamp( -std::max( reqDecel * 1.05f, comfortDecel ), -cfg_.idmMaxDecelMps2,
							   cfg_.idmMaxAccelMps2 );
		}
		if ( remGapM < 0.8f && speed < 0.8f ) {
			return std::clamp( -std::max( reqDecel * 1.2f, comfortDecel * 0.5f ), -cfg_.idmMaxDecelMps2,
							   cfg_.idmMaxAccelMps2 );
		}
		const float safeV0 = std::max( 0.5f, v0 );
		const float freeRatio = std::pow( speed / safeV0, cfg_.idmDelta );
		const float aFree = cfg_.idmMaxAccelMps2 * ( 1.0f - freeRatio );
		const float aCap = ( vSafe - speed ) / 0.2f;
		return std::clamp( detail::finiteOr( std::min( aFree, aCap ), -cfg_.idmMaxDecelMps2 ),
						   -cfg_.idmMaxDecelMps2, cfg_.idmMaxAccelMps2 );
	}

	[[nodiscard]] float computeIdmAccel( float v, float v0, float gapM, float leadSpeedMps ) const noexcept {
		const float safeV0 = std::max( 0.5f, v0 );
		const float speed = std::max( 0.0f, detail::finiteOr( v, 0.0f ) );
		const float freeRatio = std::pow( speed / safeV0, cfg_.idmDelta );
		if ( gapM >= 1.0e6f ) {
			return std::clamp( detail::finiteOr( cfg_.idmMaxAccelMps2 * ( 1.0f - freeRatio ), 0.0f ),
							   -cfg_.idmMaxDecelMps2, cfg_.idmMaxAccelMps2 );
		}
		const float leadV = std::max( 0.0f, detail::finiteOr( leadSpeedMps, 0.0f ) );
		// Stopped/creeping leader: pull up cleanly to jam gap idmMinGapM without exponential creep.
		if ( leadV <= 0.25f ) {
			return computeStopTargetAccel( speed, v0, gapM - cfg_.idmMinGapM );
		}
		const float dv = speed - leadV;
		const float sqrtAB = std::sqrt( std::max( 1e-4f, cfg_.idmMaxAccelMps2 * cfg_.idmComfortDecelMps2 ) );
		const float tEff = cfg_.idmTimeHeadwaySec * std::min( 1.0f, leadV / 4.0f );
		const float sStar =
			cfg_.idmMinGapM + std::max( 0.0f, speed * tEff + ( speed * dv ) / ( 2.0f * sqrtAB ) );
		const float effGap = std::max( 0.05f, gapM );
		const float ratio = sStar / effGap;
		float aIdm = cfg_.idmMaxAccelMps2 * ( 1.0f - freeRatio - ratio * ratio );
		// Kesting-Treiber-Helbing (2010) ACC softening prevents panic -maxDecel braking when dv <= 0
		// while preserving full emergency deceleration on closing hazards or tight gaps.
		if ( gapM > cfg_.idmMinGapM ) {
			const float aCah =
				( dv > 0.0f ) ? -( ( dv * dv ) / ( 2.0f * std::max( 0.05f, gapM - cfg_.idmMinGapM ) ) ) : 0.0f;
			if ( aIdm < aCah ) {
				constexpr float kAccCoolness = 0.99f;
				const float bCap =
					std::max( 0.1f, cfg_.idmComfortDecelMps2 * ( ( dv <= 0.0f ) ? 0.35f : 1.0f ) );
				aIdm = ( 1.0f - kAccCoolness ) * aIdm +
					   kAccCoolness * ( aCah + bCap * std::tanh( ( aIdm - aCah ) / bCap ) );
			}
		}
		return std::clamp( detail::finiteOr( aIdm, -cfg_.idmMaxDecelMps2 ), -cfg_.idmMaxDecelMps2,
						   cfg_.idmMaxAccelMps2 );
	}

	void rebuildLaneIndex() noexcept {
		for ( uint32_t k = 0u; k < touchedChangedLaneCount_; ++k ) {
			laneChangedHead_[touchedChangedLanes_[k]] = kInvalidSlot;
		}
		touchedChangedLaneCount_ = 0u;

		std::fill( laneVehicleCount_.begin(), laneVehicleCount_.begin() + laneCount_, 0u );
		std::fill( laneMaxVehicleLenM_.begin(), laneMaxVehicleLenM_.begin() + laneCount_, 0.0f );

		for ( uint32_t v = 0u; v < vehicleCount_; ++v ) {
			const Vehicle& veh = vehicles_[v];
			if ( !veh.active || veh.laneId >= laneCount_ ) {
				vehicleRankInLane_[v] = kInvalidSlot;
				continue;
			}
			++laneVehicleCount_[veh.laneId];
			laneMaxVehicleLenM_[veh.laneId] = std::max( laneMaxVehicleLenM_[veh.laneId], veh.lengthM );
		}

		uint32_t running = 0u;
		for ( uint32_t l = 0u; l < laneCount_; ++l ) {
			laneStart_[l] = running;
			laneWriteCursor_[l] = running;
			running += laneVehicleCount_[l];
		}
		laneStart_[laneCount_] = running;

		for ( uint32_t v = 0u; v < vehicleCount_; ++v ) {
			const Vehicle& veh = vehicles_[v];
			if ( !veh.active || veh.laneId >= laneCount_ ) {
				continue;
			}
			laneSortedVehicles_[laneWriteCursor_[veh.laneId]++] = v;
		}

		for ( uint32_t l = 0u; l < laneCount_; ++l ) {
			const uint32_t beg = laneStart_[l];
			const uint32_t end = laneStart_[l + 1u];
			const uint32_t cnt = end - beg;
			if ( cnt == 0u ) {
				continue;
			}
			if ( cnt <= 16u ) {
				for ( uint32_t k = beg + 1u; k < end; ++k ) {
					const uint32_t keyV = laneSortedVehicles_[k];
					const float keyDist = vehicles_[keyV].distAlongLaneM;
					uint32_t m = k;
					while ( m > beg ) {
						const uint32_t prevV = laneSortedVehicles_[m - 1u];
						const float prevDist = vehicles_[prevV].distAlongLaneM;
						if ( prevDist < keyDist || ( prevDist == keyDist && prevV < keyV ) ) {
							break;
						}
						laneSortedVehicles_[m] = prevV;
						--m;
					}
					laneSortedVehicles_[m] = keyV;
				}
			} else {
				std::sort( laneSortedVehicles_.begin() + static_cast<std::ptrdiff_t>( beg ),
						   laneSortedVehicles_.begin() + static_cast<std::ptrdiff_t>( end ),
						   [&]( uint32_t a, uint32_t b ) noexcept {
							   const float da = vehicles_[a].distAlongLaneM;
							   const float db = vehicles_[b].distAlongLaneM;
							   if ( da != db ) {
								   return da < db;
							   }
							   return a < b;
						   } );
			}
			for ( uint32_t k = beg; k < end; ++k ) {
				vehicleRankInLane_[laneSortedVehicles_[k]] = k;
			}
		}
	}

	[[nodiscard]] LeaderInfo findLeaderOnLane( uint32_t selfIdx, uint32_t laneId, float frontPosM,
											   bool checkNextLane ) const noexcept {
		LeaderInfo best{};
		if ( laneId >= laneCount_ || !lanes_[laneId].active ) {
			return best;
		}
		auto scanSortedLane = [&]( uint32_t targetLane, float baseDistOffset, float minFrontPos,
								   bool requireStrictlyAhead ) noexcept {
			const uint32_t beg = laneStart_[targetLane];
			const uint32_t end = laneStart_[targetLane + 1u];
			const float maxLen = laneMaxVehicleLenM_[targetLane];
			uint32_t k = beg;
			if ( requireStrictlyAhead && beg < end ) {
				if ( selfIdx < vehicleCount_ && vehicles_[selfIdx].laneId == targetLane &&
					 vehicleRankInLane_[selfIdx] >= beg && vehicleRankInLane_[selfIdx] < end &&
					 laneSortedVehicles_[vehicleRankInLane_[selfIdx]] == selfIdx &&
					 vehicles_[selfIdx].distAlongLaneM == minFrontPos ) {
					// O(1) direct same-lane start immediately after self.
					k = vehicleRankInLane_[selfIdx] + 1u;
					while ( k < end && vehicles_[laneSortedVehicles_[k]].distAlongLaneM <= minFrontPos ) {
						++k;
					}
				} else {
					// O(log K_lane) adjacent-lane binary search for first vehicle with dist > minFrontPos.
					uint32_t lo = beg;
					uint32_t hi = end;
					while ( lo < hi ) {
						const uint32_t mid = lo + ( ( hi - lo ) >> 1u );
						if ( vehicles_[laneSortedVehicles_[mid]].distAlongLaneM <= minFrontPos ) {
							lo = mid + 1u;
						} else {
							hi = mid;
						}
					}
					k = lo;
				}
			}
			for ( ; k < end; ++k ) {
				const uint32_t j = laneSortedVehicles_[k];
				const Vehicle& vj = vehicles_[j];
				if ( j == selfIdx || !vj.active || vj.laneId != targetLane ) {
					continue;
				}
				const float minPossibleGap =
					requireStrictlyAhead ? ( ( vj.distAlongLaneM - maxLen ) - minFrontPos )
										 : ( baseDistOffset + ( vj.distAlongLaneM - maxLen ) );
				if ( best.vehicleId != kInvalidSlot && minPossibleGap >= best.gapM ) {
					break;
				}
				const float gap = requireStrictlyAhead
									  ? ( ( vj.distAlongLaneM - vj.lengthM ) - minFrontPos )
									  : ( baseDistOffset + ( vj.distAlongLaneM - vj.lengthM ) );
				if ( gap < best.gapM || ( gap == best.gapM && j < best.vehicleId ) ) {
					best.vehicleId = j;
					best.gapM = gap;
					best.speedMps = vj.speedMps;
				}
			}
			for ( uint32_t j = laneChangedHead_[targetLane]; j != kInvalidSlot; j = vehChangedNext_[j] ) {
				const Vehicle& vj = vehicles_[j];
				if ( j == selfIdx || !vj.active || vj.laneId != targetLane ) {
					continue;
				}
				if ( requireStrictlyAhead && !( vj.distAlongLaneM > minFrontPos ) ) {
					continue;
				}
				const float gap = requireStrictlyAhead
									  ? ( ( vj.distAlongLaneM - vj.lengthM ) - minFrontPos )
									  : ( baseDistOffset + ( vj.distAlongLaneM - vj.lengthM ) );
				if ( gap < best.gapM || ( gap == best.gapM && j < best.vehicleId ) ) {
					best.vehicleId = j;
					best.gapM = gap;
					best.speedMps = vj.speedMps;
				}
			}
		};

		scanSortedLane( laneId, 0.0f, frontPosM, true );
		if ( best.vehicleId == kInvalidSlot && checkNextLane ) {
			const RoadLane& lane = lanes_[laneId];
			if ( lane.outgoingCount > 0u ) {
				const uint32_t choice = ( selfIdx < vehicleCount_ )
											? ( vehicles_[selfIdx].outgoingChoiceIndex % lane.outgoingCount )
											: 0u;
				const uint32_t nextLane = lane.outgoingLanes[choice];
				if ( nextLane < laneCount_ && lanes_[nextLane].active ) {
					const float distToEnd = std::max( 0.0f, lane.lengthM - frontPosM );
					scanSortedLane( nextLane, distToEnd, 0.0f, false );
				}
			}
		}
		return best;
	}

	[[nodiscard]] LeaderInfo findFollowerOnLane( uint32_t selfIdx, uint32_t laneId, float frontPosM,
												 float rearPosM ) const noexcept {
		LeaderInfo best{};
		if ( laneId >= laneCount_ || !lanes_[laneId].active ) {
			return best;
		}
		const uint32_t beg = laneStart_[laneId];
		const uint32_t end = laneStart_[laneId + 1u];
		if ( beg < end ) {
			uint32_t hi = beg;
			if ( selfIdx < vehicleCount_ && vehicles_[selfIdx].laneId == laneId &&
				 vehicleRankInLane_[selfIdx] >= beg && vehicleRankInLane_[selfIdx] < end &&
				 laneSortedVehicles_[vehicleRankInLane_[selfIdx]] == selfIdx &&
				 vehicles_[selfIdx].distAlongLaneM == frontPosM ) {
				// O(1) direct same-lane start immediately behind self (skipping any exact distance ties).
				hi = vehicleRankInLane_[selfIdx] + 1u;
				while ( hi < end && vehicles_[laneSortedVehicles_[hi]].distAlongLaneM <= frontPosM ) {
					++hi;
				}
			} else {
				// O(log K_lane) adjacent-lane upper_bound for first vehicle with dist > frontPosM.
				uint32_t lo = beg;
				hi = end;
				while ( lo < hi ) {
					const uint32_t mid = lo + ( ( hi - lo ) >> 1u );
					if ( vehicles_[laneSortedVehicles_[mid]].distAlongLaneM <= frontPosM ) {
						lo = mid + 1u;
					} else {
						hi = mid;
					}
				}
			}
			for ( uint32_t k = hi; k > beg; --k ) {
				const uint32_t j = laneSortedVehicles_[k - 1u];
				const Vehicle& vj = vehicles_[j];
				if ( j == selfIdx || !vj.active || vj.laneId != laneId ) {
					continue;
				}
				const float gap = rearPosM - vj.distAlongLaneM;
				if ( best.vehicleId != kInvalidSlot && gap > best.gapM ) {
					break;
				}
				if ( gap < best.gapM || ( gap == best.gapM && j < best.vehicleId ) ) {
					best.vehicleId = j;
					best.gapM = gap;
					best.speedMps = vj.speedMps;
				}
			}
		}
		for ( uint32_t j = laneChangedHead_[laneId]; j != kInvalidSlot; j = vehChangedNext_[j] ) {
			const Vehicle& vj = vehicles_[j];
			if ( j == selfIdx || !vj.active || vj.laneId != laneId ) {
				continue;
			}
			if ( vj.distAlongLaneM <= frontPosM ) {
				const float gap = rearPosM - vj.distAlongLaneM;
				if ( gap < best.gapM || ( gap == best.gapM && j < best.vehicleId ) ) {
					best.vehicleId = j;
					best.gapM = gap;
					best.speedMps = vj.speedMps;
				}
			}
		}
		return best;
	}

	[[nodiscard]] bool isCrosswalkOccupied( const RoadLane& lane ) const noexcept {
		if ( lane.crosswalkDistM < 0.0f ) {
			return false;
		}
		const float alongMin = lane.crosswalkDistM - lane.crosswalkHalfWidthM - 0.75f;
		const float alongMax = lane.crosswalkDistM + lane.crosswalkHalfWidthM + 0.75f;
		const float latHalf = lane.widthM * 0.5f + cfg_.crosswalkYieldMarginM;
		for ( uint32_t p = 0u; p < pedestrianCount_; ++p ) {
			if ( !pedestrians_[p].active ) {
				continue;
			}
			const V3 rel{ pedestrians_[p].posM.x - lane.startPosM.x, pedestrians_[p].posM.y - lane.startPosM.y,
						  pedestrians_[p].posM.z - lane.startPosM.z };
			const float along = detail::dot3( rel, lane.dir );
			if ( along < alongMin || along > alongMax ) {
				continue;
			}
			const float lat = std::fabs( detail::dot3( rel, lane.rightDir ) );
			if ( lat <= latHalf + pedestrians_[p].radiusM ) {
				return true;
			}
		}
		return false;
	}

	// Precompute crosswalk occupancy once per step via 2D spatial binning of pedestrians: O(P + C) total!
	void updateCrosswalkOccupancy() noexcept {
		std::fill( laneCrosswalkOccupied_.begin(), laneCrosswalkOccupied_.begin() + laneCount_, 0u );
		if ( crosswalkLaneCount_ == 0u || pedestrianCount_ == 0u || pedBucketCount_ == 0u ) {
			return;
		}
		constexpr float kPedInvCellSize = 0.125f; // 8m cells
		std::fill( pedCellCount_.begin(), pedCellCount_.end(), 0u );
		float maxPedRadius = 0.4f;
		uint32_t activePeds = 0u;
		for ( uint32_t p = 0u; p < pedestrianCount_; ++p ) {
			if ( !pedestrians_[p].active ) {
				pedHash_[p] = kInvalidSlot;
				continue;
			}
			maxPedRadius = std::max( maxPedRadius, pedestrians_[p].radiusM );
			const int32_t gx = detail::fastFloorCell( pedestrians_[p].posM.x, kPedInvCellSize );
			const int32_t gy = detail::fastFloorCell( pedestrians_[p].posM.y, kPedInvCellSize );
			pedCellX_[p] = gx;
			pedCellY_[p] = gy;
			const uint32_t b = detail::hashCell3D( gx, gy, 0, pedBucketMask_ );
			pedHash_[p] = b;
			++pedCellCount_[b];
			++activePeds;
		}
		if ( activePeds == 0u ) {
			return;
		}
		uint32_t running = 0u;
		for ( uint32_t b = 0u; b < pedBucketCount_; ++b ) {
			pedCellStart_[b] = running;
			pedWriteCursor_[b] = running;
			running += pedCellCount_[b];
		}
		pedCellStart_[pedBucketCount_] = running;
		for ( uint32_t p = 0u; p < pedestrianCount_; ++p ) {
			const uint32_t b = pedHash_[p];
			if ( b != kInvalidSlot ) {
				pedSortedIdx_[pedWriteCursor_[b]++] = p;
			}
		}

		for ( uint32_t ci = 0u; ci < crosswalkLaneCount_; ++ci ) {
			const uint32_t lid = crosswalkLanes_[ci];
			const RoadLane& lane = lanes_[lid];
			if ( !lane.active || lane.crosswalkDistM < 0.0f ) {
				continue;
			}
			if ( std::fabs( lane.dir.z ) > 1e-4f ) {
				laneCrosswalkOccupied_[lid] = isCrosswalkOccupied( lane ) ? 1u : 0u;
				continue;
			}
			const float alongMin = lane.crosswalkDistM - lane.crosswalkHalfWidthM - 0.75f;
			const float alongMax = lane.crosswalkDistM + lane.crosswalkHalfWidthM + 0.75f;
			const float latHalf = lane.widthM * 0.5f + cfg_.crosswalkYieldMarginM;
			const float cwCenterX = lane.startPosM.x + lane.dir.x * lane.crosswalkDistM;
			const float cwCenterY = lane.startPosM.y + lane.dir.y * lane.crosswalkDistM;
			const float hx = lane.crosswalkHalfWidthM + 0.75f;
			const float hy = latHalf + maxPedRadius;
			const float extX = std::fabs( lane.dir.x ) * hx + std::fabs( lane.rightDir.x ) * hy;
			const float extY = std::fabs( lane.dir.y ) * hx + std::fabs( lane.rightDir.y ) * hy;
			const int32_t minGx = detail::fastFloorCell( cwCenterX - extX, kPedInvCellSize );
			const int32_t maxGx = detail::fastFloorCell( cwCenterX + extX, kPedInvCellSize );
			const int32_t minGy = detail::fastFloorCell( cwCenterY - extY, kPedInvCellSize );
			const int32_t maxGy = detail::fastFloorCell( cwCenterY + extY, kPedInvCellSize );
			const int64_t spanCells =
				static_cast<int64_t>( maxGx - minGx + 1 ) * static_cast<int64_t>( maxGy - minGy + 1 );
			if ( spanCells > 64 ) {
				laneCrosswalkOccupied_[lid] = isCrosswalkOccupied( lane ) ? 1u : 0u;
				continue;
			}
			bool occupied = false;
			for ( int32_t gy = minGy; gy <= maxGy && !occupied; ++gy ) {
				for ( int32_t gx = minGx; gx <= maxGx && !occupied; ++gx ) {
					const uint32_t b = detail::hashCell3D( gx, gy, 0, pedBucketMask_ );
					const uint32_t beg = pedCellStart_[b];
					const uint32_t end = pedCellStart_[b + 1u];
					for ( uint32_t k = beg; k < end; ++k ) {
						const uint32_t p = pedSortedIdx_[k];
						if ( pedCellX_[p] != gx || pedCellY_[p] != gy ) {
							continue;
						}
						const V3 rel{ pedestrians_[p].posM.x - lane.startPosM.x,
									  pedestrians_[p].posM.y - lane.startPosM.y,
									  pedestrians_[p].posM.z - lane.startPosM.z };
						const float along = detail::dot3( rel, lane.dir );
						if ( along < alongMin || along > alongMax ) {
							continue;
						}
						const float lat = std::fabs( detail::dot3( rel, lane.rightDir ) );
						if ( lat <= latHalf + pedestrians_[p].radiusM ) {
							occupied = true;
							break;
						}
					}
				}
			}
			laneCrosswalkOccupied_[lid] = occupied ? 1u : 0u;
		}
	}

	[[nodiscard]] bool isPositionNearAnyCrosswalk( V3 posM ) const noexcept {
		if ( crosswalkLaneCount_ == 0u ) {
			return false;
		}
		if ( !cwBloomSaturated_ ) {
			constexpr float kCwBloomInvCell = 1.0f / 16.0f;
			const int32_t gx = detail::fastFloorCell( posM.x, kCwBloomInvCell );
			const int32_t gy = detail::fastFloorCell( posM.y, kCwBloomInvCell );
			const uint32_t bit = detail::hashCell3D( gx, gy, 0, 4095u );
			if ( ( cwCellBloom_[bit >> 6u] & ( 1ull << ( bit & 63u ) ) ) == 0ull ) {
				return false;
			}
		}
		for ( uint32_t ci = 0u; ci < crosswalkLaneCount_; ++ci ) {
			const CrosswalkProximityBox& box = crosswalkBoxes_[crosswalkLanes_[ci]];
			const float dx = posM.x - box.centerX;
			const float dy = posM.y - box.centerY;
			if ( dx * dx + dy * dy <= box.radiusSq ) {
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] static double signalPhaseDurationSec( const TrafficSignalPhase& p ) noexcept {
		const double g =
			std::clamp( static_cast<double>( detail::finiteOr( p.greenDurationSec, 0.0f ) ), 0.0, 1.0e6 );
		const double y =
			std::clamp( static_cast<double>( detail::finiteOr( p.yellowDurationSec, 0.0f ) ), 0.0, 1.0e6 );
		const double r =
			std::clamp( static_cast<double>( detail::finiteOr( p.allRedClearanceSec, 0.0f ) ), 0.0, 1.0e6 );
		return std::max( 1.0e-3, g + y + r );
	}

	static void normalizeAndAdvanceSignalPhase( Intersection& inter, double deltaSec ) noexcept {
		if ( inter.phaseCount == 0u ) {
			inter.phaseElapsedSec = 0.0f;
			return;
		}
		inter.currentPhaseIndex %= inter.phaseCount;
		const double baseElapsed = ( std::isfinite( inter.phaseElapsedSec ) && inter.phaseElapsedSec >= 0.0f )
									   ? static_cast<double>( inter.phaseElapsedSec )
									   : 0.0;
		const double addDt = ( std::isfinite( deltaSec ) && deltaSec > 0.0 ) ? deltaSec : 0.0;
		double elapsed = baseElapsed + addDt;

		double cycleDurationSec = 0.0;
		for ( uint32_t pi = 0u; pi < inter.phaseCount; ++pi ) {
			cycleDurationSec += signalPhaseDurationSec( inter.phases[pi] );
		}
		if ( !std::isfinite( elapsed ) || !( cycleDurationSec > 0.0 ) ) {
			inter.phaseElapsedSec = 0.0f;
			return;
		}
		if ( elapsed >= cycleDurationSec ) {
			elapsed = std::fmod( elapsed, cycleDurationSec );
			if ( !std::isfinite( elapsed ) || elapsed < 0.0 ) {
				elapsed = 0.0;
			}
		}
		for ( uint32_t step = 0u; step < inter.phaseCount; ++step ) {
			const double curPhaseSec = signalPhaseDurationSec( inter.phases[inter.currentPhaseIndex] );
			if ( elapsed < curPhaseSec ) {
				break;
			}
			elapsed -= curPhaseSec;
			inter.currentPhaseIndex = ( inter.currentPhaseIndex + 1u ) % inter.phaseCount;
		}
		const double finalPhaseSec = signalPhaseDurationSec( inter.phases[inter.currentPhaseIndex] );
		if ( !std::isfinite( elapsed ) || elapsed < 0.0 || elapsed >= finalPhaseSec ) {
			elapsed = 0.0;
		}
		inter.phaseElapsedSec = static_cast<float>( elapsed );
	}

	void advanceIntersections( float dtSec ) noexcept {
		const double safeDt = ( std::isfinite( dtSec ) && dtSec > 0.0f ) ? static_cast<double>( dtSec ) : 0.0;
		for ( uint32_t id = 0u; id < intersectionCount_; ++id ) {
			Intersection& inter = intersections_[id];
			if ( !inter.active || inter.controlKind != IntersectionControlKind::TrafficSignal ||
				 inter.phaseCount == 0u ) {
				continue;
			}
			normalizeAndAdvanceSignalPhase( inter, safeDt );
		}

		// Deterministic O(I + V) FIFO reservation grant for AllWayStop intersections.
		bool anyUnreservedAllWayStop = false;
		for ( uint32_t id = 0u; id < intersectionCount_; ++id ) {
			interBestVeh_[id] = kInvalidSlot;
			interBestTicket_[id] = std::numeric_limits<uint64_t>::max();
			const Intersection& inter = intersections_[id];
			if ( inter.active && inter.controlKind == IntersectionControlKind::AllWayStop &&
				 inter.reservedByVehicleId == kInvalidSlot ) {
				anyUnreservedAllWayStop = true;
			}
		}
		if ( !anyUnreservedAllWayStop ) {
			return;
		}
		for ( uint32_t vIdx = 0u; vIdx < vehicleCount_; ++vIdx ) {
			const Vehicle& v = vehicles_[vIdx];
			if ( !v.active || v.laneId >= laneCount_ || v.arrivalTicket == 0ull ||
				 v.stopDwellTimerSec < cfg_.stopSignDwellSec ) {
				continue;
			}
			const uint32_t iid = lanes_[v.laneId].intersectionId;
			if ( iid >= intersectionCount_ ) {
				continue;
			}
			const Intersection& inter = intersections_[iid];
			if ( !inter.active || inter.controlKind != IntersectionControlKind::AllWayStop ||
				 inter.reservedByVehicleId != kInvalidSlot ) {
				continue;
			}
			if ( v.arrivalTicket < interBestTicket_[iid] ) {
				interBestTicket_[iid] = v.arrivalTicket;
				interBestVeh_[iid] = vIdx;
			}
		}
		for ( uint32_t id = 0u; id < intersectionCount_; ++id ) {
			const uint32_t bestVeh = interBestVeh_[id];
			if ( bestVeh != kInvalidSlot ) {
				Intersection& inter = intersections_[id];
				inter.reservedByVehicleId = bestVeh;
				const float remOnApproach = std::max( 0.0f, lanes_[vehicles_[bestVeh].laneId].lengthM -
																vehicles_[bestVeh].distAlongLaneM );
				vehicles_[bestVeh].crossingIntersectionId = id;
				vehicles_[bestVeh].crossingClearDistM =
					remOnApproach + 2.0f * inter.boxRadiusM + vehicles_[bestVeh].lengthM;
			}
		}
	}

	void evaluateMobilLaneChanges() noexcept {
		for ( uint32_t i = 0u; i < vehicleCount_; ++i ) {
			Vehicle& v = vehicles_[i];
			if ( !v.active || v.laneId >= laneCount_ || v.laneChangeCooldownSec > 0.0f ) {
				continue;
			}
			if ( v.state != VehicleState::Cruising ) {
				continue;
			}
			const RoadLane& curLane = lanes_[v.laneId];
			if ( v.distAlongLaneM < v.lengthM + 1.5f || ( curLane.lengthM - v.distAlongLaneM ) < 8.0f ) {
				continue;
			}

			const float v0Cur = std::min( v.desiredSpeedMps, curLane.speedLimitMps );
			const LeaderInfo curLead = findLeaderOnLane( i, v.laneId, v.distAlongLaneM, false );
			const float aCur = computeIdmAccel( v.speedMps, v0Cur, curLead.gapM, curLead.speedMps );
			const LeaderInfo curFollow =
				findFollowerOnLane( i, v.laneId, v.distAlongLaneM, v.distAlongLaneM - v.lengthM );

			const uint32_t candidates[2] = { curLane.leftAdjacentLaneId, curLane.rightAdjacentLaneId };
			const float latSign[2] = { 1.0f, -1.0f };
			uint32_t bestTarget = kInvalidSlot;
			float bestIncentive = cfg_.mobilAccelThresholdMps2;
			float bestLatOffset = 0.0f;

			for ( uint32_t c = 0u; c < 2u; ++c ) {
				const uint32_t tgtId = candidates[c];
				if ( tgtId >= laneCount_ || !lanes_[tgtId].active ) {
					continue;
				}
				const RoadLane& tgtLane = lanes_[tgtId];
				if ( v.distAlongLaneM >= tgtLane.lengthM - 6.0f ) {
					continue;
				}
				const LeaderInfo newLead = findLeaderOnLane( i, tgtId, v.distAlongLaneM, false );
				const LeaderInfo newFollow =
					findFollowerOnLane( i, tgtId, v.distAlongLaneM, v.distAlongLaneM - v.lengthM );

				if ( newLead.gapM < cfg_.idmMinGapM || newFollow.gapM < cfg_.idmMinGapM ) {
					continue;
				}

				const float v0Tgt = std::min( v.desiredSpeedMps, tgtLane.speedLimitMps );
				const float aNewSelf = computeIdmAccel( v.speedMps, v0Tgt, newLead.gapM, newLead.speedMps );
				// Asymmetric MOBIL overtaking rule: never pull left into the passing lane without
				// genuine ego acceleration gain (slow vehicles stay right; fast vehicles overtake left).
				if ( c == 0u && aNewSelf <= aCur + 1e-3f ) {
					continue;
				}

				float aNewFollowBefore = 0.0f;
				float aNewFollowAfter = 0.0f;
				if ( newFollow.vehicleId != kInvalidSlot ) {
					const Vehicle& nf = vehicles_[newFollow.vehicleId];
					const float nfV0 = std::min( nf.desiredSpeedMps, tgtLane.speedLimitMps );
					const float combinedGap = newFollow.gapM + v.lengthM + newLead.gapM;
					aNewFollowBefore = computeIdmAccel( nf.speedMps, nfV0, combinedGap, newLead.speedMps );
					aNewFollowAfter = computeIdmAccel( nf.speedMps, nfV0, newFollow.gapM, v.speedMps );
					if ( aNewFollowAfter < -cfg_.mobilSafeDecelMps2 ) {
						continue;
					}
				}

				float aOldFollowBefore = 0.0f;
				float aOldFollowAfter = 0.0f;
				if ( curFollow.vehicleId != kInvalidSlot ) {
					const Vehicle& of = vehicles_[curFollow.vehicleId];
					const float ofV0 = std::min( of.desiredSpeedMps, curLane.speedLimitMps );
					const float combinedGap = curFollow.gapM + v.lengthM + curLead.gapM;
					aOldFollowBefore = computeIdmAccel( of.speedMps, ofV0, curFollow.gapM, v.speedMps );
					aOldFollowAfter = computeIdmAccel( of.speedMps, ofV0, combinedGap, curLead.speedMps );
				}

				const float incentive =
					( aNewSelf - aCur ) + cfg_.mobilPoliteness * ( ( aNewFollowAfter - aNewFollowBefore ) +
																   ( aOldFollowAfter - aOldFollowBefore ) );
				if ( incentive > bestIncentive ) {
					bestIncentive = incentive;
					bestTarget = tgtId;
					bestLatOffset = latSign[c] * tgtLane.widthM;
				}
			}

			if ( bestTarget != kInvalidSlot ) {
				v.laneId = bestTarget;
				v.lateralOffsetM = bestLatOffset;
				v.laneChangeCooldownSec = cfg_.mobilCooldownSec;
				v.state = VehicleState::ChangingLane;
				laneMaxVehicleLenM_[bestTarget] = std::max( laneMaxVehicleLenM_[bestTarget], v.lengthM );
				if ( laneChangedHead_[bestTarget] == kInvalidSlot ) {
					touchedChangedLanes_[touchedChangedLaneCount_++] = bestTarget;
				}
				vehChangedNext_[i] = laneChangedHead_[bestTarget];
				laneChangedHead_[bestTarget] = i;
			}
		}
	}

public:
	RoadTrafficSimulation() noexcept = default;

	void initialize( const CrowdsSwarmsAndMultiModalNavConfig& cfg ) {
		cfg_ = cfg;
		laneCount_ = 0u;
		intersectionCount_ = 0u;
		vehicleCount_ = 0u;
		pedestrianCount_ = 0u;
		touchedChangedLaneCount_ = 0u;
		crosswalkLaneCount_ = 0u;
		cwCellBloom_.fill( 0ull );
		cwBloomSaturated_ = false;
		pedestrianOverflowCount_ = 0ull;
		pedBucketCount_ = 0u;
		pedBucketMask_ = 0u;
		if ( !cfg_.enabled || !cfg_.enableTrafficSim ) {
			initialized_ = false;
			return;
		}
		lanes_.assign( cfg_.maxRoadLanes, RoadLane{} );
		intersections_.assign( cfg_.maxIntersections, Intersection{} );
		vehicles_.assign( cfg_.maxTrafficVehicles, Vehicle{} );
		pedestrians_.assign( cfg_.maxTrafficPedestrians, TrafficPedestrian{} );
		nextAccel_.assign( cfg_.maxTrafficVehicles, 0.0f );
		hardStopLimitM_.assign( cfg_.maxTrafficVehicles, 1.0e9f );
		leaderHardLimitM_.assign( cfg_.maxTrafficVehicles, 1.0e9f );
		leaderSpeedLimitMps_.assign( cfg_.maxTrafficVehicles, 1.0e9f );
		nextState_.assign( cfg_.maxTrafficVehicles, VehicleState::Cruising );

		laneVehicleCount_.assign( cfg_.maxRoadLanes, 0u );
		laneStart_.assign( static_cast<size_t>( cfg_.maxRoadLanes ) + 1u, 0u );
		laneWriteCursor_.assign( cfg_.maxRoadLanes, 0u );
		laneSortedVehicles_.assign( cfg_.maxTrafficVehicles, 0u );
		vehicleRankInLane_.assign( cfg_.maxTrafficVehicles, kInvalidSlot );
		laneMaxVehicleLenM_.assign( cfg_.maxRoadLanes, 0.0f );
		laneChangedHead_.assign( cfg_.maxRoadLanes, kInvalidSlot );
		vehChangedNext_.assign( cfg_.maxTrafficVehicles, kInvalidSlot );
		touchedChangedLanes_.assign( cfg_.maxRoadLanes, 0u );

		interBestVeh_.assign( cfg_.maxIntersections, kInvalidSlot );
		interBestTicket_.assign( cfg_.maxIntersections, std::numeric_limits<uint64_t>::max() );

		laneCrosswalkOccupied_.assign( cfg_.maxRoadLanes, 0u );
		crosswalkLanes_.assign( cfg_.maxRoadLanes, 0u );
		crosswalkBoxes_.assign( cfg_.maxRoadLanes, CrosswalkProximityBox{} );
		pedIsPriority_.assign( cfg_.maxTrafficPedestrians, 0u );

		pedBucketCount_ = std::bit_ceil( std::clamp<uint32_t>( cfg_.maxTrafficPedestrians * 2u, 64u, 8192u ) );
		pedBucketMask_ = pedBucketCount_ - 1u;
		pedCellCount_.assign( pedBucketCount_, 0u );
		pedCellStart_.assign( static_cast<size_t>( pedBucketCount_ ) + 1u, 0u );
		pedWriteCursor_.assign( pedBucketCount_, 0u );
		pedSortedIdx_.assign( cfg_.maxTrafficPedestrians, 0u );
		pedCellX_.assign( cfg_.maxTrafficPedestrians, 0 );
		pedCellY_.assign( cfg_.maxTrafficPedestrians, 0 );
		pedHash_.assign( cfg_.maxTrafficPedestrians, kInvalidSlot );

		initialized_ = true;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] uint32_t laneCount() const noexcept { return laneCount_; }
	[[nodiscard]] uint32_t intersectionCount() const noexcept { return intersectionCount_; }
	[[nodiscard]] uint32_t vehicleCount() const noexcept { return vehicleCount_; }
	[[nodiscard]] uint32_t pedestrianCount() const noexcept { return pedestrianCount_; }
	[[nodiscard]] uint64_t pedestrianOverflowCount() const noexcept { return pedestrianOverflowCount_; }

	[[nodiscard]] size_t allocatedBytes() const noexcept {
		using detail::vectorHeapBytes;
		return vectorHeapBytes( lanes_ ) + vectorHeapBytes( intersections_ ) + vectorHeapBytes( vehicles_ ) +
			   vectorHeapBytes( pedestrians_ ) + vectorHeapBytes( nextAccel_ ) +
			   vectorHeapBytes( hardStopLimitM_ ) + vectorHeapBytes( leaderHardLimitM_ ) +
			   vectorHeapBytes( leaderSpeedLimitMps_ ) + vectorHeapBytes( nextState_ ) +
			   vectorHeapBytes( laneVehicleCount_ ) + vectorHeapBytes( laneStart_ ) +
			   vectorHeapBytes( laneWriteCursor_ ) + vectorHeapBytes( laneSortedVehicles_ ) +
			   vectorHeapBytes( vehicleRankInLane_ ) + vectorHeapBytes( laneMaxVehicleLenM_ ) +
			   vectorHeapBytes( laneChangedHead_ ) + vectorHeapBytes( vehChangedNext_ ) +
			   vectorHeapBytes( touchedChangedLanes_ ) + vectorHeapBytes( interBestVeh_ ) +
			   vectorHeapBytes( interBestTicket_ ) + vectorHeapBytes( laneCrosswalkOccupied_ ) +
			   vectorHeapBytes( crosswalkLanes_ ) + vectorHeapBytes( crosswalkBoxes_ ) +
			   vectorHeapBytes( pedIsPriority_ ) + vectorHeapBytes( pedCellCount_ ) +
			   vectorHeapBytes( pedCellStart_ ) + vectorHeapBytes( pedWriteCursor_ ) +
			   vectorHeapBytes( pedSortedIdx_ ) + vectorHeapBytes( pedCellX_ ) +
			   vectorHeapBytes( pedCellY_ ) + vectorHeapBytes( pedHash_ );
	}

	[[nodiscard]] uint32_t addIntersection( const TrafficIntersectionDesc& desc ) noexcept {
		if ( !initialized_ || intersectionCount_ >= cfg_.maxIntersections ) {
			return kInvalidSlot;
		}
		const uint32_t id = intersectionCount_++;
		Intersection& inter = intersections_[id];
		inter = Intersection{};
		inter.centerPosM = detail::clampFiniteV3( desc.centerPosM );
		inter.boxRadiusM = ( desc.boxRadiusM > 0.0f ) ? desc.boxRadiusM : cfg_.intersectionBoxRadiusM;
		inter.controlKind = desc.controlKind;
		inter.active = true;
		return id;
	}

	bool addSignalPhase( uint32_t intersectionId, const TrafficSignalPhase& phase ) noexcept {
		if ( !initialized_ || intersectionId >= intersectionCount_ || !intersections_[intersectionId].active ) {
			return false;
		}
		Intersection& inter = intersections_[intersectionId];
		if ( inter.phaseCount >= kMaxPhasesPerIntersection ) {
			return false;
		}
		if ( !std::isfinite( phase.greenDurationSec ) || !std::isfinite( phase.yellowDurationSec ) ||
			 !std::isfinite( phase.allRedClearanceSec ) || phase.greenDurationSec < 0.0f ||
			 phase.yellowDurationSec < 0.0f || phase.allRedClearanceSec < 0.0f ) {
			return false;
		}
		TrafficSignalPhase clean{};
		clean.greenGroupMask = phase.greenGroupMask;
		clean.greenDurationSec = std::min( phase.greenDurationSec, 1.0e6f );
		clean.yellowDurationSec = std::min( phase.yellowDurationSec, 1.0e6f );
		clean.allRedClearanceSec = std::min( phase.allRedClearanceSec, 1.0e6f );
		const double totalSec = static_cast<double>( clean.greenDurationSec ) +
								static_cast<double>( clean.yellowDurationSec ) +
								static_cast<double>( clean.allRedClearanceSec );
		if ( !( totalSec >= 1.0e-3 ) ) {
			return false;
		}
		inter.phases[inter.phaseCount++] = clean;
		return true;
	}

	void setIntersectionPhase( uint32_t intersectionId, uint32_t phaseIndex,
							   float elapsedSec = 0.0f ) noexcept {
		if ( !initialized_ || intersectionId >= intersectionCount_ ) {
			return;
		}
		Intersection& inter = intersections_[intersectionId];
		if ( inter.phaseCount == 0u ) {
			return;
		}
		inter.currentPhaseIndex = phaseIndex % inter.phaseCount;
		inter.phaseElapsedSec = std::max( 0.0f, detail::finiteOr( elapsedSec, 0.0f ) );
		normalizeAndAdvanceSignalPhase( inter, 0.0 );
	}

	[[nodiscard]] SignalPhaseColor signalColorForGroup( uint32_t intersectionId,
														uint32_t signalGroupIndex ) const noexcept {
		if ( !initialized_ || intersectionId >= intersectionCount_ || !intersections_[intersectionId].active ) {
			return SignalPhaseColor::Green;
		}
		const Intersection& inter = intersections_[intersectionId];
		if ( inter.controlKind != IntersectionControlKind::TrafficSignal || inter.phaseCount == 0u ) {
			return SignalPhaseColor::Green;
		}
		const TrafficSignalPhase& p = inter.phases[inter.currentPhaseIndex];
		const uint32_t bit = ( signalGroupIndex < 32u ) ? ( 1u << signalGroupIndex ) : 0u;
		if ( ( p.greenGroupMask & bit ) == 0u ) {
			return SignalPhaseColor::Red;
		}
		if ( inter.phaseElapsedSec < p.greenDurationSec ) {
			return SignalPhaseColor::Green;
		}
		if ( inter.phaseElapsedSec < p.greenDurationSec + p.yellowDurationSec ) {
			return SignalPhaseColor::Yellow;
		}
		return SignalPhaseColor::AllRedClearance;
	}

	[[nodiscard]] uint32_t intersectionReservationHolder( uint32_t intersectionId ) const noexcept {
		if ( !initialized_ || intersectionId >= intersectionCount_ ) {
			return kInvalidSlot;
		}
		return intersections_[intersectionId].reservedByVehicleId;
	}

	[[nodiscard]] uint32_t addLane( const RoadLaneDesc& desc ) noexcept {
		if ( !initialized_ || laneCount_ >= cfg_.maxRoadLanes ) {
			return kInvalidSlot;
		}
		const uint32_t id = laneCount_++;
		RoadLane& lane = lanes_[id];
		lane = RoadLane{};
		lane.startPosM = detail::clampFiniteV3( desc.startPosM );
		lane.endPosM = detail::clampFiniteV3( desc.endPosM );
		const V3 delta{ lane.endPosM.x - lane.startPosM.x, lane.endPosM.y - lane.startPosM.y,
						lane.endPosM.z - lane.startPosM.z };
		lane.lengthM = std::max( 0.5f, std::sqrt( detail::lenSq3( delta ) ) );
		lane.dir = detail::safeNorm3( delta, V3{ 1.0f, 0.0f, 0.0f } );
		lane.rightDir = detail::safeNorm3( V3{ lane.dir.y, -lane.dir.x, 0.0f }, V3{ 0.0f, -1.0f, 0.0f } );
		lane.speedLimitMps = std::max( 0.5f, detail::finiteOr( desc.speedLimitMps, 13.9f ) );
		lane.widthM = std::max( 1.5f, detail::finiteOr( desc.widthM, 3.5f ) );
		lane.leftAdjacentLaneId = desc.leftAdjacentLaneId;
		lane.rightAdjacentLaneId = desc.rightAdjacentLaneId;
		lane.intersectionId = desc.intersectionId;
		lane.signalGroupIndex = desc.signalGroupIndex;
		lane.crosswalkDistM = desc.crosswalkDistM;
		lane.crosswalkHalfWidthM = std::max( 0.5f, detail::finiteOr( desc.crosswalkHalfWidthM, 2.0f ) );
		lane.active = true;
		if ( lane.crosswalkDistM >= 0.0f && crosswalkLaneCount_ < crosswalkLanes_.size() ) {
			crosswalkLanes_[crosswalkLaneCount_++] = id;
			const float cwCenterX = lane.startPosM.x + lane.dir.x * lane.crosswalkDistM;
			const float cwCenterY = lane.startPosM.y + lane.dir.y * lane.crosswalkDistM;
			const float hx = lane.crosswalkHalfWidthM + 0.75f;
			const float hy = lane.widthM * 0.5f + cfg_.crosswalkYieldMarginM;
			const float proxRad = std::hypot( hx, hy ) + 4.0f;
			crosswalkBoxes_[id] = CrosswalkProximityBox{ cwCenterX, cwCenterY, proxRad * proxRad };
			if ( !cwBloomSaturated_ ) {
				constexpr float kCwBloomInvCell = 1.0f / 16.0f;
				const int32_t minGx = detail::fastFloorCell( cwCenterX - proxRad, kCwBloomInvCell );
				const int32_t maxGx = detail::fastFloorCell( cwCenterX + proxRad, kCwBloomInvCell );
				const int32_t minGy = detail::fastFloorCell( cwCenterY - proxRad, kCwBloomInvCell );
				const int32_t maxGy = detail::fastFloorCell( cwCenterY + proxRad, kCwBloomInvCell );
				const int64_t span =
					static_cast<int64_t>( maxGx - minGx + 1 ) * static_cast<int64_t>( maxGy - minGy + 1 );
				if ( span > 256 ) {
					cwBloomSaturated_ = true;
				} else {
					for ( int32_t gy = minGy; gy <= maxGy; ++gy ) {
						for ( int32_t gx = minGx; gx <= maxGx; ++gx ) {
							const uint32_t bit = detail::hashCell3D( gx, gy, 0, 4095u );
							cwCellBloom_[bit >> 6u] |= ( 1ull << ( bit & 63u ) );
						}
					}
				}
			}
		}
		return id;
	}

	bool connectLanes( uint32_t fromLaneId, uint32_t toLaneId ) noexcept {
		if ( !initialized_ || fromLaneId >= laneCount_ || toLaneId >= laneCount_ ) {
			return false;
		}
		RoadLane& from = lanes_[fromLaneId];
		if ( from.outgoingCount >= kMaxOutgoingLanesPerLane ) {
			return false;
		}
		from.outgoingLanes[from.outgoingCount++] = toLaneId;
		return true;
	}

	void setAdjacentLanes( uint32_t leftLaneId, uint32_t rightLaneId ) noexcept {
		if ( !initialized_ || leftLaneId >= laneCount_ || rightLaneId >= laneCount_ ) {
			return;
		}
		lanes_[leftLaneId].rightAdjacentLaneId = rightLaneId;
		lanes_[rightLaneId].leftAdjacentLaneId = leftLaneId;
	}

	[[nodiscard]] uint32_t addVehicle( const TrafficVehicleDesc& desc ) noexcept {
		if ( !initialized_ || vehicleCount_ >= cfg_.maxTrafficVehicles || desc.laneId >= laneCount_ ||
			 !lanes_[desc.laneId].active ) {
			return kInvalidSlot;
		}
		const uint32_t id = vehicleCount_++;
		Vehicle& v = vehicles_[id];
		v = Vehicle{};
		v.laneId = desc.laneId;
		v.lengthM = std::max( 1.0f, detail::finiteOr( desc.lengthM, 4.5f ) );
		v.widthM = std::max( 0.8f, detail::finiteOr( desc.widthM, 2.0f ) );
		v.distAlongLaneM =
			std::clamp( detail::finiteOr( desc.distAlongLaneM, v.lengthM ), 0.0f, lanes_[desc.laneId].lengthM );
		v.speedMps = std::max( 0.0f, detail::finiteOr( desc.speedMps, 0.0f ) );
		v.desiredSpeedMps = std::max( 0.5f, detail::finiteOr( desc.desiredSpeedMps, 13.9f ) );
		v.outgoingChoiceIndex = desc.outgoingChoiceIndex;
		v.state = VehicleState::Cruising;
		v.active = true;
		return id;
	}

	[[nodiscard]] uint32_t addPedestrian( const TrafficPedestrian& ped ) noexcept {
		if ( !initialized_ ) {
			return kInvalidSlot;
		}
		if ( pedestrianCount_ >= cfg_.maxTrafficPedestrians ) {
			++pedestrianOverflowCount_;
			return kInvalidSlot;
		}
		const uint32_t id = pedestrianCount_++;
		pedestrians_[id] = ped;
		pedestrians_[id].posM = detail::clampFiniteV3( ped.posM );
		pedestrians_[id].velMps = detail::clampFiniteV3( ped.velMps );
		pedestrians_[id].radiusM = std::max( 0.15f, detail::finiteOr( ped.radiusM, 0.4f ) );
		return id;
	}

	void setPedestrianPosition( uint32_t pedId, V3 posM, bool active = true ) noexcept {
		if ( pedId < pedestrianCount_ ) {
			pedestrians_[pedId].posM = detail::clampFiniteV3( posM );
			pedestrians_[pedId].active = active;
		}
	}

	// Prioritizes crosswalk/roadway-proximal pedestrians over distant background pedestrians
	// and tracks exact overflow telemetry in `pedestrianOverflowCount()` (zero silent drops!).
	void syncPedestriansFromCrowd( const MassiveCrowdSwarmEngine& crowd ) noexcept {
		if ( !initialized_ || !crowd.isInitialized() ) {
			return;
		}
		pedestrianCount_ = 0u;
		pedestrianOverflowCount_ = 0ull;
		const uint32_t cap = cfg_.maxTrafficPedestrians;
		if ( cap == 0u ) {
			return;
		}
		const uint32_t n = crowd.agentCount();
		uint32_t evictCursor = 0u;
		for ( uint32_t i = 0u; i < n; ++i ) {
			const uint32_t f = crowd.agentFlags( i );
			if ( ( f & kAgentFlagActive ) == 0u || ( f & kAgentFlagPedestrian ) == 0u ) {
				continue;
			}
			const V3 pos = crowd.agentPosition( i );
			const bool isPriority = isPositionNearAnyCrosswalk( pos );
			if ( pedestrianCount_ < cap ) {
				const uint32_t slot = pedestrianCount_++;
				TrafficPedestrian& ped = pedestrians_[slot];
				ped.posM = pos;
				ped.velMps = crowd.agentVelocity( i );
				ped.radiusM = crowd.agentRadius( i );
				ped.active = true;
				pedIsPriority_[slot] = isPriority ? 1u : 0u;
			} else {
				++pedestrianOverflowCount_;
				if ( isPriority ) {
					while ( evictCursor < cap && pedIsPriority_[evictCursor] != 0u ) {
						++evictCursor;
					}
					if ( evictCursor < cap ) {
						TrafficPedestrian& ped = pedestrians_[evictCursor];
						ped.posM = pos;
						ped.velMps = crowd.agentVelocity( i );
						ped.radiusM = crowd.agentRadius( i );
						ped.active = true;
						pedIsPriority_[evictCursor] = 1u;
						++evictCursor;
					}
				}
			}
		}
	}

	[[nodiscard]] TrafficVehicleSnapshotGpu snapshotVehicle( uint32_t vehicleId ) const noexcept {
		TrafficVehicleSnapshotGpu out{};
		if ( !initialized_ || vehicleId >= vehicleCount_ || !vehicles_[vehicleId].active ) {
			return out;
		}
		const Vehicle& v = vehicles_[vehicleId];
		const RoadLane& lane = lanes_[v.laneId];
		const float centerDist = v.distAlongLaneM - 0.5f * v.lengthM;
		const V3 pos{
			lane.startPosM.x + lane.dir.x * centerDist + lane.rightDir.x * v.lateralOffsetM,
			lane.startPosM.y + lane.dir.y * centerDist + lane.rightDir.y * v.lateralOffsetM,
			lane.startPosM.z + lane.dir.z * centerDist,
		};
		out.posX = pos.x;
		out.posY = pos.y;
		out.posZ = pos.z;
		out.speedMps = v.speedMps;
		out.headingX = lane.dir.x;
		out.headingY = lane.dir.y;
		out.headingZ = lane.dir.z;
		out.lengthM = v.lengthM;
		out.laneId = v.laneId;
		out.vehicleStateAndFlags = packVehicleStateFlags( v.state, 0u );
		out.distanceAlongLaneM = v.distAlongLaneM;
		out.lateralOffsetM = v.lateralOffsetM;
		return out;
	}

	[[nodiscard]] bool hasAnyVehicleOverlap( float minClearanceM = 0.0f ) const noexcept {
		if ( !initialized_ ) {
			return false;
		}
		auto obbOverlap2D = []( const TrafficVehicleSnapshotGpu& a, float halfLenA, float halfWidA,
								const TrafficVehicleSnapshotGpu& b, float halfLenB, float halfWidB,
								float pad ) noexcept -> bool {
			const float aFx = a.headingX;
			const float aFy = a.headingY;
			const float aRx = aFy;
			const float aRy = -aFx;
			const float bFx = b.headingX;
			const float bFy = b.headingY;
			const float bRx = bFy;
			const float bRy = -bFx;
			const float dx = b.posX - a.posX;
			const float dy = b.posY - a.posY;
			const float axesX[4] = { aFx, aRx, bFx, bRx };
			const float axesY[4] = { aFy, aRy, bFy, bRy };
			const float hLA = halfLenA + 0.5f * pad;
			const float hWA = halfWidA + 0.5f * pad;
			const float hLB = halfLenB + 0.5f * pad;
			const float hWB = halfWidB + 0.5f * pad;
			for ( uint32_t ax = 0u; ax < 4u; ++ax ) {
				const float ux = axesX[ax];
				const float uy = axesY[ax];
				const float projCenter = std::fabs( dx * ux + dy * uy );
				const float rA =
					hLA * std::fabs( aFx * ux + aFy * uy ) + hWA * std::fabs( aRx * ux + aRy * uy );
				const float rB =
					hLB * std::fabs( bFx * ux + bFy * uy ) + hWB * std::fabs( bRx * ux + bRy * uy );
				if ( projCenter >= rA + rB ) {
					return false;
				}
			}
			return true;
		};
		for ( uint32_t i = 0u; i < vehicleCount_; ++i ) {
			if ( !vehicles_[i].active ) {
				continue;
			}
			const TrafficVehicleSnapshotGpu a = snapshotVehicle( i );
			for ( uint32_t j = i + 1u; j < vehicleCount_; ++j ) {
				if ( !vehicles_[j].active ) {
					continue;
				}
				if ( vehicles_[i].laneId == vehicles_[j].laneId ) {
					const float rearA = vehicles_[i].distAlongLaneM - vehicles_[i].lengthM;
					const float rearB = vehicles_[j].distAlongLaneM - vehicles_[j].lengthM;
					const bool sep = ( vehicles_[i].distAlongLaneM + minClearanceM <= rearB ) ||
									 ( vehicles_[j].distAlongLaneM + minClearanceM <= rearA );
					if ( !sep ) {
						return true;
					}
				} else {
					const TrafficVehicleSnapshotGpu b = snapshotVehicle( j );
					if ( obbOverlap2D( a, 0.5f * vehicles_[i].lengthM, 0.5f * vehicles_[i].widthM, b,
									   0.5f * vehicles_[j].lengthM, 0.5f * vehicles_[j].widthM,
									   minClearanceM ) ) {
						return true;
					}
				}
			}
		}
		return false;
	}

	void step( float dtSec ) noexcept {
		if ( !initialized_ || !std::isfinite( dtSec ) || dtSec <= 1e-6f ) {
			return;
		}
		const float safeDt = std::min( dtSec, 0.25f );

		for ( uint32_t p = 0u; p < pedestrianCount_; ++p ) {
			if ( pedestrians_[p].active ) {
				pedestrians_[p].posM.x += pedestrians_[p].velMps.x * safeDt;
				pedestrians_[p].posM.y += pedestrians_[p].velMps.y * safeDt;
				pedestrians_[p].posM.z += pedestrians_[p].velMps.z * safeDt;
			}
		}

		advanceIntersections( safeDt );
		rebuildLaneIndex();
		evaluateMobilLaneChanges();
		if ( touchedChangedLaneCount_ > 0u ) {
			rebuildLaneIndex();
		}
		updateCrosswalkOccupancy();

		// Phase 1: Synchronous IDM + Signal/Stop/Crosswalk acceleration evaluation.
		for ( uint32_t i = 0u; i < vehicleCount_; ++i ) {
			Vehicle& v = vehicles_[i];
			if ( !v.active || v.laneId >= laneCount_ ) {
				continue;
			}
			const RoadLane& lane = lanes_[v.laneId];
			const float v0 = std::min( v.desiredSpeedMps, lane.speedLimitMps );
			const LeaderInfo lead = findLeaderOnLane( i, v.laneId, v.distAlongLaneM, true );

			float minAccel = computeIdmAccel( v.speedMps, v0, lead.gapM, lead.speedMps );
			float hardStop = 1.0e9f;
			VehicleState desiredState =
				( std::fabs( v.lateralOffsetM ) > 0.05f ) ? VehicleState::ChangingLane : VehicleState::Cruising;

			// Track same-lane leader hard rear-bumper bound to strictly prevent overlap.
			leaderHardLimitM_[i] = 1.0e9f;
			leaderSpeedLimitMps_[i] = 1.0e9f;
			if ( lead.vehicleId != kInvalidSlot && vehicles_[lead.vehicleId].laneId == v.laneId ) {
				leaderHardLimitM_[i] =
					vehicles_[lead.vehicleId].distAlongLaneM - vehicles_[lead.vehicleId].lengthM - 0.1f;
				leaderSpeedLimitMps_[i] = vehicles_[lead.vehicleId].speedMps;
			}

			// Crosswalk yielding check (O(1) lookup from precomputed per-step crosswalk occupancy).
			if ( lane.crosswalkDistM >= 0.0f ) {
				const float cwStopM =
					lane.crosswalkDistM - lane.crosswalkHalfWidthM - cfg_.crosswalkYieldMarginM;
				if ( v.distAlongLaneM <= cwStopM + 0.35f && laneCrosswalkOccupied_[v.laneId] != 0u ) {
					const float gap = std::max( 0.0f, cwStopM - v.distAlongLaneM );
					const float cwAccel = computeStopTargetAccel( v.speedMps, v0, gap );
					if ( cwAccel <= minAccel ) {
						minAccel = cwAccel;
						desiredState = VehicleState::YieldingCrosswalk;
					}
					hardStop = std::min( hardStop, cwStopM );
				}
			}

			// Intersection control at end of current lane.
			if ( lane.intersectionId < intersectionCount_ && intersections_[lane.intersectionId].active ) {
				Intersection& inter = intersections_[lane.intersectionId];
				const float stopLineM = std::max( 0.0f, lane.lengthM - cfg_.signalStopMarginM );
				const float distToStop = stopLineM - v.distAlongLaneM;

				if ( inter.controlKind == IntersectionControlKind::TrafficSignal ) {
					const SignalPhaseColor color =
						signalColorForGroup( lane.intersectionId, lane.signalGroupIndex );
					const uint32_t grpBit =
						( lane.signalGroupIndex < 32u ) ? ( 1u << lane.signalGroupIndex ) : 0u;
					const bool conflictInBox = ( inter.activeCrossingCount > 0u ) &&
											   ( ( inter.activeCrossingGroupMask & grpBit ) == 0u );

					bool mustStop = false;
					if ( distToStop >= -0.2f ) {
						if ( color == SignalPhaseColor::Red || color == SignalPhaseColor::AllRedClearance ||
							 conflictInBox ) {
							mustStop = true;
						} else if ( color == SignalPhaseColor::Yellow ) {
							const float stopDist =
								( v.speedMps * v.speedMps ) / ( 2.0f * cfg_.idmComfortDecelMps2 );
							if ( distToStop >= stopDist ) {
								mustStop = true;
							}
						}
					}
					if ( mustStop ) {
						const float gap = std::max( 0.0f, distToStop );
						const float sigAccel = computeStopTargetAccel( v.speedMps, v0, gap );
						if ( sigAccel <= minAccel ) {
							minAccel = sigAccel;
							desiredState = VehicleState::StoppingForSignal;
						}
						hardStop = std::min( hardStop, stopLineM );
					}
				} else if ( inter.controlKind == IntersectionControlKind::AllWayStop ) {
					if ( inter.reservedByVehicleId == i ) {
						desiredState = VehicleState::CrossingIntersection;
					} else if ( distToStop >= -0.2f ) {
						if ( distToStop <= 6.0f && v.arrivalTicket == 0ull ) {
							v.arrivalTicket = ++inter.nextArrivalTicket;
						}
						if ( distToStop <= cfg_.idmMinGapM + 1.5f &&
							 v.speedMps <= cfg_.stopSpeedThresholdMps ) {
							v.stopDwellTimerSec += safeDt;
						}
						const float gap = std::max( 0.0f, distToStop );
						const float stopAccel = computeStopTargetAccel( v.speedMps, v0, gap );
						if ( stopAccel <= minAccel ) {
							minAccel = stopAccel;
							desiredState = VehicleState::WaitingAtStop;
						}
						hardStop = std::min( hardStop, stopLineM );
					}
				}
			}

			nextAccel_[i] = minAccel;
			hardStopLimitM_[i] = hardStop;
			nextState_[i] = desiredState;
		}

		// Phase 2: Integrate speeds, distances, lane transitions, and reservation releases.
		for ( uint32_t i = 0u; i < vehicleCount_; ++i ) {
			Vehicle& v = vehicles_[i];
			if ( !v.active || v.laneId >= laneCount_ ) {
				continue;
			}
			const float oldSpeed = v.speedMps;
			float newSpeed = std::max( 0.0f, oldSpeed + nextAccel_[i] * safeDt );
			float newDist = v.distAlongLaneM + 0.5f * ( oldSpeed + newSpeed ) * safeDt;

			if ( newDist > hardStopLimitM_[i] ) {
				newDist = hardStopLimitM_[i];
				newSpeed = 0.0f;
			}
			if ( newDist > leaderHardLimitM_[i] ) {
				newDist = std::max( v.distAlongLaneM, leaderHardLimitM_[i] );
				newSpeed = std::min( newSpeed, leaderSpeedLimitMps_[i] );
			}

			const float advanced = std::max( 0.0f, newDist - v.distAlongLaneM );
			v.speedMps = detail::finiteOr( newSpeed, 0.0f );
			v.distAlongLaneM = detail::finiteOr( newDist, v.distAlongLaneM );
			v.state = nextState_[i];
			v.laneChangeCooldownSec = std::max( 0.0f, v.laneChangeCooldownSec - safeDt );

			if ( std::fabs( v.lateralOffsetM ) > 1e-4f ) {
				const float decay =
					( lanes_[v.laneId].widthM / std::max( 0.1f, cfg_.laneChangeDurationSec ) ) * safeDt;
				if ( std::fabs( v.lateralOffsetM ) <= decay ) {
					v.lateralOffsetM = 0.0f;
				} else {
					v.lateralOffsetM -= ( v.lateralOffsetM > 0.0f ? decay : -decay );
				}
			}

			// Release intersection reservation once cleared past box radius.
			if ( v.crossingIntersectionId < intersectionCount_ ) {
				v.crossingClearDistM -= advanced;
				if ( v.crossingClearDistM <= 0.0f ) {
					Intersection& inter = intersections_[v.crossingIntersectionId];
					if ( inter.reservedByVehicleId == i ) {
						inter.reservedByVehicleId = kInvalidSlot;
					}
					if ( inter.activeCrossingCount > 0u ) {
						--inter.activeCrossingCount;
						if ( inter.activeCrossingCount == 0u ) {
							inter.activeCrossingGroupMask = 0u;
						}
					}
					v.crossingIntersectionId = kInvalidSlot;
					v.crossingClearDistM = 0.0f;
				}
			}

			// Transition onto outgoing lane when crossing lane end.
			const RoadLane& lane = lanes_[v.laneId];
			if ( v.distAlongLaneM >= lane.lengthM ) {
				if ( lane.intersectionId < intersectionCount_ && v.crossingIntersectionId == kInvalidSlot ) {
					Intersection& inter = intersections_[lane.intersectionId];
					if ( inter.controlKind == IntersectionControlKind::TrafficSignal ) {
						const uint32_t grpBit =
							( lane.signalGroupIndex < 32u ) ? ( 1u << lane.signalGroupIndex ) : 0u;
						inter.activeCrossingGroupMask |= grpBit;
						++inter.activeCrossingCount;
						v.crossingIntersectionId = lane.intersectionId;
						v.crossingGroupIndex = lane.signalGroupIndex;
						v.crossingClearDistM = 2.0f * inter.boxRadiusM + v.lengthM;
					}
				}
				if ( lane.outgoingCount > 0u ) {
					const uint32_t nextLaneId = lane.outgoingLanes[v.outgoingChoiceIndex % lane.outgoingCount];
					if ( nextLaneId < laneCount_ && lanes_[nextLaneId].active ) {
						const float overflow = v.distAlongLaneM - lane.lengthM;
						v.laneId = nextLaneId;
						v.distAlongLaneM = std::min( overflow, lanes_[nextLaneId].lengthM );
						v.arrivalTicket = 0ull;
						v.stopDwellTimerSec = 0.0f;
						v.state = VehicleState::CrossingIntersection;
					} else {
						v.distAlongLaneM = lane.lengthM;
						v.speedMps = 0.0f;
					}
				} else {
					v.distAlongLaneM = lane.lengthM;
					v.speedMps = 0.0f;
				}
			}
		}
	}
};

// 3. Hierarchical Strategic Theater / Faction AI Director

struct StrategicSectorDesc {
	V3 worldPosM{ 0.0f, 0.0f, 0.0f };
	uint32_t ownerFaction = 0u;
	bool isSupplyDepot = false;
	float strategicValue = 1.0f;
	float defenseBonus = 0.25f;
	float baseGarrisonStrength = 0.0f;
	float enemyStrength = 0.0f;
	float sensorVisibility = 0.0f;
};

struct StrategicSquadDesc {
	uint32_t factionId = 1u;
	uint32_t sectorId = 0u;
	float strength = 10.0f;
	float mobility = 1.0f;
	bool garrisonLocked = false;
};

struct StrategicOrder {
	uint32_t squadId = kInvalidSlot;
	StrategicOrderKind kind = StrategicOrderKind::Hold;
	uint32_t targetSectorId = kInvalidSlot;
	uint32_t originSectorId = kInvalidSlot;
	float utilityScore = 0.0f;
};

struct SupplyCutReport {
	uint32_t cutSectorId = kInvalidSlot;
	uint32_t severedNeighborId = kInvalidSlot;
	float cutDurationSec = 0.0f;
	bool newlyCutThisStep = false;
};

class StrategicTheaterDirector {
	struct Sector {
		V3 worldPosM{ 0.0f, 0.0f, 0.0f };
		uint32_t ownerFaction = 0u;
		bool isSupplyDepot = false;
		float strategicValue = 1.0f;
		float defenseBonus = 0.25f;
		float baseGarrisonStrength = 0.0f;
		float friendlyGarrisonStrength = 0.0f;
		float enemyStrength = 0.0f;
		float sensorVisibility = 0.0f;
		std::array<uint32_t, kMaxSectorNeighbors> neighbors{ kInvalidSlot, kInvalidSlot, kInvalidSlot,
															 kInvalidSlot, kInvalidSlot, kInvalidSlot,
															 kInvalidSlot, kInvalidSlot };
		std::array<uint8_t, kMaxSectorNeighbors> edgeBlocked{};
		uint32_t neighborCount = 0u;
		std::array<float, static_cast<size_t>( StrategicInfluenceLayer::Count )> layers{};
		bool supplied = false;
		bool previouslySupplied = false;
		bool hadSupplyLine = false;
		bool supplyCut = false;
		bool newlyCut = false;
		float supplyCutDurationSec = 0.0f;
		uint32_t hopsToDepot = kInvalidSlot;
		uint32_t severedNeighborId = kInvalidSlot;
		bool active = false;
	};

	struct Squad {
		uint32_t factionId = 1u;
		uint32_t currentSectorId = kInvalidSlot;
		float strength = 10.0f;
		float mobility = 1.0f;
		float supplyLevel01 = 1.0f;
		bool garrisonLocked = false;
		StrategicOrderKind currentOrder = StrategicOrderKind::Hold;
		uint32_t targetSectorId = kInvalidSlot;
		float orderUtilityScore = 0.0f;
		bool active = false;
	};

	CrowdsSwarmsAndMultiModalNavConfig cfg_{};
	bool initialized_ = false;
	std::vector<Sector> sectors_{};
	uint32_t sectorCount_ = 0u;
	std::vector<Squad> squads_{};
	uint32_t squadCount_ = 0u;

	// Pre-allocated zero-alloc scratch buffers.
	std::vector<std::array<float, static_cast<size_t>( StrategicInfluenceLayer::Count )>> nextLayers_{};
	std::vector<uint32_t> bfsQueue_{};
	std::vector<uint32_t> bfsDist_{};
	std::vector<float> assignedReinforce_{};

	// Per-step BFS hop cache keyed by unique occupied currentSectorId (0 allocs).
	uint32_t bfsCacheSlots_ = 0u;
	uint32_t bfsCacheStride_ = 0u;
	std::vector<uint32_t> bfsCacheDist_{};
	std::vector<uint32_t> sectorToBfsSlot_{};
	std::vector<uint32_t> bfsSlotSector_{};
	std::vector<uint32_t> bfsSlotEpoch_{};
	uint32_t bfsCacheEpoch_ = 0u;
	uint32_t bfsCacheUsedThisStep_ = 0u;

	void computeHopsFromInto( uint32_t startSector, uint32_t friendlyFaction, bool allowEnemyDest,
							  uint32_t* outDist ) noexcept {
		std::fill( outDist, outDist + sectorCount_, kInvalidSlot );
		if ( startSector >= sectorCount_ || !sectors_[startSector].active ) {
			return;
		}
		uint32_t head = 0u;
		uint32_t tail = 0u;
		outDist[startSector] = 0u;
		bfsQueue_[tail++] = startSector;

		while ( head < tail ) {
			const uint32_t u = bfsQueue_[head++];
			const Sector& su = sectors_[u];
			const uint32_t nextD = outDist[u] + 1u;
			for ( uint32_t k = 0u; k < su.neighborCount; ++k ) {
				if ( su.edgeBlocked[k] != 0u ) {
					continue;
				}
				const uint32_t v = su.neighbors[k];
				if ( v >= sectorCount_ || !sectors_[v].active || outDist[v] != kInvalidSlot ) {
					continue;
				}
				const bool friendly = ( sectors_[v].ownerFaction == friendlyFaction );
				if ( !friendly && !allowEnemyDest ) {
					continue;
				}
				outDist[v] = nextD;
				if ( friendly ) {
					bfsQueue_[tail++] = v;
				}
			}
		}
	}

	[[nodiscard]] const uint32_t* getOrComputeHops( uint32_t startSector, uint32_t friendlyFaction ) noexcept {
		if ( startSector < sectorCount_ && bfsCacheSlots_ > 0u ) {
			const uint32_t slot = sectorToBfsSlot_[startSector];
			if ( slot < bfsCacheSlots_ && bfsSlotEpoch_[slot] == bfsCacheEpoch_ &&
				 bfsSlotSector_[slot] == startSector ) {
				return &bfsCacheDist_[static_cast<size_t>( slot ) * bfsCacheStride_];
			}
			if ( bfsCacheUsedThisStep_ < bfsCacheSlots_ ) {
				const uint32_t newSlot = bfsCacheUsedThisStep_++;
				uint32_t* row = &bfsCacheDist_[static_cast<size_t>( newSlot ) * bfsCacheStride_];
				computeHopsFromInto( startSector, friendlyFaction, true, row );
				sectorToBfsSlot_[startSector] = newSlot;
				bfsSlotSector_[newSlot] = startSector;
				bfsSlotEpoch_[newSlot] = bfsCacheEpoch_;
				return row;
			}
		}
		computeHopsFromInto( startSector, friendlyFaction, true, bfsDist_.data() );
		return bfsDist_.data();
	}

	void runSupplyLineAnalysis( float dtSec, uint32_t friendlyFaction ) noexcept {
		uint32_t head = 0u;
		uint32_t tail = 0u;

		for ( uint32_t i = 0u; i < sectorCount_; ++i ) {
			Sector& s = sectors_[i];
			s.supplied = false;
			s.newlyCut = false;
			s.hopsToDepot = kInvalidSlot;
			s.severedNeighborId = kInvalidSlot;
			if ( !s.active ) {
				continue;
			}
			const bool depotOperational =
				s.isSupplyDepot && ( s.ownerFaction == friendlyFaction ) &&
				( s.enemyStrength <= std::max( 0.5f, s.friendlyGarrisonStrength * 1.5f ) );
			if ( depotOperational ) {
				s.supplied = true;
				s.hopsToDepot = 0u;
				bfsQueue_[tail++] = i;
			}
		}

		while ( head < tail ) {
			const uint32_t u = bfsQueue_[head++];
			const Sector& su = sectors_[u];
			for ( uint32_t k = 0u; k < su.neighborCount; ++k ) {
				if ( su.edgeBlocked[k] != 0u ) {
					continue;
				}
				const uint32_t v = su.neighbors[k];
				if ( v >= sectorCount_ || !sectors_[v].active || sectors_[v].supplied ) {
					continue;
				}
				Sector& sv = sectors_[v];
				if ( sv.ownerFaction != friendlyFaction ) {
					continue;
				}
				// Friendly frontline sectors under assault still receive supplies from an uncontested rear
				// link, while only non-overmatched sectors can relay supply convoys further forward.
				sv.supplied = true;
				sv.hopsToDepot = su.hopsToDepot + 1u;
				const bool canRelay =
					( sv.enemyStrength <= std::max( 0.5f, sv.friendlyGarrisonStrength * 1.5f ) );
				if ( canRelay ) {
					bfsQueue_[tail++] = v;
				}
			}
		}

		for ( uint32_t i = 0u; i < sectorCount_; ++i ) {
			Sector& s = sectors_[i];
			if ( !s.active ) {
				continue;
			}
			if ( s.ownerFaction != friendlyFaction ) {
				s.hadSupplyLine = false;
			} else if ( s.supplied ) {
				s.hadSupplyLine = true;
			}
			s.supplyCut = ( s.ownerFaction == friendlyFaction ) && !s.supplied;
			if ( s.supplyCut ) {
				s.newlyCut = s.previouslySupplied;
				s.supplyCutDurationSec += dtSec;
				for ( uint32_t k = 0u; k < s.neighborCount; ++k ) {
					const uint32_t nb = s.neighbors[k];
					if ( nb >= sectorCount_ || !sectors_[nb].active ) {
						continue;
					}
					if ( s.edgeBlocked[k] != 0u || sectors_[nb].ownerFaction != friendlyFaction ||
						 sectors_[nb].enemyStrength > sectors_[nb].friendlyGarrisonStrength * 1.5f ) {
						s.severedNeighborId = nb;
						break;
					}
				}
			} else {
				s.supplyCutDurationSec = 0.0f;
			}
			s.previouslySupplied = s.supplied;
		}
	}

	void diffuseInfluenceLayers( float dtSec, uint32_t friendlyFaction ) noexcept {
		constexpr size_t kThreat = static_cast<size_t>( StrategicInfluenceLayer::Threat );
		constexpr size_t kControl = static_cast<size_t>( StrategicInfluenceLayer::Control );
		constexpr size_t kSupply = static_cast<size_t>( StrategicInfluenceLayer::Supply );
		constexpr size_t kVis = static_cast<size_t>( StrategicInfluenceLayer::Visibility );

		// Rate-independent per-second graph-Laplacian diffusion with CFL-bounded substepping:
		//   du_i/dt = ratePerSec * (mean_neighbors(u_i) - u_i) - decay_L * u_i
		// Enforces diff <= 0.5 per substep (monotonic discrete maximum principle without checkerboard
		// oscillation) and converges across arbitrary tick rates (2 Hz .. 120+ Hz) with zero heap allocs.
		const float ratePerSec = std::max( 0.0f, cfg_.strategicDiffusionRate );
		const float cflMaxDt = ( ratePerSec > 1e-6f ) ? ( 0.25f / ratePerSec ) : dtSec;
		const float maxSubDt = std::min( 0.025f, cflMaxDt );
		const uint32_t substeps = std::clamp(
			static_cast<uint32_t>( std::ceil( dtSec / std::max( maxSubDt, 1e-4f ) ) ), 1u, 64u );
		const float subDt = dtSec / static_cast<float>( substeps );
		const float diff = std::clamp( 1.0f - std::exp( -ratePerSec * subDt ), 0.0f, 0.5f );
		const float decays[4] = {
			std::exp( -cfg_.strategicThreatDecayPerSec * subDt ),
			std::exp( -cfg_.strategicControlDecayPerSec * subDt ),
			std::exp( -cfg_.strategicSupplyDecayPerSec * subDt ),
			std::exp( -cfg_.strategicVisibilityDecayPerSec * subDt ),
		};

		for ( uint32_t stepIdx = 0u; stepIdx < substeps; ++stepIdx ) {
			for ( uint32_t i = 0u; i < sectorCount_; ++i ) {
				Sector& s = sectors_[i];
				if ( !s.active ) {
					continue;
				}
				s.layers[kThreat] = std::max( s.layers[kThreat], s.enemyStrength );
				if ( s.ownerFaction == friendlyFaction ) {
					s.layers[kControl] =
						std::max( s.layers[kControl], s.friendlyGarrisonStrength + 0.25f * s.strategicValue );
				} else if ( s.ownerFaction != 0u ) {
					s.layers[kControl] = std::min( s.layers[kControl], -std::max( 1.0f, s.enemyStrength ) );
				}
				if ( s.isSupplyDepot && s.supplied ) {
					s.layers[kSupply] = 1.0f;
				} else if ( s.supplyCut ) {
					s.layers[kSupply] =
						std::max( 0.0f, s.layers[kSupply] - cfg_.strategicSupplyCutDepletionPerSec * subDt );
				} else if ( s.supplied ) {
					s.layers[kSupply] = std::max( s.layers[kSupply],
												  1.0f / ( 1.0f + 0.15f * static_cast<float>( s.hopsToDepot ) ) );
				}
				const float ownVis =
					( s.ownerFaction == friendlyFaction && s.friendlyGarrisonStrength > 0.0f ) ? 1.0f : 0.0f;
				s.layers[kVis] =
					std::clamp( std::max( s.layers[kVis], std::max( ownVis, s.sensorVisibility ) ), 0.0f, 1.0f );
			}

			for ( uint32_t i = 0u; i < sectorCount_; ++i ) {
				const Sector& s = sectors_[i];
				if ( !s.active ) {
					continue;
				}
				for ( size_t L = 0u; L < 4u; ++L ) {
					float nbSum = 0.0f;
					uint32_t nbCount = 0u;
					for ( uint32_t k = 0u; k < s.neighborCount; ++k ) {
						if ( s.edgeBlocked[k] != 0u ) {
							continue;
						}
						const uint32_t nb = s.neighbors[k];
						if ( nb >= sectorCount_ || !sectors_[nb].active ) {
							continue;
						}
						if ( L == kSupply && ( !s.supplied || !sectors_[nb].supplied ) ) {
							continue;
						}
						nbSum += sectors_[nb].layers[L];
						++nbCount;
					}
					const float blended =
						( nbCount > 0u )
							? ( ( 1.0f - diff ) * s.layers[L] + diff * ( nbSum / static_cast<float>( nbCount ) ) )
							: s.layers[L];
					float v = blended * decays[L];
					if ( L == kSupply || L == kVis ) {
						v = std::clamp( v, 0.0f, 1.0f );
					} else if ( L == kThreat ) {
						v = std::clamp( v, 0.0f, 1.0e6f );
					} else {
						v = std::clamp( v, -1.0e6f, 1.0e6f );
					}
					nextLayers_[i][L] = detail::finiteOr( v, 0.0f );
				}
				if ( s.isSupplyDepot && s.supplied ) {
					nextLayers_[i][kSupply] = 1.0f;
				}
				if ( s.supplyCut ) {
					nextLayers_[i][kSupply] = std::min( nextLayers_[i][kSupply], s.layers[kSupply] );
				}
			}

			for ( uint32_t i = 0u; i < sectorCount_; ++i ) {
				if ( sectors_[i].active ) {
					sectors_[i].layers = nextLayers_[i];
				}
			}
		}
	}

	void evaluateSquadOrders( float dtSec, uint32_t friendlyFaction ) noexcept {
		constexpr size_t kThreat = static_cast<size_t>( StrategicInfluenceLayer::Threat );
		constexpr size_t kControl = static_cast<size_t>( StrategicInfluenceLayer::Control );

		std::fill( assignedReinforce_.begin(), assignedReinforce_.begin() + sectorCount_, 0.0f );
		if ( ++bfsCacheEpoch_ == 0u ) {
			std::fill( bfsSlotEpoch_.begin(), bfsSlotEpoch_.end(), 0u );
			bfsCacheEpoch_ = 1u;
		}
		bfsCacheUsedThisStep_ = 0u;

		uint32_t totalCutSectors = 0u;
		for ( uint32_t i = 0u; i < sectorCount_; ++i ) {
			if ( sectors_[i].active && sectors_[i].supplyCut && sectors_[i].hadSupplyLine ) {
				++totalCutSectors;
			}
		}

		for ( uint32_t sqIdx = 0u; sqIdx < squadCount_; ++sqIdx ) {
			Squad& sq = squads_[sqIdx];
			if ( !sq.active || sq.factionId != friendlyFaction || sq.currentSectorId >= sectorCount_ ||
				 !sectors_[sq.currentSectorId].active ) {
				continue;
			}

			const Sector& cur = sectors_[sq.currentSectorId];
			if ( cur.supplied ) {
				sq.supplyLevel01 = std::min( 1.0f, sq.supplyLevel01 + 0.5f * dtSec );
			} else if ( cur.supplyCut ) {
				sq.supplyLevel01 =
					std::max( 0.0f, sq.supplyLevel01 - cfg_.strategicSupplyCutDepletionPerSec * dtSec );
			}

			if ( sq.garrisonLocked ) {
				sq.currentOrder = StrategicOrderKind::Hold;
				sq.targetSectorId = sq.currentSectorId;
				sq.orderUtilityScore = cur.strategicValue;
				continue;
			}

			StrategicOrderKind bestOrder = StrategicOrderKind::Hold;
			uint32_t bestTarget = sq.currentSectorId;
			const float matchableThreat = std::min( cur.enemyStrength, cur.friendlyGarrisonStrength );
			float bestScore = cur.strategicValue * 0.4f * ( 1.0f + cur.defenseBonus ) + matchableThreat * 0.5f;
			if ( sq.currentOrder == StrategicOrderKind::Hold && sq.targetSectorId == sq.currentSectorId ) {
				bestScore += cfg_.strategicOrderHysteresisBonus;
			}

			// 1. Retreat evaluation when heavily overmatched or supply-starved.
			const bool overmatched = cur.enemyStrength > std::max( 0.1f, cur.friendlyGarrisonStrength ) *
															 cfg_.strategicRetreatOvermatchRatio;
			const bool starved = cur.supplyCut && ( sq.supplyLevel01 <= cfg_.strategicRetreatSupplyThreshold );
			if ( overmatched || starved ) {
				uint32_t bestSafe = kInvalidSlot;
				float bestSafeMetric = -1.0e9f;
				for ( uint32_t k = 0u; k < cur.neighborCount; ++k ) {
					if ( cur.edgeBlocked[k] != 0u ) {
						continue;
					}
					const uint32_t nb = cur.neighbors[k];
					if ( nb >= sectorCount_ || !sectors_[nb].active ||
						 sectors_[nb].ownerFaction != friendlyFaction ) {
						continue;
					}
					const Sector& sn = sectors_[nb];
					const float safeMetric = ( sn.supplied ? 5.0f : 0.0f ) + sn.layers[kControl] * 0.25f -
											 sn.layers[kThreat] - sn.enemyStrength;
					if ( safeMetric > bestSafeMetric ) {
						bestSafeMetric = safeMetric;
						bestSafe = nb;
					}
				}
				if ( bestSafe != kInvalidSlot ) {
					const float overRatio = cur.enemyStrength / std::max( 0.1f, cur.friendlyGarrisonStrength );
					float retreatScore = 8.0f + overRatio * 4.0f + ( starved ? 8.0f : 0.0f );
					if ( sq.currentOrder == StrategicOrderKind::Retreat && sq.targetSectorId == bestSafe ) {
						retreatScore += cfg_.strategicOrderHysteresisBonus;
					}
					if ( retreatScore > bestScore ) {
						bestScore = retreatScore;
						bestOrder = StrategicOrderKind::Retreat;
						bestTarget = bestSafe;
					}
				}
			}

			// Cached shortest hop table per unique occupied currentSectorId for this step.
			const uint32_t* hops = getOrComputeHops( sq.currentSectorId, friendlyFaction );

			// 2. Reinforce threatened friendly sectors.
			for ( uint32_t tgt = 0u; tgt < sectorCount_; ++tgt ) {
				if ( tgt == sq.currentSectorId || !sectors_[tgt].active || hops[tgt] == kInvalidSlot ) {
					continue;
				}
				const Sector& st = sectors_[tgt];
				if ( st.ownerFaction != friendlyFaction ) {
					continue;
				}
				const float threatSignal = st.enemyStrength + st.layers[kThreat];
				const float curThreat = cur.enemyStrength + cur.layers[kThreat];
				if ( threatSignal <= 0.25f || threatSignal <= curThreat + 0.1f ) {
					continue;
				}
				const float effectiveFriend = st.friendlyGarrisonStrength + assignedReinforce_[tgt];
				const float deficit = std::max( 0.0f, threatSignal - effectiveFriend * 0.8f );
				if ( deficit <= 0.05f ) {
					continue;
				}
				float score = cfg_.strategicReinforceThreatWeight * ( deficit + st.layers[kThreat] * 0.4f ) +
							  st.strategicValue * 0.5f - 0.35f * static_cast<float>( hops[tgt] );
				if ( sq.currentOrder == StrategicOrderKind::Reinforce && sq.targetSectorId == tgt ) {
					score += cfg_.strategicOrderHysteresisBonus;
				}
				if ( score > bestScore ) {
					bestScore = score;
					bestOrder = StrategicOrderKind::Reinforce;
					bestTarget = tgt;
				}
			}

			// 3. ReconnectSupply: strike enemy/contested sector bridging supplied and cut networks.
			if ( totalCutSectors > 0u ) {
				for ( uint32_t choke = 0u; choke < sectorCount_; ++choke ) {
					if ( !sectors_[choke].active || hops[choke] == kInvalidSlot ) {
						continue;
					}
					const Sector& sc = sectors_[choke];
					const bool hostileOrInterdicted = ( sc.ownerFaction != friendlyFaction ) ||
													  ( sc.enemyStrength > sc.friendlyGarrisonStrength * 1.5f );
					if ( !hostileOrInterdicted ) {
						continue;
					}
					bool touchesSupplied = false;
					bool touchesCut = false;
					for ( uint32_t k = 0u; k < sc.neighborCount; ++k ) {
						const uint32_t nb = sc.neighbors[k];
						if ( nb >= sectorCount_ || !sectors_[nb].active ) {
							continue;
						}
						if ( sectors_[nb].supplied ) {
							touchesSupplied = true;
						}
						if ( sectors_[nb].supplyCut && sectors_[nb].hadSupplyLine ) {
							touchesCut = true;
						}
					}
					if ( touchesSupplied && touchesCut ) {
						float score = cfg_.strategicReconnectSupplyBonus *
										  ( 1.0f + static_cast<float>( totalCutSectors ) ) +
									  sc.strategicValue * 0.4f - 0.3f * static_cast<float>( hops[choke] );
						if ( sq.currentOrder == StrategicOrderKind::ReconnectSupply &&
							 sq.targetSectorId == choke ) {
							score += cfg_.strategicOrderHysteresisBonus;
						}
						if ( score > bestScore ) {
							bestScore = score;
							bestOrder = StrategicOrderKind::ReconnectSupply;
							bestTarget = choke;
						}
					}
				}
			}

			// 4. Flank & 5. Encircle against adjacent/nearby enemy sectors.
			for ( uint32_t enemySec = 0u; enemySec < sectorCount_; ++enemySec ) {
				const Sector& se = sectors_[enemySec];
				if ( !se.active || se.ownerFaction == friendlyFaction || se.ownerFaction == 0u ) {
					continue;
				}
				if ( hops[enemySec] == kInvalidSlot || hops[enemySec] > 2u ) {
					continue;
				}
				uint32_t friendlyNeighbors = 0u;
				uint32_t openEnemyNeighbors = 0u;
				uint32_t sealingSector = kInvalidSlot;
				bool canFlankFromCurrent = false;
				float bestFlankFactor = 0.0f;

				const V3 curToEnemy = detail::safeNorm3(
					V3{ cur.worldPosM.x - se.worldPosM.x, cur.worldPosM.y - se.worldPosM.y, 0.0f } );
				bool curAdjacentToEnemy = false;
				for ( uint32_t k = 0u; k < se.neighborCount; ++k ) {
					if ( se.edgeBlocked[k] != 0u ) {
						continue;
					}
					const uint32_t nb = se.neighbors[k];
					if ( nb >= sectorCount_ || !sectors_[nb].active ) {
						continue;
					}
					if ( nb == sq.currentSectorId ) {
						curAdjacentToEnemy = true;
					}
					if ( sectors_[nb].ownerFaction == friendlyFaction ) {
						++friendlyNeighbors;
					} else {
						++openEnemyNeighbors;
						if ( hops[nb] != kInvalidSlot && hops[nb] <= 2u ) {
							sealingSector = nb;
						}
					}
				}

				if ( curAdjacentToEnemy ) {
					for ( uint32_t k = 0u; k < se.neighborCount; ++k ) {
						const uint32_t nb = se.neighbors[k];
						if ( nb >= sectorCount_ || nb == sq.currentSectorId || !sectors_[nb].active ) {
							continue;
						}
						if ( sectors_[nb].ownerFaction == friendlyFaction &&
							 sectors_[nb].friendlyGarrisonStrength > 0.0f ) {
							const V3 otherDir =
								detail::safeNorm3( V3{ sectors_[nb].worldPosM.x - se.worldPosM.x,
													   sectors_[nb].worldPosM.y - se.worldPosM.y, 0.0f } );
							const float d = detail::dot3( curToEnemy, otherDir );
							if ( d < 0.25f ) {
								canFlankFromCurrent = true;
								bestFlankFactor = std::max( bestFlankFactor, 0.5f * ( 1.0f - d ) );
							}
						}
					}
				}

				if ( canFlankFromCurrent && sq.strength >= se.enemyStrength * 0.4f ) {
					float flankScore =
						cfg_.strategicFlankBonus * bestFlankFactor * sq.mobility + se.strategicValue * 0.5f;
					if ( sq.currentOrder == StrategicOrderKind::Flank && sq.targetSectorId == enemySec ) {
						flankScore += cfg_.strategicOrderHysteresisBonus;
					}
					if ( flankScore > bestScore ) {
						bestScore = flankScore;
						bestOrder = StrategicOrderKind::Flank;
						bestTarget = enemySec;
					}
				}

				if ( friendlyNeighbors >= 2u && openEnemyNeighbors == 1u && sealingSector != kInvalidSlot ) {
					float encircleScore = cfg_.strategicEncircleBonus * sq.mobility + se.strategicValue * 0.5f +
										  0.25f * static_cast<float>( friendlyNeighbors ) -
										  0.25f * static_cast<float>( hops[sealingSector] );
					if ( sq.currentOrder == StrategicOrderKind::Encircle &&
						 sq.targetSectorId == sealingSector ) {
						encircleScore += cfg_.strategicOrderHysteresisBonus;
					}
					if ( encircleScore > bestScore ) {
						bestScore = encircleScore;
						bestOrder = StrategicOrderKind::Encircle;
						bestTarget = sealingSector;
					}
				}
			}

			sq.currentOrder = bestOrder;
			sq.targetSectorId = bestTarget;
			sq.orderUtilityScore = detail::finiteOr( bestScore, 0.0f );
			if ( bestOrder == StrategicOrderKind::Reinforce && bestTarget < sectorCount_ ) {
				assignedReinforce_[bestTarget] += sq.strength;
			}
		}
	}

public:
	StrategicTheaterDirector() noexcept = default;

	void initialize( const CrowdsSwarmsAndMultiModalNavConfig& cfg ) {
		cfg_ = cfg;
		sectorCount_ = 0u;
		squadCount_ = 0u;
		if ( !cfg_.enabled || !cfg_.enableStrategicDirector ) {
			initialized_ = false;
			return;
		}
		sectors_.assign( cfg_.maxStrategicSectors, Sector{} );
		squads_.assign( cfg_.maxStrategicSquads, Squad{} );
		nextLayers_.assign( cfg_.maxStrategicSectors, std::array<float, 4>{} );
		bfsQueue_.assign( cfg_.maxStrategicSectors, 0u );
		bfsDist_.assign( cfg_.maxStrategicSectors, kInvalidSlot );
		assignedReinforce_.assign( cfg_.maxStrategicSectors, 0.0f );

		bfsCacheSlots_ = std::min<uint32_t>( cfg_.maxStrategicSectors, 64u );
		bfsCacheStride_ = cfg_.maxStrategicSectors;
		bfsCacheDist_.assign( static_cast<size_t>( bfsCacheSlots_ ) * bfsCacheStride_, kInvalidSlot );
		sectorToBfsSlot_.assign( cfg_.maxStrategicSectors, kInvalidSlot );
		bfsSlotSector_.assign( bfsCacheSlots_, kInvalidSlot );
		bfsSlotEpoch_.assign( bfsCacheSlots_, 0u );
		bfsCacheEpoch_ = 0u;
		bfsCacheUsedThisStep_ = 0u;
		initialized_ = true;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] uint32_t sectorCount() const noexcept { return sectorCount_; }
	[[nodiscard]] uint32_t squadCount() const noexcept { return squadCount_; }

	[[nodiscard]] size_t allocatedBytes() const noexcept {
		using detail::vectorHeapBytes;
		return vectorHeapBytes( sectors_ ) + vectorHeapBytes( squads_ ) + vectorHeapBytes( nextLayers_ ) +
			   vectorHeapBytes( bfsQueue_ ) + vectorHeapBytes( bfsDist_ ) +
			   vectorHeapBytes( assignedReinforce_ ) + vectorHeapBytes( bfsCacheDist_ ) +
			   vectorHeapBytes( sectorToBfsSlot_ ) + vectorHeapBytes( bfsSlotSector_ ) +
			   vectorHeapBytes( bfsSlotEpoch_ );
	}

	[[nodiscard]] uint32_t addSector( const StrategicSectorDesc& desc ) noexcept {
		if ( !initialized_ || sectorCount_ >= cfg_.maxStrategicSectors ) {
			return kInvalidSlot;
		}
		const uint32_t id = sectorCount_++;
		Sector& s = sectors_[id];
		s = Sector{};
		s.worldPosM = detail::clampFiniteV3( desc.worldPosM );
		s.ownerFaction = desc.ownerFaction;
		s.isSupplyDepot = desc.isSupplyDepot;
		s.strategicValue = std::max( 0.0f, detail::finiteOr( desc.strategicValue, 1.0f ) );
		s.defenseBonus = std::clamp( detail::finiteOr( desc.defenseBonus, 0.25f ), 0.0f, 3.0f );
		s.baseGarrisonStrength = std::max( 0.0f, detail::finiteOr( desc.baseGarrisonStrength, 0.0f ) );
		s.friendlyGarrisonStrength = s.baseGarrisonStrength;
		s.enemyStrength = std::max( 0.0f, detail::finiteOr( desc.enemyStrength, 0.0f ) );
		s.sensorVisibility = detail::clamp01( desc.sensorVisibility );
		s.layers[static_cast<size_t>( StrategicInfluenceLayer::Supply )] = desc.isSupplyDepot ? 1.0f : 0.0f;
		s.active = true;
		return id;
	}

	bool connectSectors( uint32_t a, uint32_t b, bool bidirectional = true ) noexcept {
		if ( !initialized_ || a >= sectorCount_ || b >= sectorCount_ || a == b ) {
			return false;
		}
		auto addDirected = [&]( uint32_t u, uint32_t v ) noexcept -> bool {
			Sector& su = sectors_[u];
			for ( uint32_t k = 0u; k < su.neighborCount; ++k ) {
				if ( su.neighbors[k] == v ) {
					return true;
				}
			}
			if ( su.neighborCount >= kMaxSectorNeighbors ) {
				return false;
			}
			su.neighbors[su.neighborCount] = v;
			su.edgeBlocked[su.neighborCount] = 0u;
			++su.neighborCount;
			return true;
		};
		const bool okA = addDirected( a, b );
		const bool okB = bidirectional ? addDirected( b, a ) : true;
		return okA && okB;
	}

	void setSectorLinkBlocked( uint32_t a, uint32_t b, bool blocked, bool bidirectional = true ) noexcept {
		if ( !initialized_ || a >= sectorCount_ || b >= sectorCount_ ) {
			return;
		}
		auto mark = [&]( uint32_t u, uint32_t v ) noexcept {
			Sector& su = sectors_[u];
			for ( uint32_t k = 0u; k < su.neighborCount; ++k ) {
				if ( su.neighbors[k] == v ) {
					su.edgeBlocked[k] = blocked ? 1u : 0u;
				}
			}
		};
		mark( a, b );
		if ( bidirectional ) {
			mark( b, a );
		}
	}

	void setSectorEnemyStrength( uint32_t sectorId, float enemyStrength ) noexcept {
		if ( sectorId < sectorCount_ ) {
			sectors_[sectorId].enemyStrength = std::max( 0.0f, detail::finiteOr( enemyStrength, 0.0f ) );
		}
	}

	void setSectorOwner( uint32_t sectorId, uint32_t ownerFaction ) noexcept {
		if ( sectorId < sectorCount_ ) {
			if ( sectors_[sectorId].ownerFaction != ownerFaction ) {
				sectors_[sectorId].ownerFaction = ownerFaction;
				sectors_[sectorId].previouslySupplied = false;
				sectors_[sectorId].hadSupplyLine = false;
			}
		}
	}

	[[nodiscard]] uint32_t addSquad( const StrategicSquadDesc& desc ) noexcept {
		if ( !initialized_ || squadCount_ >= cfg_.maxStrategicSquads || desc.sectorId >= sectorCount_ ) {
			return kInvalidSlot;
		}
		const uint32_t id = squadCount_++;
		Squad& sq = squads_[id];
		sq = Squad{};
		sq.factionId = desc.factionId;
		sq.currentSectorId = desc.sectorId;
		sq.strength = std::max( 0.0f, detail::finiteOr( desc.strength, 10.0f ) );
		sq.mobility = std::max( 0.1f, detail::finiteOr( desc.mobility, 1.0f ) );
		sq.garrisonLocked = desc.garrisonLocked;
		sq.targetSectorId = desc.sectorId;
		sq.active = true;
		return id;
	}

	void setSquadSupply( uint32_t squadId, float supply01 ) noexcept {
		if ( squadId < squadCount_ ) {
			squads_[squadId].supplyLevel01 = detail::clamp01( supply01 );
		}
	}

	void step( float dtSec, uint32_t friendlyFactionId = 1u ) noexcept {
		if ( !initialized_ || sectorCount_ == 0u || !std::isfinite( dtSec ) || dtSec <= 1e-6f ) {
			return;
		}
		const float safeDt = std::min( dtSec, 1.0f );

		for ( uint32_t i = 0u; i < sectorCount_; ++i ) {
			sectors_[i].friendlyGarrisonStrength = sectors_[i].baseGarrisonStrength;
		}
		for ( uint32_t s = 0u; s < squadCount_; ++s ) {
			const Squad& sq = squads_[s];
			if ( sq.active && sq.factionId == friendlyFactionId && sq.currentSectorId < sectorCount_ ) {
				sectors_[sq.currentSectorId].friendlyGarrisonStrength += sq.strength;
			}
		}

		runSupplyLineAnalysis( safeDt, friendlyFactionId );
		diffuseInfluenceLayers( safeDt, friendlyFactionId );
		evaluateSquadOrders( safeDt, friendlyFactionId );
	}

	[[nodiscard]] float sectorInfluence( uint32_t sectorId, StrategicInfluenceLayer layer ) const noexcept {
		if ( !initialized_ || sectorId >= sectorCount_ ) {
			return 0.0f;
		}
		return sectors_[sectorId].layers[static_cast<size_t>( layer )];
	}

	[[nodiscard]] bool isSectorSupplyCut( uint32_t sectorId ) const noexcept {
		return ( initialized_ && sectorId < sectorCount_ ) ? sectors_[sectorId].supplyCut : false;
	}

	[[nodiscard]] SupplyCutReport supplyCutReport( uint32_t sectorId ) const noexcept {
		SupplyCutReport r{};
		if ( !initialized_ || sectorId >= sectorCount_ || !sectors_[sectorId].supplyCut ) {
			return r;
		}
		r.cutSectorId = sectorId;
		r.severedNeighborId = sectors_[sectorId].severedNeighborId;
		r.cutDurationSec = sectors_[sectorId].supplyCutDurationSec;
		r.newlyCutThisStep = sectors_[sectorId].newlyCut;
		return r;
	}

	[[nodiscard]] StrategicOrder squadOrder( uint32_t squadId ) const noexcept {
		StrategicOrder o{};
		if ( !initialized_ || squadId >= squadCount_ || !squads_[squadId].active ) {
			return o;
		}
		o.squadId = squadId;
		o.kind = squads_[squadId].currentOrder;
		o.targetSectorId = squads_[squadId].targetSectorId;
		o.originSectorId = squads_[squadId].currentSectorId;
		o.utilityScore = squads_[squadId].orderUtilityScore;
		return o;
	}

	[[nodiscard]] StrategicSectorSnapshotGpu snapshotSector( uint32_t sectorId ) const noexcept {
		StrategicSectorSnapshotGpu out{};
		if ( !initialized_ || sectorId >= sectorCount_ || !sectors_[sectorId].active ) {
			return out;
		}
		const Sector& s = sectors_[sectorId];
		out.threat = s.layers[static_cast<size_t>( StrategicInfluenceLayer::Threat )];
		out.control = s.layers[static_cast<size_t>( StrategicInfluenceLayer::Control )];
		out.supply = s.layers[static_cast<size_t>( StrategicInfluenceLayer::Supply )];
		out.visibility = s.layers[static_cast<size_t>( StrategicInfluenceLayer::Visibility )];
		out.garrisonStrength = s.friendlyGarrisonStrength;
		out.enemyStrength = s.enemyStrength;
		out.ownerFaction = s.ownerFaction;
		uint32_t sf = kSectorFlagNone;
		if ( s.isSupplyDepot ) {
			sf |= kSectorFlagSupplyDepot;
		}
		if ( s.supplied ) {
			sf |= kSectorFlagSupplied;
		}
		if ( s.supplyCut ) {
			sf |= kSectorFlagSupplyCut;
		}
		if ( s.enemyStrength > 0.0f && s.friendlyGarrisonStrength > 0.0f ) {
			sf |= kSectorFlagContested;
		}
		if ( out.threat > 0.25f ) {
			sf |= kSectorFlagThreatened;
		}
		out.sectorFlags = sf;
		return out;
	}
};

// 4. 3D Aerial/Underwater Sparse Octree + Unified Multi-Modal Off-Mesh Nav

struct ModalityCostProfile {
	std::array<float, static_cast<size_t>( NavModality::Count )> multipliers{ 1.0f, 1.6f, 1.4f, 1.25f, 2.2f,
																			  2.6f, 0.8f, 0.5f, 0.9f,  0.9f };

	[[nodiscard]] static ModalityCostProfile
	fromConfig( const CrowdsSwarmsAndMultiModalNavConfig& cfg ) noexcept {
		ModalityCostProfile p{};
		p.multipliers[static_cast<size_t>( NavModality::GroundWalk )] = cfg.costMultGroundWalk;
		p.multipliers[static_cast<size_t>( NavModality::LadderClimb )] = cfg.costMultLadderClimb;
		p.multipliers[static_cast<size_t>( NavModality::LedgeClimb )] = cfg.costMultLedgeClimb;
		p.multipliers[static_cast<size_t>( NavModality::WallRun )] = cfg.costMultWallRun;
		p.multipliers[static_cast<size_t>( NavModality::Swim )] = cfg.costMultSwim;
		p.multipliers[static_cast<size_t>( NavModality::Dive )] = cfg.costMultDive;
		p.multipliers[static_cast<size_t>( NavModality::Flight )] = cfg.costMultFlight;
		p.multipliers[static_cast<size_t>( NavModality::PortalJump )] = cfg.costMultPortalJump;
		p.multipliers[static_cast<size_t>( NavModality::VehicleEmbark )] = cfg.costMultVehicleEmbark;
		p.multipliers[static_cast<size_t>( NavModality::VehicleDisembark )] = cfg.costMultVehicleDisembark;
		return p;
	}

	[[nodiscard]] float multiplier( NavModality m ) const noexcept {
		const size_t idx = static_cast<size_t>( m );
		return ( idx < multipliers.size() ) ? std::max( 0.01f, multipliers[idx] ) : 1.0f;
	}
};

struct MultiModalEdgeDesc {
	uint32_t fromNode = kInvalidSlot;
	uint32_t toNode = kInvalidSlot;
	NavModality modality = NavModality::GroundWalk;
	uint32_t extraCapabilities = kNavCapNone;
	float baseCost = 0.0f; // <= 0 auto-computes Euclidean distance
	float traversalTimeSec = 0.0f;
	float minClearanceM = 0.0f; // 0 = unconstrained
	bool bidirectional = false;
};

class MultiModalNavigation3D {
	struct OctreeNode {
		uint32_t firstChild = kInvalidSlot;
		uint32_t parent = kInvalidSlot;
		float centerX = 0.0f;
		float centerY = 0.0f;
		float centerZ = 0.0f;
		float halfExtent = 64.0f;
		uint8_t depth = 0u;
		OctreeMedium medium = OctreeMedium::Air;
		uint8_t pad0 = 0u;
		uint8_t pad1 = 0u;
	};

	struct GraphNode {
		V3 posM{ 0.0f, 0.0f, 0.0f };
		NavModality domainModality = NavModality::GroundWalk;
		uint32_t zoneId = 0u;
		uint32_t firstOutEdge = kInvalidSlot;
		bool active = false;
	};

	struct GraphEdge {
		uint32_t fromNode = kInvalidSlot;
		uint32_t toNode = kInvalidSlot;
		uint32_t nextOutEdge = kInvalidSlot;
		NavModality modality = NavModality::GroundWalk;
		uint32_t requiredCapabilities = kNavCapGroundWalk;
		float baseCost = 0.0f;
		float traversalTimeSec = 0.0f;
		float minClearanceM = 0.0f;
		bool enabled = true;
	};

	CrowdsSwarmsAndMultiModalNavConfig cfg_{};
	bool initialized_ = false;

	// Sparse 3D Octree storage + intrusive 8-node child-block free-list + zero-alloc A* scratch.
	V3 octOriginM_{ 0.0f, 0.0f, 0.0f };
	float octExtentM_ = 128.0f;
	float minLeafSizeM_ = 4.0f;
	uint32_t octMaxDepth_ = 5u;
	std::vector<OctreeNode> octNodes_{};
	uint32_t octAllocatedCount_ = 0u;
	uint32_t octLiveNodeCount_ = 0u;
	uint32_t freeOctBlockHead_ = kInvalidSlot;

	std::vector<uint32_t> octWorkStack_{};
	std::vector<uint32_t> octReclaimStack_{};
	std::vector<float> octGScore_{};
	std::vector<uint32_t> octParent_{};
	std::vector<uint32_t> octVisitStamp_{};
	std::vector<uint32_t> octClosedStamp_{};
	std::vector<uint32_t> octHeapPos_{};
	std::vector<uint32_t> octHeapNodes_{};
	std::vector<float> octHeapF_{};
	std::vector<V3> octRawWaypoints_{};
	uint32_t octQueryStamp_ = 0u;

	// Multi-Modal Off-Mesh Graph storage + zero-alloc A* scratch.
	std::vector<GraphNode> graphNodes_{};
	uint32_t graphNodeCount_ = 0u;
	std::vector<GraphEdge> graphEdges_{};
	uint32_t graphEdgeCount_ = 0u;
	uint32_t portalEdgeCount_ = 0u;
	uint32_t customCostEdgeCount_ = 0u;

	std::vector<float> graphGScore_{};
	std::vector<uint32_t> graphParentNode_{};
	std::vector<uint32_t> graphParentEdge_{};
	std::vector<uint32_t> graphVisitStamp_{};
	std::vector<uint32_t> graphClosedStamp_{};
	std::vector<uint32_t> graphHeapPos_{};
	std::vector<uint32_t> graphHeapNodes_{};
	std::vector<float> graphHeapF_{};
	std::vector<uint32_t> graphReverseNodes_{};
	std::vector<uint32_t> graphReverseEdges_{};
	uint32_t graphQueryStamp_ = 0u;

	static bool aabbOverlaps( float cX, float cY, float cZ, float h, V3 bMin, V3 bMax ) noexcept {
		return ( cX + h > bMin.x ) && ( cX - h < bMax.x ) && ( cY + h > bMin.y ) && ( cY - h < bMax.y ) &&
			   ( cZ + h > bMin.z ) && ( cZ - h < bMax.z );
	}

	static bool aabbContained( float cX, float cY, float cZ, float h, V3 bMin, V3 bMax ) noexcept {
		return ( cX - h >= bMin.x ) && ( cX + h <= bMax.x ) && ( cY - h >= bMin.y ) && ( cY + h <= bMax.y ) &&
			   ( cZ - h >= bMin.z ) && ( cZ + h <= bMax.z );
	}

	void octHeapSiftUp( uint32_t pos ) noexcept {
		while ( pos > 0u ) {
			const uint32_t p = ( pos - 1u ) >> 1u;
			if ( octHeapF_[p] <= octHeapF_[pos] ) {
				break;
			}
			std::swap( octHeapNodes_[p], octHeapNodes_[pos] );
			std::swap( octHeapF_[p], octHeapF_[pos] );
			octHeapPos_[octHeapNodes_[p]] = p;
			octHeapPos_[octHeapNodes_[pos]] = pos;
			pos = p;
		}
	}

	void octHeapSiftDown( uint32_t pos, uint32_t size ) noexcept {
		for ( ;; ) {
			const uint32_t l = ( pos << 1u ) + 1u;
			const uint32_t r = l + 1u;
			uint32_t s = pos;
			if ( l < size && octHeapF_[l] < octHeapF_[s] ) {
				s = l;
			}
			if ( r < size && octHeapF_[r] < octHeapF_[s] ) {
				s = r;
			}
			if ( s == pos ) {
				break;
			}
			std::swap( octHeapNodes_[s], octHeapNodes_[pos] );
			std::swap( octHeapF_[s], octHeapF_[pos] );
			octHeapPos_[octHeapNodes_[s]] = s;
			octHeapPos_[octHeapNodes_[pos]] = pos;
			pos = s;
		}
	}

	void graphHeapSiftUp( uint32_t pos ) noexcept {
		while ( pos > 0u ) {
			const uint32_t p = ( pos - 1u ) >> 1u;
			if ( graphHeapF_[p] <= graphHeapF_[pos] ) {
				break;
			}
			std::swap( graphHeapNodes_[p], graphHeapNodes_[pos] );
			std::swap( graphHeapF_[p], graphHeapF_[pos] );
			graphHeapPos_[graphHeapNodes_[p]] = p;
			graphHeapPos_[graphHeapNodes_[pos]] = pos;
			pos = p;
		}
	}

	void graphHeapSiftDown( uint32_t pos, uint32_t size ) noexcept {
		for ( ;; ) {
			const uint32_t l = ( pos << 1u ) + 1u;
			const uint32_t r = l + 1u;
			uint32_t s = pos;
			if ( l < size && graphHeapF_[l] < graphHeapF_[s] ) {
				s = l;
			}
			if ( r < size && graphHeapF_[r] < graphHeapF_[s] ) {
				s = r;
			}
			if ( s == pos ) {
				break;
			}
			std::swap( graphHeapNodes_[s], graphHeapNodes_[pos] );
			std::swap( graphHeapF_[s], graphHeapF_[pos] );
			graphHeapPos_[graphHeapNodes_[s]] = s;
			graphHeapPos_[graphHeapNodes_[pos]] = pos;
			pos = s;
		}
	}

	void reclaimOctreeSubtree( uint32_t firstChild ) noexcept {
		if ( firstChild == kInvalidSlot ) {
			return;
		}
		uint32_t rTop = 0u;
		octReclaimStack_[rTop++] = firstChild;
		while ( rTop > 0u ) {
			const uint32_t blockBase = octReclaimStack_[--rTop];
			for ( uint32_t oct = 0u; oct < 8u; ++oct ) {
				OctreeNode& ch = octNodes_[blockBase + oct];
				if ( ch.firstChild != kInvalidSlot ) {
					if ( rTop < octReclaimStack_.size() ) {
						octReclaimStack_[rTop++] = ch.firstChild;
					}
					ch.firstChild = kInvalidSlot;
				}
			}
			// Store intrusive free-list link in blockBase's parent slot.
			octNodes_[blockBase].parent = freeOctBlockHead_;
			octNodes_[blockBase].firstChild = kInvalidSlot;
			freeOctBlockHead_ = blockBase;
			if ( octLiveNodeCount_ >= 8u ) {
				octLiveNodeCount_ -= 8u;
			}
		}
	}

	[[nodiscard]] uint32_t allocOctreeChildBlock() noexcept {
		if ( freeOctBlockHead_ != kInvalidSlot ) {
			const uint32_t base = freeOctBlockHead_;
			freeOctBlockHead_ = octNodes_[base].parent;
			octLiveNodeCount_ += 8u;
			return base;
		}
		if ( octAllocatedCount_ + 8u > cfg_.octreeMaxNodes ) {
			return kInvalidSlot;
		}
		const uint32_t base = octAllocatedCount_;
		octAllocatedCount_ += 8u;
		octLiveNodeCount_ += 8u;
		return base;
	}

	[[nodiscard]] bool isBoxPassable( V3 bMin, V3 bMax, uint32_t allowedMediaMask ) const noexcept {
		if ( octLiveNodeCount_ == 0u ) {
			return false;
		}
		std::array<uint32_t, 128> stack{};
		uint32_t top = 0u;
		stack[top++] = 0u;
		while ( top > 0u ) {
			const uint32_t idx = stack[--top];
			const OctreeNode& n = octNodes_[idx];
			if ( !aabbOverlaps( n.centerX, n.centerY, n.centerZ, n.halfExtent, bMin, bMax ) ) {
				continue;
			}
			if ( n.firstChild == kInvalidSlot ) {
				if ( ( octreeMediumBit( n.medium ) & allowedMediaMask ) == 0u ) {
					return false;
				}
			} else {
				for ( uint32_t c = 0u; c < 8u && top < stack.size(); ++c ) {
					stack[top++] = n.firstChild + c;
				}
			}
		}
		return true;
	}

	[[nodiscard]] bool isLeafPassable( uint32_t leafIdx, uint32_t allowedMediaMask,
									   float agentRadiusM ) const noexcept {
		const OctreeNode& n = octNodes_[leafIdx];
		if ( ( octreeMediumBit( n.medium ) & allowedMediaMask ) == 0u ) {
			return false;
		}
		if ( agentRadiusM <= n.halfExtent ) {
			return true;
		}
		const V3 bMin{ n.centerX - agentRadiusM, n.centerY - agentRadiusM, n.centerZ - agentRadiusM };
		const V3 bMax{ n.centerX + agentRadiusM, n.centerY + agentRadiusM, n.centerZ + agentRadiusM };
		return isBoxPassable( bMin, bMax, allowedMediaMask );
	}

	// Octree-aware 3D clearance raycast: skips isBoxPassable when strictly inside a passable leaf
	// and jumps directly across large passable leaves to their shrunk inner-AABB exit plane.
	[[nodiscard]] bool hasClearLine3D( V3 a, V3 b, uint32_t allowedMediaMask,
									   float agentRadiusM ) const noexcept {
		const V3 delta{ b.x - a.x, b.y - a.y, b.z - a.z };
		const float dist = std::sqrt( detail::lenSq3( delta ) );
		const float r = std::max( 0.05f, agentRadiusM );
		const float safeInset = ( r > 0.05f ) ? r : 0.0f;
		const float baseStep = std::max( 0.25f, minLeafSizeM_ * 0.45f );

		if ( dist <= 1e-6f ) {
			const uint32_t leaf = locateOctreeLeaf( a );
			if ( leaf == kInvalidSlot ||
				 ( octreeMediumBit( octNodes_[leaf].medium ) & allowedMediaMask ) == 0u ) {
				return false;
			}
			if ( r > 0.05f ) {
				const OctreeNode& n = octNodes_[leaf];
				const float minMargin = std::min(
					n.halfExtent - std::fabs( a.x - n.centerX ),
					std::min( n.halfExtent - std::fabs( a.y - n.centerY ),
							  n.halfExtent - std::fabs( a.z - n.centerZ ) ) );
				if ( minMargin < r ) {
					return isBoxPassable( V3{ a.x - r, a.y - r, a.z - r }, V3{ a.x + r, a.y + r, a.z + r },
										  allowedMediaMask );
				}
			}
			return true;
		}

		const float invDist = 1.0f / dist;
		const V3 dir{ delta.x * invDist, delta.y * invDist, delta.z * invDist };
		const uint32_t maxIters = static_cast<uint32_t>( std::ceil( dist / baseStep ) ) + 8u;
		float curDist = 0.0f;

		for ( uint32_t iter = 0u; iter < maxIters; ++iter ) {
			const bool atEnd = ( curDist >= dist );
			const V3 p = atEnd ? b : V3{ a.x + dir.x * curDist, a.y + dir.y * curDist, a.z + dir.z * curDist };
			const uint32_t leaf = locateOctreeLeaf( p );
			if ( leaf == kInvalidSlot ||
				 ( octreeMediumBit( octNodes_[leaf].medium ) & allowedMediaMask ) == 0u ) {
				return false;
			}
			const OctreeNode& n = octNodes_[leaf];
			const float mx = n.halfExtent - std::fabs( p.x - n.centerX );
			const float my = n.halfExtent - std::fabs( p.y - n.centerY );
			const float mz = n.halfExtent - std::fabs( p.z - n.centerZ );
			const float minFaceMargin = std::min( mx, std::min( my, mz ) );

			if ( r > 0.05f && minFaceMargin < r ) {
				const V3 bMin{ p.x - r, p.y - r, p.z - r };
				const V3 bMax{ p.x + r, p.y + r, p.z + r };
				if ( !isBoxPassable( bMin, bMax, allowedMediaMask ) ) {
					return false;
				}
			}
			if ( atEnd ) {
				return true;
			}

			float stepAdvance = baseStep;
			if ( minFaceMargin >= safeInset ) {
				const float innerH = n.halfExtent - safeInset;
				float tExit = dist - curDist;
				auto clampAxisExit = [&]( float posC, float centerC, float dirC ) noexcept {
					if ( dirC > 1e-8f ) {
						tExit = std::min( tExit, std::max( 0.0f, ( ( centerC + innerH ) - posC ) / dirC ) );
					} else if ( dirC < -1e-8f ) {
						tExit = std::min( tExit, std::max( 0.0f, ( ( centerC - innerH ) - posC ) / dirC ) );
					}
				};
				clampAxisExit( p.x, n.centerX, dir.x );
				clampAxisExit( p.y, n.centerY, dir.y );
				clampAxisExit( p.z, n.centerZ, dir.z );
				stepAdvance = std::max( baseStep, tExit );
			}
			curDist = std::min( dist, curDist + stepAdvance );
		}
		return false;
	}

	template <class EmitFn> void forEachFaceNeighborLeaf( uint32_t leafIdx, EmitFn&& emit ) const noexcept {
		const OctreeNode& u = octNodes_[leafIdx];
		const float eps = minLeafSizeM_ * 0.1f;
		const float inset = std::min( u.halfExtent * 0.1f, eps );
		std::array<uint32_t, 128> stack{};

		for ( uint32_t face = 0u; face < 6u; ++face ) {
			const uint32_t axis = face >> 1u;
			const float sign = ( ( face & 1u ) == 0u ) ? -1.0f : 1.0f;

			float minC[3] = { u.centerX - u.halfExtent + inset, u.centerY - u.halfExtent + inset,
							  u.centerZ - u.halfExtent + inset };
			float maxC[3] = { u.centerX + u.halfExtent - inset, u.centerY + u.halfExtent - inset,
							  u.centerZ + u.halfExtent - inset };
			const float uCenter[3] = { u.centerX, u.centerY, u.centerZ };
			const float plane = uCenter[axis] + sign * u.halfExtent;
			if ( sign > 0.0f ) {
				minC[axis] = plane + eps * 0.25f;
				maxC[axis] = plane + eps * 0.75f;
			} else {
				minC[axis] = plane - eps * 0.75f;
				maxC[axis] = plane - eps * 0.25f;
			}
			const V3 slabMin{ minC[0], minC[1], minC[2] };
			const V3 slabMax{ maxC[0], maxC[1], maxC[2] };

			uint32_t top = 0u;
			stack[top++] = 0u;
			while ( top > 0u ) {
				const uint32_t idx = stack[--top];
				const OctreeNode& n = octNodes_[idx];
				if ( !aabbOverlaps( n.centerX, n.centerY, n.centerZ, n.halfExtent, slabMin, slabMax ) ) {
					continue;
				}
				if ( n.firstChild == kInvalidSlot ) {
					if ( idx != leafIdx ) {
						emit( idx );
					}
				} else {
					for ( uint32_t c = 0u; c < 8u && top < stack.size(); ++c ) {
						stack[top++] = n.firstChild + c;
					}
				}
			}
		}
	}

	bool addDirectedEdgeInternal( uint32_t fromNode, uint32_t toNode, NavModality modality, uint32_t extraCaps,
								  float baseCost, float traversalTimeSec, float minClearanceM ) noexcept {
		if ( graphEdgeCount_ >= cfg_.multiModalMaxEdges ) {
			return false;
		}
		const uint32_t eid = graphEdgeCount_++;
		GraphEdge& e = graphEdges_[eid];
		e = GraphEdge{};
		e.fromNode = fromNode;
		e.toNode = toNode;
		e.nextOutEdge = graphNodes_[fromNode].firstOutEdge;
		e.modality = modality;
		e.requiredCapabilities = navModalityBit( modality ) | extraCaps;
		e.baseCost = std::max( 0.0f, detail::finiteOr( baseCost, 0.0f ) );
		e.traversalTimeSec = std::max( 0.0f, detail::finiteOr( traversalTimeSec, 0.0f ) );
		e.minClearanceM = std::max( 0.0f, detail::finiteOr( minClearanceM, 0.0f ) );
		e.enabled = true;
		graphNodes_[fromNode].firstOutEdge = eid;

		if ( modality == NavModality::PortalJump ) {
			++portalEdgeCount_;
		}
		if ( e.baseCost > 0.0f ) {
			++customCostEdgeCount_;
		}
		return true;
	}

public:
	MultiModalNavigation3D() noexcept = default;

	void initialize( const CrowdsSwarmsAndMultiModalNavConfig& cfg,
					 V3 octreeOriginM = V3{ 0.0f, 0.0f, 0.0f } ) {
		cfg_ = cfg;
		octAllocatedCount_ = 0u;
		octLiveNodeCount_ = 0u;
		freeOctBlockHead_ = kInvalidSlot;
		graphNodeCount_ = 0u;
		graphEdgeCount_ = 0u;
		portalEdgeCount_ = 0u;
		customCostEdgeCount_ = 0u;
		octQueryStamp_ = 0u;
		graphQueryStamp_ = 0u;

		if ( !cfg_.enabled || !cfg_.enableMultiModalNav ) {
			initialized_ = false;
			return;
		}

		octOriginM_ = detail::clampFiniteV3( octreeOriginM );
		octExtentM_ = cfg_.octreeWorldExtentM;
		octMaxDepth_ = cfg_.octreeMaxDepth;
		minLeafSizeM_ = octExtentM_ / static_cast<float>( 1u << octMaxDepth_ );

		octNodes_.assign( cfg_.octreeMaxNodes, OctreeNode{} );
		octWorkStack_.assign( std::max<uint32_t>( cfg_.octreeMaxNodes, 128u ), 0u );
		octReclaimStack_.assign( std::max<uint32_t>( cfg_.octreeMaxNodes / 8u + 8u, 64u ), 0u );
		octGScore_.assign( cfg_.octreeMaxNodes, 0.0f );
		octParent_.assign( cfg_.octreeMaxNodes, kInvalidSlot );
		octVisitStamp_.assign( cfg_.octreeMaxNodes, 0u );
		octClosedStamp_.assign( cfg_.octreeMaxNodes, 0u );
		octHeapPos_.assign( cfg_.octreeMaxNodes, kInvalidSlot );
		octHeapNodes_.assign( cfg_.octreeMaxNodes, 0u );
		octHeapF_.assign( cfg_.octreeMaxNodes, 0.0f );
		octRawWaypoints_.assign( cfg_.octreeMaxPathWaypoints, V3{ 0.0f, 0.0f, 0.0f } );

		resetOctree( OctreeMedium::Air );

		graphNodes_.assign( cfg_.multiModalMaxNodes, GraphNode{} );
		graphEdges_.assign( cfg_.multiModalMaxEdges, GraphEdge{} );
		graphGScore_.assign( cfg_.multiModalMaxNodes, 0.0f );
		graphParentNode_.assign( cfg_.multiModalMaxNodes, kInvalidSlot );
		graphParentEdge_.assign( cfg_.multiModalMaxNodes, kInvalidSlot );
		graphVisitStamp_.assign( cfg_.multiModalMaxNodes, 0u );
		graphClosedStamp_.assign( cfg_.multiModalMaxNodes, 0u );
		graphHeapPos_.assign( cfg_.multiModalMaxNodes, kInvalidSlot );
		graphHeapNodes_.assign( cfg_.multiModalMaxNodes, 0u );
		graphHeapF_.assign( cfg_.multiModalMaxNodes, 0.0f );
		graphReverseNodes_.assign( cfg_.multiModalMaxPathSteps, kInvalidSlot );
		graphReverseEdges_.assign( cfg_.multiModalMaxPathSteps, kInvalidSlot );

		initialized_ = true;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] uint32_t octreeNodeCount() const noexcept { return octLiveNodeCount_; }
	[[nodiscard]] uint32_t graphNodeCount() const noexcept { return graphNodeCount_; }
	[[nodiscard]] uint32_t graphEdgeCount() const noexcept { return graphEdgeCount_; }
	[[nodiscard]] float minOctreeLeafSizeM() const noexcept { return minLeafSizeM_; }

	[[nodiscard]] size_t allocatedBytes() const noexcept {
		using detail::vectorHeapBytes;
		return vectorHeapBytes( octNodes_ ) + vectorHeapBytes( octWorkStack_ ) +
			   vectorHeapBytes( octReclaimStack_ ) + vectorHeapBytes( octGScore_ ) +
			   vectorHeapBytes( octParent_ ) + vectorHeapBytes( octVisitStamp_ ) +
			   vectorHeapBytes( octClosedStamp_ ) + vectorHeapBytes( octHeapPos_ ) +
			   vectorHeapBytes( octHeapNodes_ ) + vectorHeapBytes( octHeapF_ ) +
			   vectorHeapBytes( octRawWaypoints_ ) + vectorHeapBytes( graphNodes_ ) +
			   vectorHeapBytes( graphEdges_ ) + vectorHeapBytes( graphGScore_ ) +
			   vectorHeapBytes( graphParentNode_ ) + vectorHeapBytes( graphParentEdge_ ) +
			   vectorHeapBytes( graphVisitStamp_ ) + vectorHeapBytes( graphClosedStamp_ ) +
			   vectorHeapBytes( graphHeapPos_ ) + vectorHeapBytes( graphHeapNodes_ ) +
			   vectorHeapBytes( graphHeapF_ ) + vectorHeapBytes( graphReverseNodes_ ) +
			   vectorHeapBytes( graphReverseEdges_ );
	}

	void resetOctree( OctreeMedium defaultMedium = OctreeMedium::Air ) noexcept {
		if ( octNodes_.empty() ) {
			return;
		}
		octAllocatedCount_ = 1u;
		octLiveNodeCount_ = 1u;
		freeOctBlockHead_ = kInvalidSlot;
		const float half = 0.5f * octExtentM_;
		OctreeNode& root = octNodes_[0];
		root = OctreeNode{};
		root.centerX = octOriginM_.x + half;
		root.centerY = octOriginM_.y + half;
		root.centerZ = octOriginM_.z + half;
		root.halfExtent = half;
		root.depth = 0u;
		root.medium = defaultMedium;
	}

	[[nodiscard]] NavErrorCode markOctreeBoxMedium( V3 boxMinM, V3 boxMaxM, OctreeMedium medium ) noexcept {
		if ( !initialized_ || octLiveNodeCount_ == 0u ) {
			return NavErrorCode::NotInitialized;
		}
		if ( !std::isfinite( boxMinM.x ) || !std::isfinite( boxMinM.y ) || !std::isfinite( boxMinM.z ) ||
			 !std::isfinite( boxMaxM.x ) || !std::isfinite( boxMaxM.y ) || !std::isfinite( boxMaxM.z ) ) {
			return NavErrorCode::InvalidCoordinates;
		}
		const V3 bMin{ std::min( boxMinM.x, boxMaxM.x ), std::min( boxMinM.y, boxMaxM.y ),
					   std::min( boxMinM.z, boxMaxM.z ) };
		const V3 bMax{ std::max( boxMinM.x, boxMaxM.x ), std::max( boxMinM.y, boxMaxM.y ),
					   std::max( boxMinM.z, boxMaxM.z ) };

		constexpr uint32_t kPostVisitBit = 0x80000000u;
		uint32_t top = 0u;
		octWorkStack_[top++] = 0u;
		while ( top > 0u ) {
			const uint32_t entry = octWorkStack_[--top];
			if ( ( entry & kPostVisitBit ) != 0u ) {
				// Post-order coalesce: collapse homogeneous 8-leaf sibling blocks and reclaim to free-list.
				const uint32_t idx = entry & ~kPostVisitBit;
				OctreeNode& n = octNodes_[idx];
				if ( n.firstChild != kInvalidSlot ) {
					const uint32_t base = n.firstChild;
					const OctreeMedium m0 = octNodes_[base].medium;
					bool canCollapse = ( octNodes_[base].firstChild == kInvalidSlot );
					for ( uint32_t oct = 1u; oct < 8u && canCollapse; ++oct ) {
						const OctreeNode& ch = octNodes_[base + oct];
						if ( ch.firstChild != kInvalidSlot || ch.medium != m0 ) {
							canCollapse = false;
						}
					}
					if ( canCollapse ) {
						n.medium = m0;
						n.firstChild = kInvalidSlot;
						reclaimOctreeSubtree( base );
					}
				}
				continue;
			}

			const uint32_t idx = entry;
			OctreeNode& n = octNodes_[idx];
			if ( !aabbOverlaps( n.centerX, n.centerY, n.centerZ, n.halfExtent, bMin, bMax ) ) {
				continue;
			}
			if ( aabbContained( n.centerX, n.centerY, n.centerZ, n.halfExtent, bMin, bMax ) ) {
				if ( n.firstChild != kInvalidSlot ) {
					const uint32_t oldFirst = n.firstChild;
					n.firstChild = kInvalidSlot;
					reclaimOctreeSubtree( oldFirst );
				}
				n.medium = medium;
				continue;
			}
			if ( n.depth >= octMaxDepth_ ) {
				if ( medium == OctreeMedium::SolidObstacle ) {
					n.medium = OctreeMedium::SolidObstacle;
				} else if ( n.centerX >= bMin.x && n.centerX <= bMax.x && n.centerY >= bMin.y &&
							n.centerY <= bMax.y && n.centerZ >= bMin.z && n.centerZ <= bMax.z ) {
					n.medium = medium;
				}
				continue;
			}
			if ( n.firstChild == kInvalidSlot ) {
				if ( n.medium == medium ) {
					continue;
				}
				const uint32_t base = allocOctreeChildBlock();
				if ( base == kInvalidSlot ) {
					return NavErrorCode::CapacityExceeded;
				}
				n.firstChild = base;
				const float childHalf = 0.5f * n.halfExtent;
				const uint8_t childDepth = static_cast<uint8_t>( n.depth + 1u );
				for ( uint32_t oct = 0u; oct < 8u; ++oct ) {
					OctreeNode& ch = octNodes_[base + oct];
					ch = OctreeNode{};
					ch.parent = idx;
					ch.centerX = n.centerX + ( ( ( oct & 1u ) != 0u ) ? childHalf : -childHalf );
					ch.centerY = n.centerY + ( ( ( oct & 2u ) != 0u ) ? childHalf : -childHalf );
					ch.centerZ = n.centerZ + ( ( ( oct & 4u ) != 0u ) ? childHalf : -childHalf );
					ch.halfExtent = childHalf;
					ch.depth = childDepth;
					ch.medium = n.medium;
				}
			}
			if ( top < octWorkStack_.size() ) {
				octWorkStack_[top++] = idx | kPostVisitBit;
			}
			for ( uint32_t oct = 0u; oct < 8u; ++oct ) {
				if ( top < octWorkStack_.size() ) {
					octWorkStack_[top++] = n.firstChild + oct;
				}
			}
		}
		return NavErrorCode::Ok;
	}

	[[nodiscard]] NavErrorCode setWaterSurfaceZ( float waterSurfaceZM ) noexcept {
		if ( !initialized_ ) {
			return NavErrorCode::NotInitialized;
		}
		if ( !std::isfinite( waterSurfaceZM ) ) {
			return NavErrorCode::InvalidCoordinates;
		}
		const V3 wMin = octOriginM_;
		const V3 wMax{ octOriginM_.x + octExtentM_, octOriginM_.y + octExtentM_,
					   std::clamp( waterSurfaceZM, octOriginM_.z, octOriginM_.z + octExtentM_ ) };
		if ( wMax.z <= wMin.z ) {
			return NavErrorCode::Ok;
		}
		return markOctreeBoxMedium( wMin, wMax, OctreeMedium::Water );
	}

	[[nodiscard]] uint32_t locateOctreeLeaf( V3 posM ) const noexcept {
		if ( !initialized_ || octLiveNodeCount_ == 0u || !std::isfinite( posM.x ) || !std::isfinite( posM.y ) ||
			 !std::isfinite( posM.z ) ) {
			return kInvalidSlot;
		}
		if ( posM.x < octOriginM_.x || posM.x > octOriginM_.x + octExtentM_ || posM.y < octOriginM_.y ||
			 posM.y > octOriginM_.y + octExtentM_ || posM.z < octOriginM_.z ||
			 posM.z > octOriginM_.z + octExtentM_ ) {
			return kInvalidSlot;
		}
		uint32_t idx = 0u;
		while ( octNodes_[idx].firstChild != kInvalidSlot ) {
			const OctreeNode& n = octNodes_[idx];
			const uint32_t oct = ( posM.x >= n.centerX ? 1u : 0u ) | ( posM.y >= n.centerY ? 2u : 0u ) |
								 ( posM.z >= n.centerZ ? 4u : 0u );
			idx = n.firstChild + oct;
		}
		return idx;
	}

	[[nodiscard]] OctreeMedium sampleOctreeMedium( V3 posM ) const noexcept {
		const uint32_t leaf = locateOctreeLeaf( posM );
		return ( leaf != kInvalidSlot ) ? octNodes_[leaf].medium : OctreeMedium::SolidObstacle;
	}

	// Zero-allocation 3D Sparse Octree A* with LOS string-pulling for aerial & underwater agents.
	[[nodiscard]] NavErrorCode findPath3D( V3 startM, V3 goalM, uint32_t allowedMediaMask, float agentRadiusM,
										   std::span<V3> outWaypoints, uint32_t& outCount,
										   float& outPathLengthM ) noexcept {
		outCount = 0u;
		outPathLengthM = 0.0f;
		if ( !initialized_ ) {
			return NavErrorCode::NotInitialized;
		}
		if ( !std::isfinite( startM.x ) || !std::isfinite( startM.y ) || !std::isfinite( startM.z ) ||
			 !std::isfinite( goalM.x ) || !std::isfinite( goalM.y ) || !std::isfinite( goalM.z ) ) {
			return NavErrorCode::InvalidCoordinates;
		}
		const uint32_t startLeaf = locateOctreeLeaf( startM );
		const uint32_t goalLeaf = locateOctreeLeaf( goalM );
		if ( startLeaf == kInvalidSlot || goalLeaf == kInvalidSlot ) {
			return NavErrorCode::InvalidCoordinates;
		}
		const float safeRad = std::max( 0.0f, detail::finiteOr( agentRadiusM, 0.0f ) );
		if ( !isLeafPassable( startLeaf, allowedMediaMask, safeRad ) ) {
			return NavErrorCode::StartBlocked;
		}
		if ( !isLeafPassable( goalLeaf, allowedMediaMask, safeRad ) ) {
			return NavErrorCode::GoalBlocked;
		}
		if ( startLeaf == goalLeaf ) {
			if ( outWaypoints.size() < 2u ) {
				return NavErrorCode::OutputBufferFull;
			}
			outWaypoints[0] = startM;
			outWaypoints[1] = goalM;
			outCount = 2u;
			outPathLengthM = detail::dist3( startM, goalM );
			return NavErrorCode::Ok;
		}

		if ( ++octQueryStamp_ == 0u ) {
			std::fill( octVisitStamp_.begin(), octVisitStamp_.end(), 0u );
			std::fill( octClosedStamp_.begin(), octClosedStamp_.end(), 0u );
			octQueryStamp_ = 1u;
		}
		const uint32_t stamp = octQueryStamp_;
		uint32_t heapSize = 0u;

		octVisitStamp_[startLeaf] = stamp;
		octGScore_[startLeaf] = 0.0f;
		octParent_[startLeaf] = kInvalidSlot;
		const V3 startCenter{ octNodes_[startLeaf].centerX, octNodes_[startLeaf].centerY,
							  octNodes_[startLeaf].centerZ };
		octHeapNodes_[0] = startLeaf;
		octHeapF_[0] = detail::dist3( startCenter, goalM );
		octHeapPos_[startLeaf] = 0u;
		heapSize = 1u;

		bool found = false;
		while ( heapSize > 0u ) {
			const uint32_t u = octHeapNodes_[0];
			octHeapPos_[u] = kInvalidSlot;
			--heapSize;
			if ( heapSize > 0u ) {
				octHeapNodes_[0] = octHeapNodes_[heapSize];
				octHeapF_[0] = octHeapF_[heapSize];
				octHeapPos_[octHeapNodes_[0]] = 0u;
				octHeapSiftDown( 0u, heapSize );
			}
			octClosedStamp_[u] = stamp;

			if ( u == goalLeaf ) {
				found = true;
				break;
			}

			const V3 uPos{ octNodes_[u].centerX, octNodes_[u].centerY, octNodes_[u].centerZ };
			const float uG = octGScore_[u];

			forEachFaceNeighborLeaf( u, [&]( uint32_t v ) noexcept {
				if ( octClosedStamp_[v] == stamp ) {
					return;
				}
				if ( !isLeafPassable( v, allowedMediaMask, safeRad ) ) {
					return;
				}
				const V3 vPos{ octNodes_[v].centerX, octNodes_[v].centerY, octNodes_[v].centerZ };
				const float candG = uG + detail::dist3( uPos, vPos );
				if ( octVisitStamp_[v] != stamp ) {
					octVisitStamp_[v] = stamp;
					octGScore_[v] = candG;
					octParent_[v] = u;
					const float f = candG + detail::dist3( vPos, goalM );
					octHeapNodes_[heapSize] = v;
					octHeapF_[heapSize] = f;
					octHeapPos_[v] = heapSize;
					octHeapSiftUp( heapSize );
					++heapSize;
				} else if ( candG < octGScore_[v] ) {
					octGScore_[v] = candG;
					octParent_[v] = u;
					const uint32_t pos = octHeapPos_[v];
					if ( pos != kInvalidSlot ) {
						octHeapF_[pos] = candG + detail::dist3( vPos, goalM );
						octHeapSiftUp( pos );
					}
				}
			} );
		}

		if ( !found ) {
			return NavErrorCode::Unreachable;
		}

		// Reconstruct raw leaf-center path in pre-allocated scratch.
		uint32_t revCount = 0u;
		uint32_t cur = goalLeaf;
		while ( cur != kInvalidSlot && revCount < octRawWaypoints_.size() ) {
			octRawWaypoints_[revCount++] =
				V3{ octNodes_[cur].centerX, octNodes_[cur].centerY, octNodes_[cur].centerZ };
			cur = octParent_[cur];
		}
		if ( cur != kInvalidSlot ) {
			return NavErrorCode::OutputBufferFull;
		}
		std::reverse( octRawWaypoints_.begin(), octRawWaypoints_.begin() + revCount );
		octRawWaypoints_[0] = startM;
		octRawWaypoints_[revCount - 1u] = goalM;

		// 3D string-pulling / LOS smoothing: direct-to-goal + forward exponential galloping + binary search
		// reduces worst-case O(W^2) backward probes to O(K * log W) with octree-aware step skipping.
		if ( outWaypoints.empty() ) {
			return NavErrorCode::OutputBufferFull;
		}
		outWaypoints[0] = octRawWaypoints_[0];
		outCount = 1u;
		uint32_t anchor = 0u;
		while ( anchor + 1u < revCount ) {
			const uint32_t lastIdx = revCount - 1u;
			uint32_t furthest = anchor + 1u;
			if ( lastIdx > anchor + 1u ) {
				if ( hasClearLine3D( octRawWaypoints_[anchor], octRawWaypoints_[lastIdx], allowedMediaMask,
									 safeRad ) ) {
					furthest = lastIdx;
				} else {
					uint32_t lo = anchor + 1u;
					uint32_t step = 1u;
					uint32_t hi = lastIdx;
					while ( lo + step < lastIdx ) {
						const uint32_t probe = lo + step;
						if ( hasClearLine3D( octRawWaypoints_[anchor], octRawWaypoints_[probe], allowedMediaMask,
											 safeRad ) ) {
							lo = probe;
							step <<= 1u;
						} else {
							hi = probe;
							break;
						}
					}
					while ( lo + 1u < hi ) {
						const uint32_t mid = lo + ( ( hi - lo ) >> 1u );
						if ( hasClearLine3D( octRawWaypoints_[anchor], octRawWaypoints_[mid], allowedMediaMask,
											 safeRad ) ) {
							lo = mid;
						} else {
							hi = mid;
						}
					}
					furthest = lo;
				}
			}
			if ( outCount >= outWaypoints.size() ) {
				return NavErrorCode::OutputBufferFull;
			}
			outWaypoints[outCount++] = octRawWaypoints_[furthest];
			anchor = furthest;
		}

		float totalLen = 0.0f;
		for ( uint32_t k = 1u; k < outCount; ++k ) {
			totalLen += detail::dist3( outWaypoints[k - 1u], outWaypoints[k] );
		}
		outPathLengthM = totalLen;
		return NavErrorCode::Ok;
	}

	// Unified Multi-Modal Off-Mesh Navigation Graph API.
	[[nodiscard]] uint32_t addMultiModalNode( V3 posM, NavModality domainModality = NavModality::GroundWalk,
											  uint32_t zoneId = 0u ) noexcept {
		if ( !initialized_ || graphNodeCount_ >= cfg_.multiModalMaxNodes ) {
			return kInvalidSlot;
		}
		const uint32_t id = graphNodeCount_++;
		GraphNode& n = graphNodes_[id];
		n = GraphNode{};
		n.posM = detail::clampFiniteV3( posM );
		n.domainModality = domainModality;
		n.zoneId = zoneId;
		n.firstOutEdge = kInvalidSlot;
		n.active = true;
		return id;
	}

	bool addMultiModalEdge( const MultiModalEdgeDesc& desc ) noexcept {
		if ( !initialized_ || desc.fromNode >= graphNodeCount_ || desc.toNode >= graphNodeCount_ ||
			 desc.fromNode == desc.toNode ) {
			return false;
		}
		if ( !addDirectedEdgeInternal( desc.fromNode, desc.toNode, desc.modality, desc.extraCapabilities,
									   desc.baseCost, desc.traversalTimeSec, desc.minClearanceM ) ) {
			return false;
		}
		if ( desc.bidirectional ) {
			if ( !addDirectedEdgeInternal( desc.toNode, desc.fromNode, desc.modality, desc.extraCapabilities,
										   desc.baseCost, desc.traversalTimeSec, desc.minClearanceM ) ) {
				return false;
			}
		}
		return true;
	}

	void setEdgeEnabled( uint32_t edgeId, bool enabled ) noexcept {
		if ( initialized_ && edgeId < graphEdgeCount_ ) {
			graphEdges_[edgeId].enabled = enabled;
		}
	}

	[[nodiscard]] NavErrorCode findMultiModalPath( uint32_t startNode, uint32_t goalNode,
												   uint32_t agentCapabilities, float agentClearanceM,
												   const ModalityCostProfile& profile,
												   std::span<MultiModalPathStepGpu> outSteps,
												   uint32_t& outStepCount, float& outTotalCost ) noexcept {
		outStepCount = 0u;
		outTotalCost = 0.0f;
		if ( !initialized_ ) {
			return NavErrorCode::NotInitialized;
		}
		if ( startNode >= graphNodeCount_ || goalNode >= graphNodeCount_ || !graphNodes_[startNode].active ||
			 !graphNodes_[goalNode].active ) {
			return NavErrorCode::InvalidCoordinates;
		}
		if ( startNode == goalNode ) {
			if ( outSteps.empty() ) {
				return NavErrorCode::OutputBufferFull;
			}
			MultiModalPathStepGpu s{};
			s.posX = graphNodes_[startNode].posM.x;
			s.posY = graphNodes_[startNode].posM.y;
			s.posZ = graphNodes_[startNode].posM.z;
			s.nodeId = startNode;
			s.edgeId = kInvalidSlot;
			s.modalityAndFlags = packModalityFlags( graphNodes_[startNode].domainModality, 0u );
			outSteps[0] = s;
			outStepCount = 1u;
			return NavErrorCode::Ok;
		}

		// Use exact Dijkstra (h = 0) when portals or explicit custom edge costs can beat Euclidean distance.
		const bool portalActive =
			( ( agentCapabilities & kNavCapPortalJump ) != 0u ) && ( portalEdgeCount_ > 0u );
		float hScale = 0.0f;
		if ( !portalActive && customCostEdgeCount_ == 0u ) {
			float minMult = std::numeric_limits<float>::max();
			for ( uint32_t m = 0u; m < static_cast<uint32_t>( NavModality::Count ); ++m ) {
				if ( ( agentCapabilities & ( 1u << m ) ) != 0u ) {
					minMult = std::min( minMult, profile.multiplier( static_cast<NavModality>( m ) ) );
				}
			}
			hScale = ( minMult < std::numeric_limits<float>::max() ) ? minMult : 0.0f;
		}

		if ( ++graphQueryStamp_ == 0u ) {
			std::fill( graphVisitStamp_.begin(), graphVisitStamp_.end(), 0u );
			std::fill( graphClosedStamp_.begin(), graphClosedStamp_.end(), 0u );
			graphQueryStamp_ = 1u;
		}
		const uint32_t stamp = graphQueryStamp_;
		const V3 goalPos = graphNodes_[goalNode].posM;
		uint32_t heapSize = 0u;

		graphVisitStamp_[startNode] = stamp;
		graphGScore_[startNode] = 0.0f;
		graphParentNode_[startNode] = kInvalidSlot;
		graphParentEdge_[startNode] = kInvalidSlot;
		graphHeapNodes_[0] = startNode;
		graphHeapF_[0] = hScale * detail::dist3( graphNodes_[startNode].posM, goalPos );
		graphHeapPos_[startNode] = 0u;
		heapSize = 1u;

		bool found = false;
		const float safeClearance = std::max( 0.0f, detail::finiteOr( agentClearanceM, 0.0f ) );

		while ( heapSize > 0u ) {
			const uint32_t u = graphHeapNodes_[0];
			graphHeapPos_[u] = kInvalidSlot;
			--heapSize;
			if ( heapSize > 0u ) {
				graphHeapNodes_[0] = graphHeapNodes_[heapSize];
				graphHeapF_[0] = graphHeapF_[heapSize];
				graphHeapPos_[graphHeapNodes_[0]] = 0u;
				graphHeapSiftDown( 0u, heapSize );
			}
			graphClosedStamp_[u] = stamp;

			if ( u == goalNode ) {
				found = true;
				break;
			}

			const float uG = graphGScore_[u];
			for ( uint32_t eid = graphNodes_[u].firstOutEdge; eid != kInvalidSlot;
				  eid = graphEdges_[eid].nextOutEdge ) {
				const GraphEdge& e = graphEdges_[eid];
				if ( !e.enabled ) {
					continue;
				}
				if ( ( agentCapabilities & e.requiredCapabilities ) != e.requiredCapabilities ) {
					continue;
				}
				if ( e.minClearanceM > 0.0f && e.minClearanceM < safeClearance ) {
					continue;
				}
				const uint32_t v = e.toNode;
				if ( v >= graphNodeCount_ || !graphNodes_[v].active || graphClosedStamp_[v] == stamp ) {
					continue;
				}
				const float geomDist =
					std::max( 0.01f, detail::dist3( graphNodes_[u].posM, graphNodes_[v].posM ) );
				const float edgeCost =
					( ( e.baseCost > 0.0f ) ? e.baseCost : geomDist ) * profile.multiplier( e.modality );
				const float candG = uG + edgeCost;
				if ( graphVisitStamp_[v] != stamp ) {
					graphVisitStamp_[v] = stamp;
					graphGScore_[v] = candG;
					graphParentNode_[v] = u;
					graphParentEdge_[v] = eid;
					graphHeapNodes_[heapSize] = v;
					graphHeapF_[heapSize] = candG + hScale * detail::dist3( graphNodes_[v].posM, goalPos );
					graphHeapPos_[v] = heapSize;
					graphHeapSiftUp( heapSize );
					++heapSize;
				} else if ( candG < graphGScore_[v] ) {
					graphGScore_[v] = candG;
					graphParentNode_[v] = u;
					graphParentEdge_[v] = eid;
					const uint32_t pos = graphHeapPos_[v];
					if ( pos != kInvalidSlot ) {
						graphHeapF_[pos] = candG + hScale * detail::dist3( graphNodes_[v].posM, goalPos );
						graphHeapSiftUp( pos );
					}
				}
			}
		}

		if ( !found ) {
			return NavErrorCode::Unreachable;
		}

		uint32_t revLen = 0u;
		uint32_t cur = goalNode;
		while ( cur != kInvalidSlot ) {
			if ( revLen >= graphReverseNodes_.size() ) {
				return NavErrorCode::OutputBufferFull;
			}
			graphReverseNodes_[revLen] = cur;
			graphReverseEdges_[revLen] = graphParentEdge_[cur];
			++revLen;
			cur = graphParentNode_[cur];
		}

		if ( revLen > outSteps.size() ) {
			return NavErrorCode::OutputBufferFull;
		}

		for ( uint32_t k = 0u; k < revLen; ++k ) {
			const uint32_t revIdx = revLen - 1u - k;
			const uint32_t nid = graphReverseNodes_[revIdx];
			const uint32_t eid = graphReverseEdges_[revIdx];
			const NavModality mod =
				( eid != kInvalidSlot ) ? graphEdges_[eid].modality : graphNodes_[nid].domainModality;
			MultiModalPathStepGpu step{};
			step.posX = graphNodes_[nid].posM.x;
			step.posY = graphNodes_[nid].posM.y;
			step.posZ = graphNodes_[nid].posM.z;
			step.cumulativeCost = graphGScore_[nid];
			step.nodeId = nid;
			step.edgeId = eid;
			step.modalityAndFlags = packModalityFlags( mod, 0u );
			outSteps[k] = step;
		}

		outStepCount = revLen;
		outTotalCost = graphGScore_[goalNode];
		return NavErrorCode::Ok;
	}
};

// Unified Opt-In Zero-Cost Facade

class CrowdsSwarmsAndMultiModalNavWorld {
	CrowdsSwarmsAndMultiModalNavConfig cfg_{};
	WorldLifecycleState lifecycle_ = WorldLifecycleState::Uninitialized;
	MassiveCrowdSwarmEngine crowd_{};
	RoadTrafficSimulation traffic_{};
	StrategicTheaterDirector theater_{};
	MultiModalNavigation3D nav_{};

public:
	CrowdsSwarmsAndMultiModalNavWorld() noexcept = default;

	explicit CrowdsSwarmsAndMultiModalNavWorld( const CrowdsSwarmsAndMultiModalNavConfig& cfg,
												V3 octreeOriginM = V3{ 0.0f, 0.0f, 0.0f } ) {
		initialize( cfg, octreeOriginM );
	}

	void initialize( const CrowdsSwarmsAndMultiModalNavConfig& cfg,
					 V3 octreeOriginM = V3{ 0.0f, 0.0f, 0.0f } ) {
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			lifecycle_ = WorldLifecycleState::Disabled;
			return;
		}
		if ( cfg_.enableCrowdEngine ) {
			crowd_.initialize( cfg_ );
		}
		if ( cfg_.enableTrafficSim ) {
			traffic_.initialize( cfg_ );
		}
		if ( cfg_.enableStrategicDirector ) {
			theater_.initialize( cfg_ );
		}
		if ( cfg_.enableMultiModalNav ) {
			nav_.initialize( cfg_, octreeOriginM );
		}
		lifecycle_ = WorldLifecycleState::Ready;
	}

	[[nodiscard]] WorldLifecycleState lifecycleState() const noexcept { return lifecycle_; }
	[[nodiscard]] bool isReady() const noexcept { return lifecycle_ == WorldLifecycleState::Ready; }
	[[nodiscard]] const CrowdsSwarmsAndMultiModalNavConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] size_t totalAllocatedBytes() const noexcept {
		return crowd_.allocatedBytes() + traffic_.allocatedBytes() + theater_.allocatedBytes() +
			   nav_.allocatedBytes();
	}

	[[nodiscard]] MassiveCrowdSwarmEngine& crowd() noexcept { return crowd_; }
	[[nodiscard]] const MassiveCrowdSwarmEngine& crowd() const noexcept { return crowd_; }
	[[nodiscard]] RoadTrafficSimulation& traffic() noexcept { return traffic_; }
	[[nodiscard]] const RoadTrafficSimulation& traffic() const noexcept { return traffic_; }
	[[nodiscard]] StrategicTheaterDirector& theater() noexcept { return theater_; }
	[[nodiscard]] const StrategicTheaterDirector& theater() const noexcept { return theater_; }
	[[nodiscard]] MultiModalNavigation3D& navigation() noexcept { return nav_; }
	[[nodiscard]] const MultiModalNavigation3D& navigation() const noexcept { return nav_; }

	void step( float dtSec, uint32_t friendlyFactionId = 1u, uint32_t crowdMaxThreads = 0u,
			   bool syncCrowdPedestriansToTraffic = false ) noexcept {
		if ( lifecycle_ != WorldLifecycleState::Ready || !std::isfinite( dtSec ) || dtSec <= 1e-6f ) {
			return;
		}
		if ( crowd_.isInitialized() ) {
			crowd_.step( dtSec, crowdMaxThreads );
		}
		if ( traffic_.isInitialized() ) {
			if ( syncCrowdPedestriansToTraffic && crowd_.isInitialized() ) {
				traffic_.syncPedestriansFromCrowd( crowd_ );
			}
			traffic_.step( dtSec );
		}
		if ( theater_.isInitialized() ) {
			theater_.step( dtSec, friendlyFactionId );
		}
	}
};

} // namespace engine::ai::crowds
