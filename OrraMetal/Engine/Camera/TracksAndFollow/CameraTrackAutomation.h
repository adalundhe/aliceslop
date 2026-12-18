#pragma once
#ifndef ORRA_CAMERA_TRACK_AUTOMATION_H_INCLUDED
#define ORRA_CAMERA_TRACK_AUTOMATION_H_INCLUDED

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#include <string_view>
#include <type_traits>

namespace engine::camera::tracks {

inline constexpr double kAutoPi = 3.14159265358979323846;
inline constexpr float kAutoPiF = 3.14159265358979323846f;
inline constexpr float kAutoDegToRad = kAutoPiF / 180.0f;
inline constexpr float kAutoRadToDeg = 180.0f / kAutoPiF;
inline constexpr uint32_t kInvalidAutomationId = 0xFFFFFFFFu;
inline constexpr uint32_t kMaxVolumeParamOverrides = 8u;
inline constexpr uint32_t kMaxCustomEffectChannels = 16u;

// Stable 32-bit FNV-1a ID hash for authoring named cues, zones, events, and landmarks
// while keeping hot-path runtime evaluation 100% integer-keyed and zero-allocation.
[[nodiscard]] constexpr uint32_t hashAutomationId( std::string_view name ) noexcept {
	uint32_t h = 2166136261u;
	for ( const char ch : name ) {
		h ^= static_cast<uint32_t>( static_cast<unsigned char>( ch ) );
		h *= 16777619u;
	}
	return h;
}

enum class CameraParamId : uint8_t {
	FocusDistanceM = 0,
	FocalLengthMm = 1,
	ApertureFStop = 2,
	ShutterAngleDeg = 3,
	IsoSensitivity = 4,
	ExposureBiasEv = 5,
	VariableNdStops = 6,
	AnamorphicSqueeze = 7,
	ScheimpflugTiltDeg = 8,
	ScheimpflugSwingDeg = 9,
	WhiteBalanceKelvin = 10,
	WhiteBalanceTint = 11,
	DutchRollDeg = 12,
	TrackSpeedMultiplier = 13,
	AimLeadDistanceCm = 14,
	OpticalFilterStrength = 15,
	ProMistStrength = 16,
	HandheldTraumaAmplitude = 17,
	LookAtBlendWeight = 18,
	SubjectScreenOffsetX = 19,
	SubjectScreenOffsetY = 20,
	Count = 21,
};

inline constexpr size_t kCameraParamCount = static_cast<size_t>( CameraParamId::Count );

struct CameraParamTraits {
	float minValue = 0.0f;
	float maxValue = 1.0f;
	float defaultValue = 0.0f;
	bool blendInDiopters = false;
	bool blendInLogStops = false;
};

[[nodiscard]] constexpr CameraParamTraits cameraParamTraits( CameraParamId id ) noexcept {
	switch ( id ) {
		case CameraParamId::FocusDistanceM:
			return CameraParamTraits{ 0.05f, 10000.0f, 3.5f, true, false };
		case CameraParamId::FocalLengthMm:
			return CameraParamTraits{ 8.0f, 600.0f, 35.0f, false, true };
		case CameraParamId::ApertureFStop:
			return CameraParamTraits{ 0.7f, 64.0f, 2.8f, false, true };
		case CameraParamId::ShutterAngleDeg:
			return CameraParamTraits{ 0.1f, 360.0f, 180.0f, false, true };
		case CameraParamId::IsoSensitivity:
			return CameraParamTraits{ 12.5f, 409600.0f, 800.0f, false, true };
		case CameraParamId::ExposureBiasEv:
			return CameraParamTraits{ -12.0f, 12.0f, 0.0f, false, false };
		case CameraParamId::VariableNdStops:
			return CameraParamTraits{ 0.0f, 12.0f, 0.0f, false, false };
		case CameraParamId::AnamorphicSqueeze:
			return CameraParamTraits{ 1.0f, 2.5f, 1.0f, false, false };
		case CameraParamId::ScheimpflugTiltDeg:
			return CameraParamTraits{ -25.0f, 25.0f, 0.0f, false, false };
		case CameraParamId::ScheimpflugSwingDeg:
			return CameraParamTraits{ -25.0f, 25.0f, 0.0f, false, false };
		case CameraParamId::WhiteBalanceKelvin:
			return CameraParamTraits{ 1500.0f, 25000.0f, 5600.0f, false, false };
		case CameraParamId::WhiteBalanceTint:
			return CameraParamTraits{ -100.0f, 100.0f, 0.0f, false, false };
		case CameraParamId::DutchRollDeg:
			return CameraParamTraits{ -180.0f, 180.0f, 0.0f, false, false };
		case CameraParamId::TrackSpeedMultiplier:
			return CameraParamTraits{ 0.0f, 20.0f, 1.0f, false, false };
		case CameraParamId::AimLeadDistanceCm:
			return CameraParamTraits{ -5000.0f, 5000.0f, 0.0f, false, false };
		case CameraParamId::OpticalFilterStrength:
			return CameraParamTraits{ 0.0f, 1.0f, 0.0f, false, false };
		case CameraParamId::ProMistStrength:
			return CameraParamTraits{ 0.0f, 1.0f, 0.0f, false, false };
		case CameraParamId::HandheldTraumaAmplitude:
			return CameraParamTraits{ 0.0f, 2.0f, 0.0f, false, false };
		case CameraParamId::LookAtBlendWeight:
			return CameraParamTraits{ 0.0f, 1.0f, 1.0f, false, false };
		case CameraParamId::SubjectScreenOffsetX:
			return CameraParamTraits{ -0.5f, 0.5f, 0.0f, false, false };
		case CameraParamId::SubjectScreenOffsetY:
			return CameraParamTraits{ -0.5f, 0.5f, 0.0f, false, false };
		case CameraParamId::Count:
			break;
	}
	return CameraParamTraits{};
}

[[nodiscard]] constexpr std::array<float, kCameraParamCount> makeDefaultCameraParams() noexcept {
	std::array<float, kCameraParamCount> out{};
	for ( size_t i = 0u; i < kCameraParamCount; ++i ) {
		out[i] = cameraParamTraits( static_cast<CameraParamId>( i ) ).defaultValue;
	}
	return out;
}

enum class AutomationPillar : uint8_t {
	Location = 0,
	EventTrigger = 1,
	Temporal = 2,
	Effect = 3,
	CoupledSolver = 4,
};

enum class AutomationDriverDomain : uint8_t {
	TrackArcLengthCm = 0,
	NormalizedTrackU = 1,
	ElapsedTimeSec = 2,
	SubjectDistanceM = 3,
	SubjectSpeedMps = 4,
	ExternalScalarSignal = 5,
	WorldTimeOfDayHours = 6,
	TriggerLocalAgeSec = 7,
	MusicalBeatPhase = 8,
	LandmarkProximityM = 9,
	CameraAltitudeCm = 10,
	SpatialVolumeWeight = 11,
	EffectChannelValue = 12,
};

enum class CurveInterpMode : uint8_t {
	Step = 0,
	Linear = 1,
	CubicHermite = 2,
	CatmullRom = 3,
	DiopterLinear = 4,
	LogStops = 5,
};

enum class CurveExtrapolationMode : uint8_t {
	Clamp = 0,
	Loop = 1,
	PingPong = 2,
};

enum class ModulatorType : uint8_t {
	None = 0,
	SineLfo = 1,
	TriangleLfo = 2,
	MultiOctaveOrganicNoise = 3,
	AdsrEnvelope = 4,
	SpringDamperFollower = 5,
	ExpressionRemap = 6,
};

enum class ExpressionRemapOp : uint8_t {
	Clamp = 0,
	Smoothstep = 1,
	Pow = 2,
	Inverse = 3,
};

enum class AutomationBlendMode : uint8_t {
	Override = 0,
	Additive = 1,
	Multiply = 2,
	Min = 3,
	Max = 4,
	PriorityWeighted = 5,
};

struct AutomationKeyframe {
	double domain = 0.0;
	float value = 0.0f;
	float inTangent = 0.0f;
	float outTangent = 0.0f;
	CurveInterpMode interp = CurveInterpMode::Linear;
};

struct LaneModulatorDesc {
	ModulatorType type = ModulatorType::None;
	ExpressionRemapOp remapOp = ExpressionRemapOp::Clamp;
	float frequencyHz = 1.0f;
	float amplitude = 0.0f;
	float phaseOffsetRad = 0.0f;
	float dcOffset = 0.0f;
	uint32_t noiseOctaves = 3u;
	float noisePersistence = 0.5f;
	float noiseLacunarity = 2.0f;
	uint32_t noiseSeed = 1337u;
	float adsrAttackSec = 0.05f;
	float adsrDecaySec = 0.15f;
	float adsrSustainLevel = 0.6f;
	float adsrReleaseSec = 0.35f;
	float adsrHoldDurationSec = 0.25f;
	float springOmega = 10.0f;
	float springDamping = 0.9f;
	float remapMin = 0.0f;
	float remapMax = 1.0f;
	float remapExponent = 1.0f;
	bool beatSynced = false;
	bool multiplicative = false;
};

enum class AutomationVolumeShape : uint8_t {
	Sphere = 0,
	Box = 1,
	Capsule = 2,
	SplineCorridor = 3,
	AltitudeBand = 4,
};

enum class VolumeProbeSource : uint8_t {
	CameraPosition = 0,
	SubjectPosition = 1,
	MaxOfCameraOrSubject = 2,
};

struct SpatialVolumeParamTarget {
	CameraParamId param = CameraParamId::FocusDistanceM;
	AutomationBlendMode blendMode = AutomationBlendMode::Override;
	float targetValue = 0.0f;
	bool enabled = false;
};

struct SpatialAutomationVolumeDesc {
	uint32_t volumeId = 0u;
	int32_t priority = 0;
	AutomationVolumeShape shape = AutomationVolumeShape::Sphere;
	VolumeProbeSource probeSource = VolumeProbeSource::CameraPosition;
	bool enabled = true;
	float featherMarginCm = 150.0f;
	float layerWeight = 1.0f;
	simd_float3 centerCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 halfExtentsOrEndCm{ 200.0f, 200.0f, 200.0f };
	simd_quatf rotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	float radiusCm = 200.0f;
	float minAltitudeCm = 0.0f;
	float maxAltitudeCm = 500.0f;
	uint32_t corridorSamples = 24u;
	const void* corridorTrackOpaque = nullptr;
	std::array<SpatialVolumeParamTarget, kMaxVolumeParamOverrides> overrides{};
	uint32_t overrideCount = 0u;

	bool addParamTarget( CameraParamId param, float targetValue,
						 AutomationBlendMode blendMode = AutomationBlendMode::Override ) noexcept {
		if ( overrideCount >= kMaxVolumeParamOverrides ) {
			return false;
		}
		overrides[overrideCount++] = SpatialVolumeParamTarget{ param, blendMode, targetValue, true };
		return true;
	}
};

enum class TrackMarkerDomain : uint8_t {
	ArcLengthCm = 0,
	NormalizedTrackU = 1,
	ElapsedTimeSec = 2,
};

enum class CueDirection : uint8_t {
	CameraToExternal = 0,
	ExternalToCamera = 1,
};

// Trivially copyable cross-system cue compatible with engine::events::EventBus and LightingTrackAndAutomation.
struct AutomationCueEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint32_t cueId = 0u;
	uint32_t sourceRuleOrMarkerId = 0u;
	float payloadValue = 0.0f;
	float fadeDurationSec = 0.5f;
	double sourceTrackPositionCm = 0.0;
	double shotTimeSec = 0.0;
	uint32_t frameIndex = 0u;
	CueDirection direction = CueDirection::CameraToExternal;
};
static_assert( std::is_trivially_copyable_v<AutomationCueEvent>,
			   "AutomationCueEvent must remain trivially copyable for EventBus ring transport" );

struct SpatialTrackMarkerDesc {
	uint32_t markerId = 0u;
	uint32_t cueId = 0u;
	TrackMarkerDomain domain = TrackMarkerDomain::ArcLengthCm;
	double triggerValue = 0.0;
	double hysteresis = 5.0;
	float payloadValue = 1.0f;
	float fadeDurationSec = 0.5f;
	bool triggerOnForward = true;
	bool triggerOnReverse = false;
	bool oneShot = false;
	bool enabled = true;
};

enum class AutomationTriggerKind : uint8_t {
	OnEnterZone = 0,
	OnExitZone = 1,
	OnTrackMarker = 2,
	OnNamedEvent = 3,
	OnCueReceived = 4,
	OnThresholdCross = 5,
};

enum class TriggerConflictPolicy : uint8_t {
	Interrupt = 0,
	Queue = 1,
	BlendAdditive = 2,
	IgnoreIfActive = 3,
};

enum class TriggerActionKind : uint8_t {
	RackFocusPull = 0,
	AdsrParamPulse = 1,
	SwapLayerWeight = 2,
	EmitCue = 3,
	TrackSpeedRamp = 4,
	SetFocusMode = 5,
};

enum class CameraEffectChannel : uint8_t {
	BlastOverpressurePa = 0,
	WetnessAndFog01 = 1,
	ThermalHeat01 = 2,
	AudioSplDb = 3,
	AudioBass01 = 4,
	CharacterExertion01 = 5,
	HeartRateBpm = 6,
	ConcussionOrFlash01 = 7,
	StealthOrFocusState01 = 8,
	CombatIntensity01 = 9,
	SceneLuminanceNits = 10,
	CustomSlot = 11,
};

struct AutomationTriggerRuleDesc {
	uint32_t ruleId = 0u;
	AutomationTriggerKind triggerKind = AutomationTriggerKind::OnTrackMarker;
	TriggerConflictPolicy conflictPolicy = TriggerConflictPolicy::Interrupt;
	TriggerActionKind actionKind = TriggerActionKind::RackFocusPull;
	uint32_t sourceId = 0u;
	AutomationDriverDomain thresholdDomain = AutomationDriverDomain::SubjectDistanceM;
	float thresholdValue = 0.0f;
	float hysteresis = 0.05f;
	bool triggerOnRisingEdge = true;
	float cooldownSec = 0.0f;
	bool oneShot = false;
	bool enabled = true;

	CameraParamId targetParam = CameraParamId::FocusDistanceM;
	AutomationBlendMode actionBlendMode = AutomationBlendMode::Override;
	int32_t actionPriority = 100;
	uint32_t targetLaneOrCueId = 0u;
	float startValue = 0.0f;
	bool useCurrentAsStart = true;
	float targetValue = 1.0f;
	float durationSec = 0.75f;
	float attackSec = 0.05f;
	float decaySec = 0.15f;
	float sustainLevel = 0.5f;
	float releaseSec = 0.35f;
	float fadeDurationSec = 0.5f;
	uint8_t focusModeTarget = 0u;
	CameraEffectChannel thresholdEffectChannel = CameraEffectChannel::BlastOverpressurePa;
	simd_float3 thresholdLandmarkPosCm{ 0.0f, 0.0f, 0.0f };
};

enum class TimelinePlaybackState : uint8_t {
	Stopped = 0,
	Playing = 1,
	Paused = 2,
	Reversed = 3,
};

struct TemporalClockState {
	double shotTimelineSec = 0.0;
	float shotTimeScale = 1.0f;
	TimelinePlaybackState playbackState = TimelinePlaybackState::Playing;
	double worldTimeOfDayHours = 12.0;
	float worldTimeOfDayRateHoursPerSec = 0.0f;
	double musicalBeatPhase = 0.0;
	float musicalBpm = 120.0f;
	bool advanceBeatClock = true;
	double shotDurationSec = 0.0;
	bool loopShotTimeline = false;
};

enum class EffectTransferCurve : uint8_t {
	Linear = 0,
	Smoothstep = 1,
	Power = 2,
	Log = 3,
	ThresholdKnee = 4,
};

struct CameraEffectInputState {
	float blastOverpressurePa = 0.0f;
	float wetnessAndFog01 = 0.0f;
	float thermalHeat01 = 0.0f;
	float audioSplDb = 40.0f;
	float audioBass01 = 0.0f;
	float characterExertion01 = 0.0f;
	float heartRateBpm = 68.0f;
	float concussionOrFlash01 = 0.0f;
	float stealthOrFocusState01 = 0.0f;
	float combatIntensity01 = 0.0f;
	float sceneLuminanceNits = 100.0f;
	std::array<float, kMaxCustomEffectChannels> customChannels{};

	[[nodiscard]] float readChannel( CameraEffectChannel channel, uint32_t customSlot = 0u ) const noexcept {
		switch ( channel ) {
			case CameraEffectChannel::BlastOverpressurePa:
				return blastOverpressurePa;
			case CameraEffectChannel::WetnessAndFog01:
				return wetnessAndFog01;
			case CameraEffectChannel::ThermalHeat01:
				return thermalHeat01;
			case CameraEffectChannel::AudioSplDb:
				return audioSplDb;
			case CameraEffectChannel::AudioBass01:
				return audioBass01;
			case CameraEffectChannel::CharacterExertion01:
				return characterExertion01;
			case CameraEffectChannel::HeartRateBpm:
				return heartRateBpm;
			case CameraEffectChannel::ConcussionOrFlash01:
				return concussionOrFlash01;
			case CameraEffectChannel::StealthOrFocusState01:
				return stealthOrFocusState01;
			case CameraEffectChannel::CombatIntensity01:
				return combatIntensity01;
			case CameraEffectChannel::SceneLuminanceNits:
				return sceneLuminanceNits;
			case CameraEffectChannel::CustomSlot:
				return ( customSlot < kMaxCustomEffectChannels ) ? customChannels[customSlot] : 0.0f;
		}
		return 0.0f;
	}
};

struct EffectAutomationBindingDesc {
	uint32_t bindingId = 0u;
	CameraEffectChannel channel = CameraEffectChannel::BlastOverpressurePa;
	uint32_t customChannelId = 0u;
	CameraParamId targetParam = CameraParamId::HandheldTraumaAmplitude;
	AutomationBlendMode blendMode = AutomationBlendMode::Additive;
	int32_t priority = 50;
	float layerWeight = 1.0f;
	EffectTransferCurve transferCurve = EffectTransferCurve::Linear;
	float inputMin = 0.0f;
	float inputMax = 1.0f;
	float outputMin = 0.0f;
	float outputMax = 1.0f;
	float curveExponent = 1.0f;
	float kneeThreshold = 0.25f;
	float kneeWidth = 0.15f;
	float attackTimeSec = 0.02f;
	float releaseTimeSec = 0.80f;
	bool enableSpringRecoil = false;
	float springOmega = 18.0f;
	float springDamping = 0.45f;
	float recoilImpulseGain = 0.0f;
	bool enablePulseOscillator = false;
	float pulseRateScaleHzPerUnit = 0.0f;
	float pulseAmplitude = 0.0f;
	bool enabled = true;
};

enum class FocusAutomationMode : uint8_t {
	ManualOrCurve = 0,
	ProgrammedRackFocus = 1,
	ContinuousSubjectAF = 2,
	DualSubjectSplitFocus = 3,
	AutoScheimpflug3Point = 4,
};

enum class AfTrackingState : uint8_t {
	Unlocked = 0,
	LockedOnSubject = 1,
	OcclusionGraceHold = 2,
	HandoffToSpline = 3,
};

struct FocusServoDynamicsDesc {
	float barrelTotalSweepDeg = 270.0f;
	float barrelMinDiopter = 0.0f;
	float barrelMaxDiopter = 4.0f;
	float maxGearVelocityDegPerSec = 360.0f;
	float maxGearAccelDegPerSec2 = 1800.0f;
	float gearBacklashDeg = 0.35f;
	float focusBreathingCoeff = 0.0f;
	bool compensateFocusBreathing = false;
	bool enableServoDynamics = true;
};

struct ContinuousAfDesc {
	float predictiveLeadSec = 0.06f;
	float occlusionGraceHoldSec = 0.25f;
	float occlusionDepthJumpThresholdM = 1.0f;
	float splineHandoffDurationSec = 0.45f;
	float trackingOmega = 16.0f;
};

struct DualSubjectSplitResult {
	float optimalFocusDistanceM = 3.5f;
	float requiredApertureFStop = 2.8f;
	float nearCocMm = 0.0f;
	float farCocMm = 0.0f;
	bool withinLensApertureLimits = true;
};

struct AutoScheimpflugResult {
	bool valid = false;
	float focusDistanceM = 3.5f;
	float tiltDeg = 0.0f;
	float swingDeg = 0.0f;
	float maxPointAbsCocMm = 0.0f;
	simd_float3 planeCoefficients{ 0.0f, 0.0f, 0.0f };
};

struct DollyZoomDesc {
	bool enabled = false;
	float lockedTanHalfFovScale =
		0.0f; // mm per metre: focalLengthMm = lockedTanHalfFovScale * subjectDistanceM
	float minFocalLengthMm = 12.0f;
	float maxFocalLengthMm = 600.0f;
	bool compensateFocusBreathing = false;
	bool useAxialCameraDepth = false;

	void lockFromReference( float referenceFocalLengthMm, float referenceSubjectDistanceM ) noexcept {
		lockedTanHalfFovScale =
			std::max( referenceFocalLengthMm, 1.0f ) / std::max( referenceSubjectDistanceM, 0.05f );
		enabled = true;
	}

	void lockFromSubjectHeightFraction( float subjectHeightM, float targetScreenHeightFraction,
										float sensorHeightMm = 24.0f ) noexcept {
		const float safeH = std::max( subjectHeightM, 0.05f );
		const float safeFrac = std::clamp( targetScreenHeightFraction, 0.01f, 2.0f );
		lockedTanHalfFovScale = ( safeFrac * std::max( sensorHeightMm, 1.0f ) ) / safeH;
		enabled = true;
	}
};

enum class ExposureCompensatorTarget : uint8_t {
	None = 0,
	IsoSensitivity = 1,
	VariableNdStops = 2,
	ShutterAngleDeg = 3,
};

struct ExposureLockDesc {
	bool enabled = false;
	float targetEv100 = 8.0f;
	float opticalTransmission = 0.92f;
	float frameRateFps = 24.0f;
	std::array<ExposureCompensatorTarget, 3> priorityChain{
		ExposureCompensatorTarget::IsoSensitivity,
		ExposureCompensatorTarget::VariableNdStops,
		ExposureCompensatorTarget::ShutterAngleDeg,
	};
	float minIso = 50.0f;
	float maxIso = 102400.0f;
	float minNdStops = 0.0f;
	float maxNdStops = 10.0f;
	float minShutterAngleDeg = 11.25f;
	float maxShutterAngleDeg = 360.0f;
};

struct AutomationFrameInput {
	float dtSec = 0.0f;
	uint32_t frameIndex = 0u;
	double trackArcLengthCm = 0.0;
	double normalizedTrackU = 0.0;
	simd_float3 cameraPosCm{ 0.0f, 0.0f, 150.0f };
	simd_quatf cameraRotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	simd_float3 subjectPosCm{ 350.0f, 0.0f, 150.0f };
	simd_float3 subjectVelCmPerSec{ 0.0f, 0.0f, 0.0f };
	bool hasSubject = true;
	bool subjectOccluded = false;
	float measuredDepthSensorM = 0.0f;
	bool hasDualSubjects = false;
	float nearSubjectDistanceM = 2.0f;
	float farSubjectDistanceM = 6.0f;
	float permissibleCocMm = 0.029f;
	bool hasScheimpflugThreePoints = false;
	std::array<simd_float3, 3> scheimpflugPointsCameraM{};
	float externalScalarSignal = 0.0f;
	CameraEffectInputState effects{};
	float sensorWidthMm = 36.0f;
	float sensorHeightMm = 24.0f;
	float opticalTransmission = 0.92f;
	float frameRateFps = 24.0f;
};

struct AutomatedCameraRigState {
	std::array<float, kCameraParamCount> params = makeDefaultCameraParams();

	float focusDistanceM = 3.5f;
	float focalLengthMm = 35.0f;
	float effectiveFocalLengthMm = 35.0f;
	float apertureFStop = 2.8f;
	float apertureTStop = 2.9192f;
	float shutterAngleDeg = 180.0f;
	float isoSensitivity = 800.0f;
	float exposureBiasEv = 0.0f;
	float variableNdStops = 0.0f;
	float anamorphicSqueeze = 1.0f;
	float scheimpflugTiltDeg = 0.0f;
	float scheimpflugSwingDeg = 0.0f;
	float whiteBalanceKelvin = 5600.0f;
	float whiteBalanceTint = 0.0f;
	float dutchRollDeg = 0.0f;
	float trackSpeedMultiplier = 1.0f;
	float aimLeadDistanceCm = 0.0f;
	float opticalFilterStrength = 0.0f;
	float proMistStrength = 0.0f;
	float handheldTraumaAmplitude = 0.0f;
	float lookAtBlendWeight = 1.0f;
	float subjectScreenOffsetX = 0.0f;
	float subjectScreenOffsetY = 0.0f;

	float computedEv100 = 0.0f;
	float evLockResidualStops = 0.0f;
	float focusGearAngleDeg = 0.0f;
	float focusGearVelocityDegPerSec = 0.0f;
	AfTrackingState afState = AfTrackingState::Unlocked;
	DualSubjectSplitResult dualFocusResult{};
	AutoScheimpflugResult scheimpflugResult{};

	double evaluatedShotTimeSec = 0.0;
	double evaluatedWorldTimeOfDayHours = 12.0;
	double evaluatedMusicalBeatPhase = 0.0;
	uint32_t emittedCueCount = 0u;
	uint32_t activeVolumeCount = 0u;
	uint32_t activeTriggerCount = 0u;
	bool automationEnabled = true;

	[[nodiscard]] float param( CameraParamId id ) const noexcept {
		const size_t idx = static_cast<size_t>( id );
		return ( idx < kCameraParamCount ) ? params[idx] : 0.0f;
	}

	void syncNamedFieldsFromParams( float opticalTransmission = 0.92f ) noexcept {
		focusDistanceM = params[static_cast<size_t>( CameraParamId::FocusDistanceM )];
		focalLengthMm = params[static_cast<size_t>( CameraParamId::FocalLengthMm )];
		apertureFStop = params[static_cast<size_t>( CameraParamId::ApertureFStop )];
		const float tau = std::clamp( opticalTransmission, 0.1f, 1.0f );
		apertureTStop = apertureFStop / std::sqrt( tau );
		shutterAngleDeg = params[static_cast<size_t>( CameraParamId::ShutterAngleDeg )];
		isoSensitivity = params[static_cast<size_t>( CameraParamId::IsoSensitivity )];
		exposureBiasEv = params[static_cast<size_t>( CameraParamId::ExposureBiasEv )];
		variableNdStops = params[static_cast<size_t>( CameraParamId::VariableNdStops )];
		anamorphicSqueeze = params[static_cast<size_t>( CameraParamId::AnamorphicSqueeze )];
		scheimpflugTiltDeg = params[static_cast<size_t>( CameraParamId::ScheimpflugTiltDeg )];
		scheimpflugSwingDeg = params[static_cast<size_t>( CameraParamId::ScheimpflugSwingDeg )];
		whiteBalanceKelvin = params[static_cast<size_t>( CameraParamId::WhiteBalanceKelvin )];
		whiteBalanceTint = params[static_cast<size_t>( CameraParamId::WhiteBalanceTint )];
		dutchRollDeg = params[static_cast<size_t>( CameraParamId::DutchRollDeg )];
		trackSpeedMultiplier = params[static_cast<size_t>( CameraParamId::TrackSpeedMultiplier )];
		aimLeadDistanceCm = params[static_cast<size_t>( CameraParamId::AimLeadDistanceCm )];
		opticalFilterStrength = params[static_cast<size_t>( CameraParamId::OpticalFilterStrength )];
		proMistStrength = params[static_cast<size_t>( CameraParamId::ProMistStrength )];
		handheldTraumaAmplitude = params[static_cast<size_t>( CameraParamId::HandheldTraumaAmplitude )];
		lookAtBlendWeight = params[static_cast<size_t>( CameraParamId::LookAtBlendWeight )];
		subjectScreenOffsetX = params[static_cast<size_t>( CameraParamId::SubjectScreenOffsetX )];
		subjectScreenOffsetY = params[static_cast<size_t>( CameraParamId::SubjectScreenOffsetY )];
	}
};

} // namespace engine::camera::tracks

#endif // ORRA_CAMERA_TRACK_AUTOMATION_H_INCLUDED
