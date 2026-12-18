#pragma once
#ifndef ORRA_ENGINE_RENDER_GRAPH_ASYNC_TBDR_PROFILING_H
#define ORRA_ENGINE_RENDER_GRAPH_ASYNC_TBDR_PROFILING_H

// ============================================================================
// Shared C++20 / Metal 3.1 POD ABI & Portable Perceptual Math for:
//   - Dual-Queue Async Compute Scheduling (MTLEvent synchronization points)
//   - Automatic Apple Silicon TBDR Subpass Fusion Groups
//   - Hardware MTLCounterSampleBuffer GPU Pass Profiling & Roofline Telemetry
//   - Closed-Loop Dynamic Resolution Scaling (DRS) Governor State
//   - NVIDIA FLIP (HyAB + Opponent CSF + Edge/Point Features), Windowed SSIM,
//     and Exact Sharma-Wu-Dalal (2005) CIEDE2000 Perceptual Visual-Regression Gate
//
// 100% engine-generic. Identical struct layouts and perceptual formulas across
// ARM64 C++20 CPU and Apple Silicon Metal 3.1 GPU.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_ARG_CONST static constant constexpr
#define ORRA_ARG_INIT( x )
#define ORRA_ARG_DEVICE device
#define ORRA_ARG_THREAD thread
#else
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_ARG_CONST inline constexpr
#define ORRA_ARG_INIT( x ) = x
#define ORRA_ARG_DEVICE
#define ORRA_ARG_THREAD
#endif

namespace engine {
namespace render {
namespace graph {

#ifdef __METAL_VERSION__
using PerceptualF2 = float2;
using PerceptualF3 = float3;
using PerceptualF4 = float4;
using PerceptualU2 = uint2;
#else
using PerceptualF2 = simd_float2;
using PerceptualF3 = simd_float3;
using PerceptualF4 = simd_float4;
using PerceptualU2 = simd_uint2;
#endif

// Immutable mathematical & CIE colorimetric constants (published IEC/CIE/Sharma 2005).
ORRA_ARG_CONST float kPerceptualPi = 3.14159265358979323846f;
ORRA_ARG_CONST float kPerceptualDegToRad = 0.01745329251994329577f;
ORRA_ARG_CONST float kPerceptualRadToDeg = 57.2957795130823208768f;
ORRA_ARG_CONST float kPerceptualSqrt2 = 1.41421356237309504880f;
ORRA_ARG_CONST float kPerceptualEps = 1.0e-12f;

// CIE D65 2-degree standard illuminant white point & CIE 1976 Lab constants.
ORRA_ARG_CONST float kCieD65WhiteX = 0.95047f;
ORRA_ARG_CONST float kCieD65WhiteY = 1.00000f;
ORRA_ARG_CONST float kCieD65WhiteZ = 1.08883f;
ORRA_ARG_CONST float kCieLabThreshold = 216.0f / 24389.0f; // (6/29)^3
ORRA_ARG_CONST float kCieLabKappa = 24389.0f / 27.0f;	   // (29/3)^3
ORRA_ARG_CONST float kCie25Pow7 = 6103515625.0f;		   // 25^7

// ============================================================================
// Enumerations & Bit Flags
// ============================================================================

enum PassQueueKind : uint32_t {
	kQueueGraphics = 0u,
	kQueueAsyncCompute = 1u,
	kQueueBlitIo = 2u,
	kQueueKindCount = 3u,
};

enum AsyncSyncPointFlags : uint32_t {
	kSyncFlagNone = 0u,
	kSyncFlagCrossQueue = 1u << 0u,
	kSyncFlagTransitiveReduced = 1u << 1u,
	kSyncFlagGraphicsToCompute = 1u << 2u,
	kSyncFlagComputeToGraphics = 1u << 3u,
	kSyncFlagBlitBarrier = 1u << 4u,
};

enum TbdrSubpassGroupFlags : uint32_t {
	kTbdrFlagNone = 0u,
	kTbdrFlagFused = 1u << 0u,
	kTbdrFlagMemorylessActive = 1u << 1u,
	kTbdrFlagHasDepthAttachment = 1u << 2u,
	kTbdrFlagImageblockCapped = 1u << 3u,
	kTbdrFlagBrokenByCrossPixelRead = 1u << 4u,
	kTbdrFlagChainLengthCapped = 1u << 5u,
};

enum PassProfileFlags : uint32_t {
	kProfileFlagNone = 0u,
	kProfileFlagHardwareTimestamp = 1u << 0u,
	kProfileFlagCommandBufferFallback = 1u << 1u,
	kProfileFlagBandwidthBound = 1u << 2u,
	kProfileFlagComputeBound = 1u << 3u,
	kProfileFlagRooflinePassed = 1u << 4u,
	kProfileFlagOccupancyPassed = 1u << 5u,
	kProfileFlagDurationPassed = 1u << 6u,
};

enum DrsControllerFlags : uint32_t {
	kDrsFlagNone = 0u,
	kDrsFlagEnabled = 1u << 0u,
	kDrsFlagScaledDown = 1u << 1u,
	kDrsFlagScaledUp = 1u << 2u,
	kDrsFlagSpikeBypass = 1u << 3u,
	kDrsFlagClampedMin = 1u << 4u,
	kDrsFlagClampedMax = 1u << 5u,
	kDrsFlagInDeadband = 1u << 6u,
};

enum PerceptualDiffFlags : uint32_t {
	kPerceptualFlagNone = 0u,
	kPerceptualFlagInputSrgb = 1u << 0u,
	kPerceptualFlagInputLinear = 1u << 1u,
	kPerceptualFlagApplyHdrTonemap = 1u << 2u,
	kPerceptualFlagEnabled = 1u << 3u,
};

// ============================================================================
// Exact-Size Shared CPU / Metal 3.1 POD ABI Structs
// ============================================================================

// Cross-queue MTLEvent synchronization edge (24 bytes).
struct AsyncSyncPoint {
	uint32_t eventId ORRA_ARG_INIT( 0u );
	uint32_t signalValue ORRA_ARG_INIT( 0u );
	uint32_t waitValue ORRA_ARG_INIT( 0u );
	uint32_t producerPass ORRA_ARG_INIT( 0u );
	uint32_t consumerPass ORRA_ARG_INIT( 0u );
	uint32_t flags ORRA_ARG_INIT( 0u );
};
static_assert( sizeof( AsyncSyncPoint ) == 24, "AsyncSyncPoint ABI must be 24 bytes" );

// Apple Silicon TBDR fused tile-shader subpass group descriptor (32 bytes).
struct TbdrFusedSubpassGroup {
	uint32_t groupId ORRA_ARG_INIT( 0u );
	uint32_t firstPassIdx ORRA_ARG_INIT( 0u );
	uint32_t passCount ORRA_ARG_INIT( 0u );
	uint32_t memorylessAttachmentMask ORRA_ARG_INIT( 0u );
	uint64_t savedDramBytesEstimate ORRA_ARG_INIT( 0ull );
	uint32_t tileImageblockBytes ORRA_ARG_INIT( 0u );
	uint32_t flags ORRA_ARG_INIT( 0u );
};
static_assert( sizeof( TbdrFusedSubpassGroup ) == 32, "TbdrFusedSubpassGroup ABI must be 32 bytes" );

// Hardware GPU profiler pass sample + roofline metrics (64 bytes).
struct PassGpuProfileSample {
	uint32_t passId ORRA_ARG_INIT( 0u );
	uint32_t queueKind ORRA_ARG_INIT( 0u );
	uint64_t gpuStartNs ORRA_ARG_INIT( 0ull );
	uint64_t gpuEndNs ORRA_ARG_INIT( 0ull );
	uint64_t dramReadBytes ORRA_ARG_INIT( 0ull );
	uint64_t dramWriteBytes ORRA_ARG_INIT( 0ull );
	float gpuDurationUs ORRA_ARG_INIT( 0.0f );
	float achievedBandwidthGBs ORRA_ARG_INIT( 0.0f );
	float simdOccupancy01 ORRA_ARG_INIT( 0.0f );
	float aluUtilization01 ORRA_ARG_INIT( 0.0f );
	uint32_t flags ORRA_ARG_INIT( 0u );
	uint32_t reserved ORRA_ARG_INIT( 0u );
};
static_assert( sizeof( PassGpuProfileSample ) == 64, "PassGpuProfileSample ABI must be 64 bytes" );

// Closed-loop asymmetric EMA + hysteresis PID DRS governor state (48 bytes).
struct DrsControllerState {
	float currentScale ORRA_ARG_INIT( 1.0f );
	float targetScale ORRA_ARG_INIT( 1.0f );
	float filteredGpuMs ORRA_ARG_INIT( 0.0f );
	float budgetMs ORRA_ARG_INIT( 0.0f );
	float headroomMs ORRA_ARG_INIT( 0.0f );
	uint32_t hysteresisFrames ORRA_ARG_INIT( 0u );
	uint32_t clampedMinCount ORRA_ARG_INIT( 0u );
	uint32_t clampedMaxCount ORRA_ARG_INIT( 0u );
	uint64_t frameIndex ORRA_ARG_INIT( 0ull );
	uint32_t flags ORRA_ARG_INIT( 0u );
	uint32_t reserved ORRA_ARG_INIT( 0u );
};
static_assert( sizeof( DrsControllerState ) == 48, "DrsControllerState ABI must be 48 bytes" );

// Aggregate perceptual visual-regression gate result (48 bytes).
struct PerceptualDiffMetrics {
	float meanFlip ORRA_ARG_INIT( 0.0f );
	float p95Flip ORRA_ARG_INIT( 0.0f );
	float maxFlip ORRA_ARG_INIT( 0.0f );
	float ssim ORRA_ARG_INIT( 1.0f );
	float meanDeltaE2000 ORRA_ARG_INIT( 0.0f );
	float psnrDb ORRA_ARG_INIT( 0.0f );
	float maxAbsChannelDiff ORRA_ARG_INIT( 0.0f );
	uint32_t nanInfCount ORRA_ARG_INIT( 0u );
	uint32_t pixelCount ORRA_ARG_INIT( 0u );
	uint32_t passed ORRA_ARG_INIT( 0u );
	uint64_t reserved ORRA_ARG_INIT( 0ull );
};
static_assert( sizeof( PerceptualDiffMetrics ) == 48, "PerceptualDiffMetrics ABI must be 48 bytes" );

// Config-populated GPU perceptual regression uniforms (64 bytes).
struct PerceptualDiffUniforms {
	uint32_t width ORRA_ARG_INIT( 0u );
	uint32_t height ORRA_ARG_INIT( 0u );
	float pixelsPerDegree ORRA_ARG_INIT( 0.0f );
	float flipTolerance ORRA_ARG_INIT( 0.0f );
	float ssimFloor ORRA_ARG_INIT( 0.0f );
	float deltaE2000Tolerance ORRA_ARG_INIT( 0.0f );
	float hdrExposure ORRA_ARG_INIT( 1.0f );
	uint32_t flags ORRA_ARG_INIT( 0u );
	float ssimK1 ORRA_ARG_INIT( 0.0f );
	float ssimK2 ORRA_ARG_INIT( 0.0f );
	float flipQc ORRA_ARG_INIT( 0.0f );
	float flipQf ORRA_ARG_INIT( 0.0f );
	float flipColorWeight ORRA_ARG_INIT( 0.0f );
	float flipFeatureWeight ORRA_ARG_INIT( 0.0f );
	uint32_t tileSize ORRA_ARG_INIT( 0u );
	uint32_t reserved ORRA_ARG_INIT( 0u );
};
static_assert( sizeof( PerceptualDiffUniforms ) == 64, "PerceptualDiffUniforms ABI must be 64 bytes" );

// Per-pixel FLIP + CIEDE2000 + PSNR evaluation output (32 bytes).
struct PerceptualPixelEval {
	float flipError ORRA_ARG_INIT( 0.0f );
	float deltaE2000 ORRA_ARG_INIT( 0.0f );
	float sqErrorRgb ORRA_ARG_INIT( 0.0f );
	float maxAbsDiff ORRA_ARG_INIT( 0.0f );
	uint32_t nanInfFlag ORRA_ARG_INIT( 0u );
	float colorError ORRA_ARG_INIT( 0.0f );
	float featureError ORRA_ARG_INIT( 0.0f );
	uint32_t reserved ORRA_ARG_INIT( 0u );
};
static_assert( sizeof( PerceptualPixelEval ) == 32, "PerceptualPixelEval ABI must be 32 bytes" );

// Per-tile windowed SSIM evaluation output (16 bytes).
struct PerceptualSsimTileOutput {
	float ssimValue ORRA_ARG_INIT( 1.0f );
	uint32_t validPixels ORRA_ARG_INIT( 0u );
	uint32_t nanInfCount ORRA_ARG_INIT( 0u );
	uint32_t reserved ORRA_ARG_INIT( 0u );
};
static_assert( sizeof( PerceptualSsimTileOutput ) == 16, "PerceptualSsimTileOutput ABI must be 16 bytes" );

// Deterministic async compute kernel workload uniforms (32 bytes).
struct AsyncComputeWorkloadUniforms {
	uint32_t elementCount ORRA_ARG_INIT( 0u );
	uint32_t iterations ORRA_ARG_INIT( 0u );
	uint32_t passId ORRA_ARG_INIT( 0u );
	uint32_t seed ORRA_ARG_INIT( 0u );
	float scale ORRA_ARG_INIT( 1.0f );
	float bias ORRA_ARG_INIT( 0.0f );
	uint32_t flags ORRA_ARG_INIT( 0u );
	uint32_t reserved ORRA_ARG_INIT( 0u );
};
static_assert( sizeof( AsyncComputeWorkloadUniforms ) == 32, "AsyncComputeWorkloadUniforms ABI must be 32 bytes" );

// ============================================================================
// Portable Scalar & Vector Math Helpers (Bit-Consistent CPU / Metal 3.1)
// ============================================================================

inline PerceptualF3 makePerceptualF3( float x, float y, float z ) {
	return PerceptualF3{ x, y, z };
}

inline PerceptualF4 makePerceptualF4( float x, float y, float z, float w ) {
	return PerceptualF4{ x, y, z, w };
}

inline bool perceptualIsFinite( float x ) {
#ifdef __METAL_VERSION__
	return isfinite( x );
#else
	return std::isfinite( x );
#endif
}

inline float perceptualAbs( float x ) {
#ifdef __METAL_VERSION__
	return fabs( x );
#else
	return std::fabs( x );
#endif
}

inline float perceptualMin( float a, float b ) {
	return a < b ? a : b;
}

inline float perceptualMax( float a, float b ) {
	return a > b ? a : b;
}

inline float perceptualClamp( float x, float lo, float hi ) {
	return perceptualMin( perceptualMax( x, lo ), hi );
}

inline float perceptualSqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float perceptualPowSafe( float base, float exponent ) {
	if ( base <= 0.0f ) {
		return 0.0f;
	}
#ifdef __METAL_VERSION__
	return pow( base, exponent );
#else
	return std::pow( base, exponent );
#endif
}

inline float perceptualCbrtNonNeg( float x ) {
	if ( x <= 0.0f ) {
		return 0.0f;
	}
	return perceptualPowSafe( x, 1.0f / 3.0f );
}

inline float perceptualExp( float x ) {
#ifdef __METAL_VERSION__
	return exp( x );
#else
	return std::exp( x );
#endif
}

inline float perceptualSin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

inline float perceptualCos( float x ) {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

inline float perceptualAtan2( float y, float x ) {
#ifdef __METAL_VERSION__
	return atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

inline uint32_t perceptualClampIndex( int32_t v, uint32_t bound ) {
	if ( bound == 0u || v <= 0 ) {
		return 0u;
	}
	const uint32_t uv = static_cast<uint32_t>( v );
	return uv >= bound ? ( bound - 1u ) : uv;
}

// ============================================================================
// Portable Colorimetry: IEC 61966-2-1 sRGB, Rec.709->XYZ(D65), CIE L*a*b*,
// Exact Sharma-Wu-Dalal (2005) CIEDE2000, Opponent CSF + HyAB FLIP, and SSIM
// ============================================================================

inline float srgbToLinearChannel( float c ) {
	const float x = perceptualClamp( c, 0.0f, 1.0f );
	return ( x <= 0.04045f ) ? ( x / 12.92f ) : perceptualPowSafe( ( x + 0.055f ) / 1.055f, 2.4f );
}

inline float linearToSrgbChannel( float c ) {
	const float x = perceptualClamp( c, 0.0f, 1.0f );
	return ( x <= 0.0031308f ) ? ( 12.92f * x )
							   : ( 1.055f * perceptualPowSafe( x, 1.0f / 2.4f ) - 0.055f );
}

inline bool perceptualRgbIsFinite( PerceptualF4 p ) {
	return perceptualIsFinite( p.x ) && perceptualIsFinite( p.y ) && perceptualIsFinite( p.z );
}

inline PerceptualF3 perceptualConditionLinearRgb( PerceptualF4 raw, PerceptualDiffUniforms u ) {
	if ( !perceptualRgbIsFinite( raw ) ) {
		return makePerceptualF3( 0.0f, 0.0f, 0.0f );
	}
	if ( ( u.flags & kPerceptualFlagInputLinear ) != 0u ) {
		float r = perceptualMax( raw.x, 0.0f );
		float g = perceptualMax( raw.y, 0.0f );
		float b = perceptualMax( raw.z, 0.0f );
		if ( ( u.flags & kPerceptualFlagApplyHdrTonemap ) != 0u ) {
			const float expScale = perceptualMax( u.hdrExposure, 1.0e-4f );
			r *= expScale;
			g *= expScale;
			b *= expScale;
			r = r / ( 1.0f + r );
			g = g / ( 1.0f + g );
			b = b / ( 1.0f + b );
		}
		return makePerceptualF3( perceptualClamp( r, 0.0f, 1.0f ), perceptualClamp( g, 0.0f, 1.0f ),
								 perceptualClamp( b, 0.0f, 1.0f ) );
	}
	return makePerceptualF3( srgbToLinearChannel( raw.x ), srgbToLinearChannel( raw.y ),
							 srgbToLinearChannel( raw.z ) );
}

inline PerceptualF3 perceptualConditionDisplaySrgb( PerceptualF4 raw, PerceptualDiffUniforms u ) {
	if ( !perceptualRgbIsFinite( raw ) ) {
		return makePerceptualF3( 0.0f, 0.0f, 0.0f );
	}
	if ( ( u.flags & kPerceptualFlagInputLinear ) != 0u ) {
		const PerceptualF3 lin = perceptualConditionLinearRgb( raw, u );
		return makePerceptualF3( linearToSrgbChannel( lin.x ), linearToSrgbChannel( lin.y ),
								 linearToSrgbChannel( lin.z ) );
	}
	return makePerceptualF3( perceptualClamp( raw.x, 0.0f, 1.0f ), perceptualClamp( raw.y, 0.0f, 1.0f ),
							 perceptualClamp( raw.z, 0.0f, 1.0f ) );
}

inline float perceptualDisplayLuma( PerceptualF3 srgb ) {
	return 0.2126f * srgb.x + 0.7152f * srgb.y + 0.0722f * srgb.z;
}

inline PerceptualF3 linearSrgbToXyzD65( PerceptualF3 rgb ) {
	const float x = 0.4124564f * rgb.x + 0.3575761f * rgb.y + 0.1804375f * rgb.z;
	const float y = 0.2126729f * rgb.x + 0.7151522f * rgb.y + 0.0721750f * rgb.z;
	const float z = 0.0193339f * rgb.x + 0.1191920f * rgb.y + 0.9503041f * rgb.z;
	return makePerceptualF3( perceptualMax( x, 0.0f ), perceptualMax( y, 0.0f ), perceptualMax( z, 0.0f ) );
}

// Invertible YCxCz-style normalized opponent coordinates for spatial CSF filtering.
inline PerceptualF3 xyzD65ToOpponentYCxCz( PerceptualF3 xyz ) {
	const float xn = xyz.x / kCieD65WhiteX;
	const float yn = xyz.y / kCieD65WhiteY;
	const float zn = xyz.z / kCieD65WhiteZ;
	return makePerceptualF3( yn, xn - yn, yn - zn );
}

inline PerceptualF3 opponentYCxCzToXyzD65( PerceptualF3 opp ) {
	const float yn = opp.x;
	const float xn = yn + opp.y;
	const float zn = yn - opp.z;
	return makePerceptualF3( perceptualMax( xn * kCieD65WhiteX, 0.0f ),
							 perceptualMax( yn * kCieD65WhiteY, 0.0f ),
							 perceptualMax( zn * kCieD65WhiteZ, 0.0f ) );
}

inline float cieLabF( float t ) {
	const float clamped = perceptualMax( t, 0.0f );
	return ( clamped > kCieLabThreshold ) ? perceptualCbrtNonNeg( clamped )
										  : ( ( kCieLabKappa * clamped + 16.0f ) / 116.0f );
}

inline PerceptualF3 xyzD65ToCieLab( PerceptualF3 xyz ) {
	const float fx = cieLabF( xyz.x / kCieD65WhiteX );
	const float fy = cieLabF( xyz.y / kCieD65WhiteY );
	const float fz = cieLabF( xyz.z / kCieD65WhiteZ );
	return makePerceptualF3( 116.0f * fy - 16.0f, 500.0f * ( fx - fy ), 200.0f * ( fy - fz ) );
}

// Exact Sharma, Wu & Dalal (2005) CIE DeltaE2000 color difference (kL = kC = kH = 1).
inline float computeDeltaE2000( PerceptualF3 lab1, PerceptualF3 lab2 ) {
	const float L1 = lab1.x;
	const float a1 = lab1.y;
	const float b1 = lab1.z;
	const float L2 = lab2.x;
	const float a2 = lab2.y;
	const float b2 = lab2.z;

	const float C1 = perceptualSqrt( a1 * a1 + b1 * b1 );
	const float C2 = perceptualSqrt( a2 * a2 + b2 * b2 );
	const float Cbar = 0.5f * ( C1 + C2 );
	const float Cbar2 = Cbar * Cbar;
	const float Cbar7 = Cbar2 * Cbar2 * Cbar2 * Cbar;
	const float G = 0.5f * ( 1.0f - perceptualSqrt( Cbar7 / ( Cbar7 + kCie25Pow7 ) ) );

	const float a1p = ( 1.0f + G ) * a1;
	const float a2p = ( 1.0f + G ) * a2;
	const float C1p = perceptualSqrt( a1p * a1p + b1 * b1 );
	const float C2p = perceptualSqrt( a2p * a2p + b2 * b2 );

	float h1p = 0.0f;
	if ( perceptualAbs( a1p ) > kPerceptualEps || perceptualAbs( b1 ) > kPerceptualEps ) {
		h1p = perceptualAtan2( b1, a1p ) * kPerceptualRadToDeg;
		if ( h1p < 0.0f ) {
			h1p += 360.0f;
		}
	}
	float h2p = 0.0f;
	if ( perceptualAbs( a2p ) > kPerceptualEps || perceptualAbs( b2 ) > kPerceptualEps ) {
		h2p = perceptualAtan2( b2, a2p ) * kPerceptualRadToDeg;
		if ( h2p < 0.0f ) {
			h2p += 360.0f;
		}
	}

	const float dLp = L2 - L1;
	const float dCp = C2p - C1p;

	const float prodC = C1p * C2p;
	float dhp = 0.0f;
	if ( prodC > kPerceptualEps ) {
		const float dh = h2p - h1p;
		if ( perceptualAbs( dh ) <= 180.0f ) {
			dhp = dh;
		} else if ( dh > 180.0f ) {
			dhp = dh - 360.0f;
		} else {
			dhp = dh + 360.0f;
		}
	}
	const float dHp = 2.0f * perceptualSqrt( prodC ) * perceptualSin( 0.5f * dhp * kPerceptualDegToRad );

	const float Lbarp = 0.5f * ( L1 + L2 );
	const float Cbarp = 0.5f * ( C1p + C2p );

	float hbarp = h1p + h2p;
	if ( prodC > kPerceptualEps ) {
		if ( perceptualAbs( h1p - h2p ) <= 180.0f ) {
			hbarp = 0.5f * ( h1p + h2p );
		} else if ( h1p + h2p < 360.0f ) {
			hbarp = 0.5f * ( h1p + h2p + 360.0f );
		} else {
			hbarp = 0.5f * ( h1p + h2p - 360.0f );
		}
	}

	const float T = 1.0f - 0.17f * perceptualCos( ( hbarp - 30.0f ) * kPerceptualDegToRad ) +
					0.24f * perceptualCos( ( 2.0f * hbarp ) * kPerceptualDegToRad ) +
					0.32f * perceptualCos( ( 3.0f * hbarp + 6.0f ) * kPerceptualDegToRad ) -
					0.20f * perceptualCos( ( 4.0f * hbarp - 63.0f ) * kPerceptualDegToRad );

	const float dThetaNorm = ( hbarp - 275.0f ) / 25.0f;
	const float dTheta = 30.0f * perceptualExp( -dThetaNorm * dThetaNorm );
	const float Cbarp2 = Cbarp * Cbarp;
	const float Cbarp7 = Cbarp2 * Cbarp2 * Cbarp2 * Cbarp;
	const float RC = 2.0f * perceptualSqrt( Cbarp7 / ( Cbarp7 + kCie25Pow7 ) );

	const float Lm50Sq = ( Lbarp - 50.0f ) * ( Lbarp - 50.0f );
	const float SL = 1.0f + ( 0.015f * Lm50Sq ) / perceptualSqrt( 20.0f + Lm50Sq );
	const float SC = 1.0f + 0.045f * Cbarp;
	const float SH = 1.0f + 0.015f * Cbarp * T;
	const float RT = -perceptualSin( 2.0f * dTheta * kPerceptualDegToRad ) * RC;

	const float termL = dLp / SL;
	const float termC = dCp / SC;
	const float termH = dHp / SH;
	const float dESq = termL * termL + termC * termC + termH * termH + RT * termC * termH;
	return perceptualSqrt( perceptualMax( dESq, 0.0f ) );
}

// HyAB perceptual distance in CIE L*a*b* (Abasi et al. 2020; core of NVIDIA FLIP).
inline float computeHyAbDistance( PerceptualF3 lab1, PerceptualF3 lab2 ) {
	const float dL = perceptualAbs( lab1.x - lab2.x );
	const float da = lab1.y - lab2.y;
	const float db = lab1.z - lab2.z;
	return dL + perceptualSqrt( da * da + db * db );
}

// Single-source-of-truth per-pixel FLIP + CIEDE2000 + MSE evaluator (CPU == Metal GPU).
inline PerceptualPixelEval evaluatePerceptualPixel( ORRA_ARG_DEVICE const PerceptualF4* refPixels,
													ORRA_ARG_DEVICE const PerceptualF4* testPixels, uint32_t x,
													uint32_t y, PerceptualDiffUniforms u ) {
	PerceptualPixelEval out{};
	out.flipError = 0.0f;
	out.deltaE2000 = 0.0f;
	out.sqErrorRgb = 0.0f;
	out.maxAbsDiff = 0.0f;
	out.nanInfFlag = 0u;
	out.colorError = 0.0f;
	out.featureError = 0.0f;
	out.reserved = 0u;

	if ( u.width == 0u || u.height == 0u || x >= u.width || y >= u.height ) {
		return out;
	}

	const uint32_t centerIdx = y * u.width + x;
	const PerceptualF4 rawRefCenter = refPixels[centerIdx];
	const PerceptualF4 rawTestCenter = testPixels[centerIdx];
	if ( !perceptualRgbIsFinite( rawRefCenter ) || !perceptualRgbIsFinite( rawTestCenter ) ) {
		out.nanInfFlag = 1u;
		return out;
	}

	// 1. Center pixel display RGB error & exact Sharma-Wu-Dalal CIEDE2000.
	const PerceptualF3 dispRef = perceptualConditionDisplaySrgb( rawRefCenter, u );
	const PerceptualF3 dispTest = perceptualConditionDisplaySrgb( rawTestCenter, u );
	const float dr = dispRef.x - dispTest.x;
	const float dg = dispRef.y - dispTest.y;
	const float db = dispRef.z - dispTest.z;
	out.sqErrorRgb = dr * dr + dg * dg + db * db;
	out.maxAbsDiff = perceptualMax( perceptualAbs( dr ), perceptualMax( perceptualAbs( dg ), perceptualAbs( db ) ) );

	const PerceptualF3 linRefCenter = perceptualConditionLinearRgb( rawRefCenter, u );
	const PerceptualF3 linTestCenter = perceptualConditionLinearRgb( rawTestCenter, u );
	const PerceptualF3 labRefCenter = xyzD65ToCieLab( linearSrgbToXyzD65( linRefCenter ) );
	const PerceptualF3 labTestCenter = xyzD65ToCieLab( linearSrgbToXyzD65( linTestCenter ) );
	out.deltaE2000 = computeDeltaE2000( labRefCenter, labTestCenter );

	// 2. Spatial CSF opponent filtering (5x5 Gaussian scaled by viewing pixels-per-degree).
	const float ppd = perceptualMax( u.pixelsPerDegree, 5.0f );
	const float sigmaY = perceptualClamp( 0.012f * ppd, 0.35f, 1.50f );
	const float sigmaRg = perceptualClamp( 0.028f * ppd, 0.65f, 2.50f );
	const float sigmaBy = perceptualClamp( 0.042f * ppd, 0.90f, 3.20f );
	const float invTwoSigY2 = 0.5f / ( sigmaY * sigmaY );
	const float invTwoSigRg2 = 0.5f / ( sigmaRg * sigmaRg );
	const float invTwoSigBy2 = 0.5f / ( sigmaBy * sigmaBy );

	float refY = 0.0f;
	float refCx = 0.0f;
	float refCz = 0.0f;
	float testY = 0.0f;
	float testCx = 0.0f;
	float testCz = 0.0f;
	float sumWY = 0.0f;
	float sumWRg = 0.0f;
	float sumWBy = 0.0f;

	for ( int32_t dy = -2; dy <= 2; ++dy ) {
		const uint32_t sy = perceptualClampIndex( static_cast<int32_t>( y ) + dy, u.height );
		for ( int32_t dx = -2; dx <= 2; ++dx ) {
			const uint32_t sx = perceptualClampIndex( static_cast<int32_t>( x ) + dx, u.width );
			const float r2 = static_cast<float>( dx * dx + dy * dy );
			const float wY = perceptualExp( -r2 * invTwoSigY2 );
			const float wRg = perceptualExp( -r2 * invTwoSigRg2 );
			const float wBy = perceptualExp( -r2 * invTwoSigBy2 );

			const uint32_t idx = sy * u.width + sx;
			const PerceptualF3 oppR =
				xyzD65ToOpponentYCxCz( linearSrgbToXyzD65( perceptualConditionLinearRgb( refPixels[idx], u ) ) );
			const PerceptualF3 oppT =
				xyzD65ToOpponentYCxCz( linearSrgbToXyzD65( perceptualConditionLinearRgb( testPixels[idx], u ) ) );

			refY += wY * oppR.x;
			refCx += wRg * oppR.y;
			refCz += wBy * oppR.z;
			testY += wY * oppT.x;
			testCx += wRg * oppT.y;
			testCz += wBy * oppT.z;
			sumWY += wY;
			sumWRg += wRg;
			sumWBy += wBy;
		}
	}

	const PerceptualF3 filtRefOpp = makePerceptualF3( refY / sumWY, refCx / sumWRg, refCz / sumWBy );
	const PerceptualF3 filtTestOpp = makePerceptualF3( testY / sumWY, testCx / sumWRg, testCz / sumWBy );
	const PerceptualF3 labRefFilt = xyzD65ToCieLab( opponentYCxCzToXyzD65( filtRefOpp ) );
	const PerceptualF3 labTestFilt = xyzD65ToCieLab( opponentYCxCzToXyzD65( filtTestOpp ) );

	// Apply Hunt adjustment to CSF-filtered CIE Lab (Andersson et al. 2020 Eq. 5-6)
	// before computing HyAB distance and exact NVIDIA LDR-FLIP cmax redistribution.
	const PerceptualF3 labRefHunt = makePerceptualF3( labRefFilt.x, labRefFilt.y * ( 0.01f * labRefFilt.x ),
													  labRefFilt.z * ( 0.01f * labRefFilt.x ) );
	const PerceptualF3 labTestHunt = makePerceptualF3( labTestFilt.x, labTestFilt.y * ( 0.01f * labTestFilt.x ),
													   labTestFilt.z * ( 0.01f * labTestFilt.x ) );

	const float hyab = computeHyAbDistance( labRefHunt, labTestHunt );
	const float qc = perceptualMax( u.flipQc, 0.1f );
	// Reference maximum HyAB distance in Hunt-adjusted CIE Lab (blue vs green: 203.3016546,
	// giving cmax = 41.276098412 at qc = 0.7 per NVIDIA LDR-FLIP Andersson et al. 2020).
	const float kFlipMaxHyabHunt = 203.3016546f;
	const float kFlipPc = 0.4f;
	const float kFlipPt = 0.95f;
	const float cmax = perceptualPowSafe( kFlipMaxHyabHunt, qc );
	const float rawColor = perceptualPowSafe( hyab, qc );
	const float pcCmax = kFlipPc * cmax;
	float colorErr = 0.0f;
	if ( rawColor < pcCmax ) {
		colorErr = ( kFlipPt / perceptualMax( pcCmax, kPerceptualEps ) ) * rawColor;
	} else {
		const float denom = perceptualMax( cmax - pcCmax, kPerceptualEps );
		colorErr = kFlipPt + ( ( 1.0f - kFlipPt ) / denom ) * ( rawColor - pcCmax );
	}
	colorErr = perceptualClamp( colorErr, 0.0f, 1.0f );

	// 3. Spatial 1st- and 2nd-order edge/point feature error on display luminance.
	float lumRef[9];
	float lumTest[9];
	for ( int32_t dy = -1; dy <= 1; ++dy ) {
		const uint32_t sy = perceptualClampIndex( static_cast<int32_t>( y ) + dy, u.height );
		for ( int32_t dx = -1; dx <= 1; ++dx ) {
			const uint32_t sx = perceptualClampIndex( static_cast<int32_t>( x ) + dx, u.width );
			const uint32_t idx = sy * u.width + sx;
			const uint32_t slot = static_cast<uint32_t>( ( dy + 1 ) * 3 + ( dx + 1 ) );
			lumRef[slot] = perceptualDisplayLuma( perceptualConditionDisplaySrgb( refPixels[idx], u ) );
			lumTest[slot] = perceptualDisplayLuma( perceptualConditionDisplaySrgb( testPixels[idx], u ) );
		}
	}

	const float gxR = ( ( lumRef[2] + 2.0f * lumRef[5] + lumRef[8] ) -
						( lumRef[0] + 2.0f * lumRef[3] + lumRef[6] ) ) *
					  0.25f;
	const float gyR = ( ( lumRef[6] + 2.0f * lumRef[7] + lumRef[8] ) -
						( lumRef[0] + 2.0f * lumRef[1] + lumRef[2] ) ) *
					  0.25f;
	const float gxT = ( ( lumTest[2] + 2.0f * lumTest[5] + lumTest[8] ) -
						( lumTest[0] + 2.0f * lumTest[3] + lumTest[6] ) ) *
					  0.25f;
	const float gyT = ( ( lumTest[6] + 2.0f * lumTest[7] + lumTest[8] ) -
						( lumTest[0] + 2.0f * lumTest[1] + lumTest[2] ) ) *
					  0.25f;

	const float pxR = ( lumRef[3] - 2.0f * lumRef[4] + lumRef[5] ) * 0.5f;
	const float pyR = ( lumRef[1] - 2.0f * lumRef[4] + lumRef[7] ) * 0.5f;
	const float pxT = ( lumTest[3] - 2.0f * lumTest[4] + lumTest[5] ) * 0.5f;
	const float pyT = ( lumTest[1] - 2.0f * lumTest[4] + lumTest[7] ) * 0.5f;

	const float edgeDiff = perceptualSqrt( ( gxR - gxT ) * ( gxR - gxT ) + ( gyR - gyT ) * ( gyR - gyT ) );
	const float pointDiff = perceptualSqrt( ( pxR - pxT ) * ( pxR - pxT ) + ( pyR - pyT ) * ( pyR - pyT ) );
	const float qf = perceptualMax( u.flipQf, 0.1f );
	const float featRaw = perceptualClamp( perceptualMax( edgeDiff, pointDiff ) / kPerceptualSqrt2, 0.0f, 1.0f );
	const float featureErr = perceptualPowSafe( featRaw, qf );

	// 4. Combine FLIP color & feature error smoothly in [0, 1].
	const float modulatedColor = perceptualPowSafe( colorErr, 1.0f - featureErr );
	const float flipVal =
		perceptualClamp( u.flipColorWeight * modulatedColor + u.flipFeatureWeight * featureErr, 0.0f, 1.0f );

	out.colorError = colorErr;
	out.featureError = featureErr;
	out.flipError = flipVal;
	return out;
}

// Single-source-of-truth per-tile Windowed SSIM (Wang et al. 2004; CPU == Metal GPU).
inline PerceptualSsimTileOutput evaluateSsimTile( ORRA_ARG_DEVICE const PerceptualF4* refPixels,
												  ORRA_ARG_DEVICE const PerceptualF4* testPixels,
												  uint32_t tileX, uint32_t tileY, PerceptualDiffUniforms u ) {
	PerceptualSsimTileOutput out{};
	out.ssimValue = 1.0f;
	out.validPixels = 0u;
	out.nanInfCount = 0u;
	out.reserved = 0u;

	const uint32_t tileSize = u.tileSize > 0u ? u.tileSize : 1u;
	const uint32_t x0 = tileX * tileSize;
	const uint32_t y0 = tileY * tileSize;
	if ( x0 >= u.width || y0 >= u.height ) {
		return out;
	}
	const uint32_t x1 = ( x0 + tileSize < u.width ) ? ( x0 + tileSize ) : u.width;
	const uint32_t y1 = ( y0 + tileSize < u.height ) ? ( y0 + tileSize ) : u.height;

	float sumX = 0.0f;
	float sumY = 0.0f;
	uint32_t valid = 0u;
	uint32_t bad = 0u;

	for ( uint32_t py = y0; py < y1; ++py ) {
		for ( uint32_t px = x0; px < x1; ++px ) {
			const uint32_t idx = py * u.width + px;
			const PerceptualF4 rr = refPixels[idx];
			const PerceptualF4 tt = testPixels[idx];
			if ( !perceptualRgbIsFinite( rr ) || !perceptualRgbIsFinite( tt ) ) {
				++bad;
				continue;
			}
			sumX += perceptualDisplayLuma( perceptualConditionDisplaySrgb( rr, u ) );
			sumY += perceptualDisplayLuma( perceptualConditionDisplaySrgb( tt, u ) );
			++valid;
		}
	}

	out.validPixels = valid;
	out.nanInfCount = bad;
	if ( valid == 0u ) {
		out.ssimValue = 0.0f;
		return out;
	}

	const float invN = 1.0f / static_cast<float>( valid );
	const float muX = sumX * invN;
	const float muY = sumY * invN;

	float varX = 0.0f;
	float varY = 0.0f;
	float covXY = 0.0f;
	for ( uint32_t py = y0; py < y1; ++py ) {
		for ( uint32_t px = x0; px < x1; ++px ) {
			const uint32_t idx = py * u.width + px;
			const PerceptualF4 rr = refPixels[idx];
			const PerceptualF4 tt = testPixels[idx];
			if ( !perceptualRgbIsFinite( rr ) || !perceptualRgbIsFinite( tt ) ) {
				continue;
			}
			const float dx = perceptualDisplayLuma( perceptualConditionDisplaySrgb( rr, u ) ) - muX;
			const float dy = perceptualDisplayLuma( perceptualConditionDisplaySrgb( tt, u ) ) - muY;
			varX += dx * dx;
			varY += dy * dy;
			covXY += dx * dy;
		}
	}

	const float normVar = ( valid > 1u ) ? ( 1.0f / static_cast<float>( valid - 1u ) ) : 1.0f;
	varX *= normVar;
	varY *= normVar;
	covXY *= normVar;

	// Factored luminance * contrast-structure form preserves exact precision for tiny
	// positive denominators (e.g., K1=K2=1e-4 where (muX^2+muY^2+c1)*(varX+varY+c2) ~ 1e-14)
	// without FP32 product underflow or overly aggressive epsilon degeneracy clamping.
	const float c1 = u.ssimK1 * u.ssimK1;
	const float c2 = u.ssimK2 * u.ssimK2;
	const float denL = muX * muX + muY * muY + c1;
	const float denCS = varX + varY + c2;
	const float ssimL = ( denL > 0.0f ) ? ( ( 2.0f * muX * muY + c1 ) / denL ) : 1.0f;
	const float ssimCS = ( denCS > 0.0f ) ? ( ( 2.0f * covXY + c2 ) / denCS ) : 1.0f;
	out.ssimValue = perceptualClamp( ssimL * ssimCS, -1.0f, 1.0f );
	return out;
}

// Deterministic ALU + memory workload element evaluator (CPU oracle == Metal kernel).
inline PerceptualF4 evaluateAsyncWorkloadElement( PerceptualF4 inVal, uint32_t gid,
												  AsyncComputeWorkloadUniforms u ) {
	float x = perceptualIsFinite( inVal.x ) ? inVal.x : 0.0f;
	float y = perceptualIsFinite( inVal.y ) ? inVal.y : 0.0f;
	float z = perceptualIsFinite( inVal.z ) ? inVal.z : 0.0f;
	float w = perceptualIsFinite( inVal.w ) ? inVal.w : 1.0f;

	const float phase =
		static_cast<float>( ( gid + u.seed + u.passId * 131u ) & 1023u ) * ( 1.0f / 1024.0f );
	const float s = u.scale;
	const float b = u.bias;

	for ( uint32_t i = 0u; i < u.iterations; ++i ) {
		const float fi = static_cast<float>( i & 63u ) * 0.015625f;
		const float nx = 0.5f * x + 0.25f * y + 0.125f * ( s * fi + b + phase );
		const float ny = 0.5f * y + 0.25f * z + 0.125f * ( s * phase - b );
		const float nz = 0.5f * z + 0.25f * x + 0.125f * ( b + fi );
		const float invLen = 1.0f / perceptualSqrt( nx * nx + ny * ny + nz * nz + 1.0f );
		x = nx * invLen;
		y = ny * invLen;
		z = nz * invLen;
		w = 0.5f * w + 0.5f * ( x * x + y * y + z * z );
	}
	return makePerceptualF4( x, y, z, w );
}

} // namespace graph
} // namespace render
} // namespace engine

#undef ORRA_ARG_CONST
#undef ORRA_ARG_INIT
#undef ORRA_ARG_DEVICE
#undef ORRA_ARG_THREAD

#endif // ORRA_ENGINE_RENDER_GRAPH_ASYNC_TBDR_PROFILING_H
