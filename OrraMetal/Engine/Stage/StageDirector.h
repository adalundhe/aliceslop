#pragma once

// Engine-owned Performing Stage Core types, strict mirrored configuration, canonical stage catalog,
// deterministic per-tick telemetry structures, WCAG 2.3.1 / ITU-R BT.1702 photosensitive audit types,
// and JSON-RPC response models. Pure C++20 with zero third-party or game-specific dependencies.

#include "Engine/Core/Config.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::stage {

// ============================================================================
// Normative Protocol & Safety Standard Constants
// ============================================================================

// WCAG 2.3.1 / ITU-R BT.1702 general-flash dark-state relative luminance ceiling (0.80)
// and sliding evaluation window duration (1.0 s).
inline constexpr double kWcagDarkStateRelativeLuminanceCeiling = 0.80;
inline constexpr double kWcagSlidingWindowSeconds = 1.0;

// JSON-RPC 2.0 error codes aligned with Engine/Remote/Protocol.hpp.
namespace rpc_code {
inline constexpr int32_t kParseError = -32700;
inline constexpr int32_t kInvalidRequest = -32600;
inline constexpr int32_t kMethodNotFound = -32601;
inline constexpr int32_t kInvalidParams = -32602;
inline constexpr int32_t kInternalError = -32603;
inline constexpr int32_t kUnavailable = -32001;
inline constexpr int32_t kSafetyRefused = -32003;
} // namespace rpc_code

// ============================================================================
// Mirrored Strict Configuration ("Stage/StageDirector")
// ============================================================================

struct StageDirectorConfig {
	static constexpr uint32_t kSchemaVersion = 1u;
	static constexpr std::string_view kConfigModulePath = "Stage/StageDirector";

	double defaultTickHz = 60.0;
	uint32_t maxActiveStages = 8u;
	bool enforceWcagPhotosensitiveGovernor = true;
	double maxFlashesPerSecond = 3.0;
	double maxLuminanceDeltaPerFlash = 0.1;
	bool strictRejectUnknownKind = true;
	uint64_t deterministicDefaultSeed = 1337ull;

	[[nodiscard]] bool operator==( const StageDirectorConfig& ) const noexcept = default;

	[[nodiscard]] static ::engine::core::ConfigResult<StageDirectorConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader reader( obj, filePath );
		(void)reader.requireSchemaVersion( kSchemaVersion );

		StageDirectorConfig cfg{};
		cfg.defaultTickHz = reader.requireDouble( "default_tick_hz", 1.0, 240.0 );
		cfg.maxActiveStages = reader.requireUint( "max_active_stages", 1u, 256u );
		cfg.enforceWcagPhotosensitiveGovernor = reader.requireBool( "enforce_wcag_photosensitive_governor" );
		cfg.maxFlashesPerSecond = reader.requireDouble( "max_flashes_per_second", 0.5, 10.0 );
		cfg.maxLuminanceDeltaPerFlash = reader.requireDouble( "max_luminance_delta_per_flash", 0.02, 0.50 );
		cfg.strictRejectUnknownKind = reader.requireBool( "strict_reject_unknown_kind" );
		const int64_t seedVal =
			reader.requireInt64( "deterministic_default_seed", 0, std::numeric_limits<int64_t>::max() );
		cfg.deterministicDefaultSeed = static_cast<uint64_t>( seedVal );

		if ( auto status = reader.finishStrict(); !status ) {
			return ::engine::core::configErr<StageDirectorConfig>( std::move( status ).error() );
		}
		return ::engine::core::configOk<StageDirectorConfig>( cfg );
	}
};

[[nodiscard]] inline ::engine::core::ConfigResult<const StageDirectorConfig*>
loadStageDirectorConfig( ::engine::core::ConfigRegistry& registry ) {
	return registry.loadEngine<StageDirectorConfig>( StageDirectorConfig::kConfigModulePath );
}

// ============================================================================
// Stage Errors & Diagnostics
// ============================================================================

enum class StageError : uint8_t {
	Ok = 0,
	UnsupportedKind = 1,
	InvalidLaunchArg = 2,
	NotLoaded = 3,
	InvalidParameter = 4,
	SafetyGovernorViolation = 5,
	DeterministicMismatch = 6,
};

[[nodiscard]] constexpr std::string_view stageErrorName( StageError err ) noexcept {
	switch ( err ) {
		case StageError::Ok:
			return "Ok";
		case StageError::UnsupportedKind:
			return "UnsupportedKind";
		case StageError::InvalidLaunchArg:
			return "InvalidLaunchArg";
		case StageError::NotLoaded:
			return "NotLoaded";
		case StageError::InvalidParameter:
			return "InvalidParameter";
		case StageError::SafetyGovernorViolation:
			return "SafetyGovernorViolation";
		case StageError::DeterministicMismatch:
			return "DeterministicMismatch";
	}
	return "Unknown";
}

[[nodiscard]] constexpr int32_t stageErrorToRpcCode( StageError err ) noexcept {
	switch ( err ) {
		case StageError::Ok:
			return 0;
		case StageError::UnsupportedKind:
		case StageError::InvalidLaunchArg:
		case StageError::InvalidParameter:
			return rpc_code::kInvalidParams;
		case StageError::NotLoaded:
			return rpc_code::kUnavailable;
		case StageError::SafetyGovernorViolation:
			return rpc_code::kSafetyRefused;
		case StageError::DeterministicMismatch:
			return rpc_code::kInternalError;
	}
	return rpc_code::kInternalError;
}

struct StageDiagnostic {
	StageError code = StageError::Ok;
	std::string message{};
	std::string rejectedKind{};
	std::vector<std::string> suggestions{};

	[[nodiscard]] bool ok() const noexcept { return code == StageError::Ok; }

	[[nodiscard]] static StageDiagnostic success( std::string msg = {} ) {
		return StageDiagnostic{ StageError::Ok, std::move( msg ), {}, {} };
	}

	[[nodiscard]] static StageDiagnostic failure( StageError err, std::string msg, std::string rejected = {},
												  std::vector<std::string> nearSuggestions = {} ) {
		return StageDiagnostic{ err, std::move( msg ), std::move( rejected ), std::move( nearSuggestions ) };
	}
};

// ============================================================================
// Stage Categories & Canonical Engine Stage Kind Catalog
// ============================================================================

enum class StageCategory : uint8_t {
	Rendering = 0,
	Optics = 1,
	Lighting = 2,
	Weather = 3,
	Fluids = 4,
	Destruction = 5,
	Rigging = 6,
	Crowds = 7,
	Audio = 8,
	AI = 9,
	OpenWorld = 10,
	Shaders = 11,
	CinemaGafferDi = 12,
	ModernFrontier = 13,
	Custom = 14,
};

[[nodiscard]] constexpr std::string_view stageCategoryName( StageCategory category ) noexcept {
	switch ( category ) {
		case StageCategory::Rendering:
			return "Rendering";
		case StageCategory::Optics:
			return "Optics";
		case StageCategory::Lighting:
			return "Lighting";
		case StageCategory::Weather:
			return "Weather";
		case StageCategory::Fluids:
			return "Fluids";
		case StageCategory::Destruction:
			return "Destruction";
		case StageCategory::Rigging:
			return "Rigging";
		case StageCategory::Crowds:
			return "Crowds";
		case StageCategory::Audio:
			return "Audio";
		case StageCategory::AI:
			return "AI";
		case StageCategory::OpenWorld:
			return "OpenWorld";
		case StageCategory::Shaders:
			return "Shaders";
		case StageCategory::CinemaGafferDi:
			return "CinemaGafferDi";
		case StageCategory::ModernFrontier:
			return "ModernFrontier";
		case StageCategory::Custom:
			return "Custom";
	}
	return "Unknown";
}

[[nodiscard]] inline std::optional<StageCategory> parseStageCategory( std::string_view name ) noexcept {
	constexpr std::array<StageCategory, 15> kAllCategories = {
		StageCategory::Rendering, StageCategory::Optics,		 StageCategory::Lighting,
		StageCategory::Weather,	  StageCategory::Fluids,		 StageCategory::Destruction,
		StageCategory::Rigging,	  StageCategory::Crowds,		 StageCategory::Audio,
		StageCategory::AI,		  StageCategory::OpenWorld,		 StageCategory::Shaders,
		StageCategory::CinemaGafferDi, StageCategory::ModernFrontier, StageCategory::Custom,
	};
	for ( const StageCategory cat : kAllCategories ) {
		if ( stageCategoryName( cat ) == name ) {
			return cat;
		}
	}
	return std::nullopt;
}

struct StageKindMetadata {
	std::string kindName{};
	StageCategory category = StageCategory::Rendering;
	std::string title{};
	std::string domainOwner{};
	bool supportsLiveTick = true;
	bool requiresGpu = false;
	uint32_t defaultDurationTicks = 600u;
	bool isCanonical = true;
};

struct CanonicalStageKindSpec {
	std::string_view kindName{};
	StageCategory category = StageCategory::Rendering;
	std::string_view title{};
	std::string_view domainOwner{};
	bool supportsLiveTick = true;
	bool requiresGpu = false;
	uint32_t defaultDurationTicks = 600u;
};

// Complete canonical catalog of all 60 Studio/Stage kinds across all 16 stage subsystems
// (Show, Rails, Lights, StudioLights, People, Objects, Terrain, Figures, Rehearsal, Fields,
// CinemaOptics, GafferDi, EditorialDirector, PredictiveShow, WorldFrontier, VirtualProduction).
inline constexpr size_t kCanonicalStageKindCount = 60u;

inline constexpr std::array<CanonicalStageKindSpec, kCanonicalStageKindCount> kCanonicalStageKindSpecs = { {
	// --- Show / Automation & Modern Frontier (15) --------------------------------------------
	{ "show.zone", StageCategory::ModernFrontier, "Spatial Automation Zone", "show", true, false, 600u },
	{ "show.landmark", StageCategory::ModernFrontier, "Spatial Automation Landmark", "show", true, false, 600u },
	{ "show.marker", StageCategory::ModernFrontier, "Track Automation Marker", "show", true, false, 600u },
	{ "show.rule", StageCategory::ModernFrontier, "Show Trigger Rule", "show", true, false, 600u },
	{ "show.lane", StageCategory::ModernFrontier, "Show Timeline Automation Lane", "show", true, false, 600u },
	{ "show.route", StageCategory::ModernFrontier, "Signal Effect Route", "show", true, false, 600u },
	{ "show.ducker", StageCategory::Audio, "Sidechain Audio and Signal Ducker", "show", true, false, 600u },
	{ "show.goal", StageCategory::Rendering, "Exposure Contrast and LOD Goal Seeker", "show", true, false, 600u },
	{ "show.cue", StageCategory::ModernFrontier, "Master Automation Cue", "show", true, false, 600u },
	{ "show.safety", StageCategory::ModernFrontier, "WCAG and Vestibular Safety Profile", "show", true, false, 600u },
	{ "show.clock", StageCategory::Audio, "Musical Beat and World Time-of-Day Clock", "show", true, false, 600u },
	{ "show.compare", StageCategory::Shaders, "A/B Automation and Look Profile Compare", "show", true, true, 600u },
	{ "show.intent", StageCategory::ModernFrontier, "Directing-by-Intent Semantic Macro", "show", true, false, 600u },
	{ "show.mpc_goal", StageCategory::ModernFrontier, "Receding-Horizon Minimum-Jerk MPC Goal", "show", true, false,
	  600u },
	{ "show.stl_spec", StageCategory::ModernFrontier, "Signal Temporal Logic Robustness Monitor", "show", true, false,
	  600u },

	// --- Camera Tracks & Follow / Rendering (7) ----------------------------------------------
	{ "camera.rail", StageCategory::Rendering, "Camera Spline Track Rail", "camera", true, false, 600u },
	{ "camera.camera", StageCategory::Rendering, "Rail-Mounted Cinema Camera", "camera", true, true, 600u },
	{ "camera.lane", StageCategory::Rendering, "Camera Parameter Automation Lane", "camera", true, false, 600u },
	{ "camera.zone", StageCategory::Rendering, "Camera Spatial Automation Volume", "camera", true, false, 600u },
	{ "camera.marker", StageCategory::Rendering, "Camera Track Marker", "camera", true, false, 600u },
	{ "camera.rule", StageCategory::Rendering, "Camera Automation Trigger Rule", "camera", true, false, 600u },
	{ "camera.binding", StageCategory::Rendering, "Camera Effect Channel Binding", "camera", true, false, 600u },

	// --- Lighting Tracks & Photometric Studio Lights (7) -------------------------------------
	{ "light.light", StageCategory::Lighting, "Automated Lighting Track Rig", "light", true, true, 600u },
	{ "light.lane", StageCategory::Lighting, "Lighting Parameter Automation Lane", "light", true, false, 600u },
	{ "light.zone", StageCategory::Lighting, "Lighting Spatial Automation Volume", "light", true, false, 600u },
	{ "light.rule", StageCategory::Lighting, "Lighting Automation Trigger Rule", "light", true, false, 600u },
	{ "light.binding", StageCategory::Lighting, "Lighting Effect Channel Binding", "light", true, false, 600u },
	{ "light.cue", StageCategory::Lighting, "DMX Stage Lighting Cue", "light", true, false, 600u },
	{ "light.studio_light", StageCategory::Lighting, "Physical Photometric Studio Light", "light", true, true, 600u },

	// --- AI & Crowd Choreography (7) ---------------------------------------------------------
	{ "people.path", StageCategory::AI, "Choreography Waypoint Path", "people", true, false, 600u },
	{ "people.mark", StageCategory::AI, "Actor Blocking Mark", "people", true, false, 600u },
	{ "people.actor", StageCategory::AI, "Choreographed Stage Actor", "people", true, false, 600u },
	{ "people.beat", StageCategory::Crowds, "Synchronized Multi-Actor Blocking Beat", "people", true, false, 600u },
	{ "people.formation", StageCategory::Crowds, "Crowd Formation Group", "people", true, false, 600u },
	{ "people.pair", StageCategory::Crowds, "Paired Actor Choreography Beat", "people", true, false, 600u },
	{ "people.rule", StageCategory::AI, "Encounter Choreography Trigger Rule", "people", true, false, 600u },

	// --- OpenWorld, Volumetric Terrain, Weather, Fluids & Destruction (6) --------------------
	{ "world.object", StageCategory::OpenWorld, "World Placement Asset Object", "world", true, true, 600u },
	{ "world.ground", StageCategory::OpenWorld, "Volumetric Terrain Base Ground", "world", true, true, 600u },
	{ "world.terrain", StageCategory::Destruction, "Volumetric SDF Terrain CSG Brush", "world", true, true, 600u },
	{ "world.weather_front", StageCategory::Weather, "Atmospheric Weather Front", "world", true, true, 600u },
	{ "world.hydrology", StageCategory::Fluids, "Hydrological Water Channel", "world", true, true, 600u },
	{ "world.decay_zone", StageCategory::Destruction, "Multi-Scale Physical Decay and Aging Zone", "world", true, true,
	  600u },

	// --- Procedural Rigging & Full-Body IK (2) -----------------------------------------------
	{ "figure.body", StageCategory::Rigging, "Procedural AutoRig Articulated Body", "figure", true, false, 600u },
	{ "figure.pose", StageCategory::Rigging, "Full-Body IK Keyed Figure Pose", "figure", true, false, 600u },

	// --- Rehearsal Signal & Event Injection (2) ----------------------------------------------
	{ "try.signal", StageCategory::Audio, "Rehearsal Input Signal Curve", "try", true, false, 600u },
	{ "try.event", StageCategory::Audio, "Rehearsal Discrete Event Injection", "try", true, false, 600u },

	// --- Physical Field Bus Continuum Sources, Events & Probes (7) ---------------------------
	{ "fields.velocityPressure", StageCategory::Fluids, "Field Bus Velocity and Pressure Source", "fields", true, true,
	  600u },
	{ "fields.surfaceLiquid", StageCategory::Fluids, "Field Bus Surface Liquid Film Source", "fields", true, true,
	  600u },
	{ "fields.thermalPhase", StageCategory::Weather, "Field Bus Thermal and Phase Source", "fields", true, true, 600u },
	{ "fields.porousSubstrate", StageCategory::Shaders, "Field Bus Porous Substrate Source", "fields", true, true,
	  600u },
	{ "fields.deposit", StageCategory::Fluids, "Field Bus Surface Deposit Event", "fields", true, false, 600u },
	{ "fields.impulse", StageCategory::Destruction, "Field Bus Pressure Impulse Event", "fields", true, false, 600u },
	{ "fields.probe", StageCategory::OpenWorld, "Field Bus Multi-Port Spatial Probe", "fields", true, false, 600u },

	// --- Cinema Wave-Optics & Photochemical Sensor (2) ---------------------------------------
	{ "lens.wave_optics", StageCategory::Optics, "Wave-Optics Multi-Element Cinema Lens", "lens", true, true, 600u },
	{ "sensor.photochem", StageCategory::Optics, "Photochemical Film Sensor and Print", "sensor", true, true, 600u },

	// --- Master Gaffer, DI Color Finishing, Editorial & Virtual Production (5) ---------------
	{ "gaffer.rig", StageCategory::CinemaGafferDi, "Master Gaffer Portrait Lighting Rig", "gaffer", true, true, 600u },
	{ "gaffer.negative_fill", StageCategory::CinemaGafferDi, "Duvetyne Negative-Fill Occlusion Flag", "gaffer", true,
	  true, 600u },
	{ "di.power_window", StageCategory::CinemaGafferDi, "World-Tracked 3D DI Color Power Window", "di", true, true,
	  600u },
	{ "director.editorial", StageCategory::CinemaGafferDi, "Autonomous Multi-Cam Editorial Director", "director", true,
	  false, 600u },
	{ "vp.livelink", StageCategory::CinemaGafferDi, "Virtual Production SMPTE 12M and sACN LiveLink", "vp", true, false,
	  600u },
} };

[[nodiscard]] constexpr std::span<const CanonicalStageKindSpec> canonicalStageKindSpecs() noexcept {
	return std::span<const CanonicalStageKindSpec>( kCanonicalStageKindSpecs.data(), kCanonicalStageKindSpecs.size() );
}

// ============================================================================
// Launch Option (--stage <kind>, --stage-seed <n>, --stage-ticks <n>)
// ============================================================================

struct StageLaunchOption {
	bool requested = false;
	std::string stageKind{};
	uint64_t seed = 1337ull;
	bool hasExplicitSeed = false;
	uint32_t tickCount = 0u;
	bool hasExplicitTickCount = false;
	std::string paramsJson = "{}";
};

// ============================================================================
// Deterministic Per-Tick Performing Stage Outputs
// ============================================================================

struct StageVec3 {
	double x = 0.0;
	double y = 0.0;
	double z = 0.0;

	[[nodiscard]] constexpr bool operator==( const StageVec3& ) const noexcept = default;
};

struct StageCameraPose {
	StageVec3 positionCm{ 0.0, -350.0, 160.0 };
	StageVec3 lookAtCm{ 0.0, 0.0, 150.0 };
	double focalLengthMm = 50.0;
	double apertureTStop = 2.0;
	double focusDistanceM = 3.5;
	double dutchRollDeg = 0.0;
	double fovWarpFactor = 1.0;
	double handheldTrauma01 = 0.0;
	double exposureBiasEv = 0.0;
	double anamorphicSqueeze = 1.0;
	uint32_t activeCameraRigIndex = 1u;
	bool lineOfActionCompliant = true;
};

struct StageLightChannelState {
	double dimmer01 = 1.0;
	double commandedDimmer01 = 1.0;
	double luminanceNits = 160.0;
	double colorTemperatureK = 5600.0;
	double strobeRateHz = 0.0;
	double commandedStrobeRateHz = 0.0;
	StageVec3 positionCm{ 180.0, -220.0, 260.0 };
	StageVec3 linearColorRgb{ 1.0, 1.0, 1.0 };
};

struct StageLightingState {
	StageLightChannelState key{};
	StageLightChannelState fill{};
	StageLightChannelState rim{};
	double portraitKeyToFillRatio = 2.5;
	double negativeFillOcclusion01 = 0.0;
	double compositeRelativeLuminance01 = 0.5;
	double commandedRelativeLuminance01 = 0.5;
	double diPowerWindowLumaIre = 50.0;
};

struct StageWeatherState {
	double windSpeedMps = 3.0;
	double windAzimuthDeg = 25.0;
	double cloudCover01 = 0.25;
	double rainRateMmHr = 0.0;
	double temperatureC = 18.0;
	double relativeHumidity01 = 0.55;
	double fogExtinctionPerM = 0.0005;
	double visibilityM = 6000.0;
	double hydrologyDischargeM3S = 0.0;
	double surfaceLiquidFilmMm = 0.0;
};

struct StageMaterialDecayState {
	uint32_t decayMechanismId = 0u;
	double ageYears = 0.0;
	double moisture01 = 0.0;
	double roughnessDelta = 0.0;
	double erosionDepthMm = 0.0;
	double porosity01 = 0.0;
	double thermalStressK = 0.0;
	double fractureDamage01 = 0.0;
};

struct StageRiggingAndCrowdState {
	uint32_t activeActorCount = 0u;
	double ikPelvisHeightCm = 94.0;
	double ikSolveErrorMm = 0.0;
	double formationCohesion01 = 1.0;
	double audioSidechainGainDb = 0.0;
	double beatPhase01 = 0.0;
	double stlRobustness = 1.0;
	uint64_t smpteFrameNumber = 0ull;
};

struct StagePhotosensitiveAudit {
	bool governorEnabled = true;
	bool flashClampedThisTick = false;
	bool strobeClampedThisTick = false;
	bool luminanceTransitionDetected = false;
	bool wcagCompliant = true;
	bool inputStimulusViolated = false;
	double maxAllowedFlashesPerSec = 3.0;
	double luminanceDeltaThreshold = 0.1;
	double commandedStrobeRateHz = 0.0;
	double effectiveStrobeRateHz = 0.0;
	double windowFlashesPerSec = 0.0;
	double peakFlashesPerSec = 0.0;
	double commandedWindowFlashesPerSec = 0.0;
	double peakCommandedFlashesPerSec = 0.0;
	uint32_t transitionsInLastSecond = 0u;
	uint32_t totalSafetyInterventions = 0u;
	uint32_t strobeClampCount = 0u;
	uint32_t flashClampCount = 0u;
	uint32_t firstInterventionTick = 0u;
	std::string summary{};
};

struct StageTickFrameOutput {
	std::string stageKind{};
	StageCategory category = StageCategory::Rendering;
	uint64_t seed = 1337ull;
	uint64_t tickIndex = 0ull;
	double elapsedSeconds = 0.0;
	double dtSeconds = 0.0;
	StageCameraPose camera{};
	StageLightingState lighting{};
	StageWeatherState weather{};
	StageMaterialDecayState materialDecay{};
	StageRiggingAndCrowdState riggingAndCrowd{};
	StagePhotosensitiveAudit safetyAudit{};
	uint64_t frameStateHash = 0ull;
};

// ============================================================================
// Extensible Custom Stage Evaluation Hook
// ============================================================================

struct StageEvalContext {
	std::string_view stageKind{};
	StageCategory category = StageCategory::Custom;
	uint64_t seed = 1337ull;
	uint64_t tickIndex = 0ull;
	double elapsedSeconds = 0.0;
	double dtSeconds = 0.0;
	uint64_t deterministicSample64 = 0ull;
	double deterministicUnit01 = 0.0;
	std::string_view paramsJson{};
};

using StageEvaluatorFn = std::function<void( const StageEvalContext&, StageTickFrameOutput& )>;

// ============================================================================
// Remote JSON-RPC Response Envelope
// ============================================================================

struct StageRemoteRpcResponse {
	bool ok = false;
	int32_t errorCode = 0;
	StageError stageError = StageError::Ok;
	std::string errorMessage{};
	std::string resultJson{};
	std::string envelopeJson{};
};

} // namespace engine::stage
