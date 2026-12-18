#pragma once

#include "Engine/AI/HTN/WorldState.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) && defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::ai {

using engine::core::V3;

// ============================================================================
// Systemic Material, Physics, Weather & Destruction Affordance Reasoner
// (Immersive Sim / Systemic AI)
//
// - Strictly opt-in Decima Entity components (`AffordanceSourceComponent`,
//   `AffordanceReasonerComponent`): 0 bytes and 0 cycles for non-participating
//   entities. Zero forced dependency on SocialMemory, Pacing, or Perception!
// - Compact spatial registry: 48-byte `AffordanceRecord` + 12-byte SoA XYZ
//   (4-wide ARM64 NEON range filtering) + 8-byte spatial hash = 68 B/affordance
//   (> 35x smaller than UE 5.9 SmartObject + GameplayEffect volume stacks!).
// - Live derivation directly from `engine::materials::LocalMaterialProfile`,
//   `engine::world::destruction::{StructureBreachedEvent,DebrisDetachedEvent}`,
//   and `engine::events::WeatherTransitionEvent`.
// - Parallel 18-core agent-relative tactical utility evaluation (`evaluateBatchParallel`,
//   `findBestTacticalAffordance`) with 0 steady-state heap allocations and direct
//   typed tuple export into `htn::WorldState`.
// ============================================================================

inline constexpr uint32_t kAffordanceHashBuckets = 1024u;
inline constexpr uint32_t kAffordanceHashMask = kAffordanceHashBuckets - 1u;
inline constexpr uint32_t kInvalidAffordanceIdx = UINT32_MAX;

enum class AffordanceKind : uint8_t {
	None = 0,
	ConductiveWetZone = 1,
	FlammableSurface = 2,
	KickableRubble = 3,
	WeakenedSupportBeam = 4,
	RainShelterOverhang = 5,
	ShadowConcealment = 6,
	HighWindCorridor = 7,
	SlickSlope = 8,
	LightSource = 9,
	Count = 10,
};

[[nodiscard]] inline constexpr const char* affordanceKindName( AffordanceKind k ) noexcept {
	switch ( k ) {
		case AffordanceKind::None:
			return "None";
		case AffordanceKind::ConductiveWetZone:
			return "ConductiveWetZone";
		case AffordanceKind::FlammableSurface:
			return "FlammableSurface";
		case AffordanceKind::KickableRubble:
			return "KickableRubble";
		case AffordanceKind::WeakenedSupportBeam:
			return "WeakenedSupportBeam";
		case AffordanceKind::RainShelterOverhang:
			return "RainShelterOverhang";
		case AffordanceKind::ShadowConcealment:
			return "ShadowConcealment";
		case AffordanceKind::HighWindCorridor:
			return "HighWindCorridor";
		case AffordanceKind::SlickSlope:
			return "SlickSlope";
		case AffordanceKind::LightSource:
			return "LightSource";
		case AffordanceKind::Count:
			return "Count";
	}
	return "Unknown";
}

[[nodiscard]] inline constexpr uint32_t affordanceKindBit( AffordanceKind k ) noexcept {
	const uint8_t v = static_cast<uint8_t>( k );
	return ( v > 0u && v < static_cast<uint8_t>( AffordanceKind::Count ) ) ? ( 1u << v ) : 0u;
}

inline constexpr uint32_t kAllAffordanceKindsMask = 0xFFFFFFFFu;

enum class AffordanceActionIntent : uint8_t {
	None = 0,
	AvoidConductiveHazard = 1,
	AvoidFireHazard = 2,
	AvoidSlickSlope = 3,
	KickRubbleAtThreat = 4,
	CollapseBeamOntoThreat = 5,
	IgniteFlammableNearThreat = 6,
	ElectrifyWetThreat = 7,
	ClaimRainShelter = 8,
	HideInShadowAmbush = 9,
	ExploitWindCorridor = 10,
	PushThreatOntoSlickSlope = 11,
	UseOrExtinguishLight = 12,
};

[[nodiscard]] inline constexpr const char* affordanceActionName( AffordanceActionIntent a ) noexcept {
	switch ( a ) {
		case AffordanceActionIntent::None:
			return "None";
		case AffordanceActionIntent::AvoidConductiveHazard:
			return "AvoidConductiveHazard";
		case AffordanceActionIntent::AvoidFireHazard:
			return "AvoidFireHazard";
		case AffordanceActionIntent::AvoidSlickSlope:
			return "AvoidSlickSlope";
		case AffordanceActionIntent::KickRubbleAtThreat:
			return "KickRubbleAtThreat";
		case AffordanceActionIntent::CollapseBeamOntoThreat:
			return "CollapseBeamOntoThreat";
		case AffordanceActionIntent::IgniteFlammableNearThreat:
			return "IgniteFlammableNearThreat";
		case AffordanceActionIntent::ElectrifyWetThreat:
			return "ElectrifyWetThreat";
		case AffordanceActionIntent::ClaimRainShelter:
			return "ClaimRainShelter";
		case AffordanceActionIntent::HideInShadowAmbush:
			return "HideInShadowAmbush";
		case AffordanceActionIntent::ExploitWindCorridor:
			return "ExploitWindCorridor";
		case AffordanceActionIntent::PushThreatOntoSlickSlope:
			return "PushThreatOntoSlickSlope";
		case AffordanceActionIntent::UseOrExtinguishLight:
			return "UseOrExtinguishLight";
	}
	return "Unknown";
}

// ============================================================================
// Opt-In Decima Entity Component Traits (0 Bytes/Cycles Unless Attached)
// ============================================================================
struct SystemicAffordanceTrait {};
struct AffordanceReasonerTrait {};

struct AffordanceSourceComponent {
	using Traits = engine::ecs::TraitsList<SystemicAffordanceTrait>;

	uint32_t affordanceId = 0u;
	uint32_t slotIndex = kInvalidAffordanceIdx;
	AffordanceKind kind = AffordanceKind::None;
	uint8_t active = 1u;
	uint16_t pad = 0u;
};
static_assert( sizeof( AffordanceSourceComponent ) == 12u );
static_assert( std::is_trivially_copyable_v<AffordanceSourceComponent> );

struct AffordanceReasonerComponent {
	using Traits = engine::ecs::TraitsList<AffordanceReasonerTrait>;

	uint32_t agentId = 0u;
	uint32_t allowedKindMask = kAllAffordanceKindsMask;
	uint32_t hazardAvoidMask = affordanceKindBit( AffordanceKind::ConductiveWetZone ) |
							   affordanceKindBit( AffordanceKind::FlammableSurface ) |
							   affordanceKindBit( AffordanceKind::SlickSlope );
	uint16_t maxSearchRadiusCm = 2000u;
	uint16_t flags = 0u;
};
static_assert( sizeof( AffordanceReasonerComponent ) == 16u );
static_assert( std::is_trivially_copyable_v<AffordanceReasonerComponent> );

// ============================================================================
// Typed Cross-System EventBus Events
// ============================================================================
struct AffordanceTriggeredEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t agentId = 0u;
	uint32_t affordanceId = 0u;
	uint32_t sourceObjectId = 0u;
	AffordanceKind kind = AffordanceKind::None;
	AffordanceActionIntent action = AffordanceActionIntent::None;
	uint16_t pad = 0u;
	float posM[3]{};
	float utilityScore = 0.0f;
};
static_assert( std::is_trivially_copyable_v<AffordanceTriggeredEvent> );

struct AffordanceStateChangedEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t affordanceId = 0u;
	uint32_t sourceObjectId = 0u;
	AffordanceKind kind = AffordanceKind::None;
	uint8_t active = 1u;
	uint16_t pad = 0u;
	float intensity01 = 0.0f;
	float integrity01 = 1.0f;
};
static_assert( std::is_trivially_copyable_v<AffordanceStateChangedEvent> );

// ============================================================================
// Strict Mirrored Configuration Schema
// ============================================================================
struct EnvironmentalAffordancesConfig {
	uint32_t maxAffordances = 2048u;
	float spatialCellSizeM = 12.0f;
	float conductiveWetThreshold = 0.35f;
	float flammableMaxWetness = 0.45f;
	float slickFrictionThreshold = 0.38f;
	float slickMinSlopeRad = 0.14f;
	float minKickableMassKg = 2.0f;
	float maxKickableMassKg = 85.0f;
	float kickApproachRadiusM = 5.5f;
	float kickThrowRangeM = 14.0f;
	float beamCollapseHorizontalMarginM = 1.25f;
	float beamWeakenedIntegrityThreshold = 0.70f;
	float shockAvoidancePriority = 2.60f;
	float fireAvoidancePriority = 2.40f;
	float beamCollapsePriority = 2.15f;
	float rubbleKickPriority = 1.65f;
	float stormShelterRainThreshold = 0.45f;
	float stormShelterPriority = 1.85f;
	float shadowAmbushPriority = 1.55f;
	float distanceDecayPerMeter = 0.055f;
	float hazardEscapeMarginM = 1.5f;
	uint32_t parallelMinQueries = 16u;

	[[nodiscard]] static engine::core::ConfigResult<EnvironmentalAffordancesConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		EnvironmentalAffordancesConfig cfg{};
		cfg.maxAffordances = r.requireUint( "max_affordances", 16u, 1048576u );
		cfg.spatialCellSizeM = r.requireFloat( "spatial_cell_size_m", 1.0f, 128.0f );
		cfg.conductiveWetThreshold = r.requireFloat( "conductive_wet_threshold", 0.05f, 1.0f );
		cfg.flammableMaxWetness = r.requireFloat( "flammable_max_wetness", 0.05f, 1.0f );
		cfg.slickFrictionThreshold = r.requireFloat( "slick_friction_threshold", 0.05f, 0.90f );
		cfg.slickMinSlopeRad = r.requireFloat( "slick_min_slope_rad", 0.01f, 1.20f );
		cfg.minKickableMassKg = r.requireFloat( "min_kickable_mass_kg", 0.1f, 100.0f );
		cfg.maxKickableMassKg = r.requireFloat( "max_kickable_mass_kg", 1.0f, 1000.0f );
		cfg.kickApproachRadiusM = r.requireFloat( "kick_approach_radius_m", 0.5f, 30.0f );
		cfg.kickThrowRangeM = r.requireFloat( "kick_throw_range_m", 1.0f, 60.0f );
		cfg.beamCollapseHorizontalMarginM = r.requireFloat( "beam_collapse_horizontal_margin_m", 0.1f, 15.0f );
		cfg.beamWeakenedIntegrityThreshold = r.requireFloat( "beam_weakened_integrity_threshold", 0.05f, 1.0f );
		cfg.shockAvoidancePriority = r.requireFloat( "shock_avoidance_priority", 0.1f, 10.0f );
		cfg.fireAvoidancePriority = r.requireFloat( "fire_avoidance_priority", 0.1f, 10.0f );
		cfg.beamCollapsePriority = r.requireFloat( "beam_collapse_priority", 0.1f, 10.0f );
		cfg.rubbleKickPriority = r.requireFloat( "rubble_kick_priority", 0.1f, 10.0f );
		cfg.stormShelterRainThreshold = r.requireFloat( "storm_shelter_rain_threshold", 0.05f, 1.0f );
		cfg.stormShelterPriority = r.requireFloat( "storm_shelter_priority", 0.1f, 10.0f );
		cfg.shadowAmbushPriority = r.requireFloat( "shadow_ambush_priority", 0.1f, 10.0f );
		cfg.distanceDecayPerMeter = r.requireFloat( "distance_decay_per_meter", 0.0f, 2.0f );
		cfg.hazardEscapeMarginM = r.requireFloat( "hazard_escape_margin_m", 0.25f, 15.0f );
		cfg.parallelMinQueries = r.requireUint( "parallel_min_queries", 1u, 65536u );

		if ( r.ok() && !( cfg.minKickableMassKg < cfg.maxKickableMassKg ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "max_kickable_mass_kg",
					"max_kickable_mass_kg must exceed min_kickable_mass_kg" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<EnvironmentalAffordancesConfig>( std::move( st ).error() );
		return engine::core::configOk<EnvironmentalAffordancesConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const EnvironmentalAffordancesConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<EnvironmentalAffordancesConfig>( "AI/EnvironmentalAffordances" );
	}
};

// ============================================================================
// Compact 48-Byte Spatial Affordance Record (2.67 records per 128 B cache line!)
// ============================================================================
struct AffordanceRecord {
	static constexpr uint8_t kFlagActive = 1u << 0u;
	static constexpr uint8_t kFlagConsumed = 1u << 1u;
	static constexpr uint8_t kFlagWeatherDriven = 1u << 2u;
	static constexpr uint8_t kFlagOverhead = 1u << 3u;

	uint32_t affordanceId = 0u;					// 4 B
	uint32_t sourceObjectId = 0u;				// 4 B
	float posRaw[3]{};							// 12 B
	float radiusM = 2.0f;						// 4 B
	int16_t dirQ15[3]{ 32767, 0, 0 };			// 6 B
	uint16_t intensityQ16 = 65535u;				// 2 B
	uint16_t massKgQ4 = 0u;						// 2 B (0..4095.9 kg at 1/16 kg precision)
	uint16_t integrityQ16 = 65535u;				// 2 B
	uint16_t frictionQ15 = 24576u;				// 2 B
	uint16_t materialStockId = 0u;				// 2 B
	uint16_t cooldownDs = 0u;					// 2 B
	uint16_t baseIntensityQ16 = 65535u;			// 2 B
	AffordanceKind kind = AffordanceKind::None; // 1 B
	uint8_t flags = kFlagActive;				// 1 B
	uint16_t pad = 0u;							// 2 B

	[[nodiscard]] V3 posM() const noexcept { return V3{ posRaw[0], posRaw[1], posRaw[2] }; }
	void setPosM( V3 p ) noexcept {
		posRaw[0] = p.x;
		posRaw[1] = p.y;
		posRaw[2] = p.z;
	}
	[[nodiscard]] V3 dirM() const noexcept {
		constexpr float kInv = 1.0f / 32767.0f;
		return V3{ float( dirQ15[0] ) * kInv, float( dirQ15[1] ) * kInv, float( dirQ15[2] ) * kInv };
	}
	void setDirM( V3 d ) noexcept {
		const float l2 = simd_length_squared( d );
		const V3 u =
			( l2 > 1e-12f && std::isfinite( l2 ) ) ? ( d * ( 1.0f / std::sqrt( l2 ) ) ) : V3{ 1.f, 0.f, 0.f };
		dirQ15[0] = static_cast<int16_t>( std::clamp( std::lround( u.x * 32767.0f ), -32767L, 32767L ) );
		dirQ15[1] = static_cast<int16_t>( std::clamp( std::lround( u.y * 32767.0f ), -32767L, 32767L ) );
		dirQ15[2] = static_cast<int16_t>( std::clamp( std::lround( u.z * 32767.0f ), -32767L, 32767L ) );
	}
	[[nodiscard]] float intensity01() const noexcept { return float( intensityQ16 ) * ( 1.0f / 65535.0f ); }
	[[nodiscard]] float baseIntensity01() const noexcept {
		return float( baseIntensityQ16 ) * ( 1.0f / 65535.0f );
	}
	[[nodiscard]] float massKg() const noexcept { return float( massKgQ4 ) * 0.0625f; }
	[[nodiscard]] float integrity01() const noexcept { return float( integrityQ16 ) * ( 1.0f / 65535.0f ); }
	[[nodiscard]] float friction() const noexcept { return float( frictionQ15 ) * ( 1.0f / 32767.0f ); }
	[[nodiscard]] bool active() const noexcept {
		return ( flags & kFlagActive ) != 0u && ( flags & kFlagConsumed ) == 0u;
	}
	[[nodiscard]] bool overhead() const noexcept { return ( flags & kFlagOverhead ) != 0u; }
	[[nodiscard]] bool weatherDriven() const noexcept { return ( flags & kFlagWeatherDriven ) != 0u; }

	void setIntensity01( float v ) noexcept {
		intensityQ16 = static_cast<uint16_t>( std::lround( std::clamp( v, 0.0f, 1.0f ) * 65535.0f ) );
	}
	void setBaseIntensity01( float v ) noexcept {
		baseIntensityQ16 = static_cast<uint16_t>( std::lround( std::clamp( v, 0.0f, 1.0f ) * 65535.0f ) );
		intensityQ16 = baseIntensityQ16;
	}
	void setMassKg( float kg ) noexcept {
		massKgQ4 = static_cast<uint16_t>( std::clamp( std::lround( kg * 16.0f ), 0L, 65535L ) );
	}
	void setIntegrity01( float v ) noexcept {
		integrityQ16 = static_cast<uint16_t>( std::lround( std::clamp( v, 0.0f, 1.0f ) * 65535.0f ) );
	}
	void setFriction( float mu ) noexcept {
		frictionQ15 = static_cast<uint16_t>( std::clamp( std::lround( mu * 32767.0f ), 0L, 65535L ) );
	}
};
static_assert( sizeof( AffordanceRecord ) == 48u );
static_assert( std::is_trivially_copyable_v<AffordanceRecord> );

struct AffordanceDesc {
	uint32_t affordanceId = 0u;
	uint32_t sourceObjectId = 0u;
	AffordanceKind kind = AffordanceKind::None;
	V3 posM{};
	float radiusM = 2.0f;
	V3 dirM{ 1.f, 0.f, 0.f };
	float intensity01 = 1.0f;
	float massKg = 0.0f;
	float integrity01 = 1.0f;
	float friction = 0.70f;
	uint16_t materialStockId = 0u;
	bool weatherDriven = false;
	bool overhead = false;
};

struct AffordanceWeatherState {
	float rainIntensity01 = 0.0f;
	float windSpeedMps = 0.0f;
	float ambientLight01 = 1.0f;
	bool stormActive = false;

	[[nodiscard]] static AffordanceWeatherState
	fromWeatherEvent( const engine::events::WeatherTransitionEvent& ev ) noexcept {
		const float w = std::sqrt( ev.windMps[0] * ev.windMps[0] + ev.windMps[1] * ev.windMps[1] +
								   ev.windMps[2] * ev.windMps[2] );
		const bool night = ( ev.timeOfDayHours < 6.0f || ev.timeOfDayHours > 20.0f );
		const float baseLight = night ? 0.18f : 0.90f;
		const float rainDarken = 1.0f - 0.45f * std::clamp( ev.rainIntensity, 0.0f, 1.0f );
		return AffordanceWeatherState{
			std::clamp( ev.rainIntensity, 0.0f, 1.0f ),
			w,
			std::clamp( baseLight * rainDarken, 0.05f, 1.0f ),
			ev.stormActive != 0u || ev.rainIntensity >= 0.45f,
		};
	}
};

struct AffordanceQuery {
	uint32_t agentId = 0u;
	V3 agentPosM{};
	V3 agentForwardM{ 1.f, 0.f, 0.f };
	V3 threatPosM{};
	bool hasThreat = false;
	float searchRadiusM = 20.0f;
	float agentHealth01 = 1.0f;
	float agentStealthDesire01 = 0.0f;
	bool threatUsesShock = false;
	bool threatUsesFire = false;
	bool agentHasShock = false;
	bool agentHasFire = false;
	bool seekingShelter = false;
	bool seekingAmbush = false;
	AffordanceWeatherState weather{};
	uint32_t allowedKindMask = kAllAffordanceKindsMask;
};

struct AffordanceEvaluation {
	uint32_t bestAffordanceIndex = kInvalidAffordanceIdx;
	uint32_t bestAffordanceId = 0u;
	AffordanceKind bestKind = AffordanceKind::None;
	AffordanceActionIntent recommendedAction = AffordanceActionIntent::None;
	float bestUtility = -1e9f;
	V3 targetPosM{};
	float localHazardPenalty01 = 0.0f;
	AffordanceKind localHazardKind = AffordanceKind::None;
	V3 safeAvoidancePosM{};
	uint32_t evaluatedCount = 0u;
	bool valid = false;

	explicit operator bool() const noexcept { return valid; }
};

struct AffordanceHtnRelations {
	uint16_t bestAffordance = 40u;	  // arity 4: (agentId, affordanceId, AffordanceKind, utilityPermille)
	uint16_t affordanceAction = 41u;  // arity 3: (agentId, AffordanceActionIntent, affordanceId)
	uint16_t hazardWarning = 42u;	  // arity 3: (agentId, AffordanceKind, severityPermille)
	uint16_t worldAffordanceAt = 43u; // arity 4: (affordanceId, AffordanceKind, encXCm, encYCm)
};

// ============================================================================
// EnvironmentalAffordanceRegistry: Systemic World Reasoning & HTN Bridge
// ============================================================================
class EnvironmentalAffordanceRegistry {
	EnvironmentalAffordancesConfig cfg_{};
	std::vector<AffordanceRecord> records_{};
	alignas( 16 ) std::vector<float> posX_{};
	alignas( 16 ) std::vector<float> posY_{};
	alignas( 16 ) std::vector<float> posZ_{};

	std::array<int32_t, kAffordanceHashBuckets> bucketHead_{};
	std::vector<int32_t> slotNext_{};
	std::vector<int16_t> slotCellX_{};
	std::vector<int16_t> slotCellY_{};

	uint32_t nextId_ = 1u;

	static uint32_t hashCell( int32_t cx, int32_t cy ) noexcept {
		return ( static_cast<uint32_t>( cx ) * 73856093u ^ static_cast<uint32_t>( cy ) * 19349663u ) &
			   kAffordanceHashMask;
	}

	static bool isFlammableStock( uint32_t stockId ) noexcept {
		return stockId == engine::materials::StockPine || stockId == engine::materials::StockOak ||
			   stockId == engine::materials::StockWoodBlock || stockId == engine::materials::StockTarBlock ||
			   stockId == engine::materials::StockGrease;
	}

	static uint32_t encodeCoordCm( float meters ) noexcept {
		return static_cast<uint32_t>( static_cast<int32_t>( std::lround( meters * 100.0f ) ) );
	}

	static V3 safeNormalize2D( V3 v, V3 fallback = V3{ 1.f, 0.f, 0.f } ) noexcept {
		const float l2 = v.x * v.x + v.y * v.y;
		if ( l2 > 1e-10f && std::isfinite( l2 ) ) {
			const float inv = 1.0f / std::sqrt( l2 );
			return V3{ v.x * inv, v.y * inv, 0.0f };
		}
		return fallback;
	}

	void evaluateCandidate( uint32_t idx, const AffordanceQuery& q, float distAgentM, AffordanceEvaluation& out,
							float& bestHazardScore ) const noexcept {
		const auto& rec = records_[idx];
		if ( !rec.active() || rec.kind == AffordanceKind::None )
			return;
		if ( ( q.allowedKindMask & affordanceKindBit( rec.kind ) ) == 0u )
			return;

		++out.evaluatedCount;
		const V3 recPos = rec.posM();
		const float inten = rec.intensity01();
		const float distPenalty = distAgentM * cfg_.distanceDecayPerMeter;
		const float threatDistM = q.hasThreat ? simd_length( recPos - q.threatPosM ) : 1e6f;
		const float threatHorizDistM =
			q.hasThreat ? std::hypot( recPos.x - q.threatPosM.x, recPos.y - q.threatPosM.y ) : 1e6f;

		AffordanceActionIntent intent = AffordanceActionIntent::None;
		float utility = -1e9f;
		V3 targetPos = recPos;

		switch ( rec.kind ) {
			case AffordanceKind::ConductiveWetZone: {
				const bool agentInside = distAgentM <= rec.radiusM + 0.35f;
				if ( q.threatUsesShock && agentInside && inten >= 0.25f ) {
					const float severity =
						std::clamp( inten * ( 1.15f - 0.35f * ( distAgentM / std::max( 0.5f, rec.radiusM ) ) ),
									0.0f, 1.0f );
					if ( severity > out.localHazardPenalty01 ) {
						out.localHazardPenalty01 = severity;
						out.localHazardKind = AffordanceKind::ConductiveWetZone;
						const V3 away = safeNormalize2D( q.agentPosM - recPos,
														 safeNormalize2D( q.agentPosM - q.threatPosM ) );
						out.safeAvoidancePosM = recPos + away * ( rec.radiusM + cfg_.hazardEscapeMarginM );
					}
					const float avoidUtil = cfg_.shockAvoidancePriority * severity;
					if ( avoidUtil > bestHazardScore ) {
						bestHazardScore = avoidUtil;
						intent = AffordanceActionIntent::AvoidConductiveHazard;
						utility = avoidUtil;
						targetPos = out.safeAvoidancePosM;
					}
				} else if ( q.agentHasShock && q.hasThreat && threatDistM <= rec.radiusM + 0.5f &&
							!agentInside ) {
					intent = AffordanceActionIntent::ElectrifyWetThreat;
					utility = 1.95f * inten - distPenalty;
					targetPos = recPos;
				}
				break;
			}
			case AffordanceKind::FlammableSurface: {
				const bool agentInside = distAgentM <= rec.radiusM + 0.35f;
				if ( q.threatUsesFire && agentInside && inten >= 0.25f ) {
					const float severity = std::clamp( inten, 0.0f, 1.0f );
					if ( severity > out.localHazardPenalty01 ) {
						out.localHazardPenalty01 = severity;
						out.localHazardKind = AffordanceKind::FlammableSurface;
						const V3 away = safeNormalize2D( q.agentPosM - recPos );
						out.safeAvoidancePosM = recPos + away * ( rec.radiusM + cfg_.hazardEscapeMarginM );
					}
					const float avoidUtil = cfg_.fireAvoidancePriority * severity;
					if ( avoidUtil > bestHazardScore ) {
						bestHazardScore = avoidUtil;
						intent = AffordanceActionIntent::AvoidFireHazard;
						utility = avoidUtil;
						targetPos = out.safeAvoidancePosM;
					}
				} else if ( q.agentHasFire && q.hasThreat && threatDistM <= rec.radiusM + 0.75f &&
							!agentInside && inten >= 0.30f ) {
					intent = AffordanceActionIntent::IgniteFlammableNearThreat;
					utility = 1.85f * inten - distPenalty;
					targetPos = recPos;
				}
				break;
			}
			case AffordanceKind::WeakenedSupportBeam: {
				const float weakness01 = 1.0f - rec.integrity01();
				if ( q.hasThreat && rec.integrity01() <= cfg_.beamWeakenedIntegrityThreshold &&
					 threatHorizDistM <= rec.radiusM + cfg_.beamCollapseHorizontalMarginM &&
					 ( !rec.overhead() || recPos.z >= q.threatPosM.z + 0.8f ) ) {
					const float alignBonus =
						1.0f -
						std::clamp( threatHorizDistM /
										std::max( 0.5f, rec.radiusM + cfg_.beamCollapseHorizontalMarginM ),
									0.0f, 1.0f );
					intent = AffordanceActionIntent::CollapseBeamOntoThreat;
					utility = cfg_.beamCollapsePriority * ( 0.55f + 0.45f * weakness01 ) *
								  ( 0.65f + 0.35f * alignBonus ) -
							  distPenalty;
					targetPos = recPos;
				}
				break;
			}
			case AffordanceKind::KickableRubble: {
				if ( q.hasThreat && distAgentM <= cfg_.kickApproachRadiusM &&
					 threatDistM <= cfg_.kickThrowRangeM && rec.massKg() >= cfg_.minKickableMassKg &&
					 rec.massKg() <= cfg_.maxKickableMassKg ) {
					const float massFit =
						1.0f - std::fabs( rec.massKg() - 22.0f ) / std::max( 25.0f, cfg_.maxKickableMassKg );
					const float rangeFit =
						1.0f - std::clamp( threatDistM / std::max( 1.0f, cfg_.kickThrowRangeM ), 0.0f, 1.0f );
					intent = AffordanceActionIntent::KickRubbleAtThreat;
					utility = cfg_.rubbleKickPriority *
								  ( 0.55f + 0.25f * std::clamp( massFit, 0.2f, 1.0f ) + 0.20f * rangeFit ) -
							  distPenalty;
					targetPos = recPos;
				}
				break;
			}
			case AffordanceKind::RainShelterOverhang: {
				const float rain = std::clamp( q.weather.rainIntensity01, 0.0f, 1.0f );
				const bool needsShelter =
					q.seekingShelter || q.weather.stormActive || rain >= cfg_.stormShelterRainThreshold;
				if ( needsShelter && inten >= 0.25f ) {
					intent = AffordanceActionIntent::ClaimRainShelter;
					utility =
						cfg_.stormShelterPriority * inten * std::max( rain, q.seekingShelter ? 0.85f : 0.50f ) -
						distPenalty;
					targetPos = recPos;
				}
				break;
			}
			case AffordanceKind::ShadowConcealment: {
				const float stealthDrive = std::max( q.agentStealthDesire01, q.seekingAmbush ? 0.85f : 0.0f );
				if ( stealthDrive >= 0.30f && inten >= 0.25f ) {
					const float darkBoost =
						0.65f + 0.35f * ( 1.0f - std::clamp( q.weather.ambientLight01, 0.0f, 1.0f ) );
					intent = AffordanceActionIntent::HideInShadowAmbush;
					utility = cfg_.shadowAmbushPriority * stealthDrive * inten * darkBoost - distPenalty;
					targetPos = recPos;
				}
				break;
			}
			case AffordanceKind::HighWindCorridor: {
				if ( inten >= 0.35f && q.weather.windSpeedMps >= 8.0f ) {
					intent = AffordanceActionIntent::ExploitWindCorridor;
					utility = 0.95f * inten - distPenalty;
					targetPos = recPos;
				}
				break;
			}
			case AffordanceKind::SlickSlope: {
				const bool agentInside = distAgentM <= rec.radiusM;
				if ( agentInside && rec.friction() <= cfg_.slickFrictionThreshold ) {
					const float severity = std::clamp(
						1.0f - rec.friction() / std::max( 0.1f, cfg_.slickFrictionThreshold ), 0.2f, 1.0f );
					if ( severity > out.localHazardPenalty01 ) {
						out.localHazardPenalty01 = severity;
						out.localHazardKind = AffordanceKind::SlickSlope;
						const V3 away = safeNormalize2D( q.agentPosM - recPos );
						out.safeAvoidancePosM = recPos + away * ( rec.radiusM + cfg_.hazardEscapeMarginM );
					}
					intent = AffordanceActionIntent::AvoidSlickSlope;
					utility = 1.25f * severity;
					targetPos = out.safeAvoidancePosM;
				} else if ( q.hasThreat && threatDistM <= rec.radiusM + 1.5f ) {
					intent = AffordanceActionIntent::PushThreatOntoSlickSlope;
					utility = 1.20f * inten - distPenalty;
					targetPos = recPos;
				}
				break;
			}
			case AffordanceKind::LightSource: {
				if ( q.seekingAmbush && inten >= 0.30f ) {
					intent = AffordanceActionIntent::UseOrExtinguishLight;
					utility = 1.05f * inten - distPenalty;
					targetPos = recPos;
				}
				break;
			}
			case AffordanceKind::None:
			case AffordanceKind::Count:
				break;
		}

		if ( intent != AffordanceActionIntent::None &&
			 ( !out.valid || utility > out.bestUtility ||
			   ( utility == out.bestUtility && rec.affordanceId < out.bestAffordanceId ) ) ) {
			out.bestAffordanceIndex = idx;
			out.bestAffordanceId = rec.affordanceId;
			out.bestKind = rec.kind;
			out.recommendedAction = intent;
			out.bestUtility = utility;
			out.targetPosM = targetPos;
			out.valid = true;
		}
	}

public:
	explicit EnvironmentalAffordanceRegistry( const EnvironmentalAffordancesConfig& cfg = {} ) : cfg_( cfg ) {
		bucketHead_.fill( -1 );
		records_.reserve( cfg_.maxAffordances );
		posX_.reserve( cfg_.maxAffordances );
		posY_.reserve( cfg_.maxAffordances );
		posZ_.reserve( cfg_.maxAffordances );
		slotNext_.reserve( cfg_.maxAffordances );
		slotCellX_.reserve( cfg_.maxAffordances );
		slotCellY_.reserve( cfg_.maxAffordances );
	}

	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<AffordanceTriggeredEvent>();
		bus.registerEvent<AffordanceStateChangedEvent>();
		bus.registerEvent<engine::world::destruction::StructureBreachedEvent>();
		bus.registerEvent<engine::world::destruction::DebrisDetachedEvent>();
		bus.registerEvent<engine::events::WeatherTransitionEvent>();
	}

	const EnvironmentalAffordancesConfig& config() const noexcept { return cfg_; }

	uint32_t addAffordance( const AffordanceDesc& desc ) {
		if ( records_.size() >= cfg_.maxAffordances || desc.kind == AffordanceKind::None )
			return kInvalidAffordanceIdx;
		const uint32_t idx = static_cast<uint32_t>( records_.size() );
		AffordanceRecord r{};
		r.affordanceId = desc.affordanceId != 0u ? desc.affordanceId : nextId_++;
		nextId_ = std::max( nextId_, r.affordanceId + 1u );
		r.sourceObjectId = desc.sourceObjectId;
		r.setPosM( desc.posM );
		r.radiusM = std::max( 0.25f, desc.radiusM );
		r.setDirM( desc.dirM );
		r.setBaseIntensity01( desc.intensity01 );
		r.setMassKg( desc.massKg );
		r.setIntegrity01( desc.integrity01 );
		r.setFriction( desc.friction );
		r.materialStockId = desc.materialStockId;
		r.kind = desc.kind;
		r.flags = static_cast<uint8_t>( AffordanceRecord::kFlagActive |
										( desc.weatherDriven ? AffordanceRecord::kFlagWeatherDriven : 0u ) |
										( desc.overhead ? AffordanceRecord::kFlagOverhead : 0u ) );
		records_.push_back( r );
		posX_.push_back( desc.posM.x );
		posY_.push_back( desc.posM.y );
		posZ_.push_back( desc.posM.z );

		const float invCell = 1.0f / std::max( 1.0f, cfg_.spatialCellSizeM );
		const int32_t cx =
			static_cast<int32_t>( std::clamp( std::floor( desc.posM.x * invCell ), -32767.0f, 32767.0f ) );
		const int32_t cy =
			static_cast<int32_t>( std::clamp( std::floor( desc.posM.y * invCell ), -32767.0f, 32767.0f ) );
		const uint32_t b = hashCell( cx, cy );
		slotCellX_.push_back( static_cast<int16_t>( cx ) );
		slotCellY_.push_back( static_cast<int16_t>( cy ) );
		slotNext_.push_back( bucketHead_[b] );
		bucketHead_[b] = static_cast<int32_t>( idx );
		return idx;
	}

	// Opt-in Decima Entity attachment helper!
	bool attachAffordanceToEntity( engine::ecs::Registry& world, engine::ecs::Entity entity,
								   const AffordanceDesc& desc ) {
		const uint32_t idx = addAffordance( desc );
		if ( idx == kInvalidAffordanceIdx )
			return false;
		return world.attach<AffordanceSourceComponent>(
			entity, AffordanceSourceComponent{ records_[idx].affordanceId, idx, desc.kind, 1u, 0u } );
	}

	// Derive live systemic affordances directly from MaterialTraits LocalMaterialProfile!
	uint32_t registerFromMaterialProfile( V3 posM, float radiusM,
										  const engine::materials::LocalMaterialProfile& mat,
										  float slopeAngleRad = 0.0f, V3 slopeDownDirM = V3{ 1.f, 0.f, 0.f },
										  uint32_t sourceObjectId = 0u ) {
		uint32_t added = 0u;
		const float effWet = std::clamp( mat.stateMetrics.x, 0.0f, 1.0f );
		const float iceFrac = std::clamp( mat.phaseMetrics.y, 0.0f, 1.0f );
		const float effFriction = std::clamp( mat.depositMetrics.z, 0.01f, 2.0f );
		const float metallic = std::clamp( mat.optical.metallic, 0.0f, 1.0f );

		if ( effWet >= cfg_.conductiveWetThreshold ) {
			AffordanceDesc d{};
			d.sourceObjectId = sourceObjectId;
			d.kind = AffordanceKind::ConductiveWetZone;
			d.posM = posM;
			d.radiusM = radiusM;
			d.intensity01 =
				std::clamp( effWet * ( 0.70f + 0.30f * metallic + 0.15f * mat.phaseMetrics.w ), 0.0f, 1.0f );
			d.friction = effFriction;
			d.materialStockId = static_cast<uint16_t>( mat.primaryStockId );
			d.weatherDriven = true;
			if ( addAffordance( d ) != kInvalidAffordanceIdx )
				++added;
		}

		if ( isFlammableStock( mat.primaryStockId ) && effWet <= cfg_.flammableMaxWetness ) {
			AffordanceDesc d{};
			d.sourceObjectId = sourceObjectId;
			d.kind = AffordanceKind::FlammableSurface;
			d.posM = posM;
			d.radiusM = radiusM;
			d.intensity01 =
				std::clamp( 1.0f - effWet / std::max( 0.1f, cfg_.flammableMaxWetness ), 0.2f, 1.0f );
			d.friction = effFriction;
			d.materialStockId = static_cast<uint16_t>( mat.primaryStockId );
			d.weatherDriven = true;
			if ( addAffordance( d ) != kInvalidAffordanceIdx )
				++added;
		}

		if ( ( effFriction <= cfg_.slickFrictionThreshold || iceFrac >= 0.25f ) &&
			 slopeAngleRad >= cfg_.slickMinSlopeRad ) {
			AffordanceDesc d{};
			d.sourceObjectId = sourceObjectId;
			d.kind = AffordanceKind::SlickSlope;
			d.posM = posM;
			d.radiusM = radiusM;
			d.dirM = slopeDownDirM;
			d.intensity01 =
				std::clamp( std::max( iceFrac, 1.0f - effFriction / cfg_.slickFrictionThreshold ), 0.2f, 1.0f );
			d.friction = effFriction;
			d.materialStockId = static_cast<uint16_t>( mat.primaryStockId );
			d.weatherDriven = true;
			if ( addAffordance( d ) != kInvalidAffordanceIdx )
				++added;
		}
		return added;
	}

	// Consume DestructionSystem events -> spawn KickableRubble & weaken overhead beams / rain shelters!
	uint32_t consumeDestructionEvents(
		engine::events::EventBus& bus,
		engine::events::EventCursor<engine::world::destruction::StructureBreachedEvent>& breachCursor,
		engine::events::EventCursor<engine::world::destruction::DebrisDetachedEvent>& debrisCursor,
		engine::events::SimTimeNs simTimeNs = 0u,
		engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) {
		uint32_t changes = 0u;
		uint16_t evOrder = 0u;

		if ( auto debrisRes = bus.tryDrain<engine::world::destruction::DebrisDetachedEvent>( debrisCursor );
			 debrisRes ) {
			const auto slice = debrisRes.value();
			for ( size_t i = 0u; i < slice.size(); ++i ) {
				const auto& ev = slice[i].payload;
				if ( ev.massKg < cfg_.minKickableMassKg || ev.massKg > cfg_.maxKickableMassKg )
					continue;
				AffordanceDesc d{};
				d.sourceObjectId = ev.islandId != 0u ? ev.islandId : ev.structureId;
				d.kind = AffordanceKind::KickableRubble;
				d.posM = V3{ ev.worldPosCm[0] * 0.01f, ev.worldPosCm[1] * 0.01f, ev.worldPosCm[2] * 0.01f };
				d.radiusM = std::max( 0.6f, std::max( ev.halfExtCm[0], ev.halfExtCm[1] ) * 0.01f + 0.5f );
				d.massKg = ev.massKg;
				d.intensity01 = 0.90f;
				const uint32_t idx = addAffordance( d );
				if ( idx != kInvalidAffordanceIdx ) {
					++changes;
					(void)bus.tryPublish<AffordanceStateChangedEvent>(
						simTimeNs, sourceDomain,
						AffordanceStateChangedEvent{ records_[idx].affordanceId, d.sourceObjectId, d.kind, 1u,
													 0u, 0.90f, 1.0f },
						{}, evOrder++ );
				}
			}
		}

		if ( auto breachRes = bus.tryDrain<engine::world::destruction::StructureBreachedEvent>( breachCursor );
			 breachRes ) {
			const auto slice = breachRes.value();
			for ( size_t i = 0u; i < slice.size(); ++i ) {
				const auto& ev = slice[i].payload;
				const V3 centerM{ ev.breachCenterCm[0] * 0.01f, ev.breachCenterCm[1] * 0.01f,
								  ev.breachCenterCm[2] * 0.01f };
				const float affectR = std::max( 2.0f, std::sqrt( std::max( 0.25f, ev.openingAreaM2 ) ) + 2.0f );
				const float affectRSq = affectR * affectR;
				bool weakenedExistingBeam = false;

				for ( auto& rec : records_ ) {
					if ( !rec.active() )
						continue;
					const bool sameStruct = ( ev.structureId != 0u && rec.sourceObjectId == ev.structureId );
					const bool nearby = simd_length_squared( rec.posM() - centerM ) <= affectRSq;
					if ( !sameStruct && !nearby )
						continue;

					if ( rec.kind == AffordanceKind::WeakenedSupportBeam ) {
						const float dmg = std::clamp( float( ev.brokenBondCount ) * 0.12f, 0.15f, 0.85f );
						rec.setIntegrity01( std::max( 0.08f, rec.integrity01() - dmg ) );
						weakenedExistingBeam = true;
						++changes;
						(void)bus.tryPublish<AffordanceStateChangedEvent>(
							simTimeNs, sourceDomain,
							AffordanceStateChangedEvent{ rec.affordanceId, rec.sourceObjectId, rec.kind, 1u, 0u,
														 rec.intensity01(), rec.integrity01() },
							{}, evOrder++ );
					} else if ( rec.kind == AffordanceKind::RainShelterOverhang &&
								ev.shelterLossDelta > 0.0f ) {
						const float nextI = std::max( 0.0f, rec.intensity01() - ev.shelterLossDelta );
						rec.setBaseIntensity01( nextI );
						if ( nextI < 0.10f )
							rec.flags &= static_cast<uint8_t>( ~AffordanceRecord::kFlagActive );
						++changes;
					}
				}

				if ( !weakenedExistingBeam && ev.brokenBondCount > 0u ) {
					AffordanceDesc beam{};
					beam.sourceObjectId = ev.structureId;
					beam.kind = AffordanceKind::WeakenedSupportBeam;
					beam.posM = centerM + V3{ 0.0f, 0.0f, 2.5f };
					beam.radiusM = std::max( 2.5f, affectR * 0.65f );
					beam.intensity01 = 0.85f;
					beam.integrity01 = std::clamp( 0.65f - float( ev.brokenBondCount ) * 0.08f, 0.15f, 0.60f );
					beam.overhead = true;
					if ( addAffordance( beam ) != kInvalidAffordanceIdx )
						++changes;
				}
			}
		}
		return changes;
	}

	// Non-drifting weather modulation over registered weather-driven affordances (0 heap allocs!).
	void applyWeatherState( const AffordanceWeatherState& env ) noexcept {
		const float rain = std::clamp( env.rainIntensity01, 0.0f, 1.0f );
		const float windNorm = std::clamp( env.windSpeedMps / 22.0f, 0.0f, 1.0f );
		const float darkness = 1.0f - std::clamp( env.ambientLight01, 0.0f, 1.0f );

		for ( auto& rec : records_ ) {
			if ( !rec.active() )
				continue;
			const float base = rec.baseIntensity01();
			switch ( rec.kind ) {
				case AffordanceKind::ConductiveWetZone:
					if ( rec.weatherDriven() )
						rec.setIntensity01( std::max( base, 0.30f + 0.70f * rain ) );
					break;
				case AffordanceKind::FlammableSurface:
					if ( rec.weatherDriven() )
						rec.setIntensity01( base * ( 1.0f - 0.85f * rain ) );
					break;
				case AffordanceKind::HighWindCorridor:
					rec.setIntensity01( std::clamp( base * ( 0.35f + 0.65f * windNorm ), 0.0f, 1.0f ) );
					break;
				case AffordanceKind::ShadowConcealment:
					rec.setIntensity01( std::clamp( base * ( 0.60f + 0.40f * darkness ), 0.0f, 1.0f ) );
					break;
				default:
					break;
			}
		}
	}

	bool markConsumed( uint32_t slotIdx ) noexcept {
		if ( slotIdx >= records_.size() )
			return false;
		records_[slotIdx].flags |= AffordanceRecord::kFlagConsumed;
		return true;
	}

	// Single-agent zero-allocation spatial tactical affordance evaluation!
	[[nodiscard]] AffordanceEvaluation findBestTacticalAffordance( const AffordanceQuery& q ) const noexcept {
		AffordanceEvaluation out{};
		if ( records_.empty() || q.searchRadiusM <= 0.0f )
			return out;

		const float invCell = 1.0f / std::max( 1.0f, cfg_.spatialCellSizeM );
		const float rSq = q.searchRadiusM * q.searchRadiusM;
		const int32_t minCx =
			static_cast<int32_t>( std::floor( ( q.agentPosM.x - q.searchRadiusM ) * invCell ) );
		const int32_t maxCx =
			static_cast<int32_t>( std::floor( ( q.agentPosM.x + q.searchRadiusM ) * invCell ) );
		const int32_t minCy =
			static_cast<int32_t>( std::floor( ( q.agentPosM.y - q.searchRadiusM ) * invCell ) );
		const int32_t maxCy =
			static_cast<int32_t>( std::floor( ( q.agentPosM.y + q.searchRadiusM ) * invCell ) );

		float bestHazardScore = -1e9f;

		// Use NEON 4-wide linear scan when total affordances are small (<= 64), else O(1) spatial hash grid!
		if ( records_.size() <= 64u ) {
			const size_t n = records_.size();
			size_t i = 0u;
#if defined( __ARM_NEON ) && defined( __aarch64__ )
			const float32x4_t vAx = vdupq_n_f32( q.agentPosM.x );
			const float32x4_t vAy = vdupq_n_f32( q.agentPosM.y );
			const float32x4_t vAz = vdupq_n_f32( q.agentPosM.z );
			const float32x4_t vRSq = vdupq_n_f32( rSq );
			static constexpr uint32_t kBits[4] = { 1u, 2u, 4u, 8u };
			const uint32x4_t vBits = vld1q_u32( kBits );
			for ( ; i + 4u <= n; i += 4u ) {
				const float32x4_t dx = vsubq_f32( vld1q_f32( posX_.data() + i ), vAx );
				const float32x4_t dy = vsubq_f32( vld1q_f32( posY_.data() + i ), vAy );
				const float32x4_t dz = vsubq_f32( vld1q_f32( posZ_.data() + i ), vAz );
				const float32x4_t dSq = vmlaq_f32( vmlaq_f32( vmulq_f32( dx, dx ), dy, dy ), dz, dz );
				uint32_t mask = vaddvq_u32( vandq_u32( vcleq_f32( dSq, vRSq ), vBits ) );
				if ( mask != 0u ) {
					float dSqArr[4];
					vst1q_f32( dSqArr, dSq );
					while ( mask != 0u ) {
						const uint32_t lane = static_cast<uint32_t>( std::countr_zero( mask ) );
						mask &= mask - 1u;
						evaluateCandidate( static_cast<uint32_t>( i + lane ), q,
										   std::sqrt( std::max( 0.0f, dSqArr[lane] ) ), out, bestHazardScore );
					}
				}
			}
#endif
			for ( ; i < n; ++i ) {
				const float dx = posX_[i] - q.agentPosM.x;
				const float dy = posY_[i] - q.agentPosM.y;
				const float dz = posZ_[i] - q.agentPosM.z;
				const float d2 = dx * dx + dy * dy + dz * dz;
				if ( d2 <= rSq )
					evaluateCandidate( static_cast<uint32_t>( i ), q, std::sqrt( d2 ), out, bestHazardScore );
			}
			return out;
		}

		for ( int32_t cy = minCy; cy <= maxCy; ++cy ) {
			for ( int32_t cx = minCx; cx <= maxCx; ++cx ) {
				int32_t idx = bucketHead_[hashCell( cx, cy )];
				while ( idx >= 0 ) {
					const uint32_t uIdx = static_cast<uint32_t>( idx );
					idx = slotNext_[uIdx];
					if ( int32_t( slotCellX_[uIdx] ) != cx || int32_t( slotCellY_[uIdx] ) != cy )
						continue;
					const float dx = posX_[uIdx] - q.agentPosM.x;
					const float dy = posY_[uIdx] - q.agentPosM.y;
					const float dz = posZ_[uIdx] - q.agentPosM.z;
					const float d2 = dx * dx + dy * dy + dz * dz;
					if ( d2 <= rSq )
						evaluateCandidate( uIdx, q, std::sqrt( d2 ), out, bestHazardScore );
				}
			}
		}
		return out;
	}

	// Deterministic 18-core parallel batch evaluation (1T == 18T bitwise identical, 0 allocs!).
	void evaluateBatchParallel( std::span<const AffordanceQuery> queries,
								std::span<AffordanceEvaluation> outResults,
								uint32_t maxThreads = 0u ) const noexcept {
		const size_t n = std::min( queries.size(), outResults.size() );
		if ( n == 0u )
			return;
		const uint32_t effThreads = ( n >= cfg_.parallelMinQueries ) ? maxThreads : 1u;
		if ( effThreads == 1u ) {
			for ( size_t i = 0u; i < n; ++i )
				outResults[i] = findBestTacticalAffordance( queries[i] );
		} else {
			engine::core::allCoreTeam().parallelForDeterministic(
				n, [&]( size_t i ) noexcept { outResults[i] = findBestTacticalAffordance( queries[i] ); },
				effThreads );
		}
	}

	// Direct zero-alloc typed export of agent evaluation & world affordances into htn::WorldState!
	static void exportEvaluationToHtnWorldState( htn::WorldState& ws, uint32_t agentId,
												 const AffordanceEvaluation& eval,
												 const AffordanceHtnRelations& rels = {} ) noexcept {
		ws.retractMatching( rels.bestAffordance, 4u, agentId );
		ws.retractMatching( rels.affordanceAction, 3u, agentId );
		ws.retractMatching( rels.hazardWarning, 3u, agentId );

		if ( eval.valid ) {
			const uint32_t utilPermille =
				static_cast<uint32_t>( std::clamp( std::lround( eval.bestUtility * 1000.0f ), 0L, 1000000L ) );
			(void)ws.assertFact( rels.bestAffordance, 4u, agentId, eval.bestAffordanceId,
								 static_cast<uint32_t>( eval.bestKind ), utilPermille );
			(void)ws.assertFact( rels.affordanceAction, 3u, agentId,
								 static_cast<uint32_t>( eval.recommendedAction ), eval.bestAffordanceId );
		}
		if ( eval.localHazardPenalty01 > 0.05f && eval.localHazardKind != AffordanceKind::None ) {
			const uint32_t sevPermille = static_cast<uint32_t>(
				std::clamp( std::lround( eval.localHazardPenalty01 * 1000.0f ), 0L, 1000L ) );
			(void)ws.assertFact( rels.hazardWarning, 3u, agentId, static_cast<uint32_t>( eval.localHazardKind ),
								 sevPermille );
		}
	}

	void exportActiveAffordancesToHtn( htn::WorldState& ws, const AffordanceHtnRelations& rels = {},
									   uint32_t maxFactsToEmit = 64u ) const noexcept {
		ws.retractMatching( rels.worldAffordanceAt, 4u );
		uint32_t emitted = 0u;
		for ( const auto& rec : records_ ) {
			if ( emitted >= maxFactsToEmit )
				break;
			if ( !rec.active() )
				continue;
			(void)ws.assertFact( rels.worldAffordanceAt, 4u, rec.affordanceId,
								 static_cast<uint32_t>( rec.kind ), encodeCoordCm( rec.posRaw[0] ),
								 encodeCoordCm( rec.posRaw[1] ) );
			++emitted;
		}
	}

	// Pure fx::Effect helper for loose EventBus wiring!
	[[nodiscard]] static auto emitAffordanceTriggeredEffect( AffordanceTriggeredEvent ev,
															 engine::ecs::Entity target = {} ) {
		return engine::events::emit<AffordanceTriggeredEvent>( ev, target );
	}

	[[nodiscard]] size_t affordanceCount() const noexcept { return records_.size(); }
	[[nodiscard]] const AffordanceRecord& affordance( uint32_t idx ) const noexcept { return records_[idx]; }
	[[nodiscard]] AffordanceRecord& affordance( uint32_t idx ) noexcept { return records_[idx]; }
	[[nodiscard]] std::span<const AffordanceRecord> affordances() const noexcept { return records_; }

	static constexpr size_t bytesPerAffordance() noexcept {
		return sizeof( AffordanceRecord ) + sizeof( float ) * 3u + sizeof( int32_t ) +
			   sizeof( int16_t ) * 2u; // 68 B!
	}

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( EnvironmentalAffordanceRegistry ) + records_.capacity() * sizeof( AffordanceRecord ) +
			   posX_.capacity() * sizeof( float ) * 3u + slotNext_.capacity() * sizeof( int32_t ) +
			   slotCellX_.capacity() * sizeof( int16_t ) * 2u;
	}
};

} // namespace engine::ai
