#pragma once
#ifndef ORRA_ENGINE_RENDER_LIGHTING_TRACKS_AND_AUTOMATION_H
#define ORRA_ENGINE_RENDER_LIGHTING_TRACKS_AND_AUTOMATION_H

// Pure C++20 POD ABI, enums, cinema gel table, effect/cue descriptors, and
// AreaLightGpuRecord / SpectralIlluminantSample adapters for OrraMetal's
// LightingTrackAndAutomation engine.
// World space: right-handed Z-up (+Z up, +X forward, +Y left), centimetres (cm).

#include "Engine/Core/PhysicalFieldBus.h"
#include "Engine/Render/Lighting/AreaIesGoboLights.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>

namespace engine::render::lighting::tracks {

using AreaLightGpuRecord = engine::render::lighting::AreaLightGpu;
static_assert( sizeof( AreaLightGpuRecord ) == 128u, "AreaLightGpuRecord ABI must be exactly 128 bytes" );

// 64-bit light-linking channel masks aligned with LightStudio.hpp.
inline constexpr uint64_t kLightChannelAll = ~uint64_t( 0u );
inline constexpr uint64_t kLightChannelDefault = uint64_t( 1u ) << 0u;
inline constexpr uint64_t kLightChannelHeroBody = uint64_t( 1u ) << 1u;
inline constexpr uint64_t kHeroEyeChannel = uint64_t( 1u ) << 2u;
inline constexpr uint64_t kLightChannelHeroRim = uint64_t( 1u ) << 3u;
inline constexpr uint64_t kLightChannelEnvironment = uint64_t( 1u ) << 4u;
inline constexpr uint64_t kLightChannelFoliage = uint64_t( 1u ) << 5u;
inline constexpr uint64_t kLightChannelVolumetrics = uint64_t( 1u ) << 6u;
inline constexpr uint64_t kLightChannelTransmissive = uint64_t( 1u ) << 7u;

inline constexpr float kLightTrackPi = 3.14159265358979323846f;
inline constexpr float kLightTrackTwoPi = 6.28318530717958647692f;
inline constexpr float kLightTrackHalfPi = 1.57079632679489661923f;
inline constexpr float kLightTrackDegToRad = 0.01745329251994329577f;
inline constexpr float kLightTrackRadToDeg = 57.2957795130823208768f;
inline constexpr float kLightTrackCmToM = 0.01f;
inline constexpr float kLightTrackMToCm = 100.0f;
inline constexpr float kLightTrackGravityCmPerSec2 = 980.665f;

inline constexpr uint32_t kInvalidLightRigId = UINT32_MAX;
inline constexpr uint32_t kMaxCustomEffectChannels = 16u;
inline constexpr uint32_t kMaxParamsPerVolume = 8u;
inline constexpr uint32_t kLightGroupCount = 6u;
inline constexpr uint32_t kCinemaGelCount = 12u;
inline constexpr uint32_t kLightingParamCount = 26u;

enum class LightingRigKind : uint8_t {
	StaticFixture = 0u,
	TimeSpeedTrolley = 1u,
	SubjectProjectedOverheadCart = 2u,
	DualPathAimRail = 3u,
	CondorCraneBoomRig = 4u,
	RembrandtKeyFollow = 5u,
	RimBacklightFollow = 6u,
	EyeCatchlightFollow = 7u,
	SearchlightSweepRig = 8u,
	PassingVehicleOrTrainSweep = 9u,
	HandheldLanternPendulum = 10u,
	GafferFlagOrBounceRig = 11u,
};

enum class GafferModifierKind : uint8_t {
	None = 0u,
	NegativeFillFlag = 1u,
	BounceCard = 2u,
	SilkScrim = 3u,
	CutterFlag = 4u,
};

enum class LampEmitterTechnology : uint8_t {
	LedSolidState = 0u,
	TungstenIncandescent = 1u,
	HmiDischarge = 2u,
	FluorescentTube = 3u,
	OpenFlamePractical = 4u,
};

enum class LightGroupId : uint8_t {
	Key = 0u,
	Fill = 1u,
	Rim = 2u,
	Practicals = 3u,
	Atmosphere = 4u,
	Effects = 5u,
};

[[nodiscard]] constexpr uint32_t lightGroupMaskBit( LightGroupId group ) noexcept {
	return uint32_t( 1u ) << static_cast<uint32_t>( group );
}

enum class ContrastRatioConvention : uint8_t {
	DirectKeyToFill = 0u,		   // E_key / E_fill = R
	CombinedHighlightToShadow = 1u // (E_key + E_fill) / E_fill = R
};

enum class CinemaGelId : uint8_t {
	None = 0u,
	FullCTO = 1u,
	HalfCTO = 2u,
	FullCTB = 3u,
	HalfCTB = 4u,
	PlusGreen = 5u,
	MinusGreen = 6u,
	SteelBlue = 7u,
	BastardAmber = 8u,
	SodiumVapor = 9u,
	MoonlightCyan = 10u,
	DeepCrimson = 11u,
};

struct CinemaGelSpec {
	CinemaGelId id = CinemaGelId::None;
	float transmissionR = 1.0f;
	float transmissionG = 1.0f;
	float transmissionB = 1.0f;
	float luminousTransmission = 1.0f;
	float miredShift = 0.0f;
	float duvShift = 0.0f;
};

// Calibrated Rosco/Lee cinema gel optical transmission, mired shift, and CIE 1960 Duv offsets.
inline constexpr std::array<CinemaGelSpec, kCinemaGelCount> kCinemaGelTable = { {
	{ CinemaGelId::None, 1.000f, 1.000f, 1.000f, 1.000f, 0.0f, 0.000f },
	{ CinemaGelId::FullCTO, 1.000f, 0.625f, 0.255f, 0.550f, +159.0f, 0.000f },
	{ CinemaGelId::HalfCTO, 1.000f, 0.780f, 0.500f, 0.710f, +109.0f, 0.000f },
	{ CinemaGelId::FullCTB, 0.340f, 0.665f, 1.000f, 0.360f, -137.0f, 0.000f },
	{ CinemaGelId::HalfCTB, 0.585f, 0.815f, 1.000f, 0.550f, -78.0f, 0.000f },
	{ CinemaGelId::PlusGreen, 0.725f, 1.000f, 0.765f, 0.810f, 0.0f, +0.015f },
	{ CinemaGelId::MinusGreen, 1.000f, 0.610f, 0.945f, 0.620f, 0.0f, -0.015f },
	{ CinemaGelId::SteelBlue, 0.430f, 0.740f, 1.000f, 0.560f, -95.0f, +0.003f },
	{ CinemaGelId::BastardAmber, 1.000f, 0.775f, 0.560f, 0.780f, +72.0f, -0.004f },
	{ CinemaGelId::SodiumVapor, 1.000f, 0.530f, 0.075f, 0.470f, +210.0f, +0.008f },
	{ CinemaGelId::MoonlightCyan, 0.220f, 0.720f, 1.000f, 0.340f, -150.0f, +0.006f },
	{ CinemaGelId::DeepCrimson, 1.000f, 0.055f, 0.035f, 0.120f, +180.0f, -0.018f },
} };

struct CinemaGelSample {
	simd_float3 transmissionRgb{ 1.0f, 1.0f, 1.0f };
	float luminousTransmission = 1.0f;
	float miredShift = 0.0f;
	float duvShift = 0.0f;
};

[[nodiscard]] inline const CinemaGelSpec& cinemaGelSpec( CinemaGelId id ) noexcept {
	const size_t idx = static_cast<size_t>( id );
	return kCinemaGelTable[( idx < kCinemaGelCount ) ? idx : 0u];
}

// Perceptual crossfade between two calibrated cinema gels using geometric log-transmission blending.
[[nodiscard]] inline CinemaGelSample evaluateCinemaGelCrossfade( CinemaGelId gelA, CinemaGelId gelB,
																 float blend01 ) noexcept {
	const CinemaGelSpec& a = cinemaGelSpec( gelA );
	const CinemaGelSpec& b = cinemaGelSpec( gelB );
	const float t = std::clamp( blend01, 0.0f, 1.0f );
	auto logMix = [t]( float va, float vb ) noexcept -> float {
		const float sa = std::max( va, 1e-4f );
		const float sb = std::max( vb, 1e-4f );
		return std::exp( std::log( sa ) * ( 1.0f - t ) + std::log( sb ) * t );
	};

	CinemaGelSample out{};
	out.transmissionRgb = simd_make_float3( logMix( a.transmissionR, b.transmissionR ),
											logMix( a.transmissionG, b.transmissionG ),
											logMix( a.transmissionB, b.transmissionB ) );
	out.luminousTransmission = logMix( a.luminousTransmission, b.luminousTransmission );
	out.miredShift = a.miredShift + ( b.miredShift - a.miredShift ) * t;
	out.duvShift = a.duvShift + ( b.duvShift - a.duvShift ) * t;
	return out;
}

[[nodiscard]] inline float applyMiredShiftToKelvin( float baseKelvin, float miredShift,
													float minKelvin = 1800.0f,
													float maxKelvin = 15000.0f ) noexcept {
	const float clampedBase = std::clamp( baseKelvin, minKelvin, maxKelvin );
	const float baseMired = 1'000'000.0f / clampedBase;
	const float minMired = 1'000'000.0f / std::max( maxKelvin, minKelvin + 1.0f );
	const float maxMired = 1'000'000.0f / std::max( minKelvin, 100.0f );
	const float shiftedMired = std::clamp( baseMired + miredShift, minMired, maxMired );
	return std::clamp( 1'000'000.0f / shiftedMired, minKelvin, maxKelvin );
}

enum class LightingParamId : uint8_t {
	IntensityScalar = 0u,
	LuminousFluxLm = 1u,
	ExposureOffsetEv = 2u,
	ColorTemperatureK = 3u,
	DuvTint = 4u,
	GelTintR = 5u,
	GelTintG = 6u,
	GelTintB = 7u,
	GelMix01 = 8u,
	SpotInnerConeDeg = 9u,
	SpotOuterConeDeg = 10u,
	SoftboxWidthCm = 11u,
	SoftboxHeightCm = 12u,
	DiffusionFrost01 = 13u,
	BarnDoorTopDeg = 14u,
	BarnDoorBottomDeg = 15u,
	BarnDoorLeftDeg = 16u,
	BarnDoorRightDeg = 17u,
	GoboRotationDeg = 18u,
	GoboRotationSpeedDps = 19u,
	GoboFocusBlur01 = 20u,
	VolumetricScatterGain = 21u,
	ShadowSoftnessRadiusCm = 22u,
	StrobeRateHz = 23u,
	TrackSpeedMultiplier = 24u,
	KeyToFillContrastRatio = 25u,
};

enum class AutomationDriverKind : uint8_t {
	TrackArcLengthCm = 0u,
	NormalizedTrackU = 1u,
	ElapsedTimeSec = 2u,
	SubjectDistanceM = 3u,
	SubjectSpeedMps = 4u,
	CameraCueOrTimeOfDay = 5u,
	AudioOrExternalSignal = 6u,
	TriggerLocalAgeSec = 7u,
	MusicalBeatPhase = 8u,
	SpatialZoneWeight = 9u,
	EffectChannelSignal = 10u,
};

enum class AutomationInterpMode : uint8_t {
	Step = 0u,
	Linear = 1u,
	CubicHermite = 2u,
	CatmullRom = 3u,
	PerceptualSquareDimmer = 4u,
	LogStops = 5u,
};

enum class AutomationBlendMode : uint8_t {
	Override = 0u,
	Additive = 1u,
	Multiply = 2u,
	Min = 3u,
	Max = 4u,
	PriorityWeighted = 5u,
};

enum class DimmerCurveProfile : uint8_t {
	Linear = 0u,
	SCurve = 1u,
	Cie1931Perceptual = 2u,
	SquareLaw = 3u,
};

enum class PracticalModulatorKind : uint8_t {
	None = 0u,
	FireCandlePlume = 1u,
	FluorescentBallastFault = 2u,
	ArcWelderStrobe = 3u,
	LightningStormPulse = 4u,
	PassingTrainWindows = 5u,
	WaterCausticBounce = 6u,
	EmergencyDualBeacon = 7u,
};

enum class LightingVolumeShape : uint8_t {
	Sphere = 0u,
	Box = 1u,
	Capsule = 2u,
	SplineCorridor = 3u,
	AltitudeBand = 4u,
};

enum class LightingTriggerKind : uint8_t {
	OnEnterZone = 0u,
	OnExitZone = 1u,
	OnTrackMarker = 2u,
	OnNamedEvent = 3u,
	OnCameraCue = 4u,
	OnCombatOrAudioEvent = 5u,
	OnThresholdCross = 6u,
};

enum class TriggerConflictPolicy : uint8_t {
	Interrupt = 0u,
	Queue = 1u,
	BlendAdditive = 2u,
	IgnoreIfActive = 3u,
};

enum class TriggerActionKind : uint8_t {
	FireDmxCue = 0u,
	TriggerBlackout = 1u,
	ReleaseBlackout = 2u,
	ShiftGelPreset = 3u,
	SearchlightLockOn = 4u,
	SearchlightRelease = 5u,
	FirePulseModulator = 6u,
	EmitCueEvent = 7u,
	ActivateTriggerEnvelope = 8u,
};

enum class TimelinePlaybackState : uint8_t {
	Playing = 0u,
	Paused = 1u,
	Stopped = 2u,
};

enum class EffectChannelKind : uint8_t {
	BlastOverpressurePa = 0u,
	PowerGridVoltage01 = 1u,
	WetnessAndFog01 = 2u,
	ThermalFireFluxWpm2 = 3u,
	AudioSplDb = 4u,
	AudioBass01 = 5u,
	CombatDanger01 = 6u,
	StealthTension01 = 7u,
	SceneAmbientLux = 8u,
	CustomChannel = 9u,
};

enum class EffectTransferCurve : uint8_t {
	Linear = 0u,
	Smoothstep = 1u,
	Power = 2u,
	Log = 3u,
	ThresholdKnee = 4u,
};

// Multi-clock temporal context driving deterministic timelines, diurnal lighting, and BPM chases.
struct LightingTimeContext {
	double timelineElapsedSec = 0.0;
	float dtSec = 1.0f / 60.0f;
	float timeScale = 1.0f;
	float worldTimeOfDayHours = 12.0f;
	float bpm = 120.0f;
	double musicalBeatPhase = 0.0;
	bool reversePlayback = false;
	TimelinePlaybackState playbackState = TimelinePlaybackState::Playing;
};
static_assert( std::is_trivially_copyable_v<LightingTimeContext>,
			   "LightingTimeContext must be trivially copyable" );

// Zero-allocation live physical, electrical, atmospheric, acoustic, and gameplay effect bus snapshot.
struct LightingEffectInputState {
	float blastOverpressurePa = 0.0f;
	simd_float3 blastOriginCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 blastImpulseDir{ 1.0f, 0.0f, 0.0f };
	float powerGridVoltage01 = 1.0f;
	float wetnessAndFog01 = 0.0f;
	float thermalFireFluxWpm2 = 0.0f;
	simd_float3 thermalFirePosCm{ 0.0f, 0.0f, 0.0f };
	float audioSplDb = 40.0f;
	float audioBass01 = 0.0f;
	float combatDanger01 = 0.0f;
	float stealthTension01 = 0.0f;
	float sceneAmbientLux = 500.0f;
	float externalCueSignal = 0.0f;
	std::array<float, kMaxCustomEffectChannels> customChannels{};

	[[nodiscard]] float sampleChannel( EffectChannelKind kind, uint32_t customSlot = 0u ) const noexcept {
		switch ( kind ) {
			case EffectChannelKind::BlastOverpressurePa:
				return blastOverpressurePa;
			case EffectChannelKind::PowerGridVoltage01:
				return powerGridVoltage01;
			case EffectChannelKind::WetnessAndFog01:
				return wetnessAndFog01;
			case EffectChannelKind::ThermalFireFluxWpm2:
				return thermalFireFluxWpm2;
			case EffectChannelKind::AudioSplDb:
				return audioSplDb;
			case EffectChannelKind::AudioBass01:
				return audioBass01;
			case EffectChannelKind::CombatDanger01:
				return combatDanger01;
			case EffectChannelKind::StealthTension01:
				return stealthTension01;
			case EffectChannelKind::SceneAmbientLux:
				return sceneAmbientLux;
			case EffectChannelKind::CustomChannel:
				return ( customSlot < kMaxCustomEffectChannels ) ? customChannels[customSlot] : 0.0f;
		}
		return 0.0f;
	}
};
static_assert( std::is_trivially_copyable_v<LightingEffectInputState>,
			   "LightingEffectInputState must be trivially copyable" );

// Bidirectional cue event interoperable with CameraTrackAutomation & EventBus.
struct LightingCueEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint32_t cueId = 0u;
	uint32_t sourceRigId = kInvalidLightRigId;
	uint32_t sequenceId = 0u;
	uint32_t flags = 0u;
	float fadeDurationSec = 0.0f;
	float payloadValue = 0.0f;
	double timestampSec = 0.0;
};
static_assert( std::is_trivially_copyable_v<LightingCueEvent>,
			   "LightingCueEvent must be trivially copyable for lockless/ring transport" );

struct DmxRigCueTarget {
	uint32_t rigId = 0u;
	float targetDimmer01 = 1.0f;
	float targetCctK = 0.0f; // <= 0 preserves current CCT
	CinemaGelId targetGel = CinemaGelId::None;
	float targetGelMix01 = -1.0f;		 // < 0 preserves current gel mix
	float targetSpotOuterConeDeg = 0.0f; // <= 0 preserves current cone
};
static_assert( std::is_trivially_copyable_v<DmxRigCueTarget>, "DmxRigCueTarget must be trivially copyable" );

struct DmxCueDescriptor {
	uint32_t cueId = 0u;
	float upFadeSec = 2.0f;
	float downFadeSec = 3.0f;
	float delaySec = 0.0f;
	float autoFollowSec = -1.0f;
	uint32_t autoFollowNextCueId = 0u;
	DimmerCurveProfile dimmerCurve = DimmerCurveProfile::Cie1931Perceptual;
	uint32_t targetOffset = 0u;
	uint32_t targetCount = 0u;
};
static_assert( std::is_trivially_copyable_v<DmxCueDescriptor>, "DmxCueDescriptor must be trivially copyable" );

namespace detail {

[[nodiscard]] inline simd_float3
safeNormalize3( simd_float3 v, simd_float3 fallback = simd_make_float3( 1.0f, 0.0f, 0.0f ) ) noexcept {
	const float lenSq = simd_length_squared( v );
	if ( !std::isfinite( lenSq ) || lenSq <= 1e-12f ) {
		return fallback;
	}
	return v / std::sqrt( lenSq );
}

inline void buildOrthonormalBasisFromForward( simd_float3 forwardDir, float rollDeg, simd_float3& outFwd,
											  simd_float3& outTangent, simd_float3& outBitangent ) noexcept {
	outFwd = safeNormalize3( forwardDir, simd_make_float3( 0.0f, 0.0f, -1.0f ) );
	const simd_float3 upHint = ( std::abs( outFwd.z ) > 0.999f ) ? simd_make_float3( 0.0f, 1.0f, 0.0f )
																 : simd_make_float3( 0.0f, 0.0f, 1.0f );
	const simd_float3 t0 = safeNormalize3( simd_cross( upHint, outFwd ), simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	const simd_float3 b0 = safeNormalize3( simd_cross( outFwd, t0 ), simd_make_float3( 0.0f, 1.0f, 0.0f ) );
	if ( std::abs( rollDeg ) > 1e-4f ) {
		const float rad = rollDeg * kLightTrackDegToRad;
		const float c = std::cos( rad );
		const float s = std::sin( rad );
		outTangent = t0 * c + b0 * s;
		outBitangent = -t0 * s + b0 * c;
	} else {
		outTangent = t0;
		outBitangent = b0;
	}
}

[[nodiscard]] inline bool isFinite3( simd_float3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

[[nodiscard]] inline bool isFinite4( simd_float4 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ) && std::isfinite( v.w );
}

[[nodiscard]] inline bool isAreaEmitterShape( AreaLightShape shape, GafferModifierKind gafferKind ) noexcept {
	if ( gafferKind == GafferModifierKind::BounceCard || gafferKind == GafferModifierKind::NegativeFillFlag ||
		 gafferKind == GafferModifierKind::CutterFlag ) {
		return true;
	}
	return shape != kAreaShapeIesSpot && shape != kAreaShapePoint;
}

[[nodiscard]] inline float computeEmitterAreaM2( AreaLightShape shape, GafferModifierKind gafferKind,
												 float softboxWidthCm, float softboxHeightCm,
												 float diskRadiusCm ) noexcept {
	if ( gafferKind == GafferModifierKind::BounceCard || gafferKind == GafferModifierKind::NegativeFillFlag ||
		 gafferKind == GafferModifierKind::CutterFlag ) {
		const float wM = std::max( softboxWidthCm, 1.0f ) * kLightTrackCmToM;
		const float hM = std::max( softboxHeightCm, 1.0f ) * kLightTrackCmToM;
		return std::max( wM * hM, 1e-4f );
	}
	switch ( shape ) {
		case kAreaShapeDisk: {
			const float rM = std::max( diskRadiusCm, 0.5f ) * kLightTrackCmToM;
			return std::max( kLightTrackPi * rM * rM, 1e-4f );
		}
		case kAreaShapeTube: {
			const float lenM = std::max( softboxWidthCm, 1.0f ) * kLightTrackCmToM;
			const float rM = std::max( diskRadiusCm, 0.25f ) * kLightTrackCmToM;
			return std::max( kLightTrackTwoPi * rM * lenM + 4.0f * kLightTrackPi * rM * rM, 1e-4f );
		}
		case kAreaShapeRect:
		case kAreaShapePolygon:
		case kAreaShapeIesSpot:
		case kAreaShapePoint: {
			const float wM = std::max( softboxWidthCm, 1.0f ) * kLightTrackCmToM;
			const float hM = std::max( softboxHeightCm, 1.0f ) * kLightTrackCmToM;
			return std::max( wM * hM, 1e-4f );
		}
	}
	return 1.0f;
}

} // namespace detail

// Complete evaluated per-frame state for a tracked & automated lighting rig, with direct
// zero-allocation packing to 128-byte AreaLightGpuRecord and 32-byte SpectralIlluminantSample.
struct AutomatedLightRigState {
	uint32_t rigId = 0u;
	LightingRigKind rigKind = LightingRigKind::StaticFixture;
	GafferModifierKind gafferKind = GafferModifierKind::None;
	LightGroupId groupId = LightGroupId::Key;
	AreaLightShape shape = kAreaShapeRect;
	uint32_t areaFlags = kAreaFlagNone;
	uint64_t channelMask = kLightChannelAll;
	bool enabled = true;
	bool castsShadows = true;

	simd_float3 positionCm{ 0.0f, 0.0f, 250.0f };
	simd_float3 aimTargetCm{ 0.0f, 0.0f, 150.0f };
	simd_float3 forwardDir{ 0.0f, 0.0f, -1.0f };
	simd_float3 tangentDir{ 1.0f, 0.0f, 0.0f };
	simd_float3 bitangentDir{ 0.0f, 1.0f, 0.0f };
	float yokeYawDeg = 0.0f;
	float yokePitchDeg = 0.0f;
	float trackArcLengthCm = 0.0f;
	float normalizedTrackU = 0.0f;
	float subjectDistanceM = 2.0f;
	float pendulumAngleXRad = 0.0f;
	float pendulumAngleYRad = 0.0f;

	float intensityScalar = 1.0f;
	float dimmerCommand01 = 1.0f;
	float filamentThermalState01 = 1.0f;
	float luminousFluxLm = 3000.0f;
	float peakCandela = 238.7324f;
	float luminanceNits = 954.9296f;
	float exposureOffsetEv = 0.0f;
	float targetIlluminanceLux = 0.0f;
	float evaluatedSubjectIlluminanceLux = 0.0f;
	float evaluatedKeyToFillRatio = 0.0f;
	float colorTemperatureK = 5600.0f;
	float duvTint = 0.0f;
	simd_float3 gelTintRgb{ 1.0f, 1.0f, 1.0f };
	float gelMix01 = 0.0f;
	simd_float3 resolvedLinearColorRgb{ 1.0f, 1.0f, 1.0f };

	float spotInnerConeDeg = 18.0f;
	float spotOuterConeDeg = 35.0f;
	float softboxWidthCm = 100.0f;
	float softboxHeightCm = 100.0f;
	float diskRadiusCm = 25.0f;
	float influenceRadiusCm = 2500.0f;
	float diffusionFrost01 = 0.0f;
	simd_float4 barnDoorsDeg{ 0.0f, 0.0f, 0.0f, 0.0f }; // x=left, y=right, z=top, w=bottom
	uint16_t iesSlice = static_cast<uint16_t>( kAreaInvalidTexSlice );
	uint16_t goboSlice = static_cast<uint16_t>( kAreaInvalidTexSlice );
	uint16_t emitterTexSlice = static_cast<uint16_t>( kAreaInvalidTexSlice );
	float goboRotationDeg = 0.0f;
	float goboRotationSpeedDps = 0.0f;
	float goboFocusBlur01 = 0.0f;
	float goboFovDeg = 55.0f;
	float volumetricScatterGain = 1.0f;
	float shadowSoftnessRadiusCm = 10.0f;
	float strobeRateHz = 0.0f;
	float trackSpeedMultiplier = 1.0f;
	float negativeFillAbsorption01 = 0.0f;
	float bounceReflectance01 = 0.85f;
	float flickerSeed = 0.0f;

	bool constantIlluminanceClamped = false;
	bool collisionPulledIn = false;
	bool yokeTravelClamped = false;
	bool searchlightLockedOn = false;

	[[nodiscard]] bool isAllFinite() const noexcept {
		return detail::isFinite3( positionCm ) && detail::isFinite3( aimTargetCm ) &&
			   detail::isFinite3( forwardDir ) && detail::isFinite3( tangentDir ) &&
			   detail::isFinite3( bitangentDir ) && std::isfinite( yokeYawDeg ) &&
			   std::isfinite( yokePitchDeg ) && std::isfinite( trackArcLengthCm ) &&
			   std::isfinite( normalizedTrackU ) && std::isfinite( subjectDistanceM ) &&
			   std::isfinite( pendulumAngleXRad ) && std::isfinite( pendulumAngleYRad ) &&
			   std::isfinite( intensityScalar ) && std::isfinite( dimmerCommand01 ) &&
			   std::isfinite( filamentThermalState01 ) && std::isfinite( luminousFluxLm ) &&
			   std::isfinite( peakCandela ) && std::isfinite( luminanceNits ) &&
			   std::isfinite( exposureOffsetEv ) && std::isfinite( targetIlluminanceLux ) &&
			   std::isfinite( evaluatedSubjectIlluminanceLux ) && std::isfinite( evaluatedKeyToFillRatio ) &&
			   std::isfinite( colorTemperatureK ) && std::isfinite( duvTint ) &&
			   detail::isFinite3( gelTintRgb ) && std::isfinite( gelMix01 ) &&
			   detail::isFinite3( resolvedLinearColorRgb ) && std::isfinite( spotInnerConeDeg ) &&
			   std::isfinite( spotOuterConeDeg ) && std::isfinite( softboxWidthCm ) &&
			   std::isfinite( softboxHeightCm ) && std::isfinite( diskRadiusCm ) &&
			   std::isfinite( influenceRadiusCm ) && std::isfinite( diffusionFrost01 ) &&
			   detail::isFinite4( barnDoorsDeg ) && std::isfinite( goboRotationDeg ) &&
			   std::isfinite( goboRotationSpeedDps ) && std::isfinite( goboFocusBlur01 ) &&
			   std::isfinite( goboFovDeg ) && std::isfinite( volumetricScatterGain ) &&
			   std::isfinite( shadowSoftnessRadiusCm ) && std::isfinite( strobeRateHz ) &&
			   std::isfinite( trackSpeedMultiplier ) && std::isfinite( negativeFillAbsorption01 ) &&
			   std::isfinite( bounceReflectance01 ) && std::isfinite( flickerSeed );
	}

	[[nodiscard]] AreaLightGpuRecord toAreaLightGpuRecord() const noexcept {
		AreaLightGpuRecord g{};
		simd_float3 fwd{}, t{}, b{};
		detail::buildOrthonormalBasisFromForward( forwardDir, goboRotationDeg, fwd, t, b );

		AreaLightShape outShape = shape;
		uint32_t gpuFlags = areaFlags;

		const simd_float4 barnRad =
			simd_make_float4( std::clamp( barnDoorsDeg.x, 0.0f, 85.0f ) * kLightTrackDegToRad,
							  std::clamp( barnDoorsDeg.y, 0.0f, 85.0f ) * kLightTrackDegToRad,
							  std::clamp( barnDoorsDeg.z, 0.0f, 85.0f ) * kLightTrackDegToRad,
							  std::clamp( barnDoorsDeg.w, 0.0f, 85.0f ) * kLightTrackDegToRad );
		if ( barnRad.x > 1e-4f || barnRad.y > 1e-4f || barnRad.z > 1e-4f || barnRad.w > 1e-4f ) {
			gpuFlags |= kAreaFlagBarnDoors;
		}
		if ( iesSlice != static_cast<uint16_t>( kAreaInvalidTexSlice ) ) {
			gpuFlags |= kAreaFlagUseIes;
		}
		if ( goboSlice != static_cast<uint16_t>( kAreaInvalidTexSlice ) ) {
			gpuFlags |= kAreaFlagUseGobo;
		}
		if ( emitterTexSlice != static_cast<uint16_t>( kAreaInvalidTexSlice ) ) {
			gpuFlags |= kAreaFlagTexturedEmitter;
		}
		if ( volumetricScatterGain > 1e-3f && ( gpuFlags & kAreaFlagUseGobo ) != 0u ) {
			gpuFlags |= kAreaFlagVolumetricGodRays;
		}

		simd_float3 col = resolvedLinearColorRgb;
		float peakStrength = std::max( luminanceNits, 0.0f );
		float scaleVal = enabled ? std::max( intensityScalar, 0.0f ) : 0.0f;

		if ( gafferKind == GafferModifierKind::NegativeFillFlag ||
			 gafferKind == GafferModifierKind::CutterFlag ) {
			outShape = kAreaShapeRect;
			gpuFlags |= kAreaFlagNegativeFill;
			col = simd_make_float3( 0.0f, 0.0f, 0.0f );
			peakStrength = 1.0f;
			scaleVal = enabled ? -std::clamp( negativeFillAbsorption01, 0.0f, 1.0f ) : 0.0f;
		} else if ( gafferKind == GafferModifierKind::BounceCard ) {
			outShape = kAreaShapeRect;
			gpuFlags |= kAreaFlagBounceCard;
			const float refl = std::clamp( bounceReflectance01, 0.0f, 1.0f );
			col = simd_make_float3( col.x * refl, col.y * refl, col.z * refl );
			peakStrength = std::max( luminanceNits, 0.0f );
		} else if ( outShape == kAreaShapeIesSpot || outShape == kAreaShapePoint ) {
			peakStrength = std::max( peakCandela, 0.0f );
			if ( outShape == kAreaShapeIesSpot && ( gpuFlags & kAreaFlagUseIes ) == 0u ) {
				gpuFlags |= kAreaFlagSpotCone;
			}
		}

		if ( outShape == kAreaShapeTube ) {
			const float halfLen = 0.5f * std::max( softboxWidthCm, 1.0f );
			const float tubeRadius = std::max( diskRadiusCm, 0.25f );
			const simd_float3 tubeEndA = positionCm - t * halfLen;
			const simd_float3 tubeEndB = positionCm + t * halfLen;
			g.posRadiusCm = simd_make_float4( tubeEndA.x, tubeEndA.y, tubeEndA.z, influenceRadiusCm );
			g.tangentHalfW = simd_make_float4( tubeEndB.x, tubeEndB.y, tubeEndB.z, tubeRadius );
			g.bitangentHalfH = simd_make_float4( t.x, t.y, t.z, halfLen );
		} else if ( outShape == kAreaShapeDisk ) {
			const float r = std::max( diskRadiusCm, 0.5f );
			g.posRadiusCm = simd_make_float4( positionCm.x, positionCm.y, positionCm.z, influenceRadiusCm );
			g.tangentHalfW = simd_make_float4( t.x, t.y, t.z, r );
			g.bitangentHalfH = simd_make_float4( b.x, b.y, b.z, r );
		} else if ( ( gpuFlags & kAreaFlagSpotCone ) != 0u ) {
			const float innerDeg = std::clamp( spotInnerConeDeg, 0.5f, 89.0f );
			const float outerDeg = std::clamp( std::max( spotOuterConeDeg, innerDeg + 0.5f ), 1.0f, 89.5f );
			const float cosInner = std::cos( innerDeg * kLightTrackDegToRad );
			const float cosOuter = std::cos( outerDeg * kLightTrackDegToRad );
			g.posRadiusCm = simd_make_float4( positionCm.x, positionCm.y, positionCm.z, influenceRadiusCm );
			g.tangentHalfW = simd_make_float4( t.x, t.y, t.z, cosInner );
			g.bitangentHalfH = simd_make_float4( b.x, b.y, b.z, cosOuter );
		} else {
			const float halfW = 0.5f * std::max( softboxWidthCm, 1.0f );
			const float halfH = 0.5f * std::max( softboxHeightCm, 1.0f );
			g.posRadiusCm = simd_make_float4( positionCm.x, positionCm.y, positionCm.z, influenceRadiusCm );
			g.tangentHalfW = simd_make_float4( t.x, t.y, t.z, halfW );
			g.bitangentHalfH = simd_make_float4( b.x, b.y, b.z, halfH );
		}

		g.normalPeak = simd_make_float4( fwd.x, fwd.y, fwd.z, peakStrength );
		g.colorScale = simd_make_float4( col.x, col.y, col.z, scaleVal );
		g.barnDoorsRad = barnRad;
		g.meta = simd_make_uint4( ( static_cast<uint32_t>( outShape ) & 0xFFu ) | ( gpuFlags << 8u ),
								  ( static_cast<uint32_t>( iesSlice ) & 0xFFFFu ) |
									  ( ( static_cast<uint32_t>( goboSlice ) & 0xFFFFu ) << 16u ),
								  0u,
								  ( static_cast<uint32_t>( emitterTexSlice ) & 0xFFFFu ) |
									  ( ( static_cast<uint32_t>( kFlickerSteady ) & 0xFFu ) << 16u ) );
		g.channelMaskLo = static_cast<uint32_t>( channelMask & 0xFFFFFFFFull );
		g.channelMaskHi = static_cast<uint32_t>( channelMask >> 32u );
		const float effGoboFov = std::clamp(
			goboFovDeg * ( 1.0f + 0.25f * std::clamp( goboFocusBlur01, 0.0f, 1.0f ) ), 5.0f, 150.0f );
		g.goboTanHalfFov = std::tan( 0.5f * effGoboFov * kLightTrackDegToRad );
		g.flickerSeed = flickerSeed;
		return g;
	}

	// Exports a 32-byte PhysicalFieldBus SpectralIlluminantSample for cross-subsystem spectral coupling.
	[[nodiscard]] engine::core::fields::SpectralIlluminantSample
	toSpectralIlluminantSample( uint32_t illuminantId = 0u, bool dominant = false ) const noexcept {
		engine::core::fields::SpectralIlluminantSample out{};
		out.illuminantId = illuminantId;
		out.cctKelvin = std::clamp( colorTemperatureK, 1800.0f, 15000.0f );
		out.tintDuv = std::clamp( duvTint, -0.05f, 0.05f );
		out.intensityLux = enabled ? std::max( evaluatedSubjectIlluminanceLux, 0.0f ) : 0.0f;
		// Direction pointing from subject toward the light source (convention for PhysicalFieldBus).
		const simd_float3 toLight = detail::safeNormalize3( -forwardDir, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
		out.dirX = toLight.x;
		out.dirY = toLight.y;
		out.dirZ = toLight.z;
		uint32_t flags = engine::core::fields::kIlluminantFlagNone;
		if ( dominant ) {
			flags |= engine::core::fields::kIlluminantFlagDominant;
		}
		if ( castsShadows ) {
			flags |= engine::core::fields::kIlluminantFlagCastsShadows;
		}
		out.flags = flags;
		return out;
	}
};
static_assert( std::is_trivially_copyable_v<AutomatedLightRigState>,
			   "AutomatedLightRigState must be trivially copyable" );

} // namespace engine::render::lighting::tracks

#endif // ORRA_ENGINE_RENDER_LIGHTING_TRACKS_AND_AUTOMATION_H
