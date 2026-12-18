#pragma once

#include "Engine/AI/Perception.hpp"
#include "Engine/AI/Senses/SensoryCommon.hpp"
#include "Engine/AI/Senses/SensoryCortex.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::ai::choreography {

using engine::core::V2;
using engine::core::V3;

// ============================================================================
// Universal Trigger Engine — Hierarchical Statecharts, Schmitt Hysteresis,
// Predictive Velocity-Extrapolated Intercept, 5-Sense / Camera / Emotion /
// Theory-of-Mind / Musical-Beat Inputs, Zero-Alloc Trace & Graph Export
// ============================================================================

inline constexpr float kChoreoPi = 3.14159265358979323846f;
inline constexpr float kChoreoTwoPi = 6.28318530717958647692f;
inline constexpr float kChoreoDegToRad = 0.01745329251994329577f;
inline constexpr float kChoreoRadToDeg = 57.2957795130823208768f;
inline constexpr float kChoreoCmToM = 0.01f;
inline constexpr float kChoreoMToCm = 100.0f;
inline constexpr uint32_t kInvalidIndex = 0xFFFFFFFFu;

// Deterministic 64-bit FNV-1a identifier hash (zero heap allocations).
[[nodiscard]] inline constexpr uint64_t hashId( std::string_view text ) noexcept {
	if ( text.empty() )
		return 0ull;
	uint64_t h = 14695981039346656037ull;
	for ( char ch : text ) {
		h ^= static_cast<uint64_t>( static_cast<unsigned char>( ch ) );
		h *= 1099511628211ull;
	}
	return h == 0ull ? 1ull : h;
}

[[nodiscard]] inline constexpr float clamp01( float v ) noexcept {
	return v < 0.0f ? 0.0f : ( v > 1.0f ? 1.0f : v );
}

[[nodiscard]] inline float wrapAngleRad( float a ) noexcept {
	if ( !std::isfinite( a ) )
		return 0.0f;
	const float r = std::remainder( a, kChoreoTwoPi );
	return ( r == 0.0f ) ? 0.0f : r;
}

// ============================================================================
// Typed Cross-System Choreography EventBus Payloads (Trivially Copyable)
// ============================================================================
struct ChoreographyCueEvent {
	static constexpr size_t kRingCapacity = 512u;
	uint64_t cueHash = 0ull;
	uint64_t ruleHash = 0ull;
	uint32_t actorId = 0u;
	uint32_t targetId = 0u;
	float posCm[3]{ 0.0f, 0.0f, 0.0f };
	float param0 = 0.0f;
	float param1 = 0.0f;
	uint32_t flags = 0u;
};
static_assert( std::is_trivially_copyable_v<ChoreographyCueEvent> );

struct ChoreographySignalEvent {
	static constexpr size_t kRingCapacity = 512u;
	uint64_t signalHash = 0ull;
	uint64_t sourceHash = 0ull;
	uint32_t actorId = 0u;
	float payloadFloat = 0.0f;
};
static_assert( std::is_trivially_copyable_v<ChoreographySignalEvent> );

struct ChoreographyAlertEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t squadId = 0u;
	uint32_t sourceActorId = 0u;
	float alertPosCm[3]{ 0.0f, 0.0f, 0.0f };
	float suspicionBoost = 0.0f;
	engine::ai::AlertState alertState = engine::ai::AlertState::Alert;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<ChoreographyAlertEvent> );

// ============================================================================
// Mirrored Configuration (Engine/Config/AI/Choreography/universal_trigger_system_config.json)
// ============================================================================
struct UniversalTriggerSystemConfig {
	uint32_t maxTriggers = 512u;
	uint32_t maxConditions = 2048u;
	uint32_t maxActions = 2048u;
	uint32_t maxFiredActionsPerStep = 1024u;
	uint32_t maxActiveSignals = 256u;
	uint32_t maxBlackboardEntries = 512u;
	uint32_t maxSpatialEntities = 1024u;
	uint32_t maxVolumeOccupancyPairs = 4096u;
	uint32_t maxPhases = 32u;
	uint32_t maxTraceEvents = 1024u;
	float defaultDebounceSec = 0.0f;
	float defaultCooldownSec = 0.0f;
	float defaultSequenceMaxGapSec = 5.0f;
	float defaultHysteresisBand = 0.15f;
	float defaultPredictiveHorizonSec = 1.5f;
	float defaultMusicBpm = 120.0f;
	float defaultMusicBeatToleranceSec = 0.06f;
	float defaultSightMinConfidence = 0.45f;
	float defaultSoundMinDb = 42.0f;
	float defaultScentMinConcentration = 0.15f;
	float defaultTouchMinForceN = 15.0f;
	float defaultSuspicionThreshold = 0.50f;
	uint32_t parallelMinTriggers = 64u;
	bool enableTraceRecording = false;
	bool autoGrowCapacity = true;

	[[nodiscard]] static engine::core::ConfigResult<UniversalTriggerSystemConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		UniversalTriggerSystemConfig cfg{};
		cfg.maxTriggers = r.requireUintAtLeast( "max_triggers", 1u );
		cfg.maxConditions = r.requireUintAtLeast( "max_conditions", 1u );
		cfg.maxActions = r.requireUintAtLeast( "max_actions", 1u );
		cfg.maxFiredActionsPerStep = r.requireUintAtLeast( "max_fired_actions_per_step", 1u );
		cfg.maxActiveSignals = r.requireUintAtLeast( "max_active_signals", 1u );
		cfg.maxBlackboardEntries = r.requireUintAtLeast( "max_blackboard_entries", 1u );
		cfg.maxSpatialEntities = r.requireUintAtLeast( "max_spatial_entities", 1u );
		cfg.maxVolumeOccupancyPairs = r.requireUintAtLeast( "max_volume_occupancy_pairs", 1u );
		cfg.maxPhases = r.requireUintAtLeast( "max_phases", 1u );
		cfg.maxTraceEvents = r.requireUintAtLeast( "max_trace_events", 1u );
		cfg.defaultDebounceSec = r.requireFloatAtLeast( "default_debounce_sec", 0.0f );
		cfg.defaultCooldownSec = r.requireFloatAtLeast( "default_cooldown_sec", 0.0f );
		cfg.defaultSequenceMaxGapSec = r.requireFloatAtLeast( "default_sequence_max_gap_sec", 0.01f );
		cfg.defaultHysteresisBand = r.requireFloat( "default_hysteresis_band", 0.0f, 1.0f );
		cfg.defaultPredictiveHorizonSec = r.requireFloatAtLeast( "default_predictive_horizon_sec", 0.05f );
		cfg.defaultMusicBpm = r.requireFloat( "default_music_bpm", 20.0f, 360.0f );
		cfg.defaultMusicBeatToleranceSec = r.requireFloat( "default_music_beat_tolerance_sec", 0.005f, 1.0f );
		cfg.defaultSightMinConfidence = r.requireFloat( "default_sight_min_confidence", 0.0f, 1.0f );
		cfg.defaultSoundMinDb = r.requireFloat( "default_sound_min_db", 0.0f, 200.0f );
		cfg.defaultScentMinConcentration = r.requireFloat( "default_scent_min_concentration", 0.0f, 1.0f );
		cfg.defaultTouchMinForceN = r.requireFloatAtLeast( "default_touch_min_force_n", 0.0f );
		cfg.defaultSuspicionThreshold = r.requireFloat( "default_suspicion_threshold", 0.0f, 1.0f );
		cfg.parallelMinTriggers = r.requireUintAtLeast( "parallel_min_triggers", 1u );
		cfg.enableTraceRecording = r.requireBool( "enable_trace_recording" );
		cfg.autoGrowCapacity = r.requireBool( "auto_grow_capacity" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<UniversalTriggerSystemConfig>( std::move( st ).error() );
		return engine::core::configOk<UniversalTriggerSystemConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const UniversalTriggerSystemConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<UniversalTriggerSystemConfig>( "AI/Choreography/UniversalTriggerSystem" );
	}
};

// ============================================================================
// Hierarchical Encounter Phase Statechart IDs
// ============================================================================
enum class EncounterPhaseId : uint32_t {
	Any = 0u, // Wildcard: evaluated in every phase
	Ambient = 1u,
	Suspicious = 2u,
	Escalation = 3u,
	Ambush = 4u,
	Combat = 5u, // Logical super-phase parent for CombatPhase1..3
	CombatPhase1 = 6u,
	CombatPhase2 = 7u,
	CombatPhase3 = 8u,
	Rout = 9u,
	Aftermath = 10u,
	CustomBase = 100u,
};

[[nodiscard]] inline constexpr uint32_t toPhaseU32( EncounterPhaseId p ) noexcept {
	return static_cast<uint32_t>( p );
}

[[nodiscard]] inline constexpr uint32_t customPhaseId( std::string_view name ) noexcept {
	const uint64_t h = hashId( name );
	return static_cast<uint32_t>( EncounterPhaseId::CustomBase ) + static_cast<uint32_t>( h & 0x00FFFFFFull );
}

[[nodiscard]] inline std::string_view phaseDefaultName( uint32_t phaseId ) noexcept {
	switch ( static_cast<EncounterPhaseId>( phaseId ) ) {
		case EncounterPhaseId::Any:
			return "Any";
		case EncounterPhaseId::Ambient:
			return "Ambient";
		case EncounterPhaseId::Suspicious:
			return "Suspicious";
		case EncounterPhaseId::Escalation:
			return "Escalation";
		case EncounterPhaseId::Ambush:
			return "Ambush";
		case EncounterPhaseId::Combat:
			return "Combat";
		case EncounterPhaseId::CombatPhase1:
			return "CombatPhase1";
		case EncounterPhaseId::CombatPhase2:
			return "CombatPhase2";
		case EncounterPhaseId::CombatPhase3:
			return "CombatPhase3";
		case EncounterPhaseId::Rout:
			return "Rout";
		case EncounterPhaseId::Aftermath:
			return "Aftermath";
		default:
			return "CustomPhase";
	}
}

// ============================================================================
// Spatial Volume Primitives & Entity Filtering
// ============================================================================
enum class VolumeShape : uint8_t {
	Box = 0u,
	Sphere = 1u,
	Capsule = 2u,
	Cylinder = 3u,
	SightCone = 4u,
};

struct SpatialVolume {
	VolumeShape shape = VolumeShape::Sphere;
	uint8_t pad[3]{};
	float centerCm[3]{ 0.0f, 0.0f, 0.0f };
	float halfExtentsCm[3]{ 100.0f, 100.0f, 100.0f }; // Box
	float forwardDir[3]{ 1.0f, 0.0f, 0.0f };		  // SightCone
	float radiusCm = 150.0f;						  // Sphere, Capsule, Cylinder, SightCone range
	float halfHeightCm = 100.0f;					  // Capsule segment half-len, Cylinder half-height
	float halfConeAngleRad = 0.52359878f;			  // 30 deg half-angle for SightCone
	float yawRad = 0.0f;							  // Oriented Box yaw

	[[nodiscard]] static SpatialVolume makeBox( V3 center, V3 halfExtents, float yaw = 0.0f ) noexcept {
		SpatialVolume v{};
		v.shape = VolumeShape::Box;
		v.centerCm[0] = center.x;
		v.centerCm[1] = center.y;
		v.centerCm[2] = center.z;
		v.halfExtentsCm[0] = std::max( 0.01f, halfExtents.x );
		v.halfExtentsCm[1] = std::max( 0.01f, halfExtents.y );
		v.halfExtentsCm[2] = std::max( 0.01f, halfExtents.z );
		v.yawRad = yaw;
		return v;
	}

	[[nodiscard]] static SpatialVolume makeSphere( V3 center, float radius ) noexcept {
		SpatialVolume v{};
		v.shape = VolumeShape::Sphere;
		v.centerCm[0] = center.x;
		v.centerCm[1] = center.y;
		v.centerCm[2] = center.z;
		v.radiusCm = std::max( 0.01f, radius );
		return v;
	}

	[[nodiscard]] static SpatialVolume makeCapsule( V3 center, float radius, float halfHeight ) noexcept {
		SpatialVolume v{};
		v.shape = VolumeShape::Capsule;
		v.centerCm[0] = center.x;
		v.centerCm[1] = center.y;
		v.centerCm[2] = center.z;
		v.radiusCm = std::max( 0.01f, radius );
		v.halfHeightCm = std::max( 0.0f, halfHeight );
		return v;
	}

	[[nodiscard]] static SpatialVolume makeCylinder( V3 center, float radius, float halfHeight ) noexcept {
		SpatialVolume v{};
		v.shape = VolumeShape::Cylinder;
		v.centerCm[0] = center.x;
		v.centerCm[1] = center.y;
		v.centerCm[2] = center.z;
		v.radiusCm = std::max( 0.01f, radius );
		v.halfHeightCm = std::max( 0.01f, halfHeight );
		return v;
	}

	[[nodiscard]] static SpatialVolume makeSightCone( V3 apex, V3 forward, float rangeCm,
													  float halfAngleDeg ) noexcept {
		SpatialVolume v{};
		v.shape = VolumeShape::SightCone;
		v.centerCm[0] = apex.x;
		v.centerCm[1] = apex.y;
		v.centerCm[2] = apex.z;
		const float len = std::sqrt( forward.x * forward.x + forward.y * forward.y + forward.z * forward.z );
		if ( len > 1e-6f ) {
			v.forwardDir[0] = forward.x / len;
			v.forwardDir[1] = forward.y / len;
			v.forwardDir[2] = forward.z / len;
		}
		v.radiusCm = std::max( 0.01f, rangeCm );
		v.halfConeAngleRad = std::clamp( halfAngleDeg, 0.5f, 179.0f ) * kChoreoDegToRad;
		return v;
	}

	[[nodiscard]] bool containsPoint( V3 p ) const noexcept {
		const float dx = p.x - centerCm[0];
		const float dy = p.y - centerCm[1];
		const float dz = p.z - centerCm[2];
		switch ( shape ) {
			case VolumeShape::Box: {
				float lx = dx;
				float ly = dy;
				if ( std::abs( yawRad ) > 1e-6f ) {
					const float c = std::cos( -yawRad );
					const float s = std::sin( -yawRad );
					lx = dx * c - dy * s;
					ly = dx * s + dy * c;
				}
				return std::abs( lx ) <= halfExtentsCm[0] && std::abs( ly ) <= halfExtentsCm[1] &&
					   std::abs( dz ) <= halfExtentsCm[2];
			}
			case VolumeShape::Sphere:
				return ( dx * dx + dy * dy + dz * dz ) <= ( radiusCm * radiusCm );
			case VolumeShape::Capsule: {
				const float clampedZ = std::clamp( dz, -halfHeightCm, halfHeightCm );
				const float cz = dz - clampedZ;
				return ( dx * dx + dy * dy + cz * cz ) <= ( radiusCm * radiusCm );
			}
			case VolumeShape::Cylinder:
				return std::abs( dz ) <= halfHeightCm && ( dx * dx + dy * dy ) <= ( radiusCm * radiusCm );
			case VolumeShape::SightCone: {
				const float d2 = dx * dx + dy * dy + dz * dz;
				if ( d2 > radiusCm * radiusCm )
					return false;
				if ( d2 <= 1e-6f )
					return true;
				const float invD = 1.0f / std::sqrt( d2 );
				const float dot = ( dx * forwardDir[0] + dy * forwardDir[1] + dz * forwardDir[2] ) * invD;
				return dot >= std::cos( halfConeAngleRad );
			}
		}
		return false;
	}

	// Swept velocity-extrapolated intercept test: returns true if `p + v * t`
	// enters this volume for some `t in (0, horizonSec]`, outputting earliest `outTtiSec`.
	[[nodiscard]] bool sweptIntercept( V3 p, V3 v, float horizonSec, float& outTtiSec ) const noexcept {
		outTtiSec = -1.0f;
		if ( horizonSec <= 0.0f )
			return false;
		const float v2 = v.x * v.x + v.y * v.y + v.z * v.z;
		if ( v2 <= 1e-6f )
			return false;

		switch ( shape ) {
			case VolumeShape::Sphere: {
				const float dx = p.x - centerCm[0];
				const float dy = p.y - centerCm[1];
				const float dz = p.z - centerCm[2];
				const float a = v2;
				const float b = 2.0f * ( dx * v.x + dy * v.y + dz * v.z );
				const float c = dx * dx + dy * dy + dz * dz - radiusCm * radiusCm;
				const float disc = b * b - 4.0f * a * c;
				if ( disc < 0.0f )
					return false;
				const float sq = std::sqrt( disc );
				const float t0 = ( -b - sq ) / ( 2.0f * a );
				const float t1 = ( -b + sq ) / ( 2.0f * a );
				if ( t1 < 0.0f || t0 > horizonSec )
					return false;
				const float tHit = std::max( 0.0f, t0 );
				if ( tHit <= horizonSec ) {
					outTtiSec = tHit;
					return true;
				}
				return false;
			}
			case VolumeShape::Box: {
				float ox = p.x - centerCm[0];
				float oy = p.y - centerCm[1];
				const float oz = p.z - centerCm[2];
				float vx = v.x;
				float vy = v.y;
				const float vz = v.z;
				if ( std::abs( yawRad ) > 1e-6f ) {
					const float c = std::cos( -yawRad );
					const float s = std::sin( -yawRad );
					const float nox = ox * c - oy * s;
					const float noy = ox * s + oy * c;
					ox = nox;
					oy = noy;
					const float nvx = vx * c - vy * s;
					const float nvy = vx * s + vy * c;
					vx = nvx;
					vy = nvy;
				}
				float tMin = 0.0f;
				float tMax = horizonSec;
				auto clipAxis = [&]( float o, float d, float ext ) noexcept -> bool {
					if ( std::abs( d ) <= 1e-7f )
						return std::abs( o ) <= ext;
					const float invD = 1.0f / d;
					float t1 = ( -ext - o ) * invD;
					float t2 = ( ext - o ) * invD;
					if ( t1 > t2 )
						std::swap( t1, t2 );
					tMin = std::max( tMin, t1 );
					tMax = std::min( tMax, t2 );
					return tMin <= tMax;
				};
				if ( !clipAxis( ox, vx, halfExtentsCm[0] ) || !clipAxis( oy, vy, halfExtentsCm[1] ) ||
					 !clipAxis( oz, vz, halfExtentsCm[2] ) )
					return false;
				outTtiSec = tMin;
				return true;
			}
			case VolumeShape::Cylinder: {
				const float ox = p.x - centerCm[0];
				const float oy = p.y - centerCm[1];
				const float oz = p.z - centerCm[2];
				float tMin = 0.0f;
				float tMax = horizonSec;
				if ( std::abs( v.z ) <= 1e-7f ) {
					if ( std::abs( oz ) > halfHeightCm )
						return false;
				} else {
					float tz0 = ( -halfHeightCm - oz ) / v.z;
					float tz1 = ( halfHeightCm - oz ) / v.z;
					if ( tz0 > tz1 )
						std::swap( tz0, tz1 );
					tMin = std::max( tMin, tz0 );
					tMax = std::min( tMax, tz1 );
					if ( tMin > tMax )
						return false;
				}
				const float a = v.x * v.x + v.y * v.y;
				const float b = 2.0f * ( ox * v.x + oy * v.y );
				const float c = ox * ox + oy * oy - radiusCm * radiusCm;
				if ( a <= 1e-7f ) {
					if ( c <= 0.0f ) {
						outTtiSec = tMin;
						return true;
					}
					return false;
				}
				const float disc = b * b - 4.0f * a * c;
				if ( disc < 0.0f )
					return false;
				const float sq = std::sqrt( disc );
				const float tr0 = ( -b - sq ) / ( 2.0f * a );
				const float tr1 = ( -b + sq ) / ( 2.0f * a );
				tMin = std::max( tMin, tr0 );
				tMax = std::min( tMax, tr1 );
				if ( tMin <= tMax ) {
					outTtiSec = tMin;
					return true;
				}
				return false;
			}
			case VolumeShape::Capsule:
			case VolumeShape::SightCone: {
				constexpr int kSteps = 16;
				const float dt = horizonSec / static_cast<float>( kSteps );
				for ( int i = 1; i <= kSteps; ++i ) {
					const float t = dt * static_cast<float>( i );
					const V3 q{ p.x + v.x * t, p.y + v.y * t, p.z + v.z * t };
					if ( containsPoint( q ) ) {
						// Binary refine entry time inside (t - dt, t]
						float lo = t - dt;
						float hi = t;
						for ( int b = 0; b < 5; ++b ) {
							const float mid = 0.5f * ( lo + hi );
							const V3 qm{ p.x + v.x * mid, p.y + v.y * mid, p.z + v.z * mid };
							if ( containsPoint( qm ) )
								hi = mid;
							else
								lo = mid;
						}
						outTtiSec = hi;
						return true;
					}
				}
				return false;
			}
		}
		return false;
	}
};

struct SpatialEntityFilter {
	uint32_t entityId = 0u; // 0 = any
	uint32_t factionMask = 0xFFFFFFFFu;
	uint32_t tagMask = 0u;		 // 0 = any
	uint8_t postureMask = 0xFFu; // bitmask over posture enum values
	uint8_t pad[3]{};
	float minSpeedCmps = 0.0f;
	float maxSpeedCmps = 1e9f;

	[[nodiscard]] bool matches( uint32_t id, uint32_t factionBit, uint32_t tags, uint8_t posture,
								float speedCmps ) const noexcept {
		if ( entityId != 0u && id != entityId )
			return false;
		if ( factionMask != 0xFFFFFFFFu && ( factionMask & factionBit ) == 0u )
			return false;
		if ( tagMask != 0u && ( tags & tagMask ) != tagMask )
			return false;
		if ( postureMask != 0xFFu ) {
			const uint8_t bit = posture < 8u ? static_cast<uint8_t>( 1u << posture ) : 0u;
			if ( ( postureMask & bit ) == 0u )
				return false;
		}
		return speedCmps >= minSpeedCmps && speedCmps <= maxSpeedCmps;
	}
};

// ============================================================================
// Trigger Conditions, Combinators, Actions & Inputs
// ============================================================================
enum class TriggerConditionKind : uint8_t {
	// Spatial & Predictive
	EnterVolume = 0u,
	ExitVolume = 1u,
	StayInVolume = 2u,
	ProjectedEnterVolumeWithinSec = 3u,
	VelocityAbove = 4u,
	VelocityBelow = 5u,

	// 5-Sense & Perception
	SightSpotted = 10u,
	SoundHeard = 11u,
	ScentDetected = 12u,
	TouchContact = 13u,
	TasteDetected = 14u,
	SuspicionAbove = 15u,
	AlertStateEquals = 16u,

	// Camera & Visibility
	InPlayerFrustum = 20u,
	OffScreenForSec = 21u,
	CameraDistanceRange = 22u,

	// Psychological / Exertion & Theory-of-Mind
	EmotionEquals = 25u,
	StressAbove = 26u,
	TargetExhausted = 27u,
	TargetLookingAway = 28u,
	TargetUnawareOfActor = 29u,

	// Timed & Musical Beat Grid
	AfterDelaySec = 30u,
	PeriodicIntervalSec = 31u,
	WorldTimeOfDayWindow = 32u,
	CountdownElapsed = 33u,
	OnMusicBeatQuantized = 34u,

	// EventBus / Combat / World / Weather / Blackboard
	EventBusTypeFired = 40u,
	HealthBelowRatio = 41u,
	DamageTakenAbove = 42u,
	PartBroken = 43u,
	PostureBroken = 44u,
	EntityFallen = 45u,
	PropDestroyed = 46u,
	WeatherCondition = 47u,
	BlackboardCompare = 48u,

	// Scripted / Choreography / Graph
	ScriptedSignal = 50u,
	WaypointReached = 51u,
	BlockingMarkReached = 52u,
	FormationInPosition = 53u,
	NodeGraphBooleanOutput = 54u,
};

enum class CompareOp : uint8_t {
	Lt = 0u,
	Le = 1u,
	Eq = 2u,
	Ne = 3u,
	Ge = 4u,
	Gt = 5u,
};

enum class TriggerCombinator : uint8_t {
	AllOf = 0u,
	AnyOf = 1u,
	NoneOf = 2u,
	OrderedSequence = 3u,
	AtLeastKOfN = 4u,
};

enum class TriggerActionKind : uint8_t {
	StartPath = 0u,
	JumpToWaypoint = 1u,
	MoveToBlockingMark = 2u,
	AssignFormation = 3u,
	SetGait = 4u,
	PlayGesture = 5u,
	SwitchStance = 6u,
	AlertSquad = 7u,
	FireScriptedSignal = 8u,
	SetBlackboardFloat = 9u,
	EmitEventBusCue = 10u,
	TriggerCameraZone = 11u,
	PlayAudioCue = 12u,
	EnableOrDisableTrigger = 13u,
	TransitionPhase = 14u,
	StartSyncedBeat = 15u,
	SwitchOverwatchMode = 16u,
	StartPairedBeat = 17u,
};

struct TriggerCondition {
	TriggerConditionKind kind = TriggerConditionKind::ScriptedSignal;
	CompareOp compareOp = CompareOp::Ge;
	uint8_t useHysteresis = 0u;
	uint8_t flags = 0u; // bit 0: AlertState atLeast, bit 1: requireLOS for frustum

	uint64_t targetHash = 0ull; // signalHash / pathHash / markHash / keyHash / eventTypeHash / structureId
	uint32_t actorId = 0u;		// observer / actor filter (0 = any)
	uint32_t targetId = 0u;		// secondary entity / groupId / partId / slotIdx / knotIdx
	uint32_t auxUint = 0u;		// sensoryTag / emotionId / alertState / expectedBool

	// Primary parameters + analog/hysteresis/sustained controls
	float param0 = 0.0f;		 // threshold / delay / interval / minDb / startHour / horizonSec / minRain
	float param1 = 0.0f;		 // endHour / maxTempK / maxDistCm / minStaySec / toleranceSec
	float param2 = 0.0f;		 // minWindMps / aux
	float riseThreshold = 0.5f;	 // Schmitt trigger rising edge
	float fallThreshold = 0.35f; // Schmitt trigger falling edge
	float sustainedDurationSec = 0.0f; // Must remain true continuously for >= this duration

	SpatialVolume volume{};
	SpatialEntityFilter filter{};
};

struct TriggerAction {
	TriggerActionKind kind = TriggerActionKind::FireScriptedSignal;
	uint8_t pad[3]{};
	uint32_t targetActorId = 0u;
	uint64_t targetHash = 0ull; // pathHash / markHash / signalHash / keyHash / cueHash / ruleHash / beatHash
	uint32_t paramUint0 = 0u;	// squadId / leaderId / phaseId / groupId
	int32_t paramInt0 = 0;		// knotIdx / gait / gesture / posture / preset / enableFlag / alertState
	int32_t paramInt1 = 0;		// secondary enum/mode
	float paramFloat0 = 0.0f;	// speedScale / value / durationSec / blendSec / volume01 / suspicionBoost
	float paramFloat1 = 0.0f;
	float posCm[3]{ 0.0f, 0.0f, 0.0f };
};

// ============================================================================
// Evaluation Context Inputs (Zero-Alloc Views Passed Per Step)
// ============================================================================
struct SpatialEntitySnapshot {
	uint32_t entityId = 0u;
	uint32_t factionBit = 1u;
	uint32_t tagMask = 0u;
	uint8_t posture = 0u;
	uint8_t pad[3]{};
	float posCm[3]{ 0.0f, 0.0f, 0.0f };
	float velCmps[3]{ 0.0f, 0.0f, 0.0f };
	float forwardDir[3]{ 1.0f, 0.0f, 0.0f };
	float speedCmps = 0.0f;
};
static_assert( std::is_trivially_copyable_v<SpatialEntitySnapshot> );

struct ActorPerceptionSnapshot {
	uint32_t actorId = 0u;
	float suspicion01 = 0.0f;
	float healthRatio = 1.0f;
	float damageTakenFrame = 0.0f;
	float stress01 = 0.0f;
	float reserveOrStamina01 = 1.0f;
	float emotionIntensity01 = 0.0f;
	float offScreenDurationSec = 0.0f;
	uint32_t emotionId = 0u;
	engine::ai::AlertState alertState = engine::ai::AlertState::Unaware;
	uint8_t postureBroken = 0u;
	uint8_t fallen = 0u;
	uint8_t inPlayerFrustum = 1u;
	uint8_t unawareOfPlayer = 1u;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<ActorPerceptionSnapshot> );

struct SoundStimulusInput {
	uint32_t listenerActorId = 0u; // 0 = global / any listener
	uint32_t sourceActorId = 0u;
	float dbSpl = 0.0f;
	uint16_t soundTag = 0u;
	uint16_t pad = 0u;
	float posCm[3]{ 0.0f, 0.0f, 0.0f };
};

struct ScentStimulusInput {
	uint32_t listenerActorId = 0u;
	float concentration01 = 0.0f;
	uint16_t scentTag = 0u;
	uint16_t pad = 0u;
};

struct TouchStimulusInput {
	uint32_t actorId = 0u;
	float forceN = 0.0f;
	uint16_t touchTag = 0u;
	uint16_t pad = 0u;
};

struct TasteStimulusInput {
	uint32_t actorId = 0u;
	float concentration01 = 0.0f;
	uint16_t chemTag = 0u;
	uint16_t pad = 0u;
};

struct BrokenPartEventInput {
	uint32_t actorId = 0u;
	uint32_t partId = 0u;
};

struct WaypointArrivalEvent {
	uint32_t actorId = 0u;
	uint32_t knotIdx = 0u;
	uint64_t pathHash = 0ull;
};

struct BlockingMarkArrivalEvent {
	uint32_t actorId = 0u;
	uint64_t markHash = 0ull;
};

struct WeatherSnapshot {
	float rainIntensity01 = 0.0f;
	float temperatureK = 287.15f;
	float windSpeedMps = 0.0f;
	float fogDensity01 = 0.0f;
};

struct CameraFrustumSnapshot {
	float posCm[3]{ 0.0f, 0.0f, 165.0f };
	float forwardDir[3]{ 1.0f, 0.0f, 0.0f };
	float rightDir[3]{ 0.0f, 1.0f, 0.0f };
	float upDir[3]{ 0.0f, 0.0f, 1.0f };
	float horizHalfFovRad = 0.78539816f; // 45 deg half FOV = 90 deg full FOV
	float vertHalfFovRad = 0.52359878f;
	float nearCm = 10.0f;
	float farCm = 15000.0f;
	bool valid = false;

	[[nodiscard]] bool containsPoint( V3 p, float maxDistCm = -1.0f ) const noexcept {
		if ( !valid )
			return false;
		const float dx = p.x - posCm[0];
		const float dy = p.y - posCm[1];
		const float dz = p.z - posCm[2];
		const float fwd = dx * forwardDir[0] + dy * forwardDir[1] + dz * forwardDir[2];
		const float farLimit = ( maxDistCm > 0.0f ) ? std::min( farCm, maxDistCm ) : farCm;
		if ( fwd < nearCm || fwd > farLimit )
			return false;
		const float side = dx * rightDir[0] + dy * rightDir[1] + dz * rightDir[2];
		const float up = dx * upDir[0] + dy * upDir[1] + dz * upDir[2];
		const float maxH = fwd * std::tan( horizHalfFovRad );
		const float maxV = fwd * std::tan( vertHalfFovRad );
		return std::abs( side ) <= maxH && std::abs( up ) <= maxV;
	}

	[[nodiscard]] float distanceTo( V3 p ) const noexcept {
		const float dx = p.x - posCm[0];
		const float dy = p.y - posCm[1];
		const float dz = p.z - posCm[2];
		return std::sqrt( dx * dx + dy * dy + dz * dz );
	}
};

struct TriggerEvalContext {
	std::span<const SpatialEntitySnapshot> entities{};
	std::span<const engine::ai::senses::SensoryObservation> sensoryObservations{};
	std::span<const ActorPerceptionSnapshot> actorPerception{};
	std::span<const SoundStimulusInput> soundStimuli{};
	std::span<const ScentStimulusInput> scentStimuli{};
	std::span<const TouchStimulusInput> touchStimuli{};
	std::span<const TasteStimulusInput> tasteStimuli{};
	std::span<const BrokenPartEventInput> brokenParts{};
	std::span<const uint64_t> destroyedProps{};
	std::span<const uint64_t> firedEventTypeIds{};
	std::span<const uint64_t> activeSignals{};
	std::span<const WaypointArrivalEvent> waypointArrivals{};
	std::span<const BlockingMarkArrivalEvent> blockingMarkArrivals{};
	std::span<const uint32_t> formationsInPosition{};
	std::span<const uint8_t> nodeGraphBooleans{};
	WeatherSnapshot weather{};
	CameraFrustumSnapshot camera{};
	float worldTimeOfDayHours = 12.0f;
	float musicClockSec = 0.0f;
	float musicBpm = 120.0f;
	bool evaluateSpatialEdges = true; // false during zero-dt cascade passes
};

// ============================================================================
// Zero-Alloc Fired Action Buffer & Trace Recorder
// ============================================================================
struct FiredActionRecord {
	uint64_t ruleHash = 0ull;
	uint32_t ruleIndex = 0u;
	int32_t priority = 0;
	TriggerAction action{};
};

class FiredActionBuffer {
	std::vector<FiredActionRecord> items_{};
	size_t count_ = 0u;

public:
	explicit FiredActionBuffer( size_t cap = 1024u ) { reserve( cap ); }

	void reserve( size_t cap ) {
		if ( items_.size() < cap )
			items_.resize( cap );
	}
	void clear() noexcept { count_ = 0u; }
	bool push( const FiredActionRecord& rec ) noexcept {
		if ( count_ >= items_.size() )
			return false;
		items_[count_++] = rec;
		return true;
	}
	[[nodiscard]] size_t size() const noexcept { return count_; }
	[[nodiscard]] bool empty() const noexcept { return count_ == 0u; }
	[[nodiscard]] const FiredActionRecord& operator[]( size_t i ) const noexcept { return items_[i]; }
	[[nodiscard]] std::span<const FiredActionRecord> span() const noexcept {
		return std::span<const FiredActionRecord>( items_.data(), count_ );
	}
};

enum class TraceEventKind : uint8_t {
	ConditionEvaluated = 0u,
	HysteresisRise = 1u,
	HysteresisFall = 2u,
	RuleFired = 3u,
	ActionExecuted = 4u,
	PhaseTransition = 5u,
};

struct ChoreographyTraceEntry {
	float simTimeSec = 0.0f;
	float analogValue = 0.0f;
	uint64_t ruleOrPhaseHash = 0ull;
	uint32_t phaseId = 0u;
	uint32_t conditionOrActionIdx = 0u;
	uint32_t actorId = 0u;
	TraceEventKind eventKind = TraceEventKind::ConditionEvaluated;
	uint8_t conditionKind = 0u;
	uint8_t actionKind = 0u;
	uint8_t stateBit = 0u; // eval result or hysteresis latched
};
static_assert( std::is_trivially_copyable_v<ChoreographyTraceEntry> );

class ChoreographyTraceRecorder {
	std::vector<ChoreographyTraceEntry> ring_{};
	size_t head_ = 0u;
	size_t count_ = 0u;
	bool enabled_ = false;

public:
	explicit ChoreographyTraceRecorder( size_t cap = 1024u, bool enabled = false ) : enabled_( enabled ) {
		reserve( cap );
	}

	void reserve( size_t cap ) {
		if ( cap == 0u )
			cap = 1u;
		ring_.resize( cap );
		head_ = 0u;
		count_ = 0u;
	}
	void setEnabled( bool en ) noexcept { enabled_ = en; }
	[[nodiscard]] bool enabled() const noexcept { return enabled_; }
	void clear() noexcept {
		head_ = 0u;
		count_ = 0u;
	}
	void record( const ChoreographyTraceEntry& entry ) noexcept {
		if ( !enabled_ || ring_.empty() )
			return;
		ring_[head_] = entry;
		head_ = ( head_ + 1u ) % ring_.size();
		if ( count_ < ring_.size() )
			++count_;
	}
	[[nodiscard]] size_t size() const noexcept { return count_; }
	[[nodiscard]] size_t capacity() const noexcept { return ring_.size(); }
	[[nodiscard]] const ChoreographyTraceEntry& atLogical( size_t i ) const noexcept {
		const size_t start = ( count_ < ring_.size() ) ? 0u : head_;
		return ring_[( start + i ) % ring_.size()];
	}
};

// ============================================================================
// Rule Descriptor & Fluent TriggerBuilder (Codex-Friendly Authoring)
// ============================================================================
struct TriggerRuleDesc {
	std::string name{};
	uint64_t ruleHash = 0ull;
	uint32_t scopePhaseId = toPhaseU32( EncounterPhaseId::Any );
	TriggerCombinator combinator = TriggerCombinator::AllOf;
	uint32_t minK = 1u;
	float maxGapSec = 5.0f;
	float debounceSec = 0.0f;
	float cooldownSec = 0.0f;
	uint32_t maxFireCount = 0u; // 0 = unlimited, 1 = one-shot
	int32_t priority = 0;
	bool latchState = false;
	bool rearmResetsFireCount = false;
	bool enabled = true;
	bool hasRearmCondition = false;
	TriggerCondition rearmCondition{};
	std::vector<TriggerCondition> conditions{};
	std::vector<TriggerAction> actions{};
};

class TriggerBuilder {
	TriggerRuleDesc desc_{};

public:
	explicit TriggerBuilder( std::string_view name ) {
		desc_.name = std::string( name );
		desc_.ruleHash = hashId( name );
	}

	TriggerBuilder& inPhase( EncounterPhaseId phase ) {
		desc_.scopePhaseId = toPhaseU32( phase );
		return *this;
	}
	TriggerBuilder& inPhaseId( uint32_t phaseId ) {
		desc_.scopePhaseId = phaseId;
		return *this;
	}

	TriggerBuilder& allOf() {
		desc_.combinator = TriggerCombinator::AllOf;
		return *this;
	}
	TriggerBuilder& anyOf() {
		desc_.combinator = TriggerCombinator::AnyOf;
		return *this;
	}
	TriggerBuilder& noneOf() {
		desc_.combinator = TriggerCombinator::NoneOf;
		return *this;
	}
	TriggerBuilder& orderedSequence( float maxGapSec ) {
		desc_.combinator = TriggerCombinator::OrderedSequence;
		desc_.maxGapSec = std::max( 0.001f, maxGapSec );
		return *this;
	}
	TriggerBuilder& atLeastKOfN( uint32_t k ) {
		desc_.combinator = TriggerCombinator::AtLeastKOfN;
		desc_.minK = std::max( 1u, k );
		return *this;
	}

	TriggerBuilder& withDebounce( float sec ) {
		desc_.debounceSec = std::max( 0.0f, sec );
		return *this;
	}
	TriggerBuilder& withCooldown( float sec ) {
		desc_.cooldownSec = std::max( 0.0f, sec );
		return *this;
	}
	TriggerBuilder& withMaxFireCount( uint32_t n ) {
		desc_.maxFireCount = n;
		return *this;
	}
	TriggerBuilder& oneShot() {
		desc_.maxFireCount = 1u;
		return *this;
	}
	TriggerBuilder& latched( bool v = true ) {
		desc_.latchState = v;
		return *this;
	}
	TriggerBuilder& withPriority( int32_t p ) {
		desc_.priority = p;
		return *this;
	}
	TriggerBuilder& enabled( bool en ) {
		desc_.enabled = en;
		return *this;
	}
	TriggerBuilder& withRearmCondition( const TriggerCondition& cond, bool resetFireCount = false ) {
		desc_.hasRearmCondition = true;
		desc_.rearmCondition = cond;
		desc_.rearmResetsFireCount = resetFireCount;
		return *this;
	}
	TriggerBuilder& withRearmSignal( std::string_view signalName, bool resetFireCount = false ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::ScriptedSignal;
		c.targetHash = hashId( signalName );
		return withRearmCondition( c, resetFireCount );
	}

	// Modifiers applied to the most recently added condition
	TriggerBuilder& withHysteresis( float riseThresh, float fallThresh ) {
		if ( !desc_.conditions.empty() ) {
			auto& c = desc_.conditions.back();
			c.useHysteresis = 1u;
			c.riseThreshold = riseThresh;
			c.fallThreshold = fallThresh;
		}
		return *this;
	}
	TriggerBuilder& sustainedFor( float sec ) {
		if ( !desc_.conditions.empty() )
			desc_.conditions.back().sustainedDurationSec = std::max( 0.0f, sec );
		return *this;
	}

	TriggerBuilder& whenCondition( const TriggerCondition& c ) {
		desc_.conditions.push_back( c );
		return *this;
	}

	// Spatial & Predictive Conditions
	TriggerBuilder& whenEnterVolume( const SpatialVolume& vol, SpatialEntityFilter filter = {} ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::EnterVolume;
		c.volume = vol;
		c.filter = filter;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenExitVolume( const SpatialVolume& vol, SpatialEntityFilter filter = {} ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::ExitVolume;
		c.volume = vol;
		c.filter = filter;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenStayInVolume( const SpatialVolume& vol, float minStaySec = 0.0f,
									  SpatialEntityFilter filter = {} ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::StayInVolume;
		c.volume = vol;
		c.filter = filter;
		c.param0 = std::max( 0.0f, minStaySec );
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenProjectedEnterVolume( const SpatialVolume& vol, float horizonSec,
											  SpatialEntityFilter filter = {} ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::ProjectedEnterVolumeWithinSec;
		c.volume = vol;
		c.filter = filter;
		c.param0 = std::max( 0.05f, horizonSec );
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenVelocityAbove( float speedCmps, uint32_t entityId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::VelocityAbove;
		c.actorId = entityId;
		c.param0 = speedCmps;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenVelocityBelow( float speedCmps, uint32_t entityId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::VelocityBelow;
		c.actorId = entityId;
		c.param0 = speedCmps;
		desc_.conditions.push_back( c );
		return *this;
	}

	// 5-Sense & Perception Conditions
	TriggerBuilder& whenSightSpotted( float minConfidence, uint32_t observerId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::SightSpotted;
		c.actorId = observerId;
		c.param0 = minConfidence;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder&
	whenSoundHeard( float minDb, engine::ai::senses::SensoryTag soundTag = engine::ai::senses::SensoryTag::None,
					uint32_t listenerId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::SoundHeard;
		c.actorId = listenerId;
		c.param0 = minDb;
		c.auxUint = engine::ai::senses::toTagU16( soundTag );
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenScentDetected( engine::ai::senses::SensoryTag scentTag, float minConc,
									   uint32_t listenerId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::ScentDetected;
		c.actorId = listenerId;
		c.param0 = minConc;
		c.auxUint = engine::ai::senses::toTagU16( scentTag );
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenTouchContact( float minForceN, uint32_t actorId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::TouchContact;
		c.actorId = actorId;
		c.param0 = minForceN;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenTasteDetected( engine::ai::senses::SensoryTag chemTag, float minConc = 0.05f,
									   uint32_t actorId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::TasteDetected;
		c.actorId = actorId;
		c.param0 = minConc;
		c.auxUint = engine::ai::senses::toTagU16( chemTag );
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenSuspicionAbove( float threshold01, uint32_t actorId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::SuspicionAbove;
		c.actorId = actorId;
		c.param0 = threshold01;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenAlertStateEquals( engine::ai::AlertState level, uint32_t actorId = 0u,
										  bool atLeast = false ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::AlertStateEquals;
		c.actorId = actorId;
		c.auxUint = static_cast<uint32_t>( level );
		c.flags = atLeast ? 1u : 0u;
		desc_.conditions.push_back( c );
		return *this;
	}

	// Camera / Visibility / Psychological / Theory-of-Mind Conditions
	TriggerBuilder& whenInPlayerFrustum( uint32_t actorId, float maxDistCm = 5000.0f ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::InPlayerFrustum;
		c.actorId = actorId;
		c.param0 = maxDistCm;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenOffScreenFor( uint32_t actorId, float minOffScreenSec ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::OffScreenForSec;
		c.actorId = actorId;
		c.param0 = std::max( 0.0f, minOffScreenSec );
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenCameraDistanceRange( uint32_t actorId, float minCm, float maxCm ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::CameraDistanceRange;
		c.actorId = actorId;
		c.param0 = minCm;
		c.param1 = maxCm;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenEmotionEquals( uint32_t emotionId, float minIntensity01 = 0.5f,
									   uint32_t actorId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::EmotionEquals;
		c.actorId = actorId;
		c.auxUint = emotionId;
		c.param0 = minIntensity01;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenStressAbove( float threshold01, uint32_t actorId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::StressAbove;
		c.actorId = actorId;
		c.param0 = threshold01;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenTargetExhausted( float maxReserve01 = 0.2f, uint32_t targetId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::TargetExhausted;
		c.targetId = targetId;
		c.param0 = maxReserve01;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenTargetLookingAway( uint32_t actorId, uint32_t targetId, float minAngleOffDeg = 95.0f ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::TargetLookingAway;
		c.actorId = actorId;
		c.targetId = targetId;
		c.param0 = minAngleOffDeg;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenTargetUnawareOfActor( uint32_t actorId, uint32_t targetId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::TargetUnawareOfActor;
		c.actorId = actorId;
		c.targetId = targetId;
		desc_.conditions.push_back( c );
		return *this;
	}

	// Timed & Musical Beat Grid
	TriggerBuilder& whenAfterDelay( float delaySec ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::AfterDelaySec;
		c.param0 = std::max( 0.0f, delaySec );
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenPeriodicInterval( float intervalSec ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::PeriodicIntervalSec;
		c.param0 = std::max( 0.001f, intervalSec );
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenWorldTimeOfDay( float startHour, float endHour ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::WorldTimeOfDayWindow;
		c.param0 = startHour;
		c.param1 = endHour;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenCountdownElapsed( std::string_view timerName ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::CountdownElapsed;
		c.targetHash = hashId( timerName );
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenOnMusicBeat( float beatSubdivision = 1.0f, float toleranceSec = 0.06f ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::OnMusicBeatQuantized;
		c.param0 = std::max( 0.125f, beatSubdivision );
		c.param1 = std::max( 0.005f, toleranceSec );
		desc_.conditions.push_back( c );
		return *this;
	}

	// EventBus / Combat / World / Weather / Blackboard
	TriggerBuilder& whenEventBusTypeFired( uint64_t eventTypeId ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::EventBusTypeFired;
		c.targetHash = eventTypeId;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenHealthBelow( float ratio, uint32_t actorId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::HealthBelowRatio;
		c.actorId = actorId;
		c.param0 = ratio;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenDamageTakenAbove( float dmg, uint32_t actorId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::DamageTakenAbove;
		c.actorId = actorId;
		c.param0 = dmg;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenPartBroken( uint32_t partId, uint32_t actorId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::PartBroken;
		c.actorId = actorId;
		c.targetId = partId;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenPostureBroken( uint32_t actorId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::PostureBroken;
		c.actorId = actorId;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenEntityFallen( uint32_t targetId ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::EntityFallen;
		c.targetId = targetId;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenPropDestroyed( uint64_t structureId ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::PropDestroyed;
		c.targetHash = structureId;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenWeather( float minRain = -1.0f, float maxTempK = 1e9f, float minWindMps = -1.0f ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::WeatherCondition;
		c.param0 = minRain;
		c.param1 = maxTempK;
		c.param2 = minWindMps;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenBlackboard( std::string_view key, CompareOp op, float value ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::BlackboardCompare;
		c.targetHash = hashId( key );
		c.compareOp = op;
		c.param0 = value;
		desc_.conditions.push_back( c );
		return *this;
	}

	// Scripted / Choreography / Graph
	TriggerBuilder& whenSignal( std::string_view signalName ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::ScriptedSignal;
		c.targetHash = hashId( signalName );
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenSignalHash( uint64_t signalHash ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::ScriptedSignal;
		c.targetHash = signalHash;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenWaypointReached( std::string_view pathName, uint32_t knotIdx, uint32_t actorId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::WaypointReached;
		c.targetHash = hashId( pathName );
		c.targetId = knotIdx;
		c.actorId = actorId;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenBlockingMarkReached( std::string_view markName, uint32_t actorId = 0u ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::BlockingMarkReached;
		c.targetHash = hashId( markName );
		c.actorId = actorId;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenFormationInPosition( uint32_t groupId ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::FormationInPosition;
		c.targetId = groupId;
		desc_.conditions.push_back( c );
		return *this;
	}
	TriggerBuilder& whenNodeGraphBool( uint32_t slotIdx, bool expected = true ) {
		TriggerCondition c{};
		c.kind = TriggerConditionKind::NodeGraphBooleanOutput;
		c.targetId = slotIdx;
		c.auxUint = expected ? 1u : 0u;
		desc_.conditions.push_back( c );
		return *this;
	}

	// Typed Actions
	TriggerBuilder& thenAction( const TriggerAction& a ) {
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenStartPath( uint32_t actorId, std::string_view pathName, int32_t startKnot = 0,
								   float speedScale = 1.0f ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::StartPath;
		a.targetActorId = actorId;
		a.targetHash = hashId( pathName );
		a.paramInt0 = startKnot;
		a.paramFloat0 = speedScale;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenJumpToWaypoint( uint32_t actorId, std::string_view pathName, int32_t knotIdx ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::JumpToWaypoint;
		a.targetActorId = actorId;
		a.targetHash = hashId( pathName );
		a.paramInt0 = knotIdx;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenMoveToBlockingMark( uint32_t actorId, std::string_view markName,
											int32_t gaitOverride = -1 ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::MoveToBlockingMark;
		a.targetActorId = actorId;
		a.targetHash = hashId( markName );
		a.paramInt0 = gaitOverride;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenAssignFormation( uint32_t groupId, int32_t preset, uint32_t leaderActorId = 0u ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::AssignFormation;
		a.paramUint0 = leaderActorId;
		a.paramInt0 = static_cast<int32_t>( groupId );
		a.paramInt1 = preset;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenSetGait( uint32_t actorId, int32_t gait ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::SetGait;
		a.targetActorId = actorId;
		a.paramInt0 = gait;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenPlayGesture( uint32_t actorId, int32_t gesture, float durationSec = 2.0f ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::PlayGesture;
		a.targetActorId = actorId;
		a.paramInt0 = gesture;
		a.paramFloat0 = durationSec;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenSwitchStance( uint32_t actorId, int32_t posture ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::SwitchStance;
		a.targetActorId = actorId;
		a.paramInt0 = posture;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenAlertSquad( uint32_t squadId, engine::ai::AlertState alertState, V3 alertPosCm,
									float suspicionBoost = 1.0f ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::AlertSquad;
		a.paramUint0 = squadId;
		a.paramInt0 = static_cast<int32_t>( alertState );
		a.paramFloat0 = suspicionBoost;
		a.posCm[0] = alertPosCm.x;
		a.posCm[1] = alertPosCm.y;
		a.posCm[2] = alertPosCm.z;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenFireSignal( std::string_view signalName, float payload = 1.0f ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::FireScriptedSignal;
		a.targetHash = hashId( signalName );
		a.paramFloat0 = payload;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenSetBlackboardFloat( std::string_view key, float val, bool additive = false ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::SetBlackboardFloat;
		a.targetHash = hashId( key );
		a.paramFloat0 = val;
		a.paramInt0 = additive ? 1 : 0;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenEmitEventBusCue( std::string_view cueName, uint32_t actorId = 0u,
										 V3 posCm = V3{ 0.0f, 0.0f, 0.0f }, float p0 = 0.0f, float p1 = 0.0f ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::EmitEventBusCue;
		a.targetHash = hashId( cueName );
		a.targetActorId = actorId;
		a.posCm[0] = posCm.x;
		a.posCm[1] = posCm.y;
		a.posCm[2] = posCm.z;
		a.paramFloat0 = p0;
		a.paramFloat1 = p1;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenTriggerCameraZone( std::string_view zoneName, float blendSec = 0.5f,
										   int32_t priority = 10 ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::TriggerCameraZone;
		a.targetHash = hashId( zoneName );
		a.paramFloat0 = blendSec;
		a.paramInt0 = priority;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenPlayAudioCue( std::string_view cueName, V3 posCm = V3{ 0.0f, 0.0f, 0.0f },
									  float volume01 = 1.0f ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::PlayAudioCue;
		a.targetHash = hashId( cueName );
		a.posCm[0] = posCm.x;
		a.posCm[1] = posCm.y;
		a.posCm[2] = posCm.z;
		a.paramFloat0 = volume01;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenSetTriggerEnabled( std::string_view ruleName, bool en ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::EnableOrDisableTrigger;
		a.targetHash = hashId( ruleName );
		a.paramInt0 = en ? 1 : 0;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenTransitionPhase( EncounterPhaseId targetPhase ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::TransitionPhase;
		a.paramUint0 = toPhaseU32( targetPhase );
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenTransitionPhaseId( uint32_t targetPhaseId ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::TransitionPhase;
		a.paramUint0 = targetPhaseId;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenStartSyncedBeat( std::string_view beatName ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::StartSyncedBeat;
		a.targetHash = hashId( beatName );
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenSwitchOverwatchMode( uint32_t overwatchGroupId, int32_t mode ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::SwitchOverwatchMode;
		a.paramUint0 = overwatchGroupId;
		a.paramInt0 = mode;
		desc_.actions.push_back( a );
		return *this;
	}
	TriggerBuilder& thenStartPairedBeat( std::string_view pairedBeatName ) {
		TriggerAction a{};
		a.kind = TriggerActionKind::StartPairedBeat;
		a.targetHash = hashId( pairedBeatName );
		desc_.actions.push_back( a );
		return *this;
	}

	[[nodiscard]] TriggerRuleDesc build() const { return desc_; }
};

// ============================================================================
// Hierarchical Encounter Phase Statechart Definition
// ============================================================================
struct PhaseDefinition {
	uint32_t phaseId = toPhaseU32( EncounterPhaseId::Ambient );
	uint32_t parentPhaseId = toPhaseU32( EncounterPhaseId::Any );
	std::string name{};
	uint32_t enterActionOffset = 0u;
	uint32_t enterActionCount = 0u;
	uint32_t exitActionOffset = 0u;
	uint32_t exitActionCount = 0u;
};

// ============================================================================
// TriggerWorld — Zero-Alloc Runtime Evaluator, Statechart & Graph Exporter
// ============================================================================
class TriggerWorld {
public:
	struct RuleStorage {
		uint64_t ruleHash = 0ull;
		uint32_t scopePhaseId = toPhaseU32( EncounterPhaseId::Any );
		uint32_t condOffset = 0u;
		uint32_t condCount = 0u;
		uint32_t actionOffset = 0u;
		uint32_t actionCount = 0u;
		uint32_t rearmCondIdx = kInvalidIndex;
		TriggerCombinator combinator = TriggerCombinator::AllOf;
		uint8_t latchState = 0u;
		uint8_t rearmResetsFireCount = 0u;
		uint8_t enabled = 1u;
		uint32_t minK = 1u;
		int32_t priority = 0;
		uint32_t maxFireCount = 0u;
		float maxGapSec = 5.0f;
		float debounceSec = 0.0f;
		float cooldownSec = 0.0f;
	};

	struct RuleRuntimeState {
		float debounceAccumSec = 0.0f;
		float cooldownRemainingSec = 0.0f;
		float seqStepElapsedSec = 0.0f;
		uint32_t seqProgress = 0u;
		uint32_t fireCount = 0u;
		uint8_t latched = 0u;
		uint8_t firedThisStep = 0u;
		uint8_t skippedInactivePhase = 0u;
		uint8_t pad = 0u;
	};

	struct ConditionRuntimeState {
		float timerSec = 0.0f;
		float sustainedSec = 0.0f;
		float lastAnalogValue = 0.0f;
		uint32_t occOffset = 0u;
		uint32_t occCount = 0u;
		uint32_t occCap = 0u;
		uint8_t hysteresisLatched = 0u;
		uint8_t prevRawTrue = 0u;
		uint8_t hysteresisChanged = 0u; // 1 = rose, 2 = fell
		uint8_t lastEvalTrue = 0u;
	};

	struct OccupancyEntry {
		uint32_t entityId = 0u;
		float staySec = 0.0f;
		uint8_t seenThisTick = 0u;
		uint8_t pad[3]{};
	};

	struct BlackboardSlot {
		uint64_t keyHash = 0ull;
		float value = 0.0f;
	};

	struct CountdownSlot {
		uint64_t nameHash = 0ull;
		float remainingSec = 0.0f;
		uint8_t active = 0u;
		uint8_t elapsedPulse = 0u;
		uint8_t pad[2]{};
	};

private:
	UniversalTriggerSystemConfig cfg_{};
	std::vector<RuleStorage> rules_{};
	std::vector<std::string> ruleNames_{};
	std::vector<RuleRuntimeState> ruleStates_{};
	std::vector<TriggerCondition> conditions_{};
	std::vector<ConditionRuntimeState> condStates_{};
	std::vector<TriggerAction> actions_{};
	std::vector<std::vector<OccupancyEntry>> spatialOccLists_{};
	std::vector<uint32_t> sortedRuleOrder_{};
	bool orderDirty_ = true;

	// Statechart
	std::vector<PhaseDefinition> phases_{};
	std::vector<TriggerAction> phaseActions_{};
	uint32_t currentPhaseId_ = toPhaseU32( EncounterPhaseId::Ambient );
	uint32_t initialPhaseId_ = toPhaseU32( EncounterPhaseId::Ambient );
	uint64_t skippedInactivePhaseEvals_ = 0ull;
	uint64_t evaluatedRuleCount_ = 0ull;

	// Blackboard, countdowns & internal pending signals
	std::vector<BlackboardSlot> blackboard_{};
	std::vector<CountdownSlot> countdowns_{};
	std::vector<uint64_t> pendingSignals_{};

	// Trace recorder
	ChoreographyTraceRecorder trace_{};
	float simTimeSec_ = 0.0f;
	uint32_t spatialSlotsPerCondition_ = 8u;

	void ensureBuiltinPhases() {
		if ( !phases_.empty() )
			return;
		registerPhase( EncounterPhaseId::Ambient, EncounterPhaseId::Any, "Ambient" );
		registerPhase( EncounterPhaseId::Suspicious, EncounterPhaseId::Any, "Suspicious" );
		registerPhase( EncounterPhaseId::Escalation, EncounterPhaseId::Any, "Escalation" );
		registerPhase( EncounterPhaseId::Ambush, EncounterPhaseId::Any, "Ambush" );
		registerPhase( EncounterPhaseId::Combat, EncounterPhaseId::Any, "Combat" );
		registerPhase( EncounterPhaseId::CombatPhase1, EncounterPhaseId::Combat, "CombatPhase1" );
		registerPhase( EncounterPhaseId::CombatPhase2, EncounterPhaseId::Combat, "CombatPhase2" );
		registerPhase( EncounterPhaseId::CombatPhase3, EncounterPhaseId::Combat, "CombatPhase3" );
		registerPhase( EncounterPhaseId::Rout, EncounterPhaseId::Any, "Rout" );
		registerPhase( EncounterPhaseId::Aftermath, EncounterPhaseId::Any, "Aftermath" );
	}

	[[nodiscard]] bool isSpatialOccupancyKind( TriggerConditionKind k ) const noexcept {
		return k == TriggerConditionKind::EnterVolume || k == TriggerConditionKind::ExitVolume ||
			   k == TriggerConditionKind::StayInVolume;
	}

	[[nodiscard]] const PhaseDefinition* findPhaseDef( uint32_t phaseId ) const noexcept {
		for ( const auto& p : phases_ ) {
			if ( p.phaseId == phaseId )
				return &p;
		}
		return nullptr;
	}

	[[nodiscard]] bool isPhaseActive( uint32_t scopePhaseId ) const noexcept {
		if ( scopePhaseId == toPhaseU32( EncounterPhaseId::Any ) )
			return true;
		uint32_t cur = currentPhaseId_;
		for ( int depth = 0; depth < 8; ++depth ) {
			if ( cur == scopePhaseId )
				return true;
			const PhaseDefinition* def = findPhaseDef( cur );
			if ( !def || def->parentPhaseId == toPhaseU32( EncounterPhaseId::Any ) ||
				 def->parentPhaseId == cur )
				break;
			cur = def->parentPhaseId;
		}
		return false;
	}

	void rebuildRuleOrderIfNeeded() {
		if ( !orderDirty_ )
			return;
		sortedRuleOrder_.resize( rules_.size() );
		for ( size_t i = 0u; i < rules_.size(); ++i )
			sortedRuleOrder_[i] = static_cast<uint32_t>( i );
		std::sort( sortedRuleOrder_.begin(), sortedRuleOrder_.end(), [&]( uint32_t a, uint32_t b ) noexcept {
			if ( rules_[a].priority != rules_[b].priority )
				return rules_[a].priority > rules_[b].priority;
			return a < b;
		} );
		orderDirty_ = false;
	}

	[[nodiscard]] bool hasSignal( uint64_t sigHash, std::span<const uint64_t> ctxSignals ) const noexcept {
		if ( sigHash == 0ull )
			return false;
		for ( uint64_t s : ctxSignals ) {
			if ( s == sigHash )
				return true;
		}
		for ( uint64_t s : pendingSignals_ ) {
			if ( s == sigHash )
				return true;
		}
		return false;
	}

	[[nodiscard]] static bool compareFloat( float lhs, CompareOp op, float rhs ) noexcept {
		switch ( op ) {
			case CompareOp::Lt:
				return lhs < rhs;
			case CompareOp::Le:
				return lhs <= rhs;
			case CompareOp::Eq:
				return std::abs( lhs - rhs ) <= 1e-5f;
			case CompareOp::Ne:
				return std::abs( lhs - rhs ) > 1e-5f;
			case CompareOp::Ge:
				return lhs >= rhs;
			case CompareOp::Gt:
				return lhs > rhs;
		}
		return false;
	}

	[[nodiscard]] static const SpatialEntitySnapshot*
	findSpatialEntity( std::span<const SpatialEntitySnapshot> entities, uint32_t id ) noexcept {
		for ( const auto& e : entities ) {
			if ( e.entityId == id )
				return &e;
		}
		return nullptr;
	}

	[[nodiscard]] static const ActorPerceptionSnapshot*
	findPerception( std::span<const ActorPerceptionSnapshot> snaps, uint32_t id ) noexcept {
		for ( const auto& s : snaps ) {
			if ( s.actorId == id )
				return &s;
		}
		return nullptr;
	}

	[[nodiscard]] bool evaluateSingleCondition( uint32_t condIdx, float dtSec, const TriggerEvalContext& ctx ) {
		const TriggerCondition& c = conditions_[condIdx];
		ConditionRuntimeState& st = condStates_[condIdx];
		st.hysteresisChanged = 0u;
		bool rawTrue = false;
		float analog = 0.0f;

		switch ( c.kind ) {
			case TriggerConditionKind::EnterVolume:
			case TriggerConditionKind::ExitVolume:
			case TriggerConditionKind::StayInVolume: {
				if ( !ctx.evaluateSpatialEdges && c.kind != TriggerConditionKind::StayInVolume ) {
					rawTrue = false;
					break;
				}
				auto& occ = spatialOccLists_[st.occOffset];
				for ( auto& entry : occ )
					entry.seenThisTick = 0u;

				bool enteredAny = false;
				bool stayedAny = false;
				float maxStaySec = 0.0f;
				const size_t hardCap =
					cfg_.autoGrowCapacity
						? std::numeric_limits<size_t>::max()
						: static_cast<size_t>( std::max( st.occCap, cfg_.maxVolumeOccupancyPairs ) );

				for ( const auto& ent : ctx.entities ) {
					if ( !c.filter.matches( ent.entityId, ent.factionBit, ent.tagMask, ent.posture,
											ent.speedCmps ) )
						continue;
					const V3 pos{ ent.posCm[0], ent.posCm[1], ent.posCm[2] };
					if ( !c.volume.containsPoint( pos ) )
						continue;

					uint32_t found = kInvalidIndex;
					for ( uint32_t i = 0u; i < static_cast<uint32_t>( occ.size() ); ++i ) {
						if ( occ[i].entityId == ent.entityId ) {
							found = i;
							break;
						}
					}
					if ( found == kInvalidIndex ) {
						if ( occ.size() < hardCap ) {
							enteredAny = true;
							occ.push_back( OccupancyEntry{ ent.entityId, dtSec, 1u, {} } );
							st.occCap = static_cast<uint32_t>( occ.capacity() );
						}
						if ( dtSec >= c.param0 ) {
							stayedAny = true;
							maxStaySec = std::max( maxStaySec, dtSec );
						}
					} else {
						occ[found].seenThisTick = 1u;
						occ[found].staySec += dtSec;
						if ( occ[found].staySec >= c.param0 ) {
							stayedAny = true;
							maxStaySec = std::max( maxStaySec, occ[found].staySec );
						}
					}
				}

				bool exitedAny = false;
				uint32_t writeIdx = 0u;
				for ( uint32_t i = 0u; i < static_cast<uint32_t>( occ.size() ); ++i ) {
					if ( occ[i].seenThisTick == 0u ) {
						exitedAny = true;
					} else {
						if ( writeIdx != i )
							occ[writeIdx] = occ[i];
						++writeIdx;
					}
				}
				occ.resize( writeIdx );
				st.occCount = writeIdx;

				if ( c.kind == TriggerConditionKind::EnterVolume ) {
					rawTrue = enteredAny;
					analog = enteredAny ? 1.0f : 0.0f;
				} else if ( c.kind == TriggerConditionKind::ExitVolume ) {
					rawTrue = exitedAny;
					analog = exitedAny ? 1.0f : 0.0f;
				} else {
					rawTrue = stayedAny;
					analog = c.param0 > 1e-5f ? clamp01( maxStaySec / c.param0 ) : ( stayedAny ? 1.0f : 0.0f );
				}
				break;
			}

			case TriggerConditionKind::ProjectedEnterVolumeWithinSec: {
				const float horizon = c.param0 > 0.0f ? c.param0 : cfg_.defaultPredictiveHorizonSec;
				float bestTti = horizon + 1.0f;
				for ( const auto& ent : ctx.entities ) {
					if ( !c.filter.matches( ent.entityId, ent.factionBit, ent.tagMask, ent.posture,
											ent.speedCmps ) )
						continue;
					const V3 p{ ent.posCm[0], ent.posCm[1], ent.posCm[2] };
					if ( c.volume.containsPoint( p ) )
						continue; // Already inside; predictive trigger anticipates crossing from outside
					const V3 v{ ent.velCmps[0], ent.velCmps[1], ent.velCmps[2] };
					float tti = -1.0f;
					if ( c.volume.sweptIntercept( p, v, horizon, tti ) && tti < bestTti ) {
						bestTti = tti;
					}
				}
				if ( bestTti <= horizon ) {
					rawTrue = true;
					analog = clamp01( 1.0f - ( bestTti / std::max( 0.001f, horizon ) ) );
				}
				break;
			}

			case TriggerConditionKind::VelocityAbove:
			case TriggerConditionKind::VelocityBelow: {
				float metricSpeed = ( c.kind == TriggerConditionKind::VelocityAbove ) ? 0.0f : 1e9f;
				bool anyEnt = false;
				for ( const auto& ent : ctx.entities ) {
					if ( c.actorId != 0u && ent.entityId != c.actorId )
						continue;
					anyEnt = true;
					if ( c.kind == TriggerConditionKind::VelocityAbove )
						metricSpeed = std::max( metricSpeed, ent.speedCmps );
					else
						metricSpeed = std::min( metricSpeed, ent.speedCmps );
				}
				analog = anyEnt ? metricSpeed : 0.0f;
				if ( anyEnt ) {
					rawTrue = ( c.kind == TriggerConditionKind::VelocityAbove ) ? ( metricSpeed >= c.param0 )
																				: ( metricSpeed <= c.param0 );
				}
				break;
			}

			case TriggerConditionKind::SightSpotted: {
				float bestConf = 0.0f;
				for ( const auto& obs : ctx.sensoryObservations ) {
					if ( !obs.isValid() || obs.modality != engine::ai::senses::SenseModality::Sight )
						continue;
					if ( c.actorId != 0u && obs.observerEntity.index != c.actorId )
						continue;
					bestConf = std::max( bestConf, obs.confidence );
				}
				analog = bestConf;
				rawTrue = bestConf >= c.param0;
				break;
			}

			case TriggerConditionKind::SoundHeard: {
				float bestDb = 0.0f;
				for ( const auto& s : ctx.soundStimuli ) {
					if ( c.actorId != 0u && s.listenerActorId != 0u && s.listenerActorId != c.actorId )
						continue;
					if ( c.auxUint != 0u && s.soundTag != c.auxUint )
						continue;
					bestDb = std::max( bestDb, s.dbSpl );
				}
				for ( const auto& obs : ctx.sensoryObservations ) {
					if ( !obs.isValid() || obs.modality != engine::ai::senses::SenseModality::Hearing )
						continue;
					if ( c.actorId != 0u && obs.observerEntity.index != c.actorId )
						continue;
					if ( c.auxUint != 0u && obs.chemicalOrSemanticTag != c.auxUint )
						continue;
					// SensoryObservation intensity stores dB or normalized strength; support both cleanly
					const float db = obs.intensity > 1.5f ? obs.intensity : ( obs.intensity * 100.0f );
					bestDb = std::max( bestDb, db );
				}
				analog = bestDb;
				rawTrue = bestDb >= c.param0;
				break;
			}

			case TriggerConditionKind::ScentDetected: {
				float bestConc = 0.0f;
				for ( const auto& s : ctx.scentStimuli ) {
					if ( c.actorId != 0u && s.listenerActorId != 0u && s.listenerActorId != c.actorId )
						continue;
					if ( c.auxUint != 0u && s.scentTag != c.auxUint )
						continue;
					bestConc = std::max( bestConc, s.concentration01 );
				}
				for ( const auto& obs : ctx.sensoryObservations ) {
					if ( !obs.isValid() || obs.modality != engine::ai::senses::SenseModality::Smell )
						continue;
					if ( c.actorId != 0u && obs.observerEntity.index != c.actorId )
						continue;
					if ( c.auxUint != 0u && obs.chemicalOrSemanticTag != c.auxUint )
						continue;
					bestConc = std::max( bestConc, obs.intensity );
				}
				analog = bestConc;
				rawTrue = bestConc >= c.param0;
				break;
			}

			case TriggerConditionKind::TouchContact: {
				float bestForce = 0.0f;
				for ( const auto& t : ctx.touchStimuli ) {
					if ( c.actorId != 0u && t.actorId != c.actorId )
						continue;
					if ( c.auxUint != 0u && t.touchTag != c.auxUint )
						continue;
					bestForce = std::max( bestForce, t.forceN );
				}
				for ( const auto& obs : ctx.sensoryObservations ) {
					if ( !obs.isValid() )
						continue;
					const uint16_t mbit = engine::ai::senses::senseModalityBit( obs.modality );
					if ( ( mbit & engine::ai::senses::kModalityBitTouchAny ) == 0u )
						continue;
					if ( c.actorId != 0u && obs.observerEntity.index != c.actorId )
						continue;
					bestForce = std::max( bestForce, obs.intensity );
				}
				analog = bestForce;
				rawTrue = bestForce >= c.param0;
				break;
			}

			case TriggerConditionKind::TasteDetected: {
				float bestConc = 0.0f;
				for ( const auto& t : ctx.tasteStimuli ) {
					if ( c.actorId != 0u && t.actorId != c.actorId )
						continue;
					if ( c.auxUint != 0u && t.chemTag != c.auxUint )
						continue;
					bestConc = std::max( bestConc, t.concentration01 );
				}
				for ( const auto& obs : ctx.sensoryObservations ) {
					if ( !obs.isValid() || obs.modality != engine::ai::senses::SenseModality::Taste )
						continue;
					if ( c.actorId != 0u && obs.observerEntity.index != c.actorId )
						continue;
					if ( c.auxUint != 0u && obs.chemicalOrSemanticTag != c.auxUint )
						continue;
					bestConc = std::max( bestConc, obs.intensity );
				}
				analog = bestConc;
				rawTrue = bestConc >= c.param0;
				break;
			}

			case TriggerConditionKind::SuspicionAbove: {
				float bestSusp = 0.0f;
				for ( const auto& ap : ctx.actorPerception ) {
					if ( c.actorId != 0u && ap.actorId != c.actorId )
						continue;
					bestSusp = std::max( bestSusp, ap.suspicion01 );
				}
				analog = bestSusp;
				rawTrue = bestSusp >= c.param0;
				break;
			}

			case TriggerConditionKind::AlertStateEquals: {
				const uint32_t targetLvl = c.auxUint;
				const bool atLeast = ( c.flags & 1u ) != 0u;
				for ( const auto& ap : ctx.actorPerception ) {
					if ( c.actorId != 0u && ap.actorId != c.actorId )
						continue;
					const uint32_t lvl = static_cast<uint32_t>( ap.alertState );
					if ( atLeast ? ( lvl >= targetLvl ) : ( lvl == targetLvl ) ) {
						rawTrue = true;
						analog = 1.0f;
						break;
					}
				}
				break;
			}

			case TriggerConditionKind::InPlayerFrustum: {
				if ( ctx.camera.valid ) {
					if ( const auto* ent = findSpatialEntity( ctx.entities, c.actorId ) ) {
						const V3 p{ ent->posCm[0], ent->posCm[1], ent->posCm[2] };
						rawTrue = ctx.camera.containsPoint( p, c.param0 );
						analog = rawTrue ? 1.0f : 0.0f;
					}
				} else if ( const auto* ap = findPerception( ctx.actorPerception, c.actorId ) ) {
					rawTrue = ap->inPlayerFrustum != 0u;
					analog = rawTrue ? 1.0f : 0.0f;
				}
				break;
			}

			case TriggerConditionKind::OffScreenForSec: {
				if ( ctx.camera.valid ) {
					if ( const auto* ent = findSpatialEntity( ctx.entities, c.actorId ) ) {
						const V3 p{ ent->posCm[0], ent->posCm[1], ent->posCm[2] };
						if ( !ctx.camera.containsPoint( p ) )
							st.timerSec += dtSec;
						else
							st.timerSec = 0.0f;
						analog = st.timerSec;
						rawTrue = st.timerSec >= c.param0;
					}
				} else if ( const auto* ap = findPerception( ctx.actorPerception, c.actorId ) ) {
					analog = ap->offScreenDurationSec;
					rawTrue = ( ap->inPlayerFrustum == 0u ) && ( ap->offScreenDurationSec >= c.param0 );
				}
				break;
			}

			case TriggerConditionKind::CameraDistanceRange: {
				if ( ctx.camera.valid ) {
					if ( const auto* ent = findSpatialEntity( ctx.entities, c.actorId ) ) {
						const V3 p{ ent->posCm[0], ent->posCm[1], ent->posCm[2] };
						const float dist = ctx.camera.distanceTo( p );
						analog = dist;
						rawTrue = dist >= c.param0 && dist <= c.param1;
					}
				}
				break;
			}

			case TriggerConditionKind::EmotionEquals: {
				float bestInt = 0.0f;
				for ( const auto& ap : ctx.actorPerception ) {
					if ( c.actorId != 0u && ap.actorId != c.actorId )
						continue;
					if ( ap.emotionId == c.auxUint )
						bestInt = std::max( bestInt, ap.emotionIntensity01 );
				}
				analog = bestInt;
				rawTrue = bestInt >= c.param0;
				break;
			}

			case TriggerConditionKind::StressAbove: {
				float bestStress = 0.0f;
				for ( const auto& ap : ctx.actorPerception ) {
					if ( c.actorId != 0u && ap.actorId != c.actorId )
						continue;
					bestStress = std::max( bestStress, ap.stress01 );
				}
				analog = bestStress;
				rawTrue = bestStress >= c.param0;
				break;
			}

			case TriggerConditionKind::TargetExhausted: {
				float minReserve = 1.0f;
				bool found = false;
				for ( const auto& ap : ctx.actorPerception ) {
					if ( c.targetId != 0u && ap.actorId != c.targetId )
						continue;
					found = true;
					minReserve = std::min( minReserve, ap.reserveOrStamina01 );
				}
				analog = found ? ( 1.0f - minReserve ) : 0.0f;
				rawTrue = found && ( minReserve <= c.param0 );
				break;
			}

			case TriggerConditionKind::TargetLookingAway: {
				const auto* actor = findSpatialEntity( ctx.entities, c.actorId );
				const auto* target = findSpatialEntity( ctx.entities, c.targetId );
				if ( actor && target ) {
					const float dx = actor->posCm[0] - target->posCm[0];
					const float dy = actor->posCm[1] - target->posCm[1];
					const float dz = actor->posCm[2] - target->posCm[2];
					const float len = std::sqrt( dx * dx + dy * dy + dz * dz );
					if ( len > 1e-4f ) {
						const float dot =
							std::clamp( ( dx * target->forwardDir[0] + dy * target->forwardDir[1] +
										  dz * target->forwardDir[2] ) /
											len,
										-1.0f, 1.0f );
						const float angleDeg = std::acos( dot ) * kChoreoRadToDeg;
						analog = angleDeg;
						rawTrue = angleDeg >= c.param0;
					}
				}
				break;
			}

			case TriggerConditionKind::TargetUnawareOfActor: {
				const uint32_t qId = c.targetId != 0u ? c.targetId : c.actorId;
				if ( const auto* ap = findPerception( ctx.actorPerception, qId ) ) {
					rawTrue = ap->unawareOfPlayer != 0u || ap->alertState == engine::ai::AlertState::Unaware;
					analog = rawTrue ? 1.0f : 0.0f;
				}
				break;
			}

			case TriggerConditionKind::AfterDelaySec: {
				st.timerSec += dtSec;
				analog = st.timerSec;
				rawTrue = st.timerSec >= c.param0;
				break;
			}

			case TriggerConditionKind::PeriodicIntervalSec: {
				if ( dtSec > 0.0f ) {
					st.timerSec += dtSec;
					const float interval = std::max( 0.001f, c.param0 );
					if ( st.timerSec >= interval ) {
						st.timerSec = std::fmod( st.timerSec, interval );
						rawTrue = true;
						analog = 1.0f;
					}
				}
				break;
			}

			case TriggerConditionKind::WorldTimeOfDayWindow: {
				const float h = std::fmod( std::fmod( ctx.worldTimeOfDayHours, 24.0f ) + 24.0f, 24.0f );
				const float startH = std::fmod( std::fmod( c.param0, 24.0f ) + 24.0f, 24.0f );
				const float endH = std::fmod( std::fmod( c.param1, 24.0f ) + 24.0f, 24.0f );
				if ( startH <= endH )
					rawTrue = ( h >= startH && h <= endH );
				else
					rawTrue = ( h >= startH || h <= endH ); // Wrap-around midnight window
				analog = rawTrue ? 1.0f : 0.0f;
				break;
			}

			case TriggerConditionKind::CountdownElapsed: {
				for ( const auto& cd : countdowns_ ) {
					if ( cd.nameHash == c.targetHash && cd.elapsedPulse != 0u ) {
						rawTrue = true;
						analog = 1.0f;
						break;
					}
				}
				break;
			}

			case TriggerConditionKind::OnMusicBeatQuantized: {
				const float bpm = ctx.musicBpm > 1.0f ? ctx.musicBpm : cfg_.defaultMusicBpm;
				const float subdiv = std::max( 0.125f, c.param0 );
				const float tol = c.param1 > 0.0f ? c.param1 : cfg_.defaultMusicBeatToleranceSec;
				const float periodSec = ( 60.0f / bpm ) * subdiv;
				if ( periodSec > 1e-4f ) {
					const float phase = std::fmod( std::max( 0.0f, ctx.musicClockSec ), periodSec );
					const float distToBeat = std::min( phase, periodSec - phase );
					analog = clamp01( 1.0f - distToBeat / std::max( 0.001f, tol ) );
					rawTrue = distToBeat <= tol;
				}
				break;
			}

			case TriggerConditionKind::EventBusTypeFired: {
				for ( uint64_t evId : ctx.firedEventTypeIds ) {
					if ( evId == c.targetHash ) {
						rawTrue = true;
						analog = 1.0f;
						break;
					}
				}
				break;
			}

			case TriggerConditionKind::HealthBelowRatio: {
				float minHp = 1.0f;
				bool found = false;
				for ( const auto& ap : ctx.actorPerception ) {
					if ( c.actorId != 0u && ap.actorId != c.actorId )
						continue;
					found = true;
					minHp = std::min( minHp, ap.healthRatio );
				}
				analog = minHp;
				rawTrue = found && ( minHp <= c.param0 );
				break;
			}

			case TriggerConditionKind::DamageTakenAbove: {
				float maxDmg = 0.0f;
				for ( const auto& ap : ctx.actorPerception ) {
					if ( c.actorId != 0u && ap.actorId != c.actorId )
						continue;
					maxDmg = std::max( maxDmg, ap.damageTakenFrame );
				}
				analog = maxDmg;
				rawTrue = maxDmg >= c.param0;
				break;
			}

			case TriggerConditionKind::PartBroken: {
				for ( const auto& bp : ctx.brokenParts ) {
					if ( c.actorId != 0u && bp.actorId != c.actorId )
						continue;
					if ( c.targetId != 0u && bp.partId != c.targetId )
						continue;
					rawTrue = true;
					analog = 1.0f;
					break;
				}
				break;
			}

			case TriggerConditionKind::PostureBroken: {
				for ( const auto& ap : ctx.actorPerception ) {
					if ( c.actorId != 0u && ap.actorId != c.actorId )
						continue;
					if ( ap.postureBroken != 0u ) {
						rawTrue = true;
						analog = 1.0f;
						break;
					}
				}
				break;
			}

			case TriggerConditionKind::EntityFallen: {
				for ( const auto& ap : ctx.actorPerception ) {
					if ( c.targetId != 0u && ap.actorId != c.targetId )
						continue;
					if ( ap.fallen != 0u || ap.healthRatio <= 0.0f ) {
						rawTrue = true;
						analog = 1.0f;
						break;
					}
				}
				break;
			}

			case TriggerConditionKind::PropDestroyed: {
				for ( uint64_t sid : ctx.destroyedProps ) {
					if ( sid == c.targetHash ) {
						rawTrue = true;
						analog = 1.0f;
						break;
					}
				}
				break;
			}

			case TriggerConditionKind::WeatherCondition: {
				const bool rainOk = ( c.param0 < 0.0f ) || ( ctx.weather.rainIntensity01 >= c.param0 );
				const bool tempOk = ( c.param1 >= 1e8f ) || ( ctx.weather.temperatureK <= c.param1 );
				const bool windOk = ( c.param2 < 0.0f ) || ( ctx.weather.windSpeedMps >= c.param2 );
				rawTrue = rainOk && tempOk && windOk;
				analog = rawTrue ? 1.0f : 0.0f;
				break;
			}

			case TriggerConditionKind::BlackboardCompare: {
				float val = 0.0f;
				for ( const auto& b : blackboard_ ) {
					if ( b.keyHash == c.targetHash ) {
						val = b.value;
						break;
					}
				}
				analog = val;
				rawTrue = compareFloat( val, c.compareOp, c.param0 );
				break;
			}

			case TriggerConditionKind::ScriptedSignal: {
				rawTrue = hasSignal( c.targetHash, ctx.activeSignals );
				analog = rawTrue ? 1.0f : 0.0f;
				break;
			}

			case TriggerConditionKind::WaypointReached: {
				for ( const auto& wa : ctx.waypointArrivals ) {
					if ( wa.pathHash != c.targetHash )
						continue;
					if ( wa.knotIdx != c.targetId )
						continue;
					if ( c.actorId != 0u && wa.actorId != c.actorId )
						continue;
					rawTrue = true;
					analog = 1.0f;
					break;
				}
				break;
			}

			case TriggerConditionKind::BlockingMarkReached: {
				for ( const auto& ma : ctx.blockingMarkArrivals ) {
					if ( ma.markHash != c.targetHash )
						continue;
					if ( c.actorId != 0u && ma.actorId != c.actorId )
						continue;
					rawTrue = true;
					analog = 1.0f;
					break;
				}
				break;
			}

			case TriggerConditionKind::FormationInPosition: {
				for ( uint32_t gid : ctx.formationsInPosition ) {
					if ( gid == c.targetId ) {
						rawTrue = true;
						analog = 1.0f;
						break;
					}
				}
				break;
			}

			case TriggerConditionKind::NodeGraphBooleanOutput: {
				if ( c.targetId < ctx.nodeGraphBooleans.size() ) {
					const bool bit = ctx.nodeGraphBooleans[c.targetId] != 0u;
					const bool exp = c.auxUint != 0u;
					rawTrue = ( bit == exp );
					analog = rawTrue ? 1.0f : 0.0f;
				}
				break;
			}
		}

		// Schmitt-Trigger Hysteresis (eliminates noisy threshold chatter)
		bool gatedTrue = rawTrue;
		if ( c.useHysteresis != 0u ) {
			if ( st.hysteresisLatched == 0u ) {
				if ( analog >= c.riseThreshold ) {
					st.hysteresisLatched = 1u;
					st.hysteresisChanged = 1u; // Rose
				}
			} else {
				if ( analog <= c.fallThreshold ) {
					st.hysteresisLatched = 0u;
					st.hysteresisChanged = 2u; // Fell
				}
			}
			gatedTrue = ( st.hysteresisLatched != 0u );
		}

		// Sustained Duration Accumulator (e.g. NoiseAbove60dBFor >= 1.5s)
		bool finalTrue = gatedTrue;
		if ( c.sustainedDurationSec > 0.0f ) {
			if ( gatedTrue ) {
				st.sustainedSec += dtSec;
				finalTrue = ( st.sustainedSec >= c.sustainedDurationSec );
			} else {
				st.sustainedSec = 0.0f;
				finalTrue = false;
			}
		}

		st.lastAnalogValue = analog;
		st.prevRawTrue = rawTrue ? 1u : 0u;
		st.lastEvalTrue = finalTrue ? 1u : 0u;
		return finalTrue;
	}

	void evaluateRule( uint32_t ruleIdx, float dtSec, const TriggerEvalContext& ctx ) {
		const RuleStorage& rule = rules_[ruleIdx];
		RuleRuntimeState& st = ruleStates_[ruleIdx];
		st.firedThisStep = 0u;
		st.skippedInactivePhase = 0u;

		if ( rule.enabled == 0u )
			return;
		if ( !isPhaseActive( rule.scopePhaseId ) ) {
			st.skippedInactivePhase = 1u;
			return;
		}

		if ( st.cooldownRemainingSec > 0.0f )
			st.cooldownRemainingSec = std::max( 0.0f, st.cooldownRemainingSec - dtSec );

		// Rearm check (can unlatch and optionally reset fireCount)
		if ( rule.rearmCondIdx != kInvalidIndex ) {
			const bool rearmNow = evaluateSingleCondition( rule.rearmCondIdx, dtSec, ctx );
			if ( rearmNow ) {
				st.latched = 0u;
				st.cooldownRemainingSec = 0.0f;
				st.debounceAccumSec = 0.0f;
				st.seqProgress = 0u;
				st.seqStepElapsedSec = 0.0f;
				if ( rule.rearmResetsFireCount != 0u )
					st.fireCount = 0u;
			}
		}

		if ( rule.maxFireCount > 0u && st.fireCount >= rule.maxFireCount )
			return;

		bool combinedTrue = false;
		if ( rule.condCount > 0u ) {
			switch ( rule.combinator ) {
				case TriggerCombinator::AllOf: {
					combinedTrue = true;
					for ( uint32_t i = 0u; i < rule.condCount; ++i ) {
						if ( !evaluateSingleCondition( rule.condOffset + i, dtSec, ctx ) )
							combinedTrue = false;
					}
					break;
				}
				case TriggerCombinator::AnyOf: {
					combinedTrue = false;
					for ( uint32_t i = 0u; i < rule.condCount; ++i ) {
						if ( evaluateSingleCondition( rule.condOffset + i, dtSec, ctx ) )
							combinedTrue = true;
					}
					break;
				}
				case TriggerCombinator::NoneOf: {
					combinedTrue = true;
					for ( uint32_t i = 0u; i < rule.condCount; ++i ) {
						if ( evaluateSingleCondition( rule.condOffset + i, dtSec, ctx ) )
							combinedTrue = false;
					}
					break;
				}
				case TriggerCombinator::AtLeastKOfN: {
					uint32_t hits = 0u;
					for ( uint32_t i = 0u; i < rule.condCount; ++i ) {
						if ( evaluateSingleCondition( rule.condOffset + i, dtSec, ctx ) )
							++hits;
					}
					combinedTrue = ( hits >= rule.minK );
					break;
				}
				case TriggerCombinator::OrderedSequence: {
					// Advance gap clock if mid-sequence
					if ( st.seqProgress > 0u ) {
						st.seqStepElapsedSec += dtSec;
						if ( st.seqStepElapsedSec > rule.maxGapSec ) {
							st.seqProgress = 0u;
							st.seqStepElapsedSec = 0.0f;
						}
					}
					// Evaluate all conditions so spatial/timer state stays fresh,
					// then advance AT MOST ONE step per tick enforcing strict temporal A->B order.
					const uint32_t expectedStep = st.seqProgress;
					bool expectedMatched = false;
					for ( uint32_t i = 0u; i < rule.condCount; ++i ) {
						const bool res = evaluateSingleCondition( rule.condOffset + i, dtSec, ctx );
						if ( i == expectedStep && res )
							expectedMatched = true;
					}
					if ( expectedMatched ) {
						st.seqProgress += 1u;
						st.seqStepElapsedSec = 0.0f;
						if ( st.seqProgress >= rule.condCount ) {
							combinedTrue = true;
							st.seqProgress = 0u;
							st.seqStepElapsedSec = 0.0f;
						}
					}
					break;
				}
			}
		}

		// Latch semantics: when latched without explicit rearm condition, auto-unlatch once false
		if ( st.latched != 0u ) {
			if ( !combinedTrue && rule.rearmCondIdx == kInvalidIndex )
				st.latched = 0u;
			st.debounceAccumSec = 0.0f;
			return;
		}

		if ( !combinedTrue ) {
			st.debounceAccumSec = 0.0f;
			return;
		}

		if ( st.cooldownRemainingSec > 0.0f ) {
			st.debounceAccumSec = 0.0f;
			return;
		}

		if ( rule.debounceSec > 0.0f ) {
			st.debounceAccumSec += dtSec;
			if ( st.debounceAccumSec < rule.debounceSec )
				return;
		}

		// Rule fires!
		st.firedThisStep = 1u;
		st.fireCount += 1u;
		st.debounceAccumSec = 0.0f;
		st.cooldownRemainingSec = rule.cooldownSec;
		if ( rule.latchState != 0u )
			st.latched = 1u;
	}

	uint32_t appendCondition( const TriggerCondition& cond ) {
		const uint32_t idx = static_cast<uint32_t>( conditions_.size() );
		conditions_.push_back( cond );
		ConditionRuntimeState cst{};
		if ( isSpatialOccupancyKind( cond.kind ) ) {
			cst.occOffset = static_cast<uint32_t>( spatialOccLists_.size() );
			spatialOccLists_.emplace_back();
			spatialOccLists_.back().reserve( spatialSlotsPerCondition_ );
			cst.occCap = static_cast<uint32_t>( spatialOccLists_.back().capacity() );
		}
		condStates_.push_back( cst );
		return idx;
	}

public:
	explicit TriggerWorld( const UniversalTriggerSystemConfig& cfg = {} ) { configure( cfg ); }

	void configure( const UniversalTriggerSystemConfig& cfg ) {
		cfg_ = cfg;
		rules_.reserve( cfg_.maxTriggers );
		ruleNames_.reserve( cfg_.maxTriggers );
		ruleStates_.reserve( cfg_.maxTriggers );
		conditions_.reserve( cfg_.maxConditions );
		condStates_.reserve( cfg_.maxConditions );
		actions_.reserve( cfg_.maxActions );
		spatialOccLists_.reserve( cfg_.maxConditions );
		sortedRuleOrder_.reserve( cfg_.maxTriggers );
		phases_.reserve( cfg_.maxPhases );
		phaseActions_.reserve( cfg_.maxPhases * 4u );
		blackboard_.reserve( cfg_.maxBlackboardEntries );
		countdowns_.reserve( 64u );
		pendingSignals_.reserve( cfg_.maxActiveSignals );
		trace_.reserve( cfg_.maxTraceEvents );
		trace_.setEnabled( cfg_.enableTraceRecording );
		spatialSlotsPerCondition_ = std::max<uint32_t>(
			16u, std::min<uint32_t>( cfg_.maxSpatialEntities,
									 cfg_.maxVolumeOccupancyPairs / std::max( 1u, cfg_.maxTriggers ) ) );
		ensureBuiltinPhases();
	}

	[[nodiscard]] const UniversalTriggerSystemConfig& config() const noexcept { return cfg_; }

	// Statechart management
	void registerPhase( EncounterPhaseId phase, EncounterPhaseId parent = EncounterPhaseId::Any,
						std::string_view name = {}, std::span<const TriggerAction> onEnter = {},
						std::span<const TriggerAction> onExit = {} ) {
		registerPhaseId( toPhaseU32( phase ), toPhaseU32( parent ),
						 name.empty() ? phaseDefaultName( toPhaseU32( phase ) ) : name, onEnter, onExit );
	}

	void registerPhaseId( uint32_t phaseId, uint32_t parentPhaseId, std::string_view name,
						  std::span<const TriggerAction> onEnter = {},
						  std::span<const TriggerAction> onExit = {} ) {
		PhaseDefinition* existing = nullptr;
		for ( auto& p : phases_ ) {
			if ( p.phaseId == phaseId ) {
				existing = &p;
				break;
			}
		}
		PhaseDefinition def{};
		def.phaseId = phaseId;
		def.parentPhaseId = parentPhaseId;
		def.name = std::string( name.empty() ? phaseDefaultName( phaseId ) : name );
		if ( !onEnter.empty() ) {
			def.enterActionOffset = static_cast<uint32_t>( phaseActions_.size() );
			def.enterActionCount = static_cast<uint32_t>( onEnter.size() );
			for ( const auto& a : onEnter )
				phaseActions_.push_back( a );
		}
		if ( !onExit.empty() ) {
			def.exitActionOffset = static_cast<uint32_t>( phaseActions_.size() );
			def.exitActionCount = static_cast<uint32_t>( onExit.size() );
			for ( const auto& a : onExit )
				phaseActions_.push_back( a );
		}
		if ( existing )
			*existing = std::move( def );
		else
			phases_.push_back( std::move( def ) );
	}

	void setInitialPhase( EncounterPhaseId phase ) noexcept { setInitialPhaseId( toPhaseU32( phase ) ); }
	void setInitialPhaseId( uint32_t phaseId ) noexcept {
		initialPhaseId_ = phaseId;
		currentPhaseId_ = phaseId;
	}

	[[nodiscard]] uint32_t currentPhaseId() const noexcept { return currentPhaseId_; }
	[[nodiscard]] EncounterPhaseId currentPhase() const noexcept {
		return static_cast<EncounterPhaseId>( currentPhaseId_ );
	}
	[[nodiscard]] uint32_t initialPhaseId() const noexcept { return initialPhaseId_; }

	void transitionPhase( uint32_t newPhaseId, FiredActionBuffer* outPhaseActions = nullptr ) noexcept {
		if ( newPhaseId == currentPhaseId_ )
			return;
		if ( outPhaseActions ) {
			if ( const auto* oldDef = findPhaseDef( currentPhaseId_ ) ) {
				for ( uint32_t i = 0u; i < oldDef->exitActionCount; ++i ) {
					(void)outPhaseActions->push( FiredActionRecord{
						uint64_t( currentPhaseId_ ),
						kInvalidIndex,
						100000,
						phaseActions_[oldDef->exitActionOffset + i],
					} );
				}
			}
		}
		currentPhaseId_ = newPhaseId;
		if ( trace_.enabled() ) {
			trace_.record( ChoreographyTraceEntry{
				simTimeSec_,
				0.0f,
				uint64_t( newPhaseId ),
				newPhaseId,
				0u,
				0u,
				TraceEventKind::PhaseTransition,
				0u,
				static_cast<uint8_t>( TriggerActionKind::TransitionPhase ),
				1u,
			} );
		}
		if ( outPhaseActions ) {
			if ( const auto* newDef = findPhaseDef( newPhaseId ) ) {
				for ( uint32_t i = 0u; i < newDef->enterActionCount; ++i ) {
					(void)outPhaseActions->push( FiredActionRecord{
						uint64_t( newPhaseId ),
						kInvalidIndex,
						100000,
						phaseActions_[newDef->enterActionOffset + i],
					} );
				}
			}
		}
	}

	// Rule authoring (supports unbounded upward growth when autoGrowCapacity = true)
	uint32_t addTrigger( const TriggerRuleDesc& desc ) {
		if ( !cfg_.autoGrowCapacity && rules_.size() >= cfg_.maxTriggers )
			return kInvalidIndex;
		const uint32_t ruleIdx = static_cast<uint32_t>( rules_.size() );
		RuleStorage st{};
		st.ruleHash = desc.ruleHash != 0ull ? desc.ruleHash : hashId( desc.name );
		st.scopePhaseId = desc.scopePhaseId;
		st.combinator = desc.combinator;
		st.minK = std::max( 1u, desc.minK );
		st.maxGapSec = desc.maxGapSec > 0.0f ? desc.maxGapSec : cfg_.defaultSequenceMaxGapSec;
		st.debounceSec = desc.debounceSec;
		st.cooldownSec = desc.cooldownSec;
		st.maxFireCount = desc.maxFireCount;
		st.priority = desc.priority;
		st.latchState = desc.latchState ? 1u : 0u;
		st.rearmResetsFireCount = desc.rearmResetsFireCount ? 1u : 0u;
		st.enabled = desc.enabled ? 1u : 0u;

		st.condOffset = static_cast<uint32_t>( conditions_.size() );
		st.condCount = static_cast<uint32_t>( desc.conditions.size() );
		for ( const auto& c : desc.conditions )
			(void)appendCondition( c );

		if ( desc.hasRearmCondition )
			st.rearmCondIdx = appendCondition( desc.rearmCondition );

		st.actionOffset = static_cast<uint32_t>( actions_.size() );
		st.actionCount = static_cast<uint32_t>( desc.actions.size() );
		for ( const auto& a : desc.actions )
			actions_.push_back( a );

		rules_.push_back( st );
		ruleNames_.push_back( desc.name.empty() ? ( "Rule_" + std::to_string( ruleIdx ) ) : desc.name );
		ruleStates_.push_back( RuleRuntimeState{} );
		orderDirty_ = true;
		return ruleIdx;
	}

	bool setRuleEnabledByHash( uint64_t ruleHash, bool en ) noexcept {
		for ( auto& r : rules_ ) {
			if ( r.ruleHash == ruleHash ) {
				r.enabled = en ? 1u : 0u;
				return true;
			}
		}
		return false;
	}

	// Blackboard & Countdowns (zero-alloc after initial registration)
	void setBlackboardFloat( uint64_t keyHash, float val, bool additive = false ) {
		for ( auto& slot : blackboard_ ) {
			if ( slot.keyHash == keyHash ) {
				slot.value = additive ? ( slot.value + val ) : val;
				return;
			}
		}
		if ( blackboard_.size() < blackboard_.capacity() || cfg_.autoGrowCapacity )
			blackboard_.push_back( BlackboardSlot{ keyHash, val } );
	}
	void setBlackboardFloat( std::string_view key, float val, bool additive = false ) {
		setBlackboardFloat( hashId( key ), val, additive );
	}
	[[nodiscard]] float getBlackboardFloat( uint64_t keyHash, float fallback = 0.0f ) const noexcept {
		for ( const auto& slot : blackboard_ ) {
			if ( slot.keyHash == keyHash )
				return slot.value;
		}
		return fallback;
	}
	[[nodiscard]] float getBlackboardFloat( std::string_view key, float fallback = 0.0f ) const noexcept {
		return getBlackboardFloat( hashId( key ), fallback );
	}

	void startCountdown( std::string_view name, float durationSec ) {
		const uint64_t h = hashId( name );
		for ( auto& cd : countdowns_ ) {
			if ( cd.nameHash == h ) {
				cd.remainingSec = std::max( 0.0f, durationSec );
				cd.active = 1u;
				cd.elapsedPulse = 0u;
				return;
			}
		}
		countdowns_.push_back( CountdownSlot{ h, std::max( 0.0f, durationSec ), 1u, 0u, {} } );
	}

	void pushSignal( uint64_t signalHash ) {
		if ( signalHash == 0ull )
			return;
		for ( uint64_t s : pendingSignals_ ) {
			if ( s == signalHash )
				return;
		}
		if ( pendingSignals_.size() < pendingSignals_.capacity() || cfg_.autoGrowCapacity )
			pendingSignals_.push_back( signalHash );
	}
	void pushSignal( std::string_view signalName ) { pushSignal( hashId( signalName ) ); }
	void clearPendingSignals() noexcept { pendingSignals_.clear(); }

	// Prepare internal sorted order and per-condition spatial occupancy reservations prior to steady-state
	// ticks.
	void prepareForExecution() {
		rebuildRuleOrderIfNeeded();
		if ( !spatialOccLists_.empty() ) {
			const uint32_t perCondCap = std::max<uint32_t>(
				spatialSlotsPerCondition_,
				std::min<uint32_t>( cfg_.maxSpatialEntities,
									cfg_.maxVolumeOccupancyPairs /
										static_cast<uint32_t>( spatialOccLists_.size() ) ) );
			for ( auto& occ : spatialOccLists_ ) {
				if ( occ.capacity() < perCondCap )
					occ.reserve( perCondCap );
			}
			for ( size_t ci = 0u; ci < conditions_.size(); ++ci ) {
				if ( isSpatialOccupancyKind( conditions_[ci].kind ) ) {
					condStates_[ci].occCap =
						static_cast<uint32_t>( spatialOccLists_[condStates_[ci].occOffset].capacity() );
				}
			}
		}
	}

	// Zero-Allocation Deterministic Step (1T == 18T Bit-Exact!)
	void step( float dtSec, const TriggerEvalContext& ctx, FiredActionBuffer& outFiredActions,
			   uint32_t requestedThreads = 1u ) {
		outFiredActions.clear();
		if ( orderDirty_ )
			rebuildRuleOrderIfNeeded();

		simTimeSec_ += dtSec;

		// Advance active countdowns
		if ( dtSec > 0.0f ) {
			for ( auto& cd : countdowns_ ) {
				cd.elapsedPulse = 0u;
				if ( cd.active != 0u ) {
					cd.remainingSec -= dtSec;
					if ( cd.remainingSec <= 0.0f ) {
						cd.remainingSec = 0.0f;
						cd.active = 0u;
						cd.elapsedPulse = 1u;
					}
				}
			}
		}

		const size_t nRules = rules_.size();
		if ( nRules == 0u ) {
			pendingSignals_.clear();
			return;
		}

		if ( requestedThreads != 1u && nRules >= cfg_.parallelMinTriggers ) {
			engine::core::allCoreTeam().parallelForDeterministic(
				nRules, [&]( size_t i ) { evaluateRule( static_cast<uint32_t>( i ), dtSec, ctx ); },
				requestedThreads );
		} else {
			for ( size_t i = 0u; i < nRules; ++i )
				evaluateRule( static_cast<uint32_t>( i ), dtSec, ctx );
		}

		// Deterministic reduction in (priority DESC, ruleIndex ASC) order
		const bool doTrace = trace_.enabled();
		for ( uint32_t ruleIdx : sortedRuleOrder_ ) {
			const RuleStorage& rule = rules_[ruleIdx];
			const RuleRuntimeState& st = ruleStates_[ruleIdx];
			if ( st.skippedInactivePhase != 0u ) {
				++skippedInactivePhaseEvals_;
				continue;
			}
			if ( rule.enabled != 0u )
				++evaluatedRuleCount_;

			if ( doTrace && rule.enabled != 0u ) {
				for ( uint32_t c = 0u; c < rule.condCount; ++c ) {
					const uint32_t ci = rule.condOffset + c;
					const auto& cst = condStates_[ci];
					if ( cst.hysteresisChanged != 0u ) {
						trace_.record( ChoreographyTraceEntry{
							simTimeSec_,
							cst.lastAnalogValue,
							rule.ruleHash,
							currentPhaseId_,
							ci,
							conditions_[ci].actorId,
							cst.hysteresisChanged == 1u ? TraceEventKind::HysteresisRise
														: TraceEventKind::HysteresisFall,
							static_cast<uint8_t>( conditions_[ci].kind ),
							0u,
							cst.hysteresisLatched,
						} );
					}
				}
			}

			if ( st.firedThisStep == 0u )
				continue;

			if ( doTrace ) {
				trace_.record( ChoreographyTraceEntry{
					simTimeSec_,
					1.0f,
					rule.ruleHash,
					currentPhaseId_,
					ruleIdx,
					0u,
					TraceEventKind::RuleFired,
					0u,
					0u,
					1u,
				} );
			}

			for ( uint32_t a = 0u; a < rule.actionCount; ++a ) {
				const TriggerAction& act = actions_[rule.actionOffset + a];
				if ( act.kind == TriggerActionKind::EnableOrDisableTrigger ) {
					(void)setRuleEnabledByHash( act.targetHash, act.paramInt0 != 0 );
				} else if ( act.kind == TriggerActionKind::SetBlackboardFloat ) {
					setBlackboardFloat( act.targetHash, act.paramFloat0, act.paramInt0 != 0 );
				} else if ( act.kind == TriggerActionKind::TransitionPhase ) {
					transitionPhase( act.paramUint0, &outFiredActions );
				}
				(void)outFiredActions.push( FiredActionRecord{ rule.ruleHash, ruleIdx, rule.priority, act } );
				if ( doTrace ) {
					trace_.record( ChoreographyTraceEntry{
						simTimeSec_,
						act.paramFloat0,
						rule.ruleHash,
						currentPhaseId_,
						a,
						act.targetActorId,
						TraceEventKind::ActionExecuted,
						0u,
						static_cast<uint8_t>( act.kind ),
						1u,
					} );
				}
			}
		}

		pendingSignals_.clear();
	}

	// Telemetry & Inspection Accessors
	[[nodiscard]] size_t ruleCount() const noexcept { return rules_.size(); }
	[[nodiscard]] size_t conditionCount() const noexcept { return conditions_.size(); }
	[[nodiscard]] size_t actionCount() const noexcept { return actions_.size(); }
	[[nodiscard]] const std::vector<RuleStorage>& rules() const noexcept { return rules_; }
	[[nodiscard]] const std::vector<std::string>& ruleNames() const noexcept { return ruleNames_; }
	[[nodiscard]] const std::vector<RuleRuntimeState>& ruleStates() const noexcept { return ruleStates_; }
	[[nodiscard]] const std::vector<TriggerCondition>& conditions() const noexcept { return conditions_; }
	[[nodiscard]] const std::vector<ConditionRuntimeState>& conditionStates() const noexcept {
		return condStates_;
	}
	[[nodiscard]] const std::vector<TriggerAction>& actions() const noexcept { return actions_; }
	[[nodiscard]] const std::vector<PhaseDefinition>& phases() const noexcept { return phases_; }
	[[nodiscard]] uint64_t skippedInactivePhaseEvals() const noexcept { return skippedInactivePhaseEvals_; }
	[[nodiscard]] uint64_t evaluatedRuleCount() const noexcept { return evaluatedRuleCount_; }
	[[nodiscard]] ChoreographyTraceRecorder& trace() noexcept { return trace_; }
	[[nodiscard]] const ChoreographyTraceRecorder& trace() const noexcept { return trace_; }

	// Cold-path Mermaid stateDiagram-v2 Exporter (Phase Statechart)
	[[nodiscard]] std::string exportMermaidStateDiagram() const {
		std::ostringstream oss;
		oss << "stateDiagram-v2\n";
		const PhaseDefinition* initDef = findPhaseDef( initialPhaseId_ );
		oss << "    [*] --> "
			<< ( initDef ? initDef->name : std::string( phaseDefaultName( initialPhaseId_ ) ) ) << "\n";
		for ( size_t r = 0u; r < rules_.size(); ++r ) {
			const auto& rule = rules_[r];
			const std::string& rName = ruleNames_[r];
			const PhaseDefinition* fromDef = findPhaseDef( rule.scopePhaseId );
			const std::string fromName =
				rule.scopePhaseId == toPhaseU32( EncounterPhaseId::Any )
					? std::string( "Any" )
					: ( fromDef ? fromDef->name : std::string( phaseDefaultName( rule.scopePhaseId ) ) );
			for ( uint32_t a = 0u; a < rule.actionCount; ++a ) {
				const auto& act = actions_[rule.actionOffset + a];
				if ( act.kind == TriggerActionKind::TransitionPhase ) {
					const PhaseDefinition* toDef = findPhaseDef( act.paramUint0 );
					const std::string toName =
						toDef ? toDef->name : std::string( phaseDefaultName( act.paramUint0 ) );
					oss << "    " << fromName << " --> " << toName << " : " << rName << "\n";
				}
			}
		}
		return oss.str();
	}

	// Cold-path Mermaid flowchart TD Exporter (Trigger -> Action Causal Graph)
	[[nodiscard]] std::string exportMermaidFlowchart() const {
		std::ostringstream oss;
		oss << "flowchart TD\n";
		for ( size_t r = 0u; r < rules_.size(); ++r ) {
			const auto& rule = rules_[r];
			oss << "    R" << r << "[\"" << ruleNames_[r] << " (prio=" << rule.priority << ")\"]\n";
			for ( uint32_t a = 0u; a < rule.actionCount; ++a ) {
				const auto& act = actions_[rule.actionOffset + a];
				oss << "    R" << r << " --> A" << r << "_" << a
					<< "[\"Action kind=" << static_cast<uint32_t>( act.kind ) << "\"]\n";
			}
		}
		return oss.str();
	}

	// Cold-path Graphviz DOT Exporter
	[[nodiscard]] std::string exportDotGraph() const {
		std::ostringstream oss;
		oss << "digraph EncounterTriggers {\n";
		for ( size_t r = 0u; r < rules_.size(); ++r ) {
			const auto& rule = rules_[r];
			oss << "  \"R" << r << "\" [label=\"" << ruleNames_[r] << "\"];\n";
			for ( uint32_t a = 0u; a < rule.actionCount; ++a ) {
				const auto& act = actions_[rule.actionOffset + a];
				if ( act.kind == TriggerActionKind::FireScriptedSignal ) {
					oss << "  \"R" << r << "\" -> \"SIG_" << act.targetHash << "\" [label=\"emits\"];\n";
				} else if ( act.kind == TriggerActionKind::TransitionPhase ) {
					oss << "  \"R" << r << "\" -> \"PHASE_" << act.paramUint0 << "\" [label=\"phase\"];\n";
				}
			}
		}
		oss << "}\n";
		return oss.str();
	}
};

} // namespace engine::ai::choreography
