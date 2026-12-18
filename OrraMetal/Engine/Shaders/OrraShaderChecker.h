#pragma once
#ifndef ORRA_SHADER_CHECKER_H_INCLUDED
#define ORRA_SHADER_CHECKER_H_INCLUDED

// ============================================================================
// OrraShaderChecker.h — Dual C++20 / Objective-C++ / Metal 3.1 Shared POD ABI
// & Single-Source-of-Truth Physical BRDF + Perceptual Colorimetry Kernels
//
// Compiles cleanly under:
//   - C++20:         -x c++ -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -Wall -Wextra -Werror
//   - Metal 3.1:     -std=metal3.1 -Wall -Werror
//
// 100% engine-generic. Zero project-specific dependencies.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_SHK_F2 metal::float2
#define ORRA_SHK_F3 metal::float3
#define ORRA_SHK_F4 metal::float4
#define ORRA_SHK_INLINE inline
#define ORRA_SHK_NODISCARD
#define ORRA_SHK_THREAD thread
#define ORRA_SHK_CONST static constant constexpr
#define ORRA_SHK_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_SHK_F2 simd_float2
#define ORRA_SHK_F3 simd_float3
#define ORRA_SHK_F4 simd_float4
#define ORRA_SHK_INLINE inline
#define ORRA_SHK_NODISCARD [[nodiscard]]
#define ORRA_SHK_THREAD
#define ORRA_SHK_CONST inline constexpr
#ifdef __clang__
#define ORRA_SHK_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_SHK_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace shaders {

ORRA_SHK_CONST float kCheckerPi = 3.14159265358979323846f;
ORRA_SHK_CONST float kCheckerTwoPi = 6.28318530717958647692f;
ORRA_SHK_CONST float kCheckerInvPi = 0.31830988618379067154f;
ORRA_SHK_CONST float kCheckerDegToRad = 0.01745329251994329577f;
ORRA_SHK_CONST float kCheckerRadToDeg = 57.2957795130823208768f;
ORRA_SHK_CONST uint32_t kLookDevPresetCount = 6u;
ORRA_SHK_CONST uint32_t kCheckerCompareTileDim = 16u;
ORRA_SHK_CONST uint32_t kCheckerCompareHaloRadius = 2u;
ORRA_SHK_CONST uint32_t kCheckerCompareHaloDim = kCheckerCompareTileDim + 2u * kCheckerCompareHaloRadius; // 20x20 halo

enum class LookDevLightPreset : uint32_t {
	Midday = 0u,
	Overcast = 1u,
	Moonlight = 2u,
	Candlelight = 3u,
	Cavity = 4u,
	GrazingRim = 5u,
};

enum class CheckerFaultBit : uint32_t {
	None = 0u,
	ForceDivZeroNan = 1u << 0u,
	ForceNegativeRadiance = 1u << 1u,
	ForcePositiveInf = 1u << 2u,
};

// ============================================================================
// Portable Dual C++20 / Metal 3.1 Precise Math & Bit-Level IEEE-754 Helpers
// ============================================================================

ORRA_SHK_NODISCARD ORRA_SHK_INLINE ORRA_SHK_F2 shkMakeF2( float x, float y ) {
#ifdef __METAL_VERSION__
	return metal::float2( x, y );
#else
	return simd_make_float2( x, y );
#endif
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE ORRA_SHK_F3 shkMakeF3( float x, float y, float z ) {
#ifdef __METAL_VERSION__
	return metal::float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE ORRA_SHK_F4 shkMakeF4( float x, float y, float z, float w ) {
#ifdef __METAL_VERSION__
	return metal::float4( x, y, z, w );
#else
	return simd_make_float4( x, y, z, w );
#endif
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE uint32_t shkFloatToBits( float x ) {
#ifdef __METAL_VERSION__
	return as_type<uint32_t>( x );
#else
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	return bits;
#endif
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkBitsToFloat( uint32_t bits ) {
#ifdef __METAL_VERSION__
	return as_type<float>( bits );
#else
	float val = 0.0f;
	std::memcpy( &val, &bits, sizeof( val ) );
	return val;
#endif
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE bool shkIsNanBits( float x ) {
	const uint32_t b = shkFloatToBits( x );
	return ( ( b & 0x7F800000u ) == 0x7F800000u ) && ( ( b & 0x007FFFFFu ) != 0u );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE bool shkIsInfBits( float x ) {
	const uint32_t b = shkFloatToBits( x );
	return ( ( b & 0x7F800000u ) == 0x7F800000u ) && ( ( b & 0x007FFFFFu ) == 0u );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE bool shkIsFiniteBits( float x ) {
	return ( shkFloatToBits( x ) & 0x7F800000u ) != 0x7F800000u;
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkMax( float a, float b ) {
	return ( a > b ) ? a : b;
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkMin( float a, float b ) {
	return ( a < b ) ? a : b;
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkClamp( float x, float lo, float hi ) {
	return ( x < lo ) ? lo : ( ( x > hi ) ? hi : x );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkSaturate( float x ) {
	return shkClamp( x, 0.0f, 1.0f );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkAbs( float x ) {
	return ( x < 0.0f ) ? -x : x;
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkMix( float a, float b, float t ) {
	ORRA_SHK_NO_FP_CONTRACT
	return a + ( b - a ) * t;
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE ORRA_SHK_F3 shkMix3( ORRA_SHK_F3 a, ORRA_SHK_F3 b, float t ) {
	ORRA_SHK_NO_FP_CONTRACT
	return shkMakeF3( shkMix( a.x, b.x, t ), shkMix( a.y, b.y, t ), shkMix( a.z, b.z, t ) );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkSqrt( float x ) {
	const float sx = ( x > 0.0f ) ? x : 0.0f;
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( sx );
#else
	return std::sqrt( sx );
#endif
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkDiv( float num, float den ) {
#ifdef __METAL_VERSION__
	return metal::precise::divide( num, den );
#else
	return num / den;
#endif
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkSin( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkCos( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkExp( float x ) {
	const float cx = shkClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkPow( float base, float exponent ) {
	if ( base <= 0.0f ) {
		if ( exponent > 0.0f ) {
			return 0.0f;
		}
		if ( exponent == 0.0f ) {
			return 1.0f;
		}
		base = 1.0e-30f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::pow( base, exponent );
#else
	return std::pow( base, exponent );
#endif
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkAtan2( float y, float x ) {
	if ( y == 0.0f && x == 0.0f ) {
		return 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkDot3( ORRA_SHK_F3 a, ORRA_SHK_F3 b ) {
	ORRA_SHK_NO_FP_CONTRACT
	return ( a.x * b.x ) + ( a.y * b.y ) + ( a.z * b.z );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkLength3( ORRA_SHK_F3 v ) {
	ORRA_SHK_NO_FP_CONTRACT
	return shkSqrt( shkDot3( v, v ) );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE ORRA_SHK_F3 shkSafeNormalize3( ORRA_SHK_F3 v, ORRA_SHK_F3 fallback ) {
	ORRA_SHK_NO_FP_CONTRACT
	const float lenSq = shkDot3( v, v );
	if ( !shkIsFiniteBits( lenSq ) || lenSq <= 1.0e-16f ) {
		return fallback;
	}
	const float invLen = shkDiv( 1.0f, shkSqrt( lenSq ) );
	return shkMakeF3( v.x * invLen, v.y * invLen, v.z * invLen );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkRadicalInverseVdC( uint32_t bits ) {
	ORRA_SHK_NO_FP_CONTRACT
	bits = ( bits << 16u ) | ( bits >> 16u );
	bits = ( ( bits & 0x55555555u ) << 1u ) | ( ( bits & 0xAAAAAAAAu ) >> 1u );
	bits = ( ( bits & 0x33333333u ) << 2u ) | ( ( bits & 0xCCCCCCCCu ) >> 2u );
	bits = ( ( bits & 0x0F0F0F0Fu ) << 4u ) | ( ( bits & 0xF0F0F0F0u ) >> 4u );
	bits = ( ( bits & 0x00FF00FFu ) << 8u ) | ( ( bits & 0xFF00FF00u ) >> 8u );
	return static_cast<float>( bits ) * 2.3283064365386963e-10f;
}

// ============================================================================
// Exact Cross-Boundary POD Structs (CPU C++20 <-> Metal 3.1 ABI)
// ============================================================================

struct alignas( 16 ) CheckerMaterialParams {
	ORRA_SHK_F4 baseColorMetallic;      // offset  0: xyz = baseColor, w = metallic
	ORRA_SHK_F4 roughnessIorWetnessAge; // offset 16: x = roughness, y = ior, z = wetness, w = ageYears
	ORRA_SHK_F4 sheenCoatParams;        // offset 32: x = sheenWeight, y = sheenRough, z = coatWeight, w = coatRough
	float energyScale;                  // offset 48: 1.0 = physical, > 1.0 = intentional energy-creating test
	float asymmetryBias;                // offset 52: 0.0 = reciprocal, > 0.0 = intentional Helmholtz violation
	uint32_t faultInjectionMask;        // offset 56: CheckerFaultBit mask
	uint32_t activeFeatureMask;         // offset 60: active shader feature bitmask
};
static_assert( sizeof( CheckerMaterialParams ) == 64u, "CheckerMaterialParams ABI must be 64 bytes" );
static_assert( alignof( CheckerMaterialParams ) == 16u, "CheckerMaterialParams ABI must be 16-byte aligned" );

struct alignas( 16 ) WhiteFurnaceParams {
	uint32_t roughnessSteps;    // offset  0
	uint32_t angleSteps;        // offset  4
	uint32_t hemisphereSamples; // offset  8
	uint32_t reserved;          // offset 12
	float minRoughness;         // offset 16
	float maxRoughness;         // offset 20
	float maxAngleDeg;          // offset 24
	float maxAllowedAlbedo;     // offset 28
};
static_assert( sizeof( WhiteFurnaceParams ) == 32u, "WhiteFurnaceParams ABI must be 32 bytes" );
static_assert( alignof( WhiteFurnaceParams ) == 16u, "WhiteFurnaceParams ABI must be 16-byte aligned" );

struct alignas( 16 ) WhiteFurnaceCellResult {
	float roughness;                // offset  0
	float viewAngleDeg;             // offset  4
	float directionalAlbedoR;       // offset  8
	float directionalAlbedoG;       // offset 12
	float directionalAlbedoB;       // offset 16
	float maxChannelAlbedo;         // offset 20
	uint32_t nanInfDetected;        // offset 24
	uint32_t energyViolationDetected; // offset 28
};
static_assert( sizeof( WhiteFurnaceCellResult ) == 32u, "WhiteFurnaceCellResult ABI must be 32 bytes" );
static_assert( alignof( WhiteFurnaceCellResult ) == 16u, "WhiteFurnaceCellResult ABI must be 16-byte aligned" );

struct alignas( 16 ) HelmholtzPairInput {
	ORRA_SHK_F4 wiRough;      // offset  0: xyz = wi (unit), w = roughness
	ORRA_SHK_F4 woMetallic;   // offset 16: xyz = wo (unit), w = metallic
	ORRA_SHK_F4 baseColorIor; // offset 32: xyz = baseColor, w = ior
};
static_assert( sizeof( HelmholtzPairInput ) == 48u, "HelmholtzPairInput ABI must be 48 bytes" );
static_assert( alignof( HelmholtzPairInput ) == 16u, "HelmholtzPairInput ABI must be 16-byte aligned" );

struct alignas( 16 ) HelmholtzPairOutput {
	ORRA_SHK_F4 fWiWo; // offset  0: xyz = f_r(wi, wo), w = maxChannelAbsDiff
	ORRA_SHK_F4 fWoWi; // offset 16: xyz = f_r(wo, wi), w = violationFlag (0 or 1)
};
static_assert( sizeof( HelmholtzPairOutput ) == 32u, "HelmholtzPairOutput ABI must be 32 bytes" );
static_assert( alignof( HelmholtzPairOutput ) == 16u, "HelmholtzPairOutput ABI must be 16-byte aligned" );

struct alignas( 16 ) CornerFuzzCase {
	ORRA_SHK_F4 normalAndTag;            // offset  0: xyz = N (may be zero!), w = caseTag
	ORRA_SHK_F4 tangentAndRough;         // offset 16: xyz = T (may be zero!), w = roughness
	ORRA_SHK_F4 viewAndCosOverride;      // offset 32: xyz = V, w = forcedCosOverride (< 0 = disabled)
	ORRA_SHK_F4 lightAndIor;             // offset 48: xyz = L, w = ior
	ORRA_SHK_F4 wetnessAgeMetallicFault; // offset 64: x = wetness, y = ageYears, z = metallic, w = faultMask
};
static_assert( sizeof( CornerFuzzCase ) == 80u, "CornerFuzzCase ABI must be 80 bytes" );
static_assert( alignof( CornerFuzzCase ) == 16u, "CornerFuzzCase ABI must be 16-byte aligned" );

struct alignas( 8 ) CornerFuzzTrapCounters {
	uint32_t nanCount;              // offset  0
	uint32_t infCount;              // offset  4
	uint32_t negativeRadianceCount; // offset  8
	uint32_t energyOverflowCount;   // offset 12
	uint32_t casesEvaluated;        // offset 16
	uint32_t firstFailCaseIndex;    // offset 20 (init to 0xFFFFFFFFu)
	uint32_t firstFailFlags;        // offset 24 (bit0=NaN, bit1=Inf, bit2=Neg, bit3=Overflow)
	uint32_t reserved;              // offset 28
};
static_assert( sizeof( CornerFuzzTrapCounters ) == 32u, "CornerFuzzTrapCounters ABI must be 32 bytes" );
static_assert( alignof( CornerFuzzTrapCounters ) == 8u, "CornerFuzzTrapCounters ABI must be 8-byte aligned" );

#ifdef __METAL_VERSION__
struct alignas( 8 ) CornerFuzzTrapCountersGpu {
	metal::atomic_uint nanCount;
	metal::atomic_uint infCount;
	metal::atomic_uint negativeRadianceCount;
	metal::atomic_uint energyOverflowCount;
	metal::atomic_uint casesEvaluated;
	metal::atomic_uint firstFailCaseIndex;
	metal::atomic_uint firstFailFlags;
	uint32_t reserved;
};
static_assert( sizeof( CornerFuzzTrapCountersGpu ) == 32u,
			   "CornerFuzzTrapCountersGpu ABI must match CornerFuzzTrapCounters" );
static_assert( alignof( CornerFuzzTrapCountersGpu ) == 8u,
			   "CornerFuzzTrapCountersGpu ABI must be 8-byte aligned" );
#endif

struct alignas( 16 ) ParityEvalInput {
	ORRA_SHK_F4 normalRough;      // offset  0: xyz = N, w = roughness
	ORRA_SHK_F4 viewMetallic;     // offset 16: xyz = V, w = metallic
	ORRA_SHK_F4 lightIor;         // offset 32: xyz = L, w = ior
	ORRA_SHK_F4 baseColorWetness; // offset 48: xyz = baseColor, w = wetness
};
static_assert( sizeof( ParityEvalInput ) == 64u, "ParityEvalInput ABI must be 64 bytes" );
static_assert( alignof( ParityEvalInput ) == 16u, "ParityEvalInput ABI must be 16-byte aligned" );

struct alignas( 16 ) ParityEvalOutput {
	ORRA_SHK_F4 brdfAndFresnel; // offset  0: xyz = total BRDF, w = Fresnel scalar
	ORRA_SHK_F4 lobesAndEnergy; // offset 16: x = diffuseLobe, y = specLobe, z = coatLobe, w = sheenLobe
};
static_assert( sizeof( ParityEvalOutput ) == 32u, "ParityEvalOutput ABI must be 32 bytes" );
static_assert( alignof( ParityEvalOutput ) == 16u, "ParityEvalOutput ABI must be 16-byte aligned" );

struct alignas( 16 ) LookDevSphereParams {
	uint32_t width;                   // offset  0
	uint32_t height;                  // offset  4
	uint32_t presetIndex;             // offset  8 (LookDevLightPreset)
	uint32_t reserved;                // offset 12
	ORRA_SHK_F4 keyLightDirIntensity; // offset 16: xyz = normalized L, w = key intensity
	ORRA_SHK_F4 keyLightColorAmbient; // offset 32: xyz = key linear RGB, w = ambient sky intensity
	ORRA_SHK_F4 rimLightDirIntensity; // offset 48: xyz = rim/fill L, w = rim intensity
};
static_assert( sizeof( LookDevSphereParams ) == 64u, "LookDevSphereParams ABI must be 64 bytes" );
static_assert( alignof( LookDevSphereParams ) == 16u, "LookDevSphereParams ABI must be 16-byte aligned" );

struct alignas( 8 ) LookDevPerceptualMetricsPod {
	uint32_t presetIndex;      // offset  0
	uint32_t spherePixelCount; // offset  4
	float ciede2000Mean;       // offset  8
	float ciede2000Max;        // offset 12
	float ssim;                // offset 16
	float flipMean;            // offset 20
	float flipMax;             // offset 24
	float psnrDb;              // offset 28
	uint32_t nanPixelCount;    // offset 32
	uint32_t passed;           // offset 36
	uint32_t pad0;             // offset 40
	uint32_t pad1;             // offset 44
};
static_assert( sizeof( LookDevPerceptualMetricsPod ) == 48u, "LookDevPerceptualMetricsPod ABI must be 48 bytes" );
static_assert( alignof( LookDevPerceptualMetricsPod ) == 8u, "LookDevPerceptualMetricsPod ABI must be 8-byte aligned" );

struct alignas( 8 ) CheckerGateStatusPod {
	uint32_t gateIndex;     // offset  0 (1..7)
	uint32_t passed;        // offset  4
	uint32_t errorCount;    // offset  8
	uint32_t warningCount;  // offset 12
	float primaryMetric;    // offset 16
	float elapsedMs;        // offset 20
	uint32_t secondaryCode; // offset 24
	uint32_t reserved;      // offset 28
};
static_assert( sizeof( CheckerGateStatusPod ) == 32u, "CheckerGateStatusPod ABI must be 32 bytes" );
static_assert( alignof( CheckerGateStatusPod ) == 8u, "CheckerGateStatusPod ABI must be 8-byte aligned" );

struct alignas( 8 ) CheckerSevenGateSummaryPod {
	CheckerGateStatusPod gates[7]; // offset   0..223
	uint32_t allPassed;            // offset 224
	uint32_t disabledBypass;       // offset 228
	uint32_t passedGateMask;       // offset 232
	uint32_t failedGateMask;       // offset 236
	float totalElapsedMs;          // offset 240
	uint32_t rooflineGradeAscii;   // offset 244
	uint32_t reserved0;            // offset 248
	uint32_t reserved1;            // offset 252
};
static_assert( sizeof( CheckerSevenGateSummaryPod ) == 256u, "CheckerSevenGateSummaryPod ABI must be 256 bytes" );
static_assert( alignof( CheckerSevenGateSummaryPod ) == 8u, "CheckerSevenGateSummaryPod ABI must be 8-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<CheckerMaterialParams>, "CheckerMaterialParams must be POD" );
static_assert( std::is_trivially_copyable_v<WhiteFurnaceParams>, "WhiteFurnaceParams must be POD" );
static_assert( std::is_trivially_copyable_v<WhiteFurnaceCellResult>, "WhiteFurnaceCellResult must be POD" );
static_assert( std::is_trivially_copyable_v<HelmholtzPairInput>, "HelmholtzPairInput must be POD" );
static_assert( std::is_trivially_copyable_v<HelmholtzPairOutput>, "HelmholtzPairOutput must be POD" );
static_assert( std::is_trivially_copyable_v<CornerFuzzCase>, "CornerFuzzCase must be POD" );
static_assert( std::is_trivially_copyable_v<CornerFuzzTrapCounters>, "CornerFuzzTrapCounters must be POD" );
static_assert( std::is_trivially_copyable_v<ParityEvalInput>, "ParityEvalInput must be POD" );
static_assert( std::is_trivially_copyable_v<ParityEvalOutput>, "ParityEvalOutput must be POD" );
static_assert( std::is_trivially_copyable_v<LookDevSphereParams>, "LookDevSphereParams must be POD" );
static_assert( std::is_trivially_copyable_v<LookDevPerceptualMetricsPod>, "LookDevPerceptualMetricsPod must be POD" );
static_assert( std::is_trivially_copyable_v<CheckerGateStatusPod>, "CheckerGateStatusPod must be POD" );
static_assert( std::is_trivially_copyable_v<CheckerSevenGateSummaryPod>, "CheckerSevenGateSummaryPod must be POD" );
#endif

// ============================================================================
// Single-Source-of-Truth Physically Based BRDF (Energy-Conserving & Reciprocal)
// Identical on CPU C++20 and Metal 3.1 with clang fp contract(off).
// ============================================================================

struct ShkBrdfResult {
	ORRA_SHK_F3 totalBrdf;
	float fresnelScalar;
	float diffuseScalar;
	float specScalar;
	float coatScalar;
	float sheenScalar;
};

// Numerically exact FP32 GGX NDF (Lagarde / Filament form: D = 1 / (pi * (alpha * c^2 + sin^2 / alpha)^2)).
// Avoids catastrophic cancellation of (a^2 - 1.0f) in FP32 for smooth surfaces (roughness=0.01 -> alpha=1e-4, a^2=1e-8 < FLT_EPSILON/2).
ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkGgxDistribution( float nDotH, float alpha ) {
	ORRA_SHK_NO_FP_CONTRACT
	const float a = shkMax( alpha, 1.0e-4f );
	const float c = shkSaturate( nDotH );
	const float c2 = c * c;
	const float sin2 = shkMax( 1.0f - c2, 0.0f );
	const float m = a * c2 + shkDiv( sin2, a );
	return shkDiv( 1.0f, shkMax( kCheckerPi * m * m, 1.0e-30f ) );
}

// Vector-form GGX NDF using |N x H|^2 = sin^2(theta_h) to retain full 24-bit FP32 precision near the mirror peak (N.H -> 1).
ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkGgxDistributionNH( ORRA_SHK_F3 n, ORRA_SHK_F3 h, float alpha ) {
	ORRA_SHK_NO_FP_CONTRACT
	const float a = shkMax( alpha, 1.0e-4f );
	const float c = shkSaturate( shkDot3( n, h ) );
	const float cx = n.y * h.z - n.z * h.y;
	const float cy = n.z * h.x - n.x * h.z;
	const float cz = n.x * h.y - n.y * h.x;
	const float sin2 = cx * cx + cy * cy + cz * cz;
	const float m = a * ( c * c ) + shkDiv( sin2, a );
	return shkDiv( 1.0f, shkMax( kCheckerPi * m * m, 1.0e-30f ) );
}

// Height-correlated Smith-GGX visibility term V(nDotV, nDotL) — strictly symmetric in V and L!
ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkSmithGgxVisibility( float nDotV, float nDotL, float alpha ) {
	ORRA_SHK_NO_FP_CONTRACT
	const float a2 = alpha * alpha;
	const float nv = shkMax( nDotV, 1.0e-5f );
	const float nl = shkMax( nDotL, 1.0e-5f );
	const float ggxV = nl * shkSqrt( ( nv * nv ) * ( 1.0f - a2 ) + a2 );
	const float ggxL = nv * shkSqrt( ( nl * nl ) * ( 1.0f - a2 ) + a2 );
	return shkDiv( 0.5f, shkMax( ggxV + ggxL, 1.0e-5f ) );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkSchlickScalar( float f0, float cosTheta ) {
	ORRA_SHK_NO_FP_CONTRACT
	const float m = shkSaturate( 1.0f - cosTheta );
	const float m2 = m * m;
	return f0 + ( 1.0f - f0 ) * ( m2 * m2 * m );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE ORRA_SHK_F3 shkSchlickF3( ORRA_SHK_F3 f0, float cosTheta ) {
	ORRA_SHK_NO_FP_CONTRACT
	const float m = shkSaturate( 1.0f - cosTheta );
	const float m2 = m * m;
	const float m5 = m2 * m2 * m;
	return shkMakeF3( f0.x + ( 1.0f - f0.x ) * m5, f0.y + ( 1.0f - f0.y ) * m5, f0.z + ( 1.0f - f0.z ) * m5 );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkDielectricF0FromIor( float ior ) {
	ORRA_SHK_NO_FP_CONTRACT
	const float safeIor = shkClamp( ior, 1.0f, 4.0f );
	const float r = shkDiv( safeIor - 1.0f, safeIor + 1.0f );
	return shkClamp( r * r, 0.0f, 0.99f );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE ShkBrdfResult shkEvaluateCanonicalBrdf( ORRA_SHK_F3 rawN,
																		   ORRA_SHK_F3 rawV,
																		   ORRA_SHK_F3 rawL,
																		   CheckerMaterialParams mat ) {
	ORRA_SHK_NO_FP_CONTRACT
	ShkBrdfResult res;
	res.totalBrdf = shkMakeF3( 0.0f, 0.0f, 0.0f );
	res.fresnelScalar = 0.0f;
	res.diffuseScalar = 0.0f;
	res.specScalar = 0.0f;
	res.coatScalar = 0.0f;
	res.sheenScalar = 0.0f;

	// Intentional fault injection hooks for Gate 3 adversarial verifier negative controls.
	if ( ( mat.faultInjectionMask & static_cast<uint32_t>( CheckerFaultBit::ForceDivZeroNan ) ) != 0u ) {
		const float dynDen = mat.energyScale - mat.energyScale;
		const float badVal = shkDiv( dynDen, dynDen );
		res.totalBrdf = shkMakeF3( badVal, badVal, badVal );
		return res;
	}
	if ( ( mat.faultInjectionMask & static_cast<uint32_t>( CheckerFaultBit::ForcePositiveInf ) ) != 0u ) {
		const float posInf = shkBitsToFloat( 0x7F800000u );
		res.totalBrdf = shkMakeF3( posInf, posInf, posInf );
		return res;
	}
	if ( ( mat.faultInjectionMask & static_cast<uint32_t>( CheckerFaultBit::ForceNegativeRadiance ) ) != 0u ) {
		res.totalBrdf = shkMakeF3( -0.25f, -0.10f, -0.05f );
		return res;
	}

	const ORRA_SHK_F3 n = shkSafeNormalize3( rawN, shkMakeF3( 0.0f, 0.0f, 1.0f ) );
	const ORRA_SHK_F3 v = shkSafeNormalize3( rawV, n );
	const ORRA_SHK_F3 l = shkSafeNormalize3( rawL, n );

	const float nDotV = shkDot3( n, v );
	const float nDotL = shkDot3( n, l );
	if ( nDotV <= 1.0e-6f || nDotL <= 1.0e-6f ) {
		return res;
	}

	const ORRA_SHK_F3 hSum = shkMakeF3( v.x + l.x, v.y + l.y, v.z + l.z );
	const float hLenSq = shkDot3( hSum, hSum );
	if ( hLenSq <= 1.0e-12f ) {
		return res;
	}
	const float invHLen = shkDiv( 1.0f, shkSqrt( hLenSq ) );
	const ORRA_SHK_F3 h = shkMakeF3( hSum.x * invHLen, hSum.y * invHLen, hSum.z * invHLen );

	const float nDotH = shkSaturate( shkDot3( n, h ) );
	// Symmetrized vDotH guarantees exact Helmholtz reciprocity even under FP rounding!
	const float vDotH = shkSaturate( 0.5f * ( shkDot3( v, h ) + shkDot3( l, h ) ) );

	const float wet = shkSaturate( mat.roughnessIorWetnessAge.z );
	const float ageYears = shkMax( mat.roughnessIorWetnessAge.w, 0.0f );
	const float decayMask = 1.0f - shkExp( -shkDiv( ageYears, 120.0f ) );

	const float metallic = shkSaturate( mat.baseColorMetallic.w );
	const ORRA_SHK_F3 rawBase = shkMakeF3( shkSaturate( mat.baseColorMetallic.x ),
										   shkSaturate( mat.baseColorMetallic.y ),
										   shkSaturate( mat.baseColorMetallic.z ) );

	// Wetness darkens porous diffuse albedo and smooths micro-roughness; aging increases patina roughness.
	const float wetDarken = 1.0f - 0.35f * wet;
	const ORRA_SHK_F3 agedBase = shkMix3( rawBase, shkMakeF3( 0.32f, 0.30f, 0.27f ), 0.18f * decayMask );
	const ORRA_SHK_F3 effBase = shkMakeF3( agedBase.x * wetDarken, agedBase.y * wetDarken, agedBase.z * wetDarken );

	const float rawRough = shkClamp( mat.roughnessIorWetnessAge.x, 0.01f, 1.0f );
	const float roughWet = shkClamp( rawRough * ( 1.0f - 0.45f * wet ) + 0.12f * decayMask, 0.01f, 1.0f );
	const float alpha = shkMax( roughWet * roughWet, 0.0001f );

	const float f0Diel = shkDielectricF0FromIor( mat.roughnessIorWetnessAge.y );
	const ORRA_SHK_F3 f0 = shkMix3( shkMakeF3( f0Diel, f0Diel, f0Diel ), effBase, metallic );

	// 1. Specular GGX lobe (energy-conserving & strictly Helmholtz-reciprocal).
	const float dGgx = shkGgxDistributionNH( n, h, alpha );
	const float vGgx = shkSmithGgxVisibility( nDotV, nDotL, alpha );
	const ORRA_SHK_F3 fSpec = shkSchlickF3( f0, vDotH );
	const float dvSpec = dGgx * vGgx;
	const ORRA_SHK_F3 specLobe = shkMakeF3( dvSpec * fSpec.x, dvSpec * fSpec.y, dvSpec * fSpec.z );

	// 2. Energy-conserving, Helmholtz-reciprocal Fresnel-coupled diffuse lobe.
	const float fV = shkSchlickScalar( f0Diel, nDotV );
	const float fL = shkSchlickScalar( f0Diel, nDotL );
	const float diffTrans = ( 1.0f - metallic ) * ( 1.0f - fV ) * ( 1.0f - fL ) * kCheckerInvPi;
	const ORRA_SHK_F3 diffLobe = shkMakeF3( effBase.x * diffTrans, effBase.y * diffTrans, effBase.z * diffTrans );

	// 3. Optional symmetric grazing sheen lobe (attenuates diffuse so energy <= 1.0).
	const float sheenW = shkSaturate( mat.sheenCoatParams.x ) * ( 1.0f - metallic );
	const float sheenRough = shkClamp( mat.sheenCoatParams.y, 0.08f, 1.0f );
	const float invSheenR = shkDiv( 1.0f, sheenRough );
	const float sin2H = shkMax( 1.0f - nDotH * nDotH, 0.0078125f );
	const float sheenD = ( 2.0f + invSheenR ) * shkPow( sin2H, 0.5f * invSheenR ) * ( 1.0f / kCheckerTwoPi );
	const float sheenV = shkDiv( 1.0f, shkMax( 4.0f * ( nDotL + nDotV - nDotL * nDotV ), 0.25f ) );
	const float sheenEnergy = shkMin( sheenW * sheenD * sheenV * 0.20f, 0.35f );
	const float sheenAtten = 1.0f - 0.5f * sheenW;
	const ORRA_SHK_F3 baseCombined = shkMakeF3( diffLobe.x * sheenAtten + specLobe.x + sheenEnergy,
												diffLobe.y * sheenAtten + specLobe.y + sheenEnergy,
												diffLobe.z * sheenAtten + specLobe.z + sheenEnergy );

	// 4. Optional energy-conserving clearcoat lobe (symmetric base attenuation via vDotH).
	const float coatW = shkSaturate( mat.sheenCoatParams.z );
	const float coatRough = shkClamp( mat.sheenCoatParams.w, 0.02f, 1.0f );
	const float coatAlpha = shkMax( coatRough * coatRough, 0.0004f );
	const float coatF = shkSchlickScalar( 0.04f, vDotH );
	const float coatDv = shkGgxDistributionNH( n, h, coatAlpha ) * shkSmithGgxVisibility( nDotV, nDotL, coatAlpha );
	const float coatVal = coatW * coatDv * coatF;
	const float baseThroughCoat = 1.0f - coatW * coatF;

	ORRA_SHK_F3 total = shkMakeF3( baseCombined.x * baseThroughCoat + coatVal,
								   baseCombined.y * baseThroughCoat + coatVal,
								   baseCombined.z * baseThroughCoat + coatVal );

	// Optional intentional asymmetry bias (0.0 for valid shaders; > 0.0 breaks Helmholtz reciprocity).
	if ( mat.asymmetryBias != 0.0f ) {
		const float asymFactor = shkMax( 1.0f + mat.asymmetryBias * ( nDotV - nDotL ), 0.0f );
		total = shkMakeF3( total.x * asymFactor, total.y * asymFactor, total.z * asymFactor );
	}

	// Optional intentional energyScale (1.0 for valid shaders; 2.0x triggers White-Furnace failure).
	const float eScale = mat.energyScale;
	res.totalBrdf = shkMakeF3( total.x * eScale, total.y * eScale, total.z * eScale );
	res.fresnelScalar = ( fSpec.x + fSpec.y + fSpec.z ) * ( 1.0f / 3.0f );
	res.diffuseScalar = ( diffLobe.x + diffLobe.y + diffLobe.z ) * ( 1.0f / 3.0f );
	res.specScalar = ( specLobe.x + specLobe.y + specLobe.z ) * ( 1.0f / 3.0f );
	res.coatScalar = coatVal;
	res.sheenScalar = sheenEnergy;
	return res;
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE ParityEvalOutput shkEvaluateParitySample( ParityEvalInput in,
																			 CheckerMaterialParams baseMat ) {
	ORRA_SHK_NO_FP_CONTRACT
	CheckerMaterialParams m = baseMat;
	m.baseColorMetallic = shkMakeF4( in.baseColorWetness.x, in.baseColorWetness.y, in.baseColorWetness.z,
									 in.viewMetallic.w );
	m.roughnessIorWetnessAge =
		shkMakeF4( in.normalRough.w, in.lightIor.w, in.baseColorWetness.w, baseMat.roughnessIorWetnessAge.w );

	const ORRA_SHK_F3 n = shkMakeF3( in.normalRough.x, in.normalRough.y, in.normalRough.z );
	const ORRA_SHK_F3 v = shkMakeF3( in.viewMetallic.x, in.viewMetallic.y, in.viewMetallic.z );
	const ORRA_SHK_F3 l = shkMakeF3( in.lightIor.x, in.lightIor.y, in.lightIor.z );
	const ShkBrdfResult r = shkEvaluateCanonicalBrdf( n, v, l, m );

	ParityEvalOutput out;
	out.brdfAndFresnel = shkMakeF4( r.totalBrdf.x, r.totalBrdf.y, r.totalBrdf.z, r.fresnelScalar );
	out.lobesAndEnergy = shkMakeF4( r.diffuseScalar, r.specScalar, r.coatScalar, r.sheenScalar );
	return out;
}

// ============================================================================
// Shared Exact Colorimetry: Linear sRGB -> Display sRGB, CIE Lab, CIEDE2000
// (Sharma, Wu, Dalal 2005) — Identical on CPU C++20 and Metal 3.1
// ============================================================================

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkToneMapReinhardChannel( float x ) {
	ORRA_SHK_NO_FP_CONTRACT
	const float c = shkMax( x, 0.0f );
	return shkDiv( c, 1.0f + c );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkLinearToSrgbChannel( float lin ) {
	ORRA_SHK_NO_FP_CONTRACT
	const float c = shkSaturate( lin );
	if ( c <= 0.0031308f ) {
		return 12.92f * c;
	}
	return 1.055f * shkPow( c, 1.0f / 2.4f ) - 0.055f;
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkSrgbToLinearChannel( float s ) {
	ORRA_SHK_NO_FP_CONTRACT
	const float c = shkSaturate( s );
	if ( c <= 0.04045f ) {
		return shkDiv( c, 12.92f );
	}
	return shkPow( shkDiv( c + 0.055f, 1.055f ), 2.4f );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE ORRA_SHK_F3 shkLinearRgbToLabD65( ORRA_SHK_F3 rgb ) {
	ORRA_SHK_NO_FP_CONTRACT
	const float r = shkSaturate( rgb.x );
	const float g = shkSaturate( rgb.y );
	const float b = shkSaturate( rgb.z );

	// Rec.709 / sRGB linear to CIE XYZ (D65)
	const float x = 0.4124564f * r + 0.3575761f * g + 0.1804375f * b;
	const float y = 0.2126729f * r + 0.7151522f * g + 0.0721750f * b;
	const float z = 0.0193339f * r + 0.1191920f * g + 0.9503041f * b;

	const float xr = shkDiv( x, 0.95047f );
	const float yr = y;
	const float zr = shkDiv( z, 1.08883f );

	const float eps = 216.0f / 24389.0f;
	const float kappa = 24389.0f / 27.0f;
	const float fx = ( xr > eps ) ? shkPow( xr, 1.0f / 3.0f ) : shkDiv( kappa * xr + 16.0f, 116.0f );
	const float fy = ( yr > eps ) ? shkPow( yr, 1.0f / 3.0f ) : shkDiv( kappa * yr + 16.0f, 116.0f );
	const float fz = ( zr > eps ) ? shkPow( zr, 1.0f / 3.0f ) : shkDiv( kappa * zr + 16.0f, 116.0f );

	return shkMakeF3( 116.0f * fy - 16.0f, 500.0f * ( fx - fy ), 200.0f * ( fy - fz ) );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE float shkCiede2000( ORRA_SHK_F3 lab1, ORRA_SHK_F3 lab2 ) {
	ORRA_SHK_NO_FP_CONTRACT
	const float L1 = lab1.x;
	const float a1 = lab1.y;
	const float b1 = lab1.z;
	const float L2 = lab2.x;
	const float a2 = lab2.y;
	const float b2 = lab2.z;

	const float C1 = shkSqrt( a1 * a1 + b1 * b1 );
	const float C2 = shkSqrt( a2 * a2 + b2 * b2 );
	const float Cbar = 0.5f * ( C1 + C2 );
	const float Cbar7 = shkPow( Cbar, 7.0f );
	const float pow25_7 = 6103515625.0f; // 25^7
	const float G = 0.5f * ( 1.0f - shkSqrt( shkDiv( Cbar7, Cbar7 + pow25_7 ) ) );

	const float a1p = ( 1.0f + G ) * a1;
	const float a2p = ( 1.0f + G ) * a2;
	const float C1p = shkSqrt( a1p * a1p + b1 * b1 );
	const float C2p = shkSqrt( a2p * a2p + b2 * b2 );

	float h1p = 0.0f;
	if ( C1p > 1.0e-7f ) {
		h1p = shkAtan2( b1, a1p ) * kCheckerRadToDeg;
		if ( h1p < 0.0f ) {
			h1p += 360.0f;
		}
	}
	float h2p = 0.0f;
	if ( C2p > 1.0e-7f ) {
		h2p = shkAtan2( b2, a2p ) * kCheckerRadToDeg;
		if ( h2p < 0.0f ) {
			h2p += 360.0f;
		}
	}

	const float dLp = L2 - L1;
	const float dCp = C2p - C1p;
	float dhp = 0.0f;
	if ( ( C1p * C2p ) > 1.0e-12f ) {
		const float diff = h2p - h1p;
		if ( shkAbs( diff ) <= 180.0f ) {
			dhp = diff;
		} else if ( diff > 180.0f ) {
			dhp = diff - 360.0f;
		} else {
			dhp = diff + 360.0f;
		}
	}
	const float dHp = 2.0f * shkSqrt( C1p * C2p ) * shkSin( 0.5f * dhp * kCheckerDegToRad );

	const float Lbarp = 0.5f * ( L1 + L2 );
	const float Cbarp = 0.5f * ( C1p + C2p );
	float hbarp = h1p + h2p;
	if ( ( C1p * C2p ) > 1.0e-12f ) {
		if ( shkAbs( h1p - h2p ) <= 180.0f ) {
			hbarp = 0.5f * ( h1p + h2p );
		} else if ( ( h1p + h2p ) < 360.0f ) {
			hbarp = 0.5f * ( h1p + h2p + 360.0f );
		} else {
			hbarp = 0.5f * ( h1p + h2p - 360.0f );
		}
	}

	const float T = 1.0f - 0.17f * shkCos( ( hbarp - 30.0f ) * kCheckerDegToRad ) +
					0.24f * shkCos( ( 2.0f * hbarp ) * kCheckerDegToRad ) +
					0.32f * shkCos( ( 3.0f * hbarp + 6.0f ) * kCheckerDegToRad ) -
					0.20f * shkCos( ( 4.0f * hbarp - 63.0f ) * kCheckerDegToRad );

	const float hTerm = shkDiv( hbarp - 275.0f, 25.0f );
	const float dTheta = 30.0f * shkExp( -( hTerm * hTerm ) );
	const float Cbarp7 = shkPow( Cbarp, 7.0f );
	const float Rc = 2.0f * shkSqrt( shkDiv( Cbarp7, Cbarp7 + pow25_7 ) );
	const float L50sq = ( Lbarp - 50.0f ) * ( Lbarp - 50.0f );
	const float Sl = 1.0f + shkDiv( 0.015f * L50sq, shkSqrt( 20.0f + L50sq ) );
	const float Sc = 1.0f + 0.045f * Cbarp;
	const float Sh = 1.0f + 0.015f * Cbarp * T;
	const float Rt = -shkSin( 2.0f * dTheta * kCheckerDegToRad ) * Rc;

	const float termL = shkDiv( dLp, Sl );
	const float termC = shkDiv( dCp, Sc );
	const float termH = shkDiv( dHp, Sh );
	return shkSqrt( shkMax( termL * termL + termC * termC + termH * termH + Rt * termC * termH, 0.0f ) );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE ORRA_SHK_F3 shkLinearRgbToYCxCz( ORRA_SHK_F3 rgb ) {
	ORRA_SHK_NO_FP_CONTRACT
	const float x = 0.4124564f * rgb.x + 0.3575761f * rgb.y + 0.1804375f * rgb.z;
	const float y = 0.2126729f * rgb.x + 0.7151522f * rgb.y + 0.0721750f * rgb.z;
	const float z = 0.0193339f * rgb.x + 0.1191920f * rgb.y + 0.9503041f * rgb.z;
	// Hunt-Pointer-Estevez opponent encoding used by FLIP (Y, Cx, Cz).
	const float lumY = 116.0f * shkPow( shkMax( y, 0.0f ), 1.0f / 3.0f ) - 16.0f;
	const float cx = 500.0f * ( shkPow( shkMax( shkDiv( x, 0.95047f ), 0.0f ), 1.0f / 3.0f ) -
								shkPow( shkMax( y, 0.0f ), 1.0f / 3.0f ) );
	const float cz = 200.0f * ( shkPow( shkMax( y, 0.0f ), 1.0f / 3.0f ) -
								shkPow( shkMax( shkDiv( z, 1.08883f ), 0.0f ), 1.0f / 3.0f ) );
	return shkMakeF3( lumY, cx, cz );
}

ORRA_SHK_NODISCARD ORRA_SHK_INLINE LookDevSphereParams shkBuildLookDevPreset( uint32_t presetIdx,
																			  uint32_t width,
																			  uint32_t height ) {
	ORRA_SHK_NO_FP_CONTRACT
	LookDevSphereParams p;
	p.width = width;
	p.height = height;
	p.presetIndex = presetIdx;
	p.reserved = 0u;

	const uint32_t clampedIdx = ( presetIdx < kLookDevPresetCount ) ? presetIdx : 5u;
	switch ( clampedIdx ) {
		case 0u: {
			const ORRA_SHK_F3 kDir = shkSafeNormalize3( shkMakeF3( 0.45f, 0.65f, 0.61f ), shkMakeF3( 0.0f, 0.0f, 1.0f ) );
			const ORRA_SHK_F3 rDir = shkSafeNormalize3( shkMakeF3( -0.5f, -0.3f, 0.81f ), shkMakeF3( 0.0f, 0.0f, 1.0f ) );
			p.keyLightDirIntensity = shkMakeF4( kDir.x, kDir.y, kDir.z, 3.2f );
			p.keyLightColorAmbient = shkMakeF4( 1.00f, 0.96f, 0.90f, 0.42f );
			p.rimLightDirIntensity = shkMakeF4( rDir.x, rDir.y, rDir.z, 0.35f );
			break;
		}
		case 1u: {
			const ORRA_SHK_F3 kDir = shkSafeNormalize3( shkMakeF3( 0.12f, 0.82f, 0.56f ), shkMakeF3( 0.0f, 0.0f, 1.0f ) );
			const ORRA_SHK_F3 rDir = shkSafeNormalize3( shkMakeF3( -0.25f, 0.35f, 0.90f ), shkMakeF3( 0.0f, 0.0f, 1.0f ) );
			p.keyLightDirIntensity = shkMakeF4( kDir.x, kDir.y, kDir.z, 1.25f );
			p.keyLightColorAmbient = shkMakeF4( 0.86f, 0.91f, 0.98f, 0.88f );
			p.rimLightDirIntensity = shkMakeF4( rDir.x, rDir.y, rDir.z, 0.45f );
			break;
		}
		case 2u: {
			const ORRA_SHK_F3 kDir = shkSafeNormalize3( shkMakeF3( -0.58f, 0.52f, 0.63f ), shkMakeF3( 0.0f, 0.0f, 1.0f ) );
			const ORRA_SHK_F3 rDir = shkSafeNormalize3( shkMakeF3( 0.65f, 0.20f, 0.73f ), shkMakeF3( 0.0f, 0.0f, 1.0f ) );
			p.keyLightDirIntensity = shkMakeF4( kDir.x, kDir.y, kDir.z, 0.85f );
			p.keyLightColorAmbient = shkMakeF4( 0.62f, 0.76f, 1.00f, 0.16f );
			p.rimLightDirIntensity = shkMakeF4( rDir.x, rDir.y, rDir.z, 0.22f );
			break;
		}
		case 3u: {
			const ORRA_SHK_F3 kDir = shkSafeNormalize3( shkMakeF3( 0.62f, -0.22f, 0.75f ), shkMakeF3( 0.0f, 0.0f, 1.0f ) );
			const ORRA_SHK_F3 rDir = shkSafeNormalize3( shkMakeF3( -0.45f, 0.15f, 0.88f ), shkMakeF3( 0.0f, 0.0f, 1.0f ) );
			p.keyLightDirIntensity = shkMakeF4( kDir.x, kDir.y, kDir.z, 2.4f );
			p.keyLightColorAmbient = shkMakeF4( 1.00f, 0.64f, 0.28f, 0.18f );
			p.rimLightDirIntensity = shkMakeF4( rDir.x, rDir.y, rDir.z, 0.25f );
			break;
		}
		case 4u: {
			const ORRA_SHK_F3 kDir = shkSafeNormalize3( shkMakeF3( 0.0f, 0.92f, 0.39f ), shkMakeF3( 0.0f, 0.0f, 1.0f ) );
			const ORRA_SHK_F3 rDir = shkSafeNormalize3( shkMakeF3( 0.0f, -0.35f, 0.94f ), shkMakeF3( 0.0f, 0.0f, 1.0f ) );
			p.keyLightDirIntensity = shkMakeF4( kDir.x, kDir.y, kDir.z, 1.65f );
			p.keyLightColorAmbient = shkMakeF4( 0.92f, 0.90f, 0.86f, 0.12f );
			p.rimLightDirIntensity = shkMakeF4( rDir.x, rDir.y, rDir.z, 0.10f );
			break;
		}
		default: {
			const ORRA_SHK_F3 kDir = shkSafeNormalize3( shkMakeF3( -0.94f, 0.28f, 0.19f ), shkMakeF3( 0.0f, 0.0f, 1.0f ) );
			const ORRA_SHK_F3 rDir = shkSafeNormalize3( shkMakeF3( 0.92f, 0.32f, 0.22f ), shkMakeF3( 0.0f, 0.0f, 1.0f ) );
			p.keyLightDirIntensity = shkMakeF4( kDir.x, kDir.y, kDir.z, 2.8f );
			p.keyLightColorAmbient = shkMakeF4( 0.94f, 0.97f, 1.00f, 0.20f );
			p.rimLightDirIntensity = shkMakeF4( rDir.x, rDir.y, rDir.z, 2.2f );
			break;
		}
	}
	return p;
}

} // namespace shaders
} // namespace engine

#endif // ORRA_SHADER_CHECKER_H_INCLUDED
