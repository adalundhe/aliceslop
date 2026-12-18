#pragma once
#ifndef ORRA_ENGINE_SHADERS_FRONTIER_TBDR_WAVE_COMPACTION_SER_AND_CROSS_PHYSICS_OPTICS_H_INCLUDED
#define ORRA_ENGINE_SHADERS_FRONTIER_TBDR_WAVE_COMPACTION_SER_AND_CROSS_PHYSICS_OPTICS_H_INCLUDED

// ============================================================================
// OrraShader Wave 4D: TbdrWaveCompactionSerAndCrossPhysicsOptics.h
//
// Shared Dual C++20 / Objective-C++ / Metal 3.1 POD ABI & Exact-Parity Math:
//   1. Apple Silicon TBDR 8x8 Tile-Binned Material Wave Compaction (Software
//      Shader Execution Reordering / SER) + On-Chip <= 32 KiB Tile Imageblock
//      SRAM VisBuffer Shading + Metal 3.1 MTLVisibleFunctionTable Dispatch +
//      Inline Metal 3.1 raytracing::intersector<triangle_data> Micro-Shadows
//      & Micro-Reflections.
//   2. Live Cross-Physics Optical Coupler:
//      - Thermal Temper-Color Oxidation (Arrhenius parabolic Fe3O4 growth ->
//        16-point CIE 1931 spectral Airy multi-beam thin-film interference)
//      - Photoelastic Stress-Fringe Birefringence (Maxwell stress-optic law
//        under crossed polarizers -> spectral rainbow fringes)
//      - Acoustic Modal Micro-Ripple Shimmer (capillary/flexural modal normal
//        perturbation + Kaplanyan/Toksvig micro-slope specular shimmer)
//      - Dielectric Corona & Arc UV Emission + Donaldson UV-to-visible Stokes
//        fluorescence boost (strictly zero at or below breakdown field)
//
// Compiles cleanly under:
//   - C++20:         -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -Wall -Wextra -Werror
//   - Metal 3.1:     -std=metal3.1 -Wall -Werror
//
// 100% Engine-generic. Zero game-domain includes, symbols, or identifiers.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_SER_CONST static constant constexpr
#define ORRA_SER_INLINE inline
#define ORRA_SER_THREAD thread
#define ORRA_SER_DEVICE device
#define ORRA_SER_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_SER_CONST inline constexpr
#define ORRA_SER_INLINE inline
#define ORRA_SER_THREAD
#define ORRA_SER_DEVICE
#ifdef __clang__
#define ORRA_SER_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_SER_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace shaders {
namespace frontier {

#ifdef __METAL_VERSION__
using SerF2 = metal::float2;
using SerF3 = metal::float3;
using SerF4 = metal::float4;
using SerU2 = metal::uint2;
using SerU4 = metal::uint4;
#else
using SerF2 = simd_float2;
using SerF3 = simd_float3;
using SerF4 = simd_float4;
using SerU2 = simd_uint2;
using SerU4 = simd_uint4;
#endif

// ============================================================================
// 1. Immutable Architecture, TBDR SRAM Budget & Physical Constants
// ============================================================================

ORRA_SER_CONST uint32_t kSerTileDimPx = 8u;
ORRA_SER_CONST uint32_t kSerTilePixelCount = kSerTileDimPx * kSerTileDimPx; // 64 pixels per 8x8 tile
ORRA_SER_CONST uint32_t kSerMaxMaterialClasses = 16u;
ORRA_SER_CONST uint32_t kSerSimdWidth = 32u; // Apple Silicon SIMDgroup width
ORRA_SER_CONST uint32_t kSerPrefixBlockTiles = 256u; // 256 tiles per parallel prefix-sum TG (8 SIMD groups)
ORRA_SER_CONST uint32_t kSerPrefixSimdGroups = kSerPrefixBlockTiles / kSerSimdWidth; // 8 SIMD groups per TG
ORRA_SER_CONST uint32_t kSerVftArchetypeCount = 6u;
ORRA_SER_CONST uint32_t kSerInvalidCrossPhysicsIdx = 0xFFFFFFFFu;
ORRA_SER_CONST uint32_t kSerMaxTileImageblockBudgetBytes = 32768u; // 32 KiB Apple Silicon TBDR SRAM cap

// Mathematical & CIE 1931 2-degree spectral constants (Wyman-Sloan-Shirley JCGT 2013).
ORRA_SER_CONST float kSerPi = 3.14159265358979323846f;
ORRA_SER_CONST float kSerTwoPi = 6.28318530717958647692f;
ORRA_SER_CONST float kSerInvPi = 0.31830988618379067154f;
ORRA_SER_CONST float kSerLambdaMinNm = 380.0f;
ORRA_SER_CONST float kSerLambdaMaxNm = 780.0f;
ORRA_SER_CONST float kSerLambdaSpanNm = 400.0f;
ORRA_SER_CONST uint32_t kSerSpectralBins = 16u;
ORRA_SER_CONST float kSerCie16IntX = 106.63795844f;
ORRA_SER_CONST float kSerCie16IntY = 106.90808311f;
ORRA_SER_CONST float kSerCie16IntZ = 105.64308841f;

// Metallurgical Arrhenius Fe3O4 temper-oxide reference constants (calibrated to
// bright silver -> straw 220C (~31nm) -> violet 280C (~43nm) -> peacock blue 310C (~50nm) -> grey-blue 360C (~61nm)).
ORRA_SER_CONST float kSerZeroCelsiusK = 273.15f;
ORRA_SER_CONST float kSerTemperOnsetC = 170.0f;
ORRA_SER_CONST float kSerTemperPreExpNm2PerS = 7020.0f;
ORRA_SER_CONST float kSerTemperActivationK = 3000.0f;
ORRA_SER_CONST float kSerDefaultOxideIor = 2.40f;
ORRA_SER_CONST float kSerDefaultSteelIorN = 2.48f;
ORRA_SER_CONST float kSerDefaultSteelIorK = 3.43f;
ORRA_SER_CONST float kSerMaxOxideThicknessNm = 1200.0f;

// Dielectric corona & Donaldson fluorescence physical defaults.
ORRA_SER_CONST float kSerDefaultAirBreakdownVm = 3.0e6f;
ORRA_SER_CONST float kSerCoronaHumidityCoeff = 0.18f;

// ============================================================================
// 2. Enumerations & Bit Flags
// ============================================================================

enum MaterialWaveClass : uint32_t {
	kMatClassDielectric = 0u,
	kMatClassAnisotropicMetal = 1u,
	kMatClassThinFilmIridescent = 2u,
	kMatClassSubsurfaceOrganic = 3u,
	kMatClassWetDecayedStone = 4u,
	kMatClassEmissiveCorona = 5u,
};

enum VisSampleFlags : uint32_t {
	kVisSampleFlagNone = 0u,
	kVisSampleFlagValid = 1u << 0u,
	kVisSampleFlagReceiveShadow = 1u << 1u,
	kVisSampleFlagCrossPhysics = 1u << 2u,
	kVisSampleFlagMicroReflect = 1u << 3u,
};

enum WaveCompactionFlags : uint32_t {
	kSerFlagNone = 0u,
	kSerFlagEnableRtShadow = 1u << 0u,
	kSerFlagEnableRtMicroReflect = 1u << 1u,
	kSerFlagEnableCrossPhysics = 1u << 2u,
	kSerFlagEnableVftDispatch = 1u << 3u,
	kSerFlagDefault = kSerFlagEnableRtShadow | kSerFlagEnableRtMicroReflect |
					  kSerFlagEnableCrossPhysics | kSerFlagEnableVftDispatch,
};

enum CrossPhysicsCouplingFlags : uint32_t {
	kCrossPhysNone = 0u,
	kCrossPhysThermalTemper = 1u << 0u,
	kCrossPhysPhotoelasticStress = 1u << 1u,
	kCrossPhysAcousticRipple = 1u << 2u,
	kCrossPhysDielectricCorona = 1u << 3u,
	kCrossPhysAll = kCrossPhysThermalTemper | kCrossPhysPhotoelasticStress |
					kCrossPhysAcousticRipple | kCrossPhysDielectricCorona,
};

// ============================================================================
// 3. Exact 16-Byte Aligned Shared CPU / Metal 3.1 POD Structures
// ============================================================================

// On-chip Apple Silicon TBDR 8x8 tile imageblock per-pixel payload (64 bytes).
struct alignas( 16 ) TileImageblockPixel {
	SerF4 worldPosAndDepth;   // offset  0: xyz = world pos (m), w = reversed-Z depth
	SerF4 normalAndRoughness; // offset 16: xyz = unit normal, w = perceptual roughness
	SerF4 albedoAndMetallic;  // offset 32: rgb = linear base color, w = metallic
	SerF4 opticCouplingAux;   // offset 48: rgb = optical coupling tint/emissive, w = aux scalar
};
static_assert( sizeof( TileImageblockPixel ) == 64u, "TileImageblockPixel ABI must be 64 bytes" );
static_assert( alignof( TileImageblockPixel ) == 16u, "TileImageblockPixel must be 16-byte aligned" );

// Complete on-chip 8x8 tile imageblock SRAM frame (4,240 bytes <= 32,768 B hard cap).
struct alignas( 16 ) TileImageblockFrame {
	TileImageblockPixel pixels[kSerTilePixelCount]; // offset    0..4095 (64 * 64 B = 4096 B)
	uint32_t classCounts[kSerMaxMaterialClasses];   // offset 4096..4159 (64 B)
	uint32_t classOffsets[kSerMaxMaterialClasses];  // offset 4160..4223 (64 B)
	uint32_t tileMaterialMask;                      // offset 4224
	uint32_t uniqueClassCount;                      // offset 4228
	uint32_t totalTilePixels;                       // offset 4232
	uint32_t dominantClassId;                       // offset 4236
};
static_assert( sizeof( TileImageblockFrame ) == 4240u, "TileImageblockFrame ABI must be 4240 bytes" );
static_assert( alignof( TileImageblockFrame ) == 16u, "TileImageblockFrame must be 16-byte aligned" );

ORRA_SER_CONST uint32_t kTileImageblockBytes = static_cast<uint32_t>( sizeof( TileImageblockFrame ) );
static_assert( kTileImageblockBytes <= 32768u,
			   "TBDR 8x8 tile imageblock SRAM payload must stay strictly <= 32 KiB (32768 B)" );
static_assert( ( kTileImageblockBytes % 16u ) == 0u,
			   "kTileImageblockBytes must be 16-byte aligned" );

// Decoded VisBuffer per-pixel input record (64 bytes, 2 per 128 B Apple Silicon cache line).
struct alignas( 16 ) VisBufferSampleGpu {
	SerF4 worldPosAndDepth;     // offset  0: xyz = world pos (m), w = reversed-Z depth
	SerF4 normalAndRoughness;   // offset 16: xyz = unit world normal, w = perceptual roughness [0.02..1]
	SerF4 tangentAndAnisotropy; // offset 32: xyz = unit world tangent, w = anisotropy [-1..1]
	uint32_t materialClassId;   // offset 48: [0..15] wave compaction class
	uint32_t materialSlotId;    // offset 52: material descriptor table index
	uint32_t flags;             // offset 56: VisSampleFlags bitmask
	uint32_t crossPhysicsIdx;   // offset 60: CrossPhysicsOpticalInputGpu index or kSerInvalidCrossPhysicsIdx
};
static_assert( sizeof( VisBufferSampleGpu ) == 64u, "VisBufferSampleGpu ABI must be 64 bytes" );
static_assert( alignof( VisBufferSampleGpu ) == 16u, "VisBufferSampleGpu must be 16-byte aligned" );

// Material descriptor read by VFT material shaders (64 bytes).
struct alignas( 16 ) WaveMaterialDescriptorGpu {
	SerF4 baseColorAndOpacity; // offset  0: rgb = linear albedo/F0, w = opacity
	SerF4 specAndSubsurface;   // offset 16: x = metallic, y = roughnessScale, z = thinFilmNm, w = subsurfaceRadius
	SerF4 coatAndEmissive;     // offset 32: xyz = base emissive RGB, w = wetness01 / clearcoat
	uint32_t vftFunctionIndex; // offset 48: index into MTLVisibleFunctionTable [0..15]
	float ior;                 // offset 52: dielectric/film refractive index
	float anisotropy;          // offset 56: default anisotropic factor [-1..1]
	uint32_t flags;            // offset 60: reserved material flags
};
static_assert( sizeof( WaveMaterialDescriptorGpu ) == 64u, "WaveMaterialDescriptorGpu ABI must be 64 bytes" );
static_assert( alignof( WaveMaterialDescriptorGpu ) == 16u,
			   "WaveMaterialDescriptorGpu must be 16-byte aligned" );

// Pass 1 per-tile classification output (96 bytes, written once per 8x8 tile with zero per-pixel global atomics).
struct alignas( 16 ) TileClassificationRecordGpu {
	uint32_t classCounts[kSerMaxMaterialClasses]; // offset  0..63
	uint32_t tileX;                               // offset 64
	uint32_t tileY;                               // offset 68
	uint32_t materialBitmask;                     // offset 72
	uint32_t uniqueClassCount;                    // offset 76
	uint32_t totalTilePixels;                     // offset 80
	uint32_t dominantClassId;                     // offset 84
	uint32_t tileIndex;                           // offset 88
	uint32_t reserved;                            // offset 92
};
static_assert( sizeof( TileClassificationRecordGpu ) == 96u,
			   "TileClassificationRecordGpu ABI must be 96 bytes" );
static_assert( alignof( TileClassificationRecordGpu ) == 16u,
			   "TileClassificationRecordGpu must be 16-byte aligned" );

// Pass 2 compacted pixel wave queue entry (16 bytes, 8 entries per 128 B cache line).
struct alignas( 16 ) WaveCompactionPixelRecord {
	uint32_t pixelX;           // offset  0
	uint32_t pixelY;           // offset  4
	uint32_t materialClassId;  // offset  8
	uint32_t tileIndexAndRank; // offset 12: [31:8] tileIndex | [7:0] deterministic intra-tile rank
};
static_assert( sizeof( WaveCompactionPixelRecord ) == 16u, "WaveCompactionPixelRecord ABI must be 16 bytes" );
static_assert( alignof( WaveCompactionPixelRecord ) == 16u,
			   "WaveCompactionPixelRecord must be 16-byte aligned" );

// Pass 1-3 pipeline uniforms (96 bytes).
struct alignas( 16 ) WaveCompactionUniformsGpu {
	SerF4 cameraPosAndTime;     // offset  0: xyz = camera world pos (m), w = sim time (s)
	SerF4 lightDirAndIntensity; // offset 16: xyz = unit light direction L, w = key intensity
	SerF4 lightColorAndAmbient; // offset 32: rgb = linear light color, w = ambient intensity
	SerF4 skyColorAndRayBias;   // offset 48: rgb = miss/sky linear color, w = RT ray bias (m)
	uint32_t width;             // offset 64
	uint32_t height;            // offset 68
	uint32_t tilesX;            // offset 72
	uint32_t tilesY;            // offset 76
	uint32_t activeClassCount;  // offset 80: <= kSerMaxMaterialClasses (16)
	uint32_t materialCount;     // offset 84
	uint32_t crossPhysicsCount; // offset 88
	uint32_t flags;             // offset 92: WaveCompactionFlags
};
static_assert( sizeof( WaveCompactionUniformsGpu ) == 96u, "WaveCompactionUniformsGpu ABI must be 96 bytes" );
static_assert( alignof( WaveCompactionUniformsGpu ) == 16u,
			   "WaveCompactionUniformsGpu must be 16-byte aligned" );

// Pass 2 prefix-sum & dispatch telemetry summary (160 bytes).
struct alignas( 16 ) WaveCompactionSummaryGpu {
	uint32_t globalClassCounts[kSerMaxMaterialClasses];  // offset   0..63
	uint32_t globalClassOffsets[kSerMaxMaterialClasses]; // offset  64..127
	uint32_t totalPixels;                                // offset 128
	uint32_t totalTiles;                                 // offset 132
	uint32_t totalSimdWaves;                             // offset 136
	uint32_t activeClassesUsed;                          // offset 140
	uint32_t tileImageblockBytes;                        // offset 144
	uint32_t maxClassWaveCount;                          // offset 148
	uint32_t reserved0;                                  // offset 152
	uint32_t reserved1;                                  // offset 156
};
static_assert( sizeof( WaveCompactionSummaryGpu ) == 160u, "WaveCompactionSummaryGpu ABI must be 160 bytes" );
static_assert( alignof( WaveCompactionSummaryGpu ) == 16u,
			   "WaveCompactionSummaryGpu must be 16-byte aligned" );

// Exact by-value input structure passed to Metal 3.1 visible_function_table<float4(WaveShadeInput)> (144 bytes).
struct alignas( 16 ) WaveShadeInput {
	SerF4 worldPosAndDepth;     // offset   0: xyz = world pos (m), w = reversed-Z depth
	SerF4 normalAndRoughness;   // offset  16: xyz = unit shading normal N, w = effective roughness
	SerF4 tangentAndAnisotropy; // offset  32: xyz = unit shading tangent T, w = anisotropy [-1..1]
	SerF4 viewDirAndShadowVis;  // offset  48: xyz = unit view dir V, w = RT inline shadow visibility [0..1]
	SerF4 lightDirAndIntensity; // offset  64: xyz = unit light dir L, w = key light intensity
	SerF4 baseColorAndMetallic; // offset  80: rgb = coupled linear base color/F0, w = metallic
	SerF4 emissiveAndThinFilm;  // offset  96: rgb = additive emissive/corona/fluorescence, w = thinFilmNm
	SerF4 opticsAndReflectVis;  // offset 112: x = ior, y = subsurfaceRadius, z = wetness01, w = RT reflect vis [0..1]
	SerF4 lightColorAndAmbient; // offset 128: rgb = linear light color, w = ambient intensity
};
static_assert( sizeof( WaveShadeInput ) == 144u, "WaveShadeInput ABI must be 144 bytes" );
static_assert( alignof( WaveShadeInput ) == 16u, "WaveShadeInput must be 16-byte aligned" );

// Inline hardware ray-query telemetry counters (16 bytes).
struct alignas( 16 ) WaveRayStatsGpu {
	uint32_t shadowHits;
	uint32_t shadowMisses;
	uint32_t reflectHits;
	uint32_t reflectMisses;
};
static_assert( sizeof( WaveRayStatsGpu ) == 16u, "WaveRayStatsGpu ABI must be 16 bytes" );
static_assert( alignof( WaveRayStatsGpu ) == 16u, "WaveRayStatsGpu must be 16-byte aligned" );

// Live Cross-Physics Optical Coupler per-sample input (112 bytes).
struct alignas( 16 ) CrossPhysicsOpticalInputGpu {
	// 1. Thermal Temper-Color Oxidation
	float peakTemperatureC; // offset  0: peak temperature history (C; temper band 200..700 C)
	float thermalDwellSec;  // offset  4: dwell time at peak temperature (s)
	float existingOxideNm;  // offset  8: pre-existing Fe3O4 oxide thickness (nm)
	float viewCosTheta;     // offset 12: cos(theta_v) in [0.05..1.0]

	// 2. Photoelastic Stress-Fringe Birefringence
	float principalStressDiffPa; // offset 16: |sigma_1 - sigma_2| (Pa)
	float stressOpticCoeffPerPa; // offset 20: Brewster stress-optic coefficient C (1/Pa)
	float opticalPathThicknessM; // offset 24: optical path thickness t (m)
	float polarizerAzimuthRad;   // offset 28: angle between principal stress axis and polarizer (rad)

	// 3. Acoustic Modal Micro-Ripple Shimmer
	float modalDisplacementM;  // offset 32: modal surface displacement amplitude A (m)
	float modalFrequencyHz;    // offset 36: dominant acoustic vibration frequency f (Hz)
	float wavePhaseSec;        // offset 40: simulation time t (s)
	float surfaceWaveSpeedMps; // offset 44: capillary/flexural wave speed c_w (m/s)

	// 4. Dielectric Corona & Arc UV Emission + Donaldson Fluorescence
	float electricFieldVm;          // offset 48: local electric field magnitude E (V/m)
	float breakdownFieldVm;         // offset 52: dielectric breakdown threshold E_breakdown (V/m)
	float fluorescenceQuantumYield; // offset 56: Donaldson UV->visible Stokes quantum yield [0..1]
	float humidity01;               // offset 60: relative humidity [0..1]

	// Spatial geometry & optical substrate properties
	SerF4 worldPosAndRoughness; // offset 64: xyz = world position (m), w = base perceptual roughness
	SerF4 baseNormalAndPad;     // offset 80: xyz = unit surface normal, w = 0
	uint32_t couplingMask;      // offset 96: CrossPhysicsCouplingFlags bitmask
	float oxideIor;             // offset 100: oxide film real IOR (<= 0 uses kSerDefaultOxideIor)
	float substrateIorN;        // offset 104: metal substrate real n (<= 0 uses kSerDefaultSteelIorN)
	float substrateIorK;        // offset 108: metal substrate extinction k (< 0 uses kSerDefaultSteelIorK)
};
static_assert( sizeof( CrossPhysicsOpticalInputGpu ) == 112u,
			   "CrossPhysicsOpticalInputGpu ABI must be 112 bytes" );
static_assert( alignof( CrossPhysicsOpticalInputGpu ) == 16u,
			   "CrossPhysicsOpticalInputGpu must be 16-byte aligned" );

// Live Cross-Physics Optical Coupler per-sample output (96 bytes).
struct alignas( 16 ) CrossPhysicsOpticalOutputGpu {
	SerF4 temperReflectanceAndOxideNm;   // offset  0: rgb = Airy thin-film temper reflectance [0..1], w = d_ox (nm)
	SerF4 stressFringeRgbAndRetardance;  // offset 16: rgb = crossed-polarizer fringe RGB [0..1], w = retardance550 (rad)
	SerF4 perturbedNormalAndShimmer;     // offset 32: xyz = unit perturbed normal N', w = shimmer roughness delta
	SerF4 coronaEmissionAndFluorescence; // offset 48: rgb = violet corona + Donaldson fluorescence, w = UV irradiance
	SerF4 combinedTintAndRoughness;      // offset 64: rgb = coupled surface tint, w = effective roughness
	SerF4 diagnostics;                   // offset 80: x = normalTiltRad, y = fringeOrder550, z = coronaExcessRatio, w = oxideGrowthNm
};
static_assert( sizeof( CrossPhysicsOpticalOutputGpu ) == 96u,
			   "CrossPhysicsOpticalOutputGpu ABI must be 96 bytes" );
static_assert( alignof( CrossPhysicsOpticalOutputGpu ) == 16u,
			   "CrossPhysicsOpticalOutputGpu must be 16-byte aligned" );

// Batch uniform parameters for CrossPhysicsOpticCoupler GPU & CPU parity evaluation (32 bytes).
struct alignas( 16 ) CrossPhysicsBatchUniformsGpu {
	uint32_t count;                   // offset  0
	uint32_t flags;                   // offset  4: global CrossPhysicsCouplingFlags override mask
	float temperOxidePreExpNm2PerS;   // offset  8
	float temperOxideActivationK;     // offset 12
	float defaultBreakdownFieldVm;    // offset 16
	float fluorescenceScale;          // offset 20
	float coronaRadianceScale;        // offset 24
	uint32_t reserved;                // offset 28
};
static_assert( sizeof( CrossPhysicsBatchUniformsGpu ) == 32u,
			   "CrossPhysicsBatchUniformsGpu ABI must be 32 bytes" );
static_assert( alignof( CrossPhysicsBatchUniformsGpu ) == 16u,
			   "CrossPhysicsBatchUniformsGpu must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<TileImageblockPixel>, "TileImageblockPixel must be POD" );
static_assert( std::is_trivially_copyable_v<TileImageblockFrame>, "TileImageblockFrame must be POD" );
static_assert( std::is_trivially_copyable_v<VisBufferSampleGpu>, "VisBufferSampleGpu must be POD" );
static_assert( std::is_trivially_copyable_v<WaveMaterialDescriptorGpu>,
			   "WaveMaterialDescriptorGpu must be POD" );
static_assert( std::is_trivially_copyable_v<TileClassificationRecordGpu>,
			   "TileClassificationRecordGpu must be POD" );
static_assert( std::is_trivially_copyable_v<WaveCompactionPixelRecord>,
			   "WaveCompactionPixelRecord must be POD" );
static_assert( std::is_trivially_copyable_v<WaveCompactionUniformsGpu>,
			   "WaveCompactionUniformsGpu must be POD" );
static_assert( std::is_trivially_copyable_v<WaveCompactionSummaryGpu>,
			   "WaveCompactionSummaryGpu must be POD" );
static_assert( std::is_trivially_copyable_v<WaveShadeInput>, "WaveShadeInput must be POD" );
static_assert( std::is_trivially_copyable_v<WaveRayStatsGpu>, "WaveRayStatsGpu must be POD" );
static_assert( std::is_trivially_copyable_v<CrossPhysicsOpticalInputGpu>,
			   "CrossPhysicsOpticalInputGpu must be POD" );
static_assert( std::is_trivially_copyable_v<CrossPhysicsOpticalOutputGpu>,
			   "CrossPhysicsOpticalOutputGpu must be POD" );
static_assert( std::is_trivially_copyable_v<CrossPhysicsBatchUniformsGpu>,
			   "CrossPhysicsBatchUniformsGpu must be POD" );
#endif

// ============================================================================
// 4. Portable Exact-Parity Math Primitives (C++20 <-> Metal 3.1, fp contract off)
// ============================================================================

namespace ser_detail {

ORRA_SER_INLINE SerF3 makeF3( float x, float y, float z ) {
#ifdef __METAL_VERSION__
	return metal::float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

ORRA_SER_INLINE SerF4 makeF4( float x, float y, float z, float w ) {
#ifdef __METAL_VERSION__
	return metal::float4( x, y, z, w );
#else
	return simd_make_float4( x, y, z, w );
#endif
}

ORRA_SER_INLINE float sAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::fabs( x );
#else
	return std::fabs( x );
#endif
}

ORRA_SER_INLINE float sMin( float a, float b ) {
	return a < b ? a : b;
}

ORRA_SER_INLINE float sMax( float a, float b ) {
	return a > b ? a : b;
}

ORRA_SER_INLINE float sClamp( float x, float lo, float hi ) {
	return sMin( sMax( x, lo ), hi );
}

ORRA_SER_INLINE float sSaturate( float x ) {
	return sClamp( x, 0.0f, 1.0f );
}

ORRA_SER_INLINE float sMix( float a, float b, float t ) {
	ORRA_SER_NO_FP_CONTRACT
	return a + ( b - a ) * t;
}

ORRA_SER_INLINE float sSin( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_SER_INLINE float sCos( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

ORRA_SER_INLINE float sExp( float x ) {
	const float cx = sClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

ORRA_SER_INLINE float sSqrt( float x ) {
	const float cx = x > 0.0f ? x : 0.0f;
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( cx );
#else
	return std::sqrt( cx );
#endif
}

ORRA_SER_INLINE float sAcos( float x ) {
	const float cx = sClamp( x, -1.0f, 1.0f );
#ifdef __METAL_VERSION__
	return metal::precise::acos( cx );
#else
	return std::acos( cx );
#endif
}

ORRA_SER_INLINE float sPowPos( float base, float exponent ) {
	const float b = sMax( base, 0.0f );
	if ( b <= 1.0e-20f ) {
		return exponent <= 0.0f ? 1.0f : 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::pow( b, exponent );
#else
	return std::pow( b, exponent );
#endif
}

ORRA_SER_INLINE float sCopysign( float mag, float sgn ) {
#ifdef __METAL_VERSION__
	return metal::copysign( mag, sgn );
#else
	return std::copysign( mag, sgn );
#endif
}

ORRA_SER_INLINE float sDot3( SerF3 a, SerF3 b ) {
	ORRA_SER_NO_FP_CONTRACT
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

ORRA_SER_INLINE SerF3 sCross3( SerF3 a, SerF3 b ) {
	ORRA_SER_NO_FP_CONTRACT
	return makeF3( a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x );
}

ORRA_SER_INLINE SerF3 sAdd3( SerF3 a, SerF3 b ) {
	return makeF3( a.x + b.x, a.y + b.y, a.z + b.z );
}

ORRA_SER_INLINE SerF3 sSub3( SerF3 a, SerF3 b ) {
	return makeF3( a.x - b.x, a.y - b.y, a.z - b.z );
}

ORRA_SER_INLINE SerF3 sMul3( SerF3 a, SerF3 b ) {
	return makeF3( a.x * b.x, a.y * b.y, a.z * b.z );
}

ORRA_SER_INLINE SerF3 sScale3( SerF3 a, float s ) {
	return makeF3( a.x * s, a.y * s, a.z * s );
}

ORRA_SER_INLINE SerF3 sClamp3( SerF3 v, float lo, float hi ) {
	return makeF3( sClamp( v.x, lo, hi ), sClamp( v.y, lo, hi ), sClamp( v.z, lo, hi ) );
}

ORRA_SER_INLINE SerF3 sMix3( SerF3 a, SerF3 b, float t ) {
	return makeF3( sMix( a.x, b.x, t ), sMix( a.y, b.y, t ), sMix( a.z, b.z, t ) );
}

ORRA_SER_INLINE SerF3 sSafeNormalize3( SerF3 v ) {
	ORRA_SER_NO_FP_CONTRACT
	const float lenSq = sDot3( v, v );
	if ( lenSq <= 1.0e-12f ) {
		return makeF3( 0.0f, 0.0f, 1.0f );
	}
	const float invLen = 1.0f / sSqrt( lenSq );
	return sScale3( v, invLen );
}

// Branch-free Duff et al. (JCGT 2017, Pixar) orthonormal tangent frame around unit normal N.
ORRA_SER_INLINE void sBuildOrthonormalBasis( SerF3 n, ORRA_SER_THREAD SerF3& outT,
											 ORRA_SER_THREAD SerF3& outB ) {
	ORRA_SER_NO_FP_CONTRACT
	const float sign = sCopysign( 1.0f, n.z );
	const float a = -1.0f / ( sign + n.z );
	const float b = n.x * n.y * a;
	outT = makeF3( 1.0f + sign * n.x * n.x * a, sign * b, -sign * n.x );
	outB = makeF3( b, sign + n.y * n.y * a, -n.y );
}

struct ComplexF {
	float re;
	float im;
};

ORRA_SER_INLINE ComplexF cAdd( ComplexF a, ComplexF b ) {
	ORRA_SER_NO_FP_CONTRACT
	ComplexF out;
	out.re = a.re + b.re;
	out.im = a.im + b.im;
	return out;
}

ORRA_SER_INLINE ComplexF cSub( ComplexF a, ComplexF b ) {
	ORRA_SER_NO_FP_CONTRACT
	ComplexF out;
	out.re = a.re - b.re;
	out.im = a.im - b.im;
	return out;
}

ORRA_SER_INLINE ComplexF cMul( ComplexF a, ComplexF b ) {
	ORRA_SER_NO_FP_CONTRACT
	ComplexF out;
	out.re = a.re * b.re - a.im * b.im;
	out.im = a.re * b.im + a.im * b.re;
	return out;
}

ORRA_SER_INLINE ComplexF cDiv( ComplexF a, ComplexF b ) {
	ORRA_SER_NO_FP_CONTRACT
	const float den = b.re * b.re + b.im * b.im + 1.0e-12f;
	ComplexF out;
	out.re = ( a.re * b.re + a.im * b.im ) / den;
	out.im = ( a.im * b.re - a.re * b.im ) / den;
	return out;
}

ORRA_SER_INLINE float cNormSq( ComplexF a ) {
	ORRA_SER_NO_FP_CONTRACT
	return a.re * a.re + a.im * a.im;
}

ORRA_SER_INLINE ComplexF cSqrt( ComplexF z ) {
	ORRA_SER_NO_FP_CONTRACT
	const float r = sSqrt( z.re * z.re + z.im * z.im );
	const float re = sSqrt( 0.5f * ( r + z.re ) );
	const float imMag = sSqrt( 0.5f * ( r - z.re ) );
	ComplexF out;
	out.re = re;
	out.im = z.im >= 0.0f ? imMag : -imMag;
	return out;
}

// Analytic CIE 1931 2-deg color matching functions (Wyman, Sloan & Shirley JCGT 2013).
ORRA_SER_INLINE SerF3 cie1931Cmf( float lambdaNm ) {
	ORRA_SER_NO_FP_CONTRACT
	if ( lambdaNm < kSerLambdaMinNm || lambdaNm > kSerLambdaMaxNm ) {
		return makeF3( 0.0f, 0.0f, 0.0f );
	}
	const float tx1 = ( lambdaNm - 442.0f ) * ( ( lambdaNm < 442.0f ) ? 0.0624f : 0.0374f );
	const float tx2 = ( lambdaNm - 599.8f ) * ( ( lambdaNm < 599.8f ) ? 0.0264f : 0.0323f );
	const float tx3 = ( lambdaNm - 501.1f ) * ( ( lambdaNm < 501.1f ) ? 0.0490f : 0.0382f );
	const float xRaw = 0.362f * sExp( -0.5f * tx1 * tx1 ) + 1.056f * sExp( -0.5f * tx2 * tx2 ) -
					   0.065f * sExp( -0.5f * tx3 * tx3 );

	const float ty1 = ( lambdaNm - 568.8f ) * ( ( lambdaNm < 568.8f ) ? 0.0213f : 0.0247f );
	const float ty2 = ( lambdaNm - 530.9f ) * ( ( lambdaNm < 530.9f ) ? 0.0613f : 0.0322f );
	const float yRaw = 0.821f * sExp( -0.5f * ty1 * ty1 ) + 0.286f * sExp( -0.5f * ty2 * ty2 );

	const float tz1 = ( lambdaNm - 437.0f ) * ( ( lambdaNm < 437.0f ) ? 0.0845f : 0.0278f );
	const float tz2 = ( lambdaNm - 459.0f ) * ( ( lambdaNm < 459.0f ) ? 0.0385f : 0.0725f );
	const float zRaw = 1.217f * sExp( -0.5f * tz1 * tz1 ) + 0.681f * sExp( -0.5f * tz2 * tz2 );

	return makeF3( sMax( xRaw, 0.0f ), sMax( yRaw, 0.0f ), sMax( zRaw, 0.0f ) );
}

// Equal-energy CIE XYZ -> Linear Rec.709 / sRGB (D65 white-balanced: (1,1,1) -> (1,1,1)).
ORRA_SER_INLINE SerF3 equalEnergyXyzToRec709( SerF3 xyzE ) {
	ORRA_SER_NO_FP_CONTRACT
	const float x = xyzE.x * 0.9504559271f;
	const float y = xyzE.y;
	const float z = xyzE.z * 1.0890577508f;
	return makeF3( 3.2409699419f * x - 1.5373831776f * y - 0.4986107603f * z,
				   -0.9692436363f * x + 1.8759675015f * y + 0.0415550574f * z,
				   0.0556300797f * x - 0.2039769589f * y + 1.0569715142f * z );
}

// Exact single-wavelength Airy multi-beam reflectance R in [0, 1] for ambient n0 -> film (n1, d) ->
// complex substrate (n2 + i*k2). Reduces identically to bare 0->2 Fresnel at thicknessNm = 0.
ORRA_SER_INLINE float evalAiryReflectanceWavelength( float lambdaNm, float cosTheta0, float thicknessNm,
													 float n0, float n1, float n2, float k2 ) {
	ORRA_SER_NO_FP_CONTRACT
	const float c0 = sClamp( cosTheta0, 1.0e-4f, 1.0f );
	const float eta0 = sMax( n0, 1.0f );
	const float eta1 = sMax( n1, 1.0f );
	const float eta2 = sMax( n2, 1.0f );
	const float kap2 = sMax( k2, 0.0f );
	const float dNm = sMax( thicknessNm, 0.0f );
	const float lam = sMax( lambdaNm, 200.0f );

	const float sin2_0 = sMax( 1.0f - c0 * c0, 0.0f );
	const float sin2_1 = ( eta0 * eta0 * sin2_0 ) / ( eta1 * eta1 );
	if ( sin2_1 >= 1.0f ) {
		return 1.0f;
	}
	const float c1 = sSqrt( sMax( 1.0f - sin2_1, 0.0f ) );

	const float r01s = ( eta0 * c0 - eta1 * c1 ) / sMax( eta0 * c0 + eta1 * c1, 1.0e-7f );
	const float r01p = ( eta1 * c0 - eta0 * c1 ) / sMax( eta1 * c0 + eta0 * c1, 1.0e-7f );

	ComplexF n2c;
	n2c.re = eta2;
	n2c.im = kap2;
	const ComplexF n2Sq = cMul( n2c, n2c );
	const float n0SinSq = eta0 * eta0 * sin2_0;
	ComplexF radicand;
	radicand.re = n2Sq.re - n0SinSq;
	radicand.im = n2Sq.im;
	const ComplexF n2c2 = cSqrt( radicand );

	ComplexF n1c1;
	n1c1.re = eta1 * c1;
	n1c1.im = 0.0f;

	const ComplexF r12s = cDiv( cSub( n1c1, n2c2 ), cAdd( n1c1, n2c2 ) );
	ComplexF pA;
	pA.re = n2Sq.re * c1;
	pA.im = n2Sq.im * c1;
	ComplexF pB;
	pB.re = eta1 * n2c2.re;
	pB.im = eta1 * n2c2.im;
	const ComplexF r12p = cDiv( cSub( pA, pB ), cAdd( pA, pB ) );

	const float delta = ( 4.0f * kSerPi * eta1 * dNm * c1 ) / lam;
	ComplexF ePhase;
	ePhase.re = sCos( delta );
	ePhase.im = sSin( delta );

	const ComplexF r12sPh = cMul( r12s, ePhase );
	ComplexF numS;
	numS.re = r01s + r12sPh.re;
	numS.im = r12sPh.im;
	ComplexF denS;
	denS.re = 1.0f + r01s * r12sPh.re;
	denS.im = r01s * r12sPh.im;
	const float Rs = cNormSq( cDiv( numS, denS ) );

	const ComplexF r12pPh = cMul( r12p, ePhase );
	ComplexF numPt;
	numPt.re = r01p + r12pPh.re;
	numPt.im = r12pPh.im;
	ComplexF denPt;
	denPt.re = 1.0f + r01p * r12pPh.re;
	denPt.im = r01p * r12pPh.im;
	const float Rp = cNormSq( cDiv( numPt, denPt ) );

	return sSaturate( 0.5f * ( Rs + Rp ) );
}

// 16-point CIE-weighted spectral-integrated Airy thin-film linear Rec.709 RGB reflectance in [0, 1]^3.
ORRA_SER_INLINE SerF3 evalAiryThinFilmRgb( float cosTheta0, float thicknessNm, float n0, float n1, float n2,
										   float k2 ) {
	ORRA_SER_NO_FP_CONTRACT
	const float dLambda = kSerLambdaSpanNm / static_cast<float>( kSerSpectralBins );
	SerF3 xyzE = makeF3( 0.0f, 0.0f, 0.0f );
	for ( uint32_t i = 0u; i < kSerSpectralBins; ++i ) {
		const float lam = kSerLambdaMinNm + ( static_cast<float>( i ) + 0.5f ) * dLambda;
		const float R = evalAiryReflectanceWavelength( lam, cosTheta0, thicknessNm, n0, n1, n2, k2 );
		const SerF3 cmf = cie1931Cmf( lam );
		xyzE.x += R * cmf.x * dLambda;
		xyzE.y += R * cmf.y * dLambda;
		xyzE.z += R * cmf.z * dLambda;
	}
	xyzE.x /= kSerCie16IntX;
	xyzE.y /= kSerCie16IntY;
	xyzE.z /= kSerCie16IntZ;
	return sClamp3( equalEnergyXyzToRec709( xyzE ), 0.0f, 1.0f );
}

ORRA_SER_INLINE float fresnelSchlickScalar( float cosTheta, float f0 ) {
	ORRA_SER_NO_FP_CONTRACT
	const float omc = sSaturate( 1.0f - cosTheta );
	const float omc2 = omc * omc;
	const float omc5 = omc2 * omc2 * omc;
	return f0 + ( 1.0f - f0 ) * omc5;
}

ORRA_SER_INLINE SerF3 fresnelSchlickRgb( float cosTheta, SerF3 f0 ) {
	ORRA_SER_NO_FP_CONTRACT
	const float omc = sSaturate( 1.0f - cosTheta );
	const float omc2 = omc * omc;
	const float omc5 = omc2 * omc2 * omc;
	return makeF3( f0.x + ( 1.0f - f0.x ) * omc5, f0.y + ( 1.0f - f0.y ) * omc5,
				   f0.z + ( 1.0f - f0.z ) * omc5 );
}

ORRA_SER_INLINE float ggxD( float ndh, float alpha ) {
	ORRA_SER_NO_FP_CONTRACT
	const float a2 = alpha * alpha;
	const float denom = ndh * ndh * ( a2 - 1.0f ) + 1.0f;
	return a2 / sMax( kSerPi * denom * denom, 1.0e-7f );
}

ORRA_SER_INLINE float ggxVisSmith( float ndv, float ndl, float alpha ) {
	ORRA_SER_NO_FP_CONTRACT
	const float a2 = alpha * alpha;
	const float gv = ndl * sSqrt( ndv * ndv * ( 1.0f - a2 ) + a2 );
	const float gl = ndv * sSqrt( ndl * ndl * ( 1.0f - a2 ) + a2 );
	return 0.5f / sMax( gv + gl, 1.0e-6f );
}

} // namespace ser_detail

// ============================================================================
// 5. Live Cross-Physics Optical Coupler (Exact CPU <-> Metal 3.1 Parity)
// ============================================================================

// Coupling 1: Parabolic Arrhenius Fe3O4 thermal oxide film thickness integration (nm).
ORRA_SER_INLINE float serIntegrateThermalOxideNm( float peakTemperatureC, float thermalDwellSec,
												  float existingOxideNm, float preExpNm2PerS,
												  float activationK ) {
	ORRA_SER_NO_FP_CONTRACT
	using namespace ser_detail;
	const float d0 = sClamp( existingOxideNm, 0.0f, kSerMaxOxideThicknessNm );
	const float dwell = sMax( thermalDwellSec, 0.0f );
	if ( peakTemperatureC < kSerTemperOnsetC || dwell <= 0.0f ) {
		return d0;
	}
	const float tempC = sClamp( peakTemperatureC, kSerTemperOnsetC, 900.0f );
	const float tempK = tempC + kSerZeroCelsiusK;
	const float preExp = sMax( preExpNm2PerS, 0.0f );
	const float actK = sMax( activationK, 1.0f );
	// Smooth metallurgical onset ramp over [170 C .. 190 C] so ambient steel stays bare silver.
	const float onsetRamp = sSaturate( ( tempC - kSerTemperOnsetC ) / 20.0f );
	const float kp = preExp * sExp( -actK / tempK ) * onsetRamp;
	const float dSq = d0 * d0 + kp * dwell;
	return sClamp( sSqrt( dSq ), d0, kSerMaxOxideThicknessNm );
}

// Coupling 2: Crossed-polarizer Maxwell photoelastic stress-fringe birefringence (16-pt spectral).
ORRA_SER_INLINE SerF4 serEvalPhotoelasticStressFringe( float principalStressDiffPa,
													   float stressOpticCoeffPerPa,
													   float opticalPathThicknessM,
													   float polarizerAzimuthRad ) {
	ORRA_SER_NO_FP_CONTRACT
	using namespace ser_detail;
	const float dSigma = sAbs( principalStressDiffPa );
	const float C = sMax( stressOpticCoeffPerPa, 0.0f );
	const float thick = sMax( opticalPathThicknessM, 0.0f );
	const float opticalPathDiffM = C * thick * dSigma;
	const float retardance550 = ( kSerTwoPi * opticalPathDiffM ) / 550.0e-9f;
	if ( opticalPathDiffM <= 1.0e-15f ) {
		return makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	}

	const float sin2Theta = sSin( 2.0f * polarizerAzimuthRad );
	const float isoclinic = sin2Theta * sin2Theta;
	const float dLambda = kSerLambdaSpanNm / static_cast<float>( kSerSpectralBins );
	SerF3 xyzE = makeF3( 0.0f, 0.0f, 0.0f );
	for ( uint32_t i = 0u; i < kSerSpectralBins; ++i ) {
		const float lamNm = kSerLambdaMinNm + ( static_cast<float>( i ) + 0.5f ) * dLambda;
		const float lamM = lamNm * 1.0e-9f;
		const float deltaPhi = ( kSerTwoPi * opticalPathDiffM ) / lamM;
		const float halfSin = sSin( 0.5f * deltaPhi );
		const float T = isoclinic * ( halfSin * halfSin );
		const SerF3 cmf = cie1931Cmf( lamNm );
		xyzE.x += T * cmf.x * dLambda;
		xyzE.y += T * cmf.y * dLambda;
		xyzE.z += T * cmf.z * dLambda;
	}
	xyzE.x /= kSerCie16IntX;
	xyzE.y /= kSerCie16IntY;
	xyzE.z /= kSerCie16IntZ;
	const SerF3 rgb = sClamp3( equalEnergyXyzToRec709( xyzE ), 0.0f, 1.0f );
	return makeF4( rgb.x, rgb.y, rgb.z, retardance550 );
}

// Coupling 3: Acoustic modal vibration -> 2-harmonic capillary micro-ripple normal & specular shimmer.
ORRA_SER_INLINE SerF4 serEvalAcousticModalRipple( SerF3 worldPosM, SerF3 baseNormal,
												  float modalDisplacementM, float modalFrequencyHz,
												  float wavePhaseSec, float surfaceWaveSpeedMps,
												  ORRA_SER_THREAD float& outNormalTiltRad ) {
	ORRA_SER_NO_FP_CONTRACT
	using namespace ser_detail;
	const SerF3 N = sSafeNormalize3( baseNormal );
	const float amp = sAbs( modalDisplacementM );
	const float freq = sMax( modalFrequencyHz, 0.0f );
	if ( amp <= 1.0e-12f || freq <= 1.0e-4f ) {
		outNormalTiltRad = 0.0f;
		return makeF4( N.x, N.y, N.z, 0.0f );
	}
	const float cWave = sMax( surfaceWaveSpeedMps, 0.05f );
	const float omega = kSerTwoPi * freq;
	const float kWave = omega / cWave;
	const float slopeAmp = amp * kWave;

	SerF3 T = makeF3( 1.0f, 0.0f, 0.0f );
	SerF3 B = makeF3( 0.0f, 1.0f, 0.0f );
	sBuildOrthonormalBasis( N, T, B );

	const float u = sDot3( worldPosM, T );
	const float v = sDot3( worldPosM, B );
	const float phase1U = kWave * u - omega * wavePhaseSec;
	const float phase1V = kWave * v - omega * wavePhaseSec + 1.04719755f;
	const float phase2 = 1.61803399f * kWave * u + 0.7f * kWave * v - 2.0f * omega * wavePhaseSec;

	const float dhdu = sClamp( slopeAmp * ( sCos( phase1U ) + 0.5663119f * sCos( phase2 ) ), -1.5f, 1.5f );
	const float dhdv = sClamp( slopeAmp * ( 0.85f * sCos( phase1V ) + 0.245f * sCos( phase2 ) ), -1.5f, 1.5f );

	const SerF3 rawN = sSub3( sSub3( N, sScale3( T, dhdu ) ), sScale3( B, dhdv ) );
	const SerF3 perturbedN = sSafeNormalize3( rawN );
	outNormalTiltRad = sAcos( sClamp( sDot3( N, perturbedN ), -1.0f, 1.0f ) );

	// Micro-slope variance shimmer broadening (Kaplanyan/Toksvig relation).
	const float shimmerDelta = sMin( 0.35f, sSqrt( 0.5f * slopeAmp * slopeAmp ) );
	return makeF4( perturbedN.x, perturbedN.y, perturbedN.z, shimmerDelta );
}

// Coupling 4: Dielectric corona & arc UV emission + Donaldson UV->visible fluorescence boost.
// Guarantees strictly ZERO radiance at or below the humidity-adjusted breakdown field.
ORRA_SER_INLINE SerF4 serEvalDielectricCoronaEmission( float electricFieldVm, float breakdownFieldVm,
													   float fluorescenceQuantumYield, float humidity01,
													   float coronaScale, float fluorescenceScale,
													   ORRA_SER_THREAD float& outExcessRatio ) {
	ORRA_SER_NO_FP_CONTRACT
	using namespace ser_detail;
	const float eMag = sAbs( electricFieldVm );
	const float baseBreak = ( breakdownFieldVm > 1.0f ) ? breakdownFieldVm : kSerDefaultAirBreakdownVm;
	const float hum = sSaturate( humidity01 );
	const float effectiveBreak = sMax( baseBreak * ( 1.0f - kSerCoronaHumidityCoeff * hum ), 1.0f );

	if ( eMag <= effectiveBreak ) {
		outExcessRatio = 0.0f;
		return makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	}

	const float excessVm = eMag - effectiveBreak;
	const float ratio = excessVm / effectiveBreak;
	outExcessRatio = ratio;

	// Peek/Townsend avalanche power law above breakdown threshold.
	const float fieldRatio = eMag / effectiveBreak;
	const float coronaPower = ratio * ( 1.0f + 2.5f * ratio ) * fieldRatio * sMax( coronaScale, 0.0f );

	// Visible N2 second-positive violet/indigo corona lines (391-427 nm).
	const SerF3 coronaVis = makeF3( 0.34f * coronaPower, 0.16f * coronaPower, 1.00f * coronaPower );
	// Near-UV 337 nm corona irradiance driving Donaldson fluorescence Stokes shift.
	const float uvIrradiance = 1.60f * coronaPower;
	const float qy = sSaturate( fluorescenceQuantumYield ) * sMax( fluorescenceScale, 0.0f );
	const SerF3 fluorVis = makeF3( 0.18f * qy * uvIrradiance, 0.72f * qy * uvIrradiance,
								   0.88f * qy * uvIrradiance );

	const SerF3 totalRgb = sAdd3( coronaVis, fluorVis );
	return makeF4( totalRgb.x, totalRgb.y, totalRgb.z, uvIrradiance );
}

// Unified CrossPhysicsOpticCoupler evaluator (exact CPU C++20 <-> Metal 3.1 parity).
ORRA_SER_INLINE CrossPhysicsOpticalOutputGpu
evaluateCrossPhysicsOpticalCoupling( CrossPhysicsOpticalInputGpu in, CrossPhysicsBatchUniformsGpu u ) {
	ORRA_SER_NO_FP_CONTRACT
	using namespace ser_detail;
	CrossPhysicsOpticalOutputGpu out;

	const uint32_t activeMask = in.couplingMask & ( u.flags != 0u ? u.flags : kCrossPhysAll );
	const float baseRough = sClamp( in.worldPosAndRoughness.w, 0.02f, 1.0f );
	const SerF3 baseNormal = sSafeNormalize3( makeF3( in.baseNormalAndPad.x, in.baseNormalAndPad.y,
													  in.baseNormalAndPad.z ) );

	// 1. Thermal Temper-Color Oxidation
	float oxideNm = sClamp( in.existingOxideNm, 0.0f, kSerMaxOxideThicknessNm );
	float oxideGrowthNm = 0.0f;
	SerF3 temperRgb = makeF3( 1.0f, 1.0f, 1.0f );
	if ( ( activeMask & kCrossPhysThermalTemper ) != 0u ) {
		const float preExp = ( u.temperOxidePreExpNm2PerS > 0.0f ) ? u.temperOxidePreExpNm2PerS
																   : kSerTemperPreExpNm2PerS;
		const float actK = ( u.temperOxideActivationK > 0.0f ) ? u.temperOxideActivationK
															   : kSerTemperActivationK;
		const float integratedNm =
			serIntegrateThermalOxideNm( in.peakTemperatureC, in.thermalDwellSec, oxideNm, preExp, actK );
		oxideGrowthNm = sMax( integratedNm - oxideNm, 0.0f );
		oxideNm = integratedNm;
		const float nFilm = ( in.oxideIor > 1.0f ) ? in.oxideIor : kSerDefaultOxideIor;
		const float nSub = ( in.substrateIorN > 0.5f ) ? in.substrateIorN : kSerDefaultSteelIorN;
		const float kSub = ( in.substrateIorK >= 0.0f ) ? in.substrateIorK : kSerDefaultSteelIorK;
		const float cosV = sClamp( in.viewCosTheta, 0.05f, 1.0f );
		temperRgb = evalAiryThinFilmRgb( cosV, oxideNm, 1.0f, nFilm, nSub, kSub );
	}
	out.temperReflectanceAndOxideNm = makeF4( temperRgb.x, temperRgb.y, temperRgb.z, oxideNm );

	// 2. Photoelastic Stress-Fringe Birefringence
	SerF4 stressFringe = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	if ( ( activeMask & kCrossPhysPhotoelasticStress ) != 0u ) {
		stressFringe = serEvalPhotoelasticStressFringe( in.principalStressDiffPa, in.stressOpticCoeffPerPa,
														in.opticalPathThicknessM, in.polarizerAzimuthRad );
	}
	out.stressFringeRgbAndRetardance = stressFringe;

	// 3. Acoustic Modal Micro-Ripple Shimmer
	float normalTiltRad = 0.0f;
	SerF4 rippleOut = makeF4( baseNormal.x, baseNormal.y, baseNormal.z, 0.0f );
	if ( ( activeMask & kCrossPhysAcousticRipple ) != 0u ) {
		const SerF3 pos = makeF3( in.worldPosAndRoughness.x, in.worldPosAndRoughness.y,
								  in.worldPosAndRoughness.z );
		rippleOut = serEvalAcousticModalRipple( pos, baseNormal, in.modalDisplacementM, in.modalFrequencyHz,
												in.wavePhaseSec, in.surfaceWaveSpeedMps, normalTiltRad );
	}
	out.perturbedNormalAndShimmer = rippleOut;

	// 4. Dielectric Corona & Arc UV Emission + Donaldson Fluorescence
	float coronaExcessRatio = 0.0f;
	SerF4 coronaOut = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	if ( ( activeMask & kCrossPhysDielectricCorona ) != 0u ) {
		const float breakVm =
			( in.breakdownFieldVm > 1.0f ) ? in.breakdownFieldVm : u.defaultBreakdownFieldVm;
		const float cScale = ( u.coronaRadianceScale > 0.0f ) ? u.coronaRadianceScale : 1.0f;
		const float fScale = ( u.fluorescenceScale >= 0.0f ) ? u.fluorescenceScale : 1.0f;
		coronaOut = serEvalDielectricCoronaEmission( in.electricFieldVm, breakVm,
													 in.fluorescenceQuantumYield, in.humidity01, cScale,
													 fScale, coronaExcessRatio );
	}
	out.coronaEmissionAndFluorescence = coronaOut;

	// Coupled composite optical modulation for VisBuffer shading consumption.
	SerF3 combinedTint = makeF3( 1.0f, 1.0f, 1.0f );
	if ( ( activeMask & kCrossPhysThermalTemper ) != 0u ) {
		combinedTint = temperRgb;
	}
	if ( ( activeMask & kCrossPhysPhotoelasticStress ) != 0u && stressFringe.w > 1.0e-5f ) {
		const float fringeBlend = sSaturate( stressFringe.w / kSerPi ) * 0.65f;
		const SerF3 fringeRgb = makeF3( stressFringe.x, stressFringe.y, stressFringe.z );
		combinedTint = sMix3( combinedTint, fringeRgb, fringeBlend );
	}
	const float effRough = sClamp( baseRough + rippleOut.w, 0.02f, 1.0f );
	out.combinedTintAndRoughness = makeF4( combinedTint.x, combinedTint.y, combinedTint.z, effRough );
	out.diagnostics = makeF4( normalTiltRad, stressFringe.w / kSerTwoPi, coronaExcessRatio, oxideGrowthNm );
	return out;
}

// ============================================================================
// 6. Shared Material Shading Evaluators (Called by Metal 3.1 [[visible]] VFT
//    Functions AND CPU Parity Reference)
// ============================================================================

ORRA_SER_INLINE SerF4 serShadeMaterialDielectric( WaveShadeInput in ) {
	ORRA_SER_NO_FP_CONTRACT
	using namespace ser_detail;
	const SerF3 N = sSafeNormalize3( makeF3( in.normalAndRoughness.x, in.normalAndRoughness.y,
											 in.normalAndRoughness.z ) );
	const SerF3 V = sSafeNormalize3( makeF3( in.viewDirAndShadowVis.x, in.viewDirAndShadowVis.y,
											 in.viewDirAndShadowVis.z ) );
	const SerF3 L = sSafeNormalize3( makeF3( in.lightDirAndIntensity.x, in.lightDirAndIntensity.y,
											 in.lightDirAndIntensity.z ) );
	const SerF3 H = sSafeNormalize3( sAdd3( V, L ) );

	const float rough = sClamp( in.normalAndRoughness.w, 0.03f, 1.0f );
	const float alpha = rough * rough;
	const float ndl = sSaturate( sDot3( N, L ) );
	const float ndv = sClamp( sDot3( N, V ), 0.001f, 1.0f );
	const float ndh = sSaturate( sDot3( N, H ) );
	const float vdh = sSaturate( sDot3( V, H ) );

	const float ior = sClamp( in.opticsAndReflectVis.x, 1.01f, 3.0f );
	const float r0 = ( ior - 1.0f ) / ( ior + 1.0f );
	const float f0 = r0 * r0;
	const float F = fresnelSchlickScalar( vdh, f0 );
	const float spec = ggxD( ndh, alpha ) * ggxVisSmith( ndv, ndl, alpha ) * F;

	const SerF3 albedo = makeF3( in.baseColorAndMetallic.x, in.baseColorAndMetallic.y,
								 in.baseColorAndMetallic.z );
	const SerF3 lightCol = sScale3( makeF3( in.lightColorAndAmbient.x, in.lightColorAndAmbient.y,
											in.lightColorAndAmbient.z ),
									in.lightDirAndIntensity.w );
	const float shadowVis = sSaturate( in.viewDirAndShadowVis.w );
	const float reflVis = sSaturate( in.opticsAndReflectVis.w );

	const SerF3 diff = sScale3( albedo, ( 1.0f - F ) * kSerInvPi );
	const SerF3 direct = sScale3( sMul3( sAdd3( diff, makeF3( spec, spec, spec ) ), lightCol ),
								  ndl * shadowVis );
	const SerF3 ambient = sScale3( albedo, in.lightColorAndAmbient.w * ( 0.35f + 0.65f * reflVis ) );
	const SerF3 emissive = makeF3( in.emissiveAndThinFilm.x, in.emissiveAndThinFilm.y,
								   in.emissiveAndThinFilm.z );
	const SerF3 total = sAdd3( sAdd3( direct, ambient ), emissive );
	return makeF4( total.x, total.y, total.z, 1.0f );
}

ORRA_SER_INLINE SerF4 serShadeMaterialAnisotropicMetal( WaveShadeInput in ) {
	ORRA_SER_NO_FP_CONTRACT
	using namespace ser_detail;
	const SerF3 N = sSafeNormalize3( makeF3( in.normalAndRoughness.x, in.normalAndRoughness.y,
											 in.normalAndRoughness.z ) );
	const SerF3 rawT = makeF3( in.tangentAndAnisotropy.x, in.tangentAndAnisotropy.y,
							   in.tangentAndAnisotropy.z );
	const SerF3 projT = sSub3( rawT, sScale3( N, sDot3( rawT, N ) ) );
	SerF3 T = makeF3( 1.0f, 0.0f, 0.0f );
	SerF3 B = makeF3( 0.0f, 1.0f, 0.0f );
	if ( sDot3( projT, projT ) > 1.0e-8f ) {
		T = sSafeNormalize3( projT );
		B = sSafeNormalize3( sCross3( N, T ) );
	} else {
		sBuildOrthonormalBasis( N, T, B );
	}
	const SerF3 V = sSafeNormalize3( makeF3( in.viewDirAndShadowVis.x, in.viewDirAndShadowVis.y,
											 in.viewDirAndShadowVis.z ) );
	const SerF3 L = sSafeNormalize3( makeF3( in.lightDirAndIntensity.x, in.lightDirAndIntensity.y,
											 in.lightDirAndIntensity.z ) );
	const SerF3 H = sSafeNormalize3( sAdd3( V, L ) );

	const float rough = sClamp( in.normalAndRoughness.w, 0.04f, 1.0f );
	const float aniso = sClamp( in.tangentAndAnisotropy.w, -0.9f, 0.9f );
	const float aspect = sSqrt( sMax( 1.0f - 0.9f * sAbs( aniso ), 0.1f ) );
	const float ax = sMax( ( aniso >= 0.0f ) ? ( rough * rough / aspect ) : ( rough * rough * aspect ), 0.002f );
	const float ay = sMax( ( aniso >= 0.0f ) ? ( rough * rough * aspect ) : ( rough * rough / aspect ), 0.002f );

	const float ndl = sSaturate( sDot3( N, L ) );
	const float ndv = sClamp( sDot3( N, V ), 0.001f, 1.0f );
	const float ndh = sSaturate( sDot3( N, H ) );
	const float tdh = sDot3( T, H );
	const float bdh = sDot3( B, H );
	const float vdh = sSaturate( sDot3( V, H ) );

	// Burley/Heitz anisotropic GGX NDF.
	const float anisoTerm = ( tdh * tdh ) / ( ax * ax ) + ( bdh * bdh ) / ( ay * ay ) + ndh * ndh;
	const float D = 1.0f / sMax( kSerPi * ax * ay * anisoTerm * anisoTerm, 1.0e-7f );
	const float Vis = ggxVisSmith( ndv, ndl, 0.5f * ( ax + ay ) );

	const SerF3 f0 = makeF3( in.baseColorAndMetallic.x, in.baseColorAndMetallic.y,
							 in.baseColorAndMetallic.z );
	const SerF3 F = fresnelSchlickRgb( vdh, f0 );
	const SerF3 lightCol = sScale3( makeF3( in.lightColorAndAmbient.x, in.lightColorAndAmbient.y,
											in.lightColorAndAmbient.z ),
									in.lightDirAndIntensity.w );
	const float shadowVis = sSaturate( in.viewDirAndShadowVis.w );
	const float reflVis = sSaturate( in.opticsAndReflectVis.w );

	const SerF3 direct = sScale3( sMul3( sScale3( F, D * Vis ), lightCol ), ndl * shadowVis );
	const SerF3 envBounce = sScale3( f0, in.lightColorAndAmbient.w * ( 0.25f + 0.95f * reflVis ) );
	const SerF3 emissive = makeF3( in.emissiveAndThinFilm.x, in.emissiveAndThinFilm.y,
								   in.emissiveAndThinFilm.z );
	const SerF3 total = sAdd3( sAdd3( direct, envBounce ), emissive );
	return makeF4( total.x, total.y, total.z, 1.0f );
}

ORRA_SER_INLINE SerF4 serShadeMaterialThinFilmIridescent( WaveShadeInput in ) {
	ORRA_SER_NO_FP_CONTRACT
	using namespace ser_detail;
	const SerF3 N = sSafeNormalize3( makeF3( in.normalAndRoughness.x, in.normalAndRoughness.y,
											 in.normalAndRoughness.z ) );
	const SerF3 V = sSafeNormalize3( makeF3( in.viewDirAndShadowVis.x, in.viewDirAndShadowVis.y,
											 in.viewDirAndShadowVis.z ) );
	const SerF3 L = sSafeNormalize3( makeF3( in.lightDirAndIntensity.x, in.lightDirAndIntensity.y,
											 in.lightDirAndIntensity.z ) );
	const SerF3 H = sSafeNormalize3( sAdd3( V, L ) );

	const float rough = sClamp( in.normalAndRoughness.w, 0.03f, 1.0f );
	const float alpha = rough * rough;
	const float ndl = sSaturate( sDot3( N, L ) );
	const float ndv = sClamp( sDot3( N, V ), 0.05f, 1.0f );
	const float ndh = sSaturate( sDot3( N, H ) );
	const float vdh = sClamp( sDot3( V, H ), 0.05f, 1.0f );

	const float filmNm = sMax( in.emissiveAndThinFilm.w, 45.0f );
	const float filmIor = sClamp( in.opticsAndReflectVis.x, 1.25f, 2.8f );
	const SerF3 airyF = evalAiryThinFilmRgb( vdh, filmNm, 1.0f, filmIor, kSerDefaultSteelIorN,
											 kSerDefaultSteelIorK );

	const float D = ggxD( ndh, alpha );
	const float Vis = ggxVisSmith( ndv, ndl, alpha );
	const SerF3 baseCol = makeF3( in.baseColorAndMetallic.x, in.baseColorAndMetallic.y,
								  in.baseColorAndMetallic.z );
	const SerF3 lightCol = sScale3( makeF3( in.lightColorAndAmbient.x, in.lightColorAndAmbient.y,
											in.lightColorAndAmbient.z ),
									in.lightDirAndIntensity.w );
	const float shadowVis = sSaturate( in.viewDirAndShadowVis.w );
	const float reflVis = sSaturate( in.opticsAndReflectVis.w );

	const SerF3 diff = sScale3( baseCol, ( 1.0f - in.baseColorAndMetallic.w ) * 0.45f * kSerInvPi );
	const SerF3 spec = sScale3( airyF, D * Vis );
	const SerF3 direct = sScale3( sMul3( sAdd3( diff, spec ), lightCol ), ndl * shadowVis );
	const SerF3 ambient = sScale3( sMix3( baseCol, airyF, 0.6f ),
								   in.lightColorAndAmbient.w * ( 0.30f + 0.70f * reflVis ) );
	const SerF3 emissive = makeF3( in.emissiveAndThinFilm.x, in.emissiveAndThinFilm.y,
								   in.emissiveAndThinFilm.z );
	const SerF3 total = sAdd3( sAdd3( direct, ambient ), emissive );
	return makeF4( total.x, total.y, total.z, 1.0f );
}

ORRA_SER_INLINE SerF4 serShadeMaterialSubsurfaceOrganic( WaveShadeInput in ) {
	ORRA_SER_NO_FP_CONTRACT
	using namespace ser_detail;
	const SerF3 N = sSafeNormalize3( makeF3( in.normalAndRoughness.x, in.normalAndRoughness.y,
											 in.normalAndRoughness.z ) );
	const SerF3 V = sSafeNormalize3( makeF3( in.viewDirAndShadowVis.x, in.viewDirAndShadowVis.y,
											 in.viewDirAndShadowVis.z ) );
	const SerF3 L = sSafeNormalize3( makeF3( in.lightDirAndIntensity.x, in.lightDirAndIntensity.y,
											 in.lightDirAndIntensity.z ) );
	const SerF3 H = sSafeNormalize3( sAdd3( V, L ) );

	const float rough = sClamp( in.normalAndRoughness.w, 0.08f, 1.0f );
	const float alpha = rough * rough;
	const float rawNdl = sDot3( N, L );
	const float ndl = sSaturate( rawNdl );
	const float ndv = sClamp( sDot3( N, V ), 0.001f, 1.0f );
	const float ndh = sSaturate( sDot3( N, H ) );
	const float vdh = sSaturate( sDot3( V, H ) );

	// Physically motivated dual-lobe subsurface wrap + warm hemoglobin/dermal transmission tint.
	const float sssRadius = sClamp( in.opticsAndReflectVis.y, 0.05f, 1.0f );
	const float wrapNdl = sSaturate( ( rawNdl + 0.45f * sssRadius ) / ( 1.0f + 0.45f * sssRadius ) );
	const SerF3 albedo = makeF3( in.baseColorAndMetallic.x, in.baseColorAndMetallic.y,
								 in.baseColorAndMetallic.z );
	const SerF3 scatterTint = makeF3( 1.00f, 0.42f, 0.24f );
	const SerF3 sssDiffuse = sAdd3( sScale3( albedo, ndl * kSerInvPi ),
									sScale3( sMul3( albedo, scatterTint ),
											 sMax( wrapNdl - ndl, 0.0f ) * 0.85f * kSerInvPi ) );

	const float F = fresnelSchlickScalar( vdh, 0.028f );
	const float spec = ggxD( ndh, alpha ) * ggxVisSmith( ndv, ndl, alpha ) * F * ndl;
	const SerF3 lightCol = sScale3( makeF3( in.lightColorAndAmbient.x, in.lightColorAndAmbient.y,
											in.lightColorAndAmbient.z ),
									in.lightDirAndIntensity.w );
	const float shadowVis = sSaturate( in.viewDirAndShadowVis.w );
	const float reflVis = sSaturate( in.opticsAndReflectVis.w );

	const SerF3 direct = sScale3( sMul3( sAdd3( sssDiffuse, makeF3( spec, spec, spec ) ), lightCol ),
								  shadowVis );
	const SerF3 ambient = sScale3( albedo, in.lightColorAndAmbient.w * ( 0.40f + 0.60f * reflVis ) );
	const SerF3 emissive = makeF3( in.emissiveAndThinFilm.x, in.emissiveAndThinFilm.y,
								   in.emissiveAndThinFilm.z );
	const SerF3 total = sAdd3( sAdd3( direct, ambient ), emissive );
	return makeF4( total.x, total.y, total.z, 1.0f );
}

ORRA_SER_INLINE SerF4 serShadeMaterialWetDecayedStone( WaveShadeInput in ) {
	ORRA_SER_NO_FP_CONTRACT
	using namespace ser_detail;
	const SerF3 N = sSafeNormalize3( makeF3( in.normalAndRoughness.x, in.normalAndRoughness.y,
											 in.normalAndRoughness.z ) );
	const SerF3 V = sSafeNormalize3( makeF3( in.viewDirAndShadowVis.x, in.viewDirAndShadowVis.y,
											 in.viewDirAndShadowVis.z ) );
	const SerF3 L = sSafeNormalize3( makeF3( in.lightDirAndIntensity.x, in.lightDirAndIntensity.y,
											 in.lightDirAndIntensity.z ) );
	const SerF3 H = sSafeNormalize3( sAdd3( V, L ) );

	const float wetness = sSaturate( in.opticsAndReflectVis.z );
	const float baseRough = sClamp( in.normalAndRoughness.w, 0.05f, 1.0f );
	const float coatRough = sMix( baseRough, 0.06f, wetness );

	const float ndl = sSaturate( sDot3( N, L ) );
	const float ndv = sClamp( sDot3( N, V ), 0.001f, 1.0f );
	const float ndh = sSaturate( sDot3( N, H ) );
	const float vdh = sSaturate( sDot3( V, H ) );

	// Porous Lekner-Dorf wet darkening (darkens diffuse, boosts chroma & water clearcoat).
	const SerF3 dryAlbedo = makeF3( in.baseColorAndMetallic.x, in.baseColorAndMetallic.y,
									in.baseColorAndMetallic.z );
	const SerF3 wetAlbedo = makeF3( sPowPos( dryAlbedo.x, 1.0f + 0.85f * wetness ) * ( 1.0f - 0.35f * wetness ),
									sPowPos( dryAlbedo.y, 1.0f + 0.85f * wetness ) * ( 1.0f - 0.35f * wetness ),
									sPowPos( dryAlbedo.z, 1.0f + 0.85f * wetness ) * ( 1.0f - 0.35f * wetness ) );

	const float fWater = fresnelSchlickScalar( vdh, 0.0204f ) * wetness;
	const float coatSpec = ggxD( ndh, coatRough * coatRough ) * ggxVisSmith( ndv, ndl, coatRough * coatRough ) *
						   fWater;
	const float baseSpec = ggxD( ndh, baseRough * baseRough ) * ggxVisSmith( ndv, ndl, baseRough * baseRough ) *
						   fresnelSchlickScalar( vdh, 0.04f ) * ( 1.0f - 0.5f * wetness );

	const SerF3 lightCol = sScale3( makeF3( in.lightColorAndAmbient.x, in.lightColorAndAmbient.y,
											in.lightColorAndAmbient.z ),
									in.lightDirAndIntensity.w );
	const float shadowVis = sSaturate( in.viewDirAndShadowVis.w );
	const float reflVis = sSaturate( in.opticsAndReflectVis.w );

	const SerF3 diff = sScale3( wetAlbedo, ( 1.0f - fWater ) * kSerInvPi );
	const float totalSpec = coatSpec + baseSpec;
	const SerF3 direct = sScale3( sMul3( sAdd3( diff, makeF3( totalSpec, totalSpec, totalSpec ) ), lightCol ),
								  ndl * shadowVis );
	const SerF3 ambient = sScale3( wetAlbedo, in.lightColorAndAmbient.w * ( 0.30f + 0.70f * reflVis ) );
	const SerF3 emissive = makeF3( in.emissiveAndThinFilm.x, in.emissiveAndThinFilm.y,
								   in.emissiveAndThinFilm.z );
	const SerF3 total = sAdd3( sAdd3( direct, ambient ), emissive );
	return makeF4( total.x, total.y, total.z, 1.0f );
}

ORRA_SER_INLINE SerF4 serShadeMaterialEmissiveCorona( WaveShadeInput in ) {
	ORRA_SER_NO_FP_CONTRACT
	using namespace ser_detail;
	const SerF3 N = sSafeNormalize3( makeF3( in.normalAndRoughness.x, in.normalAndRoughness.y,
											 in.normalAndRoughness.z ) );
	const SerF3 V = sSafeNormalize3( makeF3( in.viewDirAndShadowVis.x, in.viewDirAndShadowVis.y,
											 in.viewDirAndShadowVis.z ) );
	const SerF3 L = sSafeNormalize3( makeF3( in.lightDirAndIntensity.x, in.lightDirAndIntensity.y,
											 in.lightDirAndIntensity.z ) );
	const float ndl = sSaturate( sDot3( N, L ) );
	const float ndv = sSaturate( sDot3( N, V ) );
	const float rimBoost = 0.65f + 0.75f * ( 1.0f - ndv ) * ( 1.0f - ndv );

	const SerF3 baseCol = makeF3( in.baseColorAndMetallic.x, in.baseColorAndMetallic.y,
								  in.baseColorAndMetallic.z );
	const SerF3 emissive = makeF3( in.emissiveAndThinFilm.x, in.emissiveAndThinFilm.y,
								   in.emissiveAndThinFilm.z );
	const SerF3 lightCol = sScale3( makeF3( in.lightColorAndAmbient.x, in.lightColorAndAmbient.y,
											in.lightColorAndAmbient.z ),
									in.lightDirAndIntensity.w );
	const float shadowVis = sSaturate( in.viewDirAndShadowVis.w );

	const SerF3 direct = sScale3( sMul3( baseCol, lightCol ), 0.35f * kSerInvPi * ndl * shadowVis );
	const SerF3 glow = sScale3( sAdd3( emissive, sScale3( baseCol, 0.25f ) ), rimBoost );
	const SerF3 total = sAdd3( direct, glow );
	return makeF4( total.x, total.y, total.z, 1.0f );
}

// Host / fallback dispatch matching the exact 6 Metal 3.1 [[visible]] VFT functions.
ORRA_SER_INLINE SerF4 serDispatchMaterialShaderByIndex( uint32_t vftIndex, WaveShadeInput in ) {
	switch ( vftIndex % kSerVftArchetypeCount ) {
		case kMatClassDielectric:
			return serShadeMaterialDielectric( in );
		case kMatClassAnisotropicMetal:
			return serShadeMaterialAnisotropicMetal( in );
		case kMatClassThinFilmIridescent:
			return serShadeMaterialThinFilmIridescent( in );
		case kMatClassSubsurfaceOrganic:
			return serShadeMaterialSubsurfaceOrganic( in );
		case kMatClassWetDecayedStone:
			return serShadeMaterialWetDecayedStone( in );
		case kMatClassEmissiveCorona:
		default:
			return serShadeMaterialEmissiveCorona( in );
	}
}

// Shared helper assembling WaveShadeInput identically on CPU & Metal 3.1 GPU.
ORRA_SER_INLINE WaveShadeInput serBuildWaveShadeInput( VisBufferSampleGpu vis, WaveMaterialDescriptorGpu mat,
													   WaveCompactionUniformsGpu u, float shadowVis,
													   float reflectVis, bool hasCrossPhysics,
													   CrossPhysicsOpticalOutputGpu crossOut ) {
	ORRA_SER_NO_FP_CONTRACT
	using namespace ser_detail;
	WaveShadeInput out;
	const SerF3 worldPos = makeF3( vis.worldPosAndDepth.x, vis.worldPosAndDepth.y, vis.worldPosAndDepth.z );
	const SerF3 camPos = makeF3( u.cameraPosAndTime.x, u.cameraPosAndTime.y, u.cameraPosAndTime.z );
	const SerF3 V = sSafeNormalize3( sSub3( camPos, worldPos ) );
	const SerF3 L = sSafeNormalize3( makeF3( u.lightDirAndIntensity.x, u.lightDirAndIntensity.y,
											 u.lightDirAndIntensity.z ) );

	SerF3 N = sSafeNormalize3( makeF3( vis.normalAndRoughness.x, vis.normalAndRoughness.y,
									   vis.normalAndRoughness.z ) );
	float rough = sClamp( vis.normalAndRoughness.w * sMax( mat.specAndSubsurface.y, 0.1f ), 0.02f, 1.0f );
	SerF3 baseCol = makeF3( mat.baseColorAndOpacity.x, mat.baseColorAndOpacity.y, mat.baseColorAndOpacity.z );
	SerF3 emissive = makeF3( mat.coatAndEmissive.x, mat.coatAndEmissive.y, mat.coatAndEmissive.z );
	float thinFilmNm = mat.specAndSubsurface.z;

	if ( hasCrossPhysics ) {
		N = sSafeNormalize3( makeF3( crossOut.perturbedNormalAndShimmer.x,
									 crossOut.perturbedNormalAndShimmer.y,
									 crossOut.perturbedNormalAndShimmer.z ) );
		rough = sClamp( rough + crossOut.perturbedNormalAndShimmer.w, 0.02f, 1.0f );
		const SerF3 tint = makeF3( crossOut.combinedTintAndRoughness.x, crossOut.combinedTintAndRoughness.y,
								   crossOut.combinedTintAndRoughness.z );
		baseCol = sMul3( baseCol, tint );
		emissive = sAdd3( emissive, makeF3( crossOut.coronaEmissionAndFluorescence.x,
											crossOut.coronaEmissionAndFluorescence.y,
											crossOut.coronaEmissionAndFluorescence.z ) );
		if ( crossOut.temperReflectanceAndOxideNm.w > 0.0f ) {
			thinFilmNm = crossOut.temperReflectanceAndOxideNm.w;
		}
	}

	const float aniso = ( sAbs( vis.tangentAndAnisotropy.w ) > 1.0e-4f ) ? vis.tangentAndAnisotropy.w
																		 : mat.anisotropy;
	out.worldPosAndDepth = vis.worldPosAndDepth;
	out.normalAndRoughness = makeF4( N.x, N.y, N.z, rough );
	out.tangentAndAnisotropy = makeF4( vis.tangentAndAnisotropy.x, vis.tangentAndAnisotropy.y,
									   vis.tangentAndAnisotropy.z, aniso );
	out.viewDirAndShadowVis = makeF4( V.x, V.y, V.z, shadowVis );
	out.lightDirAndIntensity = makeF4( L.x, L.y, L.z, u.lightDirAndIntensity.w );
	out.baseColorAndMetallic = makeF4( baseCol.x, baseCol.y, baseCol.z, mat.specAndSubsurface.x );
	out.emissiveAndThinFilm = makeF4( emissive.x, emissive.y, emissive.z, thinFilmNm );
	out.opticsAndReflectVis = makeF4( mat.ior, mat.specAndSubsurface.w, mat.coatAndEmissive.w, reflectVis );
	out.lightColorAndAmbient = u.lightColorAndAmbient;
	return out;
}

} // namespace frontier
} // namespace shaders
} // namespace engine

#endif // ORRA_ENGINE_SHADERS_FRONTIER_TBDR_WAVE_COMPACTION_SER_AND_CROSS_PHYSICS_OPTICS_H_INCLUDED
