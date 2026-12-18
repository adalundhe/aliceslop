#pragma once
// ============================================================================
// Host C++20 Controller, Strict Mirrored Config Schema, Opt-In Decima ECS Trait,
// Compact 32B Agent & Flow-Field Builders, Multi-Level Prefix-Sum Plan,
// Hero Promotion/Demotion Bridge <-> CPU CrowdSteering, and Exact VRAM Accounting
// vs UE 5.9 MassEntity for OrraMetal's 40-Core Metal 100K+ GPU Crowd Pipeline.
// ============================================================================

#include "Engine/AI/CrowdSteering.hpp"
#include "Engine/AI/Frontier/GpuMassiveCrowdSim.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::ai::frontier {

struct GpuCrowdSubmissionStats {
	uint32_t lastThreatDroppedCount = 0u;
	uint64_t totalThreatDroppedCount = 0ull;
	uint32_t lastDemotionDroppedCount = 0u;
	uint64_t totalDemotionDroppedCount = 0ull;
	uint32_t lastThreatConsumedCount = 0u;
	uint64_t totalThreatConsumedCount = 0ull;
	uint64_t completedStepCount = 0ull;
	uint64_t failedStepCount = 0ull;
};

// ============================================================================
// Strictly Opt-In Decima Entity Trait (0 B / 0 cycles for non-crowd entities!)
// ============================================================================
struct GpuCrowdMemberTag {};

struct GpuCrowdAgentComponent {
	using Traits = engine::ecs::TraitsList<GpuCrowdMemberTag>;

	uint32_t crowdAgentId = kInvalidCrowdSlot;
	uint8_t faction = 0u;
	uint8_t promotedToHero = 0u;
	uint16_t flags = kCrowdFlagActive;
};
static_assert( sizeof( GpuCrowdAgentComponent ) == 8u );

// ============================================================================
// Strict Mirrored Config Schema (Zero Arbitrary Upper Ceilings!)
// Mirrored at: Engine/Config/AI/Frontier/gpu_massive_crowd_sim_config.json
// ============================================================================
struct GpuMassiveCrowdSimConfig {
	uint32_t defaultMaxAgents = 100000u;
	uint32_t hashTableBuckets = 65536u;
	float cellSizeCm = 200.0f;
	uint32_t maxNeighborsPerAgent = 32u;
	uint32_t maxHeroPromotions = 256u;
	uint32_t maxHeroDemotions = 256u;
	uint32_t maxThreatImpulses = 64u;
	uint32_t flowGridWidth = 128u;
	uint32_t flowGridHeight = 128u;
	float flowCellSizeCm = 400.0f;
	uint32_t threadgroupSize = 256u;

	float agentRadiusCm = 35.0f;
	float neighborRadiusCm = 220.0f;
	float desiredSpeedCmS = 155.0f;
	float maxSpeedCmS = 280.0f;
	float maxAccelCmS2 = 900.0f;
	float maxTurnRateRadS = 5.5f;
	float relaxationTimeSec = 0.35f;
	float timeHorizonSec = 1.6f;
	float safetyMarginScale = 1.2f;

	float socialForceStrength = 820.0f;
	float socialForceRangeCm = 50.0f;
	float contactStiffness = 2400.0f;
	float positionCorrectionGain = 0.60f;
	float laneRightBiasStrength = 420.0f;
	float laneAlignmentStrength = 115.0f;
	float laneAlignmentRadiusCm = 185.0f;
	float arrivalRadiusCm = 60.0f;

	float panicContagionRadiusCm = 450.0f;
	float panicContagionRate = 4.8f;
	float panicDecayRate = 0.14f;
	float panicFleeThreshold = 0.25f;
	float panicSpeedBoostScale = 0.85f;
	float panicGradientFleeStrength = 750.0f;
	float threatFleeStrength = 1250.0f;

	float heroRadiusCm = 1800.0f;
	float heroHysteresisCm = 250.0f;
	float lodNearRadiusCm = 4500.0f;
	float lodMidRadiusCm = 12000.0f;
	float wallRepulsionDistCm = 90.0f;
	float wallRepulsionStrength = 1400.0f;
	uint32_t ueMassEntityRefBytesPerAgent = 2560u;

	[[nodiscard]] static engine::core::ConfigResult<GpuMassiveCrowdSimConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		GpuMassiveCrowdSimConfig c{};
		c.defaultMaxAgents = r.requireUintAtLeast( "default_max_agents", 1u );
		c.hashTableBuckets = r.requirePowerOfTwoUint( "hash_table_buckets", 64u );
		c.cellSizeCm = r.requireFloatAtLeast( "cell_size_cm", 1.0f );
		c.maxNeighborsPerAgent = r.requireUintAtLeast( "max_neighbors_per_agent", 1u );
		c.maxHeroPromotions = r.requireUintAtLeast( "max_hero_promotions", 1u );
		c.maxHeroDemotions = r.requireUintAtLeast( "max_hero_demotions", 1u );
		c.maxThreatImpulses = r.requireUintAtLeast( "max_threat_impulses", 1u );
		c.flowGridWidth = r.requireUintAtLeast( "flow_grid_width", 1u );
		c.flowGridHeight = r.requireUintAtLeast( "flow_grid_height", 1u );
		c.flowCellSizeCm = r.requireFloatAtLeast( "flow_cell_size_cm", 1.0f );
		c.threadgroupSize = r.requirePowerOfTwoUint( "threadgroup_size", 32u, 1024u );

		c.agentRadiusCm = r.requireFloatAtLeast( "agent_radius_cm", 1.0f );
		c.neighborRadiusCm = r.requireFloatAtLeast( "neighbor_radius_cm", 1.0f );
		c.desiredSpeedCmS = r.requireFloatAtLeast( "desired_speed_cm_s", 0.0f );
		c.maxSpeedCmS = r.requireFloatAtLeast( "max_speed_cm_s", 1.0f );
		c.maxAccelCmS2 = r.requireFloatAtLeast( "max_accel_cm_s2", 1.0f );
		c.maxTurnRateRadS = r.requireFloatAtLeast( "max_turn_rate_rad_s", 0.01f );
		c.relaxationTimeSec = r.requireFloatAtLeast( "relaxation_time_sec", 0.02f );
		c.timeHorizonSec = r.requireFloatAtLeast( "time_horizon_sec", 0.05f );
		c.safetyMarginScale = r.requireFloatAtLeast( "safety_margin_scale", 1.0f );

		c.socialForceStrength = r.requireFloatAtLeast( "social_force_strength", 0.0f );
		c.socialForceRangeCm = r.requireFloatAtLeast( "social_force_range_cm", 0.5f );
		c.contactStiffness = r.requireFloatAtLeast( "contact_stiffness", 0.0f );
		c.positionCorrectionGain = r.requireFloat( "position_correction_gain", 0.0f, 1.0f );
		c.laneRightBiasStrength = r.requireFloatAtLeast( "lane_right_bias_strength", 0.0f );
		c.laneAlignmentStrength = r.requireFloatAtLeast( "lane_alignment_strength", 0.0f );
		c.laneAlignmentRadiusCm = r.requireFloatAtLeast( "lane_alignment_radius_cm", 1.0f );
		c.arrivalRadiusCm = r.requireFloatAtLeast( "arrival_radius_cm", 1.0f );

		c.panicContagionRadiusCm = r.requireFloatAtLeast( "panic_contagion_radius_cm", 1.0f );
		c.panicContagionRate = r.requireFloatAtLeast( "panic_contagion_rate", 0.0f );
		c.panicDecayRate = r.requireFloatAtLeast( "panic_decay_rate", 0.0f );
		c.panicFleeThreshold = r.requireFloat( "panic_flee_threshold", 0.01f, 0.99f );
		c.panicSpeedBoostScale = r.requireFloatAtLeast( "panic_speed_boost_scale", 0.0f );
		c.panicGradientFleeStrength = r.requireFloatAtLeast( "panic_gradient_flee_strength", 0.0f );
		c.threatFleeStrength = r.requireFloatAtLeast( "threat_flee_strength", 0.0f );

		c.heroRadiusCm = r.requireFloatAtLeast( "hero_radius_cm", 1.0f );
		c.heroHysteresisCm = r.requireFloatAtLeast( "hero_hysteresis_cm", 0.0f );
		c.lodNearRadiusCm = r.requireFloatAtLeast( "lod_near_radius_cm", 1.0f );
		c.lodMidRadiusCm = r.requireFloatAtLeast( "lod_mid_radius_cm", 1.0f );
		c.wallRepulsionDistCm = r.requireFloatAtLeast( "wall_repulsion_dist_cm", 1.0f );
		c.wallRepulsionStrength = r.requireFloatAtLeast( "wall_repulsion_strength", 0.0f );
		c.ueMassEntityRefBytesPerAgent =
			r.requireUintAtLeast( "ue_mass_entity_reference_bytes_per_agent", 64u );

		if ( r.ok() && c.lodNearRadiusCm < c.heroRadiusCm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "lod_near_radius_cm",
					"lod_near_radius_cm must be >= hero_radius_cm" );
		}
		if ( r.ok() && c.lodMidRadiusCm < c.lodNearRadiusCm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "lod_mid_radius_cm",
					"lod_mid_radius_cm must be >= lod_near_radius_cm" );
		}
		if ( r.ok() && c.maxSpeedCmS < c.desiredSpeedCmS ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "max_speed_cm_s",
					"max_speed_cm_s must be >= desired_speed_cm_s" );
		}
		if ( r.ok() ) {
			const uint32_t hashBits = uint32_t( std::countr_zero( c.hashTableBuckets ) );
			const uint32_t zBits = std::min( hashBits >> 1u, 16u );
			const uint32_t maxBijectiveRing = ( zBits > 0u ) ? ( ( ( 1u << zBits ) - 1u ) >> 1u ) : 0u;
			const double interactionRadiusCm =
				std::max( double( c.neighborRadiusCm ), double( c.panicContagionRadiusCm ) );
			const double requiredCells = std::ceil( interactionRadiusCm / double( c.cellSizeCm ) );
			if ( !std::isfinite( requiredCells ) || requiredCells > double( maxBijectiveRing ) ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "cell_size_cm",
						"ceil(max(neighbor_radius_cm, panic_contagion_radius_cm) / cell_size_cm) exceeds "
						"Morton hash table search radius" );
			}
		}

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<GpuMassiveCrowdSimConfig>( std::move( st ).error() );
		return engine::core::configOk<GpuMassiveCrowdSimConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GpuMassiveCrowdSimConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GpuMassiveCrowdSimConfig>( "AI/Frontier/GpuMassiveCrowdSim" );
	}
};

// ============================================================================
// Multi-Level Prefix-Sum Planning & Exact GPU VRAM Accounting vs UE 5.9 MassEntity
// ============================================================================
[[nodiscard]] inline uint32_t crowdPrefixScanBlockCount( uint32_t elemCount ) noexcept {
	return ( elemCount + kCrowdScanBlockElements - 1u ) / kCrowdScanBlockElements;
}

struct GpuCrowdMemoryFootprint {
	size_t coreAgentStateBytes = 0u;  // 32 B/agent (100,000 agents = 3.05 MiB!)
	size_t sortedScratchBytes = 0u;	  // 32 B/agent sorted ping-pong buffer
	size_t sortAndIdMapBytes = 0u;	  // agentIdsA/B + agentIdToSlot + agentCell + agentRank
	size_t spatialHashGridBytes = 0u; // cellCounts + cellOffsets + multi-level blockSums
	size_t flowAndBridgeBytes = 0u;	  // half2 flowField + threats + heroPromotions + heroDemotions + counters
	size_t totalGpuLogicalBytes = 0u;
	double coreBytesPerAgent = 0.0;
	double allInBytesPerAgent = 0.0;
	size_t ueMassEntityEstimatedBytes = 0u;
	double coreReductionVsUeMassEntity = 0.0;
	double allInReductionVsUeMassEntity = 0.0;
};

[[nodiscard]] inline GpuCrowdMemoryFootprint
computeGpuCrowdMemoryFootprint( const GpuMassiveCrowdSimConfig& cfg,
								uint32_t agentCapacityOverride = 0u ) noexcept {
	GpuCrowdMemoryFootprint m{};
	const size_t n = size_t( agentCapacityOverride > 0u ? agentCapacityOverride : cfg.defaultMaxAgents );
	const uint32_t buckets = std::has_single_bit( cfg.hashTableBuckets )
								 ? cfg.hashTableBuckets
								 : std::bit_ceil( cfg.hashTableBuckets );
	const size_t bL1 = std::max<size_t>( 1u, size_t( crowdPrefixScanBlockCount( buckets ) ) );
	const size_t bL2 = std::max<size_t>( 1u, size_t( crowdPrefixScanBlockCount( uint32_t( bL1 ) ) ) );

	m.coreAgentStateBytes = n * sizeof( FrontierCrowdAgent );
	m.sortedScratchBytes = n * sizeof( FrontierCrowdAgent );
	m.sortAndIdMapBytes = n * 5u * sizeof( uint32_t );
	m.spatialHashGridBytes = ( size_t( buckets ) * 2u + bL1 + bL2 + 4u ) * sizeof( uint32_t );
	m.flowAndBridgeBytes = size_t( cfg.flowGridWidth ) * size_t( cfg.flowGridHeight ) * 4u +
						   size_t( cfg.maxThreatImpulses ) * sizeof( CrowdThreatImpulse ) +
						   size_t( cfg.maxHeroPromotions ) * sizeof( FrontierHeroPromotionRecord ) +
						   size_t( cfg.maxHeroDemotions ) * sizeof( FrontierHeroDemotionRecord ) +
						   sizeof( GpuCrowdCounters );
	m.totalGpuLogicalBytes = m.coreAgentStateBytes + m.sortedScratchBytes + m.sortAndIdMapBytes +
							 m.spatialHashGridBytes + m.flowAndBridgeBytes;
	m.coreBytesPerAgent = ( n > 0u ) ? ( double( m.coreAgentStateBytes ) / double( n ) ) : 0.0;
	m.allInBytesPerAgent = ( n > 0u ) ? ( double( m.totalGpuLogicalBytes ) / double( n ) ) : 0.0;
	m.ueMassEntityEstimatedBytes = n * size_t( cfg.ueMassEntityRefBytesPerAgent );
	m.coreReductionVsUeMassEntity =
		( m.coreAgentStateBytes > 0u )
			? ( double( m.ueMassEntityEstimatedBytes ) / double( m.coreAgentStateBytes ) )
			: 0.0;
	m.allInReductionVsUeMassEntity =
		( m.totalGpuLogicalBytes > 0u )
			? ( double( m.ueMassEntityEstimatedBytes ) / double( m.totalGpuLogicalBytes ) )
			: 0.0;
	return m;
}

// ============================================================================
// Compact 32B Agent & Flow-Field Builders
// ============================================================================
[[nodiscard]] inline uint16_t crowdFloatToHalfBits( float x ) noexcept {
#if defined( __aarch64__ ) || defined( __ARM_FP16_FORMAT_IEEE )
	const __fp16 h = static_cast<__fp16>( x );
	uint16_t bits = 0u;
	std::memcpy( &bits, &h, sizeof( bits ) );
	return bits;
#else
	uint32_t f = 0u;
	std::memcpy( &f, &x, sizeof( f ) );
	const uint32_t sign = ( f >> 16u ) & 0x8000u;
	const int32_t exp = int32_t( ( f >> 23u ) & 0xFFu ) - 127 + 15;
	const uint32_t mant = f & 0x007FFFFFu;
	if ( exp <= 0 )
		return uint16_t( sign );
	if ( exp >= 31 )
		return uint16_t( sign | 0x7BFFu );
	return uint16_t( sign | ( uint32_t( exp ) << 10u ) | ( mant >> 13u ) );
#endif
}

[[nodiscard]] inline uint32_t packFlowHalf2( float dirX, float dirZ ) noexcept {
	const uint32_t lo = uint32_t( crowdFloatToHalfBits( dirX ) );
	const uint32_t hi = uint32_t( crowdFloatToHalfBits( dirZ ) );
	return lo | ( hi << 16u );
}

[[nodiscard]] inline FrontierCrowdAgent makeCrowdAgent( CrowdFloat2 posXZ, CrowdFloat2 velXZ,
														CrowdFloat2 goalXZ, uint8_t faction = 0u,
														float panic01 = 0.0f,
														uint16_t flags = kCrowdFlagActive ) noexcept {
	FrontierCrowdAgent a{};
	a.posXZ = posXZ;
	a.velXZ = velXZ;
	a.goalXZ = goalXZ;
	const float speedSq = velXZ.x * velXZ.x + velXZ.y * velXZ.y;
	const float dx = ( speedSq > 1.0f ) ? velXZ.x : ( goalXZ.x - posXZ.x );
	const float dz = ( speedSq > 1.0f ) ? velXZ.y : ( goalXZ.y - posXZ.y );
	const float yaw = ( dx * dx + dz * dz > 1e-6f ) ? std::atan2( dz, dx ) : 0.0f;
	a.headingSnorm = crowd_detail::packHeadingSnorm( yaw );
	a.panicUnorm = crowd_detail::packPanicUnorm( panic01 );
	a.faction = faction;
	a.state = ( panic01 >= 0.25f ) ? CrowdStateFlee : ( ( speedSq > 25.0f ) ? CrowdStateWalk : CrowdStateIdle );
	a.flags = flags;
	return a;
}

[[nodiscard]] inline CrowdThreatImpulse makeThreatImpulse( CrowdFloat2 posXZ, float radiusCm,
														   float intensity = 1.0f, float falloffPower = 1.25f,
														   float fleeWeight = 1.0f ) noexcept {
	CrowdThreatImpulse t{};
	t.posXZ = posXZ;
	t.radiusCm = radiusCm;
	t.intensity = intensity;
	t.falloffPower = falloffPower;
	t.fleeWeight = fleeWeight;
	t.flags = kCrowdThreatFlagActive;
	t.reserved = 0u;
	return t;
}

[[nodiscard]] inline CrowdThreatImpulse makeOneShotThreatImpulse( CrowdFloat2 posXZ, float radiusCm,
																  float intensity = 1.0f,
																  float falloffPower = 1.25f,
																  float fleeWeight = 1.0f ) noexcept {
	CrowdThreatImpulse t = makeThreatImpulse( posXZ, radiusCm, intensity, falloffPower, fleeWeight );
	t.flags = kCrowdThreatFlagActive | kCrowdThreatFlagOneShot;
	return t;
}

[[nodiscard]] inline CrowdThreatImpulse makeSustainedThreat( CrowdFloat2 posXZ, float radiusCm,
															 float panicRatePerSec = 1.0f,
															 float durationSec = 0.0f,
															 float falloffPower = 1.25f,
															 float fleeWeight = 1.0f ) noexcept {
	CrowdThreatImpulse t = makeThreatImpulse( posXZ, radiusCm, panicRatePerSec, falloffPower, fleeWeight );
	t.flags = kCrowdThreatFlagActive | kCrowdThreatFlagSustained;
	const float safeDur = ( std::isfinite( durationSec ) && durationSec > 0.0f ) ? durationSec : 0.0f;
	t.reserved = std::bit_cast<uint32_t>( safeDur );
	return t;
}

struct CrowdCorridorBounds {
	bool enabled = false;
	float minXCm = -10000.0f;
	float minZCm = -10000.0f;
	float maxXCm = 10000.0f;
	float maxZCm = 10000.0f;
};

[[nodiscard]] inline GpuCrowdSimParams
makeGpuCrowdSimParams( const GpuMassiveCrowdSimConfig& cfg, uint32_t activeAgentCount, float dtSec,
					   CrowdFloat2 cameraPosXZ = CrowdFloat2{ 0.0f, 0.0f }, uint32_t threatCount = 0u,
					   uint32_t demoteCount = 0u, CrowdCorridorBounds bounds = {},
					   CrowdFloat2 flowOriginXZ = CrowdFloat2{ 0.0f, 0.0f },
					   uint32_t maxAgentsOverride = 0u ) noexcept {
	const uint32_t buckets = std::has_single_bit( cfg.hashTableBuckets )
								 ? cfg.hashTableBuckets
								 : std::bit_ceil( cfg.hashTableBuckets );
	const uint32_t maxAgents = ( maxAgentsOverride > 0u ) ? maxAgentsOverride : cfg.defaultMaxAgents;

	GpuCrowdSimParams p{};
	p.agentCount = std::min( activeAgentCount, maxAgents );
	p.maxAgents = maxAgents;
	p.hashTableSize = buckets;
	p.hashTableMask = buckets - 1u;
	p.hashTableBits = uint32_t( std::countr_zero( buckets ) );
	p.scanElementCount = buckets;
	p.maxNeighborsPerAgent = cfg.maxNeighborsPerAgent;
	p.maxHeroPromotions = cfg.maxHeroPromotions;
	p.demoteCount = std::min( demoteCount, cfg.maxHeroDemotions );
	p.threatCount = std::min( threatCount, cfg.maxThreatImpulses );
	p.flowGridWidth = cfg.flowGridWidth;
	p.flowGridHeight = cfg.flowGridHeight;

	p.dt = ( std::isfinite( dtSec ) && dtSec > 0.0f ) ? dtSec : 0.0f;
	p.cellSizeCm = cfg.cellSizeCm;
	p.invCellSizeCm = 1.0f / cfg.cellSizeCm;
	p.agentRadiusCm = cfg.agentRadiusCm;

	p.neighborRadiusCm = cfg.neighborRadiusCm;
	p.desiredSpeedCmS = cfg.desiredSpeedCmS;
	p.maxSpeedCmS = cfg.maxSpeedCmS;
	p.maxAccelCmS2 = cfg.maxAccelCmS2;

	p.maxTurnRateRadS = cfg.maxTurnRateRadS;
	p.relaxationTimeSec = cfg.relaxationTimeSec;
	p.timeHorizonSec = cfg.timeHorizonSec;
	p.safetyMarginScale = cfg.safetyMarginScale;

	p.socialForceStrength = cfg.socialForceStrength;
	p.socialForceRangeCm = cfg.socialForceRangeCm;
	p.contactStiffness = cfg.contactStiffness;
	p.positionCorrectionGain = cfg.positionCorrectionGain;

	p.laneRightBiasStrength = cfg.laneRightBiasStrength;
	p.laneAlignmentStrength = cfg.laneAlignmentStrength;
	p.laneAlignmentRadiusCm = cfg.laneAlignmentRadiusCm;
	p.arrivalRadiusCm = cfg.arrivalRadiusCm;

	p.panicContagionRadiusCm = cfg.panicContagionRadiusCm;
	p.panicContagionRate = cfg.panicContagionRate;
	p.panicDecayRate = cfg.panicDecayRate;
	p.panicFleeThreshold = cfg.panicFleeThreshold;

	p.panicSpeedBoostScale = cfg.panicSpeedBoostScale;
	p.panicGradientFleeStrength = cfg.panicGradientFleeStrength;
	p.threatFleeStrength = cfg.threatFleeStrength;
	p.flowOriginXCm = flowOriginXZ.x;

	p.flowOriginZCm = flowOriginXZ.y;
	p.flowInvCellSizeCm = 1.0f / cfg.flowCellSizeCm;
	p.cameraPosXCm = cameraPosXZ.x;
	p.cameraPosZCm = cameraPosXZ.y;

	p.heroRadiusCm = cfg.heroRadiusCm;
	p.lodNearRadiusCm = cfg.lodNearRadiusCm;
	p.lodMidRadiusCm = cfg.lodMidRadiusCm;
	p.boundsEnabled = bounds.enabled ? 1u : 0u;

	p.boundsMinXCm = bounds.minXCm;
	p.boundsMinZCm = bounds.minZCm;
	p.boundsMaxXCm = bounds.maxXCm;
	p.boundsMaxZCm = bounds.maxZCm;

	p.wallRepulsionDistCm = cfg.wallRepulsionDistCm;
	p.wallRepulsionStrength = cfg.wallRepulsionStrength;
	p.heroHysteresisCm = cfg.heroHysteresisCm;
	p.lodHysteresisRatio = 0.06f;
	return p;
}

// ============================================================================
// Seamless GPU <-> CPU Hero Promotion / Demotion Bridge (Zero-Pop Handoff!)
// Bridges GPU FrontierCrowdAgent (cm, XZ plane) <-> CPU engine::ai::CrowdSteeringSystem (m, XY plane).
// Tracks explicit overflow counters and dynamically scales hero extraction / demotion
// capacity so zero hero agents vanish silently under crowd surges!
// ============================================================================
struct HeroExtractionDiagnostics {
	uint32_t lastPromotedCount = 0u;
	uint32_t lastOverflowCount = 0u;
	uint64_t totalOverflowCount = 0ull;
	uint64_t totalDemotionCapacityGrowths = 0ull;
	uint32_t currentPromotionCapacity = 0u;
	uint32_t recommendedPromotionCapacity = 0u;
	uint32_t currentDemotionCapacity = 0u;
	uint32_t lastOverfullCellTruncations = 0u;
	uint64_t totalOverfullCellTruncations = 0ull;
	uint32_t lastCpuCapacityDeferredCount = 0u;
	uint64_t totalCpuCapacityDeferredCount = 0ull;
	bool promotionBufferGrowthNeeded = false;
};

[[nodiscard]] inline uint32_t computeGrownHeroBufferCapacity( uint32_t currentCap,
															  uint32_t requiredCount ) noexcept {
	uint32_t cap = std::max( currentCap, 1u );
	if ( requiredCount <= cap ) {
		return cap;
	}
	while ( cap < requiredCount ) {
		if ( cap > ( UINT32_MAX / 2u ) ) {
			return requiredCount;
		}
		cap *= 2u;
	}
	return cap;
}

class CrowdHeroBridge {
public:
	using TerrainHeightMetersFn = float ( * )( float worldXCm, float worldZCm, void* userData ) noexcept;

	struct ActiveHeroEntry {
		uint32_t agentId = kInvalidCrowdSlot;
		uint32_t cpuCrowdSlot = kInvalidCrowdSlot;
		CrowdFloat2 goalXZ{};
		float panic01 = 0.0f;
		uint8_t faction = 0u;
		uint16_t preservedFlags = kCrowdFlagActive;
	};

private:
	struct CachedHeroElevation {
		uint32_t agentId = kInvalidCrowdSlot;
		float elevationM = 0.0f;
	};

	GpuMassiveCrowdSimConfig cfg_{};
	std::vector<ActiveHeroEntry> activeHeroes_{};
	std::vector<FrontierHeroDemotionRecord> pendingDemotions_{};
	std::vector<uint32_t> pendingCpuReleaseSlots_{};
	std::vector<uint32_t> recycledCpuSlots_{};
	std::vector<CachedHeroElevation> cachedHeroElevations_{};
	std::vector<FrontierHeroPromotionRecord> sortedPromoScratch_{};
	HeroExtractionDiagnostics diag_{};
	TerrainHeightMetersFn terrainHeightFn_ = nullptr;
	void* terrainHeightUserData_ = nullptr;
	float defaultTerrainElevationM_ = 0.0f;
	uint32_t maxActiveHeroes_ = 0u; // 0 = uncapped (bounded only by CPU crowd)
	bool warnOnOverflow_ = true;

	void recordCachedElevation( uint32_t agentId, float elevationM ) noexcept {
		if ( !std::isfinite( elevationM ) )
			return;
		for ( auto& e : cachedHeroElevations_ ) {
			if ( e.agentId == agentId ) {
				e.elevationM = elevationM;
				return;
			}
		}
		if ( cachedHeroElevations_.size() < cachedHeroElevations_.capacity() ) {
			cachedHeroElevations_.push_back( CachedHeroElevation{ agentId, elevationM } );
		} else if ( !cachedHeroElevations_.empty() ) {
			cachedHeroElevations_[agentId % cachedHeroElevations_.size()] =
				CachedHeroElevation{ agentId, elevationM };
		}
	}

	[[nodiscard]] float resolveTerrainElevationM( uint32_t agentId, CrowdFloat2 posXZ ) const noexcept {
		if ( terrainHeightFn_ != nullptr ) {
			const float zM = terrainHeightFn_( posXZ.x, posXZ.y, terrainHeightUserData_ );
			if ( std::isfinite( zM ) )
				return zM;
		}
		for ( const auto& e : cachedHeroElevations_ ) {
			if ( e.agentId == agentId )
				return e.elevationM;
		}
		return defaultTerrainElevationM_;
	}

	void flushPendingCpuReleases( CrowdSteeringSystem& cpuCrowd ) {
		for ( uint32_t slot : pendingCpuReleaseSlots_ ) {
			if ( slot < cpuCrowd.agentCount() ) {
				cpuCrowd.setActive( slot, false );
				recycledCpuSlots_.push_back( slot );
			}
		}
		pendingCpuReleaseSlots_.clear();
	}

	bool appendOrUpdateDemotion( const FrontierHeroDemotionRecord& rec ) {
		for ( auto& existing : pendingDemotions_ ) {
			if ( existing.agentId == rec.agentId ) {
				existing = rec;
				return true;
			}
		}
		if ( pendingDemotions_.size() >= cfg_.maxHeroDemotions ) {
			const uint32_t prevCap = cfg_.maxHeroDemotions;
			const uint32_t nextCap = computeGrownHeroBufferCapacity(
				prevCap, static_cast<uint32_t>( pendingDemotions_.size() + 1u ) );
			cfg_.maxHeroDemotions = nextCap;
			diag_.currentDemotionCapacity = nextCap;
			++diag_.totalDemotionCapacityGrowths;
			pendingDemotions_.reserve( nextCap );
			pendingCpuReleaseSlots_.reserve( nextCap );
			if ( warnOnOverflow_ ) {
				std::fprintf( stderr,
							  "[WARN] CrowdHeroBridge: pending demotions exceeded %u; grew demotion "
							  "capacity to %u so zero heroes vanish silently\n",
							  prevCap, nextCap );
			}
		}
		pendingDemotions_.push_back( rec );
		return true;
	}

	void prepareDeterministicPromotions( std::span<const FrontierHeroPromotionRecord> records ) {
		sortedPromoScratch_.clear();
		if ( sortedPromoScratch_.capacity() < records.size() )
			sortedPromoScratch_.reserve( records.size() );
		for ( const auto& r : records )
			sortedPromoScratch_.push_back( r );
		sortPromotionsDeterministic( sortedPromoScratch_ );
	}

public:
	[[nodiscard]] static bool promotionRecordLess( const FrontierHeroPromotionRecord& a,
												   const FrontierHeroPromotionRecord& b ) noexcept {
		const float da = std::isfinite( a.distToCameraCm ) ? a.distToCameraCm : 1e30f;
		const float db = std::isfinite( b.distToCameraCm ) ? b.distToCameraCm : 1e30f;
		if ( da != db )
			return da < db;
		if ( a.agentId != b.agentId )
			return a.agentId < b.agentId;
		return a.gpuSlot < b.gpuSlot;
	}

	// In-place deterministic ordering (0 heap allocations!) so GPU threadgroup atomic order
	// never alters which heroes acquire CPU slots under capacity pressure.
	static void sortPromotionsDeterministic( std::span<FrontierHeroPromotionRecord> records ) noexcept {
		std::sort( records.begin(), records.end(), promotionRecordLess );
	}

	explicit CrowdHeroBridge( const GpuMassiveCrowdSimConfig& cfg = {} ) : cfg_( cfg ) {
		activeHeroes_.reserve( cfg.maxHeroPromotions );
		pendingDemotions_.reserve( cfg.maxHeroDemotions );
		pendingCpuReleaseSlots_.reserve( cfg.maxHeroDemotions );
		recycledCpuSlots_.reserve( cfg.maxHeroPromotions );
		cachedHeroElevations_.reserve( std::max( cfg.maxHeroPromotions, cfg.maxHeroDemotions ) );
		sortedPromoScratch_.reserve( cfg.maxHeroPromotions );
		diag_.currentPromotionCapacity = cfg.maxHeroPromotions;
		diag_.recommendedPromotionCapacity = cfg.maxHeroPromotions;
		diag_.currentDemotionCapacity = cfg.maxHeroDemotions;
	}

	void reset( const GpuMassiveCrowdSimConfig& cfg ) {
		cfg_ = cfg;
		activeHeroes_.clear();
		pendingDemotions_.clear();
		pendingCpuReleaseSlots_.clear();
		recycledCpuSlots_.clear();
		cachedHeroElevations_.clear();
		sortedPromoScratch_.clear();
		activeHeroes_.reserve( cfg.maxHeroPromotions );
		pendingDemotions_.reserve( cfg.maxHeroDemotions );
		pendingCpuReleaseSlots_.reserve( cfg.maxHeroDemotions );
		recycledCpuSlots_.reserve( cfg.maxHeroPromotions );
		cachedHeroElevations_.reserve( std::max( cfg.maxHeroPromotions, cfg.maxHeroDemotions ) );
		sortedPromoScratch_.reserve( cfg.maxHeroPromotions );
		diag_ = HeroExtractionDiagnostics{};
		diag_.currentPromotionCapacity = cfg.maxHeroPromotions;
		diag_.recommendedPromotionCapacity = cfg.maxHeroPromotions;
		diag_.currentDemotionCapacity = cfg.maxHeroDemotions;
	}

	// Registers a zero-allocation world terrain elevation sampler (worldXCm, worldZCm -> elevation in meters)
	// so GPU-promoted heroes spawn at exact terrain Z instead of snapping to z = 0.
	void setTerrainHeightSampler( TerrainHeightMetersFn fn, void* userData = nullptr ) noexcept {
		terrainHeightFn_ = fn;
		terrainHeightUserData_ = userData;
	}

	void setDefaultTerrainElevationM( float elevationM ) noexcept {
		defaultTerrainElevationM_ = std::isfinite( elevationM ) ? elevationM : 0.0f;
	}

	// Inspects GPU Pass-4 atomic counters, tracks explicit hero promotion overflow, warns loudly,
	// and computes the next geometric extraction buffer capacity so deferred hero candidates are
	// captured cleanly without vanishing silently. Returns true if the GPU buffer should grow.
	bool observeGpuCounters( const GpuCrowdCounters& counters ) {
		diag_.lastPromotedCount = counters.promotedCount;
		diag_.lastOverflowCount = counters.promotionOverflowCount;
		diag_.lastOverfullCellTruncations = counters.overfullCellTruncations;
		diag_.totalOverfullCellTruncations += counters.overfullCellTruncations;
		diag_.currentPromotionCapacity = cfg_.maxHeroPromotions;
		diag_.currentDemotionCapacity = cfg_.maxHeroDemotions;
		if ( counters.promotionOverflowCount > 0u ) {
			diag_.totalOverflowCount += counters.promotionOverflowCount;
			const uint32_t minNext =
				( cfg_.maxHeroPromotions < UINT32_MAX ) ? ( cfg_.maxHeroPromotions + 1u ) : UINT32_MAX;
			const uint32_t required = std::max( counters.promotedCount, minNext );
			const uint32_t nextCap = computeGrownHeroBufferCapacity( cfg_.maxHeroPromotions, required );
			diag_.recommendedPromotionCapacity = std::max( diag_.recommendedPromotionCapacity, nextCap );
			diag_.promotionBufferGrowthNeeded = ( diag_.recommendedPromotionCapacity > cfg_.maxHeroPromotions );
			activeHeroes_.reserve( diag_.recommendedPromotionCapacity );
			recycledCpuSlots_.reserve( diag_.recommendedPromotionCapacity );
			sortedPromoScratch_.reserve( diag_.recommendedPromotionCapacity );
			if ( warnOnOverflow_ ) {
				std::fprintf( stderr,
							  "[WARN] CrowdHeroBridge: GPU hero promotion overflow (%u deferred of %u "
							  "candidates, cap=%u); recommend growing hero extraction buffer to %u slots\n",
							  counters.promotionOverflowCount, counters.promotedCount,
							  cfg_.maxHeroPromotions, diag_.recommendedPromotionCapacity );
			}
			return diag_.promotionBufferGrowthNeeded;
		}
		diag_.promotionBufferGrowthNeeded = false;
		return false;
	}

	// Updates tracked promotion buffer capacity after the caller resizes the GPU hero extraction buffer.
	void setHeroPromotionCapacity( uint32_t newCapacity ) {
		const uint32_t cap = std::max( newCapacity, 1u );
		cfg_.maxHeroPromotions = cap;
		diag_.currentPromotionCapacity = cap;
		diag_.recommendedPromotionCapacity = std::max( diag_.recommendedPromotionCapacity, cap );
		diag_.promotionBufferGrowthNeeded = false;
		activeHeroes_.reserve( cap );
		recycledCpuSlots_.reserve( cap );
		sortedPromoScratch_.reserve( cap );
	}

	void setWarnOnOverflow( bool enable ) noexcept { warnOnOverflow_ = enable; }
	void setMaxActiveHeroes( uint32_t maxActive ) noexcept { maxActiveHeroes_ = maxActive; }
	[[nodiscard]] uint32_t maxActiveHeroes() const noexcept { return maxActiveHeroes_; }
	[[nodiscard]] const HeroExtractionDiagnostics& diagnostics() const noexcept { return diag_; }
	[[nodiscard]] const GpuMassiveCrowdSimConfig& config() const noexcept { return cfg_; }

	// Exact cm <-> m unit conversion helpers for engine::ai::CrowdSteeringSystem.
	[[nodiscard]] static CrowdAgentDesc toCpuCrowdAgentDesc( const FrontierHeroPromotionRecord& rec,
															 const GpuMassiveCrowdSimConfig& cfg,
															 float massKg = 75.0f,
															 float terrainElevationM = 0.0f ) noexcept {
		constexpr float kCmToM = 0.01f;
		const float yaw = crowd_detail::unpackHeadingSnorm( rec.agent.headingSnorm );
		const float dx = rec.agent.goalXZ.x - rec.agent.posXZ.x;
		const float dz = rec.agent.goalXZ.y - rec.agent.posXZ.y;
		const float gLen = std::sqrt( dx * dx + dz * dz );
		const float panic01 = crowd_detail::unpackPanicUnorm( rec.agent.panicUnorm );
		const float speedMps = cfg.desiredSpeedCmS * kCmToM * ( 1.0f + cfg.panicSpeedBoostScale * panic01 );
		const engine::core::V2 prefVel =
			( gLen > 1.0f ) ? engine::core::V2{ ( dx / gLen ) * speedMps, ( dz / gLen ) * speedMps }
							: engine::core::V2{ 0.0f, 0.0f };
		const float safeZ = std::isfinite( terrainElevationM ) ? terrainElevationM : 0.0f;

		CrowdAgentDesc d{};
		d.agentId = rec.agentId;
		d.posM = engine::core::V3{ rec.agent.posXZ.x * kCmToM, rec.agent.posXZ.y * kCmToM, safeZ };
		d.velMps = engine::core::V2{ rec.agent.velXZ.x * kCmToM, rec.agent.velXZ.y * kCmToM };
		d.prefVelMps = prefVel;
		d.heading = engine::core::V2{ std::cos( yaw ), std::sin( yaw ) };
		d.radiusM = cfg.agentRadiusCm * kCmToM;
		d.massKg = massKg;
		d.maxSpeedMps = cfg.maxSpeedCmS * kCmToM * ( 1.0f + cfg.panicSpeedBoostScale * panic01 );
		d.maxAccelMps2 = cfg.maxAccelCmS2 * kCmToM;
		d.maxTurnRateRadS = cfg.maxTurnRateRadS;
		d.neighborDistM = cfg.neighborRadiusCm * kCmToM;
		d.timeHorizonSec = cfg.timeHorizonSec;
		d.active = true;
		return d;
	}

	// Ingest newly GPU-promoted records with an arbitrary caller-supplied terrain height callable
	// `float(float worldXCm, float worldZCm)` returning terrain elevation in meters (0 heap allocs!).
	template <typename TerrainHeightCallable>
	uint32_t ingestPromotionsWithTerrain( std::span<const FrontierHeroPromotionRecord> records,
										  CrowdSteeringSystem& cpuCrowd,
										  TerrainHeightCallable&& sampleTerrainZM, float heroMassKg = 75.0f ) {
		flushPendingCpuReleases( cpuCrowd );
		prepareDeterministicPromotions( records );
		diag_.lastCpuCapacityDeferredCount = 0u;
		uint32_t added = 0u;
		for ( const auto& rec : sortedPromoScratch_ ) {
			bool exists = false;
			for ( const auto& h : activeHeroes_ ) {
				if ( h.agentId == rec.agentId ) {
					exists = true;
					break;
				}
			}
			if ( exists )
				continue;

			if ( maxActiveHeroes_ > 0u && activeHeroes_.size() >= size_t( maxActiveHeroes_ ) ) {
				++diag_.lastCpuCapacityDeferredCount;
				++diag_.totalCpuCapacityDeferredCount;
				(void)queueExplicitDemotion( rec.agentId, rec.agent );
				continue;
			}

			const float terrainZM = sampleTerrainZM( rec.agent.posXZ.x, rec.agent.posXZ.y );
			const CrowdAgentDesc desc = toCpuCrowdAgentDesc( rec, cfg_, heroMassKg, terrainZM );
			uint32_t cpuSlot = UINT32_MAX;
			while ( !recycledCpuSlots_.empty() ) {
				const uint32_t cand = recycledCpuSlots_.back();
				recycledCpuSlots_.pop_back();
				if ( cand < cpuCrowd.agentCount() && cpuCrowd.resetAgent( cand, desc ) ) {
					cpuSlot = cand;
					break;
				}
			}
			if ( cpuSlot == UINT32_MAX )
				cpuSlot = cpuCrowd.addAgent( desc );
			if ( cpuSlot == UINT32_MAX ) {
				// Return agent to GPU rather than leaving it frozen with kCrowdFlagPromotedHero!
				++diag_.lastCpuCapacityDeferredCount;
				++diag_.totalCpuCapacityDeferredCount;
				(void)queueExplicitDemotion( rec.agentId, rec.agent );
				continue;
			}

			ActiveHeroEntry entry{};
			entry.agentId = rec.agentId;
			entry.cpuCrowdSlot = cpuSlot;
			entry.goalXZ = rec.agent.goalXZ;
			entry.panic01 = crowd_detail::unpackPanicUnorm( rec.agent.panicUnorm );
			entry.faction = rec.agent.faction;
			entry.preservedFlags = uint16_t( ( rec.agent.flags & ~kCrowdFlagPromotedHero ) | kCrowdFlagActive );
			activeHeroes_.push_back( entry );
			++added;
		}
		return added;
	}

	template <typename TerrainHeightCallable>
	uint32_t ingestPromotionsWithTerrain( std::span<const FrontierHeroPromotionRecord> records,
										  const GpuCrowdCounters& counters, CrowdSteeringSystem& cpuCrowd,
										  TerrainHeightCallable&& sampleTerrainZM, float heroMassKg = 75.0f ) {
		(void)observeGpuCounters( counters );
		return ingestPromotionsWithTerrain( records, cpuCrowd,
											std::forward<TerrainHeightCallable>( sampleTerrainZM ),
											heroMassKg );
	}

	// Ingest newly GPU-promoted records, preventing duplicates, and register into CPU CrowdSteeringSystem
	// using the configured terrain elevation sampler (or cached prior hero elevation / default Z).
	uint32_t ingestPromotions( std::span<const FrontierHeroPromotionRecord> records,
							   CrowdSteeringSystem& cpuCrowd, float heroMassKg = 75.0f ) {
		flushPendingCpuReleases( cpuCrowd );
		prepareDeterministicPromotions( records );
		diag_.lastCpuCapacityDeferredCount = 0u;
		uint32_t added = 0u;
		for ( const auto& rec : sortedPromoScratch_ ) {
			bool exists = false;
			for ( const auto& h : activeHeroes_ ) {
				if ( h.agentId == rec.agentId ) {
					exists = true;
					break;
				}
			}
			if ( exists )
				continue;

			if ( maxActiveHeroes_ > 0u && activeHeroes_.size() >= size_t( maxActiveHeroes_ ) ) {
				++diag_.lastCpuCapacityDeferredCount;
				++diag_.totalCpuCapacityDeferredCount;
				(void)queueExplicitDemotion( rec.agentId, rec.agent );
				continue;
			}

			const float terrainZM = resolveTerrainElevationM( rec.agentId, rec.agent.posXZ );
			const CrowdAgentDesc desc = toCpuCrowdAgentDesc( rec, cfg_, heroMassKg, terrainZM );
			uint32_t cpuSlot = UINT32_MAX;
			while ( !recycledCpuSlots_.empty() ) {
				const uint32_t cand = recycledCpuSlots_.back();
				recycledCpuSlots_.pop_back();
				if ( cand < cpuCrowd.agentCount() && cpuCrowd.resetAgent( cand, desc ) ) {
					cpuSlot = cand;
					break;
				}
			}
			if ( cpuSlot == UINT32_MAX )
				cpuSlot = cpuCrowd.addAgent( desc );
			if ( cpuSlot == UINT32_MAX ) {
				// Return agent to GPU rather than leaving it frozen with kCrowdFlagPromotedHero!
				++diag_.lastCpuCapacityDeferredCount;
				++diag_.totalCpuCapacityDeferredCount;
				(void)queueExplicitDemotion( rec.agentId, rec.agent );
				continue;
			}

			ActiveHeroEntry entry{};
			entry.agentId = rec.agentId;
			entry.cpuCrowdSlot = cpuSlot;
			entry.goalXZ = rec.agent.goalXZ;
			entry.panic01 = crowd_detail::unpackPanicUnorm( rec.agent.panicUnorm );
			entry.faction = rec.agent.faction;
			entry.preservedFlags = uint16_t( ( rec.agent.flags & ~kCrowdFlagPromotedHero ) | kCrowdFlagActive );
			activeHeroes_.push_back( entry );
			++added;
		}
		return added;
	}

	// Collects CPU heroes that moved outside (heroRadiusCm + heroHysteresisCm), deactivates them in CPU
	// CrowdSteeringSystem, and packs exact pop-free FrontierHeroDemotionRecord entries for next GPU tick!
	// Preserves any pending explicit demotions until clearPendingDemotions() is called after GPU upload.
	uint32_t collectDemotions( CrowdFloat2 cameraPosXZ, CrowdSteeringSystem& cpuCrowd ) {
		flushPendingCpuReleases( cpuCrowd );
		constexpr float kMToCm = 100.0f;
		const float demoteDist = cfg_.heroRadiusCm + cfg_.heroHysteresisCm;
		const float demoteDistSq = demoteDist * demoteDist;

		size_t writeIdx = 0u;
		for ( size_t i = 0u; i < activeHeroes_.size(); ++i ) {
			const ActiveHeroEntry& h = activeHeroes_[i];
			const engine::core::V3 posM = cpuCrowd.position( h.cpuCrowdSlot );
			const engine::core::V2 velM = cpuCrowd.velocity( h.cpuCrowdSlot );
			const engine::core::V2 head = cpuCrowd.heading( h.cpuCrowdSlot );
			const CrowdFloat2 posXZ{ posM.x * kMToCm, posM.y * kMToCm };
			const CrowdFloat2 velXZ{ velM.x * kMToCm, velM.y * kMToCm };
			const float dx = posXZ.x - cameraPosXZ.x;
			const float dz = posXZ.y - cameraPosXZ.y;

			if ( ( dx * dx + dz * dz ) > demoteDistSq ) {
				FrontierHeroDemotionRecord drec{};
				drec.agentId = h.agentId;
				drec.flags = 1u;
				drec.agent.posXZ = posXZ;
				drec.agent.velXZ = velXZ;
				drec.agent.goalXZ = h.goalXZ;
				drec.agent.headingSnorm = crowd_detail::packHeadingSnorm( std::atan2( head.y, head.x ) );
				drec.agent.panicUnorm = crowd_detail::packPanicUnorm( h.panic01 );
				drec.agent.faction = h.faction;
				drec.agent.state = ( h.panic01 >= cfg_.panicFleeThreshold ) ? CrowdStateFlee : CrowdStateWalk;
				drec.agent.flags = uint16_t(
					( h.preservedFlags & ~uint16_t( kCrowdFlagPromotedHero | kCrowdFlagLodInitialized ) ) |
					kCrowdFlagActive );
				if ( appendOrUpdateDemotion( drec ) ) {
					recordCachedElevation( h.agentId, posM.z );
					cpuCrowd.setActive( h.cpuCrowdSlot, false );
					recycledCpuSlots_.push_back( h.cpuCrowdSlot );
				} else {
					activeHeroes_[writeIdx++] = h;
				}
			} else {
				activeHeroes_[writeIdx++] = h;
			}
		}
		activeHeroes_.resize( writeIdx );
		return uint32_t( pendingDemotions_.size() );
	}

	// Queue an explicit manual demotion (useful for direct teleport/despawn or scripted handoff).
	// Deactivates the associated CPU crowd slot on the next collectDemotions/ingestPromotions call
	// (or immediately when using the 3-argument overload with CrowdSteeringSystem&).
	bool queueExplicitDemotion( uint32_t agentId, const FrontierCrowdAgent& liveState ) {
		FrontierHeroDemotionRecord rec{};
		rec.agentId = agentId;
		rec.flags = 1u;
		rec.agent = liveState;
		rec.agent.flags = uint16_t( ( rec.agent.flags & ~kCrowdFlagPromotedHero ) | kCrowdFlagActive );
		if ( rec.agent.state == CrowdStatePromotedHero )
			rec.agent.state = CrowdStateWalk;
		if ( !appendOrUpdateDemotion( rec ) )
			return false;

		size_t writeIdx = 0u;
		for ( size_t i = 0u; i < activeHeroes_.size(); ++i ) {
			if ( activeHeroes_[i].agentId == agentId ) {
				pendingCpuReleaseSlots_.push_back( activeHeroes_[i].cpuCrowdSlot );
			} else {
				activeHeroes_[writeIdx++] = activeHeroes_[i];
			}
		}
		activeHeroes_.resize( writeIdx );
		return true;
	}

	bool queueExplicitDemotion( uint32_t agentId, const FrontierCrowdAgent& liveState,
								CrowdSteeringSystem& cpuCrowd ) {
		if ( !queueExplicitDemotion( agentId, liveState ) )
			return false;
		flushPendingCpuReleases( cpuCrowd );
		return true;
	}

	// Counter-aware promotion ingest: logs/tracks GPU overflow before ingesting extracted hero records.
	uint32_t ingestPromotions( std::span<const FrontierHeroPromotionRecord> records,
							   const GpuCrowdCounters& counters, CrowdSteeringSystem& cpuCrowd,
							   float heroMassKg = 75.0f ) {
		(void)observeGpuCounters( counters );
		return ingestPromotions( records, cpuCrowd, heroMassKg );
	}

	[[nodiscard]] std::span<const ActiveHeroEntry> activeHeroes() const noexcept { return activeHeroes_; }
	[[nodiscard]] std::span<const FrontierHeroDemotionRecord> pendingDemotions() const noexcept {
		return pendingDemotions_;
	}
	void clearPendingDemotions() noexcept { pendingDemotions_.clear(); }
};

#ifdef __OBJC__
// Grows a Metal GPU hero extraction buffer whenever GpuCrowdCounters reports overflow (or capacity is unset),
// emitting a clear diagnostic warning so zero hero agents vanish silently on crowd surges.
inline bool ensureHeroPromotionBufferCapacity( id<MTLDevice> device, __strong id<MTLBuffer>& heroPromoBuf,
											   uint32_t& currentCapacity, const GpuCrowdCounters& counters,
											   bool warnOnGrow = true ) {
	if ( counters.promotionOverflowCount == 0u && heroPromoBuf != nil && currentCapacity > 0u ) {
		return false;
	}
	const uint32_t required = std::max( counters.promotedCount, std::max( currentCapacity, 1u ) );
	const uint32_t nextCap = computeGrownHeroBufferCapacity( currentCapacity, required );
	if ( nextCap <= currentCapacity && heroPromoBuf != nil ) {
		return false;
	}
	if ( device == nil ) {
		return false;
	}
	id<MTLBuffer> grown =
		[device newBufferWithLength:size_t( nextCap ) * sizeof( FrontierHeroPromotionRecord )
							options:MTLResourceStorageModeShared];
	if ( grown == nil ) {
		if ( warnOnGrow ) {
			std::fprintf( stderr,
						  "[WARN] GpuMassiveCrowdSim: hero promotion overflow (%u deferred of %u candidates) "
						  "and failed allocating grown buffer (%u slots)\n",
						  counters.promotionOverflowCount, counters.promotedCount, nextCap );
		}
		return false;
	}
	if ( warnOnGrow && counters.promotionOverflowCount > 0u ) {
		std::fprintf( stderr,
					  "[WARN] GpuMassiveCrowdSim: hero promotion overflow (%u deferred of %u candidates); "
					  "grew hero extraction buffer %u -> %u slots\n",
					  counters.promotionOverflowCount, counters.promotedCount, currentCapacity, nextCap );
	}
	heroPromoBuf = grown;
	currentCapacity = nextCap;
	return true;
}

inline bool ensureHeroDemotionBufferCapacity( id<MTLDevice> device, __strong id<MTLBuffer>& heroDemoteBuf,
											  uint32_t& currentCapacity, uint32_t requiredCount,
											  bool warnOnGrow = true ) {
	if ( requiredCount <= currentCapacity && heroDemoteBuf != nil ) {
		return false;
	}
	if ( device == nil ) {
		return false;
	}
	const uint32_t nextCap = computeGrownHeroBufferCapacity( currentCapacity, requiredCount );
	id<MTLBuffer> grown =
		[device newBufferWithLength:size_t( nextCap ) * sizeof( FrontierHeroDemotionRecord )
							options:MTLResourceStorageModeShared];
	if ( grown == nil ) {
		return false;
	}
	if ( warnOnGrow && currentCapacity > 0u ) {
		std::fprintf( stderr, "[WARN] GpuMassiveCrowdSim: grew hero demotion buffer %u -> %u slots\n",
					  currentCapacity, nextCap );
	}
	heroDemoteBuf = grown;
	currentCapacity = nextCap;
	return true;
}

// ============================================================================
// Engine Metal 4-Pass Massive Crowd Runner (Dispatches All 8 Crowd Kernels)
// Defined strictly under __OBJC__ so pure C++20 and ObjC++ TUs share identical
// C++ ABI with zero ODR divergence.
// ============================================================================
class GpuMassiveCrowdSimRunner {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;

	id<MTLComputePipelineState> psoClear_ = nil;
	id<MTLComputePipelineState> psoDemote_ = nil;
	id<MTLComputePipelineState> psoHashCount_ = nil;
	id<MTLComputePipelineState> psoScan512_ = nil;
	id<MTLComputePipelineState> psoScanAdd_ = nil;
	id<MTLComputePipelineState> psoScatter_ = nil;
	id<MTLComputePipelineState> psoSortCellsSmall_ = nil;
	id<MTLComputePipelineState> psoSortCellsLarge_ = nil;
	id<MTLComputePipelineState> psoStep_ = nil;
	id<MTLComputePipelineState> psoLodPromote_ = nil;
	id<MTLComputePipelineState> psoSelectPromos_ = nil;

	id<MTLBuffer> bufAgentsA_ = nil;
	id<MTLBuffer> bufAgentsB_ = nil;
	id<MTLBuffer> bufAgentIdsA_ = nil;
	id<MTLBuffer> bufAgentIdsB_ = nil;
	id<MTLBuffer> bufAgentIdToSlot_ = nil;
	id<MTLBuffer> bufAgentCell_ = nil;
	id<MTLBuffer> bufAgentRank_ = nil;
	id<MTLBuffer> bufCellCounts_ = nil;
	id<MTLBuffer> bufCellOffsets_ = nil;
	id<MTLBuffer> bufBlockSumsL1_ = nil;
	id<MTLBuffer> bufBlockSumsL2_ = nil;
	id<MTLBuffer> bufDummySum_ = nil;
	id<MTLBuffer> bufFlowField_ = nil;
	id<MTLBuffer> bufThreats_ = nil;
	id<MTLBuffer> bufHeroPromotions_ = nil;
	id<MTLBuffer> bufHeroDemotions_ = nil;
	id<MTLBuffer> bufCounters_ = nil;

	GpuMassiveCrowdSimConfig cfg_{};
	uint32_t maxAgents_ = 0u;
	uint32_t buckets_ = 0u;
	uint32_t blocksL1_ = 1u;
	uint32_t blocksL2_ = 1u;
	uint32_t heroPromotionCap_ = 0u;
	uint32_t heroDemotionCap_ = 0u;
	uint32_t publishedIdBufferIdx_ = 0u;
	uint32_t pendingThreatCount_ = 0u;
	float pendingStepDt_ = 0.0f;
	bool pendingIdSwap_ = false;
	GpuCrowdSubmissionStats subStats_{};
	bool ready_ = false;

	[[nodiscard]] id<MTLBuffer> activeAgentIdsBuf() const noexcept {
		return ( publishedIdBufferIdx_ == 0u ) ? bufAgentIdsA_ : bufAgentIdsB_;
	}
	[[nodiscard]] id<MTLBuffer> stagingAgentIdsBuf() const noexcept {
		return ( publishedIdBufferIdx_ == 0u ) ? bufAgentIdsB_ : bufAgentIdsA_;
	}

	[[nodiscard]] static id<MTLComputePipelineState> makePipe( id<MTLDevice> dev, id<MTLLibrary> lib,
															   const char* fnName ) noexcept {
		if ( dev == nil || lib == nil || fnName == nullptr )
			return nil;
		id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:fnName]];
		if ( fn == nil )
			return nil;
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
		(void)err;
		return pso;
	}

public:
	bool init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const GpuMassiveCrowdSimConfig& c, uint32_t maxAgentsOverride = 0u ) noexcept {
		ready_ = false;
		if ( dev == nil || q == nil || lib == nil )
			return false;

		const uint32_t maxAgents = ( maxAgentsOverride > 0u ) ? maxAgentsOverride : c.defaultMaxAgents;
		if ( maxAgents == 0u || c.hashTableBuckets < 64u || c.flowGridWidth == 0u || c.flowGridHeight == 0u )
			return false;

		const uint32_t buckets =
			std::has_single_bit( c.hashTableBuckets ) ? c.hashTableBuckets : std::bit_ceil( c.hashTableBuckets );
		const uint32_t blocksL1 = std::max( 1u, crowdPrefixScanBlockCount( buckets ) );
		const uint32_t blocksL2 = std::max( 1u, crowdPrefixScanBlockCount( blocksL1 ) );
		if ( blocksL2 > kCrowdScanBlockElements )
			return false;

		id<MTLComputePipelineState> pClear = makePipe( dev, lib, "gpuCrowdClear" );
		id<MTLComputePipelineState> pDemote = makePipe( dev, lib, "gpuCrowdApplyDemotions" );
		id<MTLComputePipelineState> pHash = makePipe( dev, lib, "gpuCrowdHashCount" );
		id<MTLComputePipelineState> pScan512 = makePipe( dev, lib, "gpuCrowdPrefixSum512" );
		id<MTLComputePipelineState> pScanAdd = makePipe( dev, lib, "gpuCrowdPrefixSumAddBlocks" );
		id<MTLComputePipelineState> pScatter = makePipe( dev, lib, "gpuCrowdScatter" );
		id<MTLComputePipelineState> pSortSmall = makePipe( dev, lib, "gpuCrowdSortCellsSmall" );
		id<MTLComputePipelineState> pSortLarge = makePipe( dev, lib, "gpuCrowdSortCellsLarge" );
		id<MTLComputePipelineState> pStep = makePipe( dev, lib, "gpuCrowdStepAvoidAndPanic" );
		id<MTLComputePipelineState> pLod = makePipe( dev, lib, "gpuCrowdLodAndPromote" );
		id<MTLComputePipelineState> pSelectPromos = makePipe( dev, lib, "gpuCrowdSelectPromotions" );
		if ( pClear == nil || pDemote == nil || pHash == nil || pScan512 == nil || pScanAdd == nil ||
			 pScatter == nil || pSortSmall == nil || pSortLarge == nil || pStep == nil || pLod == nil ||
			 pSelectPromos == nil ) {
			return false;
		}

		auto mkBuf = [&]( size_t bytes ) noexcept -> id<MTLBuffer> {
			return [dev newBufferWithLength:std::max<size_t>( 16u, bytes )
									options:MTLResourceStorageModeShared];
		};

		const uint32_t promoCap = std::max( 1u, c.maxHeroPromotions );
		const uint32_t demoteCap = std::max( 1u, c.maxHeroDemotions );
		const uint32_t threatCap = std::max( 1u, c.maxThreatImpulses );

		id<MTLBuffer> bAgentsA = mkBuf( size_t( maxAgents ) * sizeof( FrontierCrowdAgent ) );
		id<MTLBuffer> bAgentsB = mkBuf( size_t( maxAgents ) * sizeof( FrontierCrowdAgent ) );
		id<MTLBuffer> bIdsA = mkBuf( size_t( maxAgents ) * sizeof( uint32_t ) );
		id<MTLBuffer> bIdsB = mkBuf( size_t( maxAgents ) * sizeof( uint32_t ) );
		id<MTLBuffer> bIdToSlot = mkBuf( size_t( maxAgents ) * sizeof( uint32_t ) );
		id<MTLBuffer> bCell = mkBuf( size_t( maxAgents ) * sizeof( uint32_t ) );
		id<MTLBuffer> bRank = mkBuf( size_t( maxAgents ) * sizeof( uint32_t ) );
		id<MTLBuffer> bCounts = mkBuf( size_t( buckets ) * sizeof( uint32_t ) );
		id<MTLBuffer> bOffsets = mkBuf( size_t( buckets ) * sizeof( uint32_t ) );
		id<MTLBuffer> bSumsL1 = mkBuf( size_t( blocksL1 ) * sizeof( uint32_t ) );
		id<MTLBuffer> bSumsL2 = mkBuf( size_t( blocksL2 ) * sizeof( uint32_t ) );
		id<MTLBuffer> bDummy = mkBuf( 16u );
		id<MTLBuffer> bFlow = mkBuf( size_t( c.flowGridWidth ) * size_t( c.flowGridHeight ) * 4u );
		id<MTLBuffer> bThreats = mkBuf( size_t( threatCap ) * sizeof( CrowdThreatImpulse ) );
		id<MTLBuffer> bPromos = mkBuf( size_t( promoCap ) * sizeof( FrontierHeroPromotionRecord ) );
		id<MTLBuffer> bDemotes = mkBuf( size_t( demoteCap ) * sizeof( FrontierHeroDemotionRecord ) );
		id<MTLBuffer> bCounters = mkBuf( sizeof( GpuCrowdCounters ) );

		if ( bAgentsA == nil || bAgentsB == nil || bIdsA == nil || bIdsB == nil || bIdToSlot == nil ||
			 bCell == nil || bRank == nil || bCounts == nil || bOffsets == nil || bSumsL1 == nil ||
			 bSumsL2 == nil || bDummy == nil || bFlow == nil || bThreats == nil || bPromos == nil ||
			 bDemotes == nil || bCounters == nil ) {
			return false;
		}

		gpu_ = dev;
		queue_ = q;
		cfg_ = c;
		maxAgents_ = maxAgents;
		buckets_ = buckets;
		blocksL1_ = blocksL1;
		blocksL2_ = blocksL2;
		heroPromotionCap_ = promoCap;
		heroDemotionCap_ = demoteCap;

		psoClear_ = pClear;
		psoDemote_ = pDemote;
		psoHashCount_ = pHash;
		psoScan512_ = pScan512;
		psoScanAdd_ = pScanAdd;
		psoScatter_ = pScatter;
		psoSortCellsSmall_ = pSortSmall;
		psoSortCellsLarge_ = pSortLarge;
		psoStep_ = pStep;
		psoLodPromote_ = pLod;
		psoSelectPromos_ = pSelectPromos;
		publishedIdBufferIdx_ = 0u;
		pendingThreatCount_ = 0u;
		pendingStepDt_ = 0.0f;
		pendingIdSwap_ = false;
		subStats_ = GpuCrowdSubmissionStats{};

		bufAgentsA_ = bAgentsA;
		bufAgentsB_ = bAgentsB;
		bufAgentIdsA_ = bIdsA;
		bufAgentIdsB_ = bIdsB;
		bufAgentIdToSlot_ = bIdToSlot;
		bufAgentCell_ = bCell;
		bufAgentRank_ = bRank;
		bufCellCounts_ = bCounts;
		bufCellOffsets_ = bOffsets;
		bufBlockSumsL1_ = bSumsL1;
		bufBlockSumsL2_ = bSumsL2;
		bufDummySum_ = bDummy;
		bufFlowField_ = bFlow;
		bufThreats_ = bThreats;
		bufHeroPromotions_ = bPromos;
		bufHeroDemotions_ = bDemotes;
		bufCounters_ = bCounters;

		std::memset( bufCounters_.contents, 0, sizeof( GpuCrowdCounters ) );
		ready_ = true;
		return true;
	}

	bool init( id<MTLDevice> dev, id<MTLLibrary> lib, const GpuMassiveCrowdSimConfig& c,
			   uint32_t maxAgentsOverride = 0u ) noexcept {
		if ( dev == nil )
			return false;
		id<MTLCommandQueue> q = [dev newCommandQueue];
		if ( q == nil )
			return false;
		return init( dev, q, lib, c, maxAgentsOverride );
	}

	[[nodiscard]] bool isReady() const noexcept { return ready_; }
	[[nodiscard]] const GpuMassiveCrowdSimConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] uint32_t maxAgents() const noexcept { return maxAgents_; }
	[[nodiscard]] uint32_t hashTableBuckets() const noexcept { return buckets_; }
	[[nodiscard]] uint32_t heroPromotionCapacity() const noexcept { return heroPromotionCap_; }
	[[nodiscard]] uint32_t heroDemotionCapacity() const noexcept { return heroDemotionCap_; }

	bool uploadAgents( std::span<const FrontierCrowdAgent> agents ) noexcept {
		if ( !ready_ || agents.size() > size_t( maxAgents_ ) )
			return false;
		if ( !agents.empty() )
			std::memcpy( bufAgentsA_.contents, agents.data(), agents.size() * sizeof( FrontierCrowdAgent ) );
		id<MTLBuffer> activeIds = activeAgentIdsBuf();
		auto* ids = static_cast<uint32_t*>( activeIds.contents );
		auto* idToSlot = static_cast<uint32_t*>( bufAgentIdToSlot_.contents );
		for ( uint32_t i = 0u; i < uint32_t( agents.size() ); ++i ) {
			ids[i] = i;
			idToSlot[i] = i;
		}
		pendingIdSwap_ = false;
		return true;
	}

	bool uploadFlowField( std::span<const uint32_t> packedHalf2 ) noexcept {
		if ( !ready_ )
			return false;
		const size_t cap = size_t( cfg_.flowGridWidth ) * size_t( cfg_.flowGridHeight );
		if ( packedHalf2.size() != cap )
			return false;
		std::memcpy( bufFlowField_.contents, packedHalf2.data(), cap * sizeof( uint32_t ) );
		return true;
	}

	bool uploadThreats( std::span<const CrowdThreatImpulse> threats ) noexcept {
		if ( !ready_ )
			return false;
		subStats_.lastThreatDroppedCount = 0u;
		if ( threats.empty() )
			return true;
		if ( threats.size() > size_t( cfg_.maxThreatImpulses ) ) {
			const uint32_t dropped = static_cast<uint32_t>( threats.size() - size_t( cfg_.maxThreatImpulses ) );
			subStats_.lastThreatDroppedCount = dropped;
			subStats_.totalThreatDroppedCount += uint64_t( dropped );
			return false;
		}
		std::memcpy( bufThreats_.contents, threats.data(), threats.size() * sizeof( CrowdThreatImpulse ) );
		return true;
	}

	bool uploadDemotions( std::span<const FrontierHeroDemotionRecord> demotes, bool autoGrow = true ) noexcept {
		if ( !ready_ )
			return false;
		subStats_.lastDemotionDroppedCount = 0u;
		if ( demotes.empty() )
			return true;
		if ( demotes.size() > size_t( heroDemotionCap_ ) ) {
			if ( !autoGrow ||
				 !ensureHeroDemotionBufferCapacity( gpu_, bufHeroDemotions_, heroDemotionCap_,
													static_cast<uint32_t>( demotes.size() ) ) ) {
				const uint32_t dropped = static_cast<uint32_t>( demotes.size() - size_t( heroDemotionCap_ ) );
				subStats_.lastDemotionDroppedCount = dropped;
				subStats_.totalDemotionDroppedCount += uint64_t( dropped );
				return false;
			}
			cfg_.maxHeroDemotions = heroDemotionCap_;
		}
		std::memcpy( bufHeroDemotions_.contents, demotes.data(),
					 demotes.size() * sizeof( FrontierHeroDemotionRecord ) );
		return true;
	}

	[[nodiscard]] size_t coreAgentsAllocatedBytes() const noexcept {
		return ( bufAgentsA_ != nil ) ? size_t( bufAgentsA_.allocatedSize ) : 0u;
	}

	[[nodiscard]] size_t totalAllocatedVramBytes() const noexcept {
		if ( !ready_ )
			return 0u;
		return size_t( bufAgentsA_.allocatedSize ) + size_t( bufAgentsB_.allocatedSize ) +
			   size_t( bufAgentIdsA_.allocatedSize ) + size_t( bufAgentIdsB_.allocatedSize ) +
			   size_t( bufAgentIdToSlot_.allocatedSize ) + size_t( bufAgentCell_.allocatedSize ) +
			   size_t( bufAgentRank_.allocatedSize ) + size_t( bufCellCounts_.allocatedSize ) +
			   size_t( bufCellOffsets_.allocatedSize ) + size_t( bufBlockSumsL1_.allocatedSize ) +
			   size_t( bufBlockSumsL2_.allocatedSize ) + size_t( bufDummySum_.allocatedSize ) +
			   size_t( bufFlowField_.allocatedSize ) + size_t( bufThreats_.allocatedSize ) +
			   size_t( bufHeroPromotions_.allocatedSize ) + size_t( bufHeroDemotions_.allocatedSize ) +
			   size_t( bufCounters_.allocatedSize );
	}

	// Encodes all deterministic passes into a single MTLComputeCommandEncoder.
	// NEVER swaps published ID buffers at encode time — call finalizeStepGpu(cmd) after verifying
	// MTLCommandBufferStatusCompleted so a failed or uncommitted step leaves published state intact!
	bool encodeStepGpu( id<MTLCommandBuffer> cmd, const GpuCrowdSimParams& params ) noexcept {
		if ( !ready_ || cmd == nil )
			return false;
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil )
			return false;

		if ( params.demoteCount > heroDemotionCap_ ) {
			const uint32_t dropped = params.demoteCount - heroDemotionCap_;
			subStats_.lastDemotionDroppedCount = dropped;
			subStats_.totalDemotionDroppedCount += uint64_t( dropped );
		}
		if ( params.threatCount > cfg_.maxThreatImpulses ) {
			const uint32_t dropped = params.threatCount - cfg_.maxThreatImpulses;
			subStats_.lastThreatDroppedCount = dropped;
			subStats_.totalThreatDroppedCount += uint64_t( dropped );
		}

		GpuCrowdSimParams eff = params;
		eff.agentCount = std::min( eff.agentCount, maxAgents_ );
		eff.maxAgents = maxAgents_;
		eff.hashTableSize = buckets_;
		eff.hashTableMask = buckets_ - 1u;
		eff.hashTableBits = uint32_t( std::countr_zero( buckets_ ) );
		eff.scanElementCount = buckets_;
		eff.maxHeroPromotions = std::min( eff.maxHeroPromotions, heroPromotionCap_ );
		eff.demoteCount = std::min( eff.demoteCount, heroDemotionCap_ );
		eff.threatCount = std::min( eff.threatCount, cfg_.maxThreatImpulses );
		eff.dt = ( std::isfinite( eff.dt ) && eff.dt > 0.0f ) ? eff.dt : 0.0f;

		id<MTLBuffer> curIds = activeAgentIdsBuf();
		id<MTLBuffer> nextIds = stagingAgentIdsBuf();

		const uint32_t tg = std::clamp<uint32_t>( cfg_.threadgroupSize, 32u, 256u );
		auto dispatch1D = [&]( id<MTLComputePipelineState> pso, uint32_t threads, uint32_t groupSz ) noexcept {
			if ( threads == 0u )
				return;
			[enc setComputePipelineState:pso];
			const uint32_t groups = ( threads + groupSz - 1u ) / groupSz;
			[enc dispatchThreadgroups:MTLSizeMake( groups, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( groupSz, 1, 1 )];
		};

		// Pass 0: Clear cell histogram, counters & auxiliary scratch
		[enc setBuffer:bufCellCounts_ offset:0 atIndex:0];
		[enc setBuffer:bufCounters_ offset:0 atIndex:1];
		[enc setBuffer:bufDummySum_ offset:0 atIndex:2];
		[enc setBytes:&eff length:sizeof( eff ) atIndex:3];
		dispatch1D( psoClear_, std::max<uint32_t>( buckets_, uint32_t( kCrowdCounterCount ) ), tg );

		// Pass 0b: O(1) CPU -> GPU Hero Demotions
		if ( eff.demoteCount > 0u ) {
			[enc setBuffer:bufHeroDemotions_ offset:0 atIndex:0];
			[enc setBuffer:bufAgentsA_ offset:0 atIndex:1];
			[enc setBuffer:curIds offset:0 atIndex:2];
			[enc setBuffer:bufAgentIdToSlot_ offset:0 atIndex:3];
			[enc setBuffer:bufCounters_ offset:0 atIndex:4];
			[enc setBytes:&eff length:sizeof( eff ) atIndex:5];
			dispatch1D( psoDemote_, eff.demoteCount, std::min( tg, 64u ) );
		}

		if ( eff.agentCount > 0u ) {
			// Pass 1: 2D Morton Spatial Hash & Atomic Cell Histogram
			[enc setBuffer:bufAgentsA_ offset:0 atIndex:0];
			[enc setBuffer:bufCellCounts_ offset:0 atIndex:1];
			[enc setBuffer:bufAgentCell_ offset:0 atIndex:2];
			[enc setBuffer:bufAgentRank_ offset:0 atIndex:3];
			[enc setBytes:&eff length:sizeof( eff ) atIndex:4];
			dispatch1D( psoHashCount_, eff.agentCount, tg );

			// Pass 2a/2b: Multi-level Hardware SIMD-Group Exclusive Prefix Sum
			{
				GpuCrowdSimParams pL0 = eff;
				pL0.scanElementCount = buckets_;
				[enc setComputePipelineState:psoScan512_];
				[enc setBuffer:bufCellCounts_ offset:0 atIndex:0];
				[enc setBuffer:bufCellOffsets_ offset:0 atIndex:1];
				[enc setBuffer:bufBlockSumsL1_ offset:0 atIndex:2];
				[enc setBytes:&pL0 length:sizeof( pL0 ) atIndex:3];
				[enc dispatchThreadgroups:MTLSizeMake( blocksL1_, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			}
			if ( blocksL1_ > 1u ) {
				GpuCrowdSimParams pL1 = eff;
				pL1.scanElementCount = blocksL1_;
				[enc setComputePipelineState:psoScan512_];
				[enc setBuffer:bufBlockSumsL1_ offset:0 atIndex:0];
				[enc setBuffer:bufBlockSumsL1_ offset:0 atIndex:1];
				[enc setBuffer:( blocksL2_ > 1u ? bufBlockSumsL2_ : bufDummySum_ ) offset:0 atIndex:2];
				[enc setBytes:&pL1 length:sizeof( pL1 ) atIndex:3];
				[enc dispatchThreadgroups:MTLSizeMake( blocksL2_, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

				if ( blocksL2_ > 1u ) {
					GpuCrowdSimParams pL2 = eff;
					pL2.scanElementCount = blocksL2_;
					[enc setComputePipelineState:psoScan512_];
					[enc setBuffer:bufBlockSumsL2_ offset:0 atIndex:0];
					[enc setBuffer:bufBlockSumsL2_ offset:0 atIndex:1];
					[enc setBuffer:bufDummySum_ offset:0 atIndex:2];
					[enc setBytes:&pL2 length:sizeof( pL2 ) atIndex:3];
					[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 )
						threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

					[enc setBuffer:bufBlockSumsL1_ offset:0 atIndex:0];
					[enc setBuffer:bufBlockSumsL2_ offset:0 atIndex:1];
					[enc setBytes:&pL1 length:sizeof( pL1 ) atIndex:2];
					dispatch1D( psoScanAdd_, ( blocksL1_ + 1u ) / 2u, tg );
				}

				GpuCrowdSimParams pAdd = eff;
				pAdd.scanElementCount = buckets_;
				[enc setBuffer:bufCellOffsets_ offset:0 atIndex:0];
				[enc setBuffer:bufBlockSumsL1_ offset:0 atIndex:1];
				[enc setBytes:&pAdd length:sizeof( pAdd ) atIndex:2];
				dispatch1D( psoScanAdd_, ( buckets_ + 1u ) / 2u, tg );
			}

			// Pass 2c: Contiguous Morton-Sorted Agent Scatter + O(1) ID->Slot Table Update
			[enc setBuffer:bufAgentsA_ offset:0 atIndex:0];
			[enc setBuffer:curIds offset:0 atIndex:1];
			[enc setBuffer:bufAgentCell_ offset:0 atIndex:2];
			[enc setBuffer:bufAgentRank_ offset:0 atIndex:3];
			[enc setBuffer:bufCellOffsets_ offset:0 atIndex:4];
			[enc setBuffer:bufAgentsB_ offset:0 atIndex:5];
			[enc setBuffer:nextIds offset:0 atIndex:6];
			[enc setBuffer:bufAgentIdToSlot_ offset:0 atIndex:7];
			[enc setBytes:&eff length:sizeof( eff ) atIndex:8];
			dispatch1D( psoScatter_, eff.agentCount, tg );

			// Pass 2d-1: Deterministic Within-Cell Canonical Sort by Ascending agentId (cnt <= 16)
			[enc setBuffer:bufCellCounts_ offset:0 atIndex:0];
			[enc setBuffer:bufCellOffsets_ offset:0 atIndex:1];
			[enc setBuffer:bufAgentsB_ offset:0 atIndex:2];
			[enc setBuffer:nextIds offset:0 atIndex:3];
			[enc setBuffer:bufAgentIdToSlot_ offset:0 atIndex:4];
			[enc setBuffer:bufAgentCell_ offset:0 atIndex:5];
			[enc setBuffer:bufDummySum_ offset:0 atIndex:6];
			[enc setBytes:&eff length:sizeof( eff ) atIndex:7];
			dispatch1D( psoSortCellsSmall_, buckets_, tg );

			// Pass 2d-2: Threadgroup-Parallel Deterministic Sort for Overfull Cells (cnt > 16)
			{
				const uint32_t largeTgs = std::clamp<uint32_t>( buckets_ / 32u, 1u, 256u );
				[enc setComputePipelineState:psoSortCellsLarge_];
				[enc setBuffer:bufCellCounts_ offset:0 atIndex:0];
				[enc setBuffer:bufCellOffsets_ offset:0 atIndex:1];
				[enc setBuffer:bufAgentCell_ offset:0 atIndex:2];
				[enc setBuffer:bufDummySum_ offset:0 atIndex:3];
				[enc setBuffer:bufAgentsB_ offset:0 atIndex:4];
				[enc setBuffer:nextIds offset:0 atIndex:5];
				[enc setBuffer:bufAgentsA_ offset:0 atIndex:6];
				[enc setBuffer:bufAgentRank_ offset:0 atIndex:7];
				[enc setBuffer:bufAgentIdToSlot_ offset:0 atIndex:8];
				[enc setBytes:&eff length:sizeof( eff ) atIndex:9];
				[enc dispatchThreadgroups:MTLSizeMake( largeTgs, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			}

			// Pass 3: Coalesced 3x3 Social-Force/VO Avoidance + Lane Formation + Flow + Panic Contagion
			[enc setBuffer:bufAgentsB_ offset:0 atIndex:0];
			[enc setBuffer:bufCellCounts_ offset:0 atIndex:1];
			[enc setBuffer:bufCellOffsets_ offset:0 atIndex:2];
			[enc setBuffer:bufFlowField_ offset:0 atIndex:3];
			[enc setBuffer:bufThreats_ offset:0 atIndex:4];
			[enc setBuffer:bufAgentsA_ offset:0 atIndex:5];
			[enc setBuffer:bufCounters_ offset:0 atIndex:6];
			[enc setBytes:&eff length:sizeof( eff ) atIndex:7];
			dispatch1D( psoStep_, eff.agentCount, tg );

			// Pass 4a: Camera-Proximity LOD & Uncapped Hero Candidate Gather
			[enc setBuffer:bufAgentsA_ offset:0 atIndex:0];
			[enc setBuffer:bufAgentCell_ offset:0 atIndex:1];
			[enc setBuffer:bufAgentRank_ offset:0 atIndex:2];
			[enc setBuffer:bufCounters_ offset:0 atIndex:3];
			[enc setBytes:&eff length:sizeof( eff ) atIndex:4];
			dispatch1D( psoLodPromote_, eff.agentCount, tg );

			// Pass 4b: Deterministic Priority-Ordered Hero Promotion Selection & Commit
			{
				[enc setComputePipelineState:psoSelectPromos_];
				[enc setBuffer:bufAgentsA_ offset:0 atIndex:0];
				[enc setBuffer:nextIds offset:0 atIndex:1];
				[enc setBuffer:bufAgentCell_ offset:0 atIndex:2];
				[enc setBuffer:bufAgentRank_ offset:0 atIndex:3];
				[enc setBuffer:bufHeroPromotions_ offset:0 atIndex:4];
				[enc setBuffer:bufCounters_ offset:0 atIndex:5];
				[enc setBytes:&eff length:sizeof( eff ) atIndex:6];
				[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			}
		}

		[enc endEncoding];
		pendingIdSwap_ = ( eff.agentCount > 0u );
		pendingThreatCount_ = eff.threatCount;
		pendingStepDt_ = eff.dt;
		return true;
	}

	// Advances the published ID buffer and consumes one-shot threat impulses ONLY after verifying
	// GPU command buffer completion (MTLCommandBufferStatusCompleted). Failed/uncommitted command
	// buffers leave published state completely intact!
	bool finalizeStepGpu( id<MTLCommandBuffer> cmd ) noexcept {
		if ( !ready_ || cmd == nil || cmd.status != MTLCommandBufferStatusCompleted ) {
			pendingIdSwap_ = false;
			pendingThreatCount_ = 0u;
			pendingStepDt_ = 0.0f;
			++subStats_.failedStepCount;
			return false;
		}
		if ( pendingIdSwap_ ) {
			publishedIdBufferIdx_ ^= 1u;
			pendingIdSwap_ = false;
		}
		subStats_.lastThreatConsumedCount = 0u;
		if ( pendingThreatCount_ > 0u && bufThreats_ != nil ) {
			auto* threats = static_cast<CrowdThreatImpulse*>( bufThreats_.contents );
			const uint32_t n = std::min( pendingThreatCount_, cfg_.maxThreatImpulses );
			for ( uint32_t t = 0u; t < n; ++t ) {
				if ( ( threats[t].flags & kCrowdThreatFlagActive ) == 0u )
					continue;
				if ( ( threats[t].flags & kCrowdThreatFlagOneShot ) != 0u ) {
					threats[t].flags &= ~kCrowdThreatFlagActive;
					++subStats_.lastThreatConsumedCount;
					++subStats_.totalThreatConsumedCount;
				} else if ( ( threats[t].flags & kCrowdThreatFlagSustained ) != 0u && pendingStepDt_ > 0.0f ) {
					float remDur = std::bit_cast<float>( threats[t].reserved );
					if ( std::isfinite( remDur ) && remDur > 0.0f ) {
						remDur -= pendingStepDt_;
						if ( remDur <= 1e-6f ) {
							threats[t].flags &= ~kCrowdThreatFlagActive;
							threats[t].reserved = 0u;
							++subStats_.lastThreatConsumedCount;
							++subStats_.totalThreatConsumedCount;
						} else {
							threats[t].reserved = std::bit_cast<uint32_t>( remDur );
						}
					}
				}
			}
		}
		pendingThreatCount_ = 0u;
		pendingStepDt_ = 0.0f;
		++subStats_.completedStepCount;
		return true;
	}

	void sortHeroPromotionsInPlace() noexcept {
		if ( !ready_ || bufHeroPromotions_ == nil )
			return;
		const uint32_t count = std::min( counters().promotedCount, heroPromotionCap_ );
		if ( count > 1u ) {
			CrowdHeroBridge::sortPromotionsDeterministic( std::span<FrontierHeroPromotionRecord>(
				static_cast<FrontierHeroPromotionRecord*>( bufHeroPromotions_.contents ), count ) );
		}
	}

	// Executes all crowd passes synchronously on the runner's queue and returns GPU hardware ms (< 0 on error).
	double stepGpu( const GpuCrowdSimParams& params ) noexcept {
		if ( !ready_ || queue_ == nil )
			return -1.0;
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		if ( cmd == nil || !encodeStepGpu( cmd, params ) )
			return -1.0;
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( !finalizeStepGpu( cmd ) )
			return -1.0;
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	// Synchronizes Pass-4 hero promotions / overflows and CPU demotions with CrowdHeroBridge.
	void syncHeroBridge( CrowdHeroBridge& bridge, CrowdSteeringSystem& cpuCrowd, CrowdFloat2 cameraPosXZ,
						 float heroMassKg = 75.0f ) {
		if ( !ready_ )
			return;
		const GpuCrowdCounters c = counters();
		(void)bridge.ingestPromotions( heroPromotions(), c, cpuCrowd, heroMassKg );
		if ( ensureHeroPromotionBufferCapacity( gpu_, bufHeroPromotions_, heroPromotionCap_, c ) ) {
			cfg_.maxHeroPromotions = heroPromotionCap_;
			bridge.setHeroPromotionCapacity( heroPromotionCap_ );
		}
		(void)bridge.collectDemotions( cameraPosXZ, cpuCrowd );
	}

	[[nodiscard]] id<MTLBuffer> agentsBuffer() const noexcept { return bufAgentsA_; }
	[[nodiscard]] id<MTLBuffer> agentIdsBuffer() const noexcept { return activeAgentIdsBuf(); }
	[[nodiscard]] const FrontierCrowdAgent* agentsPtr() const noexcept {
		return ( bufAgentsA_ != nil ) ? static_cast<const FrontierCrowdAgent*>( bufAgentsA_.contents )
									  : nullptr;
	}
	[[nodiscard]] const uint32_t* agentIdsPtr() const noexcept {
		id<MTLBuffer> active = activeAgentIdsBuf();
		return ( active != nil ) ? static_cast<const uint32_t*>( active.contents ) : nullptr;
	}
	[[nodiscard]] const uint32_t* agentIdToSlotPtr() const noexcept {
		return ( bufAgentIdToSlot_ != nil ) ? static_cast<const uint32_t*>( bufAgentIdToSlot_.contents )
											: nullptr;
	}
	[[nodiscard]] const GpuCrowdSubmissionStats& submissionStats() const noexcept { return subStats_; }
	[[nodiscard]] bool hasPendingIdSwap() const noexcept { return pendingIdSwap_; }
	[[nodiscard]] const GpuCrowdCounters& counters() const noexcept {
		static constexpr GpuCrowdCounters kZeroCounters{};
		return ( bufCounters_ != nil ) ? *static_cast<const GpuCrowdCounters*>( bufCounters_.contents )
									   : kZeroCounters;
	}
	[[nodiscard]] std::span<const FrontierHeroPromotionRecord> heroPromotions() const noexcept {
		if ( !ready_ )
			return {};
		const uint32_t count = std::min( counters().promotedCount, heroPromotionCap_ );
		return std::span<const FrontierHeroPromotionRecord>(
			static_cast<const FrontierHeroPromotionRecord*>( bufHeroPromotions_.contents ), count );
	}
};
#endif // __OBJC__

// ============================================================================
// Quantitative Lane-Formation & Avoidance Analytics (CPU Evaluation Helpers)
// ============================================================================
struct CrowdCorridorMetrics {
	uint32_t activeAgents = 0u;
	uint32_t overlappingPairs = 0u;
	double overlapFraction = 0.0; // overlapping pairs / activeAgents
	double eastMeanZCm = 0.0;
	double westMeanZCm = 0.0;
	double laneSeparationCm = 0.0; // signed lateral offset (right-hand counter-flow separation)
	double meanForwardProgressCmS = 0.0;
	double meanLaneOrderParam = 0.0; // Helbing lane order parameter in [-1, +1]
};

[[nodiscard]] inline CrowdCorridorMetrics evaluateCorridorMetrics( std::span<const FrontierCrowdAgent> agents,
																   float agentRadiusCm,
																   float bandHalfWidthCm = 90.0f ) noexcept {
	CrowdCorridorMetrics m{};
	const float minSepSq = ( 2.0f * agentRadiusCm ) * ( 2.0f * agentRadiusCm );
	double sumZEast = 0.0;
	double sumZWest = 0.0;
	uint32_t cntEast = 0u;
	uint32_t cntWest = 0u;
	double sumProg = 0.0;

	for ( size_t i = 0u; i < agents.size(); ++i ) {
		const auto& a = agents[i];
		if ( ( a.flags & kCrowdFlagActive ) == 0u )
			continue;
		++m.activeAgents;
		const bool isEast = ( a.faction == 0u );
		if ( isEast ) {
			sumZEast += double( a.posXZ.y );
			++cntEast;
			sumProg += double( a.velXZ.x );
		} else {
			sumZWest += double( a.posXZ.y );
			++cntWest;
			sumProg += double( -a.velXZ.x );
		}
	}

	if ( m.activeAgents == 0u )
		return m;

	m.eastMeanZCm = ( cntEast > 0u ) ? ( sumZEast / double( cntEast ) ) : 0.0;
	m.westMeanZCm = ( cntWest > 0u ) ? ( sumZWest / double( cntWest ) ) : 0.0;
	// With right-hand bias in XZ plane: East (+X) right-normal is (0, -1) => lower Z; West (-X) right-normal is
	// (0, +1) => higher Z!
	m.laneSeparationCm = m.westMeanZCm - m.eastMeanZCm;
	m.meanForwardProgressCmS = sumProg / double( m.activeAgents );

	// Compute exact pair overlap count and Helbing longitudinal lane order parameter
	// (fraction of same-stream minus opposing-stream agents sharing the same Z band).
	double orderSum = 0.0;
	uint32_t orderDenom = 0u;
	for ( size_t i = 0u; i < agents.size(); ++i ) {
		const auto& a = agents[i];
		if ( ( a.flags & kCrowdFlagActive ) == 0u )
			continue;
		int32_t sameBand = 0;
		int32_t oppBand = 0;
		for ( size_t j = 0u; j < agents.size(); ++j ) {
			if ( i == j )
				continue;
			const auto& b = agents[j];
			if ( ( b.flags & kCrowdFlagActive ) == 0u )
				continue;
			const float dx = a.posXZ.x - b.posXZ.x;
			const float dz = a.posXZ.y - b.posXZ.y;
			if ( j > i && ( dx * dx + dz * dz ) < minSepSq )
				++m.overlappingPairs;
			if ( std::abs( dz ) <= bandHalfWidthCm && std::abs( dx ) <= 600.0f ) {
				if ( a.faction == b.faction )
					++sameBand;
				else
					++oppBand;
			}
		}
		if ( sameBand + oppBand > 0 ) {
			orderSum += double( sameBand - oppBand ) / double( sameBand + oppBand );
			++orderDenom;
		}
	}

	m.overlapFraction = double( m.overlappingPairs ) / double( m.activeAgents );
	m.meanLaneOrderParam = ( orderDenom > 0u ) ? ( orderSum / double( orderDenom ) ) : 0.0;
	return m;
}

// ============================================================================
// Pure-C++20 Spatial-Hash Pressure & Deterministic Hero Extraction Diagnostics
// Uses the exact shared Morton spatial hash and strided overfull-cell sampling
// rules from GpuMassiveCrowdSim.h / GpuMassiveCrowdSim.metal.
// ============================================================================
struct CrowdSpatialCellReport {
	uint32_t occupiedCells = 0u;
	uint32_t overfullCells = 0u;
	uint32_t maxCellOccupancy = 0u;
	uint32_t totalOverfullTruncations = 0u;
	uint32_t ring0NeighborCap = 0u;
	uint32_t reservedOuterRingBudget = 0u;
	uint32_t maxCellTailCoverageCount = 0u;
};

[[nodiscard]] inline CrowdSpatialCellReport
evaluateSpatialHashPressure( std::span<const FrontierCrowdAgent> agents,
							 const GpuMassiveCrowdSimConfig& cfg ) {
	CrowdSpatialCellReport rep{};
	const uint32_t buckets =
		std::has_single_bit( cfg.hashTableBuckets ) ? cfg.hashTableBuckets : std::bit_ceil( cfg.hashTableBuckets );
	const uint32_t hashMask = buckets - 1u;
	const uint32_t hashBits = uint32_t( std::countr_zero( buckets ) );
	const float invCell = 1.0f / std::max( cfg.cellSizeCm, 1.0f );
	const float nbRad = std::max( cfg.neighborRadiusCm, cfg.panicContagionRadiusCm );
	const int32_t maxRing = std::max( 0, int32_t( std::ceil( nbRad * invCell ) ) );

	rep.ring0NeighborCap = crowd_detail::crowdRing0NeighborCap( cfg.maxNeighborsPerAgent, maxRing );
	rep.reservedOuterRingBudget =
		( cfg.maxNeighborsPerAgent >= rep.ring0NeighborCap ) ? ( cfg.maxNeighborsPerAgent - rep.ring0NeighborCap ) : 0u;

	std::vector<uint32_t> counts( buckets, 0u );
	for ( const auto& a : agents ) {
		if ( ( a.flags & kCrowdFlagActive ) == 0u || ( a.flags & kCrowdFlagPromotedHero ) != 0u )
			continue;
		const CrowdInt2 cell = crowd_detail::worldPosToCell2D( a.posXZ, invCell );
		const uint32_t h = crowd_detail::mortonSpatialHash2D( cell.x, cell.y, hashMask, hashBits );
		++counts[h];
	}

	uint32_t densestCount = 0u;
	for ( uint32_t cnt : counts ) {
		if ( cnt == 0u )
			continue;
		++rep.occupiedCells;
		if ( cnt > densestCount )
			densestCount = cnt;
		if ( cnt > rep.ring0NeighborCap ) {
			++rep.overfullCells;
			rep.totalOverfullTruncations += cnt;
		}
	}
	rep.maxCellOccupancy = densestCount;

	// Measure distinct tail slots (>= ring0NeighborCap) reached via strided rotated sampling across
	// agents in the densest overfull bucket, proving tail agents are never starved!
	if ( densestCount > rep.ring0NeighborCap && rep.ring0NeighborCap > 0u ) {
		std::vector<uint8_t> visited( densestCount, 0u );
		for ( uint32_t slot = 0u; slot < densestCount; ++slot ) {
			for ( uint32_t k = 0u; k < rep.ring0NeighborCap; ++k ) {
				const uint32_t off =
					crowd_detail::crowdSampleCellOffset( slot, densestCount, rep.ring0NeighborCap, k );
				if ( off < densestCount )
					visited[off] = 1u;
			}
		}
		for ( uint32_t off = rep.ring0NeighborCap; off < densestCount; ++off ) {
			if ( visited[off] != 0u )
				++rep.maxCellTailCoverageCount;
		}
	}
	return rep;
}

// Pure-C++20 deterministic hero extraction matching Pass-4 hero eligibility, explicit overflow
// counting, and deterministic (distToCameraCm, agentId) promotion selection under capacity pressure.
inline uint32_t extractDeterministicHeroCandidates( std::span<const FrontierCrowdAgent> agents,
													CrowdFloat2 cameraPosXZ,
													const GpuMassiveCrowdSimConfig& cfg,
													std::vector<FrontierHeroPromotionRecord>& outPromotions,
													GpuCrowdCounters& outCounters ) {
	outPromotions.clear();
	outCounters = GpuCrowdCounters{};
	const float heroSq = cfg.heroRadiusCm * cfg.heroRadiusCm;
	for ( uint32_t i = 0u; i < uint32_t( agents.size() ); ++i ) {
		const auto& a = agents[i];
		if ( ( a.flags & kCrowdFlagActive ) == 0u || ( a.flags & kCrowdFlagPromotedHero ) != 0u )
			continue;
		const float dx = a.posXZ.x - cameraPosXZ.x;
		const float dz = a.posXZ.y - cameraPosXZ.y;
		const float dSq = dx * dx + dz * dz;
		if ( dSq <= heroSq ) {
			FrontierHeroPromotionRecord rec{};
			rec.agentId = i;
			rec.gpuSlot = i;
			rec.distToCameraCm = std::sqrt( std::max( dSq, 0.0f ) );
			rec.lodTier = CrowdLodHero;
			rec.agent = a;
			rec.agent.flags = uint16_t( rec.agent.flags | kCrowdFlagPromotedHero );
			rec.agent.state = CrowdStatePromotedHero;
			outPromotions.push_back( rec );
		}
	}
	CrowdHeroBridge::sortPromotionsDeterministic( outPromotions );
	const uint32_t totalEligible = uint32_t( outPromotions.size() );
	outCounters.promotedCount = totalEligible;
	if ( totalEligible > cfg.maxHeroPromotions ) {
		outCounters.promotionOverflowCount = totalEligible - cfg.maxHeroPromotions;
		outPromotions.resize( cfg.maxHeroPromotions );
	}
	return uint32_t( outPromotions.size() );
}

} // namespace engine::ai::frontier
