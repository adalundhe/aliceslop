#pragma once
#ifndef ORRA_ENGINE_CORE_AUTOMATION_UNIVERSAL_AUTOMATION_DIRECTOR_H_INCLUDED
#define ORRA_ENGINE_CORE_AUTOMATION_UNIVERSAL_AUTOMATION_DIRECTOR_H_INCLUDED

// Pure C++20 trivially-copyable PODs, enums, parameter traits, 12-domain port
// envelopes, 4-pillar descriptors, MasterCue & look-ahead horizon records,
// signal-processing & goal-seeker specs, safety governor telemetry, GGPO
// rollback snapshot, persistence delta, and remote/VM command packets for
// OrraMetal's UniversalAutomationDirector.
//
// Zero Objective-C, Metal, or Game dependencies.
// World space: right-handed Z-up (+Z up, +X forward, +Y left), centimetres (cm).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string_view>
#include <type_traits>

namespace engine::core::automation {

inline constexpr double kAutomationPi = 3.14159265358979323846;
inline constexpr float kAutomationPiF = 3.14159265358979323846f;
inline constexpr float kAutomationTwoPiF = 6.28318530717958647692f;
inline constexpr float kAutomationDegToRad = kAutomationPiF / 180.0f;
inline constexpr float kAutomationRadToDeg = 180.0f / kAutomationPiF;
inline constexpr uint32_t kInvalidAutomationHandle = 0xFFFFFFFFu;
inline constexpr uint32_t kMaxCustomEffectSlots = 16u;
inline constexpr uint32_t kMaxVolumeParamTargets = 8u;
inline constexpr uint32_t kMaxCorridorControlPoints = 16u;
inline constexpr uint32_t kMaxAttentionCandidates = 16u;
inline constexpr uint32_t kMaxSafetyFlashTimestamps = 64u;
inline constexpr uint32_t kMaxRollbackVolumes = 64u;
inline constexpr uint32_t kMaxRollbackMarkers = 64u;
inline constexpr uint32_t kMaxRollbackTriggers = 64u;
inline constexpr uint32_t kMaxRollbackActiveActions = 32u;
inline constexpr uint32_t kMaxRollbackEffectRoutes = 64u;
inline constexpr uint32_t kMaxRollbackDuckers = 16u;
inline constexpr uint32_t kMaxRollbackGoalSeekers = 16u;
inline constexpr uint32_t kMaxRollbackActiveCues = 16u;
inline constexpr uint32_t kMaxRollbackRemoteOverrides = 32u;
inline constexpr uint32_t kMaxPersistenceBlackboardEntries = 32u;
inline constexpr uint32_t kMaxAbProfileEntries = 16u;
inline constexpr uint32_t kMaxPrefetchTargetsPerFrame = 16u;
inline constexpr uint32_t kPersistenceWireMagic = 0x4441524Fu; // 'ORAD'
inline constexpr uint16_t kPersistenceWireVersion = 1u;
inline constexpr uint32_t kRollbackSnapshotMagic = 0x5341524Fu; // 'ORAS'
inline constexpr uint16_t kRollbackSnapshotVersion = 1u;

// Deterministic FNV-1a hashes for zero-allocation integer-keyed runtime IDs.
[[nodiscard]] constexpr uint32_t hashAutomationId32( std::string_view text ) noexcept {
	uint32_t h = 2166136261u;
	for ( const char ch : text ) {
		h ^= static_cast<uint32_t>( static_cast<unsigned char>( ch ) );
		h *= 16777619u;
	}
	return h;
}

[[nodiscard]] constexpr uint64_t hashAutomationId64( std::string_view text ) noexcept {
	uint64_t h = 14695981039346656037ull;
	for ( const char ch : text ) {
		h ^= static_cast<uint64_t>( static_cast<unsigned char>( ch ) );
		h *= 1099511628211ull;
	}
	return h;
}

[[nodiscard]] inline uint64_t fnv1a64Bytes( uint64_t seed, const void* data, size_t sizeBytes ) noexcept {
	const auto* bytes = static_cast<const uint8_t*>( data );
	uint64_t h = seed;
	for ( size_t i = 0u; i < sizeBytes; ++i ) {
		h ^= static_cast<uint64_t>( bytes[i] );
		h *= 1099511628211ull;
	}
	return h;
}

[[nodiscard]] inline uint64_t fnv1a64Float( uint64_t seed, float v ) noexcept {
	const float canonical = ( v == 0.0f ) ? 0.0f : v;
	uint32_t bits = 0u;
	std::memcpy( &bits, &canonical, sizeof( bits ) );
	return fnv1a64Bytes( seed, &bits, sizeof( bits ) );
}

[[nodiscard]] inline uint64_t fnv1a64Double( uint64_t seed, double v ) noexcept {
	const double canonical = ( v == 0.0 ) ? 0.0 : v;
	uint64_t bits = 0ull;
	std::memcpy( &bits, &canonical, sizeof( bits ) );
	return fnv1a64Bytes( seed, &bits, sizeof( bits ) );
}

// Portable Pure C++20 Math PODs (Zero Padding, Cross-Platform Deterministic)
struct Vec3f {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;

	[[nodiscard]] constexpr bool operator==( const Vec3f& ) const noexcept = default;
};
static_assert( sizeof( Vec3f ) == 12u );
static_assert( std::is_trivially_copyable_v<Vec3f> && std::is_standard_layout_v<Vec3f> );

struct Quatf {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
	float w = 1.0f;

	[[nodiscard]] constexpr bool operator==( const Quatf& ) const noexcept = default;
};
static_assert( sizeof( Quatf ) == 16u );
static_assert( std::is_trivially_copyable_v<Quatf> && std::is_standard_layout_v<Quatf> );

[[nodiscard]] constexpr float clamp01( float v ) noexcept {
	return !( v > 0.0f ) ? 0.0f : ( v > 1.0f ? 1.0f : v );
}

[[nodiscard]] constexpr float clampF( float v, float lo, float hi ) noexcept {
	return !( v > lo ) ? lo : ( v > hi ? hi : v );
}

[[nodiscard]] constexpr float lerpF( float a, float b, float t ) noexcept {
	return a + ( b - a ) * t;
}

[[nodiscard]] constexpr float smoothstep01( float x ) noexcept {
	const float t = clamp01( x );
	return t * t * ( 3.0f - 2.0f * t );
}

[[nodiscard]] inline bool isFinite3( Vec3f v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

[[nodiscard]] inline bool isFiniteQuat( Quatf q ) noexcept {
	return std::isfinite( q.x ) && std::isfinite( q.y ) && std::isfinite( q.z ) && std::isfinite( q.w );
}

[[nodiscard]] constexpr Vec3f vecAdd( Vec3f a, Vec3f b ) noexcept {
	return Vec3f{ a.x + b.x, a.y + b.y, a.z + b.z };
}

[[nodiscard]] constexpr Vec3f vecSub( Vec3f a, Vec3f b ) noexcept {
	return Vec3f{ a.x - b.x, a.y - b.y, a.z - b.z };
}

[[nodiscard]] constexpr Vec3f vecScale( Vec3f a, float s ) noexcept {
	return Vec3f{ a.x * s, a.y * s, a.z * s };
}

[[nodiscard]] constexpr float vecDot( Vec3f a, Vec3f b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] constexpr float vecLenSq( Vec3f a ) noexcept {
	return vecDot( a, a );
}

[[nodiscard]] inline float vecLen( Vec3f a ) noexcept {
	return std::sqrt( vecLenSq( a ) );
}

[[nodiscard]] inline float vecDist( Vec3f a, Vec3f b ) noexcept {
	return vecLen( vecSub( a, b ) );
}

[[nodiscard]] inline Quatf quatFromAxisAngle( Vec3f axis, float angleRad ) noexcept {
	const float len = vecLen( axis );
	if ( !std::isfinite( len ) || len <= 1e-7f || !std::isfinite( angleRad ) ) {
		return Quatf{ 0.0f, 0.0f, 0.0f, 1.0f };
	}
	const float half = 0.5f * angleRad;
	const float s = std::sin( half ) / len;
	return Quatf{ axis.x * s, axis.y * s, axis.z * s, std::cos( half ) };
}

[[nodiscard]] inline Vec3f quatInverseRotate( Quatf q, Vec3f v ) noexcept {
	const float normSq = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	if ( !std::isfinite( normSq ) || normSq <= 1e-12f ) {
		return v;
	}
	const float invNorm = 1.0f / std::sqrt( normSq );
	const float qx = -q.x * invNorm;
	const float qy = -q.y * invNorm;
	const float qz = -q.z * invNorm;
	const float qw = q.w * invNorm;

	const float tx = 2.0f * ( qy * v.z - qz * v.y );
	const float ty = 2.0f * ( qz * v.x - qx * v.z );
	const float tz = 2.0f * ( qx * v.y - qy * v.x );
	return Vec3f{
		v.x + qw * tx + ( qy * tz - qz * ty ),
		v.y + qw * ty + ( qz * tx - qx * tz ),
		v.z + qw * tz + ( qx * ty - qy * tx ),
	};
}

// 12 Engine Domains & Unified Parameter Catalog
enum class AutomationDomain : uint8_t {
	ChoreographyAndTracks = 0u,
	VirtualProductionAndOptics = 1u,
	WaveOpticsGiSkyClouds = 2u,
	StreamingLodAndPacer = 3u,
	AiSensesMindNemesisCrowds = 4u,
	BiomechanicsPhysiologyFacs = 5u,
	CombatHitStopAndBlasts = 6u,
	WorldContinuumEmCollapse = 7u,
	AcousticsVocalFoleyMusic = 8u,
	MaterialsDecayExoticSensor = 9u,
	GameplayHapticsSafety = 10u,
	SyncPersistenceRemoteDag = 11u,
	Count = 12u,
};

inline constexpr size_t kAutomationDomainCount = static_cast<size_t>( AutomationDomain::Count );
inline constexpr uint16_t kAllAutomationDomainsMask =
	static_cast<uint16_t>( ( 1u << kAutomationDomainCount ) - 1u );

[[nodiscard]] constexpr uint16_t domainBit( AutomationDomain domain ) noexcept {
	const uint32_t idx = static_cast<uint32_t>( domain );
	return ( idx < kAutomationDomainCount ) ? static_cast<uint16_t>( 1u << idx ) : uint16_t( 0u );
}

enum class AutomationParamId : uint16_t {
	// Domain 1: Choreography & Tracks
	CameraFocusDistanceM = 0u,
	CameraFocalLengthMm = 1u,
	CameraApertureFStop = 2u,
	CameraExposureBiasEv = 3u,
	CameraDutchRollDeg = 4u,
	CameraFovWarpFactor = 5u,
	CameraHandheldTrauma01 = 6u,
	CameraTrackSpeedMult = 7u,
	LightingKeyDimmer01 = 8u,
	LightingFillDimmer01 = 9u,
	LightingRimDimmer01 = 10u,
	LightingNegativeFill01 = 11u,
	LightingCctKelvin = 12u,
	LightingStrobeRateHz = 13u,
	LightingPendulumImpulse = 14u,
	NpcBlockingSpeedScale = 15u,
	EncounterIntensity01 = 16u,

	// Domain 2: ILM Virtual Production & Multi-Element Optics
	LedWallRotationDeg = 17u,
	LedWallBrightnessScale = 18u,
	LedCeilingSoftbox01 = 19u,
	HeroEyeCatchlightBoost = 20u,
	HeroRimAccent01 = 21u,
	HeroSssScatterScale = 22u,
	LensAnamorphicBreathing01 = 23u,
	LensPetzvalSwirl01 = 24u,
	LensGlareIntensity01 = 25u,
	CinemaHalation01 = 26u,
	CinemaFilmGrain01 = 27u,
	CinemaDualIsoGainEv = 28u,
	FilterPolarizerAngleDeg = 29u,
	FilterProMist01 = 30u,
	FilterAnamorphicStreak01 = 31u,

	// Domain 3: Wave-Optics, GI, Sky, Clouds & Temporal Hygiene
	GlintPolarizerAngleDeg = 32u,
	VrsFoveationStrength01 = 33u,
	NubisCloudCoverage01 = 34u,
	NubisGodRayGapAlign01 = 35u,
	SkyOzoneScale = 36u,
	SkyTurbidity = 37u,
	SkyAuroraIntensity01 = 38u,
	GiFastAdaptationRate = 39u,
	TemporalHistoryResetFlag = 40u,

	// Domain 4: Streaming, LOD & Frame Pacing
	StreamPrefetchRadiusM = 41u,
	ClusterLodBias = 42u,
	DynamicResScale = 43u,
	FramePacerTargetFps = 44u,
	PsoWarmPriorityMask = 45u,

	// Domain 5: 5-Sense AI, Mind, Nemesis & Crowds
	AiSightVisibilityMult = 46u,
	AiHearingMaskingDb = 47u,
	AiSmellPlumeGain = 48u,
	AiSuspicionBias = 49u,
	AiCrowdPanicWave01 = 50u,
	AiNemesisPresence01 = 51u,

	// Domain 6: Biomechanics, Physiology, Pupillary Reflex, FACS & Ragdoll
	PupilDiameterMm = 52u,
	FacsIntensityScale = 53u,
	FacsBrowFurrow01 = 54u,
	FacsBlinkRateHz = 55u,
	SweatSheen01 = 56u,
	CreatureGaitTempoMult = 57u,
	SteppedAnimationRateFps = 58u,
	RagdollStumbleImpulseNs = 59u,

	// Domain 7: Combat Choreography, Hit-Stop, Ballistics & Explosions
	CombatTimeDilation = 60u,
	HitStopRemainingMs = 61u,
	ActionPhaseLockWeight01 = 62u,
	BlastShockwaveFanout01 = 63u,
	BloodSplatterRateScale = 64u,

	// Domain 8: Ocean, Terrain, Continuum, Vehicles, EM & Structural Collapse
	OceanBeaufortScale = 65u,
	TerrainBekkerSoftening01 = 66u,
	MpmThermalMeltFreeze = 67u,
	PowerGridVoltage01 = 68u,
	EmArcDischarge01 = 69u,
	MachineryWinchSpeedMps = 70u,
	StructuralDecayRateKt = 71u,
	CollapseTrigger01 = 72u,

	// Domain 9: Hardware RT Acoustics, Vocal Synth, Foley & Generative Music
	AcousticPortalAperture01 = 73u,
	AcousticRt60Scale = 74u,
	VocalBreathiness01 = 75u,
	FoleyWetMossBlend01 = 76u,
	MusicIntensity01 = 77u,
	MusicStemMasterGain01 = 78u,
	MusicTargetSectionId = 79u,
	AudioMediumSubmersion01 = 80u,
	AudioMasterPeakSplDb = 81u,

	// Domain 10: Materials, Seepage/Decay Timelapses, Exotic Color & Multi-Sensor Vision
	MaterialDecayTimelapseMult = 82u,
	SurfaceWetnessAccel = 83u,
	ExoticEmulsionBlend01 = 84u,
	ExoticEmulsionPresetId = 85u,
	MultiSensorModeId = 86u,
	MultiSensorSweep01 = 87u,
	VolumetricBeamIntensity01 = 88u,
	EnergyShieldRipple01 = 89u,

	// Domain 11: Broad Gameplay, Haptics, Accessibility & Hard Safety Governor
	GasStatusIntensity01 = 90u,
	PuzzleMechanismSignal01 = 91u,
	HapticRumbleIntensity01 = 92u,
	AdaptiveTriggerResist01 = 93u,
	DiegeticUiOpacity01 = 94u,
	CvdDaltonizeStrength01 = 95u,

	// Domain 12: Rollback Sync, Persistence, Remote Desk, VM & OrraDag A/B
	TakeCaptureActive01 = 96u,
	AbProfileBlend01 = 97u,

	Count = 98u,
};

inline constexpr size_t kAutomationParamCount = static_cast<size_t>( AutomationParamId::Count );

struct AutomationParamTraits {
	AutomationDomain domain = AutomationDomain::ChoreographyAndTracks;
	float minValue = 0.0f;
	float maxValue = 1.0f;
	float defaultValue = 0.0f;
	bool blendInDiopters = false;
	bool blendInLogStops = false;
};

[[nodiscard]] constexpr AutomationParamTraits automationParamTraits( AutomationParamId id ) noexcept {
	switch ( id ) {
		case AutomationParamId::CameraFocusDistanceM:
			return { AutomationDomain::ChoreographyAndTracks, 0.05f, 10000.0f, 3.5f, true, false };
		case AutomationParamId::CameraFocalLengthMm:
			return { AutomationDomain::ChoreographyAndTracks, 8.0f, 600.0f, 35.0f, false, true };
		case AutomationParamId::CameraApertureFStop:
			return { AutomationDomain::ChoreographyAndTracks, 0.7f, 64.0f, 2.8f, false, true };
		case AutomationParamId::CameraExposureBiasEv:
			return { AutomationDomain::ChoreographyAndTracks, -12.0f, 12.0f, 0.0f, false, false };
		case AutomationParamId::CameraDutchRollDeg:
			return { AutomationDomain::ChoreographyAndTracks, -180.0f, 180.0f, 0.0f, false, false };
		case AutomationParamId::CameraFovWarpFactor:
			return { AutomationDomain::ChoreographyAndTracks, 0.5f, 2.0f, 1.0f, false, false };
		case AutomationParamId::CameraHandheldTrauma01:
			return { AutomationDomain::ChoreographyAndTracks, 0.0f, 2.0f, 0.0f, false, false };
		case AutomationParamId::CameraTrackSpeedMult:
			return { AutomationDomain::ChoreographyAndTracks, 0.0f, 20.0f, 1.0f, false, false };
		case AutomationParamId::LightingKeyDimmer01:
			return { AutomationDomain::ChoreographyAndTracks, 0.0f, 4.0f, 1.0f, false, false };
		case AutomationParamId::LightingFillDimmer01:
			return { AutomationDomain::ChoreographyAndTracks, 0.0f, 4.0f, 0.5f, false, false };
		case AutomationParamId::LightingRimDimmer01:
			return { AutomationDomain::ChoreographyAndTracks, 0.0f, 6.0f, 0.5f, false, false };
		case AutomationParamId::LightingNegativeFill01:
			return { AutomationDomain::ChoreographyAndTracks, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::LightingCctKelvin:
			return { AutomationDomain::ChoreographyAndTracks, 1500.0f, 25000.0f, 5600.0f, false, false };
		case AutomationParamId::LightingStrobeRateHz:
			return { AutomationDomain::ChoreographyAndTracks, 0.0f, 60.0f, 0.0f, false, false };
		case AutomationParamId::LightingPendulumImpulse:
			return { AutomationDomain::ChoreographyAndTracks, -10.0f, 10.0f, 0.0f, false, false };
		case AutomationParamId::NpcBlockingSpeedScale:
			return { AutomationDomain::ChoreographyAndTracks, 0.0f, 5.0f, 1.0f, false, false };
		case AutomationParamId::EncounterIntensity01:
			return { AutomationDomain::ChoreographyAndTracks, 0.0f, 1.0f, 0.0f, false, false };

		case AutomationParamId::LedWallRotationDeg:
			return { AutomationDomain::VirtualProductionAndOptics, -180.0f, 180.0f, 0.0f, false, false };
		case AutomationParamId::LedWallBrightnessScale:
			return { AutomationDomain::VirtualProductionAndOptics, 0.0f, 4.0f, 1.0f, false, false };
		case AutomationParamId::LedCeilingSoftbox01:
			return { AutomationDomain::VirtualProductionAndOptics, 0.0f, 2.0f, 0.5f, false, false };
		case AutomationParamId::HeroEyeCatchlightBoost:
			return { AutomationDomain::VirtualProductionAndOptics, 0.0f, 4.0f, 1.0f, false, false };
		case AutomationParamId::HeroRimAccent01:
			return { AutomationDomain::VirtualProductionAndOptics, 0.0f, 2.0f, 0.35f, false, false };
		case AutomationParamId::HeroSssScatterScale:
			return { AutomationDomain::VirtualProductionAndOptics, 0.2f, 3.0f, 1.0f, false, false };
		case AutomationParamId::LensAnamorphicBreathing01:
			return { AutomationDomain::VirtualProductionAndOptics, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::LensPetzvalSwirl01:
			return { AutomationDomain::VirtualProductionAndOptics, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::LensGlareIntensity01:
			return { AutomationDomain::VirtualProductionAndOptics, 0.0f, 2.0f, 0.15f, false, false };
		case AutomationParamId::CinemaHalation01:
			return { AutomationDomain::VirtualProductionAndOptics, 0.0f, 2.0f, 0.1f, false, false };
		case AutomationParamId::CinemaFilmGrain01:
			return { AutomationDomain::VirtualProductionAndOptics, 0.0f, 2.0f, 0.15f, false, false };
		case AutomationParamId::CinemaDualIsoGainEv:
			return { AutomationDomain::VirtualProductionAndOptics, -4.0f, 6.0f, 0.0f, false, false };
		case AutomationParamId::FilterPolarizerAngleDeg:
			return { AutomationDomain::VirtualProductionAndOptics, 0.0f, 180.0f, 0.0f, false, false };
		case AutomationParamId::FilterProMist01:
			return { AutomationDomain::VirtualProductionAndOptics, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::FilterAnamorphicStreak01:
			return { AutomationDomain::VirtualProductionAndOptics, 0.0f, 1.0f, 0.0f, false, false };

		case AutomationParamId::GlintPolarizerAngleDeg:
			return { AutomationDomain::WaveOpticsGiSkyClouds, 0.0f, 180.0f, 0.0f, false, false };
		case AutomationParamId::VrsFoveationStrength01:
			return { AutomationDomain::WaveOpticsGiSkyClouds, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::NubisCloudCoverage01:
			return { AutomationDomain::WaveOpticsGiSkyClouds, 0.0f, 1.0f, 0.4f, false, false };
		case AutomationParamId::NubisGodRayGapAlign01:
			return { AutomationDomain::WaveOpticsGiSkyClouds, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::SkyOzoneScale:
			return { AutomationDomain::WaveOpticsGiSkyClouds, 0.0f, 4.0f, 1.0f, false, false };
		case AutomationParamId::SkyTurbidity:
			return { AutomationDomain::WaveOpticsGiSkyClouds, 1.0f, 20.0f, 2.5f, false, false };
		case AutomationParamId::SkyAuroraIntensity01:
			return { AutomationDomain::WaveOpticsGiSkyClouds, 0.0f, 2.0f, 0.0f, false, false };
		case AutomationParamId::GiFastAdaptationRate:
			return { AutomationDomain::WaveOpticsGiSkyClouds, 0.05f, 20.0f, 1.0f, false, false };
		case AutomationParamId::TemporalHistoryResetFlag:
			return { AutomationDomain::WaveOpticsGiSkyClouds, 0.0f, 1.0f, 0.0f, false, false };

		case AutomationParamId::StreamPrefetchRadiusM:
			return { AutomationDomain::StreamingLodAndPacer, 10.0f, 2000.0f, 150.0f, false, false };
		case AutomationParamId::ClusterLodBias:
			return { AutomationDomain::StreamingLodAndPacer, -2.0f, 4.0f, 0.0f, false, false };
		case AutomationParamId::DynamicResScale:
			return { AutomationDomain::StreamingLodAndPacer, 0.5f, 1.0f, 1.0f, false, false };
		case AutomationParamId::FramePacerTargetFps:
			return { AutomationDomain::StreamingLodAndPacer, 24.0f, 120.0f, 60.0f, false, false };
		case AutomationParamId::PsoWarmPriorityMask:
			return { AutomationDomain::StreamingLodAndPacer, 0.0f, 65535.0f, 0.0f, false, false };

		case AutomationParamId::AiSightVisibilityMult:
			return { AutomationDomain::AiSensesMindNemesisCrowds, 0.05f, 2.0f, 1.0f, false, false };
		case AutomationParamId::AiHearingMaskingDb:
			return { AutomationDomain::AiSensesMindNemesisCrowds, 0.0f, 90.0f, 0.0f, false, false };
		case AutomationParamId::AiSmellPlumeGain:
			return { AutomationDomain::AiSensesMindNemesisCrowds, 0.0f, 4.0f, 1.0f, false, false };
		case AutomationParamId::AiSuspicionBias:
			return { AutomationDomain::AiSensesMindNemesisCrowds, -1.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::AiCrowdPanicWave01:
			return { AutomationDomain::AiSensesMindNemesisCrowds, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::AiNemesisPresence01:
			return { AutomationDomain::AiSensesMindNemesisCrowds, 0.0f, 1.0f, 0.0f, false, false };

		case AutomationParamId::PupilDiameterMm:
			return { AutomationDomain::BiomechanicsPhysiologyFacs, 1.5f, 9.0f, 4.2f, false, false };
		case AutomationParamId::FacsIntensityScale:
			return { AutomationDomain::BiomechanicsPhysiologyFacs, 0.0f, 2.0f, 1.0f, false, false };
		case AutomationParamId::FacsBrowFurrow01:
			return { AutomationDomain::BiomechanicsPhysiologyFacs, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::FacsBlinkRateHz:
			return { AutomationDomain::BiomechanicsPhysiologyFacs, 0.05f, 2.0f, 0.25f, false, false };
		case AutomationParamId::SweatSheen01:
			return { AutomationDomain::BiomechanicsPhysiologyFacs, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::CreatureGaitTempoMult:
			return { AutomationDomain::BiomechanicsPhysiologyFacs, 0.1f, 3.0f, 1.0f, false, false };
		case AutomationParamId::SteppedAnimationRateFps:
			return { AutomationDomain::BiomechanicsPhysiologyFacs, 0.0f, 60.0f, 0.0f, false, false };
		case AutomationParamId::RagdollStumbleImpulseNs:
			return { AutomationDomain::BiomechanicsPhysiologyFacs, 0.0f, 500.0f, 0.0f, false, false };

		case AutomationParamId::CombatTimeDilation:
			return { AutomationDomain::CombatHitStopAndBlasts, 0.01f, 2.0f, 1.0f, false, false };
		case AutomationParamId::HitStopRemainingMs:
			return { AutomationDomain::CombatHitStopAndBlasts, 0.0f, 500.0f, 0.0f, false, false };
		case AutomationParamId::ActionPhaseLockWeight01:
			return { AutomationDomain::CombatHitStopAndBlasts, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::BlastShockwaveFanout01:
			return { AutomationDomain::CombatHitStopAndBlasts, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::BloodSplatterRateScale:
			return { AutomationDomain::CombatHitStopAndBlasts, 0.0f, 4.0f, 1.0f, false, false };

		case AutomationParamId::OceanBeaufortScale:
			return { AutomationDomain::WorldContinuumEmCollapse, 0.0f, 12.0f, 2.0f, false, false };
		case AutomationParamId::TerrainBekkerSoftening01:
			return { AutomationDomain::WorldContinuumEmCollapse, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::MpmThermalMeltFreeze:
			return { AutomationDomain::WorldContinuumEmCollapse, -1.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::PowerGridVoltage01:
			return { AutomationDomain::WorldContinuumEmCollapse, 0.0f, 1.2f, 1.0f, false, false };
		case AutomationParamId::EmArcDischarge01:
			return { AutomationDomain::WorldContinuumEmCollapse, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::MachineryWinchSpeedMps:
			return { AutomationDomain::WorldContinuumEmCollapse, -20.0f, 20.0f, 0.0f, false, false };
		case AutomationParamId::StructuralDecayRateKt:
			return { AutomationDomain::WorldContinuumEmCollapse, 0.0f, 100.0f, 0.0f, false, false };
		case AutomationParamId::CollapseTrigger01:
			return { AutomationDomain::WorldContinuumEmCollapse, 0.0f, 1.0f, 0.0f, false, false };

		case AutomationParamId::AcousticPortalAperture01:
			return { AutomationDomain::AcousticsVocalFoleyMusic, 0.0f, 1.0f, 1.0f, false, false };
		case AutomationParamId::AcousticRt60Scale:
			return { AutomationDomain::AcousticsVocalFoleyMusic, 0.2f, 4.0f, 1.0f, false, false };
		case AutomationParamId::VocalBreathiness01:
			return { AutomationDomain::AcousticsVocalFoleyMusic, 0.0f, 1.0f, 0.05f, false, false };
		case AutomationParamId::FoleyWetMossBlend01:
			return { AutomationDomain::AcousticsVocalFoleyMusic, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::MusicIntensity01:
			return { AutomationDomain::AcousticsVocalFoleyMusic, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::MusicStemMasterGain01:
			return { AutomationDomain::AcousticsVocalFoleyMusic, 0.0f, 1.5f, 1.0f, false, false };
		case AutomationParamId::MusicTargetSectionId:
			return { AutomationDomain::AcousticsVocalFoleyMusic, 0.0f, 6.0f, 0.0f, false, false };
		case AutomationParamId::AudioMediumSubmersion01:
			return { AutomationDomain::AcousticsVocalFoleyMusic, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::AudioMasterPeakSplDb:
			return { AutomationDomain::AcousticsVocalFoleyMusic, 0.0f, 130.0f, 75.0f, false, false };

		case AutomationParamId::MaterialDecayTimelapseMult:
			return { AutomationDomain::MaterialsDecayExoticSensor, 0.0f, 10000.0f, 1.0f, false, false };
		case AutomationParamId::SurfaceWetnessAccel:
			return { AutomationDomain::MaterialsDecayExoticSensor, 0.0f, 100.0f, 1.0f, false, false };
		case AutomationParamId::ExoticEmulsionBlend01:
			return { AutomationDomain::MaterialsDecayExoticSensor, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::ExoticEmulsionPresetId:
			return { AutomationDomain::MaterialsDecayExoticSensor, 0.0f, 8.0f, 0.0f, false, false };
		case AutomationParamId::MultiSensorModeId:
			return { AutomationDomain::MaterialsDecayExoticSensor, 0.0f, 6.0f, 0.0f, false, false };
		case AutomationParamId::MultiSensorSweep01:
			return { AutomationDomain::MaterialsDecayExoticSensor, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::VolumetricBeamIntensity01:
			return { AutomationDomain::MaterialsDecayExoticSensor, 0.0f, 2.0f, 0.0f, false, false };
		case AutomationParamId::EnergyShieldRipple01:
			return { AutomationDomain::MaterialsDecayExoticSensor, 0.0f, 1.0f, 0.0f, false, false };

		case AutomationParamId::GasStatusIntensity01:
			return { AutomationDomain::GameplayHapticsSafety, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::PuzzleMechanismSignal01:
			return { AutomationDomain::GameplayHapticsSafety, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::HapticRumbleIntensity01:
			return { AutomationDomain::GameplayHapticsSafety, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::AdaptiveTriggerResist01:
			return { AutomationDomain::GameplayHapticsSafety, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::DiegeticUiOpacity01:
			return { AutomationDomain::GameplayHapticsSafety, 0.0f, 1.0f, 1.0f, false, false };
		case AutomationParamId::CvdDaltonizeStrength01:
			return { AutomationDomain::GameplayHapticsSafety, 0.0f, 1.0f, 0.0f, false, false };

		case AutomationParamId::TakeCaptureActive01:
			return { AutomationDomain::SyncPersistenceRemoteDag, 0.0f, 1.0f, 0.0f, false, false };
		case AutomationParamId::AbProfileBlend01:
			return { AutomationDomain::SyncPersistenceRemoteDag, 0.0f, 1.0f, 0.0f, false, false };

		case AutomationParamId::Count:
			break;
	}
	return AutomationParamTraits{};
}

[[nodiscard]] constexpr std::array<float, kAutomationParamCount> makeDefaultAutomationParams() noexcept {
	std::array<float, kAutomationParamCount> out{};
	for ( size_t i = 0u; i < kAutomationParamCount; ++i ) {
		out[i] = automationParamTraits( static_cast<AutomationParamId>( i ) ).defaultValue;
	}
	return out;
}

// Unified 4-Pillar Enums & Blend Stack Primitives
enum class AutomationPillar : uint8_t {
	Location = 0u,
	EventTrigger = 1u,
	Temporal = 2u,
	Effect = 3u,
	MasterCue = 4u,
	GoalSeeker = 5u,
	RemoteOrVm = 6u,
};

enum class BlendMode : uint8_t {
	Override = 0u,
	Additive = 1u,
	Multiply = 2u,
	Min = 3u,
	Max = 4u,
	PriorityWeighted = 5u,
};

enum class CurveInterpMode : uint8_t {
	Step = 0u,
	Linear = 1u,
	CubicHermite = 2u,
	CatmullRom = 3u,
	DiopterLinear = 4u,
	LogStops = 5u,
};

enum class CurveExtrapolationMode : uint8_t {
	Clamp = 0u,
	Loop = 1u,
	PingPong = 2u,
};

enum class CueEaseCurve : uint8_t {
	Linear = 0u,
	Smoothstep = 1u,
	CubicInOut = 2u,
	Cie1931Perceptual = 3u,
	Step = 4u,
};

enum class LfoWaveKind : uint8_t {
	None = 0u,
	Sine = 1u,
	Triangle = 2u,
	Saw = 3u,
	Square = 4u,
	OrganicNoise = 5u,
};

enum class TemporalDriverDomain : uint8_t {
	ShotTimelineSec = 0u,
	WorldTimeOfDayHours = 1u,
	TriggerLocalAgeSec = 2u,
	MusicalBeatPhase = 3u,
	TrackArcLengthCm = 4u,
	NormalizedTrackU = 5u,
	LandmarkProximityM = 6u,
};

enum class TimelinePlaybackMode : uint8_t {
	Stopped = 0u,
	Playing = 1u,
	Paused = 2u,
	Reversed = 3u,
};

enum class QuantizeGrid : uint8_t {
	Immediate = 0u,
	NextSubdivision = 1u,
	NextBeat = 2u,
	NextBar = 3u,
};

// Pillar 1: Location (Spatial 3D SDF Volumes & Landmarks)
enum class SpatialVolumeShape : uint8_t {
	Sphere = 0u,
	Box = 1u,
	Capsule = 2u,
	SplineCorridor = 3u,
	AltitudeBand = 4u,
};

enum class SpatialProbeKind : uint8_t {
	Camera = 0u,
	Subject = 1u,
	MaxCameraOrSubject = 2u,
};

struct VolumeParamTarget {
	AutomationParamId param = AutomationParamId::CameraExposureBiasEv;
	BlendMode blendMode = BlendMode::Override;
	uint8_t enabled = 0u;
	float targetValue = 0.0f;
};
static_assert( std::is_trivially_copyable_v<VolumeParamTarget> );

struct SpatialVolumeDesc {
	uint32_t volumeId = 0u;
	int32_t priority = 10;
	SpatialVolumeShape shape = SpatialVolumeShape::Sphere;
	SpatialProbeKind probeKind = SpatialProbeKind::Camera;
	uint8_t enabled = 1u;
	uint8_t pad0 = 0u;
	float featherMarginCm = 150.0f;
	float layerWeight = 1.0f;
	float enterHysteresis01 = 0.50f;
	float exitHysteresis01 = 0.25f;
	Vec3f centerCm{ 0.0f, 0.0f, 0.0f };
	Vec3f halfExtentsOrEndCm{ 200.0f, 200.0f, 200.0f };
	Quatf rotation{ 0.0f, 0.0f, 0.0f, 1.0f };
	float radiusCm = 200.0f;
	float minAltitudeCm = 0.0f;
	float maxAltitudeCm = 500.0f;
	std::array<Vec3f, kMaxCorridorControlPoints> corridorPointsCm{};
	uint32_t corridorPointCount = 0u;
	std::array<VolumeParamTarget, kMaxVolumeParamTargets> targets{};
	uint32_t targetCount = 0u;

	bool addTarget( AutomationParamId param, float value, BlendMode mode = BlendMode::Override ) noexcept {
		if ( targetCount >= kMaxVolumeParamTargets ) {
			return false;
		}
		targets[targetCount++] = VolumeParamTarget{ param, mode, 1u, value };
		return true;
	}
};
static_assert( std::is_trivially_copyable_v<SpatialVolumeDesc> );

struct LandmarkDesc {
	uint32_t landmarkId = 0u;
	Vec3f posCm{ 0.0f, 0.0f, 0.0f };
	float influenceRadiusCm = 1000.0f;
	uint8_t enabled = 1u;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<LandmarkDesc> );

// Pillar 2: Event / Trigger Rules & Track Markers
enum class TrackMarkerDomain : uint8_t {
	ArcLengthCm = 0u,
	NormalizedTrackU = 1u,
	ShotTimeSec = 2u,
};

struct TrackMarkerDesc {
	uint32_t markerId = 0u;
	uint32_t eventOrCueId = 0u;
	TrackMarkerDomain domain = TrackMarkerDomain::ArcLengthCm;
	uint8_t triggerOnForward = 1u;
	uint8_t triggerOnReverse = 0u;
	uint8_t oneShot = 0u;
	double triggerValue = 0.0;
	double hysteresis = 5.0;
	float payloadValue = 1.0f;
	uint8_t enabled = 1u;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<TrackMarkerDesc> );

enum class TriggerEventKind : uint8_t {
	OnEnterVolume = 0u,
	OnExitVolume = 1u,
	OnTrackMarker = 2u,
	OnNpcBlockingMark = 3u,
	OnCombatClashOrPartBreak = 4u,
	OnBlastOrIgnition = 5u,
	OnSensoryAlert = 6u,
	OnNamedEvent = 7u,
	OnMasterCue = 8u,
	OnThresholdCross = 9u,
};

enum class TriggerConflictPolicy : uint8_t {
	Interrupt = 0u,
	Queue = 1u,
	BlendAdditive = 2u,
	IgnoreIfActive = 3u,
};

enum class TriggerActionType : uint8_t {
	ParamEnvelope = 0u,
	FireMasterCue = 1u,
	EmitNamedEvent = 2u,
	TriggerHitStopMs = 3u,
	TriggerTemporalFlush = 4u,
};

enum class EffectChannelId : uint8_t {
	BlastOverpressurePa = 0u,
	PowerGridVoltage01 = 1u,
	WetnessAndFog01 = 2u,
	ThermalFireFluxWm2 = 3u,
	OceanBeaufortState = 4u,
	AudioSplDb = 5u,
	SpeechRms01 = 6u,
	PhysiologyVo2Ratio01 = 7u,
	HeartRateBpm = 8u,
	Exertion01 = 9u,
	NpcEmotionalArousal01 = 10u,
	NemesisThreat01 = 11u,
	CrowdPanic01 = 12u,
	GasStatusIntensity01 = 13u,
	SceneLuminanceNits = 14u,
	SubjectLuminanceNits = 15u,
	BackgroundLuminanceNits = 16u,
	GpuFrameTimeMs = 17u,
	CustomSlot = 18u,
};

struct TriggerRuleDesc {
	uint32_t ruleId = 0u;
	TriggerEventKind eventKind = TriggerEventKind::OnNamedEvent;
	TriggerConflictPolicy conflictPolicy = TriggerConflictPolicy::Interrupt;
	TriggerActionType actionType = TriggerActionType::ParamEnvelope;
	EffectChannelId thresholdChannel = EffectChannelId::BlastOverpressurePa;
	uint32_t sourceId = 0u;
	uint32_t customSlot = 0u;
	float riseThreshold = 0.5f;
	float fallThreshold = 0.35f;
	float cooldownSec = 0.0f;
	uint8_t oneShot = 0u;
	uint8_t enabled = 1u;
	uint8_t pad0[2]{};

	AutomationParamId targetParam = AutomationParamId::CameraExposureBiasEv;
	BlendMode actionBlendMode = BlendMode::Override;
	uint8_t pad1 = 0u;
	int32_t actionPriority = 100;
	uint32_t targetCueOrEventId = 0u;
	float targetValue = 1.0f;
	float attackSec = 0.05f;
	float holdSec = 0.25f;
	float releaseSec = 0.35f;
	float hitStopDurationMs = 45.0f;
};
static_assert( std::is_trivially_copyable_v<TriggerRuleDesc> );

struct AutomationEventPacket {
	TriggerEventKind kind = TriggerEventKind::OnNamedEvent;
	uint8_t pad[3]{};
	uint32_t eventId = 0u;
	uint32_t actorId = 0u;
	float payloadValue = 0.0f;
};
static_assert( std::is_trivially_copyable_v<AutomationEventPacket> );

// Pillar 3: Temporal Clocks & Timeline Lanes
struct MusicalBeatBarClock {
	uint64_t samplePosition = 0ull;
	uint32_t sampleRateHz = 48000u;
	uint32_t beatsPerBar = 4u;
	uint32_t subdivisionsPerBeat = 4u;
	float bpm = 120.0f;
	double fractionalSampleRemainder = 0.0;
	uint64_t barIndex = 0ull;
	uint32_t beatInBar = 0u;
	uint32_t subdivisionInBeat = 0u;
	uint64_t totalBeats = 0ull;
	uint64_t totalSubdivisions = 0ull;
	double beatPhase01 = 0.0;
	double barPhase01 = 0.0;
	double samplesPerBeatExact = 24000.0;
	double samplesPerBarExact = 96000.0;
	uint64_t nextSubdivisionSample = 6000ull;
	uint64_t nextBeatSample = 24000ull;
	uint64_t nextBarSample = 96000ull;

	void recomputeDerived() noexcept {
		const double sr = static_cast<double>( std::max( sampleRateHz, 1u ) );
		const double safeBpm =
			std::isfinite( bpm ) ? std::clamp( static_cast<double>( bpm ), 20.0, 360.0 ) : 120.0;
		const uint32_t bpb = std::max( beatsPerBar, 1u );
		const uint32_t spb = std::max( subdivisionsPerBeat, 1u );
		samplesPerBeatExact = ( sr * 60.0 ) / safeBpm;
		samplesPerBarExact = samplesPerBeatExact * static_cast<double>( bpb );
		const double samplesPerSubExact = samplesPerBeatExact / static_cast<double>( spb );

		const double exactSub = static_cast<double>( samplePosition ) / samplesPerSubExact;
		const double exactBeat = static_cast<double>( samplePosition ) / samplesPerBeatExact;
		const double exactBar = static_cast<double>( samplePosition ) / samplesPerBarExact;

		totalSubdivisions = static_cast<uint64_t>( std::floor( exactSub + 1e-12 ) );
		totalBeats = static_cast<uint64_t>( std::floor( exactBeat + 1e-12 ) );
		barIndex = totalBeats / static_cast<uint64_t>( bpb );
		beatInBar = static_cast<uint32_t>( totalBeats % static_cast<uint64_t>( bpb ) );
		subdivisionInBeat = static_cast<uint32_t>( totalSubdivisions % static_cast<uint64_t>( spb ) );

		beatPhase01 = std::clamp( exactBeat - static_cast<double>( totalBeats ), 0.0, 1.0 );
		barPhase01 = std::clamp( exactBar - static_cast<double>( barIndex ), 0.0, 1.0 );

		auto quantizeBoundary = []( uint64_t idx, double periodSamples ) noexcept -> uint64_t {
			return static_cast<uint64_t>( std::llround( static_cast<double>( idx ) * periodSamples ) );
		};

		nextSubdivisionSample = quantizeBoundary( totalSubdivisions + 1ull, samplesPerSubExact );
		if ( nextSubdivisionSample <= samplePosition ) {
			nextSubdivisionSample = quantizeBoundary( totalSubdivisions + 2ull, samplesPerSubExact );
		}
		nextBeatSample = quantizeBoundary( totalBeats + 1ull, samplesPerBeatExact );
		if ( nextBeatSample <= samplePosition ) {
			nextBeatSample = quantizeBoundary( totalBeats + 2ull, samplesPerBeatExact );
		}
		nextBarSample = quantizeBoundary( barIndex + 1ull, samplesPerBarExact );
		if ( nextBarSample <= samplePosition ) {
			nextBarSample = quantizeBoundary( barIndex + 2ull, samplesPerBarExact );
		}
	}

	void advanceBySamples( uint64_t deltaSamples ) noexcept {
		samplePosition += deltaSamples;
		recomputeDerived();
	}

	uint64_t advanceBySeconds( double dtSec ) noexcept {
		if ( !std::isfinite( dtSec ) || dtSec <= 0.0 ) {
			recomputeDerived();
			return 0ull;
		}
		const double exact =
			dtSec * static_cast<double>( std::max( sampleRateHz, 1u ) ) + fractionalSampleRemainder;
		const uint64_t whole = static_cast<uint64_t>( std::floor( exact ) );
		fractionalSampleRemainder = exact - static_cast<double>( whole );
		samplePosition += whole;
		recomputeDerived();
		return whole;
	}
};
static_assert( std::is_trivially_copyable_v<MusicalBeatBarClock> );

struct TemporalMultiClockState {
	double shotTimelineSec = 0.0;
	double shotDurationSec = 0.0;
	float shotTimeScale = 1.0f;
	TimelinePlaybackMode playbackMode = TimelinePlaybackMode::Playing;
	uint8_t loopShotTimeline = 0u;
	uint8_t advanceMusicalClock = 1u;
	uint8_t pad0 = 0u;
	double worldTimeOfDayHours = 12.0;
	float worldTimeOfDayRateHoursPerSec = 0.0f;
	float pad1 = 0.0f;
	MusicalBeatBarClock musical{};
};
static_assert( std::is_trivially_copyable_v<TemporalMultiClockState> );

struct AutomationKeyframe {
	double domain = 0.0;
	float value = 0.0f;
	float inTangent = 0.0f;
	float outTangent = 0.0f;
	CurveInterpMode interp = CurveInterpMode::Linear;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<AutomationKeyframe> );

struct TimelineLaneDesc {
	uint32_t laneId = 0u;
	AutomationParamId targetParam = AutomationParamId::CameraExposureBiasEv;
	TemporalDriverDomain driver = TemporalDriverDomain::ShotTimelineSec;
	BlendMode blendMode = BlendMode::Override;
	CurveExtrapolationMode extrapolation = CurveExtrapolationMode::Clamp;
	LfoWaveKind lfoKind = LfoWaveKind::None;
	uint8_t lfoBeatSynced = 0u;
	uint8_t enabled = 1u;
	int32_t priority = 20;
	float layerWeight = 1.0f;
	uint32_t landmarkId = 0u;
	float lfoFreqHzOrCyclesPerBeat = 1.0f;
	float lfoAmplitude = 0.0f;
	float lfoPhaseOffsetRad = 0.0f;
	uint32_t lfoSeed = 1337u;
};
static_assert( std::is_trivially_copyable_v<TimelineLaneDesc> );

// Pillar 4: Effect Inputs, Signal Conditioners, Sidechain Ducking & Goal Seekers
enum class TransferCurveKind : uint8_t {
	Linear = 0u,
	Smoothstep = 1u,
	Power = 2u,
	Log = 3u,
	ThresholdKnee = 4u,
};

struct ActorAttentionSample {
	uint32_t actorId = 0u;
	Vec3f positionCm{ 0.0f, 0.0f, 150.0f };
	float speechRms01 = 0.0f;
	float combatTelegraph01 = 0.0f;
	float priorityWeight = 1.0f;
};
static_assert( std::is_trivially_copyable_v<ActorAttentionSample> );

struct EffectInputBus {
	float blastOverpressurePa = 0.0f;
	Vec3f blastOriginCm{ 0.0f, 0.0f, 0.0f };
	Vec3f blastImpulseDir{ 1.0f, 0.0f, 0.0f };
	float powerGridVoltage01 = 1.0f;
	float wetnessAndFog01 = 0.0f;
	float thermalFireFluxWm2 = 0.0f;
	float oceanBeaufortState = 2.0f;
	float audioSplDb = 45.0f;
	float speechRms01 = 0.0f;
	float physiologyVo2Ratio01 = 0.15f;
	float heartRateBpm = 68.0f;
	float exertion01 = 0.0f;
	float npcEmotionalArousal01 = 0.0f;
	float nemesisThreat01 = 0.0f;
	float crowdPanic01 = 0.0f;
	float gasStatusIntensity01 = 0.0f;
	float sceneLuminanceNits = 120.0f;
	float subjectLuminanceNits = 18.0f;
	float backgroundLuminanceNits = 10.0f;
	float ambientCornealLux = 300.0f;
	float gpuFrameTimeMs = 8.0f;
	float targetFrameBudgetMs = 16.6667f;
	std::array<float, kMaxCustomEffectSlots> customChannels{};
	std::array<ActorAttentionSample, kMaxAttentionCandidates> attentionCandidates{};
	uint32_t attentionCandidateCount = 0u;

	[[nodiscard]] float readChannel( EffectChannelId channel, uint32_t customSlot = 0u ) const noexcept {
		switch ( channel ) {
			case EffectChannelId::BlastOverpressurePa:
				return blastOverpressurePa;
			case EffectChannelId::PowerGridVoltage01:
				return powerGridVoltage01;
			case EffectChannelId::WetnessAndFog01:
				return wetnessAndFog01;
			case EffectChannelId::ThermalFireFluxWm2:
				return thermalFireFluxWm2;
			case EffectChannelId::OceanBeaufortState:
				return oceanBeaufortState;
			case EffectChannelId::AudioSplDb:
				return audioSplDb;
			case EffectChannelId::SpeechRms01:
				return speechRms01;
			case EffectChannelId::PhysiologyVo2Ratio01:
				return physiologyVo2Ratio01;
			case EffectChannelId::HeartRateBpm:
				return heartRateBpm;
			case EffectChannelId::Exertion01:
				return exertion01;
			case EffectChannelId::NpcEmotionalArousal01:
				return npcEmotionalArousal01;
			case EffectChannelId::NemesisThreat01:
				return nemesisThreat01;
			case EffectChannelId::CrowdPanic01:
				return crowdPanic01;
			case EffectChannelId::GasStatusIntensity01:
				return gasStatusIntensity01;
			case EffectChannelId::SceneLuminanceNits:
				return sceneLuminanceNits;
			case EffectChannelId::SubjectLuminanceNits:
				return subjectLuminanceNits;
			case EffectChannelId::BackgroundLuminanceNits:
				return backgroundLuminanceNits;
			case EffectChannelId::GpuFrameTimeMs:
				return gpuFrameTimeMs;
			case EffectChannelId::CustomSlot:
				return ( customSlot < kMaxCustomEffectSlots ) ? customChannels[customSlot] : 0.0f;
		}
		return 0.0f;
	}
};
static_assert( std::is_trivially_copyable_v<EffectInputBus> );

struct SignalConditionerDesc {
	TransferCurveKind transferCurve = TransferCurveKind::Linear;
	uint8_t enableEnvelope = 1u;
	uint8_t enableSpring = 0u;
	uint8_t enableKalman = 0u;
	uint8_t enableSchmittGate = 0u;
	uint8_t pad0[3]{};
	float inputMin = 0.0f;
	float inputMax = 1.0f;
	float outputMin = 0.0f;
	float outputMax = 1.0f;
	float curveExponent = 1.0f;
	float kneeThreshold = 0.25f;
	float kneeWidth = 0.15f;
	float attackTimeSec = 0.02f;
	float releaseTimeSec = 0.30f;
	float springOmegaRadPerSec = 14.0f; // Critically damped (zeta = 1.0, strictly zero overshoot)
	float kalmanProcessNoiseQ = 0.02f;
	float kalmanMeasureNoiseR = 0.20f;
	float schmittRise = 0.60f;
	float schmittFall = 0.35f;
	float quantizeStep = 0.0f; // <= 0 disables quantization
};
static_assert( std::is_trivially_copyable_v<SignalConditionerDesc> );

struct SignalConditionerState {
	float envelopeValue = 0.0f;
	float springPos = 0.0f;
	float springVel = 0.0f;
	float kalmanX = 0.0f;
	float kalmanP = 1.0f;
	uint8_t schmittLatched = 0u;
	uint8_t initialized = 0u;
	uint8_t pad[2]{};
};
static_assert( std::is_trivially_copyable_v<SignalConditionerState> );

struct EffectRouteDesc {
	uint32_t routeId = 0u;
	EffectChannelId sourceChannel = EffectChannelId::BlastOverpressurePa;
	uint8_t enabled = 1u;
	AutomationParamId targetParam = AutomationParamId::CameraHandheldTrauma01;
	BlendMode blendMode = BlendMode::Additive;
	uint8_t pad[3]{};
	uint32_t customSlot = 0u;
	int32_t priority = 50;
	float layerWeight = 1.0f;
	SignalConditionerDesc conditioner{};
};
static_assert( std::is_trivially_copyable_v<EffectRouteDesc> );

struct SidechainDuckerDesc {
	uint32_t duckerId = 0u;
	EffectChannelId sidechainChannel = EffectChannelId::SpeechRms01;
	uint8_t invertToBoost = 0u;
	AutomationParamId targetParam = AutomationParamId::MusicStemMasterGain01;
	BlendMode blendMode = BlendMode::Multiply;
	uint8_t enabled = 1u;
	uint8_t pad[2]{};
	uint32_t customSlot = 0u;
	int32_t priority = 120;
	float threshold = 0.10f;
	float ratio = 4.0f;
	float maxDuckOrBoostAmount = 0.65f;
	float attackTimeSec = 0.025f;
	float releaseTimeSec = 0.25f;
};
static_assert( std::is_trivially_copyable_v<SidechainDuckerDesc> );

enum class GoalSeekerKind : uint8_t {
	MiddleGrayExposurePid = 0u,
	SilhouetteContrastSeeker = 1u,
	AttentionAutoFocusAutoKey = 2u,
	FrameBudgetLodVrsGovernor = 3u,
};

struct GoalSeekerDesc {
	uint32_t seekerId = 0u;
	GoalSeekerKind kind = GoalSeekerKind::MiddleGrayExposurePid;
	uint8_t enabled = 1u;
	uint8_t pad[2]{};
	int32_t priority = 140;

	// Middle-Gray Exposure PID parameters (target reflectance 0.18 of referenceWhiteNits)
	float targetMiddleGrayReflectance = 0.18f;
	float referenceWhiteNits = 100.0f;
	float pidKp = 10.5f;
	float pidKi = 25.0f;
	float pidKd = 0.05f;
	float maxExposureAdjustEv = 6.0f;

	// Silhouette Contrast Seeker parameters
	float targetContrastRatio = 3.5f;
	float maxRimBoost = 4.0f;
	float maxNegativeFill = 0.90f;
	float contrastGainRate = 3.0f;

	// Attention Auto-Focus / Auto-Key parameters
	float speechWeight = 1.0f;
	float combatTelegraphWeight = 1.35f;
	float reactionLagSec = 0.18f;
	float minSwitchHoldSec = 0.30f;
	float focusSlewOmega = 12.0f;

	// Frame-Budget LOD/VRS Governor parameters
	float targetBudgetMs = 16.6667f;
	float maxVrsStrength01 = 0.85f;
	float maxClusterLodBias = 2.0f;
	float minDynamicResScale = 0.65f;
	float governorAttackRate = 2.5f;
	float governorRecoveryRate = 0.6f;
};
static_assert( std::is_trivially_copyable_v<GoalSeekerDesc> );

struct GoalSeekerRuntimeState {
	float pidIntegral = 0.0f;
	float pidPrevError = 0.0f;
	float pidOutput = 0.0f;
	float contrastRimDelta = 0.0f;
	float contrastNegFillDelta = 0.0f;
	uint32_t activeActorId = 0u;
	uint32_t pendingActorId = 0u;
	float pendingTimerSec = 0.0f;
	float switchHoldRemainingSec = 0.0f;
	float focusDistanceM = 3.5f;
	Vec3f attentionTargetPosCm{ 0.0f, 0.0f, 150.0f };
	float smoothedGpuMs = 8.0f;
	float governorPressure01 = 0.0f;
	uint8_t initialized = 0u;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<GoalSeekerRuntimeState> );

// MasterCue Show-Control Desk & Predictive Look-Ahead Horizon
struct MasterCueChannelTarget {
	AutomationParamId param = AutomationParamId::LightingKeyDimmer01;
	BlendMode blendMode = BlendMode::Override;
	CueEaseCurve easeCurve = CueEaseCurve::Smoothstep;
	int32_t priority = 110;
	float leadOrDelaySec = 0.0f; // Negative leads anchor; positive lags anchor
	float fadeDurationSec = 0.5f;
	float targetValue = 1.0f;
};
static_assert( std::is_trivially_copyable_v<MasterCueChannelTarget> );

struct MasterCueDesc {
	uint32_t cueId = 0u;
	QuantizeGrid quantizeGrid = QuantizeGrid::Immediate;
	uint8_t isHardCut = 0u;
	uint8_t enabled = 1u;
	uint8_t pad0 = 0u;
	double scheduledShotTimeSec = -1.0; // >= 0 schedules automatically on shot timeline
	float preRollSec = 2.0f;
	float autoFollowDelaySec = -1.0f;
	uint32_t autoFollowNextCueId = 0u;
	uint32_t targetOffset = 0u;
	uint32_t targetCount = 0u;

	// Predictive Look-Ahead Streaming / PSO / Temporal / FramePacer metadata
	uint64_t destinationChunkId = 0ull;
	Vec3f destinationPosCm{ 0.0f, 0.0f, 150.0f };
	uint32_t requiredPsoMask = 0u;
	float targetFramePacerFps = 0.0f; // 0 = unchanged; 24 / 60 / 120
};
static_assert( std::is_trivially_copyable_v<MasterCueDesc> );

enum class PrefetchDirectiveKind : uint8_t {
	PrefetchWorldChunkAndMips = 0u,
	PrewarmShaderPso = 1u,
	FlushTemporalAndGiHistory = 2u,
	TransitionFramePacer = 3u,
};

struct PredictivePrefetchDirective {
	PrefetchDirectiveKind kind = PrefetchDirectiveKind::PrefetchWorldChunkAndMips;
	uint8_t executeThisFrame = 0u;
	uint8_t pad[2]{};
	uint32_t sourceCueId = 0u;
	uint64_t destinationChunkId = 0ull;
	Vec3f destinationPosCm{ 0.0f, 0.0f, 0.0f };
	uint32_t psoMask = 0u;
	float targetFramePacerFps = 0.0f;
	double timeUntilEventSec = 0.0;
};
static_assert( std::is_trivially_copyable_v<PredictivePrefetchDirective> );

// Non-Bypassable Final-Stage Safety & Accessibility Governor Types
enum class CvdAccessibilityMode : uint8_t {
	None = 0u,
	Protanopia = 1u,
	Deuteranopia = 2u,
	Tritanopia = 3u,
};

struct SafetyGovernorProfile {
	float maxFlashesPerSec = 3.0f; // ITU-R BT.1702 / WCAG 2.3.1 hard limit
	float flashLuminanceDeltaThreshold = 0.10f;
	float maxAudioPeakSplDb = 98.0f;
	uint8_t reducedMotionEnabled = 0u;
	CvdAccessibilityMode cvdMode = CvdAccessibilityMode::None;
	uint8_t pad[2]{};
	float reducedMotionMaxDutchRollDeg = 3.0f;
	float reducedMotionMaxFovWarpDelta = 0.05f;
	float reducedMotionMaxTrauma01 = 0.15f;
	float cvdStrength01 = 0.0f;
};
static_assert( std::is_trivially_copyable_v<SafetyGovernorProfile> );

struct SafetyGovernorTelemetry {
	uint32_t flashesInRolling1Sec = 0u;
	uint32_t flashesSuppressedTotal = 0u;
	uint8_t strobeRateClamped = 0u;
	uint8_t luminanceTransitionClamped = 0u;
	uint8_t reducedMotionClamped = 0u;
	uint8_t audioSplClamped = 0u;
	uint8_t cvdOverrideForced = 0u;
	uint8_t pad[3]{};
	float effectiveCompositeLuminance01 = 0.5f;
};
static_assert( std::is_trivially_copyable_v<SafetyGovernorTelemetry> );

// ALL 12 Typed Opt-In Domain Binding Port Output Envelopes (Trivially Copyable)
struct Domain1ChoreographyOutput {
	float cameraFocusDistanceM = 3.5f;
	float cameraFocalLengthMm = 35.0f;
	float cameraApertureFStop = 2.8f;
	float cameraExposureBiasEv = 0.0f;
	float cameraDutchRollDeg = 0.0f;
	float cameraFovWarpFactor = 1.0f;
	float cameraHandheldTrauma01 = 0.0f;
	float cameraTrackSpeedMult = 1.0f;
	float lightingKeyDimmer01 = 1.0f;
	float lightingFillDimmer01 = 0.5f;
	float lightingRimDimmer01 = 0.5f;
	float lightingNegativeFill01 = 0.0f;
	float lightingCctKelvin = 5600.0f;
	float lightingStrobeRateHz = 0.0f;
	float lightingPendulumImpulse = 0.0f;
	float npcBlockingSpeedScale = 1.0f;
	float encounterIntensity01 = 0.0f;
	uint32_t attentionFocusActorId = 0u;
	Vec3f attentionAimTargetCm{ 0.0f, 0.0f, 150.0f };
};
static_assert( std::is_trivially_copyable_v<Domain1ChoreographyOutput> );

struct Domain2VirtualProductionOpticsOutput {
	float ledWallRotationDeg = 0.0f;
	float ledWallBrightnessScale = 1.0f;
	float ledCeilingSoftbox01 = 0.5f;
	float heroEyeCatchlightBoost = 1.0f;
	float heroRimAccent01 = 0.35f;
	float heroSssScatterScale = 1.0f;
	float lensAnamorphicBreathing01 = 0.0f;
	float lensPetzvalSwirl01 = 0.0f;
	float lensGlareIntensity01 = 0.15f;
	float cinemaHalation01 = 0.1f;
	float cinemaFilmGrain01 = 0.15f;
	float cinemaDualIsoGainEv = 0.0f;
	float filterPolarizerAngleDeg = 0.0f;
	float filterProMist01 = 0.0f;
	float filterAnamorphicStreak01 = 0.0f;
};
static_assert( std::is_trivially_copyable_v<Domain2VirtualProductionOpticsOutput> );

struct Domain3WaveOpticsGiSkyOutput {
	float glintPolarizerAngleDeg = 0.0f;
	float vrsFoveationStrength01 = 0.0f;
	float nubisCloudCoverage01 = 0.4f;
	float nubisGodRayGapAlign01 = 0.0f;
	float skyOzoneScale = 1.0f;
	float skyTurbidity = 2.5f;
	float skyAuroraIntensity01 = 0.0f;
	float giFastAdaptationRate = 1.0f;
	uint8_t taaHistoryReset = 0u;
	uint8_t restirHistoryFlush = 0u;
	uint8_t nrcFastAdaptationFlush = 0u;
	uint8_t pad = 0u;
};
static_assert( std::is_trivially_copyable_v<Domain3WaveOpticsGiSkyOutput> );

struct Domain4StreamingLodPacerOutput {
	float streamPrefetchRadiusM = 150.0f;
	float clusterLodBias = 0.0f;
	float dynamicResScale = 1.0f;
	float framePacerTargetFps = 60.0f;
	uint32_t psoWarmPriorityMask = 0u;
	uint64_t nextPrefetchChunkId = 0ull;
	Vec3f nextPrefetchPosCm{ 0.0f, 0.0f, 0.0f };
	uint32_t activePrefetchCount = 0u;
};
static_assert( std::is_trivially_copyable_v<Domain4StreamingLodPacerOutput> );

struct Domain5AiSensesMindOutput {
	float sightVisibilityMult = 1.0f;
	float hearingMaskingDb = 0.0f;
	float smellPlumeGain = 1.0f;
	float suspicionBias = 0.0f;
	float crowdPanicWave01 = 0.0f;
	float nemesisPresence01 = 0.0f;
};
static_assert( std::is_trivially_copyable_v<Domain5AiSensesMindOutput> );

struct Domain6BiomechanicsPhysiologyOutput {
	float pupilDiameterMm = 4.2f;
	float facsIntensityScale = 1.0f;
	float facsBrowFurrow01 = 0.0f;
	float facsBlinkRateHz = 0.25f;
	float sweatSheen01 = 0.0f;
	float creatureGaitTempoMult = 1.0f;
	float steppedAnimationRateFps = 0.0f;
	float ragdollStumbleImpulseNs = 0.0f;
	Vec3f ragdollImpulseDir{ 1.0f, 0.0f, 0.0f };
};
static_assert( std::is_trivially_copyable_v<Domain6BiomechanicsPhysiologyOutput> );

struct Domain7CombatHitStopOutput {
	float combatTimeDilation = 1.0f;
	float hitStopRemainingMs = 0.0f;
	float actionPhaseLockWeight01 = 0.0f;
	float blastShockwaveFanout01 = 0.0f;
	float bloodSplatterRateScale = 1.0f;
};
static_assert( std::is_trivially_copyable_v<Domain7CombatHitStopOutput> );

struct Domain8WorldContinuumEmOutput {
	float oceanBeaufortScale = 2.0f;
	float terrainBekkerSoftening01 = 0.0f;
	float mpmThermalMeltFreeze = 0.0f;
	float powerGridVoltage01 = 1.0f;
	float emArcDischarge01 = 0.0f;
	float machineryWinchSpeedMps = 0.0f;
	float structuralDecayRateKt = 0.0f;
	float collapseTrigger01 = 0.0f;
};
static_assert( std::is_trivially_copyable_v<Domain8WorldContinuumEmOutput> );

struct Domain9AcousticsMusicOutput {
	float acousticPortalAperture01 = 1.0f;
	float acousticRt60Scale = 1.0f;
	float vocalBreathiness01 = 0.05f;
	float foleyWetMossBlend01 = 0.0f;
	float musicIntensity01 = 0.0f;
	float musicStemMasterGain01 = 1.0f;
	uint8_t musicTargetSectionId = 0u;
	uint8_t pad[3]{};
	float audioMediumSubmersion01 = 0.0f;
	float audioMasterPeakSplDb = 75.0f;
	uint64_t musicSamplePosition = 0ull;
	uint64_t musicBarIndex = 0ull;
	uint32_t musicBeatInBar = 0u;
	uint32_t pad1 = 0u;
};
static_assert( std::is_trivially_copyable_v<Domain9AcousticsMusicOutput> );

struct Domain10MaterialsSensorOutput {
	float materialDecayTimelapseMult = 1.0f;
	float surfaceWetnessAccel = 1.0f;
	float exoticEmulsionBlend01 = 0.0f;
	uint8_t exoticEmulsionPresetId = 0u;
	uint8_t multiSensorModeId = 0u;
	uint8_t pad[2]{};
	float multiSensorSweep01 = 0.0f;
	float volumetricBeamIntensity01 = 0.0f;
	float energyShieldRipple01 = 0.0f;
};
static_assert( std::is_trivially_copyable_v<Domain10MaterialsSensorOutput> );

struct Domain11GameplaySafetyOutput {
	float gasStatusIntensity01 = 0.0f;
	float puzzleMechanismSignal01 = 0.0f;
	float hapticRumbleIntensity01 = 0.0f;
	float adaptiveTriggerResist01 = 0.0f;
	float diegeticUiOpacity01 = 1.0f;
	float cvdDaltonizeStrength01 = 0.0f;
	CvdAccessibilityMode cvdMode = CvdAccessibilityMode::None;
	uint8_t pad[3]{};
	SafetyGovernorTelemetry safety{};
};
static_assert( std::is_trivially_copyable_v<Domain11GameplaySafetyOutput> );

struct Domain12SyncControlOutput {
	uint32_t frameIndex = 0u;
	uint32_t recordedTakeFrames = 0u;
	uint64_t stateChecksumFnv64 = 0ull;
	uint32_t remoteOverridesActive = 0u;
	uint32_t vmGasConsumedFrame = 0u;
	float abProfileBlend01 = 0.0f;
	float abMaxParamDelta = 0.0f;
	uint8_t takeRecordingActive = 0u;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<Domain12SyncControlOutput> );

// Domain 12 Control, Persistence, Rollback, VM, Take-Capture & OrraDag A/B PODs
enum class RemoteCommandKind : uint8_t {
	None = 0u,
	SetParamOverride = 1u,
	ClearParamOverride = 2u,
	ClearAllOverrides = 3u,
	FireMasterCue = 4u,
	InterruptMasterCue = 5u,
	SetTimeScale = 6u,
	ScrubShotTime = 7u,
	SetSafetyReducedMotion = 8u,
	SetAbProfileBlend = 9u,
};

struct RemoteShowControlCommand {
	RemoteCommandKind kind = RemoteCommandKind::None;
	BlendMode blendMode = BlendMode::Override;
	AutomationParamId param = AutomationParamId::CameraExposureBiasEv;
	uint32_t targetId = 0u;
	int32_t priority = 200;
	float value = 0.0f;
	double timeSec = 0.0;
};
static_assert( std::is_trivially_copyable_v<RemoteShowControlCommand> );

enum class VmAutomationCap : uint32_t {
	None = 0u,
	WriteAutomationSignal = 1u << 0u,
	TriggerMasterCue = 1u << 1u,
	ReadTelemetry = 1u << 2u,
};

enum class VmBridgeStatus : uint8_t {
	Ok = 0u,
	Disabled = 1u,
	CapabilityDenied = 2u,
	OutOfGas = 3u,
	NonFiniteRejected = 4u,
	InvalidParam = 5u,
	QueueFull = 6u,
};

struct VmSignalProposal {
	uint32_t capabilityMask = 0u;
	uint32_t gasCost = 1u;
	AutomationParamId param = AutomationParamId::CameraExposureBiasEv;
	BlendMode blendMode = BlendMode::Additive;
	uint8_t pad = 0u;
	int32_t priority = 150;
	float value = 0.0f;
	float weight = 1.0f;
};
static_assert( std::is_trivially_copyable_v<VmSignalProposal> );

enum class AbCompareMode : uint8_t {
	Off = 0u,
	ProfileA = 1u,
	ProfileB = 2u,
	Crossfade = 3u,
};

struct AbProfileEntry {
	AutomationParamId param = AutomationParamId::CameraExposureBiasEv;
	BlendMode blendMode = BlendMode::Override;
	uint8_t enabled = 0u;
	float value = 0.0f;
};
static_assert( std::is_trivially_copyable_v<AbProfileEntry> );

struct AbAutomationProfileSpec {
	AbCompareMode mode = AbCompareMode::Off;
	uint8_t pad[3]{};
	int32_t priority = 160;
	float blend01 = 0.0f; // 0 = pure ProfileA, 1 = pure ProfileB
	std::array<AbProfileEntry, kMaxAbProfileEntries> profileA{};
	uint32_t countA = 0u;
	std::array<AbProfileEntry, kMaxAbProfileEntries> profileB{};
	uint32_t countB = 0u;

	bool addProfileA( AutomationParamId param, float value, BlendMode bm = BlendMode::Override ) noexcept {
		if ( countA >= kMaxAbProfileEntries ) {
			return false;
		}
		profileA[countA++] = AbProfileEntry{ param, bm, 1u, value };
		return true;
	}

	bool addProfileB( AutomationParamId param, float value, BlendMode bm = BlendMode::Override ) noexcept {
		if ( countB >= kMaxAbProfileEntries ) {
			return false;
		}
		profileB[countB++] = AbProfileEntry{ param, bm, 1u, value };
		return true;
	}
};
static_assert( std::is_trivially_copyable_v<AbAutomationProfileSpec> );

struct AutomationTakeFrame {
	uint32_t frameIndex = 0u;
	uint32_t pad = 0u;
	double shotTimeSec = 0.0;
	uint64_t musicSamplePos = 0ull;
	uint64_t stateChecksumFnv64 = 0ull;
	std::array<float, kAutomationParamCount> resolvedParams{};
};
static_assert( std::is_trivially_copyable_v<AutomationTakeFrame> );

struct PersistenceBlackboardEntry {
	uint64_t keyHash = 0ull;
	float value = 0.0f;
	uint32_t flags = 0u;
};
static_assert( std::is_trivially_copyable_v<PersistenceBlackboardEntry> );

struct AutomationPersistenceDelta {
	uint32_t magic = kPersistenceWireMagic;
	uint16_t version = kPersistenceWireVersion;
	uint16_t flags = 0u;
	std::array<uint64_t, 4> oneShotTriggerFiredBits{};
	std::array<uint64_t, 4> oneShotMarkerFiredBits{};
	double worldTimeOfDayHours = 12.0;
	double accumulatedDecaySec = 0.0;
	float savedWetness01 = 0.0f;
	float savedOceanBeaufort = 2.0f;
	float savedPowerGridVoltage01 = 1.0f;
	uint32_t blackboardCount = 0u;
	std::array<PersistenceBlackboardEntry, kMaxPersistenceBlackboardEntries> blackboard{};
	uint64_t checksumFnv64 = 0ull;
};
static_assert( std::is_trivially_copyable_v<AutomationPersistenceDelta> );

// Runtime states stored inside AutomationRollbackSnapshot for bit-exact GGPO rollback.
struct ActiveTriggerActionState {
	uint32_t ruleIndex = kInvalidAutomationHandle;
	float elapsedSec = 0.0f;
	float totalDurationSec = 0.0f;
	uint8_t active = 0u;
	uint8_t queued = 0u;
	uint8_t pad[2]{};
};
static_assert( std::is_trivially_copyable_v<ActiveTriggerActionState> );

struct ActiveMasterCueState {
	uint32_t cueIndex = kInvalidAutomationHandle;
	uint64_t scheduledFireSample = 0ull;
	uint64_t actualFireSample = 0ull;
	int64_t fireDriftSamples = 0;
	double elapsedSinceFireSec = 0.0;
	uint8_t armedWaitingForGrid = 0u;
	uint8_t active = 0u;
	uint8_t autoFollowFired = 0u;
	uint8_t cutFlushEmitted = 0u;
};
static_assert( std::is_trivially_copyable_v<ActiveMasterCueState> );

struct SafetyFlashRuntimeState {
	std::array<double, kMaxSafetyFlashTimestamps> flashTimestampsSec{};
	uint32_t ringHead = 0u;
	uint32_t ringCount = 0u;
	float prevCompositeLum01 = 0.5f;
	float lastSafeLum01 = 0.5f;
	int8_t prevDeltaSign = 0;
	uint8_t initialized = 0u;
	uint8_t pad[2]{};
	uint32_t flashesSuppressedTotal = 0u;
};
static_assert( std::is_trivially_copyable_v<SafetyFlashRuntimeState> );

struct RemoteParamOverride {
	AutomationParamId param = AutomationParamId::CameraExposureBiasEv;
	BlendMode blendMode = BlendMode::Override;
	uint8_t active = 0u;
	int32_t priority = 200;
	float value = 0.0f;
};
static_assert( std::is_trivially_copyable_v<RemoteParamOverride> );

struct AutomationRollbackSnapshot {
	uint32_t magic = kRollbackSnapshotMagic;
	uint16_t version = kRollbackSnapshotVersion;
	uint16_t flags = 0u;
	uint32_t frameIndex = 0u;
	uint32_t pad0 = 0u;
	double totalSimTimeSec = 0.0;
	TemporalMultiClockState clocks{};
	double prevShotTimeSec = 0.0;
	uint64_t volumePrevActiveBits = 0ull;
	uint64_t markerPrevCrossedBits = 0ull;
	uint64_t markerOneShotFiredBits = 0ull;
	uint64_t triggerOneShotFiredBits = 0ull;
	uint64_t triggerSchmittLatchedBits = 0ull;
	std::array<float, kMaxRollbackTriggers> triggerCooldownSec{};
	std::array<ActiveTriggerActionState, kMaxRollbackActiveActions> activeTriggerActions{};
	uint32_t activeTriggerActionCount = 0u;
	uint32_t pad1 = 0u;
	std::array<SignalConditionerState, kMaxRollbackEffectRoutes> routeStates{};
	std::array<float, kMaxRollbackDuckers> duckerEnvelopes{};
	std::array<GoalSeekerRuntimeState, kMaxRollbackGoalSeekers> goalSeekerStates{};
	std::array<ActiveMasterCueState, kMaxRollbackActiveCues> activeCues{};
	uint32_t activeCueCount = 0u;
	float pupilDiameterMm = 4.2f;
	float hitStopRemainingMs = 0.0f;
	uint32_t lastFiredCueId = 0u;
	double accumulatedDecaySec = 0.0;
	double prevTrackArcLengthCm = 0.0;
	double prevNormalizedTrackU = 0.0;
	int64_t lastFiredCueSampleDrift = 0;
	uint32_t activeAttentionActorId = 0u;
	uint8_t hasPrevTrackSample = 0u;
	uint8_t hasSteppedShotOnce = 0u;
	uint8_t scrubbedShotTimeThisFrame = 0u;
	uint8_t remoteReducedMotionRequested = 0u;
	Vec3f activeAttentionPosCm{ 0.0f, 0.0f, 150.0f };
	Vec3f lastBlastImpulseDir{ 1.0f, 0.0f, 0.0f };
	float abProfileBlend01 = 0.0f;
	float lastWetness01 = 0.0f;
	float lastOceanBeaufort = 2.0f;
	float lastPowerGridVoltage01 = 1.0f;
	std::array<RemoteParamOverride, kMaxRollbackRemoteOverrides> remoteOverrides{};
	uint32_t remoteOverrideCount = 0u;
	uint32_t pad2 = 0u;
	SafetyFlashRuntimeState safetyState{};
	std::array<float, kAutomationParamCount> resolvedParams{};
	uint64_t checksumFnv64 = 0ull;
};
static_assert( std::is_trivially_copyable_v<AutomationRollbackSnapshot> );

// Per-Frame Director Input & Summary
struct DirectorFrameInput {
	float dtSec = 1.0f / 60.0f;
	uint32_t frameIndex = 0u;
	uint64_t explicitAudioSampleDelta = 0ull; // > 0 overrides dtSec * sampleRateHz for exact sample-step tests
	double trackArcLengthCm = 0.0;
	double normalizedTrackU = 0.0;
	Vec3f cameraPosCm{ 0.0f, 0.0f, 150.0f };
	Vec3f subjectPosCm{ 350.0f, 0.0f, 150.0f };
	EffectInputBus effects{};
};
static_assert( std::is_trivially_copyable_v<DirectorFrameInput> );

struct DirectorStepSummary {
	uint32_t frameIndex = 0u;
	uint32_t activeVolumeCount = 0u;
	uint32_t activeTriggerCount = 0u;
	uint32_t activeMasterCueCount = 0u;
	uint32_t horizonDirectiveCount = 0u;
	uint32_t domainsDispatchedCount = 0u;
	uint32_t lastFiredCueId = 0u;
	int64_t lastFiredCueSampleDrift = 0;
	uint64_t stateChecksumFnv64 = 0ull;
	uint8_t enabled = 0u;
	uint8_t cutFlushFrame = 0u;
	uint8_t pad[2]{};
};
static_assert( std::is_trivially_copyable_v<DirectorStepSummary> );

} // namespace engine::core::automation

#endif // ORRA_ENGINE_CORE_AUTOMATION_UNIVERSAL_AUTOMATION_DIRECTOR_H_INCLUDED
