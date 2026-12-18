#pragma once
#ifndef ORRA_ENGINE_WORLD_WEATHER_FRONTIER_ATMOSPHERIC_ELECTRICITY_AND_THUNDER_H_INCLUDED
#define ORRA_ENGINE_WORLD_WEATHER_FRONTIER_ATMOSPHERIC_ELECTRICITY_AND_THUNDER_H_INCLUDED

// ============================================================================
// OrraMetal Frontier Weather — Atmospheric Electricity, Lightning & Thunder
// Shared C++20 / Metal 3.1 POD ABI & Deterministic Portable Physics Functions
//
// Physics Foundations:
//  - Williams (1989) cumulonimbus electrostatic tripole (+Q upper anvil,
//    -Q main negative mid-level, +q lower positive pocket) + exact ground
//    image-charge boundary condition + conductor-tip field enhancement
//    (beta ~ h / r_tip modulated by grounding resistance).
//  - Corona / St. Elmo's Fire pre-strike ionization warning prior to air
//    dielectric breakdown (humid RREA runaway ~250-400 kV/m vs dry ~3000 kV/m).
//  - Niemeyer-Pietronero-Wiesmann (1984) Dielectric Breakdown Model
//    (Lichtenberg fractals, eta in [1, 4]) + Bruce-Golde double-exponential
//    functional form parameterized as a millisecond-scale optical persistence
//    visual envelope (alpha ~ 65 s^-1, beta ~ 900 s^-1, vs. microsecond electrical
//    current constants) for multi-stroke dart-leader flicker.
//  - Nonlinear acoustic thunder propagation: c(T) = sqrt(gamma * R * T),
//    Few (1969) weak-shock N-wave dispersion, ISO 9613-1 frequency-dependent
//    atmospheric absorption (sharp broadband HF crack near strike -> rolling
//    LF multi-segment rumble & terrain echoes at distance).
//
// Coordinate & Unit Conventions (OrraMetal Z-up, SI):
//  - Right-handed Z-up (+Z altitude in metres), positions in metres,
//    time in seconds, temperature in Kelvin, charge in Coulombs,
//    electric field in kV/m (ambient/tip) or V/m (radiated EMP),
//    current in kA (channel) or A (induced surge), pressure in Pa.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_AE_CONST static constant constexpr
#define ORRA_AE_INIT( x )
#define ORRA_AE_THREAD thread
#define ORRA_AE_DEV_PTR const device
#define ORRA_AE_NOEXCEPT
#define ORRA_AE_NODISCARD
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#define ORRA_AE_CONST inline constexpr
#define ORRA_AE_INIT( x ) = x
#define ORRA_AE_THREAD
#define ORRA_AE_DEV_PTR const
#define ORRA_AE_NOEXCEPT noexcept
#define ORRA_AE_NODISCARD [[nodiscard]]
#endif

#if defined( __METAL_VERSION__ ) || defined( __clang__ )
#define ORRA_AE_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_AE_NO_FP_CONTRACT
#endif

namespace engine {
namespace world {
namespace weather {

// ============================================================================
// Immutable Physical & Mathematical Constants (CODATA / ISO 9613-1 / NIST)
// ============================================================================
ORRA_AE_CONST uint32_t kAeInvalidConductorIndex = 0xFFFFFFFFu;
ORRA_AE_CONST uint32_t kAeInvalidBoltId = 0u;

ORRA_AE_CONST float kAePi = 3.14159265358979323846f;
ORRA_AE_CONST float kAeTwoPi = 6.28318530717958647692f;
ORRA_AE_CONST float kAeCoulombConstantNm2C2 = 8.9875517923e9f;   // 1 / (4*pi*eps_0)
ORRA_AE_CONST float kAeVacuumPermeabilityTmA = 1.25663706212e-6f; // mu_0 (T*m/A)
ORRA_AE_CONST float kAeDryAirGamma = 1.4f;                        // diatomic air adiabatic index
ORRA_AE_CONST float kAeDryAirGasConstantJkgK = 287.058f;          // specific gas constant dry air
ORRA_AE_CONST float kAeStdAtmPa = 101325.0f;                      // standard sea-level atmosphere (Pa)
ORRA_AE_CONST float kAeZeroCelsiusKelvin = 273.15f;               // 0 C in Kelvin
ORRA_AE_CONST float kAeTriplePointKelvin = 273.16f;               // ISO 9613-1 water triple point (K)
ORRA_AE_CONST float kAeRefTempKelvin = 293.15f;                   // ISO 9613-1 reference temperature (20 C)
ORRA_AE_CONST float kAeAcousticRefPa = 2.0e-5f;                   // ISO hearing threshold (20 uPa)
ORRA_AE_CONST float kAeSpeedOfLightMps = 299792458.0f;            // speed of light in vacuum
ORRA_AE_CONST float kAeOpticalRefTempKelvin = 30000.0f;           // channel optical normalization T_ref (K)

// ============================================================================
// Enums & Bitmasks
// ============================================================================
enum LightningBoltKind : uint32_t {
	kBoltCloudToGroundNeg = 0u,
	kBoltCloudToGroundPos = 1u,
	kBoltIntraCloud = 2u,
	kBoltAnvilCrawler = 3u,
	kBoltDryLightning = 4u,
};

enum LightningConductorFlags : uint32_t {
	kConductorFlagNone = 0u,
	kConductorFlagActive = 1u << 0u,
	kConductorFlagMetallic = 1u << 1u,
	kConductorFlagWetSurface = 1u << 2u,
	kConductorFlagGrounded = 1u << 3u,
	kConductorFlagCoronaActive = 1u << 4u,
	kConductorFlagStruck = 1u << 5u,
};

enum LightningSegmentFlags : uint32_t {
	kSegmentFlagNone = 0u,
	kSegmentFlagActive = 1u << 0u,
	kSegmentFlagMainTrunk = 1u << 1u,
	kSegmentFlagReturnStrokeLit = 1u << 2u,
	kSegmentFlagSteppedLeader = 1u << 3u,
	kSegmentFlagGroundAttachment = 1u << 4u,
};

enum LightningBoltFlags : uint32_t {
	kBoltFlagNone = 0u,
	kBoltFlagActive = 1u << 0u,
	kBoltFlagSuperbolt = 1u << 1u,
	kBoltFlagAttachedConductor = 1u << 2u,
	kBoltFlagContinuingCurrent = 1u << 3u,
};

enum ThunderWaveFlags : uint32_t {
	kThunderFlagNone = 0u,
	kThunderFlagActive = 1u << 0u,
	kThunderFlagMainTrunk = 1u << 1u,
	kThunderFlagSuperbolt = 1u << 2u,
};

enum ElectricFieldUniformFlags : uint32_t {
	kFieldUniformFlagNone = 0u,
	kFieldUniformFlagEnabled = 1u << 0u,
	kFieldUniformFlagIncludeConductors = 1u << 1u,
	kFieldUniformFlagEnableEchoes = 1u << 2u,
};

// ============================================================================
// Shared C++20 / Metal 3.1 GPU POD Structs (Exact ABI Sizes)
// ============================================================================

// Potential strike target / protruding conductor in the scene (32 bytes exact).
struct LightningConductorTarget {
	float worldX ORRA_AE_INIT( 0.0f );
	float worldY ORRA_AE_INIT( 0.0f );
	float worldZ ORRA_AE_INIT( 0.0f );
	float tipHeightM ORRA_AE_INIT( 0.0f );
	float enhancementFactor ORRA_AE_INIT( 1.0f );
	float groundingResistanceOhm ORRA_AE_INIT( 500.0f );
	float coronaIntensity01 ORRA_AE_INIT( 0.0f );
	uint32_t flags ORRA_AE_INIT( kConductorFlagNone );
};
static_assert( sizeof( LightningConductorTarget ) == 32u,
			   "LightningConductorTarget ABI must be exactly 32 bytes" );

// Single stepped-leader / return-stroke plasma channel segment (48 bytes exact).
struct LightningSegmentGpu {
	float startX ORRA_AE_INIT( 0.0f );
	float startY ORRA_AE_INIT( 0.0f );
	float startZ ORRA_AE_INIT( 0.0f );
	float channelRadiusM ORRA_AE_INIT( 0.02f );
	float endX ORRA_AE_INIT( 0.0f );
	float endY ORRA_AE_INIT( 0.0f );
	float endZ ORRA_AE_INIT( 0.0f );
	float peakCurrentKA ORRA_AE_INIT( 0.0f );
	uint32_t branchGeneration ORRA_AE_INIT( 0u );
	float opticalTempFactor ORRA_AE_INIT( 0.0f );
	uint32_t boltId ORRA_AE_INIT( kAeInvalidBoltId );
	uint32_t flags ORRA_AE_INIT( kSegmentFlagNone );
};
static_assert( sizeof( LightningSegmentGpu ) == 48u, "LightningSegmentGpu ABI must be exactly 48 bytes" );

// Complete discharge telemetry & multi-stroke flash state for one bolt (96 bytes exact).
struct LightningBoltSummary {
	float originX ORRA_AE_INIT( 0.0f );
	float originY ORRA_AE_INIT( 0.0f );
	float originZ ORRA_AE_INIT( 0.0f );
	uint32_t boltId ORRA_AE_INIT( kAeInvalidBoltId );
	float strikeX ORRA_AE_INIT( 0.0f );
	float strikeY ORRA_AE_INIT( 0.0f );
	float strikeZ ORRA_AE_INIT( 0.0f );
	uint32_t kind ORRA_AE_INIT( kBoltCloudToGroundNeg );
	float peakCurrentKA ORRA_AE_INIT( 0.0f );
	float channelTempK ORRA_AE_INIT( kAeRefTempKelvin );
	float blastEnergyJ ORRA_AE_INIT( 0.0f );
	float empPeakVPerM ORRA_AE_INIT( 0.0f );
	float startTimeSec ORRA_AE_INIT( 0.0f );
	float durationSec ORRA_AE_INIT( 0.0f );
	uint32_t returnStrokeCount ORRA_AE_INIT( 1u );
	float interStrokeDelaySec ORRA_AE_INIT( 0.05f );
	float currentEnvelope01 ORRA_AE_INIT( 0.0f );
	float luminousIntensityCd ORRA_AE_INIT( 0.0f );
	uint32_t targetConductorIndex ORRA_AE_INIT( kAeInvalidConductorIndex );
	uint32_t segmentOffset ORRA_AE_INIT( 0u );
	uint32_t segmentCount ORRA_AE_INIT( 0u );
	float chargeTransferredC ORRA_AE_INIT( 0.0f );
	float channelLengthM ORRA_AE_INIT( 0.0f );
	uint32_t flags ORRA_AE_INIT( kBoltFlagNone );
};
static_assert( sizeof( LightningBoltSummary ) == 96u, "LightningBoltSummary ABI must be exactly 96 bytes" );

// St. Elmo's Fire / corona discharge pre-strike warning event (32 bytes exact).
struct CoronaPreStrikeEvent {
	float worldX ORRA_AE_INIT( 0.0f );
	float worldY ORRA_AE_INIT( 0.0f );
	float worldZ ORRA_AE_INIT( 0.0f );
	float localFieldKvPerM ORRA_AE_INIT( 0.0f );
	float violetGlowIntensity01 ORRA_AE_INIT( 0.0f );
	float humFrequencyHz ORRA_AE_INIT( 0.0f );
	float timeToBreakdownSec ORRA_AE_INIT( 0.0f );
	uint32_t conductorIndex ORRA_AE_INIT( kAeInvalidConductorIndex );
};
static_assert( sizeof( CoronaPreStrikeEvent ) == 32u, "CoronaPreStrikeEvent ABI must be exactly 32 bytes" );

// Segment-level cylindrical N-wave thunder acoustic source (64 bytes exact).
struct ThunderAcousticWave {
	float sourceX ORRA_AE_INIT( 0.0f );
	float sourceY ORRA_AE_INIT( 0.0f );
	float sourceZ ORRA_AE_INIT( 0.0f );
	float emissionTimeSec ORRA_AE_INIT( 0.0f );
	float acousticEnergyJ ORRA_AE_INIT( 0.0f );
	float nWaveOverpressureAt10mPa ORRA_AE_INIT( 0.0f );
	float dominantCrackFreqHz ORRA_AE_INIT( 2200.0f );
	float lowPassRumbleCutoffHz ORRA_AE_INIT( 95.0f );
	float speedOfSoundMps ORRA_AE_INIT( 340.285f );
	float terrainEchoAttenuation ORRA_AE_INIT( 0.42f );
	float nWaveDurationSec ORRA_AE_INIT( 0.08f );
	float segmentLengthM ORRA_AE_INIT( 80.0f );
	float echoDelaySec ORRA_AE_INIT( 0.45f );
	uint32_t echoCount ORRA_AE_INIT( 4u );
	uint32_t boltId ORRA_AE_INIT( kAeInvalidBoltId );
	uint32_t flags ORRA_AE_INIT( kThunderFlagNone );
};
static_assert( sizeof( ThunderAcousticWave ) == 64u, "ThunderAcousticWave ABI must be exactly 64 bytes" );

// Evaluated acoustic thunder response at a 3D listener position & timestamp (32 bytes exact).
struct ThunderListenerSample {
	float instantaneousPressurePa ORRA_AE_INIT( 0.0f );
	float crackHfEnvelope01 ORRA_AE_INIT( 0.0f );
	float rumbleLfEnvelope01 ORRA_AE_INIT( 0.0f );
	float perceivedSplDb ORRA_AE_INIT( 0.0f );
	float arrivalAzimuthRad ORRA_AE_INIT( 0.0f );
	float arrivalElevationRad ORRA_AE_INIT( 0.0f );
	uint32_t activeWaveCount ORRA_AE_INIT( 0u );
	float distanceM ORRA_AE_INIT( 0.0f );
};
static_assert( sizeof( ThunderListenerSample ) == 32u, "ThunderListenerSample ABI must be exactly 32 bytes" );

// Complete multi-system strike fan-out payload feeding NubisClouds, LightStudio,
// CompressibleBlastField / PhysicalFieldBus, CosseratCablesAndEM, and WeatheringField /
// ThermomechanicalPhase (80 bytes exact).
struct LightningStrikeCouplingPacket {
	float strikeX ORRA_AE_INIT( 0.0f );
	float strikeY ORRA_AE_INIT( 0.0f );
	float strikeZ ORRA_AE_INIT( 0.0f );
	float cloudFlashX ORRA_AE_INIT( 0.0f );
	float cloudFlashY ORRA_AE_INIT( 0.0f );
	float cloudFlashZ ORRA_AE_INIT( 0.0f );
	float cloudScatterRadiusM ORRA_AE_INIT( 0.0f );
	float hdrLuminanceCd ORRA_AE_INIT( 0.0f );
	float plasmaColorTempK ORRA_AE_INIT( 15000.0f );
	float flashEnvelope01 ORRA_AE_INIT( 0.0f );
	float shockwaveOverpressure10mPa ORRA_AE_INIT( 0.0f );
	float shockwaveCoreRadiusM ORRA_AE_INIT( 0.0f );
	float empPeakVPerM100m ORRA_AE_INIT( 0.0f );
	float inducedSurgeCurrentA ORRA_AE_INIT( 0.0f );
	float ignitionHeatFluxWm2 ORRA_AE_INIT( 0.0f );
	float charRadiusM ORRA_AE_INIT( 0.0f );
	float peakSurfaceTempK ORRA_AE_INIT( kAeRefTempKelvin );
	uint32_t boltId ORRA_AE_INIT( kAeInvalidBoltId );
	uint32_t boltKind ORRA_AE_INIT( kBoltCloudToGroundNeg );
	uint32_t targetConductorIndex ORRA_AE_INIT( kAeInvalidConductorIndex );
};
static_assert( sizeof( LightningStrikeCouplingPacket ) == 80u,
			   "LightningStrikeCouplingPacket ABI must be exactly 80 bytes" );

// Simulation & electrostatic field uniform block (128 bytes exact = 1 cache line).
struct ElectricFieldUniforms {
	uint32_t gridDimX ORRA_AE_INIT( 32u );
	uint32_t gridDimY ORRA_AE_INIT( 32u );
	uint32_t gridDimZ ORRA_AE_INIT( 16u );
	uint32_t activeConductorCount ORRA_AE_INIT( 0u );

	float worldMinX ORRA_AE_INIT( -2000.0f );
	float worldMinY ORRA_AE_INIT( -2000.0f );
	float worldMinZ ORRA_AE_INIT( 0.0f );
	float timeSec ORRA_AE_INIT( 0.0f );

	float worldMaxX ORRA_AE_INIT( 2000.0f );
	float worldMaxY ORRA_AE_INIT( 2000.0f );
	float worldMaxZ ORRA_AE_INIT( 6000.0f );
	float ambientTempK ORRA_AE_INIT( 288.15f );

	float upperPosChargeC ORRA_AE_INIT( 40.0f );
	float mainNegChargeC ORRA_AE_INIT( -40.0f );
	float lowerPosChargeC ORRA_AE_INIT( 4.0f );
	float relativeHumidity01 ORRA_AE_INIT( 0.70f );

	float upperPosAltM ORRA_AE_INIT( 9000.0f );
	float mainNegAltM ORRA_AE_INIT( 4500.0f );
	float lowerPosAltM ORRA_AE_INIT( 2000.0f );
	float breakdownThresholdKvPerM ORRA_AE_INIT( 350.0f );

	float stormCenterX ORRA_AE_INIT( 0.0f );
	float stormCenterY ORRA_AE_INIT( 0.0f );
	float chargeCoreRadiusM ORRA_AE_INIT( 850.0f );
	float coronaThresholdKvPerM ORRA_AE_INIT( 30.0f );

	float windX ORRA_AE_INIT( 0.0f );
	float windY ORRA_AE_INIT( 0.0f );
	float windZ ORRA_AE_INIT( 0.0f );
	float airPressurePa ORRA_AE_INIT( kAeStdAtmPa );

	uint32_t activeBoltCount ORRA_AE_INIT( 0u );
	uint32_t activeSegmentCount ORRA_AE_INIT( 0u );
	uint32_t activeWaveCount ORRA_AE_INIT( 0u );
	uint32_t flags ORRA_AE_INIT( kFieldUniformFlagEnabled | kFieldUniformFlagIncludeConductors |
								 kFieldUniformFlagEnableEchoes );
};
static_assert( sizeof( ElectricFieldUniforms ) == 128u,
			   "ElectricFieldUniforms ABI must be exactly 128 bytes" );

// Auxiliary GPU kernel I/O POD structs (exact sizes).

// 3D electric field grid cell output (16 bytes exact).
struct ElectricFieldGridSample {
	float fieldXKvPerM ORRA_AE_INIT( 0.0f );
	float fieldYKvPerM ORRA_AE_INIT( 0.0f );
	float fieldZKvPerM ORRA_AE_INIT( 0.0f );
	float potentialMV ORRA_AE_INIT( 0.0f );
};
static_assert( sizeof( ElectricFieldGridSample ) == 16u,
			   "ElectricFieldGridSample ABI must be exactly 16 bytes" );

// Evaluated per-segment plasma radiance output from lightningEvalChannelRadiance (32 bytes exact).
struct LightningSegmentRadianceGpu {
	float radianceR ORRA_AE_INIT( 0.0f );
	float radianceG ORRA_AE_INIT( 0.0f );
	float radianceB ORRA_AE_INIT( 0.0f );
	float luminousFluxLm ORRA_AE_INIT( 0.0f );
	float apparentRadiusM ORRA_AE_INIT( 0.0f );
	float temperatureK ORRA_AE_INIT( kAeRefTempKelvin );
	float currentEnvelope01 ORRA_AE_INIT( 0.0f );
	uint32_t boltId ORRA_AE_INIT( kAeInvalidBoltId );
};
static_assert( sizeof( LightningSegmentRadianceGpu ) == 32u,
			   "LightningSegmentRadianceGpu ABI must be exactly 32 bytes" );

// Batch query descriptor for thunderEvalListenerBatch (16 bytes exact).
struct ThunderListenerQueryGpu {
	float listenerX ORRA_AE_INIT( 0.0f );
	float listenerY ORRA_AE_INIT( 0.0f );
	float listenerZ ORRA_AE_INIT( 0.0f );
	float sampleTimeSec ORRA_AE_INIT( 0.0f );
};
static_assert( sizeof( ThunderListenerQueryGpu ) == 16u,
			   "ThunderListenerQueryGpu ABI must be exactly 16 bytes" );

// Kernel-specific parameter block for channel radiance & thunder acoustic passes (64 bytes exact).
struct LightningEvalParams {
	float evalTimeSec ORRA_AE_INIT( 0.0f );
	float groundPlaneZM ORRA_AE_INIT( 0.0f );
	float conductorRefHeightM ORRA_AE_INIT( 5.0f );
	float conductorRefGroundingOhm ORRA_AE_INIT( 100.0f );

	float bruceGoldeAlphaPerS ORRA_AE_INIT( 65.0f );
	float bruceGoldeBetaPerS ORRA_AE_INIT( 900.0f );
	float restrikeDecay ORRA_AE_INIT( 0.72f );
	float crackDispersionRangeM ORRA_AE_INIT( 450.0f );

	float plasmaCctMinK ORRA_AE_INIT( 12000.0f );
	float plasmaCctMaxK ORRA_AE_INIT( 25000.0f );
	float posSuperboltRefKA ORRA_AE_INIT( 180.0f );
	float channelPeakTempK ORRA_AE_INIT( 30000.0f );

	uint32_t listenerQueryCount ORRA_AE_INIT( 0u );
	uint32_t maxEchoesCap ORRA_AE_INIT( 4u );
	uint32_t reserved0 ORRA_AE_INIT( 0u );
	uint32_t reserved1 ORRA_AE_INIT( 0u );
};
static_assert( sizeof( LightningEvalParams ) == 64u, "LightningEvalParams ABI must be exactly 64 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<LightningConductorTarget> &&
			   std::is_standard_layout_v<LightningConductorTarget> );
static_assert( std::is_trivially_copyable_v<LightningSegmentGpu> &&
			   std::is_standard_layout_v<LightningSegmentGpu> );
static_assert( std::is_trivially_copyable_v<LightningBoltSummary> &&
			   std::is_standard_layout_v<LightningBoltSummary> );
static_assert( std::is_trivially_copyable_v<CoronaPreStrikeEvent> &&
			   std::is_standard_layout_v<CoronaPreStrikeEvent> );
static_assert( std::is_trivially_copyable_v<ThunderAcousticWave> &&
			   std::is_standard_layout_v<ThunderAcousticWave> );
static_assert( std::is_trivially_copyable_v<ThunderListenerSample> &&
			   std::is_standard_layout_v<ThunderListenerSample> );
static_assert( std::is_trivially_copyable_v<LightningStrikeCouplingPacket> &&
			   std::is_standard_layout_v<LightningStrikeCouplingPacket> );
static_assert( std::is_trivially_copyable_v<ElectricFieldUniforms> &&
			   std::is_standard_layout_v<ElectricFieldUniforms> );
static_assert( std::is_trivially_copyable_v<ElectricFieldGridSample> &&
			   std::is_standard_layout_v<ElectricFieldGridSample> );
static_assert( std::is_trivially_copyable_v<LightningSegmentRadianceGpu> &&
			   std::is_standard_layout_v<LightningSegmentRadianceGpu> );
static_assert( std::is_trivially_copyable_v<ThunderListenerQueryGpu> &&
			   std::is_standard_layout_v<ThunderListenerQueryGpu> );
static_assert( std::is_trivially_copyable_v<LightningEvalParams> &&
			   std::is_standard_layout_v<LightningEvalParams> );
#endif

// ============================================================================
// Portable Scalar Math Helpers (Bit-Consistent CPU <-> Metal 3.1)
// ============================================================================
namespace ae_detail {

ORRA_AE_NODISCARD inline float aeAbs( float x ) ORRA_AE_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::abs( x );
#else
	return std::fabs( x );
#endif
}

ORRA_AE_NODISCARD inline float aeMin( float a, float b ) ORRA_AE_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::min( a, b );
#else
	return std::min( a, b );
#endif
}

ORRA_AE_NODISCARD inline float aeMax( float a, float b ) ORRA_AE_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::max( a, b );
#else
	return std::max( a, b );
#endif
}

ORRA_AE_NODISCARD inline float aeClamp( float x, float lo, float hi ) ORRA_AE_NOEXCEPT {
	return aeMin( hi, aeMax( lo, x ) );
}

ORRA_AE_NODISCARD inline float aeSaturate( float x ) ORRA_AE_NOEXCEPT {
	return aeClamp( x, 0.0f, 1.0f );
}

ORRA_AE_NODISCARD inline float aeSqrt( float x ) ORRA_AE_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( metal::max( 0.0f, x ) );
#else
	return std::sqrt( std::max( 0.0f, x ) );
#endif
}

ORRA_AE_NODISCARD inline float aeExp( float x ) ORRA_AE_NOEXCEPT {
	const float c = aeClamp( x, -60.0f, 60.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( c );
#else
	return std::exp( c );
#endif
}

ORRA_AE_NODISCARD inline float aeLog( float x ) ORRA_AE_NOEXCEPT {
	const float s = aeMax( x, 1.0e-30f );
#ifdef __METAL_VERSION__
	return metal::precise::log( s );
#else
	return std::log( s );
#endif
}

ORRA_AE_NODISCARD inline float aeLog10( float x ) ORRA_AE_NOEXCEPT {
	const float s = aeMax( x, 1.0e-30f );
#ifdef __METAL_VERSION__
	return metal::precise::log10( s );
#else
	return std::log10( s );
#endif
}

ORRA_AE_NODISCARD inline float aePow( float base, float exponent ) ORRA_AE_NOEXCEPT {
	const float b = aeMax( base, 0.0f );
	if ( b <= 0.0f ) {
		return 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::pow( b, exponent );
#else
	return std::pow( b, exponent );
#endif
}

ORRA_AE_NODISCARD inline float aeSin( float x ) ORRA_AE_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_AE_NODISCARD inline float aeCos( float x ) ORRA_AE_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

ORRA_AE_NODISCARD inline float aeAtan2( float y, float x ) ORRA_AE_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

ORRA_AE_NODISCARD inline float aeAsin( float x ) ORRA_AE_NOEXCEPT {
	const float c = aeClamp( x, -1.0f, 1.0f );
#ifdef __METAL_VERSION__
	return metal::precise::asin( c );
#else
	return std::asin( c );
#endif
}

ORRA_AE_NODISCARD inline bool aeIsFinite( float x ) ORRA_AE_NOEXCEPT {
#ifdef __METAL_VERSION__
	return ( as_type<uint32_t>( x ) & 0x7F800000u ) != 0x7F800000u;
#else
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	return ( bits & 0x7F800000u ) != 0x7F800000u;
#endif
}

ORRA_AE_NODISCARD inline float aeMix( float a, float b, float t ) ORRA_AE_NOEXCEPT {
	ORRA_AE_NO_FP_CONTRACT
	return a + ( b - a ) * t;
}

ORRA_AE_NODISCARD inline float aeSmoothstep( float e0, float e1, float x ) ORRA_AE_NOEXCEPT {
	ORRA_AE_NO_FP_CONTRACT
	const float d = e1 - e0;
	if ( aeAbs( d ) <= 1.0e-7f ) {
		return ( x >= e1 ) ? 1.0f : 0.0f;
	}
	const float t = aeSaturate( ( x - e0 ) / d );
	return t * t * ( 3.0f - 2.0f * t );
}

ORRA_AE_NODISCARD inline uint32_t aeFieldCellIndex( uint32_t x, uint32_t y, uint32_t z, uint32_t dimX,
													uint32_t dimY ) ORRA_AE_NOEXCEPT {
	return ( z * dimY + y ) * dimX + x;
}

} // namespace ae_detail

// ============================================================================
// Portable Physics Functions (Identical CPU <-> Metal 3.1 Execution!)
// ============================================================================

// Thermodynamic speed of sound in air: c(T) = sqrt(gamma * R * T) (~340.285 m/s at 288.15 K).
ORRA_AE_NODISCARD inline float evalSpeedOfSoundMps( float ambientTempK ) ORRA_AE_NOEXCEPT {
	ORRA_AE_NO_FP_CONTRACT
	const float safeT = ae_detail::aeClamp( ambientTempK, 150.0f, 1200.0f );
	return ae_detail::aeSqrt( kAeDryAirGamma * kAeDryAirGasConstantJkgK * safeT );
}

// Effective dielectric breakdown electric field (kV/m) combining dry Paschen air density
// scaling (~3000 kV/m dry sea-level) with humid thundercloud RREA runaway threshold (~250-400 kV/m).
ORRA_AE_NODISCARD inline float evalEffectiveBreakdownKvPerM( float relativeHumidity01, float pressurePa,
															 float tempK, float dryThresholdKvPerM,
															 float runawayThresholdKvPerM ) ORRA_AE_NOEXCEPT {
	ORRA_AE_NO_FP_CONTRACT
	const float rh = ae_detail::aeSaturate( relativeHumidity01 );
	const float pRatio = ae_detail::aeClamp( pressurePa / kAeStdAtmPa, 0.1f, 3.0f );
	const float tRatio = kAeRefTempKelvin / ae_detail::aeClamp( tempK, 150.0f, 600.0f );
	const float densityScale = pRatio * tRatio;
	const float dryness = 1.0f - rh;
	const float baseKvM = runawayThresholdKvPerM + ( dryThresholdKvPerM - runawayThresholdKvPerM ) *
													   ( dryness * dryness );
	return ae_detail::aeMax( 20.0f, baseKvM * densityScale );
}

// Effective conductor tip field-enhancement factor beta_eff combining geometry (h / h_ref),
// material conductivity/sharpness (enhancementFactor), and earth grounding resistance (R_g).
ORRA_AE_NODISCARD inline float evalConductorEnhancementFactor( LightningConductorTarget cond,
															   float refHeightM,
															   float refGroundingOhm ) ORRA_AE_NOEXCEPT {
	ORRA_AE_NO_FP_CONTRACT
	const float excessMat = ae_detail::aeMax( 0.0f, cond.enhancementFactor - 1.0f );
	const float safeHRef = ae_detail::aeMax( refHeightM, 0.25f );
	const float safeRRef = ae_detail::aeMax( refGroundingOhm, 1.0f );
	const float heightFactor = 1.0f + ae_detail::aeMax( 0.0f, cond.tipHeightM ) / safeHRef;
	const float groundFactor = 1.0f / ( 1.0f + ae_detail::aeMax( 0.0f, cond.groundingResistanceOhm ) / safeRRef );
	const float wetBoost = ( ( cond.flags & kConductorFlagWetSurface ) != 0u ) ? 1.12f : 1.0f;
	const float groundedGain = ( ( cond.flags & kConductorFlagGrounded ) != 0u ) ? 1.0f : 0.45f;
	return 1.0f + excessMat * heightFactor * groundFactor * wetBoost * groundedGain;
}

// Pure Williams cumulonimbus tripole + conducting ground-plane image-charge solver.
// Returns ambient electric field E (kV/m) and electrostatic potential Phi (MV) at (xM, yM, zM).
ORRA_AE_NODISCARD inline ElectricFieldGridSample
evalTripoleAmbientFieldAt( ElectricFieldUniforms u, float groundPlaneZM, float xM, float yM,
						   float zM ) ORRA_AE_NOEXCEPT {
	ORRA_AE_NO_FP_CONTRACT
	const float coreRadius = ae_detail::aeMax( u.chargeCoreRadiusM, 10.0f );
	const float a2 = coreRadius * coreRadius;
	const float dx = xM - u.stormCenterX;
	const float dy = yM - u.stormCenterY;
	const float rHoriz2 = dx * dx + dy * dy;

	const float charges[3] = { u.upperPosChargeC, u.mainNegChargeC, u.lowerPosChargeC };
	const float alts[3] = { u.upperPosAltM, u.mainNegAltM, u.lowerPosAltM };

	float exVm = 0.0f;
	float eyVm = 0.0f;
	float ezVm = 0.0f;
	float phiV = 0.0f;

	for ( uint32_t i = 0u; i < 3u; ++i ) {
		const float q = charges[i];
		const float zc = alts[i];
		const float zImg = 2.0f * groundPlaneZM - zc;

		const float dzReal = zM - zc;
		const float dzImg = zM - zImg;

		const float d2Real = rHoriz2 + dzReal * dzReal + a2;
		const float d2Img = rHoriz2 + dzImg * dzImg + a2;

		const float invRReal = 1.0f / ae_detail::aeSqrt( d2Real );
		const float invRImg = 1.0f / ae_detail::aeSqrt( d2Img );
		const float invR3Real = invRReal / d2Real;
		const float invR3Img = invRImg / d2Img;

		const float kq = kAeCoulombConstantNm2C2 * q;
		phiV += kq * ( invRReal - invRImg );
		exVm += kq * dx * ( invR3Real - invR3Img );
		eyVm += kq * dy * ( invR3Real - invR3Img );
		ezVm += kq * ( dzReal * invR3Real - dzImg * invR3Img );
	}

	ElectricFieldGridSample s;
	s.fieldXKvPerM = exVm * 1.0e-3f;
	s.fieldYKvPerM = eyVm * 1.0e-3f;
	s.fieldZKvPerM = ezVm * 1.0e-3f;
	s.potentialMV = phiV * 1.0e-6f;
	return s;
}

// Evaluates full electric field including local induced field intensification around active
// grounded conductors (identical on CPU and Metal 3.1 compute grid!).
ORRA_AE_NODISCARD inline ElectricFieldGridSample
evalElectricFieldWithConductors( ElectricFieldUniforms u,
								 ORRA_AE_DEV_PTR LightningConductorTarget* conductors,
								 float groundPlaneZM, float conductorRefHeightM,
								 float conductorRefGroundingOhm, float xM, float yM,
								 float zM ) ORRA_AE_NOEXCEPT {
	ORRA_AE_NO_FP_CONTRACT
	ElectricFieldGridSample sample = evalTripoleAmbientFieldAt( u, groundPlaneZM, xM, yM, zM );
	if ( ( u.flags & kFieldUniformFlagIncludeConductors ) == 0u || u.activeConductorCount == 0u ) {
		return sample;
	}

	const float baseEx = sample.fieldXKvPerM;
	const float baseEy = sample.fieldYKvPerM;
	const float baseEz = sample.fieldZKvPerM;
	const float baseMag = ae_detail::aeSqrt( baseEx * baseEx + baseEy * baseEy + baseEz * baseEz );
	if ( baseMag <= 1.0e-6f ) {
		return sample;
	}
	const float polaritySign = ( baseEz >= 0.0f ) ? 1.0f : -1.0f;

	for ( uint32_t i = 0u; i < u.activeConductorCount; ++i ) {
		const LightningConductorTarget cond = conductors[i];
		if ( ( cond.flags & kConductorFlagActive ) == 0u ) {
			continue;
		}
		const float beta = evalConductorEnhancementFactor( cond, conductorRefHeightM, conductorRefGroundingOhm );
		const float excessBeta = ae_detail::aeMax( 0.0f, beta - 1.0f );
		if ( excessBeta <= 1.0e-4f ) {
			continue;
		}

		const float tipZ = cond.worldZ + ae_detail::aeMax( 0.0f, cond.tipHeightM );
		const float rx = xM - cond.worldX;
		const float ry = yM - cond.worldY;
		const float rz = zM - tipZ;
		const float charScale = ae_detail::aeMax( 4.0f, cond.tipHeightM * 0.5f );
		const float r2 = rx * rx + ry * ry + rz * rz + charScale * charScale;
		const float falloff = ( charScale * charScale * charScale ) / ( r2 * ae_detail::aeSqrt( r2 ) );

		// Induced tip field concentrates vertically above tip and pulls field lines radially toward tip.
		const float boostMag = baseMag * excessBeta * falloff;
		const float invDist = 1.0f / ae_detail::aeSqrt( r2 );
		sample.fieldXKvPerM += boostMag * ( -rx * invDist * 0.35f );
		sample.fieldYKvPerM += boostMag * ( -ry * invDist * 0.35f );
		sample.fieldZKvPerM += boostMag * polaritySign;
		// Grounded tip pulls local potential slightly toward 0 V.
		sample.potentialMV *= ( 1.0f - 0.35f * ae_detail::aeSaturate( falloff ) );
	}
	return sample;
}

// Evaluates exact enhanced electric field magnitude (kV/m) directly at a conductor's tip apex.
ORRA_AE_NODISCARD inline float evalConductorTipFieldKvPerM( ElectricFieldUniforms u,
															LightningConductorTarget cond,
															float groundPlaneZM, float refHeightM,
															float refGroundingOhm ) ORRA_AE_NOEXCEPT {
	ORRA_AE_NO_FP_CONTRACT
	const float tipZ = cond.worldZ + ae_detail::aeMax( 0.0f, cond.tipHeightM );
	const ElectricFieldGridSample amb =
		evalTripoleAmbientFieldAt( u, groundPlaneZM, cond.worldX, cond.worldY, tipZ );
	const float ambMag = ae_detail::aeSqrt( amb.fieldXKvPerM * amb.fieldXKvPerM +
											amb.fieldYKvPerM * amb.fieldYKvPerM +
											amb.fieldZKvPerM * amb.fieldZKvPerM );
	const float beta = evalConductorEnhancementFactor( cond, refHeightM, refGroundingOhm );
	return ambMag * beta;
}

// Double-exponential single-stroke visual persistence envelope (Bruce-Golde functional form,
// normalized to exact peak = 1.0; default alpha/beta represent millisecond-scale optical plasma
// decay rather than raw microsecond electrical current constants):
//   f(tau) = (exp(-alpha*tau) - exp(-beta*tau)) / peak_norm,  beta > alpha > 0.
ORRA_AE_NODISCARD inline float evalBruceGoldeNormalized( float tauSec, float alphaPerS,
														 float betaPerS ) ORRA_AE_NOEXCEPT {
	ORRA_AE_NO_FP_CONTRACT
	if ( tauSec <= 0.0f ) {
		return 0.0f;
	}
	const float a = ae_detail::aeMax( alphaPerS, 1.0e-3f );
	const float b = ae_detail::aeMax( betaPerS, a + 1.0e-2f );
	const float tPeak = ae_detail::aeLog( b / a ) / ( b - a );
	const float peakVal = ae_detail::aeExp( -a * tPeak ) - ae_detail::aeExp( -b * tPeak );
	const float raw = ae_detail::aeExp( -a * tauSec ) - ae_detail::aeExp( -b * tauSec );
	if ( peakVal <= 1.0e-9f ) {
		return 0.0f;
	}
	return ae_detail::aeSaturate( raw / peakVal );
}

// Multi-stroke return-stroke flicker envelope combining primary return stroke + dart-leader
// restrikes (1..6 strokes separated by interStrokeDelaySec).
ORRA_AE_NODISCARD inline float evalMultiStrokeEnvelope01( float elapsedSec, uint32_t returnStrokeCount,
														  float interStrokeDelaySec, float alphaPerS,
														  float betaPerS,
														  float restrikeDecay ) ORRA_AE_NOEXCEPT {
	ORRA_AE_NO_FP_CONTRACT
	if ( elapsedSec < 0.0f || returnStrokeCount == 0u ) {
		return 0.0f;
	}
	const float safeDelay = ae_detail::aeMax( interStrokeDelaySec, 0.005f );
	const float decay = ae_detail::aeClamp( restrikeDecay, 0.1f, 1.0f );
	const uint32_t clampedStrokes = ( returnStrokeCount > 12u ) ? 12u : returnStrokeCount;

	float sum = 0.0f;
	float strokeAmp = 1.0f;
	for ( uint32_t s = 0u; s < clampedStrokes; ++s ) {
		const float tau = elapsedSec - float( s ) * safeDelay;
		if ( tau > 0.0f ) {
			sum += strokeAmp * evalBruceGoldeNormalized( tau, alphaPerS, betaPerS );
		}
		strokeAmp *= decay;
	}
	return ae_detail::aeSaturate( sum );
}

// Portable blue-white plasma blackbody linear RGB tint (12,000 K - 25,000 K), Y-normalized.
inline void evalPlasmaBlackbodyTintRgb( float colorTempK, ORRA_AE_THREAD float& outR,
										ORRA_AE_THREAD float& outG,
										ORRA_AE_THREAD float& outB ) ORRA_AE_NOEXCEPT {
	ORRA_AE_NO_FP_CONTRACT
	const float t = ae_detail::aeClamp( colorTempK, 6500.0f, 35000.0f );
	// Smooth analytical fit to Planckian locus from 6500 K (white) to 30,000 K (ionized blue-white).
	const float u = ae_detail::aeSaturate( ( t - 6500.0f ) / ( 30000.0f - 6500.0f ) );
	const float r = ae_detail::aeMix( 1.00f, 0.62f, ae_detail::aePow( u, 0.65f ) );
	const float g = ae_detail::aeMix( 1.00f, 0.78f, ae_detail::aePow( u, 0.72f ) );
	const float b = 1.00f;
	const float lum = ae_detail::aeMax( 0.2126f * r + 0.7152f * g + 0.0722f * b, 1.0e-5f );
	outR = r / lum;
	outG = g / lum;
	outB = b / lum;
}

// Portable per-segment optical plasma radiance evaluation (identical CPU <-> Metal 3.1).
ORRA_AE_NODISCARD inline LightningSegmentRadianceGpu
evalSegmentRadiance( LightningSegmentGpu seg, ORRA_AE_DEV_PTR LightningBoltSummary* bolts,
					 uint32_t activeBoltCount, LightningEvalParams evalP,
					 float ambientTempK ) ORRA_AE_NOEXCEPT {
	ORRA_AE_NO_FP_CONTRACT
	LightningSegmentRadianceGpu out;
	out.radianceR = 0.0f;
	out.radianceG = 0.0f;
	out.radianceB = 0.0f;
	out.luminousFluxLm = 0.0f;
	out.apparentRadiusM = seg.channelRadiusM;
	out.temperatureK = ambientTempK;
	out.currentEnvelope01 = 0.0f;
	out.boltId = seg.boltId;

	if ( ( seg.flags & kSegmentFlagActive ) == 0u || seg.boltId == kAeInvalidBoltId ) {
		return out;
	}

	// Find owning bolt summary.
	bool found = false;
	LightningBoltSummary bolt;
	bolt.boltId = kAeInvalidBoltId;
	bolt.startTimeSec = 0.0f;
	bolt.durationSec = 0.0f;
	bolt.returnStrokeCount = 0u;
	bolt.interStrokeDelaySec = 0.05f;
	bolt.peakCurrentKA = 0.0f;
	bolt.channelTempK = ambientTempK;
	bolt.luminousIntensityCd = 0.0f;
	bolt.originX = 0.0f;
	bolt.originY = 0.0f;
	bolt.originZ = 0.0f;
	bolt.strikeX = 0.0f;
	bolt.strikeY = 0.0f;
	bolt.strikeZ = 0.0f;
	bolt.kind = kBoltCloudToGroundNeg;
	bolt.blastEnergyJ = 0.0f;
	bolt.empPeakVPerM = 0.0f;
	bolt.currentEnvelope01 = 0.0f;
	bolt.targetConductorIndex = kAeInvalidConductorIndex;
	bolt.segmentOffset = 0u;
	bolt.segmentCount = 0u;
	bolt.chargeTransferredC = 0.0f;
	bolt.channelLengthM = 0.0f;
	bolt.flags = kBoltFlagNone;

	for ( uint32_t b = 0u; b < activeBoltCount; ++b ) {
		if ( bolts[b].boltId == seg.boltId ) {
			bolt = bolts[b];
			found = true;
			break;
		}
	}
	if ( !found ) {
		return out;
	}

	const float elapsed = evalP.evalTimeSec - bolt.startTimeSec;
	if ( elapsed < 0.0f || elapsed > bolt.durationSec ) {
		return out;
	}

	// Main trunk receives full return-stroke brightness; forked stepped-leader branches decay faster.
	// Align creation-frame (elapsed <= 1e-5 s) radiance with host step() cloud flash envelope (1.0).
	const float env = ( elapsed <= 1.0e-5f )
						  ? 1.0f
						  : evalMultiStrokeEnvelope01( elapsed, bolt.returnStrokeCount, bolt.interStrokeDelaySec,
													   evalP.bruceGoldeAlphaPerS, evalP.bruceGoldeBetaPerS,
													   evalP.restrikeDecay );
	const float branchAtten = ( seg.branchGeneration == 0u )
								  ? 1.0f
								  : ae_detail::aePow( 0.52f, float( seg.branchGeneration ) ) *
										ae_detail::aeExp( -elapsed * 12.0f * float( seg.branchGeneration ) );
	const float effEnv = ae_detail::aeSaturate( env * branchAtten );

	const float peakTempK = ae_detail::aeMax( ambientTempK, seg.opticalTempFactor * kAeOpticalRefTempKelvin );
	const float liveTempK = ambientTempK + ( peakTempK - ambientTempK ) * ae_detail::aePow( effEnv, 0.45f );

	const float superNorm =
		ae_detail::aeSaturate( seg.peakCurrentKA / ae_detail::aeMax( evalP.posSuperboltRefKA, 10.0f ) );
	const float cctK = ae_detail::aeMix( evalP.plasmaCctMinK, evalP.plasmaCctMaxK, superNorm );

	float tintR = 1.0f;
	float tintG = 1.0f;
	float tintB = 1.0f;
	evalPlasmaBlackbodyTintRgb( cctK, tintR, tintG, tintB );

	const float dx = seg.endX - seg.startX;
	const float dy = seg.endY - seg.startY;
	const float dz = seg.endZ - seg.startZ;
	const float segLenM = ae_detail::aeSqrt( dx * dx + dy * dy + dz * dz );

	// Radiance scales with thermal channel emission & current density.
	const float tempNorm = ae_detail::aeMax( 0.0f, ( liveTempK - ambientTempK ) / kAeOpticalRefTempKelvin );
	const float radScale = effEnv * ( 8000.0f + 120000.0f * tempNorm * tempNorm ) *
						   ae_detail::aePow( ae_detail::aeMax( seg.peakCurrentKA, 1.0f ) / 30.0f, 0.85f );

	out.radianceR = tintR * radScale;
	out.radianceG = tintG * radScale;
	out.radianceB = tintB * radScale;
	out.apparentRadiusM = seg.channelRadiusM * ( 1.0f + 1.8f * effEnv );
	// Cylindrical emitting area * pi * luminance -> luminous flux (lm).
	out.luminousFluxLm = kAeTwoPi * out.apparentRadiusM * ae_detail::aeMax( segLenM, 0.1f ) * kAePi * radScale;
	out.temperatureK = liveTempK;
	out.currentEnvelope01 = effEnv;
	return out;
}

// ISO 9613-1 frequency-dependent atmospheric acoustic attenuation coefficient alpha(f) in Np/m.
ORRA_AE_NODISCARD inline float evalIso9613AbsorptionNpPerM( float freqHz, float tempK, float pressurePa,
															float relativeHumidity01 ) ORRA_AE_NOEXCEPT {
	ORRA_AE_NO_FP_CONTRACT
	const float f = ae_detail::aeMax( freqHz, 1.0f );
	const float T = ae_detail::aeClamp( tempK, 200.0f, 360.0f );
	const float pRatio = ae_detail::aeClamp( pressurePa / kAeStdAtmPa, 0.2f, 2.5f );
	const float tRatio = T / kAeRefTempKelvin;
	const float rhPercent = ae_detail::aeSaturate( relativeHumidity01 ) * 100.0f;

	// ISO 9613-1 saturation vapor pressure ratio (psat / p0) and molar concentration h (%).
	const float cSat = -6.8346f * ae_detail::aePow( kAeTriplePointKelvin / T, 1.261f ) + 4.6151f;
	const float psatOverP0 = ae_detail::aePow( 10.0f, cSat );
	const float h = rhPercent * psatOverP0 / pRatio;

	// Oxygen & nitrogen vibrational relaxation frequencies (Hz).
	const float frO = pRatio * ( 24.0f + 4.04e4f * h * ( 0.02f + h ) / ( 0.391f + h ) );
	const float frN = pRatio * ae_detail::aePow( tRatio, -0.5f ) *
					  ( 9.0f + 280.0f * h * ae_detail::aeExp( -4.170f * ( ae_detail::aePow( tRatio, -0.3333333f ) - 1.0f ) ) );

	const float f2 = f * f;
	const float termClassical = 1.84e-11f * ( 1.0f / pRatio ) * ae_detail::aeSqrt( tRatio );
	const float termO2 = 0.01275f * ae_detail::aeExp( -2239.1f / T ) / ( frO + f2 / ae_detail::aeMax( frO, 1.0e-3f ) );
	const float termN2 = 0.1068f * ae_detail::aeExp( -3352.0f / T ) / ( frN + f2 / ae_detail::aeMax( frN, 1.0e-3f ) );
	const float alphaNpM = f2 * ( termClassical + ae_detail::aePow( tRatio, -2.5f ) * ( termO2 + termN2 ) );
	return ae_detail::aeMax( 0.0f, alphaNpM );
}

// Evaluates nonlinear acoustic thunder pressure, HF crack vs LF rumble envelopes, perceived SPL (dB),
// and energy-weighted arrival azimuth/elevation at one 3D listener query (identical CPU <-> Metal 3.1!).
ORRA_AE_NODISCARD inline ThunderListenerSample
evalThunderAtListener( ElectricFieldUniforms u, ORRA_AE_DEV_PTR ThunderAcousticWave* waves,
					   uint32_t activeWaveCount, LightningEvalParams evalP,
					   ThunderListenerQueryGpu query ) ORRA_AE_NOEXCEPT {
	ORRA_AE_NO_FP_CONTRACT
	ThunderListenerSample out;
	out.instantaneousPressurePa = 0.0f;
	out.crackHfEnvelope01 = 0.0f;
	out.rumbleLfEnvelope01 = 0.0f;
	out.perceivedSplDb = 0.0f;
	out.arrivalAzimuthRad = 0.0f;
	out.arrivalElevationRad = 0.0f;
	out.activeWaveCount = 0u;
	out.distanceM = 0.0f;

	if ( activeWaveCount == 0u ) {
		return out;
	}

	const bool echoesEnabled = ( ( u.flags & kFieldUniformFlagEnableEchoes ) != 0u ) && ( evalP.maxEchoesCap > 0u );
	const float crackDispRange = ae_detail::aeMax( evalP.crackDispersionRangeM, 25.0f );

	float pressureSumPa = 0.0f;
	float acousticEnergySqPa2 = 0.0f;
	float crackAccum = 0.0f;
	float rumbleAccum = 0.0f;
	float dirWeightSum = 0.0f;
	float dirXSum = 0.0f;
	float dirYSum = 0.0f;
	float dirZSum = 0.0f;
	uint32_t hitCount = 0u;
	float minDistM = 1.0e30f;

	for ( uint32_t i = 0u; i < activeWaveCount; ++i ) {
		const ThunderAcousticWave w = waves[i];
		if ( ( w.flags & kThunderFlagActive ) == 0u ) {
			continue;
		}
		const float dx = w.sourceX - query.listenerX;
		const float dy = w.sourceY - query.listenerY;
		const float dz = w.sourceZ - query.listenerZ;
		const float distM = ae_detail::aeMax( ae_detail::aeSqrt( dx * dx + dy * dy + dz * dz ), 1.0f );
		const float cSound = ae_detail::aeMax( w.speedOfSoundMps, 100.0f );
		const float directArrivalSec = w.emissionTimeSec + distM / cSound;

		// Few (1969) weak-shock N-wave period lengthening + finite-segment acoustic aperture transit time.
		const float distRatio10 = ae_detail::aeMax( distM, 10.0f ) * 0.1f;
		const float tNWave = ae_detail::aeMax( w.nWaveDurationSec, 0.02f ) * ae_detail::aePow( distRatio10, 0.35f );
		const float segTransitSec = ae_detail::aeMax( w.segmentLengthM, 5.0f ) / cSound;
		const float effDurationSec = ae_detail::aeMax( tNWave, segTransitSec );

		// Weak-shock cylindrical/spherical geometric spreading from 10 m reference.
		const float geomAtten = ae_detail::aePow( 10.0f / ae_detail::aeMax( distM, 10.0f ), 1.05f );
		const float basePeakPa = w.nWaveOverpressureAt10mPa * geomAtten;

		// ISO 9613-1 atmospheric absorption at crack (HF) and rumble (LF) characteristic frequencies.
		const float alphaHf = evalIso9613AbsorptionNpPerM( w.dominantCrackFreqHz, u.ambientTempK,
														   u.airPressurePa, u.relativeHumidity01 );
		const float alphaLf = evalIso9613AbsorptionNpPerM( w.lowPassRumbleCutoffHz, u.ambientTempK,
														   u.airPressurePa, u.relativeHumidity01 );
		// High-frequency shock steepness disperses into rounded rumble beyond crackDispersionRangeM.
		const float hfTrans = ae_detail::aeExp( -alphaHf * distM ) * ae_detail::aeExp( -distM / crackDispRange );
		const float lfTrans = ae_detail::aeExp( -alphaLf * distM );

		// Direct wave arrival evaluation.
		const float tauDirect = query.sampleTimeSec - directArrivalSec;
		const float directWindowSec = effDurationSec * 1.6f;
		bool contributed = false;

		if ( tauDirect > 0.0f && tauDirect < directWindowSec ) {
			const float uPhase = tauDirect / effDurationSec;
			// Smooth N-wave bipolar shape over [0..1] + damped turbulent pressure tail over [1..1.6].
			float waveShape = 0.0f;
			float envShape = 0.0f;
			if ( uPhase <= 1.0f ) {
				const float leadIn = ae_detail::aeSmoothstep( 0.0f, 0.08f, uPhase );
				const float tailOut = 1.0f - ae_detail::aeSmoothstep( 0.92f, 1.0f, uPhase );
				waveShape = leadIn * tailOut * ( 1.0f - 2.0f * uPhase );
				envShape = leadIn * ( 0.45f + 0.55f * ae_detail::aeExp( -2.2f * uPhase ) );
			} else {
				const float tailU = ( uPhase - 1.0f ) / 0.6f;
				const float decayTail = ae_detail::aeExp( -3.5f * tailU );
				waveShape = -0.25f * decayTail * ae_detail::aeCos( kAeTwoPi * 1.5f * tailU );
				envShape = 0.25f * decayTail;
			}

			// Crack peaks sharply on the leading shock front; rumble sustains through the full segment transit.
			const float crackLead = ae_detail::aeExp( -4.0f * uPhase ) * ae_detail::aeSmoothstep( 0.0f, 0.05f, uPhase );
			const float pBand = basePeakPa * ( 0.55f * hfTrans + 0.45f * lfTrans );
			const float pInst = pBand * waveShape;
			const float pEnv = pBand * envShape;

			if ( pEnv > 1.0e-7f ) {
				pressureSumPa += pInst;
				acousticEnergySqPa2 += pEnv * pEnv;

				const float normRef = 1.0f / 40.0f;
				crackAccum += ( basePeakPa * hfTrans * crackLead * 1.35f ) * normRef;
				rumbleAccum += ( basePeakPa * lfTrans * envShape * 0.95f ) * normRef;

				const float wDir = pEnv * pEnv + 1.0e-9f;
				const float invD = 1.0f / distM;
				dirWeightSum += wDir;
				dirXSum += wDir * ( dx * invD );
				dirYSum += wDir * ( dy * invD );
				dirZSum += wDir * ( dz * invD );
				contributed = true;
			}
		}

		// Configurable terrain / canyon echo reflections (preferentially low-pass filtered!).
		if ( echoesEnabled && w.echoCount > 0u && w.terrainEchoAttenuation > 1.0e-4f && w.echoDelaySec > 1.0e-4f ) {
			const uint32_t effEchoCount = ( w.echoCount < evalP.maxEchoesCap ) ? w.echoCount : evalP.maxEchoesCap;
			float echoGain = ae_detail::aeSaturate( w.terrainEchoAttenuation );
			for ( uint32_t e = 1u; e <= effEchoCount; ++e ) {
				const float echoLag = float( e ) * w.echoDelaySec * ( 1.0f + 0.15f * float( e ) );
				const float tauEcho = query.sampleTimeSec - ( directArrivalSec + echoLag );
				const float echoDur = effDurationSec * ( 1.35f + 0.35f * float( e ) );
				if ( tauEcho > 0.0f && tauEcho < echoDur ) {
					const float ue = tauEcho / echoDur;
					const float envE = ae_detail::aeSmoothstep( 0.0f, 0.15f, ue ) *
									   ( 1.0f - ae_detail::aeSmoothstep( 0.70f, 1.0f, ue ) );
					const float pEchoPeak = basePeakPa * lfTrans * echoGain * 0.75f;
					const float pEchoInst = pEchoPeak * envE * ae_detail::aeSin( kAeTwoPi * ( 1.25f * ue + 0.17f * float( e ) ) );
					const float pEchoEnv = pEchoPeak * envE;

					if ( pEchoEnv > 1.0e-7f ) {
						pressureSumPa += pEchoInst;
						acousticEnergySqPa2 += pEchoEnv * pEchoEnv;
						rumbleAccum += ( pEchoEnv * 1.15f ) * ( 1.0f / 40.0f );
						crackAccum += ( pEchoEnv * hfTrans * 0.12f ) * ( 1.0f / 40.0f );

						const float wDir = 0.35f * pEchoEnv * pEchoEnv;
						const float invD = 1.0f / distM;
						dirWeightSum += wDir;
						dirXSum += wDir * ( dx * invD );
						dirYSum += wDir * ( dy * invD );
						dirZSum += wDir * ( dz * invD * 0.3f );
						contributed = true;
					}
				}
				echoGain *= ae_detail::aeSaturate( w.terrainEchoAttenuation );
			}
		}

		if ( contributed ) {
			++hitCount;
			if ( distM < minDistM ) {
				minDistM = distM;
			}
		}
	}

	if ( hitCount == 0u ) {
		return out;
	}

	const float rmsPa = ae_detail::aeSqrt( acousticEnergySqPa2 );
	out.instantaneousPressurePa = pressureSumPa;
	// Soft logarithmic/hyperbolic saturation to preserve dynamic contrast between near and far strikes.
	out.crackHfEnvelope01 = crackAccum / ( 1.0f + crackAccum );
	out.rumbleLfEnvelope01 = rumbleAccum / ( 1.0f + rumbleAccum );
	out.perceivedSplDb = ( rmsPa > kAeAcousticRefPa )
							 ? ( 20.0f * ae_detail::aeLog10( rmsPa / kAeAcousticRefPa ) )
							 : 0.0f;
	out.activeWaveCount = hitCount;
	out.distanceM = minDistM;

	if ( dirWeightSum > 1.0e-12f ) {
		const float invW = 1.0f / dirWeightSum;
		const float vx = dirXSum * invW;
		const float vy = dirYSum * invW;
		const float vz = dirZSum * invW;
		const float vLen = ae_detail::aeSqrt( vx * vx + vy * vy + vz * vz );
		if ( vLen > 1.0e-6f ) {
			out.arrivalAzimuthRad = ae_detail::aeAtan2( vy / vLen, vx / vLen );
			out.arrivalElevationRad = ae_detail::aeAsin( ae_detail::aeClamp( vz / vLen, -1.0f, 1.0f ) );
		}
	}
	return out;
}

} // namespace weather
} // namespace world
} // namespace engine

#undef ORRA_AE_CONST
#undef ORRA_AE_INIT
#undef ORRA_AE_THREAD
#undef ORRA_AE_DEV_PTR
#undef ORRA_AE_NOEXCEPT
#undef ORRA_AE_NODISCARD
#undef ORRA_AE_NO_FP_CONTRACT

#endif // ORRA_ENGINE_WORLD_WEATHER_FRONTIER_ATMOSPHERIC_ELECTRICITY_AND_THUNDER_H_INCLUDED
