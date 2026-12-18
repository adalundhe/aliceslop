#pragma once
#ifndef ORRA_PIXEL_DEBUGGER_AND_PSO_GOVERNANCE_H_INCLUDED
#define ORRA_PIXEL_DEBUGGER_AND_PSO_GOVERNANCE_H_INCLUDED

// ============================================================================
// OrraPixelDebuggerAndPsoGovernance.h — Dual C++20 / Objective-C++ / Metal 3.1
// Shared POD ABI & Single-Source-of-Truth Pixel Layer Evaluator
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
#define ORRA_DBG_F2 metal::float2
#define ORRA_DBG_F3 metal::float3
#define ORRA_DBG_F4 metal::float4
#define ORRA_DBG_INLINE inline
#define ORRA_DBG_NODISCARD
#define ORRA_DBG_CONST static constant constexpr
#define ORRA_DBG_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_DBG_F2 simd_float2
#define ORRA_DBG_F3 simd_float3
#define ORRA_DBG_F4 simd_float4
#define ORRA_DBG_INLINE inline
#define ORRA_DBG_NODISCARD [[nodiscard]]
#define ORRA_DBG_CONST inline constexpr
#ifdef __clang__
#define ORRA_DBG_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_DBG_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace shaders {

ORRA_DBG_CONST float kDbgPi = 3.14159265358979323846f;
ORRA_DBG_CONST float kDbgInvPi = 0.31830988618379067154f;

enum class PixelDebugFaultMode : uint32_t {
	None = 0u,
	InjectNan = 1u,
	InjectInf = 2u,
	InjectEnergyViolation = 3u,
};

enum class PixelDebugHighlightBit : uint32_t {
	None = 0u,
	NanInfMagenta = 1u << 0u,
	EnergyViolationMagenta = 1u << 1u,
};

// ============================================================================
// Portable Dual C++20 / Metal 3.1 Helpers (Distinct dbg* prefix -> 0 ODR!)
// ============================================================================

ORRA_DBG_NODISCARD ORRA_DBG_INLINE ORRA_DBG_F3 dbgMakeF3( float x, float y, float z ) {
#ifdef __METAL_VERSION__
	return metal::float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

ORRA_DBG_NODISCARD ORRA_DBG_INLINE ORRA_DBG_F4 dbgMakeF4( float x, float y, float z, float w ) {
#ifdef __METAL_VERSION__
	return metal::float4( x, y, z, w );
#else
	return simd_make_float4( x, y, z, w );
#endif
}

ORRA_DBG_NODISCARD ORRA_DBG_INLINE uint32_t dbgFloatToBits( float x ) {
#ifdef __METAL_VERSION__
	return as_type<uint32_t>( x );
#else
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	return bits;
#endif
}

ORRA_DBG_NODISCARD ORRA_DBG_INLINE float dbgBitsToFloat( uint32_t bits ) {
#ifdef __METAL_VERSION__
	return as_type<float>( bits );
#else
	float val = 0.0f;
	std::memcpy( &val, &bits, sizeof( val ) );
	return val;
#endif
}

ORRA_DBG_NODISCARD ORRA_DBG_INLINE bool dbgIsNonFiniteBits( float x ) {
	return ( dbgFloatToBits( x ) & 0x7F800000u ) == 0x7F800000u;
}

ORRA_DBG_NODISCARD ORRA_DBG_INLINE bool dbgIsNanBits( float x ) {
	const uint32_t b = dbgFloatToBits( x );
	return ( ( b & 0x7F800000u ) == 0x7F800000u ) && ( ( b & 0x007FFFFFu ) != 0u );
}

ORRA_DBG_NODISCARD ORRA_DBG_INLINE bool dbgIsInfBits( float x ) {
	const uint32_t b = dbgFloatToBits( x );
	return ( ( b & 0x7F800000u ) == 0x7F800000u ) && ( ( b & 0x007FFFFFu ) == 0u );
}

ORRA_DBG_NODISCARD ORRA_DBG_INLINE float dbgMax( float a, float b ) {
	return ( a > b ) ? a : b;
}

ORRA_DBG_NODISCARD ORRA_DBG_INLINE float dbgClamp( float x, float lo, float hi ) {
	return ( x < lo ) ? lo : ( ( x > hi ) ? hi : x );
}

ORRA_DBG_NODISCARD ORRA_DBG_INLINE float dbgSaturate( float x ) {
	return dbgClamp( x, 0.0f, 1.0f );
}

ORRA_DBG_NODISCARD ORRA_DBG_INLINE float dbgDiv( float num, float den ) {
#ifdef __METAL_VERSION__
	return metal::precise::divide( num, den );
#else
	return num / den;
#endif
}

ORRA_DBG_NODISCARD ORRA_DBG_INLINE float dbgSqrt( float x ) {
	const float sx = ( x > 0.0f ) ? x : 0.0f;
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( sx );
#else
	return std::sqrt( sx );
#endif
}

ORRA_DBG_NODISCARD ORRA_DBG_INLINE float dbgPow( float base, float exponent ) {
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

ORRA_DBG_NODISCARD ORRA_DBG_INLINE float dbgDot3( ORRA_DBG_F3 a, ORRA_DBG_F3 b ) {
	ORRA_DBG_NO_FP_CONTRACT
	return ( a.x * b.x ) + ( a.y * b.y ) + ( a.z * b.z );
}

ORRA_DBG_NODISCARD ORRA_DBG_INLINE ORRA_DBG_F3 dbgSafeNormalize3( ORRA_DBG_F3 v, ORRA_DBG_F3 fallback ) {
	ORRA_DBG_NO_FP_CONTRACT
	const float lenSq = dbgDot3( v, v );
	if ( dbgIsNonFiniteBits( lenSq ) || lenSq <= 1.0e-16f ) {
		return fallback;
	}
	const float invLen = dbgDiv( 1.0f, dbgSqrt( lenSq ) );
	return dbgMakeF3( v.x * invLen, v.y * invLen, v.z * invLen );
}

ORRA_DBG_NODISCARD ORRA_DBG_INLINE ORRA_DBG_F3 dbgMix3( ORRA_DBG_F3 a, ORRA_DBG_F3 b, float t ) {
	ORRA_DBG_NO_FP_CONTRACT
	return dbgMakeF3( a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t, a.z + ( b.z - a.z ) * t );
}

// ============================================================================
// Exact Cross-Boundary POD Structs (CPU C++20 <-> Metal 3.1 ABI)
// ============================================================================

struct alignas( 16 ) PixelSurfaceInput {
	ORRA_DBG_F4 baseColorMetallic;    // offset  0: xyz = baseColor, w = metallic
	ORRA_DBG_F4 worldNormalRoughness; // offset 16: xyz = worldNormal, w = perceptualRoughness
	ORRA_DBG_F4 sheenCoatParams;      // offset 32: x = sheenWeight, y = sheenRough, z = coatWeight, w = coatRough
	ORRA_DBG_F4 decayWetIorScale;     // offset 48: x = decayMask, y = wetFilmDepthMm, z = ior, w = energyScale
};
static_assert( sizeof( PixelSurfaceInput ) == 64u, "PixelSurfaceInput ABI must be 64 bytes" );
static_assert( alignof( PixelSurfaceInput ) == 16u, "PixelSurfaceInput ABI must be 16-byte aligned" );

struct alignas( 16 ) PixelDebugCaptureRequest {
	uint32_t targetPixelX;               // offset  0
	uint32_t targetPixelY;               // offset  4
	uint32_t imageWidth;                 // offset  8
	uint32_t imageHeight;                // offset 12
	uint32_t activeFunctionConstantMask; // offset 16
	uint32_t estimatedRegisters;         // offset 20
	uint32_t highlightFlags;             // offset 24 (PixelDebugHighlightBit)
	uint32_t injectFaultMode;            // offset 28 (PixelDebugFaultMode)
	uint32_t faultPixelX;                // offset 32
	uint32_t faultPixelY;                // offset 36
	float energyViolationThreshold;      // offset 40
	float overlayBlendAlpha;             // offset 44
	ORRA_DBG_F4 keyLightDirIntensity;    // offset 48: xyz = L, w = intensity
};
static_assert( sizeof( PixelDebugCaptureRequest ) == 64u, "PixelDebugCaptureRequest ABI must be 64 bytes" );
static_assert( alignof( PixelDebugCaptureRequest ) == 16u, "PixelDebugCaptureRequest ABI must be 16-byte aligned" );

// Complete Click-Any-Pixel Structured GPU Step-Debugger Capture (176 Bytes exact).
struct alignas( 16 ) PixelDebugCapture {
	ORRA_DBG_F4 baseColor;               // offset   0: xyz = baseColor RGB, w = alpha
	ORRA_DBG_F4 worldNormal;             // offset  16: xyz = worldNormal, w = nDotV
	ORRA_DBG_F4 sheenLobe;               // offset  32: xyz = sheen RGB, w = sheenWeight
	ORRA_DBG_F4 coatLobe;                // offset  48: xyz = coat RGB, w = coatWeight
	ORRA_DBG_F4 fresnel;                 // offset  64: xyz = Fresnel RGB, w = Fresnel scalar
	ORRA_DBG_F4 diffuseIrradiance;       // offset  80: xyz = diffuse irradiance RGB, w = nDotL
	ORRA_DBG_F4 specularRadiance;        // offset  96: xyz = specular radiance RGB, w = directionalAlbedoEstimate
	ORRA_DBG_F4 finalRadiance;           // offset 112: xyz = final shaded radiance RGB, w = luminance
	float perceptualRoughness;           // offset 128
	float metallic;                      // offset 132
	float decayMask;                     // offset 136
	float wetFilmDepthMm;                // offset 140
	uint32_t activeFunctionConstantMask; // offset 144
	uint32_t estimatedRegisters;         // offset 148
	uint32_t energyViolationFlag;        // offset 152
	uint32_t nanInfFlag;                 // offset 156
	uint32_t pixelX;                     // offset 160
	uint32_t pixelY;                     // offset 164
	uint32_t capturedValid;              // offset 168
	uint32_t faultBits;                  // offset 172 (bit0=NaN, bit1=Inf, bit2=Neg, bit3=EnergyViolation)
};
static_assert( sizeof( PixelDebugCapture ) == 176u, "PixelDebugCapture ABI must be exactly 176 bytes" );
static_assert( alignof( PixelDebugCapture ) == 16u, "PixelDebugCapture ABI must be 16-byte aligned" );

struct alignas( 8 ) PixelOverlayCounters {
	uint32_t totalPixelsEvaluated;         // offset  0
	uint32_t nanInfPixelCount;             // offset  4
	uint32_t energyViolationPixelCount;    // offset  8
	uint32_t highlightedMagentaPixelCount; // offset 12
	uint32_t firstFaultPixelX;             // offset 16 (init 0xFFFFFFFFu; decoded from firstFaultLinearIdx)
	uint32_t firstFaultPixelY;             // offset 20 (init 0xFFFFFFFFu; decoded from firstFaultLinearIdx)
	uint32_t capturedHitCount;             // offset 24
	uint32_t firstFaultLinearIdx;          // offset 28 (init 0xFFFFFFFFu; row-major y * width + x)
};
static_assert( sizeof( PixelOverlayCounters ) == 32u, "PixelOverlayCounters ABI must be 32 bytes" );
static_assert( alignof( PixelOverlayCounters ) == 8u, "PixelOverlayCounters ABI must be 8-byte aligned" );

#ifdef __METAL_VERSION__
struct alignas( 8 ) PixelOverlayCountersGpu {
	metal::atomic_uint totalPixelsEvaluated;
	metal::atomic_uint nanInfPixelCount;
	metal::atomic_uint energyViolationPixelCount;
	metal::atomic_uint highlightedMagentaPixelCount;
	metal::atomic_uint firstFaultPixelX;
	metal::atomic_uint firstFaultPixelY;
	metal::atomic_uint capturedHitCount;
	metal::atomic_uint firstFaultLinearIdx;
};
static_assert( sizeof( PixelOverlayCountersGpu ) == 32u,
			   "PixelOverlayCountersGpu ABI must match PixelOverlayCounters" );
static_assert( alignof( PixelOverlayCountersGpu ) == 8u,
			   "PixelOverlayCountersGpu ABI must be 8-byte aligned" );
#endif

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<PixelSurfaceInput>, "PixelSurfaceInput must be POD" );
static_assert( std::is_trivially_copyable_v<PixelDebugCaptureRequest>, "PixelDebugCaptureRequest must be POD" );
static_assert( std::is_trivially_copyable_v<PixelDebugCapture>, "PixelDebugCapture must be POD" );
static_assert( std::is_trivially_copyable_v<PixelOverlayCounters>, "PixelOverlayCounters must be POD" );
#endif

// ============================================================================
// Single-Source-of-Truth Multi-Lobe Pixel Decomposition (CPU == Metal 3.1)
// ============================================================================

ORRA_DBG_NODISCARD ORRA_DBG_INLINE PixelDebugCapture
dbgEvaluatePixelLayers( PixelSurfaceInput surf, PixelDebugCaptureRequest req, uint32_t px, uint32_t py ) {
	ORRA_DBG_NO_FP_CONTRACT
	PixelDebugCapture cap;
	cap.pixelX = px;
	cap.pixelY = py;
	cap.capturedValid = 1u;
	cap.activeFunctionConstantMask = req.activeFunctionConstantMask;
	cap.estimatedRegisters = req.estimatedRegisters;
	cap.energyViolationFlag = 0u;
	cap.nanInfFlag = 0u;
	cap.faultBits = 0u;

	const ORRA_DBG_F3 n =
		dbgSafeNormalize3( dbgMakeF3( surf.worldNormalRoughness.x, surf.worldNormalRoughness.y,
									  surf.worldNormalRoughness.z ),
						   dbgMakeF3( 0.0f, 0.0f, 1.0f ) );
	const ORRA_DBG_F3 v = dbgMakeF3( 0.0f, 0.0f, 1.0f );
	const ORRA_DBG_F3 l =
		dbgSafeNormalize3( dbgMakeF3( req.keyLightDirIntensity.x, req.keyLightDirIntensity.y,
									  req.keyLightDirIntensity.z ),
						   dbgMakeF3( 0.0f, 0.0f, 1.0f ) );
	const float keyInt = dbgMax( req.keyLightDirIntensity.w, 0.0f );

	const float nDotV = dbgSaturate( dbgDot3( n, v ) );
	const float nDotL = dbgSaturate( dbgDot3( n, l ) );
	const ORRA_DBG_F3 h = dbgSafeNormalize3( dbgMakeF3( v.x + l.x, v.y + l.y, v.z + l.z ), n );
	const float nDotH = dbgSaturate( dbgDot3( n, h ) );
	const float vDotH = dbgSaturate( 0.5f * ( dbgDot3( v, h ) + dbgDot3( l, h ) ) );

	const ORRA_DBG_F3 rawBase =
		dbgMakeF3( dbgSaturate( surf.baseColorMetallic.x ), dbgSaturate( surf.baseColorMetallic.y ),
				   dbgSaturate( surf.baseColorMetallic.z ) );
	const float metallic = dbgSaturate( surf.baseColorMetallic.w );
	const float rawRough = dbgClamp( surf.worldNormalRoughness.w, 0.01f, 1.0f );
	const float decayMask = dbgSaturate( surf.decayWetIorScale.x );
	const float wetDepthMm = dbgMax( surf.decayWetIorScale.y, 0.0f );
	const float wetFactor = dbgSaturate( dbgDiv( wetDepthMm, 2.0f ) );
	const float ior = dbgClamp( surf.decayWetIorScale.z, 1.0f, 4.0f );
	float energyScale = surf.decayWetIorScale.w;

	const float effRough = dbgClamp( rawRough * ( 1.0f - 0.45f * wetFactor ) + 0.12f * decayMask, 0.01f, 1.0f );
	const float alpha = dbgMax( effRough * effRough, 0.0001f );
	const float a2 = alpha * alpha;

	const float rIor = dbgDiv( ior - 1.0f, ior + 1.0f );
	const float f0Diel = dbgClamp( rIor * rIor, 0.0f, 0.99f );
	const ORRA_DBG_F3 f0 = dbgMix3( dbgMakeF3( f0Diel, f0Diel, f0Diel ), rawBase, metallic );

	const float oneMinusVH = dbgSaturate( 1.0f - vDotH );
	const float om2 = oneMinusVH * oneMinusVH;
	const float om5 = om2 * om2 * oneMinusVH;
	const ORRA_DBG_F3 fresnelRgb =
		dbgMakeF3( f0.x + ( 1.0f - f0.x ) * om5, f0.y + ( 1.0f - f0.y ) * om5, f0.z + ( 1.0f - f0.z ) * om5 );
	const float fresnelScalar = ( fresnelRgb.x + fresnelRgb.y + fresnelRgb.z ) * ( 1.0f / 3.0f );

	// GGX Specular
	const float dDenom = ( nDotH * nDotH ) * ( a2 - 1.0f ) + 1.0f;
	const float dGgx = dbgDiv( a2, dbgMax( kDbgPi * dDenom * dDenom, 1.0e-12f ) );
	const float nvSafe = dbgMax( nDotV, 1.0e-5f );
	const float nlSafe = dbgMax( nDotL, 1.0e-5f );
	const float ggxV = nlSafe * dbgSqrt( ( nvSafe * nvSafe ) * ( 1.0f - a2 ) + a2 );
	const float ggxL = nvSafe * dbgSqrt( ( nlSafe * nlSafe ) * ( 1.0f - a2 ) + a2 );
	const float vGgx = dbgDiv( 0.5f, dbgMax( ggxV + ggxL, 1.0e-5f ) );
	const float specWeight = dGgx * vGgx * nDotL * keyInt;
	const ORRA_DBG_F3 specRgb =
		dbgMakeF3( fresnelRgb.x * specWeight, fresnelRgb.y * specWeight, fresnelRgb.z * specWeight );

	// Diffuse irradiance & response
	const float wetDarken = 1.0f - 0.35f * wetFactor;
	const ORRA_DBG_F3 effBase = dbgMakeF3( rawBase.x * wetDarken, rawBase.y * wetDarken, rawBase.z * wetDarken );
	const float kd = ( 1.0f - metallic ) * ( 1.0f - fresnelScalar );
	const float diffFactor = ( kd * kDbgInvPi * nDotL * keyInt ) + ( 0.18f * ( 1.0f - metallic ) );
	const ORRA_DBG_F3 diffIrrad =
		dbgMakeF3( effBase.x * diffFactor, effBase.y * diffFactor, effBase.z * diffFactor );

	// Sheen lobe
	const float sheenW = dbgSaturate( surf.sheenCoatParams.x ) * ( 1.0f - metallic );
	const float sheenR = dbgClamp( surf.sheenCoatParams.y, 0.08f, 1.0f );
	const float sin2H = dbgMax( 1.0f - nDotH * nDotH, 0.0078125f );
	const float sheenTerm = sheenW * dbgPow( sin2H, dbgDiv( 0.5f, sheenR ) ) * 0.12f * nDotL * keyInt;
	const ORRA_DBG_F3 sheenRgb = dbgMakeF3( sheenTerm, sheenTerm * 0.96f, sheenTerm * 0.92f );

	// Coat lobe
	const float coatW = dbgSaturate( surf.sheenCoatParams.z );
	const float coatR = dbgClamp( surf.sheenCoatParams.w, 0.02f, 1.0f );
	const float cA = dbgMax( coatR * coatR, 0.0004f );
	const float cA2 = cA * cA;
	const float cDen = ( nDotH * nDotH ) * ( cA2 - 1.0f ) + 1.0f;
	const float cD = dbgDiv( cA2, dbgMax( kDbgPi * cDen * cDen, 1.0e-12f ) );
	const float cF = 0.04f + 0.96f * om5;
	const float coatTerm = coatW * cD * vGgx * cF * nDotL * keyInt;
	const ORRA_DBG_F3 coatRgb = dbgMakeF3( coatTerm, coatTerm, coatTerm );

	const bool isFaultPixel = ( req.injectFaultMode != 0u ) && ( px == req.faultPixelX ) && ( py == req.faultPixelY );
	if ( isFaultPixel && req.injectFaultMode == static_cast<uint32_t>( PixelDebugFaultMode::InjectEnergyViolation ) ) {
		energyScale = 2.5f;
	}

	const float baseThroughCoat = 1.0f - coatW * cF;
	ORRA_DBG_F3 finalRgb =
		dbgMakeF3( ( ( diffIrrad.x + specRgb.x + sheenRgb.x ) * baseThroughCoat + coatRgb.x ) * energyScale,
				   ( ( diffIrrad.y + specRgb.y + sheenRgb.y ) * baseThroughCoat + coatRgb.y ) * energyScale,
				   ( ( diffIrrad.z + specRgb.z + sheenRgb.z ) * baseThroughCoat + coatRgb.z ) * energyScale );

	if ( isFaultPixel && req.injectFaultMode == static_cast<uint32_t>( PixelDebugFaultMode::InjectNan ) ) {
		const float z = energyScale - energyScale;
		const float nanV = dbgDiv( z, z );
		finalRgb = dbgMakeF3( nanV, nanV, nanV );
	} else if ( isFaultPixel && req.injectFaultMode == static_cast<uint32_t>( PixelDebugFaultMode::InjectInf ) ) {
		const float infV = dbgBitsToFloat( 0x7F800000u );
		finalRgb = dbgMakeF3( infV, infV, infV );
	}

	// Estimate directional albedo energy ratio against configured physical ceiling.
	const float baseMaxCh = dbgMax( effBase.x, dbgMax( effBase.y, effBase.z ) );
	const float estDirectionalAlbedo = ( fresnelScalar + ( 1.0f - metallic ) * baseMaxCh * ( 1.0f - fresnelScalar ) ) *
									   energyScale;

	const bool hasNan = dbgIsNanBits( finalRgb.x ) || dbgIsNanBits( finalRgb.y ) || dbgIsNanBits( finalRgb.z );
	const bool hasInf = dbgIsInfBits( finalRgb.x ) || dbgIsInfBits( finalRgb.y ) || dbgIsInfBits( finalRgb.z );
	const bool hasNeg = ( !hasNan && !hasInf ) &&
						( finalRgb.x < -1.0e-6f || finalRgb.y < -1.0e-6f || finalRgb.z < -1.0e-6f );
	const bool hasEnergyViolation = ( !hasNan && !hasInf ) && ( estDirectionalAlbedo > req.energyViolationThreshold );

	uint32_t faultBits = 0u;
	if ( hasNan ) {
		faultBits |= 1u;
	}
	if ( hasInf ) {
		faultBits |= 2u;
	}
	if ( hasNeg ) {
		faultBits |= 4u;
	}
	if ( hasEnergyViolation ) {
		faultBits |= 8u;
	}

	const float luma = 0.2126f * finalRgb.x + 0.7152f * finalRgb.y + 0.0722f * finalRgb.z;

	cap.baseColor = dbgMakeF4( rawBase.x, rawBase.y, rawBase.z, 1.0f );
	cap.worldNormal = dbgMakeF4( n.x, n.y, n.z, nDotV );
	cap.sheenLobe = dbgMakeF4( sheenRgb.x, sheenRgb.y, sheenRgb.z, sheenW );
	cap.coatLobe = dbgMakeF4( coatRgb.x, coatRgb.y, coatRgb.z, coatW );
	cap.fresnel = dbgMakeF4( fresnelRgb.x, fresnelRgb.y, fresnelRgb.z, fresnelScalar );
	cap.diffuseIrradiance = dbgMakeF4( diffIrrad.x, diffIrrad.y, diffIrrad.z, nDotL );
	cap.specularRadiance = dbgMakeF4( specRgb.x, specRgb.y, specRgb.z, estDirectionalAlbedo );
	cap.finalRadiance = dbgMakeF4( finalRgb.x, finalRgb.y, finalRgb.z, luma );
	cap.perceptualRoughness = effRough;
	cap.metallic = metallic;
	cap.decayMask = decayMask;
	cap.wetFilmDepthMm = wetDepthMm;
	cap.energyViolationFlag = hasEnergyViolation ? 1u : 0u;
	cap.nanInfFlag = ( hasNan || hasInf ) ? 1u : 0u;
	cap.faultBits = faultBits;
	return cap;
}

} // namespace shaders
} // namespace engine

#endif // ORRA_PIXEL_DEBUGGER_AND_PSO_GOVERNANCE_H_INCLUDED
