#pragma once
#ifndef ORRA_ENGINE_CAMERA_FRONTIER_GENRE_CAMERAS_AND_CINEMATICS_H_INCLUDED
#define ORRA_ENGINE_CAMERA_FRONTIER_GENRE_CAMERAS_AND_CINEMATICS_H_INCLUDED

// Shared C++20 / Metal Shading Language (MSL) POD ABI for OrraMetal's
// Complete Genre Camera Rig Library & Frontier Nonlinear Cinematic Sequencer.
// Compiles cleanly in pure C++20 without __OBJC__ or game-layer dependencies.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_GCF_FLOAT2 float2
#define ORRA_GCF_FLOAT3 float3
#define ORRA_GCF_FLOAT4 float4
#define ORRA_GCF_CONST constant
#define ORRA_GCF_INIT( x )
#else
#include <cmath>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_GCF_FLOAT2 simd_float2
#define ORRA_GCF_FLOAT3 simd_float3
#define ORRA_GCF_FLOAT4 simd_float4
#define ORRA_GCF_CONST inline constexpr
#define ORRA_GCF_INIT( x ) = x
#endif

namespace engine {
namespace camera {
namespace frontier {

ORRA_GCF_CONST float kFrontierPi = 3.14159265358979323846f;
ORRA_GCF_CONST float kFrontierTwoPi = 6.28318530717958647692f;
ORRA_GCF_CONST float kFrontierHalfPi = 1.57079632679489661923f;
ORRA_GCF_CONST float kFrontierDegToRad = 0.01745329251994329577f;
ORRA_GCF_CONST float kFrontierRadToDeg = 57.2957795130823208768f;
ORRA_GCF_CONST float kFrontierGoldenRatio = 1.61803398874989484820f;
ORRA_GCF_CONST float kFrontierInvGoldenRatio = 0.61803398874989484820f;
ORRA_GCF_CONST float kFrontierGravityMps2 = 9.80665f;

#ifndef __METAL_VERSION__
inline constexpr int64_t kFrontierTicksPerSecond = 24'000'000LL;
#endif

ORRA_GCF_CONST uint32_t kMaxSplitScreenPlayers = 4u;
ORRA_GCF_CONST uint32_t kMaxVoronoiHalfPlanesPerPlayer = 3u;
ORRA_GCF_CONST uint32_t kMaxCompositionGuideLines = 8u;

enum GenreCameraKind : uint32_t {
	kGenreCameraNone = 0u,
	kGenreCameraSideScroller25D = 1u,
	kGenreCameraIsometricRts = 2u,
	kGenreCameraTopDownTwinStick = 3u,
	kGenreCameraDynamicSplitScreen = 4u,
	kGenreCameraVehicleRig = 5u,
	kGenreCameraPhotoModeStudio = 6u,
	kGenreCameraCinematicSequencer = 7u,
	kGenreCameraDialogueDirector = 8u,
};

enum VehicleCameraMount : uint32_t {
	kVehicleMountChase = 0u,
	kVehicleMountCockpit = 1u,
	kVehicleMountHood = 2u,
	kVehicleMountDriftLag = 3u,
};

enum PhotoModeControlMode : uint32_t {
	kPhotoModeFreeFly6Dof = 0u,
	kPhotoModeOrbitalTurntable = 1u,
};

enum CompositionGuideKind : uint32_t {
	kCompositionGuideNone = 0u,
	kCompositionGuideRuleOfThirds = 1u,
	kCompositionGuideGoldenRatioPhi = 2u,
	kCompositionGuideGoldenSpiral = 3u,
	kCompositionGuideDiagonalCross = 4u,
};

enum SplitScreenLayoutMode : uint32_t {
	kSplitLayoutSingleMerged = 0u,
	kSplitLayoutVoronoi2P = 1u,
	kSplitLayoutVoronoi3P = 2u,
	kSplitLayoutVoronoi4P = 3u,
};

enum CurveInterpMode : uint32_t {
	kCurveInterpStep = 0u,
	kCurveInterpLinear = 1u,
	kCurveInterpCubicHermite = 2u,
	kCurveInterpCatmullRom = 3u,
};

enum SequencerCueKind : uint32_t {
	kSequencerCueAudio = 0u,
	kSequencerCueVfx = 1u,
	kSequencerCueGameplayEvent = 2u,
	kSequencerCueSubtitle = 3u,
	kSequencerCueHaptic = 4u,
};

enum CameraCutBlendMode : uint32_t {
	kCutBlendHardCut = 0u,
	kCutBlendLinear = 1u,
	kCutBlendCubicSmoothstep = 2u,
	kCutBlendQuinticC2 = 3u,
};

enum DialogueShotType : uint32_t {
	kDialogueShotEstablishingTwoShot = 0u,
	kDialogueShotOverTheShoulderSpeaker = 1u,
	kDialogueShotCloseUpSpeaker = 2u,
	kDialogueShotReactionListener = 3u,
	kDialogueShotMediumTwoShot = 4u,
};

enum ScrubCuePolicy : uint32_t {
	kScrubCueForwardOnly = 0u,
	kScrubCueBidirectional = 1u,
	kScrubCueSuppress = 2u,
};

enum CameraFrameFlags : uint32_t {
	kCameraFlagNone = 0u,
	kCameraFlagHardCut = 1u << 0u,
	kCameraFlagBoundsClamped = 1u << 1u,
	kCameraFlagTerrainClamped = 1u << 2u,
	kCameraFlagCollisionClamped = 1u << 3u,
	kCameraFlagLineOfActionEnforced = 1u << 4u,
	kCameraFlagSubSequenceActive = 1u << 5u,
};

// Unified 112-byte zero-padding camera output shared across all rigs, sequencer, and GPU shaders.
// World space: right-handed Z-up (+Z up), metres (m).
struct CameraFrameOutput {
	ORRA_GCF_FLOAT4 positionAndFov;	  // xyz = positionM, w = verticalFovDeg
	ORRA_GCF_FLOAT4 forwardAndFocal;  // xyz = unit forward, w = focalLengthMm
	ORRA_GCF_FLOAT4 rightAndAperture; // xyz = unit right, w = apertureFStop
	ORRA_GCF_FLOAT4 upAndFocus;		  // xyz = unit up, w = focusDistanceM
	ORRA_GCF_FLOAT4 rotationQuat;	  // xyzw = unit quaternion (right-handed +X right, +Y up, -Z fwd)
	ORRA_GCF_FLOAT4 opticsAndPlanes;  // x = sensorWidthMm, y = rollRad, z = nearPlaneM, w = farPlaneM
	float aspectRatio;
	uint32_t rigKind;
	uint32_t shotId;
	uint32_t flags;

#ifndef __METAL_VERSION__
	[[nodiscard]] simd_float3 positionM() const noexcept {
		return simd_make_float3( positionAndFov.x, positionAndFov.y, positionAndFov.z );
	}
	[[nodiscard]] float verticalFovDeg() const noexcept { return positionAndFov.w; }
	[[nodiscard]] simd_float3 forward() const noexcept {
		return simd_make_float3( forwardAndFocal.x, forwardAndFocal.y, forwardAndFocal.z );
	}
	[[nodiscard]] float focalLengthMm() const noexcept { return forwardAndFocal.w; }
	[[nodiscard]] simd_float3 right() const noexcept {
		return simd_make_float3( rightAndAperture.x, rightAndAperture.y, rightAndAperture.z );
	}
	[[nodiscard]] float apertureFStop() const noexcept { return rightAndAperture.w; }
	[[nodiscard]] simd_float3 up() const noexcept {
		return simd_make_float3( upAndFocus.x, upAndFocus.y, upAndFocus.z );
	}
	[[nodiscard]] float focusDistanceM() const noexcept { return upAndFocus.w; }
	[[nodiscard]] simd_quatf quaternion() const noexcept { return simd_quaternion( rotationQuat ); }
	[[nodiscard]] float sensorWidthMm() const noexcept { return opticsAndPlanes.x; }
	[[nodiscard]] float rollRad() const noexcept { return opticsAndPlanes.y; }
	[[nodiscard]] float nearPlaneM() const noexcept { return opticsAndPlanes.z; }
	[[nodiscard]] float farPlaneM() const noexcept { return opticsAndPlanes.w; }

	[[nodiscard]] bool bitEquals( const CameraFrameOutput& other ) const noexcept {
		return std::memcmp( this, &other, sizeof( CameraFrameOutput ) ) == 0;
	}

	[[nodiscard]] bool isAllFinite() const noexcept {
		auto finite4 = []( simd_float4 v ) noexcept {
			return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ) && std::isfinite( v.w );
		};
		return finite4( positionAndFov ) && finite4( forwardAndFocal ) && finite4( rightAndAperture ) &&
			   finite4( upAndFocus ) && finite4( rotationQuat ) && finite4( opticsAndPlanes ) &&
			   std::isfinite( aspectRatio );
	}
#endif
};

// Per-player viewport and clipped Voronoi half-planes for 2..4 player dynamic split-screen (192 B).
struct SplitScreenViewportSlice {
	CameraFrameOutput camera;
	ORRA_GCF_FLOAT4 viewportRectUv; // minU, minV, maxU, maxV in [0, 1]
	ORRA_GCF_FLOAT4 seedAndWeight;	// seedU, seedV, mergeWeight (1 = merged), activeFlag (1/0)
	ORRA_GCF_FLOAT4 voronoiPlanes[kMaxVoronoiHalfPlanesPerPlayer]; // (nx, ny, d, valid): nx*u + ny*v <= d
};

// GPU composite uniform block for 2..4 player Voronoi / Merge split-screen rendering (816 B).
struct SplitScreenUniforms {
	uint32_t activePlayerCount;
	uint32_t layoutMode;
	float splitFactor01;
	float dividerWidthPx;
	ORRA_GCF_FLOAT4 primarySplitAxisAndCenter; // nx, ny, centerU, centerV
	ORRA_GCF_FLOAT4 dividerColorRgba;
	SplitScreenViewportSlice slices[kMaxSplitScreenPlayers];
};

// GPU overlay uniform block for Photo Mode framing guides and live lens overrides (160 B).
struct PhotoModeGuideUniforms {
	uint32_t guideKind;
	uint32_t lineCount;
	float opacity;
	float lineThicknessPx;
	ORRA_GCF_FLOAT4 lensOverride;					  // apertureFStop, focusDistanceM, focalLengthMm, rollRad
	ORRA_GCF_FLOAT4 lines[kMaxCompositionGuideLines]; // (u0, v0, u1, v1) normalized viewport coords
};

#ifndef __METAL_VERSION__

static_assert( sizeof( CameraFrameOutput ) == 112u, "CameraFrameOutput ABI must be 112 bytes" );
static_assert( std::is_trivially_copyable_v<CameraFrameOutput>,
			   "CameraFrameOutput must be trivially copyable for bit-exact scrub checks" );
static_assert( sizeof( SplitScreenViewportSlice ) == 192u, "SplitScreenViewportSlice ABI must be 192 bytes" );
static_assert( sizeof( SplitScreenUniforms ) == 816u, "SplitScreenUniforms ABI must be 816 bytes" );
static_assert( sizeof( PhotoModeGuideUniforms ) == 160u, "PhotoModeGuideUniforms ABI must be 160 bytes" );

// Compact keyframe PODs for NonlinearCinematicSequencer & LiveTakeRecorder.
struct TransformLensKeyframe {
	int64_t tick = 0LL;
	uint32_t interpMode = kCurveInterpCatmullRom;
	uint32_t flags = 0u;
	simd_float4 posAndFov = simd_make_float4( 0.0f, 0.0f, 1.6f, 45.0f );
	simd_float4 quatXyzw = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f );
	simd_float4 inTangentAndFocal = simd_make_float4( 0.0f, 0.0f, 0.0f, 35.0f );
	simd_float4 outTangentAndAperture = simd_make_float4( 0.0f, 0.0f, 0.0f, 2.8f );
	simd_float4 focusRollSensorPad = simd_make_float4( 5.0f, 0.0f, 36.0f, 0.0f );
};
static_assert( sizeof( TransformLensKeyframe ) == 96u, "TransformLensKeyframe must be 96 bytes" );

struct CameraCutSegment {
	int64_t startTick = 0LL;
	int64_t endTick = 0LL;
	int64_t blendInTicks = 0LL;
	uint16_t cameraTrackIndex = 0u;
	uint16_t blendMode = static_cast<uint16_t>( kCutBlendHardCut );
	uint32_t shotId = 0u;
};
static_assert( sizeof( CameraCutSegment ) == 32u, "CameraCutSegment must be 32 bytes" );

struct SequencerCueKeyframe {
	int64_t tick = 0LL;
	uint32_t cueId = 0u;
	uint32_t kind = kSequencerCueGameplayEvent;
	uint32_t payloadIndex = 0u;
	uint32_t flags = 0u;
	float param0 = 0.0f;
	float param1 = 0.0f;
};
static_assert( sizeof( SequencerCueKeyframe ) == 32u, "SequencerCueKeyframe must be 32 bytes" );

struct TimeDilationKeyframe {
	int64_t tick = 0LL;
	float timeScale = 1.0f;
	uint32_t interpMode = kCurveInterpLinear;
};
static_assert( sizeof( TimeDilationKeyframe ) == 16u, "TimeDilationKeyframe must be 16 bytes" );

struct SubSequenceClip {
	int64_t parentStartTick = 0LL;
	int64_t parentEndTick = 0LL;
	int64_t childOffsetTick = 0LL;
	double timeScale = 1.0;
	uint32_t subSequenceIndex = 0u;
	int32_t priority = 0;
	uint32_t flags = 0u;
	uint32_t pad0 = 0u;
};
static_assert( sizeof( SubSequenceClip ) == 48u, "SubSequenceClip must be 48 bytes" );

struct TakeRecordedSample {
	int64_t tick = 0LL;
	uint32_t actorId = 0u;
	uint32_t flags = 0u;
	simd_float4 posAndFov = simd_make_float4( 0.0f, 0.0f, 0.0f, 45.0f );
	simd_float4 quatXyzw = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f );
	simd_float4 focalApertureFocusRoll = simd_make_float4( 35.0f, 2.8f, 5.0f, 0.0f );
};
static_assert( sizeof( TakeRecordedSample ) == 64u, "TakeRecordedSample must be 64 bytes" );

#endif // !__METAL_VERSION__

} // namespace frontier
} // namespace camera
} // namespace engine

#undef ORRA_GCF_FLOAT2
#undef ORRA_GCF_FLOAT3
#undef ORRA_GCF_FLOAT4
#undef ORRA_GCF_CONST
#undef ORRA_GCF_INIT

#endif // ORRA_ENGINE_CAMERA_FRONTIER_GENRE_CAMERAS_AND_CINEMATICS_H_INCLUDED
