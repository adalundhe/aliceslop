#pragma once
#ifndef ORRA_ENGINE_UI_FRONTIER_ACCESSIBILITY_HAPTICS_INPUT_AND_DIEGETIC_UI_H_INCLUDED
#define ORRA_ENGINE_UI_FRONTIER_ACCESSIBILITY_HAPTICS_INPUT_AND_DIEGETIC_UI_H_INCLUDED

// Shared C++20 / Metal 3.1 POD ABI for Accessibility, CoreHaptics/DualSense AHAP,
// Multi-Modal Input Routing, 3D Diegetic UI Projection, and Immediate-Mode Editor Toolkit.
// Pure C++20 without __OBJC__ or Game/ dependencies.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_AHID_CONST static constant constexpr
#define ORRA_AHID_INIT( x )
#define ORRA_AHID_INLINE inline
#define ORRA_AHID_NOEXCEPT
#define ORRA_AHID_NODISCARD
#else
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_AHID_CONST inline constexpr
#define ORRA_AHID_INIT( x ) = x
#define ORRA_AHID_INLINE inline constexpr
#define ORRA_AHID_NOEXCEPT noexcept
#define ORRA_AHID_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace ui {
namespace frontier {

ORRA_AHID_CONST float kAhidUiPi = 3.14159265358979323846f;
ORRA_AHID_CONST float kAhidUiTwoPi = 6.28318530717958647692f;
ORRA_AHID_CONST float kAhidUiHalfPi = 1.57079632679489661923f;
ORRA_AHID_CONST float kAhidUiDegToRad = 0.01745329251994329577f;
ORRA_AHID_CONST float kAhidUiRadToDeg = 57.2957795130823208768f;
ORRA_AHID_CONST uint32_t kAhidInvalidId = 0xFFFFFFFFu;

struct UiVec2 {
	float x ORRA_AHID_INIT( 0.0f );
	float y ORRA_AHID_INIT( 0.0f );
};

struct UiVec3 {
	float x ORRA_AHID_INIT( 0.0f );
	float y ORRA_AHID_INIT( 0.0f );
	float z ORRA_AHID_INIT( 0.0f );
};

struct UiRect2D {
	float x ORRA_AHID_INIT( 0.0f );
	float y ORRA_AHID_INIT( 0.0f );
	float width ORRA_AHID_INIT( 0.0f );
	float height ORRA_AHID_INIT( 0.0f );
};

struct UiRgba {
	float r ORRA_AHID_INIT( 0.0f );
	float g ORRA_AHID_INIT( 0.0f );
	float b ORRA_AHID_INIT( 0.0f );
	float a ORRA_AHID_INIT( 1.0f );
};

enum SemanticRole : uint32_t {
	kSemanticRoleRegion = 0u,
	kSemanticRoleButton = 1u,
	kSemanticRoleSlider = 2u,
	kSemanticRoleDialog = 3u,
	kSemanticRoleAlert = 4u,
	kSemanticRoleToggle = 5u,
	kSemanticRoleTab = 6u,
	kSemanticRoleText = 7u,
	kSemanticRoleCanvas = 8u,
};

enum LiveRegionMode : uint32_t {
	kLiveRegionOff = 0u,
	kLiveRegionPolite = 1u,
	kLiveRegionAssertive = 2u,
};

enum WcagConformanceLevel : uint32_t {
	kWcagLevelAA = 0u,
	kWcagLevelAAA = 1u,
};

enum SoundRadarCategory : uint32_t {
	kSoundCategoryAmbient = 0u,
	kSoundCategoryFootstep = 1u,
	kSoundCategorySpeech = 2u,
	kSoundCategoryCombat = 3u,
	kSoundCategoryHazard = 4u,
};

enum AccessibilityFeatureFlags : uint32_t {
	kA11yFlagNone = 0u,
	kA11yFlagReducedMotion = 1u << 0u,
	kA11yFlagDyslexiaSpacing = 1u << 1u,
	kA11yFlagHighContrast = 1u << 2u,
	kA11yFlagScreenReaderActive = 1u << 3u,
	kA11yFlagSoundRadarEnabled = 1u << 4u,
	kA11yFlagClosedCaptionsEnabled = 1u << 5u,
	kA11yFlagOneHandedLeft = 1u << 6u,
	kA11yFlagOneHandedRight = 1u << 7u,
};

// 32-byte GPU-ready directional sound radar arc for 360-degree HUD overlays.
struct SoundRadarArcGpu {
	float azimuthRad ORRA_AHID_INIT( 0.0f );
	float halfSpanRad ORRA_AHID_INIT( 0.0f );
	float intensity01 ORRA_AHID_INIT( 0.0f );
	float distanceMeters ORRA_AHID_INIT( 0.0f );
	uint32_t category ORRA_AHID_INIT( kSoundCategoryAmbient );
	uint32_t priority ORRA_AHID_INIT( 0u );
	uint32_t speakerId ORRA_AHID_INIT( 0u );
	float ttlSeconds ORRA_AHID_INIT( 0.0f );
};

// 32-byte accessibility presentation state snapshot shared with shaders/layout.
struct AccessibilityMetricsSnapshot {
	float uiScale ORRA_AHID_INIT( 1.0f );
	float lineHeightMultiplier ORRA_AHID_INIT( 1.2f );
	float letterSpacingEm ORRA_AHID_INIT( 0.0f );
	float wordSpacingEm ORRA_AHID_INIT( 0.0f );
	float contrastTargetRatio ORRA_AHID_INIT( 4.5f );
	uint32_t flags ORRA_AHID_INIT( kA11yFlagNone );
	uint32_t wcagLevel ORRA_AHID_INIT( kWcagLevelAA );
	uint32_t activeRadarArcCount ORRA_AHID_INIT( 0u );
};

enum HapticEventKind : uint32_t {
	kHapticTransient = 0u,
	kHapticContinuous = 1u,
};

enum AdaptiveTriggerProfileKind : uint32_t {
	kTriggerProfileOff = 0u,
	kTriggerProfileWeaponBreakWall = 1u,
	kTriggerProfileBowProgressiveTension = 2u,
	kTriggerProfileEngineVibration = 3u,
};

// 48-byte CoreHaptics AHAP-compatible transient / ADSR continuous haptic event.
struct HapticEnvelopeParams {
	uint32_t kind ORRA_AHID_INIT( kHapticTransient );
	float startTimeSec ORRA_AHID_INIT( 0.0f );
	float durationSec ORRA_AHID_INIT( 0.0f );
	float intensity01 ORRA_AHID_INIT( 0.0f );
	float sharpness01 ORRA_AHID_INIT( 0.5f );
	float attackSec ORRA_AHID_INIT( 0.0f );
	float decaySec ORRA_AHID_INIT( 0.0f );
	float sustainLevel01 ORRA_AHID_INIT( 1.0f );
	float releaseSec ORRA_AHID_INIT( 0.0f );
	float carrierFreqHz ORRA_AHID_INIT( 160.0f );
	uint32_t channelMask ORRA_AHID_INIT( 3u );
	uint32_t reserved ORRA_AHID_INIT( 0u );
};

// 48-byte DualSense-style adaptive trigger force-curve specification.
struct AdaptiveTriggerProfile {
	uint32_t kind ORRA_AHID_INIT( kTriggerProfileOff );
	float startPos01 ORRA_AHID_INIT( 0.1f );
	float breakPos01 ORRA_AHID_INIT( 0.6f );
	float endPos01 ORRA_AHID_INIT( 0.95f );
	float preBreakForceN ORRA_AHID_INIT( 2.0f );
	float wallPeakForceN ORRA_AHID_INIT( 12.0f );
	float postBreakForceN ORRA_AHID_INIT( 3.0f );
	float maxForceN ORRA_AHID_INIT( 14.0f );
	float exponent ORRA_AHID_INIT( 1.6f );
	float vibrationFreqHz ORRA_AHID_INIT( 32.0f );
	float vibrationAmpN ORRA_AHID_INIT( 2.5f );
	uint32_t flags ORRA_AHID_INIT( 0u );
};

// 16-byte evaluated adaptive trigger state at normalized pull position in [0, 1].
struct AdaptiveTriggerSample {
	float forceNewtons ORRA_AHID_INIT( 0.0f );
	float stiffnessNPerUnit ORRA_AHID_INIT( 0.0f );
	float vibrationOffsetN ORRA_AHID_INIT( 0.0f );
	uint32_t pastBreakWall ORRA_AHID_INIT( 0u );
};

enum InputDeviceKind : uint32_t {
	kDeviceKeyboardMouse = 0u,
	kDeviceGamepad = 1u,
	kDeviceGyro = 2u,
	kDeviceTouch = 3u,
	kDeviceSteeringWheel = 4u,
	kDeviceHotas = 5u,
};

enum InputControlKind : uint32_t {
	kControlDigital = 0u,
	kControlAnalog1D = 1u,
	kControlAxis2D = 2u,
	kControlGyro3D = 3u,
	kControlTouchGesture = 4u,
	kControlWheelAxis = 5u,
	kControlHotasThrottle = 6u,
};

enum InputDeadzoneMode : uint32_t {
	kDeadzoneRadial = 0u,
	kDeadzoneAxial = 1u,
	kDeadzoneScaledRadial = 2u,
};

enum InputCurveKind : uint32_t {
	kCurveLinear = 0u,
	kCurveExponential = 1u,
	kCurveSCurve = 2u,
};

enum InputTriggerKind : uint32_t {
	kTriggerPressed = 0u,
	kTriggerReleased = 1u,
	kTriggerHeld = 2u,
	kTriggerChord = 3u,
	kTriggerCombo = 4u,
	kTriggerDoubleTap = 5u,
};

enum TouchGestureKind : uint32_t {
	kGestureNone = 0u,
	kGestureTap = 1u,
	kGestureDoubleTap = 2u,
	kGestureSwipeLeft = 3u,
	kGestureSwipeRight = 4u,
	kGestureSwipeUp = 5u,
	kGestureSwipeDown = 6u,
	kGesturePinch = 7u,
	kGestureTwoFingerRotate = 8u,
};

enum MotorAssistKind : uint32_t {
	kMotorAssistNone = 0u,
	kMotorAssistHoldToToggle = 1u,
	kMotorAssistRapidTapToHold = 2u,
};

enum OneHandedPreset : uint32_t {
	kOneHandedOff = 0u,
	kOneHandedLeft = 1u,
	kOneHandedRight = 2u,
};

enum DiegeticSurfaceShape : uint32_t {
	kDiegeticShapePlanar = 0u,
	kDiegeticShapeCurvedCylinder = 1u,
};

// 96-byte 3D world-space diegetic UI panel descriptor (planar or curved cylindrical).
struct DiegeticPanelSpec {
	float centerX ORRA_AHID_INIT( 0.0f );
	float centerY ORRA_AHID_INIT( 0.0f );
	float centerZ ORRA_AHID_INIT( 0.0f );
	float rightX ORRA_AHID_INIT( 1.0f );
	float rightY ORRA_AHID_INIT( 0.0f );
	float rightZ ORRA_AHID_INIT( 0.0f );
	float upX ORRA_AHID_INIT( 0.0f );
	float upY ORRA_AHID_INIT( 1.0f );
	float upZ ORRA_AHID_INIT( 0.0f );
	float normalX ORRA_AHID_INIT( 0.0f );
	float normalY ORRA_AHID_INIT( 0.0f );
	float normalZ ORRA_AHID_INIT( 1.0f );
	float widthMeters ORRA_AHID_INIT( 1.0f );
	float heightMeters ORRA_AHID_INIT( 0.5625f );
	float cylinderRadiusMeters ORRA_AHID_INIT( 0.0f );
	float arcAngleRad ORRA_AHID_INIT( 0.0f );
	float pixelWidth ORRA_AHID_INIT( 1280.0f );
	float pixelHeight ORRA_AHID_INIT( 720.0f );
	float referenceDistanceMeters ORRA_AHID_INIT( 1.5f );
	float minReadabilityScale ORRA_AHID_INIT( 0.65f );
	float maxReadabilityScale ORRA_AHID_INIT( 2.5f );
	uint32_t shape ORRA_AHID_INIT( kDiegeticShapePlanar );
	uint32_t flags ORRA_AHID_INIT( 0u );
	uint32_t panelId ORRA_AHID_INIT( 0u );
};

// 48-byte analytical world-ray -> diegetic panel UV -> widget hit result.
struct DiegeticRayHit {
	uint32_t hit ORRA_AHID_INIT( 0u );
	uint32_t widgetId ORRA_AHID_INIT( kAhidInvalidId );
	float rayT ORRA_AHID_INIT( 0.0f );
	float u ORRA_AHID_INIT( 0.0f );
	float v ORRA_AHID_INIT( 0.0f );
	float pixelX ORRA_AHID_INIT( 0.0f );
	float pixelY ORRA_AHID_INIT( 0.0f );
	float worldX ORRA_AHID_INIT( 0.0f );
	float worldY ORRA_AHID_INIT( 0.0f );
	float worldZ ORRA_AHID_INIT( 0.0f );
	float distanceScale ORRA_AHID_INIT( 1.0f );
	uint32_t frontFacing ORRA_AHID_INIT( 0u );
};

enum DockNodeKind : uint32_t {
	kDockLeafTabs = 0u,
	kDockSplitHorizontal = 1u,
	kDockSplitVertical = 2u,
};

enum InspectorFieldKind : uint32_t {
	kFieldFloat = 0u,
	kFieldVec3 = 1u,
	kFieldColorRgba = 2u,
	kFieldEnum = 3u,
	kFieldCurve = 4u,
};

enum NodeGraphHitKind : uint32_t {
	kGraphHitNone = 0u,
	kGraphHitNodeBody = 1u,
	kGraphHitInputPin = 2u,
	kGraphHitOutputPin = 3u,
	kGraphHitEdge = 4u,
};

#ifndef __METAL_VERSION__
static_assert( sizeof( UiVec2 ) == 8u, "UiVec2 ABI must be 8 bytes" );
static_assert( sizeof( UiVec3 ) == 12u, "UiVec3 ABI must be 12 bytes" );
static_assert( sizeof( UiRect2D ) == 16u, "UiRect2D ABI must be 16 bytes" );
static_assert( sizeof( UiRgba ) == 16u, "UiRgba ABI must be 16 bytes" );
static_assert( sizeof( SoundRadarArcGpu ) == 32u, "SoundRadarArcGpu ABI must be 32 bytes" );
static_assert( sizeof( AccessibilityMetricsSnapshot ) == 32u,
			   "AccessibilityMetricsSnapshot ABI must be 32 bytes" );
static_assert( sizeof( HapticEnvelopeParams ) == 48u, "HapticEnvelopeParams ABI must be 48 bytes" );
static_assert( sizeof( AdaptiveTriggerProfile ) == 48u, "AdaptiveTriggerProfile ABI must be 48 bytes" );
static_assert( sizeof( AdaptiveTriggerSample ) == 16u, "AdaptiveTriggerSample ABI must be 16 bytes" );
static_assert( sizeof( DiegeticPanelSpec ) == 96u, "DiegeticPanelSpec ABI must be 96 bytes" );
static_assert( sizeof( DiegeticRayHit ) == 48u, "DiegeticRayHit ABI must be 48 bytes" );

static_assert( std::is_trivially_copyable_v<UiVec2> );
static_assert( std::is_trivially_copyable_v<UiVec3> );
static_assert( std::is_trivially_copyable_v<UiRect2D> );
static_assert( std::is_trivially_copyable_v<UiRgba> );
static_assert( std::is_trivially_copyable_v<SoundRadarArcGpu> );
static_assert( std::is_trivially_copyable_v<AccessibilityMetricsSnapshot> );
static_assert( std::is_trivially_copyable_v<HapticEnvelopeParams> );
static_assert( std::is_trivially_copyable_v<AdaptiveTriggerProfile> );
static_assert( std::is_trivially_copyable_v<AdaptiveTriggerSample> );
static_assert( std::is_trivially_copyable_v<DiegeticPanelSpec> );
static_assert( std::is_trivially_copyable_v<DiegeticRayHit> );
#endif

} // namespace frontier
} // namespace ui
} // namespace engine

#endif // ORRA_ENGINE_UI_FRONTIER_ACCESSIBILITY_HAPTICS_INPUT_AND_DIEGETIC_UI_H_INCLUDED
