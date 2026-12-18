#pragma once
#ifndef ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_MASTER_GAFFER_GRIP_AND_DI_COLOR_FINISHING_H
#define ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_MASTER_GAFFER_GRIP_AND_DI_COLOR_FINISHING_H

// ============================================================================
// OrraMetal Cinema Frontier Lane 3:
//   MasterGafferGripAndDiColorFinishing
//
//   - Physics-Driven Motivated Lighting Solver ("Deakins Engine")
//   - Full Physical Grip & Motorized Moving-Head Fixture Package:
//       * 20x20 Silks, Muslin Book Lights, True Black Negative-Fill Floppies
//         (analytical solid-angle ambient bounce occlusion), Egg-Crate Grids,
//         Animated Foliage/Blinds Cucoloris Cookies, Volumetric Hazer Plumes
//       * Stepper-Kinematics Moving-Head Yokes (shortest-arc azimuth wrap,
//         slew-rate limited pan/tilt/zoom/iris/dimmer, gobo/prism/frost/strobe)
//       * Closed-Loop Portrait Lighting Goal Seeker (Rembrandt / Butterfly /
//         Split / Chiaroscuro / High-Key clamped to motivated darkness floor)
//   - Full DI Color Finishing Pipeline:
//       * Primary Lift / Gamma / Gain / Offset + Contrast / Saturation
//       * 6-Vector Hue Curves (Hue vs Hue/Sat/Luma) + Luma vs Sat
//       * 3D World-Tracked Power Windows (Ellipsoid / Box / Cylinder)
//       * HSL Chroma Qualifiers (including inverted monochrome isolation)
//       * Photochemical Subtractive Film Density (non-clipping CMY deepening)
//       * HDR10 / Dolby Vision L1/L2 Mastering & Trim Pass (e.g. 1000->100 nit)
//       * GPU Waveform / RGB Parade / Vectorscope / CIE-1931 / False-Color IRE
//
// Coordinate & Unit Conventions:
//   - Right-handed Z-up (+Z zenith, +X forward, +Y left), SI meters (m)
//   - Angles in radians (except explicit *Deg fields in degrees)
//   - Luminous intensity in candela (cd), illuminance in lux, display luminance
//     in nits (cd/m^2); linear RGB 1.0 = SDR reference white (default 100 nits)
//   - 100% engine-generic (namespace engine::render::lighting::cinema_frontier)
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_MGD_CONST static constant constexpr
#define ORRA_MGD_INIT( ... )
#define ORRA_MGD_THREAD thread
#define ORRA_MGD_DEV_CONST const device
#define ORRA_MGD_DEV device
#define ORRA_MGD_UNIFORM constant
#define ORRA_MGD_NOEXCEPT
#define ORRA_MGD_NODISCARD
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#define ORRA_MGD_CONST inline constexpr
#define ORRA_MGD_INIT( ... ) = __VA_ARGS__
#define ORRA_MGD_THREAD
#define ORRA_MGD_DEV_CONST const
#define ORRA_MGD_DEV
#define ORRA_MGD_UNIFORM const
#define ORRA_MGD_NOEXCEPT noexcept
#define ORRA_MGD_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace render {
namespace lighting {
namespace cinema_frontier {

// ============================================================================
// Immutable Mathematical, Radiometric & Scope Indexing Constants
// ============================================================================
ORRA_MGD_CONST float kMgdPi = 3.14159265358979323846f;
ORRA_MGD_CONST float kMgdTwoPi = 6.28318530717958647692f;
ORRA_MGD_CONST float kMgdHalfPi = 1.57079632679489661923f;
ORRA_MGD_CONST float kMgdInvPi = 0.31830988618379067154f;
ORRA_MGD_CONST float kMgdInvFourPi = 0.07957747154594766788f;
ORRA_MGD_CONST float kMgdDegToRad = 0.01745329251994329577f;
ORRA_MGD_CONST float kMgdRadToDeg = 57.2957795130823208768f;
ORRA_MGD_CONST float kMgdEpsilon = 1.0e-6f;
ORRA_MGD_CONST float kMgdSnorm16Max = 32767.0f;
ORRA_MGD_CONST float kMgdInvSnorm16Max = 1.0f / 32767.0f;
ORRA_MGD_CONST uint32_t kMgdInvalidIndex = 0xFFFFFFFFu;
ORRA_MGD_CONST uint32_t kMgdFloatMaxBits = 0x7F7FFFFFu;

// Fixed-point quantization scales for race-free 64-bit Lo/Hi scope accumulation.
ORRA_MGD_CONST float kMgdScopeLumaScale = 100000.0f;
ORRA_MGD_CONST float kMgdScopeFallScale = 10000.0f;

// Word indices into 64-byte TechnicalScopesAtomicGpu buffer.
ORRA_MGD_CONST uint32_t kScopeAtomMinLumaBits = 0u;
ORRA_MGD_CONST uint32_t kScopeAtomMaxLumaBits = 1u;
ORRA_MGD_CONST uint32_t kScopeAtomSumLumaLo = 2u;
ORRA_MGD_CONST uint32_t kScopeAtomSumLumaHi = 3u;
ORRA_MGD_CONST uint32_t kScopeAtomClippedPixels = 4u;
ORRA_MGD_CONST uint32_t kScopeAtomCrushedPixels = 5u;
ORRA_MGD_CONST uint32_t kScopeAtomOutOfGamutPixels = 6u;
ORRA_MGD_CONST uint32_t kScopeAtomSkinTonePixels = 7u;
ORRA_MGD_CONST uint32_t kScopeAtomTotalPixels = 8u;
ORRA_MGD_CONST uint32_t kScopeAtomPeakCllBits = 9u;
ORRA_MGD_CONST uint32_t kScopeAtomSumFallLo = 10u;
ORRA_MGD_CONST uint32_t kScopeAtomSumFallHi = 11u;
ORRA_MGD_CONST uint32_t kScopeAtomFlags = 12u;
ORRA_MGD_CONST uint32_t kScopeAtomWordCount = 16u;

// ============================================================================
// Enums & Bitmasks
// ============================================================================
enum GripHardwareKind : uint32_t {
	kGripSilk20x20 = 0u,
	kGripMuslinBookLight = 1u,
	kGripNegativeFillFloppy = 2u,
	kGripEggCrateGrid = 3u,
	kGripCucolorisFoliage = 4u,
	kGripCucolorisBlinds = 5u,
	kGripHazerPlume = 6u,
};

enum GripModifierFlags : uint32_t {
	kGripFlagNone = 0u,
	kGripFlagEnabled = 1u << 0u,
	kGripFlagTwoSided = 1u << 1u,
	kGripFlagAnimatedCookie = 1u << 2u,
};

enum PracticalEmitterFlags : uint32_t {
	kPracticalFlagNone = 0u,
	kPracticalFlagEnabled = 1u << 0u,
	kPracticalFlagDirectional = 1u << 1u,
	kPracticalFlagMotivatedHelper = 1u << 2u,
};

enum MovingHeadFlags : uint32_t {
	kMovingHeadFlagNone = 0u,
	kMovingHeadFlagEnabled = 1u << 0u,
	kMovingHeadFlagStrobeSmooth = 1u << 1u,
};

enum PortraitLightingStyle : uint32_t {
	kPortraitRembrandt = 0u,
	kPortraitButterfly = 1u,
	kPortraitSplit = 2u,
	kPortraitChiaroscuro = 3u,
	kPortraitHighKey = 4u,
};

enum PowerWindowShapeKind : uint32_t {
	kPowerWindowEllipsoid = 0u,
	kPowerWindowBox = 1u,
	kPowerWindowCylinder = 2u,
};

enum PowerWindowFlags : uint32_t {
	kPowerWindowFlagNone = 0u,
	kPowerWindowFlagWorldTracked = 1u << 0u,
};

enum ChromaQualifierFlags : uint32_t {
	kQualifierFlagNone = 0u,
	kQualifierFlagInvert = 1u << 0u,
};

enum DiPixelInputFlags : uint32_t {
	kDiPixelFlagNone = 0u,
	kDiPixelFlagHasWorldPos = 1u << 0u,
};

enum DiGradeFlags : uint32_t {
	kDiFlagNone = 0u,
	kDiFlagEnabled = 1u << 0u,
	kDiFlagEnablePrimary = 1u << 1u,
	kDiFlagEnableHueCurves = 1u << 2u,
	kDiFlagEnablePowerWindows = 1u << 3u,
	kDiFlagEnableQualifiers = 1u << 4u,
	kDiFlagEnableSubtractiveDensity = 1u << 5u,
	kDiFlagEnableDolbyTrim = 1u << 6u,
	kDiFlagHdrPqOutput = 1u << 7u,
};

enum DiPixelDiagFlags : uint32_t {
	kDiDiagNone = 0u,
	kDiDiagClippedHighlight = 1u << 0u,
	kDiDiagCrushedShadow = 1u << 1u,
	kDiDiagOutOfRec709Gamut = 1u << 2u,
	kDiDiagFalseColorSkinTone = 1u << 3u,
};

enum GafferEvalFlags : uint32_t {
	kGafferEvalNone = 0u,
	kGafferEvalEnabled = 1u << 0u,
	kGafferEvalMotivatedDucking = 1u << 1u,
};

// ============================================================================
// Tightly Packed 4-Byte Aligned Vector POD Primitives (Identical C++20 & Metal)
// ============================================================================
struct MgdVec2 {
	float x ORRA_MGD_INIT( 0.0f );
	float y ORRA_MGD_INIT( 0.0f );
};
static_assert( sizeof( MgdVec2 ) == 8u, "MgdVec2 ABI must be exactly 8 bytes" );

struct MgdVec3 {
	float x ORRA_MGD_INIT( 0.0f );
	float y ORRA_MGD_INIT( 0.0f );
	float z ORRA_MGD_INIT( 0.0f );
};
static_assert( sizeof( MgdVec3 ) == 12u, "MgdVec3 ABI must be exactly 12 bytes" );

struct MgdVec4 {
	float x ORRA_MGD_INIT( 0.0f );
	float y ORRA_MGD_INIT( 0.0f );
	float z ORRA_MGD_INIT( 0.0f );
	float w ORRA_MGD_INIT( 1.0f );
};
static_assert( sizeof( MgdVec4 ) == 16u, "MgdVec4 ABI must be exactly 16 bytes" );

struct MgdU2 {
	uint32_t x ORRA_MGD_INIT( 0u );
	uint32_t y ORRA_MGD_INIT( 0u );
};
static_assert( sizeof( MgdU2 ) == 8u, "MgdU2 ABI must be exactly 8 bytes" );

struct MgdSnorm16Vec3 {
	int16_t x ORRA_MGD_INIT( 0 );
	int16_t y ORRA_MGD_INIT( 0 );
	int16_t z ORRA_MGD_INIT( 32767 );
};
static_assert( sizeof( MgdSnorm16Vec3 ) == 6u, "MgdSnorm16Vec3 ABI must be exactly 6 bytes" );

// ============================================================================
// Shared C++20 / Metal 3.1 GPU POD Structs (Exact Verified Byte Sizes)
// ============================================================================

// Physical cinema grip modifier (Silk, Muslin Book Light, Negative-Fill Floppy,
// Egg-Crate Grid, Cucoloris Cookies, Volumetric Hazer Plume) — 64 bytes exact.
struct GripHardwareModifierGpu {
	MgdVec3 worldPos;
	MgdSnorm16Vec3 normal;
	uint16_t kind ORRA_MGD_INIT( static_cast<uint16_t>( kGripSilk20x20 ) );
	MgdSnorm16Vec3 tangent;
	uint16_t flags ORRA_MGD_INIT( static_cast<uint16_t>( kGripFlagEnabled ) );
	MgdVec2 halfExtentsXY;
	float diffusionStops ORRA_MGD_INIT( 0.0f );
	float absorptionFactor01 ORRA_MGD_INIT( 0.0f );
	float beamGridAngleRad ORRA_MGD_INIT( 0.6981317f );
	float cookiePatternScale ORRA_MGD_INIT( 2.0f );
	float cookiePhase ORRA_MGD_INIT( 0.0f );
	float bounceOrHazeDensity ORRA_MGD_INIT( 0.0f );
	float edgeFeather01 ORRA_MGD_INIT( 0.10f );
};
static_assert( sizeof( GripHardwareModifierGpu ) == 64u,
			   "GripHardwareModifierGpu ABI must be exactly 64 bytes" );

// Motorized stepper-kinematics moving-head yoke fixture — 80 bytes exact.
struct MovingHeadFixtureGpu {
	MgdVec3 worldPos;
	float panRad ORRA_MGD_INIT( 0.0f );
	float tiltRad ORRA_MGD_INIT( 0.0f );
	float targetPanRad ORRA_MGD_INIT( 0.0f );
	float targetTiltRad ORRA_MGD_INIT( 0.0f );
	float maxPanRateRadS ORRA_MGD_INIT( 3.14159265f );
	float maxTiltRateRadS ORRA_MGD_INIT( 2.5f );
	float zoomAngleRad ORRA_MGD_INIT( 0.4363323f );
	float iris01 ORRA_MGD_INIT( 1.0f );
	float dimmer01 ORRA_MGD_INIT( 1.0f );
	float strobeHz ORRA_MGD_INIT( 0.0f );
	uint32_t goboIndex ORRA_MGD_INIT( 0u );
	uint32_t prismFacets ORRA_MGD_INIT( 1u );
	float frost01 ORRA_MGD_INIT( 0.0f );
	MgdVec3 rgbColor;
	uint32_t flags ORRA_MGD_INIT( kMovingHeadFlagEnabled );
};
static_assert( sizeof( MovingHeadFixtureGpu ) == 80u, "MovingHeadFixtureGpu ABI must be exactly 80 bytes" );

// 3D world-tracked DI Power Window (Ellipsoid / Box / Cylinder) — 80 bytes exact.
struct PowerWindow3DGpu {
	MgdVec3 worldCenter;
	MgdVec3 invRadii;
	MgdVec4 rotQuat;
	float feather01 ORRA_MGD_INIT( 0.25f );
	float exposureDeltaEv ORRA_MGD_INIT( 0.0f );
	float contrastDelta ORRA_MGD_INIT( 0.0f );
	float satDelta ORRA_MGD_INIT( 0.0f );
	float tempShiftK ORRA_MGD_INIT( 0.0f );
	uint32_t invertMask ORRA_MGD_INIT( 0u );
	uint32_t enabled ORRA_MGD_INIT( 1u );
	uint32_t flags ORRA_MGD_INIT( kPowerWindowFlagWorldTracked );
	float tintDelta ORRA_MGD_INIT( 0.0f );
	uint32_t shapeKind ORRA_MGD_INIT( kPowerWindowEllipsoid );
};
static_assert( sizeof( PowerWindow3DGpu ) == 80u, "PowerWindow3DGpu ABI must be exactly 80 bytes" );

// HSL Chroma Qualifier for selective color isolation & secondary grading — 48 bytes exact.
struct ChromaQualifierGpu {
	float hueCenterDeg ORRA_MGD_INIT( 0.0f );
	float hueWidthDeg ORRA_MGD_INIT( 20.0f );
	float satMin ORRA_MGD_INIT( 0.2f );
	float satMax ORRA_MGD_INIT( 1.0f );
	float lumaMin ORRA_MGD_INIT( 0.05f );
	float lumaMax ORRA_MGD_INIT( 1.0f );
	float softness ORRA_MGD_INIT( 0.1f );
	float outSatScale ORRA_MGD_INIT( 1.0f );
	float outHueShiftDeg ORRA_MGD_INIT( 0.0f );
	float outLumaGain ORRA_MGD_INIT( 1.0f );
	uint32_t enabled ORRA_MGD_INIT( 1u );
	uint32_t flags ORRA_MGD_INIT( kQualifierFlagNone );
};
static_assert( sizeof( ChromaQualifierGpu ) == 48u, "ChromaQualifierGpu ABI must be exactly 48 bytes" );

// Complete DI Color Finishing Uniforms (Primary, 6-Vector Curves, Subtractive Density,
// HDR10 / Dolby Vision L1/L2 Trim, False-Color & Technical Scopes) — 256 bytes exact.
struct DiGradeUniforms {
	MgdVec3 liftRgb;
	MgdVec3 gammaRgb;
	MgdVec3 gainRgb;
	MgdVec3 offsetRgb;
	float hueVsHue[6];
	float hueVsSat[6];
	float hueVsLuma[6];
	float lumaVsSat[4];
	float subtractiveDensityStrength ORRA_MGD_INIT( 0.0f );
	float hdrMaxCllNits ORRA_MGD_INIT( 1000.0f );
	float hdrTargetDisplayNits ORRA_MGD_INIT( 100.0f );
	float dolbyL1MinMaxAvg[3];
	float dolbyL2TrimLiftGainSat[3];
	uint32_t falseColorEnable ORRA_MGD_INIT( 0u );
	uint32_t windowCount ORRA_MGD_INIT( 0u );
	uint32_t qualifierCount ORRA_MGD_INIT( 0u );
	MgdU2 viewportDims;
	uint32_t flags ORRA_MGD_INIT( kDiFlagNone );
	float globalExposureEv ORRA_MGD_INIT( 0.0f );
	float globalContrast ORRA_MGD_INIT( 1.0f );
	float contrastPivot ORRA_MGD_INIT( 0.18f );
	float globalSaturation ORRA_MGD_INIT( 1.0f );
	float sdrReferenceWhiteNits ORRA_MGD_INIT( 100.0f );
	float dolbyL2MidtonesBias ORRA_MGD_INIT( 0.0f );
	float falseColorSkinMinIre ORRA_MGD_INIT( 52.0f );
	float falseColorSkinMaxIre ORRA_MGD_INIT( 70.0f );
	float clipHighlightIre ORRA_MGD_INIT( 98.0f );
	float crushShadowIre ORRA_MGD_INIT( 2.0f );
	uint32_t scopeWidth ORRA_MGD_INIT( 256u );
	uint32_t scopeHeight ORRA_MGD_INIT( 128u );
	uint32_t vectorscopeSize ORRA_MGD_INIT( 128u );
	uint32_t pixelCount ORRA_MGD_INIT( 0u );
	uint32_t reserved0 ORRA_MGD_INIT( 0u );
};
static_assert( sizeof( DiGradeUniforms ) == 256u, "DiGradeUniforms ABI must be exactly 256 bytes" );

// Finalized Technical Scopes Summary — 48 bytes exact.
struct TechnicalScopesSummaryGpu {
	float minLumaIre ORRA_MGD_INIT( 0.0f );
	float maxLumaIre ORRA_MGD_INIT( 0.0f );
	float meanLumaIre ORRA_MGD_INIT( 0.0f );
	uint32_t clippedHighlightPixels ORRA_MGD_INIT( 0u );
	uint32_t crushedShadowPixels ORRA_MGD_INIT( 0u );
	uint32_t outOfRec709GamutPixels ORRA_MGD_INIT( 0u );
	uint32_t falseColorSkinTonePixels ORRA_MGD_INIT( 0u );
	uint32_t totalPixels ORRA_MGD_INIT( 0u );
	float peakCllNits ORRA_MGD_INIT( 0.0f );
	float fallNits ORRA_MGD_INIT( 0.0f );
	uint32_t flags ORRA_MGD_INIT( 0u );
	uint32_t reserved ORRA_MGD_INIT( 0u );
};
static_assert( sizeof( TechnicalScopesSummaryGpu ) == 48u,
			   "TechnicalScopesSummaryGpu ABI must be exactly 48 bytes" );

// Race-free 64-byte atomic accumulation scratch buffer for GPU & CPU scopes.
struct TechnicalScopesAtomicGpu {
	uint32_t words[16];
};
static_assert( sizeof( TechnicalScopesAtomicGpu ) == 64u,
			   "TechnicalScopesAtomicGpu ABI must be exactly 64 bytes" );

// Motivated scene practical emitter (or motivated helper emitter) — 48 bytes exact.
struct PracticalEmitterGpu {
	MgdVec3 worldPos;
	float candela ORRA_MGD_INIT( 100.0f );
	MgdVec3 forwardDir;
	float sourceRadiusM ORRA_MGD_INIT( 0.25f );
	MgdVec3 rgbColor;
	uint32_t flags ORRA_MGD_INIT( kPracticalFlagEnabled );
};
static_assert( sizeof( PracticalEmitterGpu ) == 48u, "PracticalEmitterGpu ABI must be exactly 48 bytes" );

// World-space surface evaluation query for Gaffer lighting solver — 48 bytes exact.
struct GafferSurfaceSampleGpu {
	MgdVec3 worldPos;
	float roughness ORRA_MGD_INIT( 0.5f );
	MgdVec3 normal;
	float ambientFillLux ORRA_MGD_INIT( 10.0f );
	MgdVec3 viewDir;
	uint32_t flags ORRA_MGD_INIT( 0u );
};
static_assert( sizeof( GafferSurfaceSampleGpu ) == 48u,
			   "GafferSurfaceSampleGpu ABI must be exactly 48 bytes" );

// Evaluated Gaffer lighting & grip diagnostics at one surface point — 64 bytes exact.
struct GafferSurfaceLightingResultGpu {
	MgdVec3 directIrradianceRgb;
	float totalIlluminanceLux ORRA_MGD_INIT( 0.0f );
	MgdVec3 ambientAfterNegFillRgb;
	float negativeFillOcclusion01 ORRA_MGD_INIT( 0.0f );
	MgdVec3 bounceAndHazeRgb;
	float effectiveSoftness01 ORRA_MGD_INIT( 0.0f );
	float cookieTransmission01 ORRA_MGD_INIT( 1.0f );
	float movingHeadLux ORRA_MGD_INIT( 0.0f );
	uint32_t activeModifierMask ORRA_MGD_INIT( 0u );
	uint32_t flags ORRA_MGD_INIT( 0u );
};
static_assert( sizeof( GafferSurfaceLightingResultGpu ) == 64u,
			   "GafferSurfaceLightingResultGpu ABI must be exactly 64 bytes" );

// Uniform block for gafferEvalGripAndMovingHeads compute kernel — 64 bytes exact.
struct GafferEvalUniforms {
	MgdVec3 ambientRgb;
	float timeSec ORRA_MGD_INIT( 0.0f );
	float maxNegativeFillAbsorption ORRA_MGD_INIT( 0.96f );
	float minDistanceRegM ORRA_MGD_INIT( 0.25f );
	float practicalDarknessCeilingGain ORRA_MGD_INIT( 1.35f );
	float darkRoomFloorLux ORRA_MGD_INIT( 6.0f );
	float hazerScatterGain ORRA_MGD_INIT( 0.22f );
	uint32_t practicalCount ORRA_MGD_INIT( 0u );
	uint32_t gripModifierCount ORRA_MGD_INIT( 0u );
	uint32_t movingHeadCount ORRA_MGD_INIT( 0u );
	uint32_t sampleCount ORRA_MGD_INIT( 0u );
	uint32_t flags ORRA_MGD_INIT( kGafferEvalEnabled | kGafferEvalMotivatedDucking );
	uint32_t reserved0 ORRA_MGD_INIT( 0u );
	uint32_t reserved1 ORRA_MGD_INIT( 0u );
};
static_assert( sizeof( GafferEvalUniforms ) == 64u, "GafferEvalUniforms ABI must be exactly 64 bytes" );

// Request descriptor for closed-loop Portrait Lighting Goal Seeker — 64 bytes exact.
struct PortraitGoalRequest {
	MgdVec3 subjectHeadPos;
	float headRadiusM ORRA_MGD_INIT( 0.11f );
	MgdVec3 subjectForward;
	float targetKeyToFillRatio ORRA_MGD_INIT( 0.0f );
	MgdVec3 cameraPos;
	float ambientFillLux ORRA_MGD_INIT( 12.0f );
	uint32_t style ORRA_MGD_INIT( kPortraitRembrandt );
	float keySideSign ORRA_MGD_INIT( 1.0f );
	float desiredKeyLux ORRA_MGD_INIT( 160.0f );
	uint32_t flags ORRA_MGD_INIT( 0u );
};
static_assert( sizeof( PortraitGoalRequest ) == 64u, "PortraitGoalRequest ABI must be exactly 64 bytes" );

// Converged closed-loop Portrait Lighting Goal Seeker solution — 96 bytes exact.
struct PortraitGoalSolution {
	MgdVec3 keyLightPos;
	float keyCandela ORRA_MGD_INIT( 0.0f );
	MgdVec3 fillLightPos;
	float fillCandela ORRA_MGD_INIT( 0.0f );
	MgdVec3 rimLightPos;
	float rimCandela ORRA_MGD_INIT( 0.0f );
	MgdVec3 negFillPos;
	float negFillAbsorption01 ORRA_MGD_INIT( 0.0f );
	float achievedKeyLux ORRA_MGD_INIT( 0.0f );
	float achievedFillLux ORRA_MGD_INIT( 0.0f );
	float achievedKeyToFillRatio ORRA_MGD_INIT( 1.0f );
	float targetKeyToFillRatio ORRA_MGD_INIT( 4.0f );
	float motivatedCeilingLux ORRA_MGD_INIT( 0.0f );
	float relativeRatioError ORRA_MGD_INIT( 0.0f );
	uint32_t converged ORRA_MGD_INIT( 0u );
	uint32_t iterationsUsed ORRA_MGD_INIT( 0u );
};
static_assert( sizeof( PortraitGoalSolution ) == 96u, "PortraitGoalSolution ABI must be exactly 96 bytes" );

// Per-pixel DI input (linear HDR scene RGB + 3D world position for tracked Power Windows) — 32 bytes exact.
struct DiPixelInputGpu {
	MgdVec3 sceneLinearRgb;
	float alphaOrMask ORRA_MGD_INIT( 1.0f );
	MgdVec3 worldPos;
	uint32_t pixelFlags ORRA_MGD_INIT( kDiPixelFlagHasWorldPos );
};
static_assert( sizeof( DiPixelInputGpu ) == 32u, "DiPixelInputGpu ABI must be exactly 32 bytes" );

// Per-pixel DI output (graded linear RGB, display IRE, OETF/false-color preview, diag flags) — 32 bytes exact.
struct DiPixelOutputGpu {
	MgdVec3 gradedLinearRgb;
	float lumaIre ORRA_MGD_INIT( 0.0f );
	MgdVec3 displayPreviewRgb;
	uint32_t diagFlags ORRA_MGD_INIT( kDiDiagNone );
};
static_assert( sizeof( DiPixelOutputGpu ) == 32u, "DiPixelOutputGpu ABI must be exactly 32 bytes" );

// ============================================================================
// Portable CPU / Metal 3.1 Scalar & Vector Math Helpers
// ============================================================================
ORRA_MGD_NODISCARD inline float mgdMin( float a, float b ) ORRA_MGD_NOEXCEPT {
	return a < b ? a : b;
}

ORRA_MGD_NODISCARD inline float mgdMax( float a, float b ) ORRA_MGD_NOEXCEPT {
	return a > b ? a : b;
}

ORRA_MGD_NODISCARD inline float mgdClamp( float x, float lo, float hi ) ORRA_MGD_NOEXCEPT {
	return x < lo ? lo : ( x > hi ? hi : x );
}

ORRA_MGD_NODISCARD inline uint32_t mgdMinU( uint32_t a, uint32_t b ) ORRA_MGD_NOEXCEPT {
	return a < b ? a : b;
}

ORRA_MGD_NODISCARD inline uint32_t mgdMaxU( uint32_t a, uint32_t b ) ORRA_MGD_NOEXCEPT {
	return a > b ? a : b;
}

ORRA_MGD_NODISCARD inline float mgdAbs( float x ) ORRA_MGD_NOEXCEPT {
	return x < 0.0f ? -x : x;
}

ORRA_MGD_NODISCARD inline float mgdSqrt( float x ) ORRA_MGD_NOEXCEPT {
	const float v = x > 0.0f ? x : 0.0f;
#ifdef __METAL_VERSION__
	return sqrt( v );
#else
	return std::sqrt( v );
#endif
}

ORRA_MGD_NODISCARD inline float mgdSin( float x ) ORRA_MGD_NOEXCEPT {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_MGD_NODISCARD inline float mgdCos( float x ) ORRA_MGD_NOEXCEPT {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

ORRA_MGD_NODISCARD inline float mgdTan( float x ) ORRA_MGD_NOEXCEPT {
#ifdef __METAL_VERSION__
	return tan( x );
#else
	return std::tan( x );
#endif
}

ORRA_MGD_NODISCARD inline float mgdAcos( float x ) ORRA_MGD_NOEXCEPT {
	const float c = mgdClamp( x, -1.0f, 1.0f );
#ifdef __METAL_VERSION__
	return acos( c );
#else
	return std::acos( c );
#endif
}

ORRA_MGD_NODISCARD inline float mgdExp( float x ) ORRA_MGD_NOEXCEPT {
#ifdef __METAL_VERSION__
	return exp( x );
#else
	return std::exp( x );
#endif
}

ORRA_MGD_NODISCARD inline float mgdExp2( float x ) ORRA_MGD_NOEXCEPT {
#ifdef __METAL_VERSION__
	return exp2( x );
#else
	return std::exp2( x );
#endif
}

ORRA_MGD_NODISCARD inline float mgdLog2( float x ) ORRA_MGD_NOEXCEPT {
	const float v = x > 1.0e-12f ? x : 1.0e-12f;
#ifdef __METAL_VERSION__
	return log2( v );
#else
	return std::log2( v );
#endif
}

ORRA_MGD_NODISCARD inline float mgdPowSafe( float a, float b ) ORRA_MGD_NOEXCEPT {
	if ( a <= 0.0f ) {
		return ( b <= 0.0f ) ? 1.0f : 0.0f;
	}
#ifdef __METAL_VERSION__
	return pow( a, b );
#else
	return std::pow( a, b );
#endif
}

ORRA_MGD_NODISCARD inline float mgdFloor( float x ) ORRA_MGD_NOEXCEPT {
#ifdef __METAL_VERSION__
	return floor( x );
#else
	return std::floor( x );
#endif
}

ORRA_MGD_NODISCARD inline float mgdRound( float x ) ORRA_MGD_NOEXCEPT {
#ifdef __METAL_VERSION__
	return round( x );
#else
	return std::round( x );
#endif
}

ORRA_MGD_NODISCARD inline float mgdFract( float x ) ORRA_MGD_NOEXCEPT {
	return x - mgdFloor( x );
}

ORRA_MGD_NODISCARD inline float mgdMix( float a, float b, float t ) ORRA_MGD_NOEXCEPT {
	return a + ( b - a ) * t;
}

ORRA_MGD_NODISCARD inline float mgdSmoothstep( float e0, float e1, float x ) ORRA_MGD_NOEXCEPT {
	const float denom = e1 - e0;
	if ( mgdAbs( denom ) <= 1.0e-7f ) {
		return ( x >= e1 ) ? 1.0f : 0.0f;
	}
	const float t = mgdClamp( ( x - e0 ) / denom, 0.0f, 1.0f );
	return t * t * ( 3.0f - 2.0f * t );
}

ORRA_MGD_NODISCARD inline float mgdWrapAnglePi( float rad ) ORRA_MGD_NOEXCEPT {
	float a = rad - kMgdTwoPi * mgdFloor( ( rad + kMgdPi ) / kMgdTwoPi );
	if ( a > kMgdPi ) {
		a -= kMgdTwoPi;
	}
	return a;
}

ORRA_MGD_NODISCARD inline float mgdWrapDeg360( float deg ) ORRA_MGD_NOEXCEPT {
	float d = deg - 360.0f * mgdFloor( deg / 360.0f );
	if ( d >= 360.0f ) {
		d -= 360.0f;
	}
	return d;
}

ORRA_MGD_NODISCARD inline float mgdWrapDeg180( float deg ) ORRA_MGD_NOEXCEPT {
	float d = deg - 360.0f * mgdFloor( ( deg + 180.0f ) / 360.0f );
	if ( d > 180.0f ) {
		d -= 360.0f;
	}
	return d;
}

ORRA_MGD_NODISCARD inline uint32_t mgdFloatToBits( float v ) ORRA_MGD_NOEXCEPT {
#ifdef __METAL_VERSION__
	return as_type<uint32_t>( v );
#else
	uint32_t bits = 0u;
	std::memcpy( &bits, &v, sizeof( bits ) );
	return bits;
#endif
}

ORRA_MGD_NODISCARD inline float mgdBitsToFloat( uint32_t bits ) ORRA_MGD_NOEXCEPT {
#ifdef __METAL_VERSION__
	return as_type<float>( bits );
#else
	float v = 0.0f;
	std::memcpy( &v, &bits, sizeof( v ) );
	return v;
#endif
}

ORRA_MGD_NODISCARD inline MgdVec2 mgdMakeVec2( float x, float y ) ORRA_MGD_NOEXCEPT {
	MgdVec2 v;
	v.x = x;
	v.y = y;
	return v;
}

ORRA_MGD_NODISCARD inline MgdVec3 mgdMakeVec3( float x, float y, float z ) ORRA_MGD_NOEXCEPT {
	MgdVec3 v;
	v.x = x;
	v.y = y;
	v.z = z;
	return v;
}

ORRA_MGD_NODISCARD inline MgdVec4 mgdMakeVec4( float x, float y, float z, float w ) ORRA_MGD_NOEXCEPT {
	MgdVec4 v;
	v.x = x;
	v.y = y;
	v.z = z;
	v.w = w;
	return v;
}

ORRA_MGD_NODISCARD inline MgdU2 mgdMakeU2( uint32_t x, uint32_t y ) ORRA_MGD_NOEXCEPT {
	MgdU2 v;
	v.x = x;
	v.y = y;
	return v;
}

ORRA_MGD_NODISCARD inline MgdVec3 mgdAdd3( MgdVec3 a, MgdVec3 b ) ORRA_MGD_NOEXCEPT {
	return mgdMakeVec3( a.x + b.x, a.y + b.y, a.z + b.z );
}

ORRA_MGD_NODISCARD inline MgdVec3 mgdSub3( MgdVec3 a, MgdVec3 b ) ORRA_MGD_NOEXCEPT {
	return mgdMakeVec3( a.x - b.x, a.y - b.y, a.z - b.z );
}

ORRA_MGD_NODISCARD inline MgdVec3 mgdMul3( MgdVec3 a, MgdVec3 b ) ORRA_MGD_NOEXCEPT {
	return mgdMakeVec3( a.x * b.x, a.y * b.y, a.z * b.z );
}

ORRA_MGD_NODISCARD inline MgdVec3 mgdScale3( MgdVec3 a, float s ) ORRA_MGD_NOEXCEPT {
	return mgdMakeVec3( a.x * s, a.y * s, a.z * s );
}

ORRA_MGD_NODISCARD inline float mgdDot3( MgdVec3 a, MgdVec3 b ) ORRA_MGD_NOEXCEPT {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

ORRA_MGD_NODISCARD inline MgdVec3 mgdCross3( MgdVec3 a, MgdVec3 b ) ORRA_MGD_NOEXCEPT {
	return mgdMakeVec3( a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x );
}

ORRA_MGD_NODISCARD inline float mgdLenSq3( MgdVec3 v ) ORRA_MGD_NOEXCEPT {
	return mgdDot3( v, v );
}

ORRA_MGD_NODISCARD inline float mgdLen3( MgdVec3 v ) ORRA_MGD_NOEXCEPT {
	return mgdSqrt( mgdLenSq3( v ) );
}

ORRA_MGD_NODISCARD inline MgdVec3 mgdNormalize3( MgdVec3 v, MgdVec3 fallback ) ORRA_MGD_NOEXCEPT {
	const float lenSq = mgdLenSq3( v );
	if ( lenSq <= 1.0e-12f ) {
		return fallback;
	}
	return mgdScale3( v, 1.0f / mgdSqrt( lenSq ) );
}

ORRA_MGD_NODISCARD inline float mgdLumaRec709( MgdVec3 rgb ) ORRA_MGD_NOEXCEPT {
	return 0.2126f * rgb.x + 0.7152f * rgb.y + 0.0722f * rgb.z;
}

ORRA_MGD_NODISCARD inline MgdSnorm16Vec3 mgdEncodeUnitSnorm16( MgdVec3 v ) ORRA_MGD_NOEXCEPT {
	const MgdVec3 u = mgdNormalize3( v, mgdMakeVec3( 0.0f, 0.0f, 1.0f ) );
	MgdSnorm16Vec3 out;
	out.x = static_cast<int16_t>( mgdRound( mgdClamp( u.x, -1.0f, 1.0f ) * kMgdSnorm16Max ) );
	out.y = static_cast<int16_t>( mgdRound( mgdClamp( u.y, -1.0f, 1.0f ) * kMgdSnorm16Max ) );
	out.z = static_cast<int16_t>( mgdRound( mgdClamp( u.z, -1.0f, 1.0f ) * kMgdSnorm16Max ) );
	return out;
}

ORRA_MGD_NODISCARD inline MgdVec3 mgdDecodeUnitSnorm16( MgdSnorm16Vec3 p, MgdVec3 fallback ) ORRA_MGD_NOEXCEPT {
	const MgdVec3 raw = mgdMakeVec3( float( p.x ) * kMgdInvSnorm16Max, float( p.y ) * kMgdInvSnorm16Max,
									 float( p.z ) * kMgdInvSnorm16Max );
	return mgdNormalize3( raw, fallback );
}

ORRA_MGD_NODISCARD inline MgdVec4 mgdQuatNormalize( MgdVec4 q ) ORRA_MGD_NOEXCEPT {
	const float lenSq = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	if ( lenSq <= 1.0e-12f ) {
		return mgdMakeVec4( 0.0f, 0.0f, 0.0f, 1.0f );
	}
	const float inv = 1.0f / mgdSqrt( lenSq );
	return mgdMakeVec4( q.x * inv, q.y * inv, q.z * inv, q.w * inv );
}

ORRA_MGD_NODISCARD inline MgdVec4 mgdQuatConjugate( MgdVec4 q ) ORRA_MGD_NOEXCEPT {
	return mgdMakeVec4( -q.x, -q.y, -q.z, q.w );
}

ORRA_MGD_NODISCARD inline MgdVec3 mgdQuatRotate( MgdVec4 qUnit, MgdVec3 v ) ORRA_MGD_NOEXCEPT {
	const MgdVec3 u = mgdMakeVec3( qUnit.x, qUnit.y, qUnit.z );
	const MgdVec3 t = mgdScale3( mgdCross3( u, v ), 2.0f );
	return mgdAdd3( v, mgdAdd3( mgdScale3( t, qUnit.w ), mgdCross3( u, t ) ) );
}

// ============================================================================
// Portable Stepper-Kinematics Moving-Head Yoke & Beam Evaluator
// ============================================================================
inline void mgdStepMovingHeadYoke( ORRA_MGD_THREAD MovingHeadFixtureGpu& fix, float dtSec,
								   float maxTiltMechRad ) ORRA_MGD_NOEXCEPT {
	const float dt = mgdMax( dtSec, 0.0f );
	const float clampedTiltLimit = mgdClamp( maxTiltMechRad, 0.1f, kMgdPi );

	// Shortest-arc azimuth wrap for pan, strictly slew-rate bounded with zero overshoot.
	const float deltaPan = mgdWrapAnglePi( fix.targetPanRad - fix.panRad );
	const float maxPanStep = mgdMax( fix.maxPanRateRadS, 0.0f ) * dt;
	const float stepPan = mgdClamp( deltaPan, -maxPanStep, maxPanStep );
	fix.panRad = mgdWrapAnglePi( fix.panRad + stepPan );

	// Mechanical tilt clamp + slew-rate limit with zero overshoot.
	const float targetTilt = mgdClamp( fix.targetTiltRad, -clampedTiltLimit, clampedTiltLimit );
	const float deltaTilt = targetTilt - fix.tiltRad;
	const float maxTiltStep = mgdMax( fix.maxTiltRateRadS, 0.0f ) * dt;
	fix.tiltRad = mgdClamp( fix.tiltRad + mgdClamp( deltaTilt, -maxTiltStep, maxTiltStep ),
							-clampedTiltLimit, clampedTiltLimit );
}

inline void mgdBuildMovingHeadBasis( float panRad, float tiltRad, ORRA_MGD_THREAD MgdVec3& outFwd,
									 ORRA_MGD_THREAD MgdVec3& outTangent,
									 ORRA_MGD_THREAD MgdVec3& outBitangent ) ORRA_MGD_NOEXCEPT {
	const float ct = mgdCos( tiltRad );
	const float st = mgdSin( tiltRad );
	const float cp = mgdCos( panRad );
	const float sp = mgdSin( panRad );
	outFwd = mgdNormalize3( mgdMakeVec3( ct * cp, ct * sp, st ), mgdMakeVec3( 1.0f, 0.0f, 0.0f ) );
	const MgdVec3 upHint =
		( mgdAbs( outFwd.z ) < 0.96f ) ? mgdMakeVec3( 0.0f, 0.0f, 1.0f ) : mgdMakeVec3( 1.0f, 0.0f, 0.0f );
	outTangent = mgdNormalize3( mgdCross3( upHint, outFwd ), mgdMakeVec3( 0.0f, 1.0f, 0.0f ) );
	outBitangent = mgdCross3( outFwd, outTangent );
}

ORRA_MGD_NODISCARD inline float mgdEvalMovingHeadGobo( float uNorm, float vNorm, uint32_t goboIndex,
													   float frost01 ) ORRA_MGD_NOEXCEPT {
	if ( goboIndex == 0u ) {
		return 1.0f;
	}
	float pattern = 1.0f;
	if ( goboIndex == 1u ) {
		// Circular breakup dots
		const float gx = mgdFract( uNorm * 2.5f + 0.5f ) - 0.5f;
		const float gy = mgdFract( vNorm * 2.5f + 0.5f ) - 0.5f;
		const float r = mgdSqrt( gx * gx + gy * gy );
		pattern = 1.0f - mgdSmoothstep( 0.18f, 0.34f, r );
	} else if ( goboIndex == 2u ) {
		// Radial theatrical spokes
		const float r = mgdSqrt( uNorm * uNorm + vNorm * vNorm );
		const float spoke = 0.5f + 0.5f * mgdSin( ( uNorm * 4.0f - vNorm * 4.0f ) * kMgdPi );
		pattern = mgdSmoothstep( 0.30f, 0.70f, spoke ) * ( 1.0f - mgdSmoothstep( 0.80f, 1.0f, r ) );
	} else {
		// Architectural window bars
		const float bx = mgdAbs( mgdSin( uNorm * 3.0f * kMgdPi ) );
		const float by = mgdAbs( mgdSin( vNorm * 3.0f * kMgdPi ) );
		pattern = mgdSmoothstep( 0.15f, 0.35f, bx ) * mgdSmoothstep( 0.15f, 0.35f, by );
	}
	const float floorVal = 0.10f;
	const float raw = floorVal + ( 1.0f - floorVal ) * mgdClamp( pattern, 0.0f, 1.0f );
	return mgdMix( raw, 0.72f, mgdClamp( frost01, 0.0f, 1.0f ) );
}

// ============================================================================
// Portable Physical Grip Modifiers (Silk, Muslin Book Light, Negative-Fill
// Floppy Solid-Angle Occlusion, Egg-Crate Grid, Cucoloris Cookies, Hazer Plume)
// ============================================================================
inline void mgdBuildGripFrame( GripHardwareModifierGpu mod, ORRA_MGD_THREAD MgdVec3& outN,
							   ORRA_MGD_THREAD MgdVec3& outT, ORRA_MGD_THREAD MgdVec3& outB ) ORRA_MGD_NOEXCEPT {
	outN = mgdDecodeUnitSnorm16( mod.normal, mgdMakeVec3( 0.0f, 0.0f, 1.0f ) );
	const MgdVec3 rawT = mgdDecodeUnitSnorm16( mod.tangent, mgdMakeVec3( 1.0f, 0.0f, 0.0f ) );
	const MgdVec3 projT = mgdSub3( rawT, mgdScale3( outN, mgdDot3( rawT, outN ) ) );
	if ( mgdLenSq3( projT ) > 1.0e-8f ) {
		outT = mgdNormalize3( projT, mgdMakeVec3( 1.0f, 0.0f, 0.0f ) );
	} else {
		const MgdVec3 alt =
			( mgdAbs( outN.z ) < 0.95f ) ? mgdMakeVec3( 0.0f, 0.0f, 1.0f ) : mgdMakeVec3( 1.0f, 0.0f, 0.0f );
		outT = mgdNormalize3( mgdCross3( alt, outN ), mgdMakeVec3( 1.0f, 0.0f, 0.0f ) );
	}
	outB = mgdCross3( outN, outT );
}

ORRA_MGD_NODISCARD inline float mgdEvalCookieFoliage( float uLoc, float vLoc, float scale,
													  float phase ) ORRA_MGD_NOEXCEPT {
	const float sc = scale > 0.05f ? scale : 2.0f;
	const float u = uLoc * sc + 0.22f * mgdSin( phase * 1.15f + vLoc * sc * 0.7f );
	const float v = vLoc * sc + 0.16f * mgdCos( phase * 0.92f + uLoc * sc * 0.6f );
	const float boughA = mgdAbs( mgdSin( u * 1.45f + 0.45f * mgdSin( v * 1.5f + phase * 0.5f ) ) );
	const float boughB =
		mgdAbs( mgdSin( ( u * 0.75f + v * 1.15f ) * 1.55f + 0.35f * mgdCos( u * 1.8f - phase * 0.65f ) ) );
	const float leaves = 0.5f + 0.28f * mgdSin( u * 3.1f + v * 2.3f + phase ) +
						 0.22f * mgdCos( u * 4.7f - v * 3.9f - phase * 1.3f );
	const float open = mgdSmoothstep( 0.16f, 0.46f, boughA ) * mgdSmoothstep( 0.14f, 0.42f, boughB ) *
					   ( 0.25f + 0.75f * mgdSmoothstep( 0.28f, 0.72f, leaves ) );
	return mgdClamp( 0.08f + 0.92f * open, 0.05f, 1.0f );
}

ORRA_MGD_NODISCARD inline float mgdEvalCookieBlinds( float vLoc, float scale,
													 float phase ) ORRA_MGD_NOEXCEPT {
	const float sc = scale > 0.05f ? scale : 3.0f;
	const float wave = 0.5f + 0.5f * mgdSin( ( vLoc * sc + phase ) * kMgdTwoPi );
	const float open = mgdSmoothstep( 0.30f, 0.70f, wave );
	return mgdClamp( 0.06f + 0.94f * open, 0.05f, 1.0f );
}

// Evaluates all grip modifiers along a direct light ray from P toward L over distance `distM`.
// Outputs combined transmission, diffusion softness boost, cookie transmission, muslin bounce tint,
// hazer volumetric glow, and bitmask of active GripHardwareKind values.
inline void mgdEvalGripChainOnLightRay( MgdVec3 P, MgdVec3 L, float distM, MgdVec3 lightIrradianceRgb,
										ORRA_MGD_DEV_CONST GripHardwareModifierGpu* mods, uint32_t modCount,
										ORRA_MGD_UNIFORM GafferEvalUniforms& u,
										ORRA_MGD_THREAD float& outTrans, ORRA_MGD_THREAD float& outSoftness,
										ORRA_MGD_THREAD float& outCookieTrans,
										ORRA_MGD_THREAD MgdVec3& outBounceHazeRgb,
										ORRA_MGD_THREAD uint32_t& ioActiveKindMask ) ORRA_MGD_NOEXCEPT {
	outTrans = 1.0f;
	outSoftness = 0.0f;
	outCookieTrans = 1.0f;
	outBounceHazeRgb = mgdMakeVec3( 0.0f, 0.0f, 0.0f );

	for ( uint32_t i = 0u; i < modCount; ++i ) {
		const GripHardwareModifierGpu m = mods[i];
		if ( ( uint32_t( m.flags ) & kGripFlagEnabled ) == 0u ) {
			continue;
		}
		const uint32_t kind = uint32_t( m.kind );
		MgdVec3 mn;
		MgdVec3 mt;
		MgdVec3 mb;
		mgdBuildGripFrame( m, mn, mt, mb );

		const float hx = mgdMax( m.halfExtentsXY.x, 1.0e-3f );
		const float hy = mgdMax( m.halfExtentsXY.y, 1.0e-3f );

		if ( kind == kGripHazerPlume ) {
			// Volumetric ellipsoid Beer-Lambert extinction + anisotropic forward Mie glow.
			const float hz = 0.5f * ( hx + hy );
			const MgdVec3 oc = mgdSub3( P, m.worldPos );
			const MgdVec3 ocLoc =
				mgdMakeVec3( mgdDot3( oc, mt ) / hx, mgdDot3( oc, mb ) / hy, mgdDot3( oc, mn ) / hz );
			const MgdVec3 dLoc =
				mgdMakeVec3( mgdDot3( L, mt ) / hx, mgdDot3( L, mb ) / hy, mgdDot3( L, mn ) / hz );
			const float a = mgdDot3( dLoc, dLoc );
			const float b = 2.0f * mgdDot3( ocLoc, dLoc );
			const float c = mgdDot3( ocLoc, ocLoc ) - 1.0f;
			const float disc = b * b - 4.0f * a * c;
			if ( a > 1.0e-8f && disc > 0.0f ) {
				const float sDisc = mgdSqrt( disc );
				const float t0 = mgdClamp( ( -b - sDisc ) / ( 2.0f * a ), 0.0f, distM );
				const float t1 = mgdClamp( ( -b + sDisc ) / ( 2.0f * a ), 0.0f, distM );
				const float pathM = mgdMax( t1 - t0, 0.0f );
				if ( pathM > 1.0e-4f ) {
					const float sigmaT = mgdMax( m.bounceOrHazeDensity, 0.0f );
					const float tau = sigmaT * pathM;
					const float trans = mgdExp( -tau );
					const float inScatter = outTrans * ( 1.0f - trans ) * mgdMax( u.hazerScatterGain, 0.0f );
					outBounceHazeRgb = mgdAdd3( outBounceHazeRgb, mgdScale3( lightIrradianceRgb, inScatter ) );
					outTrans *= trans;
					ioActiveKindMask |= ( 1u << kind );
				}
			}
			continue;
		}

		// Planar grip panel intersection along ray P + t*L, t in (0, distM).
		const float denom = mgdDot3( L, mn );
		if ( mgdAbs( denom ) <= 1.0e-5f ) {
			continue;
		}
		const float tHit = mgdDot3( mgdSub3( m.worldPos, P ), mn ) / denom;
		if ( tHit <= 1.0e-4f || tHit >= distM - 1.0e-4f ) {
			continue;
		}
		const MgdVec3 hitPos = mgdAdd3( P, mgdScale3( L, tHit ) );
		const MgdVec3 rel = mgdSub3( hitPos, m.worldPos );
		const float uLoc = mgdDot3( rel, mt );
		const float vLoc = mgdDot3( rel, mb );
		const float nx = mgdAbs( uLoc ) / hx;
		const float ny = mgdAbs( vLoc ) / hy;
		const float edgeCoord = mgdMax( nx, ny );
		const float feather = mgdClamp( m.edgeFeather01, 0.01f, 0.50f );
		const float wPanel = 1.0f - mgdSmoothstep( mgdMax( 1.0f - feather, 0.0f ), 1.0f + feather, edgeCoord );
		if ( wPanel <= 1.0e-5f ) {
			continue;
		}

		ioActiveKindMask |= ( 1u << kind );

		if ( kind == kGripSilk20x20 ) {
			const float stopAtten = mgdExp2( -mgdClamp( m.diffusionStops, 0.0f, 6.0f ) );
			outTrans *= mgdMix( 1.0f, stopAtten, wPanel );
			outSoftness = mgdClamp( outSoftness + wPanel * mgdClamp( m.diffusionStops * 0.35f + 0.15f, 0.1f, 0.95f ),
									0.0f, 1.0f );
		} else if ( kind == kGripMuslinBookLight ) {
			const float stopAtten = mgdExp2( -mgdClamp( m.diffusionStops, 0.0f, 6.0f ) );
			// Warm unbleached muslin cotton wrap bounce scaled by attenuated incident beam
			const float bounceGain = mgdClamp( m.bounceOrHazeDensity, 0.0f, 1.0f ) * 0.25f * wPanel * outTrans;
			const MgdVec3 muslinTint = mgdMakeVec3( 1.0f, 0.955f, 0.89f );
			outBounceHazeRgb =
				mgdAdd3( outBounceHazeRgb, mgdScale3( mgdMul3( lightIrradianceRgb, muslinTint ), bounceGain ) );
			outTrans *= mgdMix( 1.0f, stopAtten, wPanel );
			outSoftness = mgdClamp( outSoftness + wPanel * 0.85f, 0.0f, 1.0f );
		} else if ( kind == kGripNegativeFillFloppy ) {
			const float effAbs = mgdClamp( m.absorptionFactor01, 0.0f, u.maxNegativeFillAbsorption );
			outTrans *= ( 1.0f - wPanel * effAbs );
		} else if ( kind == kGripEggCrateGrid ) {
			const float cosInc = mgdAbs( mgdDot3( L, mn ) );
			const float tanX = mgdAbs( mgdDot3( L, mt ) ) / mgdMax( cosInc, 1.0e-4f );
			const float tanY = mgdAbs( mgdDot3( L, mb ) ) / mgdMax( cosInc, 1.0e-4f );
			const float alpha = mgdClamp( m.beamGridAngleRad, 5.0f * kMgdDegToRad, 85.0f * kMgdDegToRad );
			const float tanAlpha = mgdTan( alpha );
			const float ax = mgdClamp( 1.0f - tanX / tanAlpha, 0.0f, 1.0f );
			const float ay = mgdClamp( 1.0f - tanY / tanAlpha, 0.0f, 1.0f );
			const float louver = ax * ay;
			outTrans *= mgdMix( 1.0f, louver, wPanel );
		} else if ( kind == kGripCucolorisFoliage ) {
			const float animPhase =
				m.cookiePhase + ( ( ( uint32_t( m.flags ) & kGripFlagAnimatedCookie ) != 0u ) ? ( u.timeSec * 0.65f )
																							  : 0.0f );
			const float cTrans = mgdEvalCookieFoliage( uLoc, vLoc, m.cookiePatternScale, animPhase );
			const float eff = mgdMix( 1.0f, cTrans, wPanel );
			outTrans *= eff;
			outCookieTrans *= eff;
		} else if ( kind == kGripCucolorisBlinds ) {
			const float animPhase =
				m.cookiePhase + ( ( ( uint32_t( m.flags ) & kGripFlagAnimatedCookie ) != 0u ) ? ( u.timeSec * 0.25f )
																							  : 0.0f );
			const float cTrans = mgdEvalCookieBlinds( vLoc, m.cookiePatternScale, animPhase );
			const float eff = mgdMix( 1.0f, cTrans, wPanel );
			outTrans *= eff;
			outCookieTrans *= eff;
		}
	}
}

// Exact closed-form Lambertian projected solid-angle form factor of a Negative-Fill Floppy
// relative to a diffuse surface hemisphere (P, N), via hemisphere-clipped contour integration
// (Lambert 1760 / Baum-Rushmeier-Winget 1989). Strictly monotonic in area & proximity,
// zero when behind N, bounded in [0, 1], bit-consistent on CPU and Metal 3.1.
ORRA_MGD_NODISCARD inline float mgdEvalNegativeFillFormFactor( MgdVec3 P, MgdVec3 N,
															   GripHardwareModifierGpu mod ) ORRA_MGD_NOEXCEPT {
	MgdVec3 mn;
	MgdVec3 mt;
	MgdVec3 mb;
	mgdBuildGripFrame( mod, mn, mt, mb );
	const float hx = mgdMax( mod.halfExtentsXY.x, 1.0e-3f );
	const float hy = mgdMax( mod.halfExtentsXY.y, 1.0e-3f );
	const bool twoSided = ( uint32_t( mod.flags ) & kGripFlagTwoSided ) != 0u;

	const float rawSide = mgdDot3( mn, mgdSub3( P, mod.worldPos ) );
	if ( !twoSided && rawSide <= 1.0e-6f ) {
		return 0.0f;
	}
	if ( mgdAbs( rawSide ) <= 1.0e-6f ) {
		return 0.0f;
	}

	MgdVec3 corners[4];
	corners[0] = mgdAdd3( mod.worldPos, mgdAdd3( mgdScale3( mt, -hx ), mgdScale3( mb, -hy ) ) );
	corners[1] = mgdAdd3( mod.worldPos, mgdAdd3( mgdScale3( mt, +hx ), mgdScale3( mb, -hy ) ) );
	corners[2] = mgdAdd3( mod.worldPos, mgdAdd3( mgdScale3( mt, +hx ), mgdScale3( mb, +hy ) ) );
	corners[3] = mgdAdd3( mod.worldPos, mgdAdd3( mgdScale3( mt, -hx ), mgdScale3( mb, +hy ) ) );

	// Clip quad to upper hemisphere plane dot(q - P, N) >= 0 (yields at most 5 vertices).
	MgdVec3 clipped[6];
	uint32_t clipCount = 0u;
	for ( uint32_t i = 0u; i < 4u; ++i ) {
		const MgdVec3 a = corners[i];
		const MgdVec3 b = corners[( i + 1u ) & 3u];
		const float da = mgdDot3( mgdSub3( a, P ), N );
		const float db = mgdDot3( mgdSub3( b, P ), N );
		const bool inA = ( da >= 0.0f );
		const bool inB = ( db >= 0.0f );
		if ( inA && clipCount < 6u ) {
			clipped[clipCount++] = a;
		}
		if ( inA != inB && clipCount < 6u ) {
			const float denom = da - db;
			const float t = ( mgdAbs( denom ) > 1.0e-7f ) ? mgdClamp( da / denom, 0.0f, 1.0f ) : 0.0f;
			clipped[clipCount++] = mgdAdd3( a, mgdScale3( mgdSub3( b, a ), t ) );
		}
	}
	if ( clipCount < 3u ) {
		return 0.0f;
	}

	// Exact Lambertian vector irradiance contour integral: F = |E_vec . N| / (2 * pi).
	MgdVec3 eVec = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
	for ( uint32_t i = 0u; i < clipCount; ++i ) {
		const uint32_t j = ( i + 1u < clipCount ) ? ( i + 1u ) : 0u;
		const MgdVec3 va = mgdNormalize3( mgdSub3( clipped[i], P ), N );
		const MgdVec3 vb = mgdNormalize3( mgdSub3( clipped[j], P ), N );
		const MgdVec3 cr = mgdCross3( va, vb );
		const float cl = mgdLen3( cr );
		if ( cl > 1.0e-7f ) {
			const float ang = mgdAcos( mgdDot3( va, vb ) );
			eVec = mgdAdd3( eVec, mgdScale3( cr, ang / cl ) );
		}
	}
	const float formFactor = mgdAbs( mgdDot3( eVec, N ) ) / kMgdTwoPi;
	return mgdClamp( formFactor, 0.0f, 1.0f );
}

// ============================================================================
// Unified Motivated Gaffer + Physical Grip + Moving-Head Evaluator (CPU & GPU)
// ============================================================================
ORRA_MGD_NODISCARD inline GafferSurfaceLightingResultGpu
mgdEvalGafferSurface( GafferSurfaceSampleGpu sample, ORRA_MGD_DEV_CONST PracticalEmitterGpu* practicals,
					  ORRA_MGD_DEV_CONST GripHardwareModifierGpu* gripMods,
					  ORRA_MGD_DEV_CONST MovingHeadFixtureGpu* movingHeads,
					  ORRA_MGD_UNIFORM GafferEvalUniforms& u ) ORRA_MGD_NOEXCEPT {
	GafferSurfaceLightingResultGpu out;
	out.directIrradianceRgb = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
	out.totalIlluminanceLux = 0.0f;
	out.ambientAfterNegFillRgb = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
	out.negativeFillOcclusion01 = 0.0f;
	out.bounceAndHazeRgb = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
	out.effectiveSoftness01 = 0.0f;
	out.cookieTransmission01 = 1.0f;
	out.movingHeadLux = 0.0f;
	out.activeModifierMask = 0u;
	out.flags = 0u;

	if ( ( u.flags & kGafferEvalEnabled ) == 0u ) {
		return out;
	}

	const MgdVec3 P = sample.worldPos;
	const MgdVec3 N = mgdNormalize3( sample.normal, mgdMakeVec3( 0.0f, 0.0f, 1.0f ) );
	const float minReg = mgdMax( u.minDistanceRegM, 0.01f );

	MgdVec3 practicalDirectRgb = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
	MgdVec3 helperDirectRgb = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
	MgdVec3 practicalBounceHazeRgb = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
	MgdVec3 helperBounceHazeRgb = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
	float practicalIncidentLux = 0.0f;
	float softnessMax = 0.0f;
	float cookieMin = 1.0f;
	uint32_t activeMask = 0u;

	// 1. Evaluate all practicals & motivated helpers (splitting practical base vs helper for ducking).
	for ( uint32_t i = 0u; i < u.practicalCount; ++i ) {
		const PracticalEmitterGpu em = practicals[i];
		if ( ( em.flags & kPracticalFlagEnabled ) == 0u || em.candela <= 0.0f ) {
			continue;
		}
		const MgdVec3 toL = mgdSub3( em.worldPos, P );
		const float distSq = mgdLenSq3( toL );
		const float dist = mgdSqrt( distSq );
		const MgdVec3 L =
			( dist > 1.0e-5f ) ? mgdScale3( toL, 1.0f / dist ) : mgdMakeVec3( 0.0f, 0.0f, 1.0f );

		float dirAtten = 1.0f;
		if ( ( em.flags & kPracticalFlagDirectional ) != 0u ) {
			const MgdVec3 fwd = mgdNormalize3( em.forwardDir, mgdMakeVec3( 0.0f, 0.0f, -1.0f ) );
			const float cosCone = mgdDot3( mgdScale3( L, -1.0f ), fwd );
			dirAtten = mgdSmoothstep( 0.15f, 0.85f, cosCone );
			if ( dirAtten <= 1.0e-5f ) {
				continue;
			}
		}

		const float rEff = mgdMax( em.sourceRadiusM, minReg );
		const float invSq = em.candela / ( distSq + rEff * rEff );
		const MgdVec3 rawIrr = mgdScale3( em.rgbColor, invSq * dirAtten );

		float gripTrans = 1.0f;
		float gripSoft = 0.0f;
		float gripCookie = 1.0f;
		MgdVec3 gripBounce = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
		mgdEvalGripChainOnLightRay( P, L, dist, rawIrr, gripMods, u.gripModifierCount, u, gripTrans, gripSoft,
									gripCookie, gripBounce, activeMask );

		// Soft diffusion wrap from Silk / Muslin Book Light smoothly wraps Lambert cosine falloff.
		const float rawNdl = mgdDot3( N, L );
		const float wrap = 0.35f * gripSoft;
		const float ndl =
			( gripSoft > 1.0e-4f ) ? mgdClamp( ( rawNdl + wrap ) / ( 1.0f + wrap ), 0.0f, 1.0f )
								   : mgdMax( rawNdl, 0.0f );

		const MgdVec3 contrib = mgdScale3( rawIrr, gripTrans * ndl );
		const MgdVec3 bhTerm = mgdScale3( gripBounce, ndl );
		if ( ( em.flags & kPracticalFlagMotivatedHelper ) != 0u ) {
			helperDirectRgb = mgdAdd3( helperDirectRgb, contrib );
			helperBounceHazeRgb = mgdAdd3( helperBounceHazeRgb, bhTerm );
		} else {
			practicalDirectRgb = mgdAdd3( practicalDirectRgb, contrib );
			practicalBounceHazeRgb = mgdAdd3( practicalBounceHazeRgb, bhTerm );
			practicalIncidentLux +=
				mgdMax( mgdLumaRec709( rawIrr ), 0.0f ) * gripTrans + mgdMax( mgdLumaRec709( gripBounce ), 0.0f );
		}
		softnessMax = mgdMax( softnessMax, gripSoft );
		cookieMin = mgdMin( cookieMin, gripCookie );
	}

	// 2. Evaluate all motorized Moving-Head Fixtures through grip chain (visible stage fixtures motivate helpers too).
	MgdVec3 movingHeadRgb = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
	for ( uint32_t mIdx = 0u; mIdx < u.movingHeadCount; ++mIdx ) {
		const MovingHeadFixtureGpu mh = movingHeads[mIdx];
		if ( ( mh.flags & kMovingHeadFlagEnabled ) == 0u || mh.dimmer01 <= 1.0e-5f ) {
			continue;
		}
		float strobeGain = 1.0f;
		if ( mh.strobeHz > 1.0e-4f ) {
			const float phase = mgdFract( u.timeSec * mh.strobeHz );
			if ( ( mh.flags & kMovingHeadFlagStrobeSmooth ) != 0u ) {
				strobeGain = 0.5f + 0.5f * mgdCos( phase * kMgdTwoPi );
			} else {
				strobeGain = ( phase < 0.5f ) ? 1.0f : 0.0f;
			}
			if ( strobeGain <= 1.0e-5f ) {
				continue;
			}
		}

		const MgdVec3 toL = mgdSub3( mh.worldPos, P );
		const float distSq = mgdLenSq3( toL );
		const float dist = mgdSqrt( distSq );
		const MgdVec3 L =
			( dist > 1.0e-5f ) ? mgdScale3( toL, 1.0f / dist ) : mgdMakeVec3( 0.0f, 0.0f, 1.0f );
		const MgdVec3 dirFromLight = mgdScale3( L, -1.0f );

		MgdVec3 mhFwd;
		MgdVec3 mhT;
		MgdVec3 mhB;
		mgdBuildMovingHeadBasis( mh.panRad, mh.tiltRad, mhFwd, mhT, mhB );

		const float cosBeam = mgdDot3( dirFromLight, mhFwd );
		if ( cosBeam <= 1.0e-4f ) {
			continue;
		}
		const float theta = mgdAcos( cosBeam );
		const float halfZoom =
			0.5f * mgdClamp( mh.zoomAngleRad, 2.0f * kMgdDegToRad, 120.0f * kMgdDegToRad ) *
			( 0.25f + 0.75f * mgdClamp( mh.iris01, 0.0f, 1.0f ) );
		const float frostSpread = 1.0f + 0.65f * mgdClamp( mh.frost01, 0.0f, 1.0f );
		const float outerHalf = halfZoom * ( 1.15f * frostSpread );
		const float innerHalf = halfZoom * ( 0.78f / frostSpread );
		const float coneAtten = 1.0f - mgdSmoothstep( innerHalf, outerHalf, theta );
		if ( coneAtten <= 1.0e-5f ) {
			continue;
		}

		const float tanHalf = mgdMax( mgdTan( halfZoom ), 1.0e-3f );
		const float uNorm = ( mgdDot3( dirFromLight, mhT ) / cosBeam ) / tanHalf;
		const float vNorm = ( mgdDot3( dirFromLight, mhB ) / cosBeam ) / tanHalf;
		float goboGain = mgdEvalMovingHeadGobo( uNorm, vNorm, mh.goboIndex, mh.frost01 );
		if ( mh.prismFacets >= 2u ) {
			const float r = mgdSqrt( uNorm * uNorm + vNorm * vNorm );
			const float prismMod =
				0.55f + 0.45f * mgdCos( float( mh.prismFacets ) * ( uNorm * 1.5f + vNorm * 1.5f ) );
			goboGain *= mgdMix( 1.0f, mgdClamp( prismMod, 0.15f, 1.0f ), mgdSmoothstep( 0.15f, 0.85f, r ) );
		}

		const float invSq = 1.0f / ( distSq + minReg * minReg );
		const float totalGain =
			mgdClamp( mh.dimmer01, 0.0f, 1.0f ) * strobeGain * coneAtten * goboGain * invSq;
		const MgdVec3 rawIrr = mgdScale3( mh.rgbColor, totalGain );

		float gripTrans = 1.0f;
		float gripSoft = 0.0f;
		float gripCookie = 1.0f;
		MgdVec3 gripBounce = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
		mgdEvalGripChainOnLightRay( P, L, dist, rawIrr, gripMods, u.gripModifierCount, u, gripTrans, gripSoft,
									gripCookie, gripBounce, activeMask );

		const float effSoft = mgdClamp( mgdMax( gripSoft, mh.frost01 * 0.5f ), 0.0f, 1.0f );
		const float rawNdl = mgdDot3( N, L );
		const float wrap = 0.30f * effSoft;
		const float ndl =
			( effSoft > 1.0e-4f ) ? mgdClamp( ( rawNdl + wrap ) / ( 1.0f + wrap ), 0.0f, 1.0f )
								  : mgdMax( rawNdl, 0.0f );

		movingHeadRgb = mgdAdd3( movingHeadRgb, mgdScale3( rawIrr, gripTrans * ndl ) );
		practicalBounceHazeRgb = mgdAdd3( practicalBounceHazeRgb, mgdScale3( gripBounce, ndl ) );
		practicalIncidentLux +=
			mgdMax( mgdLumaRec709( rawIrr ), 0.0f ) * gripTrans + mgdMax( mgdLumaRec709( gripBounce ), 0.0f );
		softnessMax = mgdMax( softnessMax, effSoft );
		cookieMin = mgdMin( cookieMin, gripCookie );
	}

	// Enforce motivated practical darkness ducking using omnidirectional incident motivated meter at P:
	// helper direct + helper bounce/haze NEVER exceed motivatedCeilingLux = practicalIncidentLux * ceilingGain + darkRoomFloorLux!
	if ( ( u.flags & kGafferEvalMotivatedDucking ) != 0u ) {
		const float motivatedCeilingLux =
			practicalIncidentLux * mgdMax( u.practicalDarknessCeilingGain, 0.0f ) +
			mgdMax( u.darkRoomFloorLux, 0.0f );
		const float helperLux = mgdLumaRec709( helperDirectRgb ) + mgdLumaRec709( helperBounceHazeRgb );
		if ( helperLux > motivatedCeilingLux && helperLux > 1.0e-6f ) {
			const float duckScale = motivatedCeilingLux / helperLux;
			helperDirectRgb = mgdScale3( helperDirectRgb, duckScale );
			helperBounceHazeRgb = mgdScale3( helperBounceHazeRgb, duckScale );
		}
	}
	const MgdVec3 bounceHazeAccum = mgdAdd3( practicalBounceHazeRgb, helperBounceHazeRgb );

	// 3. Physical Negative-Fill Floppy solid-angle occlusion on hemisphere ambient bounce.
	float ambientTrans = 1.0f;
	for ( uint32_t i = 0u; i < u.gripModifierCount; ++i ) {
		const GripHardwareModifierGpu m = gripMods[i];
		if ( ( uint32_t( m.flags ) & kGripFlagEnabled ) == 0u ||
			 uint32_t( m.kind ) != kGripNegativeFillFloppy ) {
			continue;
		}
		const float ff = mgdEvalNegativeFillFormFactor( P, N, m );
		if ( ff > 1.0e-5f ) {
			const float effAbs = mgdClamp( m.absorptionFactor01, 0.0f, u.maxNegativeFillAbsorption );
			const float cut = mgdClamp( ff * effAbs, 0.0f, u.maxNegativeFillAbsorption );
			ambientTrans *= ( 1.0f - cut );
			activeMask |= ( 1u << kGripNegativeFillFloppy );
		}
	}
	const float minAmbTrans = mgdClamp( 1.0f - u.maxNegativeFillAbsorption, 0.0f, 1.0f );
	ambientTrans = mgdClamp( ambientTrans, minAmbTrans, 1.0f );

	const MgdVec3 directTotal = mgdAdd3( mgdAdd3( practicalDirectRgb, helperDirectRgb ), movingHeadRgb );
	const MgdVec3 ambAfterNeg = mgdScale3( u.ambientRgb, mgdMax( sample.ambientFillLux, 0.0f ) * ambientTrans );
	const MgdVec3 combined = mgdAdd3( mgdAdd3( directTotal, ambAfterNeg ), bounceHazeAccum );

	out.directIrradianceRgb = directTotal;
	out.ambientAfterNegFillRgb = ambAfterNeg;
	out.bounceAndHazeRgb = bounceHazeAccum;
	out.totalIlluminanceLux = mgdMax( mgdLumaRec709( combined ), 0.0f );
	out.negativeFillOcclusion01 = 1.0f - ambientTrans;
	out.effectiveSoftness01 = softnessMax;
	out.cookieTransmission01 = cookieMin;
	out.movingHeadLux = mgdMax( mgdLumaRec709( movingHeadRgb ), 0.0f );
	out.activeModifierMask = activeMask;
	out.flags = kGafferEvalEnabled;
	return out;
}

// ============================================================================
// Portable DI Color Science Helpers (HSV, 6-Vector Hue Curves, 3D Power Windows,
// Chroma Qualifiers, Subtractive Film Density, Dolby Vision L1/L2 Trim, OETFs,
// False-Color IRE Overlay & Technical Scope Binning)
// ============================================================================
inline void mgdRgbToHsv( MgdVec3 rgb, ORRA_MGD_THREAD float& outHueDeg, ORRA_MGD_THREAD float& outSat,
						 ORRA_MGD_THREAD float& outVal ) ORRA_MGD_NOEXCEPT {
	const float r = mgdMax( rgb.x, 0.0f );
	const float g = mgdMax( rgb.y, 0.0f );
	const float b = mgdMax( rgb.z, 0.0f );
	const float cMax = mgdMax( r, mgdMax( g, b ) );
	const float cMin = mgdMin( r, mgdMin( g, b ) );
	const float delta = cMax - cMin;

	outVal = cMax;
	outSat = ( cMax > 1.0e-6f ) ? ( delta / cMax ) : 0.0f;

	float h = 0.0f;
	if ( delta > 1.0e-6f ) {
		if ( cMax == r ) {
			h = 60.0f * ( ( g - b ) / delta );
		} else if ( cMax == g ) {
			h = 60.0f * ( ( b - r ) / delta + 2.0f );
		} else {
			h = 60.0f * ( ( r - g ) / delta + 4.0f );
		}
	}
	outHueDeg = mgdWrapDeg360( h );
}

ORRA_MGD_NODISCARD inline MgdVec3 mgdHsvToRgb( float hueDeg, float sat, float val ) ORRA_MGD_NOEXCEPT {
	const float s = mgdClamp( sat, 0.0f, 1.0f );
	const float v = mgdMax( val, 0.0f );
	const float h = mgdWrapDeg360( hueDeg ) / 60.0f;
	const uint32_t sector = uint32_t( mgdFloor( h ) ) % 6u;
	const float f = h - mgdFloor( h );
	const float p = v * ( 1.0f - s );
	const float q = v * ( 1.0f - s * f );
	const float t = v * ( 1.0f - s * ( 1.0f - f ) );
	if ( sector == 0u ) {
		return mgdMakeVec3( v, t, p );
	}
	if ( sector == 1u ) {
		return mgdMakeVec3( q, v, p );
	}
	if ( sector == 2u ) {
		return mgdMakeVec3( p, v, t );
	}
	if ( sector == 3u ) {
		return mgdMakeVec3( p, q, v );
	}
	if ( sector == 4u ) {
		return mgdMakeVec3( t, p, v );
	}
	return mgdMakeVec3( v, p, q );
}

// Smooth periodic 6-vector hue curve lookup (0=R, 1=Y, 2=G, 3=C, 4=B, 5=M).
ORRA_MGD_NODISCARD inline float mgdSampleHueCurve6( ORRA_MGD_UNIFORM float* knots,
													float hueDeg ) ORRA_MGD_NOEXCEPT {
	const float pos = mgdWrapDeg360( hueDeg ) / 60.0f;
	const uint32_t i0 = uint32_t( mgdFloor( pos ) ) % 6u;
	const uint32_t i1 = ( i0 + 1u ) % 6u;
	const float t = pos - mgdFloor( pos );
	const float s = t * t * ( 3.0f - 2.0f * t );
	return mgdMix( knots[i0], knots[i1], s );
}

// Smooth 4-zone Luma vs Sat lookup across shadows -> low-mids -> high-mids -> highlights.
ORRA_MGD_NODISCARD inline float mgdSampleLumaCurve4( ORRA_MGD_UNIFORM float* knots,
													 float linearLuma ) ORRA_MGD_NOEXCEPT {
	const float norm = mgdClamp( ( mgdLog2( mgdMax( linearLuma, 1.0e-4f ) ) - ( -5.643856f ) ) / 7.5f, 0.0f, 1.0f );
	const float pos = norm * 3.0f;
	const uint32_t i0 = mgdMinU( uint32_t( mgdFloor( pos ) ), 2u );
	const uint32_t i1 = i0 + 1u;
	const float t = mgdClamp( pos - float( i0 ), 0.0f, 1.0f );
	const float s = t * t * ( 3.0f - 2.0f * t );
	return mgdMix( knots[i0], knots[i1], s );
}

// Luminance-normalized Kelvin & green-magenta tint shift multiplier for Power Windows.
ORRA_MGD_NODISCARD inline MgdVec3 mgdTempTintGain( float tempShiftK, float tintDelta ) ORRA_MGD_NOEXCEPT {
	const float warm = mgdClamp( tempShiftK / 4000.0f, -0.75f, 0.75f );
	const float tint = mgdClamp( tintDelta, -0.5f, 0.5f );
	const MgdVec3 raw =
		mgdMakeVec3( mgdExp2( 0.45f * warm + 0.15f * tint ), mgdExp2( -0.30f * tint ),
					 mgdExp2( -0.55f * warm + 0.15f * tint ) );
	const float lum = mgdMax( mgdLumaRec709( raw ), 1.0e-4f );
	return mgdScale3( raw, 1.0f / lum );
}

// Evaluate 3D World-Tracked Power Window mask in [0, 1] at world position `worldPos`.
ORRA_MGD_NODISCARD inline float mgdEvalPowerWindow3DMask( PowerWindow3DGpu win,
														  MgdVec3 worldPos ) ORRA_MGD_NOEXCEPT {
	if ( win.enabled == 0u ) {
		return 0.0f;
	}
	const MgdVec3 delta = mgdSub3( worldPos, win.worldCenter );
	const MgdVec4 qInv = mgdQuatConjugate( mgdQuatNormalize( win.rotQuat ) );
	const MgdVec3 local = mgdQuatRotate( qInv, delta );
	const MgdVec3 p = mgdMul3( local, win.invRadii );

	float dist = 0.0f;
	if ( win.shapeKind == kPowerWindowBox ) {
		dist = mgdMax( mgdAbs( p.x ), mgdMax( mgdAbs( p.y ), mgdAbs( p.z ) ) );
	} else if ( win.shapeKind == kPowerWindowCylinder ) {
		const float radXY = mgdSqrt( p.x * p.x + p.y * p.y );
		dist = mgdMax( radXY, mgdAbs( p.z ) );
	} else {
		dist = mgdLen3( p );
	}

	const float feather = mgdClamp( win.feather01, 1.0e-4f, 1.0f );
	const float inner = mgdMax( 1.0f - feather, 0.0f );
	const float outer = 1.0f + 0.5f * feather;
	float mask = 1.0f - mgdSmoothstep( inner, outer, dist );
	if ( win.invertMask != 0u ) {
		mask = 1.0f - mask;
	}
	return mgdClamp( mask, 0.0f, 1.0f );
}

// Evaluate HSL Chroma Qualifier matte in [0, 1].
ORRA_MGD_NODISCARD inline float mgdEvalChromaQualifierMatte( ChromaQualifierGpu q,
															 MgdVec3 rgb ) ORRA_MGD_NOEXCEPT {
	if ( q.enabled == 0u ) {
		return 0.0f;
	}
	float hDeg = 0.0f;
	float sat = 0.0f;
	float val = 0.0f;
	mgdRgbToHsv( rgb, hDeg, sat, val );
	const float lumaNorm = mgdClamp( mgdLumaRec709( rgb ), 0.0f, 1.0f );
	const float soft = mgdClamp( q.softness, 1.0e-4f, 1.0f );

	const float hDist = mgdAbs( mgdWrapDeg180( hDeg - q.hueCenterDeg ) );
	const float kH =
		( q.hueWidthDeg >= 180.0f )
			? 1.0f
			: ( 1.0f - mgdSmoothstep( q.hueWidthDeg, q.hueWidthDeg + soft * 60.0f, hDist ) );

	const float kSLo = ( q.satMin <= 0.0f ) ? 1.0f : mgdSmoothstep( q.satMin - soft, q.satMin, sat );
	const float kSHi =
		( q.satMax >= 1.0f ) ? 1.0f : ( 1.0f - mgdSmoothstep( q.satMax, q.satMax + soft, sat ) );
	const float kS = kSLo * kSHi;

	const float kLLo = ( q.lumaMin <= 0.0f ) ? 1.0f : mgdSmoothstep( q.lumaMin - soft, q.lumaMin, lumaNorm );
	const float kLHi =
		( q.lumaMax >= 1.0f ) ? 1.0f : ( 1.0f - mgdSmoothstep( q.lumaMax, q.lumaMax + soft, lumaNorm ) );
	const float kL = kLLo * kLHi;

	float matte = mgdClamp( kH * kS * kL, 0.0f, 1.0f );
	if ( ( q.flags & kQualifierFlagInvert ) != 0u ) {
		matte = 1.0f - matte;
	}
	return matte;
}

// Photochemical CMY Subtractive Film Density:
// Deepens luminance & enriches dye purity of saturated primaries with ZERO highlight clipping
// and EXACT grey-axis invariance!
ORRA_MGD_NODISCARD inline MgdVec3 mgdApplySubtractiveFilmDensity( MgdVec3 rgb,
																  float strength ) ORRA_MGD_NOEXCEPT {
	const float s = mgdMax( strength, 0.0f );
	if ( s <= 1.0e-5f ) {
		return rgb;
	}
	const float r = mgdMax( rgb.x, 0.0f );
	const float g = mgdMax( rgb.y, 0.0f );
	const float b = mgdMax( rgb.z, 0.0f );
	const float cMax = mgdMax( r, mgdMax( g, b ) );
	if ( cMax <= 1.0e-6f ) {
		return rgb;
	}
	const float cMin = mgdMin( r, mgdMin( g, b ) );
	const float sat = ( cMax - cMin ) / cMax;
	if ( sat <= 1.0e-5f ) {
		return rgb;
	}
	// Subtractive dye density absorbs proportional to chroma^2, while slightly deepening minor channels.
	const float densityTrans = mgdExp( -s * sat * sat * 0.55f );
	const float purityExp = s * 0.30f;
	const float nr = r / cMax;
	const float ng = g / cMax;
	const float nb = b / cMax;
	return mgdMakeVec3( r * mgdPowSafe( nr, purityExp ) * densityTrans,
						g * mgdPowSafe( ng, purityExp ) * densityTrans,
						b * mgdPowSafe( nb, purityExp ) * densityTrans );
}

// Display OETF helpers (sRGB / Rec.709 and SMPTE ST-2084 PQ).
ORRA_MGD_NODISCARD inline float mgdSrgbOetf( float linear ) ORRA_MGD_NOEXCEPT {
	const float c = mgdClamp( linear, 0.0f, 1.0f );
	return ( c <= 0.0031308f ) ? ( 12.92f * c ) : ( 1.055f * mgdPowSafe( c, 1.0f / 2.4f ) - 0.055f );
}

ORRA_MGD_NODISCARD inline float mgdPqOetfFromNits( float nits ) ORRA_MGD_NOEXCEPT {
	if ( nits <= 0.0f ) {
		return 0.0f;
	}
	if ( nits >= 10000.0f ) {
		return 1.0f;
	}
	const float m1 = 2610.0f / 16384.0f;
	const float m2 = ( 2523.0f / 4096.0f ) * 128.0f;
	const float c1 = 3424.0f / 4096.0f;
	const float c2 = ( 2413.0f / 4096.0f ) * 32.0f;
	const float c3 = ( 2392.0f / 4096.0f ) * 32.0f;
	const float y = nits * 0.0001f;
	const float ym1 = mgdPowSafe( y, m1 );
	return mgdPowSafe( ( c1 + c2 * ym1 ) / ( 1.0f + c3 * ym1 ), m2 );
}

// HDR10 / Dolby Vision L1/L2 Trim Pass:
// Preserves diffuse midtones 1:1 while smoothly rolling high-nit HDR highlights (e.g. 1000 nits)
// into target display peak (e.g. 100-nit SDR) with zero hard clipping and creative L2 lift/gain/sat trim.
ORRA_MGD_NODISCARD inline MgdVec3 mgdApplyDolbyVisionL1L2Trim( MgdVec3 linearRgb,
															   ORRA_MGD_UNIFORM DiGradeUniforms& u ) ORRA_MGD_NOEXCEPT {
	const float sdrRef = mgdMax( u.sdrReferenceWhiteNits, 1.0f );
	MgdVec3 nits = mgdScale3( mgdMakeVec3( mgdMax( linearRgb.x, 0.0f ), mgdMax( linearRgb.y, 0.0f ),
										   mgdMax( linearRgb.z, 0.0f ) ),
							  sdrRef );

	const float l1Max = u.dolbyL1MinMaxAvg[1];
	const float srcPeak = mgdMax( l1Max, mgdMax( u.hdrMaxCllNits, sdrRef ) );
	const float dstPeak = mgdMax( u.hdrTargetDisplayNits, 10.0f );
	if ( dstPeak >= srcPeak - 1.0e-3f ) {
		return mgdScale3( nits, 1.0f / sdrRef );
	}

	const float wTrim = mgdClamp( ( srcPeak - dstPeak ) / mgdMax( srcPeak, 1.0f ), 0.0f, 1.0f );
	const float knee = dstPeak * 0.72f;
	const float headroom = mgdMax( dstPeak - knee, 1.0f );

	// 1. Dolby Vision Level 2 creative trim (lift, gain, midtone bias) applied prior to single C1 shoulder
	//    so output is strictly monotonic in luminance, l2Lift, and l2Gain while NEVER exceeding dstPeak!
	const float yNits = mgdLumaRec709( nits );
	const float l2Lift = u.dolbyL2TrimLiftGainSat[0];
	const float l2Gain = u.dolbyL2TrimLiftGainSat[1];
	const float l2Sat = u.dolbyL2TrimLiftGainSat[2];

	float yPre = mgdMax( yNits * ( 1.0f + l2Gain * wTrim ) + l2Lift * wTrim * dstPeak * 0.10f, 0.0f );
	if ( mgdAbs( u.dolbyL2MidtonesBias ) > 1.0e-5f ) {
		const float normY = mgdClamp( yPre / dstPeak, 0.0f, 1.0f );
		const float midWeight = 4.0f * normY * ( 1.0f - normY );
		yPre *= mgdExp2( u.dolbyL2MidtonesBias * wTrim * midWeight );
	}

	// 2. Hue-preserving luminance C1 rational highlight roll-off (strictly < dstPeak for all HDR inputs).
	float yTrimmed = yPre;
	if ( yPre > knee ) {
		const float x = ( yPre - knee ) / headroom;
		yTrimmed = knee + headroom * ( x / ( 1.0f + x ) );
	}

	const float yScale = ( yNits > 1.0e-6f ) ? ( yTrimmed / yNits ) : 1.0f;
	MgdVec3 outNits = mgdScale3( nits, yScale );

	// Apply L2 saturation trim around trimmed luminance.
	const float effSat = mgdMax( 1.0f + l2Sat * wTrim, 0.0f );
	outNits = mgdMakeVec3( mgdMax( yTrimmed + ( outNits.x - yTrimmed ) * effSat, 0.0f ),
						   mgdMax( yTrimmed + ( outNits.y - yTrimmed ) * effSat, 0.0f ),
						   mgdMax( yTrimmed + ( outNits.z - yTrimmed ) * effSat, 0.0f ) );

	// Smooth highlight chroma roll-off guarantees no individual primary clips above dstPeak.
	const float cMax = mgdMax( outNits.x, mgdMax( outNits.y, outNits.z ) );
	if ( cMax > dstPeak ) {
		const float t = ( cMax - dstPeak ) / mgdMax( cMax - yTrimmed, 1.0e-4f );
		const float blend = mgdClamp( t, 0.0f, 1.0f );
		outNits = mgdMakeVec3( mgdMix( outNits.x, mgdMin( yTrimmed, dstPeak ), blend ),
							   mgdMix( outNits.y, mgdMin( yTrimmed, dstPeak ), blend ),
							   mgdMix( outNits.z, mgdMin( yTrimmed, dstPeak ), blend ) );
	}
	outNits = mgdMakeVec3( mgdMin( outNits.x, dstPeak ), mgdMin( outNits.y, dstPeak ),
						   mgdMin( outNits.z, dstPeak ) );
	return mgdScale3( outNits, 1.0f / sdrRef );
}

// Cinema False-Color IRE Monitor Overlay (ARRI / SmallHD calibrated bands).
ORRA_MGD_NODISCARD inline MgdVec3 mgdEvalFalseColorIre( float lumaIre, float crushIre, float skinMinIre,
														float skinMaxIre, float clipIre ) ORRA_MGD_NOEXCEPT {
	if ( lumaIre <= crushIre ) {
		return mgdMakeVec3( 0.36f, 0.05f, 0.68f ); // Purple: crushed black
	}
	if ( lumaIre < 15.0f ) {
		return mgdMakeVec3( 0.08f, 0.24f, 0.78f ); // Deep blue: shadow
	}
	if ( lumaIre < 38.0f ) {
		return mgdMakeVec3( 0.18f, 0.58f, 0.74f ); // Cyan: low midtone
	}
	if ( lumaIre < skinMinIre ) {
		return mgdMakeVec3( 0.46f, 0.46f, 0.46f ); // Neutral grey: 18% mid-grey zone
	}
	if ( lumaIre <= skinMaxIre ) {
		return mgdMakeVec3( 0.92f, 0.56f, 0.68f ); // Pink: calibrated cinema skin-tone band
	}
	if ( lumaIre < clipIre ) {
		return mgdMakeVec3( 0.94f, 0.80f, 0.14f ); // Yellow: bright highlight
	}
	return mgdMakeVec3( 0.96f, 0.10f, 0.08f ); // Red: highlight clipping warning
}

// Full DI Color Finishing Per-Pixel Evaluator (Exact CPU <-> Metal 3.1 Parity).
ORRA_MGD_NODISCARD inline DiPixelOutputGpu
mgdEvalDiPixel( DiPixelInputGpu px, ORRA_MGD_DEV_CONST PowerWindow3DGpu* windows,
				ORRA_MGD_DEV_CONST ChromaQualifierGpu* qualifiers,
				ORRA_MGD_UNIFORM DiGradeUniforms& u ) ORRA_MGD_NOEXCEPT {
	DiPixelOutputGpu out;
	out.gradedLinearRgb = px.sceneLinearRgb;
	out.lumaIre = 0.0f;
	out.displayPreviewRgb = px.sceneLinearRgb;
	out.diagFlags = kDiDiagNone;

	MgdVec3 rgb = px.sceneLinearRgb;

	if ( ( u.flags & kDiFlagEnabled ) != 0u ) {
		// 1. Global exposure.
		if ( mgdAbs( u.globalExposureEv ) > 1.0e-6f ) {
			rgb = mgdScale3( rgb, mgdExp2( u.globalExposureEv ) );
		}

		// 2. 3D World-Tracked Power Windows.
		if ( ( u.flags & kDiFlagEnablePowerWindows ) != 0u &&
			 ( px.pixelFlags & kDiPixelFlagHasWorldPos ) != 0u ) {
			for ( uint32_t wi = 0u; wi < u.windowCount; ++wi ) {
				const PowerWindow3DGpu win = windows[wi];
				const float mask = mgdEvalPowerWindow3DMask( win, px.worldPos );
				if ( mask <= 1.0e-5f ) {
					continue;
				}
				if ( mgdAbs( win.exposureDeltaEv ) > 1.0e-6f ) {
					rgb = mgdScale3( rgb, mgdExp2( win.exposureDeltaEv * mask ) );
				}
				if ( mgdAbs( win.tempShiftK ) > 1.0e-3f || mgdAbs( win.tintDelta ) > 1.0e-5f ) {
					const MgdVec3 tt = mgdTempTintGain( win.tempShiftK * mask, win.tintDelta * mask );
					rgb = mgdMul3( rgb, tt );
				}
				if ( mgdAbs( win.contrastDelta ) > 1.0e-5f ) {
					const float piv = mgdMax( u.contrastPivot, 1.0e-3f );
					const float pwr = mgdMax( 1.0f + win.contrastDelta * mask, 0.05f );
					rgb = mgdMakeVec3( piv * mgdPowSafe( mgdMax( rgb.x, 0.0f ) / piv, pwr ),
									   piv * mgdPowSafe( mgdMax( rgb.y, 0.0f ) / piv, pwr ),
									   piv * mgdPowSafe( mgdMax( rgb.z, 0.0f ) / piv, pwr ) );
				}
				if ( mgdAbs( win.satDelta ) > 1.0e-5f ) {
					const float y = mgdLumaRec709( rgb );
					const float satScale = mgdMax( 1.0f + win.satDelta * mask, 0.0f );
					rgb = mgdMakeVec3( y + ( rgb.x - y ) * satScale, y + ( rgb.y - y ) * satScale,
									   y + ( rgb.z - y ) * satScale );
				}
			}
		}

		// 3. Primary Lift / Gamma / Gain / Offset + Global Contrast & Saturation.
		if ( ( u.flags & kDiFlagEnablePrimary ) != 0u ) {
			rgb = mgdMakeVec3(
				rgb.x * u.gainRgb.x + u.offsetRgb.x + u.liftRgb.x * ( 1.0f - mgdClamp( rgb.x, 0.0f, 1.0f ) ),
				rgb.y * u.gainRgb.y + u.offsetRgb.y + u.liftRgb.y * ( 1.0f - mgdClamp( rgb.y, 0.0f, 1.0f ) ),
				rgb.z * u.gainRgb.z + u.offsetRgb.z + u.liftRgb.z * ( 1.0f - mgdClamp( rgb.z, 0.0f, 1.0f ) ) );
			if ( mgdAbs( u.gammaRgb.x - 1.0f ) > 1.0e-6f || mgdAbs( u.gammaRgb.y - 1.0f ) > 1.0e-6f ||
				 mgdAbs( u.gammaRgb.z - 1.0f ) > 1.0e-6f ) {
				rgb = mgdMakeVec3( mgdPowSafe( mgdMax( rgb.x, 0.0f ), 1.0f / mgdMax( u.gammaRgb.x, 0.05f ) ),
								   mgdPowSafe( mgdMax( rgb.y, 0.0f ), 1.0f / mgdMax( u.gammaRgb.y, 0.05f ) ),
								   mgdPowSafe( mgdMax( rgb.z, 0.0f ), 1.0f / mgdMax( u.gammaRgb.z, 0.05f ) ) );
			}
			if ( mgdAbs( u.globalContrast - 1.0f ) > 1.0e-6f ) {
				const float piv = mgdMax( u.contrastPivot, 1.0e-3f );
				const float cPwr = mgdMax( u.globalContrast, 0.05f );
				rgb = mgdMakeVec3( piv * mgdPowSafe( mgdMax( rgb.x, 0.0f ) / piv, cPwr ),
								   piv * mgdPowSafe( mgdMax( rgb.y, 0.0f ) / piv, cPwr ),
								   piv * mgdPowSafe( mgdMax( rgb.z, 0.0f ) / piv, cPwr ) );
			}
			if ( mgdAbs( u.globalSaturation - 1.0f ) > 1.0e-6f ) {
				const float y = mgdLumaRec709( rgb );
				const float s = mgdMax( u.globalSaturation, 0.0f );
				rgb = mgdMakeVec3( y + ( rgb.x - y ) * s, y + ( rgb.y - y ) * s, y + ( rgb.z - y ) * s );
			}
		}

		// 4. 6-Vector Hue Curves (Hue vs Hue/Sat/Luma) + Luma vs Sat.
		if ( ( u.flags & kDiFlagEnableHueCurves ) != 0u ) {
			float hDeg = 0.0f;
			float sat = 0.0f;
			float val = 0.0f;
			mgdRgbToHsv( rgb, hDeg, sat, val );
			if ( val > 1.0e-6f ) {
				const float hShift = mgdSampleHueCurve6( u.hueVsHue, hDeg );
				const float hSat = mgdSampleHueCurve6( u.hueVsSat, hDeg );
				const float hLuma = mgdSampleHueCurve6( u.hueVsLuma, hDeg );
				const float lSat = mgdSampleLumaCurve4( u.lumaVsSat, mgdLumaRec709( rgb ) );
				const bool activeCurve = mgdAbs( hShift ) > 1.0e-5f || mgdAbs( hSat - 1.0f ) > 1.0e-5f ||
										 mgdAbs( hLuma - 1.0f ) > 1.0e-5f || mgdAbs( lSat - 1.0f ) > 1.0e-5f;
				if ( activeCurve && sat > 1.0e-5f ) {
					rgb = mgdHsvToRgb( hDeg + hShift, mgdClamp( sat * mgdMax( hSat * lSat, 0.0f ), 0.0f, 1.0f ),
									   val * mgdMax( hLuma, 0.0f ) );
				}
			}
		}

		// 5. HSL Chroma Qualifiers (selective isolation / secondary color grade).
		if ( ( u.flags & kDiFlagEnableQualifiers ) != 0u ) {
			for ( uint32_t qi = 0u; qi < u.qualifierCount; ++qi ) {
				const ChromaQualifierGpu qual = qualifiers[qi];
				const float matte = mgdEvalChromaQualifierMatte( qual, rgb );
				if ( matte <= 1.0e-5f ) {
					continue;
				}
				float hDeg = 0.0f;
				float sat = 0.0f;
				float val = 0.0f;
				mgdRgbToHsv( rgb, hDeg, sat, val );
				const float newHue = hDeg + qual.outHueShiftDeg * matte;
				const float newSat = mgdClamp( sat * mgdMix( 1.0f, mgdMax( qual.outSatScale, 0.0f ), matte ),
											   0.0f, 1.0f );
				const float newVal = val * mgdMix( 1.0f, mgdMax( qual.outLumaGain, 0.0f ), matte );
				rgb = mgdHsvToRgb( newHue, newSat, newVal );
			}
		}

		// 6. Photochemical Subtractive Film Density.
		if ( ( u.flags & kDiFlagEnableSubtractiveDensity ) != 0u && u.subtractiveDensityStrength > 1.0e-5f ) {
			rgb = mgdApplySubtractiveFilmDensity( rgb, u.subtractiveDensityStrength );
		}

		// 7. HDR10 / Dolby Vision L1/L2 Trim Pass.
		if ( ( u.flags & kDiFlagEnableDolbyTrim ) != 0u ) {
			rgb = mgdApplyDolbyVisionL1L2Trim( rgb, u );
		}
	}

	// 8. Display encoding, IRE calculation, diagnostic flags, and optional False-Color monitor overlay.
	const float sdrRef = mgdMax( u.sdrReferenceWhiteNits, 1.0f );
	const float dstPeak = mgdMax( u.hdrTargetDisplayNits, 10.0f );
	const MgdVec3 nitsRgb = mgdScale3( rgb, sdrRef );
	const float minC = mgdMin( rgb.x, mgdMin( rgb.y, rgb.z ) );
	const float maxNits = mgdMax( nitsRgb.x, mgdMax( nitsRgb.y, nitsRgb.z ) );

	MgdVec3 encRgb;
	if ( ( u.flags & kDiFlagHdrPqOutput ) != 0u ) {
		encRgb = mgdMakeVec3( mgdPqOetfFromNits( nitsRgb.x ), mgdPqOetfFromNits( nitsRgb.y ),
							  mgdPqOetfFromNits( nitsRgb.z ) );
	} else {
		const float invPeak = 1.0f / dstPeak;
		encRgb = mgdMakeVec3( mgdSrgbOetf( nitsRgb.x * invPeak ), mgdSrgbOetf( nitsRgb.y * invPeak ),
							  mgdSrgbOetf( nitsRgb.z * invPeak ) );
	}

	const float lumaIre = 100.0f * mgdLumaRec709( encRgb );
	uint32_t diag = kDiDiagNone;
	if ( lumaIre >= u.clipHighlightIre || maxNits > dstPeak * 1.001f ) {
		diag |= kDiDiagClippedHighlight;
	}
	if ( lumaIre <= u.crushShadowIre ) {
		diag |= kDiDiagCrushedShadow;
	}
	if ( minC < -1.0e-4f || maxNits > dstPeak * 1.001f ) {
		diag |= kDiDiagOutOfRec709Gamut;
	}
	if ( lumaIre >= u.falseColorSkinMinIre && lumaIre <= u.falseColorSkinMaxIre ) {
		diag |= kDiDiagFalseColorSkinTone;
	}

	out.gradedLinearRgb = rgb;
	out.lumaIre = lumaIre;
	out.displayPreviewRgb =
		( u.falseColorEnable != 0u )
			? mgdEvalFalseColorIre( lumaIre, u.crushShadowIre, u.falseColorSkinMinIre, u.falseColorSkinMaxIre,
									u.clipHighlightIre )
			: encRgb;
	out.diagFlags = diag;
	return out;
}

// ============================================================================
// Portable Technical Scopes Coordinate & Summary Finalization Helpers
// ============================================================================
ORRA_MGD_NODISCARD inline uint32_t mgdQuantizeScopeLuma( float lumaIre ) ORRA_MGD_NOEXCEPT {
	return uint32_t( mgdRound( mgdClamp( lumaIre, 0.0f, 1000.0f ) * kMgdScopeLumaScale ) );
}

ORRA_MGD_NODISCARD inline uint32_t mgdQuantizeScopeFall( float nits ) ORRA_MGD_NOEXCEPT {
	return uint32_t( mgdRound( mgdClamp( nits, 0.0f, 10000.0f ) * kMgdScopeFallScale ) );
}

inline void mgdComputeScopeBins( uint32_t pixelIdx, DiPixelOutputGpu pxOut,
								 ORRA_MGD_UNIFORM DiGradeUniforms& u,
								 ORRA_MGD_THREAD uint32_t& outWaveIdx, ORRA_MGD_THREAD uint32_t& outParadeR,
								 ORRA_MGD_THREAD uint32_t& outParadeG, ORRA_MGD_THREAD uint32_t& outParadeB,
								 ORRA_MGD_THREAD uint32_t& outVecIdx, ORRA_MGD_THREAD uint32_t& outCieIdx,
								 ORRA_MGD_THREAD float& outPixelPeakNits ) ORRA_MGD_NOEXCEPT {
	const uint32_t vpW = mgdMaxU( u.viewportDims.x, 1u );
	const uint32_t x = pixelIdx % vpW;
	const uint32_t sW = mgdMaxU( u.scopeWidth, 1u );
	const uint32_t sH = mgdMaxU( u.scopeHeight, 1u );
	const uint32_t vs = mgdMaxU( u.vectorscopeSize, 1u );

	const uint32_t sx = mgdMinU( ( x * sW ) / vpW, sW - 1u );

	const float sdrRef = mgdMax( u.sdrReferenceWhiteNits, 1.0f );
	const float dstPeak = mgdMax( u.hdrTargetDisplayNits, 10.0f );
	const MgdVec3 nits = mgdScale3( mgdMakeVec3( mgdMax( pxOut.gradedLinearRgb.x, 0.0f ),
												 mgdMax( pxOut.gradedLinearRgb.y, 0.0f ),
												 mgdMax( pxOut.gradedLinearRgb.z, 0.0f ) ),
									sdrRef );
	outPixelPeakNits = mgdMax( nits.x, mgdMax( nits.y, nits.z ) );

	MgdVec3 enc;
	if ( ( u.flags & kDiFlagHdrPqOutput ) != 0u ) {
		enc = mgdMakeVec3( mgdPqOetfFromNits( nits.x ), mgdPqOetfFromNits( nits.y ),
						   mgdPqOetfFromNits( nits.z ) );
	} else {
		const float invPeak = 1.0f / dstPeak;
		enc = mgdMakeVec3( mgdSrgbOetf( nits.x * invPeak ), mgdSrgbOetf( nits.y * invPeak ),
						   mgdSrgbOetf( nits.z * invPeak ) );
	}

	const uint32_t wy =
		mgdMinU( uint32_t( mgdRound( mgdClamp( pxOut.lumaIre * 0.01f, 0.0f, 1.0f ) * float( sH - 1u ) ) ),
				 sH - 1u );
	outWaveIdx = wy * sW + sx;

	const uint32_t ry = mgdMinU( uint32_t( mgdRound( mgdClamp( enc.x, 0.0f, 1.0f ) * float( sH - 1u ) ) ), sH - 1u );
	const uint32_t gy = mgdMinU( uint32_t( mgdRound( mgdClamp( enc.y, 0.0f, 1.0f ) * float( sH - 1u ) ) ), sH - 1u );
	const uint32_t by = mgdMinU( uint32_t( mgdRound( mgdClamp( enc.z, 0.0f, 1.0f ) * float( sH - 1u ) ) ), sH - 1u );
	const uint32_t planeStride = sW * sH;
	outParadeR = ry * sW + sx;
	outParadeG = planeStride + gy * sW + sx;
	outParadeB = 2u * planeStride + by * sW + sx;

	// Rec.709 Y'CbCr Vectorscope coordinates.
	const float yp = 0.2126f * enc.x + 0.7152f * enc.y + 0.0722f * enc.z;
	const float cb = ( enc.z - yp ) / 1.8556f;
	const float cr = ( enc.x - yp ) / 1.5748f;
	const uint32_t vx =
		mgdMinU( uint32_t( mgdRound( mgdClamp( cb + 0.5f, 0.0f, 1.0f ) * float( vs - 1u ) ) ), vs - 1u );
	const uint32_t vy =
		mgdMinU( uint32_t( mgdRound( mgdClamp( cr + 0.5f, 0.0f, 1.0f ) * float( vs - 1u ) ) ), vs - 1u );
	outVecIdx = vy * vs + vx;

	// CIE-1931 xy Chromaticity Diagram (Rec.709 D65 -> XYZ).
	const float X = 0.4124564f * nits.x + 0.3575761f * nits.y + 0.1804375f * nits.z;
	const float Y = 0.2126729f * nits.x + 0.7151522f * nits.y + 0.0721750f * nits.z;
	const float Z = 0.0193339f * nits.x + 0.1191920f * nits.y + 0.9503041f * nits.z;
	const float sumXYZ = X + Y + Z;
	const float cx = ( sumXYZ > 1.0e-6f ) ? mgdClamp( X / sumXYZ, 0.0f, 1.0f ) : 0.3127f;
	const float cy = ( sumXYZ > 1.0e-6f ) ? mgdClamp( Y / sumXYZ, 0.0f, 1.0f ) : 0.3290f;
	const uint32_t ix = mgdMinU( uint32_t( mgdRound( cx * float( vs - 1u ) ) ), vs - 1u );
	const uint32_t iy = mgdMinU( uint32_t( mgdRound( cy * float( vs - 1u ) ) ), vs - 1u );
	outCieIdx = iy * vs + ix;
}

ORRA_MGD_NODISCARD inline TechnicalScopesSummaryGpu
mgdFinalizeScopeSummary( TechnicalScopesAtomicGpu atom ) ORRA_MGD_NOEXCEPT {
	TechnicalScopesSummaryGpu s;
	s.minLumaIre = 0.0f;
	s.maxLumaIre = 0.0f;
	s.meanLumaIre = 0.0f;
	s.clippedHighlightPixels = atom.words[kScopeAtomClippedPixels];
	s.crushedShadowPixels = atom.words[kScopeAtomCrushedPixels];
	s.outOfRec709GamutPixels = atom.words[kScopeAtomOutOfGamutPixels];
	s.falseColorSkinTonePixels = atom.words[kScopeAtomSkinTonePixels];
	s.totalPixels = atom.words[kScopeAtomTotalPixels];
	s.peakCllNits = 0.0f;
	s.fallNits = 0.0f;
	s.flags = atom.words[kScopeAtomFlags];
	s.reserved = 0u;

	if ( s.totalPixels == 0u ) {
		return s;
	}
	s.minLumaIre = mgdBitsToFloat( atom.words[kScopeAtomMinLumaBits] );
	s.maxLumaIre = mgdBitsToFloat( atom.words[kScopeAtomMaxLumaBits] );
	s.peakCllNits = mgdBitsToFloat( atom.words[kScopeAtomPeakCllBits] );

	// Reconstruct exact 64-bit fixed-point sums using hi*2^32 + lo in float/double precision.
#ifdef __METAL_VERSION__
	const float two32 = 4294967296.0f;
	const float sumLumaScaled =
		float( atom.words[kScopeAtomSumLumaHi] ) * two32 + float( atom.words[kScopeAtomSumLumaLo] );
	const float sumFallScaled =
		float( atom.words[kScopeAtomSumFallHi] ) * two32 + float( atom.words[kScopeAtomSumFallLo] );
	s.meanLumaIre = ( sumLumaScaled / kMgdScopeLumaScale ) / float( s.totalPixels );
	s.fallNits = ( sumFallScaled / kMgdScopeFallScale ) / float( s.totalPixels );
#else
	const uint64_t sumLuma64 = ( uint64_t( atom.words[kScopeAtomSumLumaHi] ) << 32u ) |
							   uint64_t( atom.words[kScopeAtomSumLumaLo] );
	const uint64_t sumFall64 = ( uint64_t( atom.words[kScopeAtomSumFallHi] ) << 32u ) |
							   uint64_t( atom.words[kScopeAtomSumFallLo] );
	s.meanLumaIre = static_cast<float>( ( double( sumLuma64 ) / double( kMgdScopeLumaScale ) ) /
										double( s.totalPixels ) );
	s.fallNits = static_cast<float>( ( double( sumFall64 ) / double( kMgdScopeFallScale ) ) /
									 double( s.totalPixels ) );
#endif
	return s;
}

} // namespace cinema_frontier
} // namespace lighting
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_MASTER_GAFFER_GRIP_AND_DI_COLOR_FINISHING_H
