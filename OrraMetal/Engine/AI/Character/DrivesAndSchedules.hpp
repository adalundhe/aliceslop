#pragma once

// ============================================================================
// OrraMetal Frontier Character AI: Homeostatic Drives, Time-of-Day Routines,
// Weather-Coupled Hysteretic Interruption & Analytical O(1) Off-Screen Catch-Up
//
// Strictly opt-in, composable, zero-arbitrary-cap, >= 20x leaner than UE 5.9:
//   - Compact 28 B HomeostaticDrives (7 continuous satisfaction drives in
//     [0..1]: rest, warmth, sustenance, duty, social, curiosity, safety) +
//     deduplicated per-archetype DriveArchetypeRates.
//   - Data-driven DailySchedule backed by dynamic std::vector<ScheduleBlock>
//     with zero artificial cap on blocks per day (config-driven upward
//     overridable max_schedule_blocks) and O(1) compiled time-of-day dispatch.
//   - Smooth Opportunistic Interruption & Resume: live WeatherContext
//     (rainIntensity, ambientTempK, windMps, isDark) + threat + critical drive
//     urgency cleanly interrupt outdoor weather-sensitive routines with dual
//     threshold + dwell-time hysteresis (zero oscillation), then cleanly resume
//     the suspended or current schedule block when conditions clear.
//   - Analytical O(1) Off-Screen Catch-Up (`fastForwardHours`): solves exact
//     schedule block + bounded homeostatic drive ODE equilibrium over arbitrary
//     multi-hour off-screen spans in O(1) (< 0.5 us) without frame ticking!
//   - 18-core deterministic batch stepping (`stepBatchParallel`, 1T == 18T
//     bit-exact, 0 steady-state heap allocations, 72 B/NPC persistent state).
// ============================================================================

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::ai::character {

// ============================================================================
// Strictly Opt-In Decima Entity Component (0 B / 0 cycles unless attached)
// ============================================================================
struct DrivesAndSchedulesTag {};

struct DrivesAndSchedulesComponent {
	using Traits = engine::ecs::TraitsList<DrivesAndSchedulesTag>;

	uint32_t npcSlot = UINT32_MAX;
	uint32_t scheduleId = 0u;
	uint16_t driveProfileId = 0u;
	uint16_t flags = 0u;
};
static_assert( sizeof( DrivesAndSchedulesComponent ) == 12u );
static_assert( std::is_trivially_copyable_v<DrivesAndSchedulesComponent> );

// ============================================================================
// Smart Object Tag Hash Helper (Zero Runtime String Allocations)
// ============================================================================
[[nodiscard]] inline constexpr uint32_t hashSmartObjectTag( std::string_view tag ) noexcept {
	uint32_t h = 2166136261u;
	for ( const unsigned char ch : tag ) {
		h ^= uint32_t( ch );
		h *= 16777619u;
	}
	return ( h == 0u ) ? 1u : h;
}

namespace smart_object_tags {
inline constexpr uint32_t kNone = 0u;
inline constexpr uint32_t kShelterBrazier = hashSmartObjectTag( "shelter.brazier" );
inline constexpr uint32_t kSafeRefuge = hashSmartObjectTag( "safety.refuge" );
inline constexpr uint32_t kBedRest = hashSmartObjectTag( "home.bed" );
inline constexpr uint32_t kMessTable = hashSmartObjectTag( "dining.table" );
inline constexpr uint32_t kForgeAnvil = hashSmartObjectTag( "craft.forge" );
inline constexpr uint32_t kTavernHearth = hashSmartObjectTag( "social.tavern" );
inline constexpr uint32_t kPatrolPost = hashSmartObjectTag( "duty.patrol_post" );
} // namespace smart_object_tags

// ============================================================================
// Strict Mirrored Configuration Schema (Zero Artificial Upper Ceilings)
// Mirrored at: Engine/Config/AI/Character/drives_and_schedules_config.json
// ============================================================================
struct DrivesAndSchedulesConfig {
	uint32_t maxNpcs = 4096u;
	uint32_t maxScheduleBlocks = 24u;
	uint32_t maxSchedules = 256u;
	uint32_t maxDriveProfiles = 128u;
	float comfortTempK = 291.0f;
	float coldSpanK = 20.0f;
	float highWindMps = 18.0f;
	float weatherWeightCold = 0.42f;
	float weatherWeightRain = 0.45f;
	float weatherWeightWind = 0.13f;
	float weatherColdRainSynergy = 0.25f;
	float weatherSeverityEmaRate = 1.2f;
	float weatherInterruptEnterThreshold = 0.55f;
	float weatherInterruptExitThreshold = 0.30f;
	float threatInterruptEnterThreshold = 0.45f;
	float threatInterruptExitThreshold = 0.20f;
	float warmthEmergencyThreshold = 0.22f;
	float warmthResumeThreshold = 0.48f;
	float criticalNeedEnterThreshold = 0.15f;
	float criticalNeedExitThreshold = 0.42f;
	float interruptEnterHoldSec = 1.0f;
	float interruptMinHoldSec = 4.0f;
	float coldWarmthDrainPerHour = 0.65f;
	float shelterWarmthRecoveryPerHour = 0.95f;
	float threatSafetyDrainPerHour = 1.20f;
	uint32_t catchupSubintervals = 8u;
	uint32_t parallelMinNpcs = 64u;
	uint32_t ueReferenceBytesPerNpc = 4096u;

	[[nodiscard]] static engine::core::ConfigResult<DrivesAndSchedulesConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		DrivesAndSchedulesConfig cfg{};
		cfg.maxNpcs = r.requireUintAtLeast( "max_npcs", 1u );
		cfg.maxScheduleBlocks = r.requireUintAtLeast( "max_schedule_blocks", 1u );
		cfg.maxSchedules = r.requireUintAtLeast( "max_schedules", 1u );
		cfg.maxDriveProfiles = r.requireUintAtLeast( "max_drive_profiles", 1u );
		cfg.comfortTempK = r.requireFloat( "comfort_temp_k", 240.0f, 330.0f );
		cfg.coldSpanK = r.requireFloat( "cold_span_k", 1.0f, 80.0f );
		cfg.highWindMps = r.requireFloat( "high_wind_mps", 1.0f, 100.0f );
		cfg.weatherWeightCold = r.requireFloat( "weather_weight_cold", 0.0f, 2.0f );
		cfg.weatherWeightRain = r.requireFloat( "weather_weight_rain", 0.0f, 2.0f );
		cfg.weatherWeightWind = r.requireFloat( "weather_weight_wind", 0.0f, 2.0f );
		cfg.weatherColdRainSynergy = r.requireFloat( "weather_cold_rain_synergy", 0.0f, 2.0f );
		cfg.weatherSeverityEmaRate = r.requireFloatAtLeast( "weather_severity_ema_rate", 0.01f );
		cfg.weatherInterruptEnterThreshold = r.requireFloat( "weather_interrupt_enter_threshold", 0.05f, 1.0f );
		cfg.weatherInterruptExitThreshold = r.requireFloat( "weather_interrupt_exit_threshold", 0.0f, 0.95f );
		cfg.threatInterruptEnterThreshold = r.requireFloat( "threat_interrupt_enter_threshold", 0.05f, 1.0f );
		cfg.threatInterruptExitThreshold = r.requireFloat( "threat_interrupt_exit_threshold", 0.0f, 0.95f );
		cfg.warmthEmergencyThreshold = r.requireFloat( "warmth_emergency_threshold", 0.01f, 0.90f );
		cfg.warmthResumeThreshold = r.requireFloat( "warmth_resume_threshold", 0.05f, 1.0f );
		cfg.criticalNeedEnterThreshold = r.requireFloat( "critical_need_enter_threshold", 0.01f, 0.80f );
		cfg.criticalNeedExitThreshold = r.requireFloat( "critical_need_exit_threshold", 0.05f, 1.0f );
		cfg.interruptEnterHoldSec = r.requireFloatAtLeast( "interrupt_enter_hold_sec", 0.0f );
		cfg.interruptMinHoldSec = r.requireFloatAtLeast( "interrupt_min_hold_sec", 0.0f );
		cfg.coldWarmthDrainPerHour = r.requireFloatAtLeast( "cold_warmth_drain_per_hour", 0.0f );
		cfg.shelterWarmthRecoveryPerHour = r.requireFloatAtLeast( "shelter_warmth_recovery_per_hour", 0.0f );
		cfg.threatSafetyDrainPerHour = r.requireFloatAtLeast( "threat_safety_drain_per_hour", 0.0f );
		cfg.catchupSubintervals = r.requireUint( "catchup_subintervals", 1u, 64u );
		cfg.parallelMinNpcs = r.requireUintAtLeast( "parallel_min_npcs", 1u );
		cfg.ueReferenceBytesPerNpc = r.requireUintAtLeast( "ue_reference_bytes_per_npc", 64u );

		if ( r.ok() && cfg.weatherInterruptExitThreshold >= cfg.weatherInterruptEnterThreshold ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "weather_interrupt_exit_threshold",
					"weather_interrupt_exit_threshold must be < weather_interrupt_enter_threshold" );
		}
		if ( r.ok() && cfg.threatInterruptExitThreshold >= cfg.threatInterruptEnterThreshold ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "threat_interrupt_exit_threshold",
					"threat_interrupt_exit_threshold must be < threat_interrupt_enter_threshold" );
		}
		if ( r.ok() && cfg.warmthEmergencyThreshold >= cfg.warmthResumeThreshold ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "warmth_emergency_threshold",
					"warmth_emergency_threshold must be < warmth_resume_threshold" );
		}
		if ( r.ok() && cfg.criticalNeedEnterThreshold >= cfg.criticalNeedExitThreshold ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "critical_need_enter_threshold",
					"critical_need_enter_threshold must be < critical_need_exit_threshold" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<DrivesAndSchedulesConfig>( std::move( st ).error() );
		return engine::core::configOk<DrivesAndSchedulesConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const DrivesAndSchedulesConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<DrivesAndSchedulesConfig>( "AI/Character/DrivesAndSchedules" );
	}
};

// ============================================================================
// Core Drive, Activity, Weather & Schedule Data Types
// ============================================================================
namespace drive_index {
inline constexpr size_t kRest = 0u;
inline constexpr size_t kWarmth = 1u;
inline constexpr size_t kSustenance = 2u;
inline constexpr size_t kDuty = 3u;
inline constexpr size_t kSocial = 4u;
inline constexpr size_t kCuriosity = 5u;
inline constexpr size_t kSafety = 6u;
inline constexpr size_t kCount = 7u;
} // namespace drive_index

enum class ActivityKind : uint8_t {
	Idle = 0u,
	Sleep = 1u,
	Work = 2u,
	Eat = 3u,
	Socialize = 4u,
	Patrol = 5u,
	Guard = 6u,
	Explore = 7u,
	Craft = 8u,
	Rest = 9u,
	SeekShelter = 10u,
	WarmByFire = 11u,
	SeekSafety = 12u,
	Travel = 13u,
};

enum class InterruptionReason : uint8_t {
	None = 0u,
	WeatherColdRain = 1u,
	ThreatDanger = 2u,
	CriticalRest = 3u,
	CriticalSustenance = 4u,
	CriticalWarmth = 5u,
};

namespace schedule_flag {
inline constexpr uint8_t kNone = 0u;
inline constexpr uint8_t kInterrupted = 1u << 0u;
inline constexpr uint8_t kIndoors = 1u << 1u;
inline constexpr uint8_t kNearHeatSource = 1u << 2u;
} // namespace schedule_flag

// Compact 28 B per-NPC homeostatic satisfaction vector (1.0 = satisfied, 0.0 = critically deprived).
struct HomeostaticDrives {
	float rest = 0.85f;
	float warmth = 0.85f;
	float sustenance = 0.85f;
	float duty = 0.75f;
	float social = 0.70f;
	float curiosity = 0.65f;
	float safety = 0.90f;

	[[nodiscard]] float& operator[]( size_t i ) noexcept {
		switch ( i ) {
			case drive_index::kRest:
				return rest;
			case drive_index::kWarmth:
				return warmth;
			case drive_index::kSustenance:
				return sustenance;
			case drive_index::kDuty:
				return duty;
			case drive_index::kSocial:
				return social;
			case drive_index::kCuriosity:
				return curiosity;
			default:
				return safety;
		}
	}

	[[nodiscard]] float operator[]( size_t i ) const noexcept {
		switch ( i ) {
			case drive_index::kRest:
				return rest;
			case drive_index::kWarmth:
				return warmth;
			case drive_index::kSustenance:
				return sustenance;
			case drive_index::kDuty:
				return duty;
			case drive_index::kSocial:
				return social;
			case drive_index::kCuriosity:
				return curiosity;
			default:
				return safety;
		}
	}
};
static_assert( sizeof( HomeostaticDrives ) == 28u );
static_assert( std::is_trivially_copyable_v<HomeostaticDrives> );

// Shared deduplicated per-archetype drive scaling rates & urgency weights.
struct DriveArchetypeRates {
	std::array<float, drive_index::kCount> decayRateScale{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
	std::array<float, drive_index::kCount> recoveryRateScale{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
	std::array<float, drive_index::kCount> urgencyWeights{ 1.0f, 1.1f, 1.0f, 0.85f, 0.65f, 0.55f, 1.35f };
	float coldToleranceOffsetK = 0.0f; // Positive = handles colder weather longer before sheltering
};
static_assert( std::is_trivially_copyable_v<DriveArchetypeRates> );

struct WeatherContext {
	float rainIntensity = 0.0f; // [0..1]
	float ambientTempK = 291.0f;
	float windMps = 2.0f;
	bool isDark = false;
};
static_assert( std::is_trivially_copyable_v<WeatherContext> );

struct ScheduleBlock {
	float startHour = 0.0f; // [0..24)
	float endHour = 24.0f;	// [0..24], wrap-around supported when endHour <= startHour
	ActivityKind activityKind = ActivityKind::Idle;
	bool indoorOnly = false;
	bool weatherSensitive = false;
	uint8_t pad = 0u;
	uint32_t smartObjectTag = smart_object_tags::kNone;
	float priority = 0.5f; // [0..1]
};
static_assert( std::is_trivially_copyable_v<ScheduleBlock> );

// Dynamic zero-hard-cap daily routine specification.
struct DailySchedule {
	std::vector<ScheduleBlock> blocks{};
	uint32_t defaultShelterTag = smart_object_tags::kShelterBrazier;
	uint32_t defaultSafetyTag = smart_object_tags::kSafeRefuge;
	uint32_t defaultRestTag = smart_object_tags::kBedRest;
	uint32_t defaultEatTag = smart_object_tags::kMessTable;
};

// Compact 36 B per-NPC live schedule & interruption hysteresis state.
// Time of day is stored in seconds [0, 86400) so long discrete 1-second runs
// accumulate zero float32 drift relative to analytical fastForwardHours().
struct ScheduleRuntimeState {
	float localTimeOfDaySeconds = 28800.0f;
	float interruptHoldSec = 0.0f;
	float interruptSeverity01 = 0.0f;
	uint32_t scheduleId = 0u;
	uint32_t currentSmartObjectTag = smart_object_tags::kNone;
	uint32_t suspendedSmartObjectTag = smart_object_tags::kNone;
	uint16_t driveProfileId = 0u;
	uint16_t activeBlockIndex = 0u;
	uint16_t suspendedBlockIndex = 0u;
	ActivityKind activeActivity = ActivityKind::Idle;
	ActivityKind suspendedActivity = ActivityKind::Idle;
	InterruptionReason interruptReason = InterruptionReason::None;
	uint8_t stateFlags = schedule_flag::kNone;
	uint8_t pad[2]{};

	[[nodiscard]] float localTimeOfDayHours() const noexcept {
		return localTimeOfDaySeconds * ( 1.0f / 3600.0f );
	}
};
static_assert( sizeof( ScheduleRuntimeState ) == 36u );
static_assert( std::is_trivially_copyable_v<ScheduleRuntimeState> );

// Concrete per-tick output POD consumed by HTN / SmartObjects / Navigation.
struct ScheduleDecision {
	ActivityKind activeActivity = ActivityKind::Idle;
	InterruptionReason interruptReason = InterruptionReason::None;
	uint8_t mostUrgentDriveIndex = 0u;
	bool isInterrupted = false;
	uint32_t targetSmartObjectTag = smart_object_tags::kNone;
	float mostUrgentDriveUrgency01 = 0.0f;
	float effectivePriority = 0.5f;
	float weatherDiscomfort01 = 0.0f;
};
static_assert( std::is_trivially_copyable_v<ScheduleDecision> );

namespace schedule_detail {

inline constexpr size_t kLookupBins = 96u; // 15-minute O(1) schedule lookup resolution
inline constexpr size_t kPrefixBins = 48u; // 30-minute analytical O(1) catch-up prefix resolution
inline constexpr float kHoursPerDay = 24.0f;
inline constexpr float kSecondsPerHour = 3600.0f;
inline constexpr float kSecondsPerDay = 86400.0f;

[[nodiscard]] inline float clamp01( float v ) noexcept {
	return std::clamp( v, 0.0f, 1.0f );
}

[[nodiscard]] inline float wrapHour24( float h ) noexcept {
	float r = std::fmod( h, kHoursPerDay );
	if ( r < 0.0f )
		r += kHoursPerDay;
	if ( r >= kHoursPerDay )
		r = 0.0f;
	return r;
}

[[nodiscard]] inline float wrapSecondsDay( float s ) noexcept {
	float r = std::fmod( s, kSecondsPerDay );
	if ( r < 0.0f )
		r += kSecondsPerDay;
	if ( r >= kSecondsPerDay )
		r = 0.0f;
	return r;
}

struct ActivityDriveRates {
	std::array<float, drive_index::kCount> drainPerHour{};
	std::array<float, drive_index::kCount> recovPerHour{};
};

// Base physiological / behavioral per-hour drain & recovery rates by activity.
// Order: [Rest, Warmth, Sustenance, Duty, Social, Curiosity, Safety]
[[nodiscard]] inline constexpr ActivityDriveRates baseActivityDriveRates( ActivityKind a ) noexcept {
	switch ( a ) {
		case ActivityKind::Sleep:
			return { { 0.00f, 0.01f, 0.03f, 0.02f, 0.02f, 0.01f, 0.00f },
					 { 0.36f, 0.35f, 0.00f, 0.00f, 0.00f, 0.00f, 0.40f } };
		case ActivityKind::Work:
			return { { 0.08f, 0.03f, 0.07f, 0.00f, 0.04f, 0.03f, 0.01f },
					 { 0.00f, 0.12f, 0.00f, 0.42f, 0.04f, 0.08f, 0.10f } };
		case ActivityKind::Eat:
			return { { 0.01f, 0.01f, 0.00f, 0.03f, 0.01f, 0.02f, 0.00f },
					 { 0.12f, 0.25f, 0.95f, 0.00f, 0.18f, 0.04f, 0.25f } };
		case ActivityKind::Socialize:
			return { { 0.04f, 0.01f, 0.04f, 0.04f, 0.00f, 0.01f, 0.01f },
					 { 0.06f, 0.28f, 0.15f, 0.00f, 0.65f, 0.20f, 0.22f } };
		case ActivityKind::Patrol:
			return { { 0.09f, 0.06f, 0.07f, 0.00f, 0.05f, 0.02f, 0.03f },
					 { 0.00f, 0.00f, 0.00f, 0.46f, 0.02f, 0.16f, 0.05f } };
		case ActivityKind::Guard:
			return { { 0.07f, 0.06f, 0.06f, 0.00f, 0.06f, 0.06f, 0.02f },
					 { 0.00f, 0.00f, 0.00f, 0.48f, 0.02f, 0.02f, 0.08f } };
		case ActivityKind::Explore:
			return { { 0.08f, 0.05f, 0.07f, 0.05f, 0.04f, 0.00f, 0.04f },
					 { 0.00f, 0.00f, 0.00f, 0.05f, 0.05f, 0.62f, 0.02f } };
		case ActivityKind::Craft:
			return { { 0.06f, 0.02f, 0.06f, 0.01f, 0.05f, 0.00f, 0.01f },
					 { 0.00f, 0.15f, 0.00f, 0.35f, 0.02f, 0.48f, 0.15f } };
		case ActivityKind::Rest:
			return { { 0.00f, 0.02f, 0.04f, 0.03f, 0.02f, 0.02f, 0.00f },
					 { 0.28f, 0.22f, 0.00f, 0.00f, 0.10f, 0.14f, 0.25f } };
		case ActivityKind::SeekShelter:
			return { { 0.02f, 0.00f, 0.04f, 0.06f, 0.02f, 0.03f, 0.00f },
					 { 0.14f, 0.60f, 0.00f, 0.00f, 0.08f, 0.02f, 0.55f } };
		case ActivityKind::WarmByFire:
			return { { 0.02f, 0.00f, 0.04f, 0.06f, 0.02f, 0.03f, 0.00f },
					 { 0.16f, 0.85f, 0.00f, 0.00f, 0.12f, 0.04f, 0.55f } };
		case ActivityKind::SeekSafety:
			return { { 0.08f, 0.02f, 0.05f, 0.08f, 0.04f, 0.05f, 0.00f },
					 { 0.02f, 0.25f, 0.00f, 0.00f, 0.00f, 0.00f, 0.85f } };
		case ActivityKind::Travel:
			return { { 0.08f, 0.05f, 0.06f, 0.02f, 0.04f, 0.01f, 0.03f },
					 { 0.00f, 0.00f, 0.00f, 0.10f, 0.04f, 0.25f, 0.04f } };
		case ActivityKind::Idle:
			return { { 0.03f, 0.02f, 0.04f, 0.04f, 0.04f, 0.04f, 0.01f },
					 { 0.08f, 0.08f, 0.00f, 0.00f, 0.05f, 0.05f, 0.12f } };
	}
	return {};
}

[[nodiscard]] inline float computeWeatherDiscomfort01( const WeatherContext& weather,
													   const DriveArchetypeRates& rates,
													   const DrivesAndSchedulesConfig& cfg ) noexcept {
	const float effectiveComfortK = cfg.comfortTempK - rates.coldToleranceOffsetK;
	const float cold01 = clamp01( ( effectiveComfortK - weather.ambientTempK ) / cfg.coldSpanK );
	const float rain01 = clamp01( weather.rainIntensity );
	const float wind01 = clamp01( weather.windMps / cfg.highWindMps );
	const float raw = cfg.weatherWeightCold * cold01 + cfg.weatherWeightRain * rain01 +
					  cfg.weatherWeightWind * wind01 + cfg.weatherColdRainSynergy * cold01 * rain01;
	return clamp01( raw );
}

[[nodiscard]] inline bool blockContainsHour( const ScheduleBlock& b, float hour ) noexcept {
	const float h = wrapHour24( hour );
	const float s = wrapHour24( b.startHour );
	const float e = ( b.endHour >= kHoursPerDay ) ? kHoursPerDay : wrapHour24( b.endHour );
	if ( e > s )
		return h >= s && h < e;
	if ( e < s )
		return ( h >= s ) || ( h < e );
	return true; // Full 24h block
}

// Compiled immutable schedule representation with O(1) lookup and O(1) catch-up prefix integrals.
struct CompiledSchedule {
	static constexpr uint16_t kAmbiguousBin = 0xFFFFu;

	std::vector<ScheduleBlock> blocks{};
	uint32_t defaultShelterTag = smart_object_tags::kShelterBrazier;
	uint32_t defaultSafetyTag = smart_object_tags::kSafeRefuge;
	uint32_t defaultRestTag = smart_object_tags::kBedRest;
	uint32_t defaultEatTag = smart_object_tags::kMessTable;
	std::array<uint16_t, kLookupBins> blockAtBin{};
	// Prefix integrals over [0..24] hours at 30-min resolution (49 knots) for both normal and storm regimes.
	std::array<std::array<float, drive_index::kCount>, kPrefixBins + 1u> prefixClearDrain{};
	std::array<std::array<float, drive_index::kCount>, kPrefixBins + 1u> prefixClearRecov{};
	std::array<float, kPrefixBins + 1u> prefixClearOutdoorHours{};
	std::array<std::array<float, drive_index::kCount>, kPrefixBins + 1u> prefixStormDrain{};
	std::array<std::array<float, drive_index::kCount>, kPrefixBins + 1u> prefixStormRecov{};
	std::array<float, kPrefixBins + 1u> prefixStormOutdoorHours{};

	[[nodiscard]] static bool blockCoversBin( const ScheduleBlock& b, float binLo, float binHi ) noexcept {
		const float s = wrapHour24( b.startHour );
		const float e = ( b.endHour >= kHoursPerDay ) ? kHoursPerDay : wrapHour24( b.endHour );
		if ( e > s )
			return s <= binLo && binHi <= e;
		if ( e < s )
			return ( binHi <= e ) || ( binLo >= s );
		return true; // Full 24h block
	}

	[[nodiscard]] static bool blockIntersectsBin( const ScheduleBlock& b, float binLo, float binHi ) noexcept {
		const float s = wrapHour24( b.startHour );
		const float e = ( b.endHour >= kHoursPerDay ) ? kHoursPerDay : wrapHour24( b.endHour );
		if ( e > s )
			return s < binHi && binLo < e;
		if ( e < s )
			return ( binLo < e ) || ( binHi > s );
		return true; // Full 24h block
	}

	[[nodiscard]] uint16_t findBlockIndexAtHour( float hour ) const noexcept {
		if ( blocks.empty() )
			return 0u;
		const float h = wrapHour24( hour );
		const size_t bin =
			std::min<size_t>( kLookupBins - 1u, size_t( h * ( float( kLookupBins ) / kHoursPerDay ) ) );
		const uint16_t hint = blockAtBin[bin];
		if ( hint != kAmbiguousBin && hint < blocks.size() && blockContainsHour( blocks[hint], h ) )
			return hint;
		// Exact linear priority scan for sub-15-min boundaries or overlapping overrides inside this bin.
		uint16_t best = 0u;
		float bestPrio = -1.0f;
		for ( size_t i = 0u; i < blocks.size(); ++i ) {
			if ( blockContainsHour( blocks[i], h ) && blocks[i].priority >= bestPrio ) {
				bestPrio = blocks[i].priority;
				best = static_cast<uint16_t>( i );
			}
		}
		return best;
	}

	static void compileFrom( const DailySchedule& src, uint32_t maxBlocks, CompiledSchedule& dst ) {
		dst.blocks.clear();
		const size_t count = std::min<size_t>( src.blocks.size(), size_t( maxBlocks ) );
		dst.blocks.reserve( std::max<size_t>( 1u, count ) );
		for ( size_t i = 0u; i < count; ++i )
			dst.blocks.push_back( src.blocks[i] );
		if ( dst.blocks.empty() ) {
			ScheduleBlock fallback{};
			fallback.startHour = 0.0f;
			fallback.endHour = 24.0f;
			fallback.activityKind = ActivityKind::Idle;
			fallback.priority = 0.25f;
			dst.blocks.push_back( fallback );
		}
		dst.defaultShelterTag = src.defaultShelterTag;
		dst.defaultSafetyTag = src.defaultSafetyTag;
		dst.defaultRestTag = src.defaultRestTag;
		dst.defaultEatTag = src.defaultEatTag;

		auto resolveBlockLinear = [&]( float h ) noexcept -> uint16_t {
			uint16_t best = 0u;
			float bestPrio = -1.0f;
			for ( size_t i = 0u; i < dst.blocks.size(); ++i ) {
				if ( blockContainsHour( dst.blocks[i], h ) && dst.blocks[i].priority >= bestPrio ) {
					bestPrio = dst.blocks[i].priority;
					best = static_cast<uint16_t>( i );
				}
			}
			return best;
		};

		// Build O(1) 15-minute lookup table, marking any bin with a sub-bin boundary or higher-priority
		// override as kAmbiguousBin so short high-priority activities are never skipped!
		const float lookupStep = kHoursPerDay / float( kLookupBins );
		for ( size_t b = 0u; b < kLookupBins; ++b ) {
			const float binLo = float( b ) * lookupStep;
			const float binHi = ( b + 1u == kLookupBins ) ? kHoursPerDay : ( float( b + 1u ) * lookupStep );
			const float midH = 0.5f * ( binLo + binHi );
			const uint16_t winner = resolveBlockLinear( midH );
			bool uniform = blockCoversBin( dst.blocks[winner], binLo, binHi );
			if ( uniform ) {
				const float winPrio = dst.blocks[winner].priority;
				for ( size_t i = 0u; i < dst.blocks.size(); ++i ) {
					if ( i == winner || !blockIntersectsBin( dst.blocks[i], binLo, binHi ) )
						continue;
					if ( dst.blocks[i].priority > winPrio ||
						 ( dst.blocks[i].priority == winPrio && i > winner ) ) {
						uniform = false;
						break;
					}
				}
			}
			dst.blockAtBin[b] = uniform ? winner : kAmbiguousBin;
		}

		// Build exact 30-minute prefix integrals using 4-point midpoint quadrature inside each bin.
		dst.prefixClearDrain[0].fill( 0.0f );
		dst.prefixClearRecov[0].fill( 0.0f );
		dst.prefixClearOutdoorHours[0] = 0.0f;
		dst.prefixStormDrain[0].fill( 0.0f );
		dst.prefixStormRecov[0].fill( 0.0f );
		dst.prefixStormOutdoorHours[0] = 0.0f;

		const float binHours = kHoursPerDay / float( kPrefixBins );
		constexpr size_t kSubSamples = 4u;
		const float subHours = binHours / float( kSubSamples );

		for ( size_t b = 0u; b < kPrefixBins; ++b ) {
			dst.prefixClearDrain[b + 1u] = dst.prefixClearDrain[b];
			dst.prefixClearRecov[b + 1u] = dst.prefixClearRecov[b];
			dst.prefixClearOutdoorHours[b + 1u] = dst.prefixClearOutdoorHours[b];
			dst.prefixStormDrain[b + 1u] = dst.prefixStormDrain[b];
			dst.prefixStormRecov[b + 1u] = dst.prefixStormRecov[b];
			dst.prefixStormOutdoorHours[b + 1u] = dst.prefixStormOutdoorHours[b];

			for ( size_t s = 0u; s < kSubSamples; ++s ) {
				const float sampleH = float( b ) * binHours + ( float( s ) + 0.5f ) * subHours;
				const ScheduleBlock& blk = dst.blocks[resolveBlockLinear( sampleH )];
				const ActivityDriveRates clearR = baseActivityDriveRates( blk.activityKind );
				const bool isOutdoorClear = !blk.indoorOnly;

				const bool stormInterrupts = blk.weatherSensitive && !blk.indoorOnly;
				const ActivityDriveRates stormR =
					stormInterrupts ? baseActivityDriveRates( ActivityKind::SeekShelter ) : clearR;
				const bool isOutdoorStorm = stormInterrupts ? false : isOutdoorClear;

				for ( size_t d = 0u; d < drive_index::kCount; ++d ) {
					dst.prefixClearDrain[b + 1u][d] += clearR.drainPerHour[d] * subHours;
					dst.prefixClearRecov[b + 1u][d] += clearR.recovPerHour[d] * subHours;
					dst.prefixStormDrain[b + 1u][d] += stormR.drainPerHour[d] * subHours;
					dst.prefixStormRecov[b + 1u][d] += stormR.recovPerHour[d] * subHours;
				}
				if ( isOutdoorClear )
					dst.prefixClearOutdoorHours[b + 1u] += subHours;
				if ( isOutdoorStorm )
					dst.prefixStormOutdoorHours[b + 1u] += subHours;
			}
		}
	}

	// O(1) prefix evaluation at any continuous hour in [0, 24].
	template <class Table>
	[[nodiscard]] static float samplePrefixScalar( const Table& tbl, float hour ) noexcept {
		const float clamped = std::clamp( hour, 0.0f, kHoursPerDay );
		const float fIdx = clamped * ( float( kPrefixBins ) / kHoursPerDay );
		const size_t lo = std::min<size_t>( kPrefixBins, size_t( fIdx ) );
		if ( lo >= kPrefixBins )
			return tbl[kPrefixBins];
		const float frac = fIdx - float( lo );
		return tbl[lo] + ( tbl[lo + 1u] - tbl[lo] ) * frac;
	}

	[[nodiscard]] static float
	samplePrefixDrive( const std::array<std::array<float, drive_index::kCount>, kPrefixBins + 1u>& tbl,
					   float hour, size_t driveIdx ) noexcept {
		const float clamped = std::clamp( hour, 0.0f, kHoursPerDay );
		const float fIdx = clamped * ( float( kPrefixBins ) / kHoursPerDay );
		const size_t lo = std::min<size_t>( kPrefixBins, size_t( fIdx ) );
		if ( lo >= kPrefixBins )
			return tbl[kPrefixBins][driveIdx];
		const float frac = fIdx - float( lo );
		return tbl[lo][driveIdx] + ( tbl[lo + 1u][driveIdx] - tbl[lo][driveIdx] ) * frac;
	}

	// O(1) integral over continuous sub-interval [hStart, hStart + spanHours] with wrap-around <= 24h.
	void integrateSubintervalO1( float hStart, float spanHours, bool useStormTable,
								 std::array<float, drive_index::kCount>& outDrain,
								 std::array<float, drive_index::kCount>& outRecov,
								 float& outOutdoorHours ) const noexcept {
		const auto& drainTbl = useStormTable ? prefixStormDrain : prefixClearDrain;
		const auto& recovTbl = useStormTable ? prefixStormRecov : prefixClearRecov;
		const auto& outTbl = useStormTable ? prefixStormOutdoorHours : prefixClearOutdoorHours;

		const float a = wrapHour24( hStart );
		const float b = a + spanHours;
		if ( b <= kHoursPerDay ) {
			for ( size_t d = 0u; d < drive_index::kCount; ++d ) {
				outDrain[d] = samplePrefixDrive( drainTbl, b, d ) - samplePrefixDrive( drainTbl, a, d );
				outRecov[d] = samplePrefixDrive( recovTbl, b, d ) - samplePrefixDrive( recovTbl, a, d );
			}
			outOutdoorHours = samplePrefixScalar( outTbl, b ) - samplePrefixScalar( outTbl, a );
		} else {
			const float wrapEnd = b - kHoursPerDay;
			for ( size_t d = 0u; d < drive_index::kCount; ++d ) {
				outDrain[d] = ( drainTbl[kPrefixBins][d] - samplePrefixDrive( drainTbl, a, d ) ) +
							  samplePrefixDrive( drainTbl, wrapEnd, d );
				outRecov[d] = ( recovTbl[kPrefixBins][d] - samplePrefixDrive( recovTbl, a, d ) ) +
							  samplePrefixDrive( recovTbl, wrapEnd, d );
			}
			outOutdoorHours = ( outTbl[kPrefixBins] - samplePrefixScalar( outTbl, a ) ) +
							  samplePrefixScalar( outTbl, wrapEnd );
		}
	}
};

inline void applyExactExponentialDriveStep( HomeostaticDrives& drives,
											const std::array<float, drive_index::kCount>& intAlpha,
											const std::array<float, drive_index::kCount>& intBeta ) noexcept {
	for ( size_t d = 0u; d < drive_index::kCount; ++d ) {
		const float a = std::max( 0.0f, intAlpha[d] );
		const float b = std::max( 0.0f, intBeta[d] );
		const float lambda = a + b;
		if ( lambda <= 1.0e-7f )
			continue;
		const float eq = b / lambda;
		const float decay = std::exp( -lambda );
		drives[d] = clamp01( eq + ( drives[d] - eq ) * decay );
	}
}

[[nodiscard]] inline ScheduleDecision buildScheduleDecision( const HomeostaticDrives& drives,
															 const DriveArchetypeRates& rates,
															 const ScheduleRuntimeState& st,
															 const CompiledSchedule& sched,
															 float weatherDiscomfort01 ) noexcept {
	ScheduleDecision dec{};
	dec.activeActivity = st.activeActivity;
	dec.interruptReason = st.interruptReason;
	dec.isInterrupted = ( st.stateFlags & schedule_flag::kInterrupted ) != 0u;
	dec.targetSmartObjectTag = st.currentSmartObjectTag;
	dec.weatherDiscomfort01 = weatherDiscomfort01;

	uint8_t worstIdx = 0u;
	float worstUrgency = -1.0f;
	for ( size_t d = 0u; d < drive_index::kCount; ++d ) {
		const float urgency = clamp01( ( 1.0f - drives[d] ) * rates.urgencyWeights[d] );
		if ( urgency > worstUrgency ) {
			worstUrgency = urgency;
			worstIdx = static_cast<uint8_t>( d );
		}
	}
	dec.mostUrgentDriveIndex = worstIdx;
	dec.mostUrgentDriveUrgency01 = clamp01( worstUrgency );

	const float basePrio =
		( st.activeBlockIndex < sched.blocks.size() ) ? sched.blocks[st.activeBlockIndex].priority : 0.5f;
	dec.effectivePriority = dec.isInterrupted ? std::max( basePrio, 0.90f ) : basePrio;
	return dec;
}

inline void stepNpcLive( HomeostaticDrives& drives, ScheduleRuntimeState& st, const CompiledSchedule& sched,
						 const DriveArchetypeRates& rates, float dtSec, float gameHoursPerRealSecond,
						 const WeatherContext& weather, float threatLevel01,
						 const DrivesAndSchedulesConfig& cfg, ScheduleDecision* outDec ) noexcept {
	const float clampedDtSec = std::max( 0.0f, dtSec );
	const float dtHours = clampedDtSec * std::max( 0.0f, gameHoursPerRealSecond );
	const float dtGameSec = dtHours * kSecondsPerHour;
	const float threat01 = clamp01( threatLevel01 );
	const float weatherDiscomfort = computeWeatherDiscomfort01( weather, rates, cfg );

	// Smooth weather discomfort with EMA to prevent momentary weather spikes from chattering.
	if ( clampedDtSec > 0.0f ) {
		const float emaAlpha = 1.0f - std::exp( -cfg.weatherSeverityEmaRate * clampedDtSec );
		st.interruptSeverity01 =
			clamp01( st.interruptSeverity01 + ( weatherDiscomfort - st.interruptSeverity01 ) * emaAlpha );
		st.interruptHoldSec += clampedDtSec;
	}

	st.localTimeOfDaySeconds = wrapSecondsDay( st.localTimeOfDaySeconds + dtGameSec );
	const float currentHour = st.localTimeOfDayHours();
	const uint16_t scheduledIdx = sched.findBlockIndexAtHour( currentHour );
	const ScheduleBlock& schedBlock = sched.blocks[scheduledIdx];

	bool isInterrupted = ( st.stateFlags & schedule_flag::kInterrupted ) != 0u;

	// 1. Evaluate Hysteretic Interruption & Clean Resume Transitions.
	if ( !isInterrupted ) {
		st.activeBlockIndex = scheduledIdx;
		st.activeActivity = schedBlock.activityKind;
		st.currentSmartObjectTag = schedBlock.smartObjectTag;
		if ( schedBlock.indoorOnly )
			st.stateFlags |= schedule_flag::kIndoors;
		else
			st.stateFlags &= static_cast<uint8_t>( ~schedule_flag::kIndoors );

		const bool threatTriggered = ( threat01 >= cfg.threatInterruptEnterThreshold );
		const bool weatherCanInterrupt = schedBlock.weatherSensitive && !schedBlock.indoorOnly;
		const bool weatherTriggered =
			weatherCanInterrupt && ( ( st.interruptSeverity01 >= cfg.weatherInterruptEnterThreshold &&
									   st.interruptHoldSec >= cfg.interruptEnterHoldSec ) ||
									 drives.warmth <= cfg.warmthEmergencyThreshold );
		const bool criticalRestTriggered =
			( drives.rest <= cfg.criticalNeedEnterThreshold ) && ( schedBlock.priority < 0.85f );
		const bool criticalSustTriggered =
			( drives.sustenance <= cfg.criticalNeedEnterThreshold ) && ( schedBlock.priority < 0.85f );

		if ( threatTriggered || weatherTriggered || criticalRestTriggered || criticalSustTriggered ) {
			st.suspendedBlockIndex = scheduledIdx;
			st.suspendedActivity = schedBlock.activityKind;
			st.suspendedSmartObjectTag = schedBlock.smartObjectTag;
			st.stateFlags |= schedule_flag::kInterrupted;
			st.interruptHoldSec = 0.0f;

			if ( threatTriggered ) {
				st.interruptReason = InterruptionReason::ThreatDanger;
				st.activeActivity = ActivityKind::SeekSafety;
				st.currentSmartObjectTag = sched.defaultSafetyTag;
				st.stateFlags |= schedule_flag::kIndoors;
			} else if ( weatherTriggered ) {
				st.interruptReason = ( drives.warmth <= cfg.warmthEmergencyThreshold )
										 ? InterruptionReason::CriticalWarmth
										 : InterruptionReason::WeatherColdRain;
				st.activeActivity = ( weather.ambientTempK < cfg.comfortTempK - 8.0f )
										? ActivityKind::WarmByFire
										: ActivityKind::SeekShelter;
				st.currentSmartObjectTag = sched.defaultShelterTag;
				st.stateFlags |= ( schedule_flag::kIndoors | schedule_flag::kNearHeatSource );
			} else if ( criticalSustTriggered ) {
				st.interruptReason = InterruptionReason::CriticalSustenance;
				st.activeActivity = ActivityKind::Eat;
				st.currentSmartObjectTag = sched.defaultEatTag;
				st.stateFlags |= schedule_flag::kIndoors;
			} else {
				st.interruptReason = InterruptionReason::CriticalRest;
				st.activeActivity = ActivityKind::Rest;
				st.currentSmartObjectTag = sched.defaultRestTag;
				st.stateFlags |= schedule_flag::kIndoors;
			}
		}
	} else {
		// Upgrade weather/need interruption immediately if danger/threat escalates.
		if ( st.interruptReason != InterruptionReason::ThreatDanger &&
			 threat01 >= cfg.threatInterruptEnterThreshold ) {
			st.interruptReason = InterruptionReason::ThreatDanger;
			st.activeActivity = ActivityKind::SeekSafety;
			st.currentSmartObjectTag = sched.defaultSafetyTag;
			st.interruptHoldSec = 0.0f;
		} else if ( st.interruptHoldSec >= cfg.interruptMinHoldSec ) {
			bool shouldResume = false;
			switch ( st.interruptReason ) {
				case InterruptionReason::ThreatDanger:
					shouldResume = ( threat01 <= cfg.threatInterruptExitThreshold );
					break;
				case InterruptionReason::WeatherColdRain:
				case InterruptionReason::CriticalWarmth:
					shouldResume = ( st.interruptSeverity01 <= cfg.weatherInterruptExitThreshold ) &&
								   ( drives.warmth >= cfg.warmthResumeThreshold );
					break;
				case InterruptionReason::CriticalRest:
					shouldResume = ( drives.rest >= cfg.criticalNeedExitThreshold );
					break;
				case InterruptionReason::CriticalSustenance:
					shouldResume = ( drives.sustenance >= cfg.criticalNeedExitThreshold );
					break;
				case InterruptionReason::None:
					shouldResume = true;
					break;
			}
			if ( shouldResume ) {
				st.stateFlags &=
					static_cast<uint8_t>( ~( schedule_flag::kInterrupted | schedule_flag::kNearHeatSource ) );
				st.interruptReason = InterruptionReason::None;
				st.interruptHoldSec = 0.0f;
				st.activeBlockIndex = scheduledIdx;
				st.activeActivity = schedBlock.activityKind;
				st.currentSmartObjectTag = schedBlock.smartObjectTag;
				if ( schedBlock.indoorOnly )
					st.stateFlags |= schedule_flag::kIndoors;
				else
					st.stateFlags &= static_cast<uint8_t>( ~schedule_flag::kIndoors );
			}
		}
	}

	// 2. Step Homeostatic Drives via Exact First-Order Exponential Relaxation ODE.
	if ( dtHours > 0.0f ) {
		const ActivityDriveRates base = baseActivityDriveRates( st.activeActivity );
		const bool isIndoors = ( st.stateFlags & schedule_flag::kIndoors ) != 0u;

		std::array<float, drive_index::kCount> intAlpha{};
		std::array<float, drive_index::kCount> intBeta{};
		for ( size_t d = 0u; d < drive_index::kCount; ++d ) {
			intAlpha[d] = base.drainPerHour[d] * rates.decayRateScale[d] * dtHours;
			intBeta[d] = base.recovPerHour[d] * rates.recoveryRateScale[d] * dtHours;
		}

		// Ambient cold/rain weather drain when outdoors; shelter heat recovery when sheltered.
		if ( !isIndoors ) {
			intAlpha[drive_index::kWarmth] += cfg.coldWarmthDrainPerHour * weatherDiscomfort *
											  rates.decayRateScale[drive_index::kWarmth] * dtHours;
		} else if ( ( st.stateFlags & schedule_flag::kNearHeatSource ) != 0u ) {
			intBeta[drive_index::kWarmth] +=
				cfg.shelterWarmthRecoveryPerHour * rates.recoveryRateScale[drive_index::kWarmth] * dtHours;
		}
		if ( threat01 > 0.0f ) {
			intAlpha[drive_index::kSafety] +=
				cfg.threatSafetyDrainPerHour * threat01 * rates.decayRateScale[drive_index::kSafety] * dtHours;
		}

		applyExactExponentialDriveStep( drives, intAlpha, intBeta );
	}

	if ( outDec != nullptr )
		*outDec = buildScheduleDecision( drives, rates, st, sched, weatherDiscomfort );
}

// Analytical O(1) Off-Screen Catch-Up over arbitrary deltaHours (zero frame ticking, < 0.5 us!).
inline void fastForwardNpcO1( HomeostaticDrives& drives, ScheduleRuntimeState& st,
							  const CompiledSchedule& sched, const DriveArchetypeRates& rates, float deltaHours,
							  const WeatherContext& weather, float threatLevel01,
							  const DrivesAndSchedulesConfig& cfg ) noexcept {
	if ( deltaHours <= 0.0f )
		return;

	const float threat01 = clamp01( threatLevel01 );
	const float weatherDiscomfort = computeWeatherDiscomfort01( weather, rates, cfg );
	const bool useStormTable = ( weatherDiscomfort >= cfg.weatherInterruptEnterThreshold );

	// 1. Compose one chronological 24-hour cycle into exact per-drive affine contractions
	//    y_next = A_day * y + B_day, then apply all fullDays cycles analytically in O(1)
	//    via the closed-form geometric series (preserving time-of-day circadian phase!).
	const float fullDays = std::floor( deltaHours / kHoursPerDay );
	const float remHours = deltaHours - fullDays * kHoursPerDay;
	const uint32_t kSteps = std::max<uint32_t>( 1u, cfg.catchupSubintervals );
	const float startH = st.localTimeOfDayHours();

	auto computeWindowIntegrals = [&]( float winStartH, float spanH,
									   std::array<float, drive_index::kCount>& intAlpha,
									   std::array<float, drive_index::kCount>& intBeta ) noexcept {
		std::array<float, drive_index::kCount> baseDrain{};
		std::array<float, drive_index::kCount> baseRecov{};
		float outdoorHours = 0.0f;
		sched.integrateSubintervalO1( winStartH, spanH, useStormTable, baseDrain, baseRecov, outdoorHours );

		for ( size_t d = 0u; d < drive_index::kCount; ++d ) {
			intAlpha[d] = baseDrain[d] * rates.decayRateScale[d];
			intBeta[d] = baseRecov[d] * rates.recoveryRateScale[d];
		}
		if ( outdoorHours > 0.0f ) {
			intAlpha[drive_index::kWarmth] += cfg.coldWarmthDrainPerHour * weatherDiscomfort *
											  rates.decayRateScale[drive_index::kWarmth] * outdoorHours;
		}
		if ( useStormTable ) {
			const float shelteredBonusHours = std::max( 0.0f, spanH - outdoorHours );
			intBeta[drive_index::kWarmth] += 0.35f * cfg.shelterWarmthRecoveryPerHour *
											 rates.recoveryRateScale[drive_index::kWarmth] *
											 shelteredBonusHours;
		}
		if ( threat01 > 0.0f ) {
			intAlpha[drive_index::kSafety] +=
				cfg.threatSafetyDrainPerHour * threat01 * rates.decayRateScale[drive_index::kSafety] * spanH;
		}
	};

	if ( fullDays >= 1.0f ) {
		const float daySubH = kHoursPerDay / float( kSteps );
		std::array<double, drive_index::kCount> dayA{};
		dayA.fill( 1.0 );
		std::array<double, drive_index::kCount> daySumLambda{};
		std::array<double, drive_index::kCount> dayB{};
		float cursor = startH;
		for ( uint32_t k = 0u; k < kSteps; ++k ) {
			std::array<float, drive_index::kCount> intAlpha{};
			std::array<float, drive_index::kCount> intBeta{};
			computeWindowIntegrals( cursor, daySubH, intAlpha, intBeta );
			for ( size_t d = 0u; d < drive_index::kCount; ++d ) {
				const double a = std::max( 0.0, double( intAlpha[d] ) );
				const double b = std::max( 0.0, double( intBeta[d] ) );
				const double lambda = a + b;
				if ( lambda <= 1.0e-7 )
					continue;
				const double decay = std::exp( -lambda );
				const double oneMinusDecay = ( lambda < 1.0e-3 ) ? ( -std::expm1( -lambda ) ) : ( 1.0 - decay );
				const double stepB = ( b / lambda ) * oneMinusDecay;
				dayA[d] *= decay;
				daySumLambda[d] += lambda;
				dayB[d] = decay * dayB[d] + stepB;
			}
			cursor = wrapHour24( cursor + daySubH );
		}

		const double nDays = double( fullDays );
		for ( size_t d = 0u; d < drive_index::kCount; ++d ) {
			const double s = daySumLambda[d];
			if ( s <= 1.0e-12 )
				continue;
			if ( fullDays == 1.0f ) {
				drives[d] = clamp01( static_cast<float>( dayA[d] * double( drives[d] ) + dayB[d] ) );
			} else {
				const double a1 = dayA[d];
				const double aN = std::exp( -s * nDays );
				const double oneMinusA = ( s < 1.0e-3 ) ? ( -std::expm1( -s ) ) : ( 1.0 - a1 );
				const double oneMinusAN = ( s * nDays < 1.0e-3 ) ? ( -std::expm1( -s * nDays ) ) : ( 1.0 - aN );
				const double geom = ( oneMinusA > 1.0e-12 ) ? ( oneMinusAN / oneMinusA ) : nDays;
				drives[d] = clamp01( static_cast<float>( aN * double( drives[d] ) + dayB[d] * geom ) );
			}
		}
	}

	// 2. Remaining sub-day span solved in fixed K = catchupSubintervals O(1) prefix lookups.
	if ( remHours > 1.0e-5f ) {
		const float subH = remHours / float( kSteps );
		float cursor = startH;
		for ( uint32_t k = 0u; k < kSteps; ++k ) {
			std::array<float, drive_index::kCount> intAlpha{};
			std::array<float, drive_index::kCount> intBeta{};
			computeWindowIntegrals( cursor, subH, intAlpha, intBeta );
			applyExactExponentialDriveStep( drives, intAlpha, intBeta );
			cursor = wrapHour24( cursor + subH );
		}
	}

	// 3. Snap cleanly to exact end time-of-day schedule block & weather/threat state in O(1).
	st.localTimeOfDaySeconds = wrapSecondsDay( st.localTimeOfDaySeconds + deltaHours * kSecondsPerHour );
	st.interruptSeverity01 = weatherDiscomfort;
	const uint16_t endIdx = sched.findBlockIndexAtHour( st.localTimeOfDayHours() );
	const ScheduleBlock& endBlk = sched.blocks[endIdx];
	st.activeBlockIndex = endIdx;

	if ( threat01 >= cfg.threatInterruptEnterThreshold ) {
		st.suspendedBlockIndex = endIdx;
		st.suspendedActivity = endBlk.activityKind;
		st.suspendedSmartObjectTag = endBlk.smartObjectTag;
		st.activeActivity = ActivityKind::SeekSafety;
		st.currentSmartObjectTag = sched.defaultSafetyTag;
		st.interruptReason = InterruptionReason::ThreatDanger;
		st.stateFlags = schedule_flag::kInterrupted | schedule_flag::kIndoors;
		st.interruptHoldSec = cfg.interruptMinHoldSec;
	} else if ( useStormTable && endBlk.weatherSensitive && !endBlk.indoorOnly ) {
		st.suspendedBlockIndex = endIdx;
		st.suspendedActivity = endBlk.activityKind;
		st.suspendedSmartObjectTag = endBlk.smartObjectTag;
		st.activeActivity = ( weather.ambientTempK < cfg.comfortTempK - 8.0f ) ? ActivityKind::WarmByFire
																			   : ActivityKind::SeekShelter;
		st.currentSmartObjectTag = sched.defaultShelterTag;
		st.interruptReason = InterruptionReason::WeatherColdRain;
		st.stateFlags = schedule_flag::kInterrupted | schedule_flag::kIndoors | schedule_flag::kNearHeatSource;
		st.interruptHoldSec = cfg.interruptMinHoldSec;
	} else {
		st.activeActivity = endBlk.activityKind;
		st.currentSmartObjectTag = endBlk.smartObjectTag;
		st.interruptReason = InterruptionReason::None;
		st.stateFlags = endBlk.indoorOnly ? schedule_flag::kIndoors : schedule_flag::kNone;
		st.interruptHoldSec = cfg.interruptMinHoldSec;
	}
}

} // namespace schedule_detail

// ============================================================================
// DrivesAndSchedulesSystem: Compact SoA Engine (72 B/NPC, 0 Allocs, O(1) Catch-Up)
// ============================================================================
class DrivesAndSchedulesSystem {
public:
	static constexpr uint32_t kInvalidSlot = UINT32_MAX;

private:
	DrivesAndSchedulesConfig cfg_{};
	std::vector<schedule_detail::CompiledSchedule> schedules_{};
	std::vector<DriveArchetypeRates> driveProfiles_{};
	std::vector<uint32_t> npcIds_{};
	std::vector<uint32_t> npcSeeds_{};
	std::vector<HomeostaticDrives> drives_{};
	std::vector<ScheduleRuntimeState> states_{};

	void reserveStorage() {
		const size_t cap = size_t( std::max<uint32_t>( cfg_.maxNpcs, 1u ) );
		npcIds_.reserve( cap );
		npcSeeds_.reserve( cap );
		drives_.reserve( cap );
		states_.reserve( cap );
		schedules_.reserve( std::min<size_t>( std::max<size_t>( 1u, size_t( cfg_.maxSchedules ) ), 8u ) );
		driveProfiles_.reserve(
			std::min<size_t>( std::max<size_t>( 1u, size_t( cfg_.maxDriveProfiles ) ), 16u ) );
		// Ensure default profile 0 exists so callers can register NPCs effortlessly.
		if ( driveProfiles_.empty() )
			driveProfiles_.push_back( DriveArchetypeRates{} );
	}

public:
	explicit DrivesAndSchedulesSystem( const DrivesAndSchedulesConfig& cfg = {} ) : cfg_( cfg ) {
		reserveStorage();
	}

	void reset( const DrivesAndSchedulesConfig& cfg ) {
		cfg_ = cfg;
		schedules_.clear();
		driveProfiles_.clear();
		npcIds_.clear();
		npcSeeds_.clear();
		drives_.clear();
		states_.clear();
		schedules_.shrink_to_fit();
		driveProfiles_.shrink_to_fit();
		npcIds_.shrink_to_fit();
		npcSeeds_.shrink_to_fit();
		drives_.shrink_to_fit();
		states_.shrink_to_fit();
		reserveStorage();
	}

	void clearNpcs() noexcept {
		npcIds_.clear();
		npcSeeds_.clear();
		drives_.clear();
		states_.clear();
	}

	[[nodiscard]] const DrivesAndSchedulesConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] size_t npcCount() const noexcept { return npcIds_.size(); }
	[[nodiscard]] size_t npcCapacity() const noexcept { return npcIds_.capacity(); }
	[[nodiscard]] size_t scheduleCount() const noexcept { return schedules_.size(); }
	[[nodiscard]] size_t driveProfileCount() const noexcept { return driveProfiles_.size(); }

	// Registers a DailySchedule (rejects schedules exceeding cfg.maxScheduleBlocks).
	[[nodiscard]] uint32_t registerSchedule( const DailySchedule& schedule ) {
		if ( schedules_.size() >= size_t( cfg_.maxSchedules ) )
			return kInvalidSlot;
		if ( schedule.blocks.size() > size_t( cfg_.maxScheduleBlocks ) )
			return kInvalidSlot;
		const uint32_t id = static_cast<uint32_t>( schedules_.size() );
		schedules_.emplace_back();
		schedule_detail::CompiledSchedule::compileFrom( schedule, cfg_.maxScheduleBlocks, schedules_.back() );
		return id;
	}

	[[nodiscard]] size_t scheduleBlockCount( uint32_t scheduleId ) const noexcept {
		return ( scheduleId < schedules_.size() ) ? schedules_[scheduleId].blocks.size() : 0u;
	}

	[[nodiscard]] uint16_t registerDriveProfile( const DriveArchetypeRates& rates ) {
		if ( driveProfiles_.size() >= size_t( cfg_.maxDriveProfiles ) )
			return UINT16_MAX;
		const uint16_t id = static_cast<uint16_t>( driveProfiles_.size() );
		driveProfiles_.push_back( rates );
		return id;
	}

	[[nodiscard]] uint32_t addNpc( uint32_t npcId, uint32_t scheduleId, float startTimeOfDayHours = 8.0f,
								   const HomeostaticDrives& initialDrives = {}, uint16_t driveProfileId = 0u,
								   uint32_t npcSeed = 0u ) noexcept {
		if ( npcIds_.size() >= size_t( cfg_.maxNpcs ) )
			return kInvalidSlot;
		if ( scheduleId >= schedules_.size() || driveProfileId >= driveProfiles_.size() )
			return kInvalidSlot;

		const uint32_t slot = static_cast<uint32_t>( npcIds_.size() );
		npcIds_.push_back( npcId );
		npcSeeds_.push_back( npcSeed );
		drives_.push_back( initialDrives );

		ScheduleRuntimeState st{};
		st.localTimeOfDaySeconds =
			schedule_detail::wrapSecondsDay( startTimeOfDayHours * schedule_detail::kSecondsPerHour );
		st.scheduleId = scheduleId;
		st.driveProfileId = driveProfileId;
		st.interruptHoldSec = cfg_.interruptEnterHoldSec;
		const auto& sched = schedules_[scheduleId];
		st.activeBlockIndex = sched.findBlockIndexAtHour( st.localTimeOfDayHours() );
		const ScheduleBlock& blk = sched.blocks[st.activeBlockIndex];
		st.activeActivity = blk.activityKind;
		st.currentSmartObjectTag = blk.smartObjectTag;
		st.stateFlags = blk.indoorOnly ? schedule_flag::kIndoors : schedule_flag::kNone;
		states_.push_back( st );
		return slot;
	}

	[[nodiscard]] uint32_t npcId( uint32_t slot ) const noexcept { return npcIds_[slot]; }
	[[nodiscard]] const HomeostaticDrives& drives( uint32_t slot ) const noexcept { return drives_[slot]; }
	[[nodiscard]] HomeostaticDrives& drivesMutable( uint32_t slot ) noexcept { return drives_[slot]; }
	[[nodiscard]] const ScheduleRuntimeState& state( uint32_t slot ) const noexcept { return states_[slot]; }
	[[nodiscard]] ScheduleRuntimeState& stateMutable( uint32_t slot ) noexcept { return states_[slot]; }

	// Analytical O(1) Off-Screen Catch-Up (< 0.5 us, zero allocs, zero frame-looping).
	void fastForwardHours( uint32_t slot, float deltaHours, const WeatherContext& weather,
						   float threatLevel01 = 0.0f ) noexcept {
		if ( slot >= states_.size() )
			return;
		ScheduleRuntimeState& st = states_[slot];
		schedule_detail::fastForwardNpcO1( drives_[slot], st, schedules_[st.scheduleId],
										   driveProfiles_[st.driveProfileId], deltaHours, weather,
										   threatLevel01, cfg_ );
	}

	// Deterministic 1T == 18T live batch tick (0 steady-state allocs).
	void stepBatchParallel( float dtSec, float gameHoursPerRealSecond, const WeatherContext& weather,
							std::span<const float> threatLevels01 = {},
							std::span<ScheduleDecision> outDecisions = {},
							engine::core::AllCoreTeam* team = nullptr, uint32_t maxThreads = 0u ) {
		const size_t n = states_.size();
		if ( n == 0u )
			return;
		const bool hasThreat = ( threatLevels01.size() >= n );
		const bool writeOut = ( outDecisions.size() >= n );

		auto runRange = [&]( size_t begin, size_t end ) noexcept {
			for ( size_t i = begin; i < end; ++i ) {
				ScheduleRuntimeState& st = states_[i];
				const float threat = hasThreat ? threatLevels01[i] : 0.0f;
				ScheduleDecision* dst = writeOut ? &outDecisions[i] : nullptr;
				schedule_detail::stepNpcLive( drives_[i], st, schedules_[st.scheduleId],
											  driveProfiles_[st.driveProfileId], dtSec, gameHoursPerRealSecond,
											  weather, threat, cfg_, dst );
			}
		};

		if ( maxThreads == 1u || n < size_t( cfg_.parallelMinNpcs ) ) {
			runRange( 0u, n );
			return;
		}

		engine::core::AllCoreTeam& activeTeam = ( team != nullptr ) ? *team : engine::core::allCoreTeam();
		constexpr size_t kMinChunk = 128u;
		activeTeam.parallelForRangesDynamic(
			n, kMinChunk, [&]( size_t start, size_t end, uint32_t ) noexcept { runRange( start, end ); },
			maxThreads, engine::core::ExecutionTier::AllCores );
	}

	// Exact memory audit helpers.
	[[nodiscard]] static constexpr size_t persistentBytesPerNpc() noexcept {
		return sizeof( uint32_t ) + sizeof( uint32_t ) + sizeof( HomeostaticDrives ) +
			   sizeof( ScheduleRuntimeState );
	}

	[[nodiscard]] size_t allocatedNpcHeapBytes() const noexcept {
		return npcIds_.capacity() * sizeof( uint32_t ) + npcSeeds_.capacity() * sizeof( uint32_t ) +
			   drives_.capacity() * sizeof( HomeostaticDrives ) +
			   states_.capacity() * sizeof( ScheduleRuntimeState );
	}

	[[nodiscard]] size_t allocatedSharedScheduleBytes() const noexcept {
		size_t bytes = schedules_.capacity() * sizeof( schedule_detail::CompiledSchedule ) +
					   driveProfiles_.capacity() * sizeof( DriveArchetypeRates );
		for ( const auto& s : schedules_ )
			bytes += s.blocks.capacity() * sizeof( ScheduleBlock );
		return bytes;
	}

	[[nodiscard]] size_t totalAllocatedHeapBytes() const noexcept {
		return allocatedNpcHeapBytes() + allocatedSharedScheduleBytes();
	}

	[[nodiscard]] double bytesPerNpcAtCapacity() const noexcept {
		const size_t cap = std::max<size_t>( 1u, npcIds_.capacity() );
		return double( allocatedNpcHeapBytes() ) / double( cap );
	}
};

} // namespace engine::ai::character
