#pragma once
#ifndef ORRA_CINEMA_FRONTIER_WAVE_OPTICS_LENSES_AND_PHOTOCHEMICAL_SENSOR_H
#define ORRA_CINEMA_FRONTIER_WAVE_OPTICS_LENSES_AND_PHOTOCHEMICAL_SENSOR_H

// ============================================================================
// OrraMetal Cinema Frontier — Lane 1:
// Wave-Optics Multi-Bounce Spectral Lens Ghosting & Thin-Film AR Coatings,
// Petzval Field Curvature / Swirl Bokeh / Cat's-Eye Vignetting / Anamorphic
// Mumps, Specialty Cinema Lenses (Tilt-Shift Scheimpflug, Split-Diopter,
// Macro Probe, Cross-Polarizer, Aperture-Coupled Front-Element Contamination),
// Physical Rolling/Rotary Shutter Skew & Partial-Frame Flash Banding, and
// Analog Darkroom Photochemistry & Digital Sensor Artifacts.
//
// Shared C++20 / Metal 3.1 POD ABI & Single-Source-of-Truth Physics Functions:
//   - Exact GPU POD sizes enforced via static_assert on both C++20 & Metal 3.1:
//       LensElementCoatingGpu          :  32 B (alignas(16))
//       SpectralEmitterGpu             :  32 B (alignas(16))
//       SpectralGhostSpotGpu           :  48 B (alignas(16))
//       SpectralGhostTraceUniforms     :  80 B (alignas(16))
//       SpecialtyLensParamsGpu         :  96 B (alignas(16))
//       SpecialtyOpticsQueryGpu        :  32 B (alignas(16))
//       SpecialtyOpticsSampleGpu       :  48 B (alignas(16))
//       SpecialtyOpticsDispatchUniforms:  32 B (alignas(16))
//       RollingShutterFlashGpu         :  32 B (alignas(16))
//       DarkroomPhotochemUniforms      : 160 B (alignas(16))
//   - 100% engine-generic; zero game-specific paths or symbols.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_WOP_CONST static constant constexpr
#define ORRA_WOP_INIT( ... )
#define ORRA_WOP_THREAD thread
#define ORRA_WOP_DEV const device
#define ORRA_WOP_MUT_DEV device
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_WOP_CONST inline constexpr
#define ORRA_WOP_INIT( ... ) = __VA_ARGS__
#define ORRA_WOP_THREAD
#define ORRA_WOP_DEV const
#define ORRA_WOP_MUT_DEV
#endif

namespace engine {
namespace camera {
namespace cinema_frontier {

#ifdef __METAL_VERSION__
using WopF2 = float2;
using WopF3 = float3;
using WopF4 = float4;
using WopU2 = uint2;
#else
using WopF2 = simd_float2;
using WopF3 = simd_float3;
using WopF4 = simd_float4;
using WopU2 = simd_uint2;
#endif

// Immutable mathematical and optical physics constants.
#ifndef __METAL_VERSION__
ORRA_WOP_CONST float kWopPi = 3.14159265358979323846f;
ORRA_WOP_CONST float kWopDegToRad = 0.01745329251994329577f;
ORRA_WOP_CONST float kWopRadToDeg = 57.2957795130823208768f;
#endif
ORRA_WOP_CONST float kWopTwoPi = 6.28318530717958647692f;
ORRA_WOP_CONST float kWopHalfPi = 1.57079632679489661923f;
ORRA_WOP_CONST float kWopInvPi = 0.31830988618379067154f;
// Fraunhofer spectral reference lines (nm) for exact Cauchy Abbe dispersion.
ORRA_WOP_CONST float kWopLambdaF_Nm = 486.1327f;
ORRA_WOP_CONST float kWopLambdaD_Nm = 587.5618f;
ORRA_WOP_CONST float kWopLambdaC_Nm = 656.2725f;

// ----------------------------------------------------------------------------
// Enumerations & Feature Bitmasks
// ----------------------------------------------------------------------------

enum SpecialtyLensKind : uint32_t {
	kSpecialtyStandard = 0u,
	kSpecialtyTiltShift = 1u,
	kSpecialtySplitDiopter = 2u,
	kSpecialtyMacroProbe = 3u,
	kSpecialtyVintageAnamorphic = 4u,
	kSpecialtyPetzvalSwirl = 5u,
	kSpecialtyLensKindCount = 6u,
};

enum SpecialtyLensFlags : uint32_t {
	kSpecialtyFlagNone = 0u,
	kSpecialtyFlagFocusBreathing = 1u << 0u,
	kSpecialtyFlagCatsEye = 1u << 1u,
	kSpecialtyFlagPolarizer = 1u << 2u,
	kSpecialtyFlagContamination = 1u << 3u,
	kSpecialtyFlagAll = 0x0Fu,
};

enum SpectralGhostFlags : uint32_t {
	kGhostFlagNone = 0u,
	kGhostFlagActive = 1u << 0u,
	kGhostFlagOffFrameEmitter = 1u << 1u,
	kGhostFlagClipped = 1u << 2u,
	kGhostFlagAnamorphic = 1u << 3u,
	kGhostFlagInvertedAxis = 1u << 4u,
};

enum RollingShutterFlashFlags : uint32_t {
	kFlashFlagNone = 0u,
	kFlashFlagActive = 1u << 0u,
};

enum FilmGaugeKind : uint32_t {
	kGaugeSuper8 = 0u,
	kGaugeSuper16 = 1u,
	kGauge35mm2Perf = 2u,
	kGauge35mm3Perf = 3u,
	kGauge35mm4Perf = 4u,
	kGaugeVistaVision = 5u,
	kGauge65mm5Perf = 6u,
	kGaugeImax70mm15Perf = 7u,
	kGaugeCount = 8u,
};

enum DarkroomPrintStock : uint32_t {
	kPrintKodak2383 = 0u,
	kPrintFuji3513 = 1u,
	kPrintNeutral = 2u,
	kPrintStockCount = 3u,
};

enum DarkroomPhotochemFlags : uint32_t {
	kDarkroomFlagNone = 0u,
	kDarkroomFlagRollingShutter = 1u << 0u,
	kDarkroomFlagFlashBanding = 1u << 1u,
	kDarkroomFlagHalation = 1u << 2u,
	kDarkroomFlagDyeCloudGrain = 1u << 3u,
	kDarkroomFlagPrintStock = 1u << 4u,
	kDarkroomFlagBleachBypass = 1u << 5u,
	kDarkroomFlagPushPull = 1u << 6u,
	kDarkroomFlagCrossProcess = 1u << 7u,
	kDarkroomFlagPreFlash = 1u << 8u,
	kDarkroomFlagGateWeave = 1u << 9u,
	kDarkroomFlagFpnPrnu = 1u << 10u,
	kDarkroomFlagDualIso = 1u << 11u,
	kDarkroomFlagIrLeak = 1u << 12u,
	kDarkroomFlagAll = 0x1FFFu,
};

// ----------------------------------------------------------------------------
// Shared C++20 / Metal 3.1 GPU POD Structs (Exact Byte Layouts)
// ----------------------------------------------------------------------------

// 1. Sequential optical lens surface with thin-film AR coating (32 B exact, alignas(16)).
struct alignas( 16 ) LensElementCoatingGpu {
	float curvatureRadiusMm ORRA_WOP_INIT( 0.0f );  // Signed radius (mm); 0 or |R|>=1e6 = planar
	float thicknessMm ORRA_WOP_INIT( 4.0f );		// Axial spacing to next surface (mm)
	float iorDLine ORRA_WOP_INIT( 1.5168f );		// Substrate IOR at 587.56 nm (1.0 = air gap)
	float abbeNumber ORRA_WOP_INIT( 64.17f );		// Abbe dispersion number V_d

	float coatingThicknessNm ORRA_WOP_INIT( 0.0f ); // Physical AR layer thickness (nm); 0 = uncoated
	float coatingIor ORRA_WOP_INIT( 1.38f );		// Outer AR coating IOR (e.g. 1.38 MgF2)
	float semiDiameterMm ORRA_WOP_INIT( 14.0f );	// Clear mechanical semi-diameter (mm)
	uint32_t coatingLayers ORRA_WOP_INIT( 0u );		// 0 = uncoated, 1 = single MgF2, 2..7 = multi-layer BBAR
};
static_assert( sizeof( LensElementCoatingGpu ) == 32u, "LensElementCoatingGpu must be exactly 32 bytes" );
static_assert( alignof( LensElementCoatingGpu ) == 16u, "LensElementCoatingGpu must be 16-byte aligned" );

// 2. Scene bright emitter for multi-bounce spectral ghost tracing (32 B exact, alignas(16)).
struct alignas( 16 ) SpectralEmitterGpu {
	WopF2 screenUV ORRA_WOP_INIT( { 0.5f, 0.5f } );		   // Screen UV (may lie outside [0,1] for off-frame!)
	float angularRadiusRad ORRA_WOP_INIT( 0.005f );		   // Angular emitter radius (rad)
	float intensityScale ORRA_WOP_INIT( 1.0f );			   // Scalar intensity multiplier
	WopF3 rgbRadiance ORRA_WOP_INIT( { 1.0f, 1.0f, 1.0f } ); // Linear RGB radiance (16 B, align 16)
};
static_assert( sizeof( SpectralEmitterGpu ) == 32u, "SpectralEmitterGpu must be exactly 32 bytes" );
static_assert( alignof( SpectralEmitterGpu ) == 16u, "SpectralEmitterGpu must be 16-byte aligned" );

// 3. Physically traced 2-bounce polychromatic ghost spot (48 B exact, alignas(16)).
struct alignas( 16 ) SpectralGhostSpotGpu {
	WopF2 screenCenterUV ORRA_WOP_INIT( { 0.5f, 0.5f } );	 // Projected ghost center on sensor UV
	float radiusUV ORRA_WOP_INIT( 0.02f );					 // Defocused ghost disc radius in UV
	float squeezeRatio ORRA_WOP_INIT( 1.0f );				 // Horizontal anamorphic aspect squeeze
	WopF3 rgbRadiance ORRA_WOP_INIT( { 0.0f, 0.0f, 0.0f } ); // Polychromatic ghost RGB radiance (16 B)
	uint32_t bouncePairMask ORRA_WOP_INIT( 0u );			 // Packed (i << 16) | j reflection pair indices
	float pupilClipCos ORRA_WOP_INIT( 1.0f );				 // Cat's-eye barrel pupil clip factor [0..1]
	float veilingGlareContrib ORRA_WOP_INIT( 0.0f );		 // Wide-angle veiling glare contribution
	uint32_t flags ORRA_WOP_INIT( 0u );						 // SpectralGhostFlags bitmask
};
static_assert( sizeof( SpectralGhostSpotGpu ) == 48u, "SpectralGhostSpotGpu must be exactly 48 bytes" );
static_assert( alignof( SpectralGhostSpotGpu ) == 16u, "SpectralGhostSpotGpu must be 16-byte aligned" );

// 4. Uniform block for 2-bounce spectral ghost compute pass (80 B exact, alignas(16)).
struct alignas( 16 ) SpectralGhostTraceUniforms {
	uint32_t elementCount ORRA_WOP_INIT( 0u );
	uint32_t emitterCount ORRA_WOP_INIT( 0u );
	uint32_t maxOutputSpots ORRA_WOP_INIT( 0u );
	uint32_t flags ORRA_WOP_INIT( 0u );

	float heroLambdaRNm ORRA_WOP_INIT( 630.0f );
	float heroLambdaGNm ORRA_WOP_INIT( 532.0f );
	float heroLambdaBNm ORRA_WOP_INIT( 465.0f );
	float focalLengthMm ORRA_WOP_INIT( 50.0f );

	float apertureTStop ORRA_WOP_INIT( 2.0f );
	float sensorWidthMm ORRA_WOP_INIT( 36.0f );
	float sensorHeightMm ORRA_WOP_INIT( 24.0f );
	float anamorphicSqueeze ORRA_WOP_INIT( 1.0f );

	float barrelLengthMm ORRA_WOP_INIT( 55.0f );
	float veilingGlareScale ORRA_WOP_INIT( 0.12f );
	float ghostEnergyGain ORRA_WOP_INIT( 1.0f );
	float bbarHighIndexIor ORRA_WOP_INIT( 2.05f );

	float minGhostRadiance ORRA_WOP_INIT( 1e-6f );
	float minGhostRadiusUv ORRA_WOP_INIT( 0.008f );
	float maxGhostRadiusUv ORRA_WOP_INIT( 0.35f );
	float reserved0 ORRA_WOP_INIT( 0.0f );
};
static_assert( sizeof( SpectralGhostTraceUniforms ) == 80u,
			   "SpectralGhostTraceUniforms must be exactly 80 bytes" );
static_assert( alignof( SpectralGhostTraceUniforms ) == 16u,
			   "SpectralGhostTraceUniforms must be 16-byte aligned" );

// 5. Specialty cinema lens physical parameters (96 B exact, alignas(16)).
struct alignas( 16 ) SpecialtyLensParamsGpu {
	float focalLengthMm ORRA_WOP_INIT( 50.0f );
	float apertureTStop ORRA_WOP_INIT( 2.0f );
	float focusDistM ORRA_WOP_INIT( 3.5f );
	float focusBreathingGain ORRA_WOP_INIT( 0.08f );

	float petzvalCurvatureCoeff ORRA_WOP_INIT( 0.0f );
	float swirlBokehStrength ORRA_WOP_INIT( 0.0f );
	float barrelLengthMm ORRA_WOP_INIT( 55.0f );
	float nominalAnamorphicSqueeze ORRA_WOP_INIT( 1.0f );

	float anamorphicMumpsCoeff ORRA_WOP_INIT( 0.0f );
	float tiltAngleRad ORRA_WOP_INIT( 0.0f );
	float swingAngleRad ORRA_WOP_INIT( 0.0f );
	float splitDiopterSplitPos01 ORRA_WOP_INIT( 0.5f );

	float splitDiopterPowerD ORRA_WOP_INIT( 0.0f );
	float splitDiopterSeamWidth ORRA_WOP_INIT( 0.06f );
	float macroMagnification ORRA_WOP_INIT( 0.0f );
	float polarizerAngleRad ORRA_WOP_INIT( 0.0f );

	float contaminationRain01 ORRA_WOP_INIT( 0.0f );
	float contaminationFog01 ORRA_WOP_INIT( 0.0f );
	float contaminationSmear01 ORRA_WOP_INIT( 0.0f );
	uint32_t lensKind ORRA_WOP_INIT( kSpecialtyStandard );

	float sensorWidthMm ORRA_WOP_INIT( 36.0f );
	float sensorHeightMm ORRA_WOP_INIT( 24.0f );
	float minFocusDistM ORRA_WOP_INIT( 0.45f );
	uint32_t flags ORRA_WOP_INIT( kSpecialtyFlagAll );
};
static_assert( sizeof( SpecialtyLensParamsGpu ) == 96u, "SpecialtyLensParamsGpu must be exactly 96 bytes" );
static_assert( alignof( SpecialtyLensParamsGpu ) == 16u, "SpecialtyLensParamsGpu must be 16-byte aligned" );

// 6. Per-sample specialty lens evaluation query (32 B exact, alignas(16)).
struct alignas( 16 ) SpecialtyOpticsQueryGpu {
	WopF2 uv ORRA_WOP_INIT( { 0.5f, 0.5f } );
	float sceneDepthM ORRA_WOP_INIT( 3.5f );
	float incidentPolAngleRad ORRA_WOP_INIT( 0.0f );

	float incidentDoP ORRA_WOP_INIT( 0.0f );
	float unpolarizedRadiance ORRA_WOP_INIT( 1.0f );
	float polarizedGlareRadiance ORRA_WOP_INIT( 0.0f );
	uint32_t flags ORRA_WOP_INIT( 0u );
};
static_assert( sizeof( SpecialtyOpticsQueryGpu ) == 32u, "SpecialtyOpticsQueryGpu must be exactly 32 bytes" );
static_assert( alignof( SpecialtyOpticsQueryGpu ) == 16u, "SpecialtyOpticsQueryGpu must be 16-byte aligned" );

// 7. Per-sample specialty lens evaluation output (48 B exact, alignas(16)).
struct alignas( 16 ) SpecialtyOpticsSampleGpu {
	float effectiveFocusDistM ORRA_WOP_INIT( 3.5f );
	float signedCocMm ORRA_WOP_INIT( 0.0f );
	float localAnamorphicSqueeze ORRA_WOP_INIT( 1.0f );
	float effectiveFocalLengthMm ORRA_WOP_INIT( 50.0f );

	float catsEyeTransmission01 ORRA_WOP_INIT( 1.0f );
	float swirlBokehAngleRad ORRA_WOP_INIT( 0.0f );
	float effectiveTStop ORRA_WOP_INIT( 2.0f );
	float macroTransmissionScale ORRA_WOP_INIT( 1.0f );

	float polarizerTransmittance ORRA_WOP_INIT( 1.0f );
	float filteredRadiance ORRA_WOP_INIT( 1.0f );
	float contaminationBlurRadiusPx ORRA_WOP_INIT( 0.0f );
	float splitDiopterSeamBlur01 ORRA_WOP_INIT( 0.0f );
};
static_assert( sizeof( SpecialtyOpticsSampleGpu ) == 48u, "SpecialtyOpticsSampleGpu must be exactly 48 bytes" );
static_assert( alignof( SpecialtyOpticsSampleGpu ) == 16u, "SpecialtyOpticsSampleGpu must be 16-byte aligned" );

// 8. Dispatch metadata & contamination scales for specialty optics pass (32 B exact, alignas(16)).
struct alignas( 16 ) SpecialtyOpticsDispatchUniforms {
	uint32_t sampleCount ORRA_WOP_INIT( 0u );
	uint32_t viewportWidth ORRA_WOP_INIT( 256u );
	uint32_t viewportHeight ORRA_WOP_INIT( 144u );
	uint32_t flags ORRA_WOP_INIT( 0u );

	float contaminationRainScale ORRA_WOP_INIT( 1.0f );
	float contaminationFogScale ORRA_WOP_INIT( 1.65f );
	float contaminationSmearScale ORRA_WOP_INIT( 1.35f );
	float reserved0 ORRA_WOP_INIT( 0.0f );
};
static_assert( sizeof( SpecialtyOpticsDispatchUniforms ) == 32u,
			   "SpecialtyOpticsDispatchUniforms must be exactly 32 bytes" );
static_assert( alignof( SpecialtyOpticsDispatchUniforms ) == 16u,
			   "SpecialtyOpticsDispatchUniforms must be 16-byte aligned" );

// 9. Physical rolling-shutter flash / lightning strobe event (32 B exact, alignas(16)).
struct alignas( 16 ) RollingShutterFlashGpu {
	float startTimeSec ORRA_WOP_INIT( 0.0f );
	float durationSec ORRA_WOP_INIT( 0.001f );
	float peakRadiance ORRA_WOP_INIT( 0.0f );
	uint32_t flags ORRA_WOP_INIT( kFlashFlagActive );
	WopF3 flashColorRgb ORRA_WOP_INIT( { 1.0f, 1.0f, 1.0f } ); // 16 B, align 16
};
static_assert( sizeof( RollingShutterFlashGpu ) == 32u, "RollingShutterFlashGpu must be exactly 32 bytes" );
static_assert( alignof( RollingShutterFlashGpu ) == 16u, "RollingShutterFlashGpu must be 16-byte aligned" );

// 10. Analog darkroom photochemistry, rolling shutter & digital sensor uniforms (160 B exact, alignas(16)).
struct alignas( 16 ) DarkroomPhotochemUniforms {
	uint32_t gaugeKind ORRA_WOP_INIT( kGauge35mm4Perf );
	uint32_t printStock ORRA_WOP_INIT( kPrintKodak2383 );
	float shutterAngleDeg ORRA_WOP_INIT( 180.0f );
	float readoutTimeMs ORRA_WOP_INIT( 16.0f );

	float frameDurationMs ORRA_WOP_INIT( 41.6667f );
	float halationIntensity ORRA_WOP_INIT( 0.38f );
	float halationRadiusPx ORRA_WOP_INIT( 6.0f );
	float remjetPresent01 ORRA_WOP_INIT( 0.0f );

	float bleachBypass01 ORRA_WOP_INIT( 0.0f );
	float pushPullStops ORRA_WOP_INIT( 0.0f );
	float crossProcess01 ORRA_WOP_INIT( 0.0f );
	float preFlashLift ORRA_WOP_INIT( 0.0f );

	float gateWeaveAmpPx ORRA_WOP_INIT( 0.0f );
	float fpnNoiseStd ORRA_WOP_INIT( 0.0f );
	float dualIsoGainJump ORRA_WOP_INIT( 4.0f );
	float irContamStrength ORRA_WOP_INIT( 0.0f );

	float timeSec ORRA_WOP_INIT( 0.0f );
	uint32_t frameIndex ORRA_WOP_INIT( 0u );
	WopU2 viewportDims ORRA_WOP_INIT( { 256u, 144u } ); // Offset 72 (8-byte aligned), size 8

	uint32_t flags ORRA_WOP_INIT( kDarkroomFlagAll );
	uint32_t flashCount ORRA_WOP_INIT( 0u );
	float cameraPanVelPxPerSec ORRA_WOP_INIT( 0.0f );
	float cameraTiltVelPxPerSec ORRA_WOP_INIT( 0.0f );

	float baseGrainSigma ORRA_WOP_INIT( 0.018f );
	float grainMidtonePivot ORRA_WOP_INIT( 0.35f );
	float grainChromaMix ORRA_WOP_INIT( 0.35f );
	float remjetSuppressionFactor ORRA_WOP_INIT( 0.96f );

	float bleachContrastGain ORRA_WOP_INIT( 0.65f );
	float bleachDesatGain ORRA_WOP_INIT( 0.72f );
	float pushContrastPerStop ORRA_WOP_INIT( 0.18f );
	float pushGrainPerStop ORRA_WOP_INIT( 0.32f );

	float halationThreshold ORRA_WOP_INIT( 0.95f );
	float halationRedWeight ORRA_WOP_INIT( 1.0f );
	float halationGreenWeight ORRA_WOP_INIT( 0.22f );
	float irLeakRedWeight ORRA_WOP_INIT( 0.85f );

	float irLeakBlueWeight ORRA_WOP_INIT( 0.55f );
	float sensorIsoRatio ORRA_WOP_INIT( 1.0f );
	float sensorDualIsoThreshold ORRA_WOP_INIT( 0.06f );
	float exposureGain ORRA_WOP_INIT( 1.0f );
};
static_assert( sizeof( DarkroomPhotochemUniforms ) == 160u,
			   "DarkroomPhotochemUniforms must be exactly 160 bytes" );
static_assert( alignof( DarkroomPhotochemUniforms ) == 16u,
			   "DarkroomPhotochemUniforms must be 16-byte aligned" );

// ----------------------------------------------------------------------------
// Portable Math & Deterministic Hashing Helpers (CPU <-> Metal 3.1 Parity)
// ----------------------------------------------------------------------------

namespace wop_detail {

inline WopF2 makeF2( float x, float y ) {
#ifdef __METAL_VERSION__
	return float2( x, y );
#else
	return simd_make_float2( x, y );
#endif
}

inline WopF3 makeF3( float x, float y, float z ) {
#ifdef __METAL_VERSION__
	return float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

inline WopF4 makeF4( float x, float y, float z, float w ) {
#ifdef __METAL_VERSION__
	return float4( x, y, z, w );
#else
	return simd_make_float4( x, y, z, w );
#endif
}

inline float wMin( float a, float b ) {
	return a < b ? a : b;
}

inline float wMax( float a, float b ) {
	return a > b ? a : b;
}

inline uint32_t wMaxU( uint32_t a, uint32_t b ) {
	return a > b ? a : b;
}

inline uint32_t wMinU( uint32_t a, uint32_t b ) {
	return a < b ? a : b;
}

inline float wClamp( float x, float lo, float hi ) {
	return wMin( wMax( x, lo ), hi );
}

inline float wSat( float x ) {
	return wClamp( x, 0.0f, 1.0f );
}

inline float wMix( float a, float b, float t ) {
	return a + ( b - a ) * t;
}

inline WopF3 wMix3( WopF3 a, WopF3 b, float t ) {
	return makeF3( wMix( a.x, b.x, t ), wMix( a.y, b.y, t ), wMix( a.z, b.z, t ) );
}

inline WopF3 wMax3( WopF3 a, WopF3 b ) {
	return makeF3( wMax( a.x, b.x ), wMax( a.y, b.y ), wMax( a.z, b.z ) );
}

inline float wAbs( float x ) {
#ifdef __METAL_VERSION__
	return fabs( x );
#else
	return std::fabs( x );
#endif
}

inline float wSqrt( float x ) {
	const float s = wMax( x, 0.0f );
#ifdef __METAL_VERSION__
	return sqrt( s );
#else
	return std::sqrt( s );
#endif
}

inline float wSin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

inline float wCos( float x ) {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

inline float wTan( float x ) {
#ifdef __METAL_VERSION__
	return tan( x );
#else
	return std::tan( x );
#endif
}

inline float wAcos( float x ) {
	const float c = wClamp( x, -1.0f, 1.0f );
#ifdef __METAL_VERSION__
	return acos( c );
#else
	return std::acos( c );
#endif
}

inline float wAtan2( float y, float x ) {
#ifdef __METAL_VERSION__
	return atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

inline float wExp( float x ) {
	const float c = wClamp( x, -60.0f, 60.0f );
#ifdef __METAL_VERSION__
	return exp( c );
#else
	return std::exp( c );
#endif
}

inline float wPowPos( float base, float exponent ) {
	const float b = wMax( base, 1e-7f );
#ifdef __METAL_VERSION__
	return pow( b, exponent );
#else
	return std::pow( b, exponent );
#endif
}

inline float wFloor( float x ) {
#ifdef __METAL_VERSION__
	return floor( x );
#else
	return std::floor( x );
#endif
}

inline float wSmoothstep( float e0, float e1, float x ) {
	const float span = e1 - e0;
	if ( wAbs( span ) < 1e-7f ) {
		return x >= e1 ? 1.0f : 0.0f;
	}
	const float t = wSat( ( x - e0 ) / span );
	return t * t * ( 3.0f - 2.0f * t );
}

inline float wLumaRec709( WopF3 c ) {
	return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z;
}

inline uint32_t pcgHash( uint32_t v ) {
	uint32_t state = v * 747796405u + 2891336453u;
	uint32_t word = ( ( state >> ( ( state >> 28u ) + 4u ) ) ^ state ) * 277803737u;
	return ( word >> 22u ) ^ word;
}

inline float hash01( uint32_t seed ) {
	return static_cast<float>( pcgHash( seed ) & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f );
}

// Zero-mean, unit-variance approximate Gaussian via 3-sample Irwin-Hall sum (variance = 3 * 1/12 = 1/4 -> *2).
inline float hashGaussianUnit( uint32_t s0, uint32_t s1, uint32_t s2 ) {
	const float u0 = hash01( s0 );
	const float u1 = hash01( s1 );
	const float u2 = hash01( s2 );
	return ( ( u0 + u1 + u2 ) - 1.5f ) * 2.0f;
}

inline WopF3 dyeCloudNoise3( uint32_t x, uint32_t y, uint32_t frameIdx, float chromaMix ) {
	const uint32_t base = pcgHash( x * 1973u ^ y * 9277u ^ ( frameIdx * 26699u + 911u ) );
	const float nR = hashGaussianUnit( base + 11u, base + 23u, base + 37u );
	const float nG = hashGaussianUnit( base + 53u, base + 71u, base + 89u );
	const float nB = hashGaussianUnit( base + 101u, base + 127u, base + 149u );
	const float mono = ( nR + nG + nB ) * 0.57735027f; // 1 / sqrt(3) preserves unit variance!
	const float cm = wSat( chromaMix );
	// Variance-preserving interpolation: sqrt(a^2 + b^2) normalized.
	const float wMono = wSqrt( wMax( 1.0f - cm * cm, 0.0f ) );
	return makeF3( wMono * mono + cm * nR, wMono * mono + cm * nG, wMono * mono + cm * nB );
}

inline WopF3 staticPrnuNoise3( uint32_t x, uint32_t y ) {
	const uint32_t base = pcgHash( x * 3571u ^ y * 7919u ^ 0x5A17C3u );
	const float nR = hashGaussianUnit( base + 3u, base + 7u, base + 13u );
	const float nG = hashGaussianUnit( base + 19u, base + 29u, base + 41u );
	const float nB = hashGaussianUnit( base + 47u, base + 61u, base + 73u );
	return makeF3( nR, nG, nB );
}

inline float layerCosineSnell( float sin2Inc, float layerIor ) {
	const float n = wMax( layerIor, 1.0001f );
	const float sin2T = sin2Inc / ( n * n );
	if ( sin2T >= 0.999999f ) {
		return 0.001f;
	}
	return wSqrt( 1.0f - sin2T );
}

inline void abelesAccumulateLayer( ORRA_WOP_THREAD float& m00, ORRA_WOP_THREAD float& m01,
								   ORRA_WOP_THREAD float& m10, ORRA_WOP_THREAD float& m11, float layerIor,
								   float optThickNm, float lambdaNm, float sin2Inc, bool isPPol ) {
	const float ck = layerCosineSnell( sin2Inc, layerIor );
	const float delta = ( kWopTwoPi / wMax( lambdaNm, 100.0f ) ) * optThickNm * ck;
	const float cd = wCos( delta );
	const float sd = wSin( delta );
	const float eta = isPPol ? ( layerIor / wMax( ck, 0.001f ) ) : ( layerIor * ck );
	const float a = m00;
	const float b = m01;
	const float c = m10;
	const float d = m11;
	const float f = sd / wMax( eta, 1e-5f );
	const float g = sd * eta;
	m00 = a * cd - b * g;
	m01 = a * f + b * cd;
	m10 = c * cd + d * g;
	m11 = d * cd - c * f;
}

inline float abelesEvalPolReflectance( float m00, float m01, float m10, float m11, float n0, float c0,
									   float ns, float cs, bool isPPol ) {
	const float eta0 = isPPol ? ( n0 / wMax( c0, 0.001f ) ) : ( n0 * c0 );
	const float etas = isPPol ? ( ns / wMax( cs, 0.001f ) ) : ( ns * cs );
	const float nRe = eta0 * m00 - etas * m11;
	const float nIm = eta0 * etas * m01 - m10;
	const float dRe = eta0 * m00 + etas * m11;
	const float dIm = eta0 * etas * m01 + m10;
	const float denom = wMax( dRe * dRe + dIm * dIm, 1e-12f );
	return wSat( ( nRe * nRe + nIm * nIm ) / denom );
}

} // namespace wop_detail

// ----------------------------------------------------------------------------
// 1. Cauchy Dispersion & Abeles Transfer-Matrix Thin-Film AR Coating Reflectance
// ----------------------------------------------------------------------------

// Exact 2-term Cauchy dispersion calibrated to Fraunhofer (n_d, V_d) at wavelength lambdaNm.
inline float evalCauchySubstrateIor( float iorDLine, float abbeNumber, float lambdaNm ) {
	if ( iorDLine <= 1.0005f || abbeNumber <= 1.0f ) {
		return wop_detail::wMax( iorDLine, 1.0f );
	}
	const float lamUm = wop_detail::wClamp( lambdaNm, 300.0f, 1800.0f ) * 0.001f;
	const float fUm = kWopLambdaF_Nm * 0.001f;
	const float dUm = kWopLambdaD_Nm * 0.001f;
	const float cUm = kWopLambdaC_Nm * 0.001f;
	const float invF2 = 1.0f / ( fUm * fUm );
	const float invD2 = 1.0f / ( dUm * dUm );
	const float invC2 = 1.0f / ( cUm * cUm );
	const float bCoeff = ( iorDLine - 1.0f ) / ( wop_detail::wMax( abbeNumber, 10.0f ) * ( invF2 - invC2 ) );
	const float aCoeff = iorDLine - bCoeff * invD2;
	return wop_detail::wMax( aCoeff + bCoeff / ( lamUm * lamUm ), 1.0001f );
}

// Exact 2x2 Abeles Characteristic Transfer-Matrix reflectance R(lambda, theta) averaged over s & p pol.
//   coatingLayers == 0: uncoated Fresnel glass reflectance (~4.2% on BK7)
//   coatingLayers == 1: single-layer quarter-wave AR (e.g. MgF2 n=1.38 -> ~1.3% green, magenta tint)
//   coatingLayers == 2: 2-layer V-coat matched impedance
//   coatingLayers >= 3: Quarter-Half-Quarter broadband multi-layer AR (BBAR -> <0.35% across R/G/B!)
inline float evalThinFilmArReflectance( float lambdaNm, float cosThetaI, float substrateIor,
										float coatingThicknessNm, float coatingIor, uint32_t coatingLayers,
										float bbarHighIndexIor ) {
	const float n0 = 1.0f;
	const float ns = wop_detail::wMax( substrateIor, 1.0001f );
	const float c0 = wop_detail::wClamp( cosThetaI, 0.01f, 1.0f );
	const float sin2_0 = wop_detail::wMax( 0.0f, 1.0f - c0 * c0 );
	const float cs = wop_detail::layerCosineSnell( sin2_0, ns );

	if ( coatingLayers == 0u || coatingThicknessNm <= 1e-4f || coatingIor <= 1.0005f ) {
		const float rs = ( n0 * c0 - ns * cs ) / wop_detail::wMax( n0 * c0 + ns * cs, 1e-7f );
		const float rp = ( ns * c0 - n0 * cs ) / wop_detail::wMax( ns * c0 + n0 * cs, 1e-7f );
		return wop_detail::wSat( 0.5f * ( rs * rs + rp * rp ) );
	}

	const float nL = wop_detail::wMax( coatingIor, 1.05f );
	const float qwOptThickNm = nL * coatingThicknessNm;
	const float nH = wop_detail::wMax( bbarHighIndexIor, nL + 0.25f );
	const float nM = wop_detail::wClamp( nL * wop_detail::wSqrt( ns ), nL + 0.08f, nH - 0.08f );
	const float nBuf = wop_detail::wSqrt( nM * ns );

	float rTotal = 0.0f;
	for ( uint32_t pol = 0u; pol < 2u; ++pol ) {
		const bool isPPol = ( pol == 1u );
		float m00 = 1.0f;
		float m01 = 0.0f;
		float m10 = 0.0f;
		float m11 = 1.0f;

		if ( coatingLayers == 1u ) {
			wop_detail::abelesAccumulateLayer( m00, m01, m10, m11, nL, qwOptThickNm, lambdaNm, sin2_0, isPPol );
		} else if ( coatingLayers == 2u ) {
			const float n2 = wop_detail::wMin( nL * wop_detail::wSqrt( ns ), nH );
			wop_detail::abelesAccumulateLayer( m00, m01, m10, m11, nL, qwOptThickNm, lambdaNm, sin2_0, isPPol );
			wop_detail::abelesAccumulateLayer( m00, m01, m10, m11, n2, qwOptThickNm, lambdaNm, sin2_0, isPPol );
		} else {
			// Quarter-Half-Quarter broadband AR core (outer nL lambda/4, middle nH lambda/2, inner nM lambda/4).
			wop_detail::abelesAccumulateLayer( m00, m01, m10, m11, nL, qwOptThickNm, lambdaNm, sin2_0, isPPol );
			wop_detail::abelesAccumulateLayer( m00, m01, m10, m11, nH, 2.0f * qwOptThickNm, lambdaNm, sin2_0,
											   isPPol );
			wop_detail::abelesAccumulateLayer( m00, m01, m10, m11, nM, qwOptThickNm, lambdaNm, sin2_0, isPPol );
			if ( coatingLayers >= 4u ) {
				// Half-wave impedance-matched buffer layer stabilizing oblique/wide-band response.
				wop_detail::abelesAccumulateLayer( m00, m01, m10, m11, nBuf, 2.0f * qwOptThickNm, lambdaNm,
												   sin2_0, isPPol );
			}
		}

		rTotal += wop_detail::abelesEvalPolReflectance( m00, m01, m10, m11, n0, c0, ns, cs, isPPol );
	}
	return wop_detail::wSat( 0.5f * rTotal );
}

// ----------------------------------------------------------------------------
// 2. Multi-Bounce Paraxial 2-Bounce Spectral Ghost & Veiling Glare Tracer
// ----------------------------------------------------------------------------

inline uint32_t ghostPairCountForElements( uint32_t elementCount ) {
	if ( elementCount < 2u ) {
		return 0u;
	}
	return ( elementCount * ( elementCount - 1u ) ) / 2u;
}

inline void decodeGhostBouncePair( uint32_t pairIdx, ORRA_WOP_THREAD uint32_t& outI,
								   ORRA_WOP_THREAD uint32_t& outJ ) {
	uint32_t i = static_cast<uint32_t>(
		wop_detail::wFloor( 0.5f * ( 1.0f + wop_detail::wSqrt( 1.0f + 8.0f * static_cast<float>( pairIdx ) ) ) ) );
	if ( i < 1u ) {
		i = 1u;
	}
	while ( ( i * ( i - 1u ) ) / 2u > pairIdx ) {
		--i;
	}
	while ( ( ( i + 1u ) * i ) / 2u <= pairIdx ) {
		++i;
	}
	outI = i;
	outJ = pairIdx - ( i * ( i - 1u ) ) / 2u;
}

namespace wop_detail {

inline float surfaceCurvatureInvR( float radiusMm ) {
	const float absR = wAbs( radiusMm );
	if ( absR < 1e-3f || absR >= 1e6f ) {
		return 0.0f;
	}
	return 1.0f / radiusMm;
}

inline void refractForward( float y, ORRA_WOP_THREAD float& dy, float nIn, float nOut, float invR ) {
	dy = ( nIn * dy - ( nOut - nIn ) * ( y * invR ) ) / wMax( nOut, 1.0f );
}

inline void refractBackward( float y, ORRA_WOP_THREAD float& dy, float nIn, float nOut, float invR ) {
	dy = ( nIn * dy + ( nOut - nIn ) * ( y * invR ) ) / wMax( nOut, 1.0f );
}

// Traces a 0-bounce paraxial ray through surfaces [0..N-1] and returns (yAtLastSurface, dyAfterLastSurface).
inline void traceDirectRayToLastSurface( ORRA_WOP_DEV LensElementCoatingGpu* elems, uint32_t count,
										 float lambdaNm, float y0, float dy0, ORRA_WOP_THREAD float& outY,
										 ORRA_WOP_THREAD float& outDy ) {
	float y = y0;
	float dy = dy0;
	float nCurr = 1.0f;
	for ( uint32_t k = 0u; k < count; ++k ) {
		const LensElementCoatingGpu e = elems[k];
		const float nNext = evalCauchySubstrateIor( e.iorDLine, e.abbeNumber, lambdaNm );
		const float invR = surfaceCurvatureInvR( e.curvatureRadiusMm );
		refractForward( y, dy, nCurr, nNext, invR );
		nCurr = nNext;
		if ( k + 1u < count ) {
			y += dy * wMax( e.thicknessMm, 0.0f );
		}
	}
	outY = y;
	outDy = dy;
}

// Traces a 2-bounce paraxial ray: forward 0..surfI -> reflect at surfI -> backward to surfJ ->
// reflect at surfJ -> forward to count-1 -> propagate zSensor to sensor plane.
inline void trace2BounceRayToSensor( ORRA_WOP_DEV LensElementCoatingGpu* elems, uint32_t count, uint32_t surfI,
									 uint32_t surfJ, float lambdaNm, float zSensorMm, float y0, float dy0,
									 ORRA_WOP_THREAD float& outYSensor, ORRA_WOP_THREAD float& outCosI,
									 ORRA_WOP_THREAD float& outCosJ, ORRA_WOP_THREAD float& outMaxClipRatio ) {
	float y = y0;
	float dy = dy0;
	float nCurr = 1.0f;
	float maxClip = 0.0f;
	outCosI = 1.0f;
	outCosJ = 1.0f;

	// Leg 1: Forward 0 -> surfI - 1 (refract), then arrive at surfI and reflect RIGHT -> LEFT.
	for ( uint32_t k = 0u; k < surfI; ++k ) {
		const LensElementCoatingGpu e = elems[k];
		const float clip = wAbs( y ) / wMax( e.semiDiameterMm, 0.5f );
		maxClip = wMax( maxClip, clip );
		const float nNext = evalCauchySubstrateIor( e.iorDLine, e.abbeNumber, lambdaNm );
		refractForward( y, dy, nCurr, nNext, surfaceCurvatureInvR( e.curvatureRadiusMm ) );
		nCurr = nNext;
		y += dy * wMax( e.thicknessMm, 0.0f );
	}
	{
		const LensElementCoatingGpu eI = elems[surfI];
		maxClip = wMax( maxClip, wAbs( y ) / wMax( eI.semiDiameterMm, 0.5f ) );
		const float invRI = surfaceCurvatureInvR( eI.curvatureRadiusMm );
		const float thetaI = dy + y * invRI;
		outCosI = 1.0f / wSqrt( 1.0f + thetaI * thetaI );
		// Reflect RIGHT -> LEFT inside medium nCurr.
		dy = dy + 2.0f * y * invRI;
	}

	// Leg 2: Backward surfI -> surfJ.
	for ( uint32_t step = surfI; step > surfJ; --step ) {
		const uint32_t prevIdx = step - 1u;
		const LensElementCoatingGpu ePrev = elems[prevIdx];
		y += dy * wMax( ePrev.thicknessMm, 0.0f );
		maxClip = wMax( maxClip, wAbs( y ) / wMax( ePrev.semiDiameterMm, 0.5f ) );

		if ( prevIdx > surfJ ) {
			const float nLeft = ( prevIdx == 0u )
									? 1.0f
									: evalCauchySubstrateIor( elems[prevIdx - 1u].iorDLine,
															  elems[prevIdx - 1u].abbeNumber, lambdaNm );
			refractBackward( y, dy, nCurr, nLeft, surfaceCurvatureInvR( ePrev.curvatureRadiusMm ) );
			nCurr = nLeft;
		} else {
			// Reflect LEFT -> RIGHT at surfJ inside medium nCurr.
			const float invRJ = surfaceCurvatureInvR( ePrev.curvatureRadiusMm );
			const float thetaJ = dy - y * invRJ;
			outCosJ = 1.0f / wSqrt( 1.0f + thetaJ * thetaJ );
			dy = dy - 2.0f * y * invRJ;
		}
	}

	// Leg 3: Forward surfJ -> count - 1 -> sensor.
	for ( uint32_t k = surfJ; k < count; ++k ) {
		const LensElementCoatingGpu e = elems[k];
		if ( k > surfJ ) {
			maxClip = wMax( maxClip, wAbs( y ) / wMax( e.semiDiameterMm, 0.5f ) );
			const float nNext = evalCauchySubstrateIor( e.iorDLine, e.abbeNumber, lambdaNm );
			refractForward( y, dy, nCurr, nNext, surfaceCurvatureInvR( e.curvatureRadiusMm ) );
			nCurr = nNext;
		}
		if ( k + 1u < count ) {
			y += dy * wMax( e.thicknessMm, 0.0f );
		}
	}

	outYSensor = y + dy * zSensorMm;
	outMaxClipRatio = maxClip;
}

inline float effectiveSurfaceSubstrateIor( ORRA_WOP_DEV LensElementCoatingGpu* elems, uint32_t idx,
										   float lambdaNm ) {
	const float nAfter = evalCauchySubstrateIor( elems[idx].iorDLine, elems[idx].abbeNumber, lambdaNm );
	const float nBefore = ( idx == 0u )
							  ? 1.0f
							  : evalCauchySubstrateIor( elems[idx - 1u].iorDLine, elems[idx - 1u].abbeNumber,
														lambdaNm );
	const float hi = wMax( nBefore, nAfter );
	const float lo = wMin( nBefore, nAfter );
	if ( hi - lo > 1e-3f ) {
		return wMax( hi / wMax( lo, 1.0f ), 1.0001f );
	}
	return wMax( nAfter, 1.0001f );
}

} // namespace wop_detail

// Evaluates a single (emitter, bounce pair (i, j)) polychromatic spectral ghost spot.
inline SpectralGhostSpotGpu evalSpectralGhostSpot( ORRA_WOP_DEV LensElementCoatingGpu* elems,
												   uint32_t elementCount,
												   const ORRA_WOP_THREAD SpectralEmitterGpu& emitter,
												   uint32_t surfI, uint32_t surfJ,
												   const ORRA_WOP_THREAD SpectralGhostTraceUniforms& u ) {
	SpectralGhostSpotGpu spot{};
	spot.screenCenterUV = wop_detail::makeF2( 0.5f, 0.5f );
	spot.radiusUV = u.minGhostRadiusUv;
	spot.squeezeRatio = wop_detail::wMax( u.anamorphicSqueeze, 0.5f );
	spot.rgbRadiance = wop_detail::makeF3( 0.0f, 0.0f, 0.0f );
	spot.bouncePairMask = ( ( surfI & 0xFFFFu ) << 16u ) | ( surfJ & 0xFFFFu );
	spot.pupilClipCos = 0.0f;
	spot.veilingGlareContrib = 0.0f;
	spot.flags = kGhostFlagNone;

	if ( elementCount < 2u || surfI >= elementCount || surfJ >= surfI ) {
		return spot;
	}

	// Find exact paraxial back focal distance & direct image height at green hero wavelength.
	float yMargDirect = 0.0f;
	float dyMargDirect = 0.0f;
	wop_detail::traceDirectRayToLastSurface( elems, elementCount, u.heroLambdaGNm, 1.0f, 0.0f, yMargDirect,
											 dyMargDirect );
	float zSensorMm = wop_detail::wMax( elems[elementCount - 1u].thicknessMm, u.focalLengthMm * 0.5f );
	if ( wop_detail::wAbs( dyMargDirect ) > 1e-4f ) {
		const float candZ = -yMargDirect / dyMargDirect;
		if ( candZ > 1.0f && candZ < 600.0f ) {
			zSensorMm = candZ;
		}
	}

	float yChiefDirect = 0.0f;
	float dyChiefDirect = 0.0f;
	wop_detail::traceDirectRayToLastSurface( elems, elementCount, u.heroLambdaGNm, 0.0f, 1.0f, yChiefDirect,
											 dyChiefDirect );
	float hDirect = yChiefDirect + dyChiefDirect * zSensorMm;
	if ( wop_detail::wAbs( hDirect ) < 1.0f ) {
		hDirect = wop_detail::wMax( u.focalLengthMm, 1.0f );
	}

	const WopF2 relUv = wop_detail::makeF2( emitter.screenUV.x - 0.5f, emitter.screenUV.y - 0.5f );
	const float fieldMmX = relUv.x * wop_detail::wMax( u.sensorWidthMm, 1.0f );
	const float fieldMmY = relUv.y * wop_detail::wMax( u.sensorHeightMm, 1.0f );
	const float fieldMm = wop_detail::wSqrt( fieldMmX * fieldMmX + fieldMmY * fieldMmY );
	const float fieldSlope = fieldMm / wop_detail::wMax( wop_detail::wAbs( hDirect ), 1.0f );
	const float entrancePupilRadiusMm =
		wop_detail::wMax( u.focalLengthMm / ( 2.0f * wop_detail::wMax( u.apertureTStop, 0.5f ) ), 0.5f );

	const float lambdas[3] = { u.heroLambdaRNm, u.heroLambdaGNm, u.heroLambdaBNm };
	const float emitRgb[3] = { emitter.rgbRadiance.x, emitter.rgbRadiance.y, emitter.rgbRadiance.z };

	float outRgb[3] = { 0.0f, 0.0f, 0.0f };
	float mChiefGreen = 0.0f;
	float radiusUvGreen = u.minGhostRadiusUv;
	float clipGreen = 1.0f;
	float totalReflSum = 0.0f;

	const LensElementCoatingGpu eI = elems[surfI];
	const LensElementCoatingGpu eJ = elems[surfJ];

	for ( uint32_t c = 0u; c < 3u; ++c ) {
		const float lam = lambdas[c];
		// Trace unit-slope chief ray for exact magnification mChief = yGhost / hDirect.
		float yChiefUnit = 0.0f;
		float cosUnitI = 1.0f;
		float cosUnitJ = 1.0f;
		float clipUnit = 0.0f;
		wop_detail::trace2BounceRayToSensor( elems, elementCount, surfI, surfJ, lam, zSensorMm, 0.0f, 1.0f,
											 yChiefUnit, cosUnitI, cosUnitJ, clipUnit );
		(void)cosUnitI;
		(void)cosUnitJ;
		(void)clipUnit;
		const float mChief = wop_detail::wClamp( yChiefUnit / hDirect, -3.5f, 3.5f );

		// Trace actual field ray for physical incidence cosines & barrel cat's-eye clipping.
		float yFieldGhost = 0.0f;
		float cosFieldI = 1.0f;
		float cosFieldJ = 1.0f;
		float maxClipRatio = 0.0f;
		wop_detail::trace2BounceRayToSensor( elems, elementCount, surfI, surfJ, lam, zSensorMm, 0.0f,
											 fieldSlope, yFieldGhost, cosFieldI, cosFieldJ, maxClipRatio );
		(void)yFieldGhost;

		// Trace marginal ray for defocused aperture disc radius on sensor.
		float yMargGhost = 0.0f;
		float cosMargI = 1.0f;
		float cosMargJ = 1.0f;
		float clipMarg = 0.0f;
		wop_detail::trace2BounceRayToSensor( elems, elementCount, surfI, surfJ, lam, zSensorMm,
											 entrancePupilRadiusMm, 0.0f, yMargGhost, cosMargI, cosMargJ,
											 clipMarg );
		(void)cosMargI;
		(void)cosMargJ;
		(void)clipMarg;

		const float nSubI = wop_detail::effectiveSurfaceSubstrateIor( elems, surfI, lam );
		const float nSubJ = wop_detail::effectiveSurfaceSubstrateIor( elems, surfJ, lam );
		const float reflI = evalThinFilmArReflectance( lam, cosFieldI, nSubI, eI.coatingThicknessNm,
													   eI.coatingIor, eI.coatingLayers, u.bbarHighIndexIor );
		const float reflJ = evalThinFilmArReflectance( lam, cosFieldJ, nSubJ, eJ.coatingThicknessNm,
													   eJ.coatingIor, eJ.coatingLayers, u.bbarHighIndexIor );
		totalReflSum += reflI + reflJ;

		// Mechanical barrel & semi-diameter pupil clipping.
		const float barrelFieldRatio =
			( u.barrelLengthMm * fieldSlope ) / wop_detail::wMax( 2.0f * entrancePupilRadiusMm, 1.0f );
		const float combinedClip = wop_detail::wMax( maxClipRatio, barrelFieldRatio * 0.65f );
		const float pupilClip = wop_detail::wSat( 1.0f - wop_detail::wMax( combinedClip - 0.85f, 0.0f ) / 0.85f );

		const float spotRadiusMm =
			wop_detail::wAbs( yMargGhost ) + u.focalLengthMm * wop_detail::wMax( emitter.angularRadiusRad, 0.0f );
		const float rUv = wop_detail::wClamp( spotRadiusMm / wop_detail::wMax( u.sensorWidthMm, 1.0f ),
											  u.minGhostRadiusUv, u.maxGhostRadiusUv );
		const float areaDilution = ( u.minGhostRadiusUv * u.minGhostRadiusUv ) / wop_detail::wMax( rUv * rUv, 1e-6f );

		const float ghostFlux = wop_detail::wMax( emitRgb[c], 0.0f ) * wop_detail::wMax( emitter.intensityScale, 0.0f ) *
								reflI * reflJ * u.ghostEnergyGain * pupilClip *
								( 0.25f + 0.75f * wop_detail::wSat( areaDilution ) );
		outRgb[c] = ghostFlux;

		if ( c == 1u ) {
			mChiefGreen = mChief;
			radiusUvGreen = rUv;
			clipGreen = pupilClip;
		}
	}

	spot.screenCenterUV = wop_detail::makeF2( 0.5f + mChiefGreen * relUv.x, 0.5f + mChiefGreen * relUv.y );
	spot.radiusUV = radiusUvGreen;
	spot.squeezeRatio = wop_detail::wMax( u.anamorphicSqueeze, 0.5f );
	spot.rgbRadiance = wop_detail::makeF3( outRgb[0], outRgb[1], outRgb[2] );
	spot.pupilClipCos = clipGreen;

	const float emitLuma = wop_detail::wLumaRec709( emitter.rgbRadiance );
	const float avgRefl = totalReflSum * ( 1.0f / 6.0f );
	spot.veilingGlareContrib =
		wop_detail::wMax( emitLuma, 0.0f ) * wop_detail::wMax( emitter.intensityScale, 0.0f ) * avgRefl *
		u.veilingGlareScale;

	uint32_t flags = kGhostFlagNone;
	const float maxChan = wop_detail::wMax( outRgb[0], wop_detail::wMax( outRgb[1], outRgb[2] ) );
	if ( maxChan >= u.minGhostRadiance && clipGreen > 1e-4f ) {
		flags |= kGhostFlagActive;
	}
	if ( emitter.screenUV.x < 0.0f || emitter.screenUV.x > 1.0f || emitter.screenUV.y < 0.0f ||
		 emitter.screenUV.y > 1.0f ) {
		flags |= kGhostFlagOffFrameEmitter;
	}
	if ( clipGreen < 0.999f ) {
		flags |= kGhostFlagClipped;
	}
	if ( u.anamorphicSqueeze > 1.01f ) {
		flags |= kGhostFlagAnamorphic;
	}
	if ( mChiefGreen < 0.0f ) {
		flags |= kGhostFlagInvertedAxis;
	}
	spot.flags = flags;
	return spot;
}

// ----------------------------------------------------------------------------
// 3. Specialty Cinema Lenses: Petzval / Swirl / Cat's-Eye / Anamorphic Mumps /
//    Scheimpflug Tilt-Shift / Split-Diopter / Macro Bellows / Malus Polarizer /
//    Aperture-Coupled Front-Element Contamination
// ----------------------------------------------------------------------------

// Exact Anamorphic Mumps close-focus squeeze drop: squeeze(d) = nominal * (1 - mumps / max(d, minFocus)).
inline float evalAnamorphicMumpsSqueeze( float nominalSqueeze, float mumpsCoeff, float focusDistM,
										 float minFocusDistM ) {
	const float safeD = wop_detail::wMax( focusDistM, wop_detail::wMax( minFocusDistM, 0.05f ) );
	const float drop = wop_detail::wClamp( mumpsCoeff / safeD, -0.5f, 0.65f );
	const float raw = nominalSqueeze * ( 1.0f - drop );
	const float floorSq = nominalSqueeze >= 1.0f ? 1.0f : 0.5f;
	return wop_detail::wMax( raw, floorSq );
}

// Exact Macro Bellows effective f/T-number: f_eff = N * (1 + m), transmission = 1 / (1 + m)^2.
inline float evalMacroEffectiveTStop( float apertureTStop, float macroMagnification ) {
	const float m = wop_detail::wMax( macroMagnification, 0.0f );
	return wop_detail::wMax( apertureTStop, 0.5f ) * ( 1.0f + m );
}

inline float evalMacroTransmissionScale( float macroMagnification ) {
	const float denom = 1.0f + wop_detail::wMax( macroMagnification, 0.0f );
	return 1.0f / ( denom * denom );
}

// Exact Malus's Law linear cross-polarizer transmittance: cos^2(theta - theta_p).
inline float evalMalusPolarizerTransmittance( float incidentAngleRad, float polarizerAngleRad ) {
	const float c = wop_detail::wCos( incidentAngleRad - polarizerAngleRad );
	return c * c;
}

// Exact Scheimpflug tilted focal plane distance in metres across screen UV.
// Convention: uv.y = 0 is TOP of frame (far), uv.y = 1 is BOTTOM of frame (near foreground).
// Positive tiltAngleRad tilts the top of the lens forward -> bottom focuses nearer, top focuses farther!
inline float evalScheimpflugFocusDistM( WopF2 uv, float nominalFocusDistM, float effectiveFocalLengthMm,
										float sensorWidthMm, float sensorHeightMm, float tiltAngleRad,
										float swingAngleRad ) {
	const float invD0 = 1.0f / wop_detail::wMax( nominalFocusDistM, 0.05f );
	const float dxMm = ( uv.x - 0.5f ) * wop_detail::wMax( sensorWidthMm, 1.0f );
	const float dyMm = ( uv.y - 0.5f ) * wop_detail::wMax( sensorHeightMm, 1.0f );
	const float tiltClamped = wop_detail::wClamp( tiltAngleRad, -0.785398f, 0.785398f );
	const float swingClamped = wop_detail::wClamp( swingAngleRad, -0.785398f, 0.785398f );
	// Thin-lens image shift dv = dy * tan(tilt) + dx * tan(swing); d(1/D_m) = (dv / f_mm^2) * 1000.
	const float dvMm = dyMm * wop_detail::wTan( tiltClamped ) + dxMm * wop_detail::wTan( swingClamped );
	const float f2 = wop_detail::wMax( effectiveFocalLengthMm * effectiveFocalLengthMm, 1.0f );
	const float invD = wop_detail::wMax( invD0 + ( dvMm / f2 ) * 1000.0f, 1e-4f );
	return 1.0f / invD;
}

// Analytical Cat's-Eye mechanical barrel exit-pupil intersection ratio * cos^4(theta).
inline float evalCatsEyeBarrelTransmission( float fieldMm, float effectiveFocalLengthMm, float apertureTStop,
											float barrelLengthMm ) {
	const float fMm = wop_detail::wMax( effectiveFocalLengthMm, 1.0f );
	const float tanTheta = wop_detail::wAbs( fieldMm ) / fMm;
	const float cos2 = 1.0f / ( 1.0f + tanTheta * tanTheta );
	const float cos4 = cos2 * cos2;
	const float pupilRadiusMm = fMm / ( 2.0f * wop_detail::wMax( apertureTStop, 0.5f ) );
	const float lateralShiftMm = wop_detail::wMax( barrelLengthMm, 0.0f ) * tanTheta;
	const float q = lateralShiftMm / wop_detail::wMax( 2.0f * pupilRadiusMm, 1e-4f );
	if ( q >= 1.0f ) {
		return 0.0f;
	}
	const float overlap =
		( q <= 0.0f ) ? 1.0f : ( 2.0f * kWopInvPi * ( wop_detail::wAcos( q ) - q * wop_detail::wSqrt( 1.0f - q * q ) ) );
	return wop_detail::wSat( overlap * cos4 );
}

// Full single-source specialty lens evaluator (shared identically by CPU & Metal 3.1 kernel!).
inline SpecialtyOpticsSampleGpu evalSpecialtyLensSample( const ORRA_WOP_THREAD SpecialtyOpticsQueryGpu& q,
														 const ORRA_WOP_THREAD SpecialtyLensParamsGpu& p,
														 const ORRA_WOP_THREAD SpecialtyOpticsDispatchUniforms& d ) {
	SpecialtyOpticsSampleGpu out{};

	// 1. Focus breathing: close focus modulates effective focal length.
	const float safeFocusM = wop_detail::wMax( p.focusDistM, wop_detail::wMax( p.minFocusDistM, 0.05f ) );
	float effFocalMm = wop_detail::wMax( p.focalLengthMm, 1.0f );
	if ( ( p.flags & kSpecialtyFlagFocusBreathing ) != 0u ) {
		const float breathDelta = p.focusBreathingGain * ( ( effFocalMm * 0.001f ) / safeFocusM );
		effFocalMm = wop_detail::wMax( effFocalMm * ( 1.0f + breathDelta ), effFocalMm * 0.25f );
	}
	out.effectiveFocalLengthMm = effFocalMm;

	// 2. Macro bellows effective T-stop & (1 + m)^2 exposure transmission drop.
	const float activeMag = ( p.lensKind == kSpecialtyMacroProbe || p.macroMagnification > 0.0f )
								? wop_detail::wMax( p.macroMagnification, 0.0f )
								: 0.0f;
	out.effectiveTStop = evalMacroEffectiveTStop( p.apertureTStop, activeMag );
	out.macroTransmissionScale = evalMacroTransmissionScale( activeMag );

	// 3. Anamorphic mumps close-focus squeeze ratio.
	const bool applyMumps =
		( p.lensKind == kSpecialtyVintageAnamorphic || wop_detail::wAbs( p.anamorphicMumpsCoeff ) > 1e-6f );
	out.localAnamorphicSqueeze =
		applyMumps ? evalAnamorphicMumpsSqueeze( p.nominalAnamorphicSqueeze, p.anamorphicMumpsCoeff, p.focusDistM,
												 p.minFocusDistM )
				   : wop_detail::wMax( p.nominalAnamorphicSqueeze, 0.5f );

	// 4. Local focal distance: Scheimpflug tilt/swing -> Petzval curved shell -> Split-Diopter dual plane.
	float localFocusM = safeFocusM;
	if ( p.lensKind == kSpecialtyTiltShift || wop_detail::wAbs( p.tiltAngleRad ) > 1e-6f ||
		 wop_detail::wAbs( p.swingAngleRad ) > 1e-6f ) {
		localFocusM = evalScheimpflugFocusDistM( q.uv, localFocusM, effFocalMm, p.sensorWidthMm, p.sensorHeightMm,
												 p.tiltAngleRad, p.swingAngleRad );
	}

	const float xMm = ( q.uv.x - 0.5f ) * wop_detail::wMax( p.sensorWidthMm, 1.0f );
	const float yMm = ( q.uv.y - 0.5f ) * wop_detail::wMax( p.sensorHeightMm, 1.0f );
	const float fieldMm = wop_detail::wSqrt( xMm * xMm + yMm * yMm );
	const float halfDiagMm =
		0.5f * wop_detail::wSqrt( p.sensorWidthMm * p.sensorWidthMm + p.sensorHeightMm * p.sensorHeightMm );
	const float rNorm = fieldMm / wop_detail::wMax( halfDiagMm, 1.0f );

	if ( p.lensKind == kSpecialtyPetzvalSwirl || wop_detail::wAbs( p.petzvalCurvatureCoeff ) > 1e-6f ) {
		const float invD = 1.0f / wop_detail::wMax( localFocusM, 0.05f );
		const float petzShiftD = p.petzvalCurvatureCoeff * ( rNorm * rNorm ) / wop_detail::wMax( effFocalMm * 0.001f, 0.005f );
		localFocusM = 1.0f / wop_detail::wMax( invD + petzShiftD, 1e-4f );
	}

	float seamBlur01 = 0.0f;
	if ( p.lensKind == kSpecialtySplitDiopter || wop_detail::wAbs( p.splitDiopterPowerD ) > 1e-6f ) {
		const float seamW = wop_detail::wMax( p.splitDiopterSeamWidth, 1e-4f );
		// u < splitPos -> near diopter side (+powerD added in diopters); u > splitPos -> unmodified far side.
		const float farWeight = wop_detail::wSmoothstep( p.splitDiopterSplitPos01 - seamW,
														 p.splitDiopterSplitPos01 + seamW, q.uv.x );
		const float nearWeight = 1.0f - farWeight;
		const float invDFar = 1.0f / wop_detail::wMax( localFocusM, 0.05f );
		const float invDLocal = wop_detail::wMax( invDFar + nearWeight * p.splitDiopterPowerD, 1e-4f );
		localFocusM = 1.0f / invDLocal;

		const float seamDist = ( q.uv.x - p.splitDiopterSplitPos01 ) / wop_detail::wMax( 0.35f * seamW, 1e-4f );
		seamBlur01 = wop_detail::wExp( -0.5f * seamDist * seamDist );
	}
	out.effectiveFocusDistM = localFocusM;
	out.splitDiopterSeamBlur01 = seamBlur01;

	// 5. Thin-lens signed Circle of Confusion on sensor (mm).
	const float zMm = wop_detail::wMax( q.sceneDepthM, 0.005f ) * 1000.0f;
	const float dMm = wop_detail::wMax( localFocusM, 0.005f ) * 1000.0f;
	const float denomFocus = wop_detail::wMax( dMm - effFocalMm, 1.0f );
	out.signedCocMm =
		( ( effFocalMm * effFocalMm ) / ( out.effectiveTStop * denomFocus ) ) * ( ( zMm - dMm ) / zMm );

	// 6. Mechanical Cat's-Eye barrel vignetting & tangential Petzval swirl orientation.
	out.catsEyeTransmission01 =
		( ( p.flags & kSpecialtyFlagCatsEye ) != 0u )
			? evalCatsEyeBarrelTransmission( fieldMm, effFocalMm, p.apertureTStop, p.barrelLengthMm )
			: 1.0f;
	const float radialAngle = ( fieldMm > 1e-5f ) ? wop_detail::wAtan2( yMm, xMm ) : 0.0f;
	const float swirlWeight = wop_detail::wSat( p.swirlBokehStrength * rNorm * rNorm );
	out.swirlBokehAngleRad = ( radialAngle + kWopHalfPi ) * swirlWeight;

	// 7. Malus's Law cross-polarizer glare rejection.
	if ( ( p.flags & kSpecialtyFlagPolarizer ) != 0u ) {
		const float malus = evalMalusPolarizerTransmittance( q.incidentPolAngleRad, p.polarizerAngleRad );
		const float dop = wop_detail::wSat( q.incidentDoP );
		const float glareT = ( 1.0f - dop ) * 0.5f + dop * malus;
		out.polarizerTransmittance = malus;
		out.filteredRadiance =
			wop_detail::wMax( q.unpolarizedRadiance, 0.0f ) * 0.5f +
			wop_detail::wMax( q.polarizedGlareRadiance, 0.0f ) * glareT;
	} else {
		out.polarizerTransmittance = 1.0f;
		out.filteredRadiance =
			wop_detail::wMax( q.unpolarizedRadiance, 0.0f ) + wop_detail::wMax( q.polarizedGlareRadiance, 0.0f );
	}

	// 8. Aperture-coupled front-element contamination defocus (wider aperture -> larger blur disc!).
	if ( ( p.flags & kSpecialtyFlagContamination ) != 0u ) {
		const float contamLoad = wop_detail::wSat( p.contaminationRain01 ) * d.contaminationRainScale +
								 wop_detail::wSat( p.contaminationFog01 ) * d.contaminationFogScale +
								 wop_detail::wSat( p.contaminationSmear01 ) * d.contaminationSmearScale;
		const float pxPerMm =
			static_cast<float>( wop_detail::wMaxU( d.viewportHeight, 1u ) ) /
			wop_detail::wMax( p.sensorHeightMm, 1.0f );
		const float entrancePupilRadiusMm = effFocalMm / ( 2.0f * wop_detail::wMax( p.apertureTStop, 0.5f ) );
		out.contaminationBlurRadiusPx =
			entrancePupilRadiusMm * pxPerMm * contamLoad * 0.08f + seamBlur01 * 2.5f;
	} else {
		out.contaminationBlurRadiusPx = seamBlur01 * 2.5f;
	}

	return out;
}

// ----------------------------------------------------------------------------
// 4. Physical Rolling/Rotary Shutter Skew, Flash Banding & Darkroom Photochemistry
// ----------------------------------------------------------------------------

// Physical SMPTE cinema film gate dimensions -> Selwyn granularity scale (1.0 = 35mm 4-perf reference).
inline float evalFilmGaugeGateAreaMm2( uint32_t gaugeKind ) {
	switch ( gaugeKind ) {
		case kGaugeSuper8:
			return 5.79f * 4.01f; // 23.22 mm^2
		case kGaugeSuper16:
			return 12.52f * 7.41f; // 92.77 mm^2
		case kGauge35mm2Perf:
			return 21.95f * 9.47f; // 207.87 mm^2
		case kGauge35mm3Perf:
			return 24.89f * 13.86f; // 344.98 mm^2
		case kGauge35mm4Perf:
			return 24.89f * 18.66f; // 464.45 mm^2 (reference)
		case kGaugeVistaVision:
			return 37.72f * 24.92f; // 939.98 mm^2
		case kGauge65mm5Perf:
			return 52.48f * 23.01f; // 1207.56 mm^2
		case kGaugeImax70mm15Perf:
			return 70.41f * 52.63f; // 3705.68 mm^2
		default:
			return 24.89f * 18.66f;
	}
}

// Physical Selwyn Granularity Law: RMS dye-cloud grain scales as 1 / sqrt(gate area).
// Strictly monotonic: Super 8 (~4.47x) >> Super 16 (~2.24x) > 35mm 4-perf (1.0x) > IMAX 70mm (~0.354x).
inline float evalFilmGaugeSelwynGrainScale( uint32_t gaugeKind ) {
	const float refArea = 24.89f * 18.66f;
	const float area = wop_detail::wMax( evalFilmGaugeGateAreaMm2( gaugeKind ), 1.0f );
	return wop_detail::wSqrt( refArea / area );
}

// Exact scanline readout start time: scanlineTime(y) = frameStart + (y / H) * readoutTimeSec.
inline float evalScanlineTimeSec( uint32_t y, uint32_t height, float frameStartSec, float readoutTimeMs ) {
	if ( readoutTimeMs <= 0.0f || height == 0u ) {
		return frameStartSec;
	}
	const float fracY = static_cast<float>( y ) / static_cast<float>( height );
	return frameStartSec + fracY * ( readoutTimeMs * 0.001f );
}

// Exact shutter exposure window duration in seconds from rotary shutter angle [11.25 .. 360 deg].
inline float evalShutterExposureSec( float frameDurationMs, float shutterAngleDeg ) {
	const float angle = wop_detail::wClamp( shutterAngleDeg, 11.25f, 360.0f );
	return ( wop_detail::wMax( frameDurationMs, 0.001f ) * 0.001f ) * ( angle / 360.0f );
}

// Exact fractional overlap of [tScan, tScan + tExp] with [flashStart, flashStart + flashDuration].
inline float evalFlashScanlineOverlap( float tScanSec, float tExpSec, float flashStartSec,
									   float flashDurationSec ) {
	if ( flashDurationSec <= 0.0f || tExpSec <= 0.0f ) {
		return 0.0f;
	}
	const float tEnd = tScanSec + tExpSec;
	const float fEnd = flashStartSec + flashDurationSec;
	const float lo = wop_detail::wMax( tScanSec, flashStartSec );
	const float hi = wop_detail::wMin( tEnd, fEnd );
	const float overlapSec = wop_detail::wMax( 0.0f, hi - lo );
	return overlapSec / wop_detail::wMax( tExpSec, 1e-7f );
}

// Frame-coherent mechanical film gate weave sub-pixel displacement (px).
inline WopF2 evalGateWeaveOffsetPx( uint32_t frameIndex, float gateWeaveAmpPx ) {
	if ( gateWeaveAmpPx <= 0.0f ) {
		return wop_detail::makeF2( 0.0f, 0.0f );
	}
	const uint32_t h0 = wop_detail::pcgHash( frameIndex * 1664525u + 1013904223u );
	const uint32_t h1 = wop_detail::pcgHash( frameIndex * 22695477u + 1u );
	const float wx = ( wop_detail::hash01( h0 ) * 2.0f - 1.0f ) * gateWeaveAmpPx;
	const float wy = ( wop_detail::hash01( h1 ) * 2.0f - 1.0f ) * gateWeaveAmpPx;
	return wop_detail::makeF2( wx, wy );
}

namespace wop_detail {

inline WopF3 sampleHdrBilinearClamped( ORRA_WOP_DEV WopF4* hdrIn, uint32_t w, uint32_t h, float fx, float fy ) {
	if ( w == 0u || h == 0u ) {
		return makeF3( 0.0f, 0.0f, 0.0f );
	}
	const float maxX = static_cast<float>( w - 1u );
	const float maxY = static_cast<float>( h - 1u );
	const float cx = wClamp( fx, 0.0f, maxX );
	const float cy = wClamp( fy, 0.0f, maxY );
	const uint32_t x0 = static_cast<uint32_t>( wFloor( cx ) );
	const uint32_t y0 = static_cast<uint32_t>( wFloor( cy ) );
	const uint32_t x1 = wMinU( x0 + 1u, w - 1u );
	const uint32_t y1 = wMinU( y0 + 1u, h - 1u );
	const float tx = cx - static_cast<float>( x0 );
	const float ty = cy - static_cast<float>( y0 );

	const WopF4 p00 = hdrIn[y0 * w + x0];
	const WopF4 p10 = hdrIn[y0 * w + x1];
	const WopF4 p01 = hdrIn[y1 * w + x0];
	const WopF4 p11 = hdrIn[y1 * w + x1];

	const float r0 = wMix( p00.x, p10.x, tx );
	const float g0 = wMix( p00.y, p10.y, tx );
	const float b0 = wMix( p00.z, p10.z, tx );
	const float r1 = wMix( p01.x, p11.x, tx );
	const float g1 = wMix( p01.y, p11.y, tx );
	const float b1 = wMix( p01.z, p11.z, tx );
	return makeF3( wMix( r0, r1, ty ), wMix( g0, g1, ty ), wMix( b0, b1, ty ) );
}

inline WopF3 evalPrintStockCurve( WopF3 linRgb, uint32_t printStock, float gammaEff ) {
	// Smooth photochemical H&D curve around 18% mid-gray pivot mapping 0.18 -> 0.50 monotonically.
	const float pivot = 0.18f;
	float stockGamma = gammaEff;
	WopF3 hiTint = makeF3( 1.0f, 1.0f, 1.0f );
	WopF3 toeTint = makeF3( 0.0f, 0.0f, 0.0f );
	if ( printStock == kPrintKodak2383 ) {
		stockGamma = gammaEff * 1.08f;
		hiTint = makeF3( 1.035f, 1.00f, 0.945f );
		toeTint = makeF3( 0.000f, 0.006f, 0.012f );
	} else if ( printStock == kPrintFuji3513 ) {
		stockGamma = gammaEff * 0.95f;
		hiTint = makeF3( 0.985f, 1.030f, 0.975f );
		toeTint = makeF3( 0.004f, 0.008f, 0.005f );
	}

	const float rIn = wMax( linRgb.x, 0.0f );
	const float gIn = wMax( linRgb.y, 0.0f );
	const float bIn = wMax( linRgb.z, 0.0f );

	const float rScaled = ( rIn > 0.0f ) ? ( wPowPos( rIn / pivot, stockGamma ) * pivot ) : 0.0f;
	const float gScaled = ( gIn > 0.0f ) ? ( wPowPos( gIn / pivot, stockGamma ) * pivot ) : 0.0f;
	const float bScaled = ( bIn > 0.0f ) ? ( wPowPos( bIn / pivot, stockGamma ) * pivot ) : 0.0f;

	const float rOut = rScaled / ( rScaled + pivot );
	const float gOut = gScaled / ( gScaled + pivot );
	const float bOut = bScaled / ( bScaled + pivot );

	const float toeW = wSat( 1.0f - ( rOut + gOut + bOut ) * 0.6666667f );
	return makeF3( wSat( rOut * hiTint.x + toeTint.x * toeW ),
				   wSat( gOut * hiTint.y + toeTint.y * toeW ),
				   wSat( bOut * hiTint.z + toeTint.z * toeW ) );
}

} // namespace wop_detail

// Full single-source per-pixel Rolling Shutter + Flash Banding + Analog Photochemistry + Digital Sensor kernel.
// Returns WopF4(processedR, processedG, processedB, flashOverlapFraction).
inline WopF4 evalRollingShutterAndPhotochemPixel( uint32_t x, uint32_t y, ORRA_WOP_DEV WopF4* hdrIn,
												  ORRA_WOP_DEV RollingShutterFlashGpu* flashes,
												  const ORRA_WOP_THREAD DarkroomPhotochemUniforms& u ) {
	const uint32_t w = u.viewportDims.x;
	const uint32_t h = u.viewportDims.y;
	if ( x >= w || y >= h ) {
		return wop_detail::makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	}

	// 1. Scanline timing for rolling vs global shutter.
	const bool doRolling = ( ( u.flags & kDarkroomFlagRollingShutter ) != 0u ) && ( u.readoutTimeMs > 0.0f );
	const float tScanSec =
		doRolling ? evalScanlineTimeSec( y, h, u.timeSec, u.readoutTimeMs ) : u.timeSec;
	const float tExpSec = evalShutterExposureSec( u.frameDurationMs, u.shutterAngleDeg );
	const float dtScanSec = tScanSec - u.timeSec;

	// 2. Rolling-shutter geometric skew + rigid mechanical film gate weave.
	const float skewX = doRolling ? ( u.cameraPanVelPxPerSec * dtScanSec ) : 0.0f;
	const float skewY = doRolling ? ( u.cameraTiltVelPxPerSec * dtScanSec ) : 0.0f;
	const WopF2 weavePx = ( ( u.flags & kDarkroomFlagGateWeave ) != 0u )
							  ? evalGateWeaveOffsetPx( u.frameIndex, u.gateWeaveAmpPx )
							  : wop_detail::makeF2( 0.0f, 0.0f );

	const float sampleX = static_cast<float>( x ) - skewX + weavePx.x;
	const float sampleY = static_cast<float>( y ) - skewY + weavePx.y;
	WopF3 rgb = wop_detail::sampleHdrBilinearClamped( hdrIn, w, h, sampleX, sampleY );
	rgb = wop_detail::wMax3( rgb, wop_detail::makeF3( 0.0f, 0.0f, 0.0f ) );

	// 3. Partial-frame flash / lightning banding from exact scanline exposure overlap.
	float flashOverlapSum = 0.0f;
	if ( ( u.flags & kDarkroomFlagFlashBanding ) != 0u && u.flashCount > 0u ) {
		for ( uint32_t k = 0u; k < u.flashCount; ++k ) {
			const RollingShutterFlashGpu fl = flashes[k];
			if ( ( fl.flags & kFlashFlagActive ) == 0u || fl.durationSec <= 0.0f ) {
				continue;
			}
			const float ov = evalFlashScanlineOverlap( tScanSec, tExpSec, fl.startTimeSec, fl.durationSec );
			if ( ov > 0.0f ) {
				const float scale = fl.peakRadiance * ov;
				rgb = wop_detail::makeF3( rgb.x + fl.flashColorRgb.x * scale, rgb.y + fl.flashColorRgb.y * scale,
										  rgb.z + fl.flashColorRgb.z * scale );
				flashOverlapSum += ov;
			}
		}
	}

	// 4. Multi-layer red-orange film-base halation scatter (suppressed when carbon remjet backing is present).
	if ( ( u.flags & kDarkroomFlagHalation ) != 0u && u.halationIntensity > 0.0f && u.halationRadiusPx > 0.0f ) {
		const float remjetAtten =
			wop_detail::wSat( 1.0f - wop_detail::wSat( u.remjetPresent01 ) * wop_detail::wSat( u.remjetSuppressionFactor ) );
		if ( remjetAtten > 1e-5f ) {
			const float stepPx = wop_detail::wMax( u.halationRadiusPx * 0.5f, 0.5f );
			float scatterSum = 0.0f;
			float weightSum = 0.0f;
			for ( int32_t dy = -2; dy <= 2; ++dy ) {
				for ( int32_t dx = -2; dx <= 2; ++dx ) {
					const float r2 = static_cast<float>( dx * dx + dy * dy );
					const float gw = wop_detail::wExp( -0.38f * r2 );
					const WopF3 tap = wop_detail::sampleHdrBilinearClamped(
						hdrIn, w, h, sampleX + static_cast<float>( dx ) * stepPx,
						sampleY + static_cast<float>( dy ) * stepPx );
					const float tapLuma = wop_detail::wLumaRec709( wop_detail::wMax3( tap, wop_detail::makeF3( 0.0f, 0.0f, 0.0f ) ) );
					const float excess = wop_detail::wMax( tapLuma - u.halationThreshold, 0.0f );
					scatterSum += excess * gw;
					weightSum += gw;
				}
			}
			const float halEnergy = ( scatterSum / wop_detail::wMax( weightSum, 1e-6f ) ) * u.halationIntensity * remjetAtten;
			rgb = wop_detail::makeF3( rgb.x + halEnergy * u.halationRedWeight,
									  rgb.y + halEnergy * u.halationGreenWeight,
									  rgb.z + halEnergy * ( u.halationGreenWeight * 0.12f ) );
		}
	}

	// 5. Exposure gain & optical pre-flash shadow lift (applied pre-emulsion curve).
	const float expGain = wop_detail::wMax( u.exposureGain, 0.0f );
	rgb = wop_detail::makeF3( rgb.x * expGain, rgb.y * expGain, rgb.z * expGain );
	if ( ( u.flags & kDarkroomFlagPreFlash ) != 0u && u.preFlashLift > 0.0f ) {
		rgb = wop_detail::makeF3( rgb.x + u.preFlashLift, rgb.y + u.preFlashLift, rgb.z + u.preFlashLift );
	}

	// 6. Digital sensor artifacts: Dual-Native ISO gain jump, FPN/PRNU, and tungsten IR-cut magenta leak.
	float isoNoiseMult = 1.0f;
	if ( ( u.flags & kDarkroomFlagDualIso ) != 0u ) {
		const float isoRatio = wop_detail::wMax( u.sensorIsoRatio, 0.25f );
		const float jump = wop_detail::wMax( u.dualIsoGainJump, 1.0f );
		const float lumaNow = wop_detail::wLumaRec709( rgb );
		const float hcgBlend =
			1.0f - wop_detail::wSmoothstep( u.sensorDualIsoThreshold * 0.5f, u.sensorDualIsoThreshold * 1.5f, lumaNow );
		const float baseMult = ( isoRatio >= jump ) ? ( isoRatio / jump ) : isoRatio;
		isoNoiseMult = wop_detail::wMix( baseMult, baseMult * 0.55f, hcgBlend );
	}

	if ( ( u.flags & kDarkroomFlagFpnPrnu ) != 0u && u.fpnNoiseStd > 0.0f ) {
		const WopF3 prnu = wop_detail::staticPrnuNoise3( x, y );
		const float darkOff = u.fpnNoiseStd * 0.25f * isoNoiseMult;
		rgb = wop_detail::makeF3( rgb.x * ( 1.0f + prnu.x * u.fpnNoiseStd ) + prnu.x * darkOff,
								  rgb.y * ( 1.0f + prnu.y * u.fpnNoiseStd ) + prnu.y * darkOff,
								  rgb.z * ( 1.0f + prnu.z * u.fpnNoiseStd ) + prnu.z * darkOff );
		rgb = wop_detail::wMax3( rgb, wop_detail::makeF3( 0.0f, 0.0f, 0.0f ) );
	}

	if ( ( u.flags & kDarkroomFlagIrLeak ) != 0u && u.irContamStrength > 0.0f ) {
		const float darkWeight = 1.0f / ( 1.0f + 2.0f * wop_detail::wLumaRec709( rgb ) );
		const float irAmt = u.irContamStrength * 0.12f * darkWeight;
		rgb = wop_detail::makeF3( rgb.x + irAmt * u.irLeakRedWeight, rgb.y, rgb.z + irAmt * u.irLeakBlueWeight );
	}

	// 7. Push/Pull contrast + Print Stock H&D curve + Cross-Processing + Bleach Bypass.
	const float pushContrast =
		( ( u.flags & kDarkroomFlagPushPull ) != 0u )
			? wop_detail::wMax( 1.0f + u.pushPullStops * u.pushContrastPerStop, 0.35f )
			: 1.0f;
	const float bleachContrast =
		( ( u.flags & kDarkroomFlagBleachBypass ) != 0u )
			? ( 1.0f + wop_detail::wSat( u.bleachBypass01 ) * u.bleachContrastGain )
			: 1.0f;
	const float gammaEff = pushContrast * bleachContrast;

	if ( ( u.flags & kDarkroomFlagPrintStock ) != 0u ) {
		rgb = wop_detail::evalPrintStockCurve( rgb, u.printStock, gammaEff );
	} else if ( wop_detail::wAbs( gammaEff - 1.0f ) > 1e-5f ) {
		const float pivot = 0.18f;
		const float rC = ( rgb.x > 0.0f ) ? ( wop_detail::wPowPos( rgb.x / pivot, gammaEff ) * pivot ) : 0.0f;
		const float gC = ( rgb.y > 0.0f ) ? ( wop_detail::wPowPos( rgb.y / pivot, gammaEff ) * pivot ) : 0.0f;
		const float bC = ( rgb.z > 0.0f ) ? ( wop_detail::wPowPos( rgb.z / pivot, gammaEff ) * pivot ) : 0.0f;
		rgb = wop_detail::makeF3( rC, gC, bC );
	}

	if ( ( u.flags & kDarkroomFlagCrossProcess ) != 0u && u.crossProcess01 > 0.0f ) {
		const float cp = wop_detail::wSat( u.crossProcess01 );
		const float cR = rgb.x * ( 1.0f + 0.18f * cp * ( rgb.x - 0.35f ) );
		const float cG = rgb.y * ( 1.0f + 0.10f * cp * ( 0.55f - rgb.y ) );
		const float cB = rgb.z * ( 1.0f - 0.22f * cp * ( rgb.z - 0.45f ) );
		rgb = wop_detail::wMax3( wop_detail::makeF3( cR, cG, cB ), wop_detail::makeF3( 0.0f, 0.0f, 0.0f ) );
	}

	if ( ( u.flags & kDarkroomFlagBleachBypass ) != 0u && u.bleachBypass01 > 0.0f ) {
		const float luma = wop_detail::wLumaRec709( rgb );
		const float desat = wop_detail::wSat( wop_detail::wSat( u.bleachBypass01 ) * u.bleachDesatGain );
		rgb = wop_detail::wMix3( rgb, wop_detail::makeF3( luma, luma, luma ), desat );
	}

	// 8. Gauge-scaled exposure-dependent silver-halide dye-cloud grain (Selwyn law).
	if ( ( u.flags & kDarkroomFlagDyeCloudGrain ) != 0u && u.baseGrainSigma > 0.0f ) {
		const float gaugeScale = evalFilmGaugeSelwynGrainScale( u.gaugeKind );
		const float pushGrain =
			( ( u.flags & kDarkroomFlagPushPull ) != 0u )
				? wop_detail::wMax( 1.0f + u.pushPullStops * u.pushGrainPerStop, 0.25f )
				: 1.0f;
		const float yLum = wop_detail::wSat( wop_detail::wLumaRec709( rgb ) );
		const float dPivot = ( yLum - u.grainMidtonePivot ) / 0.45f;
		const float exposureEnv = 0.25f + 0.75f * wop_detail::wExp( -0.5f * dPivot * dPivot );
		const float sigma = u.baseGrainSigma * gaugeScale * pushGrain * exposureEnv;
		const WopF3 grain = wop_detail::dyeCloudNoise3( x, y, u.frameIndex, u.grainChromaMix );
		rgb = wop_detail::makeF3( wop_detail::wMax( rgb.x + grain.x * sigma, 0.0f ),
								  wop_detail::wMax( rgb.y + grain.y * sigma, 0.0f ),
								  wop_detail::wMax( rgb.z + grain.z * sigma, 0.0f ) );
	}

	return wop_detail::makeF4( rgb.x, rgb.y, rgb.z, flashOverlapSum );
}

} // namespace cinema_frontier
} // namespace camera
} // namespace engine

#undef ORRA_WOP_CONST
#undef ORRA_WOP_INIT
#undef ORRA_WOP_THREAD
#undef ORRA_WOP_DEV
#undef ORRA_WOP_MUT_DEV

#endif // ORRA_CINEMA_FRONTIER_WAVE_OPTICS_LENSES_AND_PHOTOCHEMICAL_SENSOR_H
