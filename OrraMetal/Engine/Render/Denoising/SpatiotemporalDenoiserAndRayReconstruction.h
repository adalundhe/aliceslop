#pragma once
#ifndef ORRA_ENGINE_RENDER_DENOISING_SPATIOTEMPORAL_DENOISER_AND_RAY_RECONSTRUCTION_H
#define ORRA_ENGINE_RENDER_DENOISING_SPATIOTEMPORAL_DENOISER_AND_RAY_RECONSTRUCTION_H

// ============================================================================
// Spatiotemporal Ray-Tracing Denoiser & Compact Neural Ray-Reconstruction ABI
//
// NRD / ReBLUR / SVGF-class multi-signal ray-tracing denoiser shared across
// ARM64 C++20 CPU and Apple Silicon Metal 3.1 GPU:
//   1. Hit-Distance Parallax Virtual Motion Vectors (ReBLUR specular reproj.)
//   2. Geometry-Aware Firefly Suppression + Disocclusion Detection +
//      YCoCg Neighborhood Variance History Clamping
//   3. Variance-Guided 5x5 A-Trous Edge-Stopping Wavelet Filter (w_mesh *
//      w_depth * w_normal * w_luma(sigma)) with SVGF variance propagation
//   4. Compact 8-Feature -> 8-Hidden -> 4-Output Neural Ray-Reconstruction
//      Residual Refiner (FP16/FP32 weight quantization parity)
//
// 100% engine-generic. Zero hard-coded policy limits (all caps, thresholds,
// pass counts and blend weights flow from mirrored JSON config into uniforms).
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_DENOISE_CONST static constant constexpr
#define ORRA_DENOISE_THREAD thread
#define ORRA_DENOISE_CONST_REF( T ) constant T&
#define ORRA_DENOISE_DEVICE_CPTR( T ) device const T*
#define ORRA_DENOISE_THREAD_REF( T ) thread T&
#define ORRA_DENOISE_THREAD_CREF( T ) thread const T&
#define ORRA_DENOISE_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#define ORRA_DENOISE_CONST inline constexpr
#define ORRA_DENOISE_THREAD
#define ORRA_DENOISE_CONST_REF( T ) const T&
#define ORRA_DENOISE_DEVICE_CPTR( T ) const T*
#define ORRA_DENOISE_THREAD_REF( T ) T&
#define ORRA_DENOISE_THREAD_CREF( T ) const T&
#if defined( __clang__ )
#define ORRA_DENOISE_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_DENOISE_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace render {
namespace denoising {

#ifdef __METAL_VERSION__
using DenoiserF2 = float2;
using DenoiserF3 = float3;
using DenoiserF4 = float4;
using DenoiserF4x4 = float4x4;
using DenoiserU2 = uint2;
using DenoiserU4 = uint4;
#else
using DenoiserF2 = simd_float2;
using DenoiserF3 = simd_float3;
using DenoiserF4 = simd_float4;
using DenoiserF4x4 = simd_float4x4;
using DenoiserU2 = simd_uint2;
using DenoiserU4 = simd_uint4;
#endif

// Immutable mathematical & fixed-point representation constants.
ORRA_DENOISE_CONST float kDenoiserEps = 1.0e-6f;
ORRA_DENOISE_CONST float kDenoiserHistoryQ4Scale = 16.0f;
ORRA_DENOISE_CONST float kDenoiserHistoryQ4InvScale = 0.0625f;
ORRA_DENOISE_CONST uint32_t kDenoiserNeuralInputDim = 8u;
ORRA_DENOISE_CONST uint32_t kDenoiserNeuralHiddenDim = 8u;
ORRA_DENOISE_CONST uint32_t kDenoiserNeuralOutputDim = 4u;

// Feature flags in DenoiserUniforms::flags.
enum DenoiserPassFlags : uint32_t {
	kDenoiserFlagNone = 0u,
	kDenoiserFlagTemporalAccum = 1u << 0u,
	kDenoiserFlagVirtualMotion = 1u << 1u,
	kDenoiserFlagFireflySuppression = 1u << 2u,
	kDenoiserFlagAtrousSpatial = 1u << 3u,
	kDenoiserFlagNeuralReconstruct = 1u << 4u,
	kDenoiserFlagHasHistory = 1u << 5u,
	kDenoiserFlagQuantizeWeightsFp16 = 1u << 6u,
};

// Per-pixel status bitmask in DenoiserHistoryPixel::flags.
enum DenoiserHistoryFlags : uint32_t {
	kDenoiserHistoryNone = 0u,
	kDenoiserHistoryValid = 1u << 0u,
	kDenoiserHistoryDisoccluded = 1u << 1u,
	kDenoiserHistoryFireflyDiffuse = 1u << 2u,
	kDenoiserHistoryFireflySpecular = 1u << 3u,
	kDenoiserHistoryInvalidSurface = 1u << 4u,
	kDenoiserHistoryVirtualMvUsed = 1u << 5u,
};

// Aggregate metric status flags in DenoiserQualityMetrics::flags.
enum DenoiserMetricFlags : uint32_t {
	kDenoiserMetricNone = 0u,
	kDenoiserMetricValid = 1u << 0u,
	kDenoiserMetricDisabled = 1u << 1u,
	kDenoiserMetricGpuBackend = 1u << 2u,
	kDenoiserMetricHasGroundTruth = 1u << 3u,
};

// ============================================================================
// Exact-Size Shared CPU / Metal 3.1 POD ABI Structs
// ============================================================================

// Per-pixel G-buffer surface record (48 bytes, 16-byte aligned).
// Motion vector convention: prevUv = currUv + motionVecXY.
struct DenoiserGBufferSample {
	DenoiserF4 worldPosLinearDepth; // xyz = world position (m), w = linear depth (m; <= 0 means sky)
	DenoiserF4 normalRoughness;		// xyz = unit world normal, w = perceptual roughness [0..1]
	DenoiserF2 motionVecXY;			// xy = surface reprojection UV delta (prevUv - currUv)
	float hitDistanceM;				// Primary/specular hit distance in metres (>= 0)
	uint32_t meshId;				// Unique surface/mesh identifier (0 = sky/invalid)
};
static_assert( sizeof( DenoiserGBufferSample ) == 48, "DenoiserGBufferSample must be exactly 48 bytes" );

// Per-pixel dual-signal diffuse + specular radiance & hit distance (32 bytes, 16-byte aligned).
// During intermediate A-Trous passes, .w carries propagated luminance variance.
struct DenoiserSignalSample {
	DenoiserF4 diffuseRgbHitDist;  // xyz = linear diffuse RGB, w = diffuse hit distance (m) or variance
	DenoiserF4 specularRgbHitDist; // xyz = linear specular RGB, w = specular hit distance (m) or variance
};
static_assert( sizeof( DenoiserSignalSample ) == 32, "DenoiserSignalSample must be exactly 32 bytes" );

// Per-pixel temporal accumulation & SVGF moments record (48 bytes, 16-byte aligned).
// Stores full FP32 diffuse/specular RGB and FP32 first/second luminance moments;
// history lengths are stored in exact Q12.4 fixed-point [0..4095.9375] frames.
struct DenoiserHistoryPixel {
	DenoiserF4 diffuseAccumMomentMean;	// xyz = diffuseAccum RGB, w = momentsDiffuse.x (mean)
	DenoiserF4 specularAccumMomentMean; // xyz = specularAccum RGB, w = momentsSpec.x (mean)
	float momentsDiffuseMean2;			// momentsDiffuse.y (E[L^2])
	float momentsSpecMean2;				// momentsSpec.y (E[L^2])
	uint16_t historyLengthDiffuseQ4;	// Q12.4 diffuse accumulated frame length
	uint16_t historyLengthSpecQ4;		// Q12.4 specular accumulated frame length
	uint32_t flags;						// DenoiserHistoryFlags bitmask
};
static_assert( sizeof( DenoiserHistoryPixel ) == 48, "DenoiserHistoryPixel must be exactly 48 bytes" );

// Per-dispatch uniforms carrying all camera matrices and JSON-configured policy parameters
// (224 bytes, 16-byte aligned, zero implicit padding).
struct DenoiserUniforms {
	DenoiserF4x4 prevViewProj;		 // Previous-frame clip-from-world matrix (64 B)
	DenoiserF4x4 currInvViewProj;	 // Current-frame world-from-clip inverse matrix (64 B)
	DenoiserF4 cameraPosAndParallax; // xyz = curr camera pos (m), w = specularParallaxHitDistFactor
	DenoiserF4 prevCameraPosAndGamma; // xyz = prev camera pos (m), w = varianceClampGamma
	uint32_t width;
	uint32_t height;
	uint32_t maxAccumFramesDiffuse;
	uint32_t maxAccumFramesSpecular;
	float phiLuminance;
	float phiNormal;
	float phiDepth;
	float fireflyLumaClamp;
	uint32_t atrousStepSize;
	uint32_t atrousPassIndex;
	uint32_t frameIndex;
	uint32_t flags;
	float neuralBlendWeight;
	float disocclusionNormalCos;
	float disocclusionDepthRel;
	float neuralResidualMax;
};
static_assert( sizeof( DenoiserUniforms ) == 224, "DenoiserUniforms must be exactly 224 bytes" );

// Aggregate denoising quality & telemetry summary (32 bytes).
struct DenoiserQualityMetrics {
	float rawRmse;
	float denoisedRmse;
	float snrGainDb;
	float edgePreservationScore;
	uint32_t fireflyRejectedCount;
	uint32_t disocclusionCount;
	uint32_t nanInfCount;
	uint32_t flags;
};
static_assert( sizeof( DenoiserQualityMetrics ) == 32, "DenoiserQualityMetrics must be exactly 32 bytes" );

// GPU atomic-compatible per-frame pass counters (16 bytes).
struct DenoiserPassCounters {
	uint32_t fireflyRejectedCount;
	uint32_t disocclusionCount;
	uint32_t nanInfCount;
	uint32_t validPixelCount;
};
static_assert( sizeof( DenoiserPassCounters ) == 16, "DenoiserPassCounters must be exactly 16 bytes" );

// Compact 8-feature -> 8-hidden -> 4-output Neural Ray-Reconstruction MLP weights (432 bytes).
struct DenoiserNeuralWeights {
	float w1[64]; // 8 hidden x 8 input weights (row-major: h * 8 + i)
	float b1[8];  // 8 hidden biases
	float w2[32]; // 4 output x 8 hidden weights (row-major: o * 8 + h)
	float b2[4];  // 4 output biases
};
static_assert( sizeof( DenoiserNeuralWeights ) == 432, "DenoiserNeuralWeights must be exactly 432 bytes" );

// ============================================================================
// Portable Scalar, Vector & Packing Helpers (CPU <-> Metal 3.1 Parity)
// ============================================================================

inline DenoiserF2 denoiserMakeF2( float x, float y ) {
	return DenoiserF2{ x, y };
}

inline DenoiserF3 denoiserMakeF3( float x, float y, float z ) {
	return DenoiserF3{ x, y, z };
}

inline DenoiserF4 denoiserMakeF4( float x, float y, float z, float w ) {
	return DenoiserF4{ x, y, z, w };
}

inline DenoiserF4 denoiserMakeF4From3( DenoiserF3 v, float w ) {
	return DenoiserF4{ v.x, v.y, v.z, w };
}

inline DenoiserF3 denoiserXyz( DenoiserF4 v ) {
	return DenoiserF3{ v.x, v.y, v.z };
}

inline bool denoiserIsFinite( float x ) {
#ifdef __METAL_VERSION__
	return isfinite( x );
#else
	return std::isfinite( x );
#endif
}

inline float denoiserAbs( float x ) {
#ifdef __METAL_VERSION__
	return fabs( x );
#else
	return std::fabs( x );
#endif
}

inline float denoiserMin( float a, float b ) {
	return a < b ? a : b;
}

inline float denoiserMax( float a, float b ) {
	return a > b ? a : b;
}

inline float denoiserClamp( float x, float lo, float hi ) {
	return denoiserMin( denoiserMax( x, lo ), hi );
}

inline float denoiserDiv( float a, float b ) {
	ORRA_DENOISE_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::divide( a, b );
#else
	return a / b;
#endif
}

inline float denoiserMix( float a, float b, float t ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	return a + ( b - a ) * t;
}

inline DenoiserF2 denoiserMix2( DenoiserF2 a, DenoiserF2 b, float t ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	return DenoiserF2{ a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t };
}

inline DenoiserF3 denoiserMix3( DenoiserF3 a, DenoiserF3 b, float t ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	return DenoiserF3{ a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t, a.z + ( b.z - a.z ) * t };
}

inline float denoiserSqrt( float x ) {
	const float cx = denoiserMax( x, 0.0f );
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( cx );
#else
	return std::sqrt( cx );
#endif
}

inline float denoiserFloor( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::floor( x );
#else
	return std::floor( x );
#endif
}

inline float denoiserExpNeg( float nonNegArg ) {
	if ( !denoiserIsFinite( nonNegArg ) || nonNegArg >= 60.0f ) {
		return 0.0f;
	}
	const float a = denoiserMax( nonNegArg, 0.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( -a );
#else
	return std::exp( -a );
#endif
}

inline float denoiserSafePow01( float base01, float exponent ) {
	const float b = denoiserClamp( base01, 0.0f, 1.0f );
	if ( b <= 1.0e-5f ) {
		return 0.0f;
	}
	if ( b >= 1.0f - 1.0e-6f ) {
		return 1.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::pow( b, exponent );
#else
	return std::pow( b, exponent );
#endif
}

inline float denoiserLog1pSafe( float x ) {
	const float cx = denoiserMax( x, 0.0f );
#ifdef __METAL_VERSION__
	return metal::precise::log( 1.0f + cx );
#else
	return std::log( 1.0f + cx );
#endif
}

inline float denoiserDot3( DenoiserF3 a, DenoiserF3 b ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	return ( a.x * b.x + a.y * b.y ) + a.z * b.z;
}

inline DenoiserF3 denoiserSafeNormalize3( DenoiserF3 v ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	const float lenSq = denoiserDot3( v, v );
	if ( !denoiserIsFinite( lenSq ) || lenSq <= 1.0e-12f ) {
		return DenoiserF3{ 0.0f, 0.0f, 1.0f };
	}
	const float invLen = denoiserDiv( 1.0f, denoiserSqrt( lenSq ) );
	return DenoiserF3{ v.x * invLen, v.y * invLen, v.z * invLen };
}

inline DenoiserF4 denoiserMulMat4Vec4( DenoiserF4x4 m, DenoiserF4 v ) {
	ORRA_DENOISE_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	const DenoiserF4 c0 = m[0];
	const DenoiserF4 c1 = m[1];
	const DenoiserF4 c2 = m[2];
	const DenoiserF4 c3 = m[3];
#else
	const DenoiserF4 c0 = m.columns[0];
	const DenoiserF4 c1 = m.columns[1];
	const DenoiserF4 c2 = m.columns[2];
	const DenoiserF4 c3 = m.columns[3];
#endif
	return DenoiserF4{
		( ( c0.x * v.x + c1.x * v.y ) + c2.x * v.z ) + c3.x * v.w,
		( ( c0.y * v.x + c1.y * v.y ) + c2.y * v.z ) + c3.y * v.w,
		( ( c0.z * v.x + c1.z * v.y ) + c2.z * v.z ) + c3.z * v.w,
		( ( c0.w * v.x + c1.w * v.y ) + c2.w * v.z ) + c3.w * v.w
	};
}

// Rec.709 linear luminance (strictly non-negative).
inline float denoiserLuminance( DenoiserF3 rgb ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	return denoiserMax( ( 0.2126f * rgb.x + 0.7152f * rgb.y ) + 0.0722f * rgb.z, 0.0f );
}

// Exact reversible YCoCg color transform for variance-box history clamping.
inline DenoiserF3 denoiserRgbToYCoCg( DenoiserF3 rgb ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	const float co = rgb.x - rgb.z;
	const float tmp = rgb.z + 0.5f * co;
	const float cg = rgb.y - tmp;
	const float y = tmp + 0.5f * cg;
	return DenoiserF3{ y, co, cg };
}

inline DenoiserF3 denoiserYCoCgToRgb( DenoiserF3 ycocg ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	const float tmp = ycocg.x - 0.5f * ycocg.z;
	const float g = ycocg.z + tmp;
	const float b = tmp - 0.5f * ycocg.y;
	const float r = b + ycocg.y;
	return DenoiserF3{ denoiserMax( r, 0.0f ), denoiserMax( g, 0.0f ), denoiserMax( b, 0.0f ) };
}

// Exact reversible Karis luminance compression prevents bright HDR highlights from inflating
// YCoCg variance boxes or creating dark negative-lobe ringing during Catmull-Rom reprojection.
inline DenoiserF3 denoiserKarisCompress( DenoiserF3 rgb ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	const float invW = denoiserDiv( 1.0f, 1.0f + denoiserLuminance( rgb ) );
	return DenoiserF3{ rgb.x * invW, rgb.y * invW, rgb.z * invW };
}

inline DenoiserF3 denoiserKarisDecompress( DenoiserF3 kc ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	const float r = denoiserMax( kc.x, 0.0f );
	const float g = denoiserMax( kc.y, 0.0f );
	const float b = denoiserMax( kc.z, 0.0f );
	const float denom = denoiserMax( 1.0f - denoiserLuminance( DenoiserF3{ r, g, b } ), 1.0e-4f );
	const float invD = denoiserDiv( 1.0f, denom );
	return DenoiserF3{ r * invD, g * invD, b * invD };
}

inline DenoiserF3 denoiserSanitizeRgb( DenoiserF3 rgb, ORRA_DENOISE_THREAD_REF( bool ) hadNonFinite ) {
	float r = rgb.x;
	float g = rgb.y;
	float b = rgb.z;
	if ( !denoiserIsFinite( r ) ) {
		r = 0.0f;
		hadNonFinite = true;
	}
	if ( !denoiserIsFinite( g ) ) {
		g = 0.0f;
		hadNonFinite = true;
	}
	if ( !denoiserIsFinite( b ) ) {
		b = 0.0f;
		hadNonFinite = true;
	}
	return DenoiserF3{ denoiserMax( r, 0.0f ), denoiserMax( g, 0.0f ), denoiserMax( b, 0.0f ) };
}

inline float denoiserSanitizeNonNeg( float v, ORRA_DENOISE_THREAD_REF( bool ) hadNonFinite ) {
	if ( !denoiserIsFinite( v ) ) {
		hadNonFinite = true;
		return 0.0f;
	}
	return denoiserMax( v, 0.0f );
}

inline uint16_t denoiserHistoryLenToQ4( float len ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	const float clamped = denoiserClamp( denoiserIsFinite( len ) ? len : 0.0f, 0.0f, 4095.9375f );
	const uint32_t q = uint32_t( clamped * kDenoiserHistoryQ4Scale + 0.5f );
	return uint16_t( q > 65535u ? 65535u : q );
}

inline float denoiserHistoryLenFromQ4( uint16_t q4 ) {
	return float( q4 ) * kDenoiserHistoryQ4InvScale;
}

// Bit-exact IEEE-754 FP32 -> FP16 -> FP32 quantization for CPU <-> Metal neural weight parity.
inline float denoiserQuantizeFp16( float v ) {
#ifdef __METAL_VERSION__
	return float( half( v ) );
#else
	uint32_t f = 0u;
	std::memcpy( &f, &v, sizeof( f ) );
	const uint32_t sign = ( f >> 16u ) & 0x8000u;
	const int32_t exp = int32_t( ( f >> 23u ) & 0xFFu ) - 127 + 15;
	const uint32_t mant = f & 0x007FFFFFu;
	uint16_t h = 0u;
	if ( exp <= 0 ) {
		if ( exp < -10 ) {
			h = uint16_t( sign );
		} else {
			const uint32_t shifted = mant | 0x00800000u;
			const uint32_t shift = uint32_t( 14 - exp );
			const uint32_t halfBit = 1u << ( shift - 1u );
			const uint32_t rem = shifted & ( ( 1u << shift ) - 1u );
			uint32_t rounded = shifted >> shift;
			if ( rem > halfBit || ( rem == halfBit && ( rounded & 1u ) != 0u ) ) {
				++rounded;
			}
			h = uint16_t( sign | rounded );
		}
	} else if ( exp >= 31 || ( exp == 30 && mant >= 0x007FF000u ) ) {
		h = uint16_t( sign | 0x7BFFu );
	} else {
		h = uint16_t(
			sign | ( ( uint32_t( exp ) << 10u ) + ( ( mant + 0x00000FFFu + ( ( mant >> 13u ) & 1u ) ) >> 13u ) ) );
	}
	const uint32_t hs = ( uint32_t( h ) & 0x8000u ) << 16u;
	const uint32_t he = ( uint32_t( h ) >> 10u ) & 0x1Fu;
	const uint32_t hm = uint32_t( h ) & 0x03FFu;
	uint32_t out = 0u;
	if ( he == 0u ) {
		if ( hm == 0u ) {
			out = hs;
		} else {
			const float sub = float( hm ) * ( 1.0f / 16777216.0f );
			return ( hs != 0u ) ? -sub : sub;
		}
	} else if ( he == 31u ) {
		out = hs | 0x7F800000u | ( hm << 13u );
	} else {
		out = hs | ( ( he + ( 127u - 15u ) ) << 23u ) | ( hm << 13u );
	}
	float res = 0.0f;
	std::memcpy( &res, &out, sizeof( res ) );
	return res;
#endif
}

#ifndef __METAL_VERSION__
// ============================================================================
// Calibrated Default 8->8->4 Neural Ray-Reconstruction Weights (Host Builder)
// ============================================================================

inline DenoiserNeuralWeights makeCalibratedNeuralWeights( bool quantizeFp16 ) {
	DenoiserNeuralWeights w{};

	const float initW1[64] = {
		// h0: diffuse variance + temporal youth detector
		-0.15f, 0.00f, 2.40f, 0.10f, 0.05f, 0.00f, 0.00f, 0.85f,
		// h1: specular variance + temporal youth detector
		0.00f, -0.15f, 0.10f, 2.40f, 0.35f, 0.00f, 0.00f, 0.85f,
		// h2: clean diffuse high-frequency micro-detail preserver
		0.30f, 0.00f, -1.80f, 0.00f, 0.10f, 1.50f, 0.00f, -0.60f,
		// h3: clean specular high-frequency micro-detail preserver
		0.00f, 0.35f, 0.00f, -1.80f, -0.90f, 0.00f, 1.60f, -0.60f,
		// h4: low-roughness mirror regime
		0.00f, 0.55f, 0.00f, -0.45f, -1.60f, 0.00f, 0.65f, -0.35f,
		// h5: high-roughness glossy variance regime
		0.10f, 0.15f, 0.35f, 1.60f, 1.25f, 0.00f, -0.30f, 0.45f,
		// h6: high-luminance contrast anchor
		0.85f, 0.25f, -0.90f, -0.40f, 0.00f, 0.50f, 0.30f, -0.25f,
		// h7: fresh-frame / disocclusion stabilizer
		0.00f, 0.00f, 1.20f, 1.20f, 0.20f, -0.35f, -0.35f, 1.90f
	};
	const float initB1[8] = { -0.10f, -0.10f, 0.25f, 0.30f, 0.40f, -0.20f, 0.10f, -0.15f };

	const float initW2[32] = {
		// o0: diffuse adaptive noise-suppression gate
		1.45f, 0.10f, -0.35f, 0.00f, 0.00f, 0.20f, -0.15f, 0.85f,
		// o1: specular adaptive noise-suppression gate
		0.10f, 1.45f, 0.00f, -0.35f, -0.30f, 0.65f, -0.10f, 0.85f,
		// o2: diffuse high-frequency detail recovery gate
		-0.55f, 0.00f, 1.35f, 0.00f, 0.10f, -0.20f, 0.45f, -0.60f,
		// o3: specular high-frequency detail recovery gate
		0.00f, -0.55f, 0.00f, 1.35f, 0.75f, -0.40f, 0.35f, -0.60f
	};
	const float initB2[4] = { 0.15f, 0.15f, 0.10f, 0.10f };

	for ( uint32_t i = 0u; i < 64u; ++i ) {
		w.w1[i] = quantizeFp16 ? denoiserQuantizeFp16( initW1[i] ) : initW1[i];
	}
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		w.b1[i] = quantizeFp16 ? denoiserQuantizeFp16( initB1[i] ) : initB1[i];
	}
	for ( uint32_t i = 0u; i < 32u; ++i ) {
		w.w2[i] = quantizeFp16 ? denoiserQuantizeFp16( initW2[i] ) : initW2[i];
	}
	for ( uint32_t i = 0u; i < 4u; ++i ) {
		w.b2[i] = quantizeFp16 ? denoiserQuantizeFp16( initB2[i] ) : initB2[i];
	}
	return w;
}
#endif

// ============================================================================
// Stage 1A: Hit-Distance Parallax Virtual Motion Vectors (ReBLUR Specular)
// ============================================================================

inline bool denoiserProjectWorldToUv( DenoiserF4x4 viewProj, DenoiserF3 worldPos,
									  ORRA_DENOISE_THREAD_REF( DenoiserF2 ) outUv ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	const DenoiserF4 clip = denoiserMulMat4Vec4( viewProj, denoiserMakeF4From3( worldPos, 1.0f ) );
	if ( !denoiserIsFinite( clip.x ) || !denoiserIsFinite( clip.y ) || !denoiserIsFinite( clip.z ) ||
		 !denoiserIsFinite( clip.w ) || clip.w <= 1.0e-5f ) {
		return false;
	}
	const float invW = denoiserDiv( 1.0f, clip.w );
	const float ndcX = clip.x * invW;
	const float ndcY = clip.y * invW;
	if ( !denoiserIsFinite( ndcX ) || !denoiserIsFinite( ndcY ) ) {
		return false;
	}
	outUv = DenoiserF2{ ndcX * 0.5f + 0.5f, 0.5f - ndcY * 0.5f };
	return true;
}

// Computes ReBLUR specular motion vector in UV space (prevUv - currUv):
//   P_virt = P + normalize(P - cameraPos) * (hitDist * parallaxFactor)
//   virtualMV = project(prevViewProj, P_virt) - currUv
//   specMV = lerp(virtualMV, surfaceMV, roughness^2)
inline DenoiserF2 denoiserComputeSpecularMotionUv( DenoiserF2 currUv, DenoiserF2 surfaceMvUv,
												   DenoiserF3 worldPos, float roughness, float hitDistM,
												   ORRA_DENOISE_CONST_REF( DenoiserUniforms ) u,
												   ORRA_DENOISE_THREAD_REF( bool ) outUsedVirtual ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	outUsedVirtual = false;
	const float safeSx = denoiserIsFinite( surfaceMvUv.x ) ? surfaceMvUv.x : 0.0f;
	const float safeSy = denoiserIsFinite( surfaceMvUv.y ) ? surfaceMvUv.y : 0.0f;
	const DenoiserF2 safeSurfMv = DenoiserF2{ safeSx, safeSy };

	if ( ( u.flags & kDenoiserFlagVirtualMotion ) == 0u ) {
		return safeSurfMv;
	}
	const float parallaxFactor = denoiserMax( u.cameraPosAndParallax.w, 0.0f );
	if ( !denoiserIsFinite( hitDistM ) || hitDistM <= 1.0e-4f || parallaxFactor <= 1.0e-6f ) {
		return safeSurfMv;
	}

	const DenoiserF3 camPos = denoiserXyz( u.cameraPosAndParallax );
	const DenoiserF3 rayVec = DenoiserF3{ worldPos.x - camPos.x, worldPos.y - camPos.y, worldPos.z - camPos.z };
	const float rayLenSq = denoiserDot3( rayVec, rayVec );
	if ( !denoiserIsFinite( rayLenSq ) || rayLenSq <= 1.0e-10f ) {
		return safeSurfMv;
	}
	const float invRayLen = denoiserDiv( 1.0f, denoiserSqrt( rayLenSq ) );
	const float effHitDist = hitDistM * parallaxFactor;
	const DenoiserF3 virtualWorldPos = DenoiserF3{
		worldPos.x + ( rayVec.x * invRayLen ) * effHitDist,
		worldPos.y + ( rayVec.y * invRayLen ) * effHitDist,
		worldPos.z + ( rayVec.z * invRayLen ) * effHitDist
	};

	DenoiserF2 prevVirtUv = currUv;
	if ( !denoiserProjectWorldToUv( u.prevViewProj, virtualWorldPos, prevVirtUv ) ) {
		return safeSurfMv;
	}
	const DenoiserF2 virtualMv = DenoiserF2{ prevVirtUv.x - currUv.x, prevVirtUv.y - currUv.y };
	const float r = denoiserClamp( denoiserIsFinite( roughness ) ? roughness : 1.0f, 0.0f, 1.0f );
	const float roughSq = r * r;
	outUsedVirtual = true;
	return denoiserMix2( virtualMv, safeSurfMv, roughSq );
}

// ============================================================================
// Geometry Compatibility & Edge-Stopping Weights
// ============================================================================

inline bool denoiserSurfaceValid( ORRA_DENOISE_THREAD_CREF( DenoiserGBufferSample ) g ) {
	return denoiserIsFinite( g.worldPosLinearDepth.w ) && g.worldPosLinearDepth.w > 0.0f && g.meshId != 0u;
}

inline bool denoiserSurfacesCompatible( ORRA_DENOISE_THREAD_CREF( DenoiserGBufferSample ) a,
										ORRA_DENOISE_THREAD_CREF( DenoiserGBufferSample ) b,
										float normalCosMin, float depthRelMax ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	if ( !denoiserSurfaceValid( a ) || !denoiserSurfaceValid( b ) ) {
		return false;
	}
	if ( a.meshId != b.meshId ) {
		return false;
	}
	const float da = a.worldPosLinearDepth.w;
	const float db = b.worldPosLinearDepth.w;
	const float minD = denoiserMax( denoiserMin( da, db ), 1.0e-4f );
	if ( denoiserDiv( denoiserAbs( da - db ), minD ) > depthRelMax ) {
		return false;
	}
	const DenoiserF3 na = denoiserSafeNormalize3( denoiserXyz( a.normalRoughness ) );
	const DenoiserF3 nb = denoiserSafeNormalize3( denoiserXyz( b.normalRoughness ) );
	return denoiserDot3( na, nb ) >= normalCosMin;
}

// Cross-frame temporal surface compatibility check:
// When the camera translates (e.g., advancing 1m toward a static wall so linear depth
// shifts 10m -> 9m) or prevViewProj is a perspective transform, raw camera-space depths
// differ even on the exact same static world surface! Use world-space plane distance
// |dot(P_curr - P_prev, N_curr)| <= depthRelMax * minDepth instead so camera motion
// preserves history while genuine occluders/depth-discontinuities still reset cleanly.
inline bool denoiserTemporalSurfacesCompatible( ORRA_DENOISE_THREAD_CREF( DenoiserGBufferSample ) currG,
												ORRA_DENOISE_THREAD_CREF( DenoiserGBufferSample ) prevG,
												ORRA_DENOISE_CONST_REF( DenoiserUniforms ) u ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	if ( !denoiserSurfaceValid( currG ) || !denoiserSurfaceValid( prevG ) ) {
		return false;
	}
	if ( currG.meshId != prevG.meshId ) {
		return false;
	}
	const DenoiserF3 na = denoiserSafeNormalize3( denoiserXyz( currG.normalRoughness ) );
	const DenoiserF3 nb = denoiserSafeNormalize3( denoiserXyz( prevG.normalRoughness ) );
	if ( denoiserDot3( na, nb ) < u.disocclusionNormalCos ) {
		return false;
	}

	const float da = currG.worldPosLinearDepth.w;
	const float db = prevG.worldPosLinearDepth.w;
	const float minD = denoiserMax( denoiserMin( da, db ), 1.0e-4f );
	const float depthTol = u.disocclusionDepthRel * minD;

	const DenoiserF3 currCam = denoiserXyz( u.cameraPosAndParallax );
	const DenoiserF3 prevCam = denoiserXyz( u.prevCameraPosAndGamma );
	const DenoiserF3 camDelta = DenoiserF3{ currCam.x - prevCam.x, currCam.y - prevCam.y, currCam.z - prevCam.z };
	const float camDeltaLenSq = denoiserDot3( camDelta, camDelta );
	const bool camMoved = denoiserIsFinite( camDeltaLenSq ) && ( camDeltaLenSq > 1.0e-8f );

	const DenoiserF4 c0 = denoiserMulMat4Vec4( u.prevViewProj, DenoiserF4{ 1.0f, 0.0f, 0.0f, 0.0f } );
	const DenoiserF4 c1 = denoiserMulMat4Vec4( u.prevViewProj, DenoiserF4{ 0.0f, 1.0f, 0.0f, 0.0f } );
	const DenoiserF4 c2 = denoiserMulMat4Vec4( u.prevViewProj, DenoiserF4{ 0.0f, 0.0f, 1.0f, 0.0f } );
	const bool hasPerspectivePrev =
		denoiserIsFinite( c0.w ) && denoiserIsFinite( c1.w ) && denoiserIsFinite( c2.w ) &&
		( ( denoiserAbs( c0.w ) + denoiserAbs( c1.w ) + denoiserAbs( c2.w ) ) > 1.0e-4f );

	if ( camMoved || hasPerspectivePrev ) {
		const DenoiserF3 pa = denoiserXyz( currG.worldPosLinearDepth );
		const DenoiserF3 pb = denoiserXyz( prevG.worldPosLinearDepth );
		const bool worldPosFinite = denoiserIsFinite( pa.x ) && denoiserIsFinite( pa.y ) && denoiserIsFinite( pa.z ) &&
									denoiserIsFinite( pb.x ) && denoiserIsFinite( pb.y ) && denoiserIsFinite( pb.z );
		const bool worldPosPopulated =
			worldPosFinite && ( denoiserDot3( pa, pa ) > 1.0e-8f || denoiserDot3( pb, pb ) > 1.0e-8f );
		if ( worldPosPopulated ) {
			const DenoiserF3 dp = DenoiserF3{ pa.x - pb.x, pa.y - pb.y, pa.z - pb.z };
			const float planeDist = denoiserAbs( denoiserDot3( dp, na ) );
			return planeDist <= depthTol;
		}
		if ( camMoved ) {
			const float camStep = denoiserSqrt( camDeltaLenSq );
			return denoiserAbs( da - db ) <= ( camStep + depthTol );
		}
	}

	return denoiserAbs( da - db ) <= depthTol;
}

inline float denoiserMedianUpTo8( ORRA_DENOISE_THREAD float* vals, uint32_t count ) {
	if ( count == 0u ) {
		return 0.0f;
	}
	for ( uint32_t i = 1u; i < count; ++i ) {
		const float key = vals[i];
		uint32_t j = i;
		while ( j > 0u && vals[j - 1u] > key ) {
			vals[j] = vals[j - 1u];
			--j;
		}
		vals[j] = key;
	}
	if ( ( count & 1u ) != 0u ) {
		return vals[count >> 1u];
	}
	return 0.5f * ( vals[( count >> 1u ) - 1u] + vals[count >> 1u] );
}

// ============================================================================
// Stage 1B: Temporal Reprojection, Firefly Rejection & YCoCg Variance Clamping
// ============================================================================

// Validates that the reflector surface itself was present and geometrically compatible at its
// surface-motion UV in the previous frame (prevents virtual specular MVs from pulling stale
// reflection history onto newly disoccluded surfaces).
inline bool denoiserSurfaceCompatibleAtUv( DenoiserF2 surfUv, uint32_t width, uint32_t height,
										   ORRA_DENOISE_THREAD_CREF( DenoiserGBufferSample ) currG,
										   ORRA_DENOISE_DEVICE_CPTR( DenoiserGBufferSample ) prevGbuf,
										   ORRA_DENOISE_CONST_REF( DenoiserUniforms ) u ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	if ( !denoiserIsFinite( surfUv.x ) || !denoiserIsFinite( surfUv.y ) || surfUv.x < 0.0f || surfUv.x > 1.0f ||
		 surfUv.y < 0.0f || surfUv.y > 1.0f ) {
		return false;
	}
	const float px = surfUv.x * float( width ) - 0.5f;
	const float py = surfUv.y * float( height ) - 0.5f;
	const int32_t x0 = int32_t( denoiserFloor( px ) );
	const int32_t y0 = int32_t( denoiserFloor( py ) );
	const int32_t ox[4] = { 0, 1, 0, 1 };
	const int32_t oy[4] = { 0, 0, 1, 1 };
	for ( uint32_t k = 0u; k < 4u; ++k ) {
		const int32_t tx = x0 + ox[k];
		const int32_t ty = y0 + oy[k];
		if ( tx < 0 || ty < 0 || tx >= int32_t( width ) || ty >= int32_t( height ) ) {
			continue;
		}
		const DenoiserGBufferSample pg = prevGbuf[uint32_t( ty ) * width + uint32_t( tx )];
		if ( denoiserTemporalSurfacesCompatible( currG, pg, u ) ) {
			return true;
		}
	}
	return false;
}

inline void denoiserReprojectChannelBilinear( DenoiserF2 prevUv, uint32_t width, uint32_t height,
											  ORRA_DENOISE_THREAD_CREF( DenoiserGBufferSample ) currG,
											  ORRA_DENOISE_DEVICE_CPTR( DenoiserGBufferSample ) prevGbuf,
											  ORRA_DENOISE_DEVICE_CPTR( DenoiserHistoryPixel ) prevHistory,
											  ORRA_DENOISE_CONST_REF( DenoiserUniforms ) u, bool isSpecular,
											  ORRA_DENOISE_THREAD_REF( bool ) outValid,
											  ORRA_DENOISE_THREAD_REF( DenoiserF3 ) outAccum,
											  ORRA_DENOISE_THREAD_REF( DenoiserF2 ) outMoments,
											  ORRA_DENOISE_THREAD_REF( float ) outHistLen ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	outValid = false;
	outAccum = DenoiserF3{ 0.0f, 0.0f, 0.0f };
	outMoments = DenoiserF2{ 0.0f, 0.0f };
	outHistLen = 0.0f;

	if ( !denoiserIsFinite( prevUv.x ) || !denoiserIsFinite( prevUv.y ) || prevUv.x < 0.0f || prevUv.x > 1.0f ||
		 prevUv.y < 0.0f || prevUv.y > 1.0f ) {
		return;
	}

	const float px = prevUv.x * float( width ) - 0.5f;
	const float py = prevUv.y * float( height ) - 0.5f;
	const int32_t x0 = int32_t( denoiserFloor( px ) );
	const int32_t y0 = int32_t( denoiserFloor( py ) );
	const float fx = denoiserClamp( px - float( x0 ), 0.0f, 1.0f );
	const float fy = denoiserClamp( py - float( y0 ), 0.0f, 1.0f );

	const float weights[4] = {
		( 1.0f - fx ) * ( 1.0f - fy ),
		fx * ( 1.0f - fy ),
		( 1.0f - fx ) * fy,
		fx * fy
	};
	const int32_t ox[4] = { 0, 1, 0, 1 };
	const int32_t oy[4] = { 0, 0, 1, 1 };

	float weightSum = 0.0f;
	DenoiserF3 accumKarisSum = DenoiserF3{ 0.0f, 0.0f, 0.0f };
	DenoiserF2 momSum = DenoiserF2{ 0.0f, 0.0f };
	float lenSum = 0.0f;
	uint32_t validCoreCount = 0u;
	DenoiserF3 coreKaris[4] = { DenoiserF3{ 0.0f, 0.0f, 0.0f }, DenoiserF3{ 0.0f, 0.0f, 0.0f },
								DenoiserF3{ 0.0f, 0.0f, 0.0f }, DenoiserF3{ 0.0f, 0.0f, 0.0f } };
	DenoiserF3 minCoreKaris = DenoiserF3{ 1.0e30f, 1.0e30f, 1.0e30f };
	DenoiserF3 maxCoreKaris = DenoiserF3{ 0.0f, 0.0f, 0.0f };
	float maxCoreKarisLuma = 0.0f;

	for ( uint32_t k = 0u; k < 4u; ++k ) {
		const int32_t tx = x0 + ox[k];
		const int32_t ty = y0 + oy[k];
		if ( tx < 0 || ty < 0 || tx >= int32_t( width ) || ty >= int32_t( height ) ) {
			continue;
		}
		const uint32_t tidx = uint32_t( ty ) * width + uint32_t( tx );
		const DenoiserGBufferSample pg = prevGbuf[tidx];
		if ( !denoiserTemporalSurfacesCompatible( currG, pg, u ) ) {
			continue;
		}
		const DenoiserHistoryPixel ph = prevHistory[tidx];
		if ( ( ph.flags & kDenoiserHistoryValid ) == 0u ) {
			continue;
		}
		bool tapNan = false;
		const DenoiserF3 tapRgb = denoiserSanitizeRgb(
			isSpecular ? denoiserXyz( ph.specularAccumMomentMean ) : denoiserXyz( ph.diffuseAccumMomentMean ),
			tapNan );
		const float tapM1 = denoiserSanitizeNonNeg(
			isSpecular ? ph.specularAccumMomentMean.w : ph.diffuseAccumMomentMean.w, tapNan );
		const float tapM2 =
			denoiserSanitizeNonNeg( isSpecular ? ph.momentsSpecMean2 : ph.momentsDiffuseMean2, tapNan );
		const float tapLen = denoiserHistoryLenFromQ4(
			isSpecular ? ph.historyLengthSpecQ4 : ph.historyLengthDiffuseQ4 );
		if ( tapNan ) {
			continue;
		}
		const DenoiserF3 tapKaris = denoiserKarisCompress( tapRgb );
		coreKaris[k] = tapKaris;
		minCoreKaris = DenoiserF3{ denoiserMin( minCoreKaris.x, tapKaris.x ),
								   denoiserMin( minCoreKaris.y, tapKaris.y ),
								   denoiserMin( minCoreKaris.z, tapKaris.z ) };
		maxCoreKaris = DenoiserF3{ denoiserMax( maxCoreKaris.x, tapKaris.x ),
								   denoiserMax( maxCoreKaris.y, tapKaris.y ),
								   denoiserMax( maxCoreKaris.z, tapKaris.z ) };
		maxCoreKarisLuma = denoiserMax( maxCoreKarisLuma, denoiserLuminance( tapKaris ) );
		++validCoreCount;

		const float w = weights[k];
		if ( w <= 1.0e-6f ) {
			continue;
		}
		accumKarisSum = DenoiserF3{ accumKarisSum.x + tapKaris.x * w, accumKarisSum.y + tapKaris.y * w,
									accumKarisSum.z + tapKaris.z * w };
		momSum = DenoiserF2{ momSum.x + tapM1 * w, momSum.y + tapM2 * w };
		lenSum += tapLen * w;
		weightSum += w;
	}

	if ( weightSum <= 1.0e-4f ) {
		return;
	}
	const float invW = denoiserDiv( 1.0f, weightSum );
	DenoiserF3 finalKaris = DenoiserF3{ accumKarisSum.x * invW, accumKarisSum.y * invW, accumKarisSum.z * invW };

	// Sharp anti-ringing 12-tap cross Catmull-Rom reconstruction in Karis-compressed space
	// whenever all 4 core taps are compatible and reprojection is sub-pixel (zero cost on integer static hits!).
	const bool isSubPixel =
		( denoiserMin( fx, 1.0f - fx ) >= 1.0e-3f ) || ( denoiserMin( fy, 1.0f - fy ) >= 1.0e-3f );
	if ( validCoreCount == 4u && isSubPixel ) {
		const float fx2 = fx * fx;
		const float fx3 = fx2 * fx;
		const float fy2 = fy * fy;
		const float fy3 = fy2 * fy;
		const float wx[4] = {
			-0.5f * fx3 + fx2 - 0.5f * fx,
			1.5f * fx3 - 2.5f * fx2 + 1.0f,
			-1.5f * fx3 + 2.0f * fx2 + 0.5f * fx,
			0.5f * fx3 - 0.5f * fx2
		};
		const float wy[4] = {
			-0.5f * fy3 + fy2 - 0.5f * fy,
			1.5f * fy3 - 2.5f * fy2 + 1.0f,
			-1.5f * fy3 + 2.0f * fy2 + 0.5f * fy,
			0.5f * fy3 - 0.5f * fy2
		};

		// 4 core taps (already validated in coreKaris)
		DenoiserF3 crSum = DenoiserF3{ 0.0f, 0.0f, 0.0f };
		for ( uint32_t k = 0u; k < 4u; ++k ) {
			const float wk = wx[ox[k] + 1] * wy[oy[k] + 1];
			crSum = DenoiserF3{ crSum.x + coreKaris[k].x * wk, crSum.y + coreKaris[k].y * wk,
								crSum.z + coreKaris[k].z * wk };
		}

		// 8 cross side taps (outer corners omitted matching 5-tap Jimenez Catmull-Rom support).
		const int32_t sideDx[8] = { -1, -1, 2, 2, 0, 1, 0, 1 };
		const int32_t sideDy[8] = { 0, 1, 0, 1, -1, -1, 2, 2 };
		const uint32_t fallbackCore[8] = { 0u, 2u, 1u, 3u, 0u, 1u, 2u, 3u };
		for ( uint32_t s = 0u; s < 8u; ++s ) {
			const int32_t tx = x0 + sideDx[s];
			const int32_t ty = y0 + sideDy[s];
			DenoiserF3 tapK = coreKaris[fallbackCore[s]];
			if ( tx >= 0 && ty >= 0 && tx < int32_t( width ) && ty < int32_t( height ) ) {
				const uint32_t tidx = uint32_t( ty ) * width + uint32_t( tx );
				const DenoiserGBufferSample pg = prevGbuf[tidx];
				const DenoiserHistoryPixel ph = prevHistory[tidx];
				if ( denoiserTemporalSurfacesCompatible( currG, pg, u ) &&
					 ( ph.flags & kDenoiserHistoryValid ) != 0u ) {
					bool tapNan = false;
					const DenoiserF3 tapRgb = denoiserSanitizeRgb(
						isSpecular ? denoiserXyz( ph.specularAccumMomentMean )
								   : denoiserXyz( ph.diffuseAccumMomentMean ),
						tapNan );
					if ( !tapNan ) {
						tapK = denoiserKarisCompress( tapRgb );
					}
				}
			}
			const float ws = wx[sideDx[s] + 1] * wy[sideDy[s] + 1];
			crSum = DenoiserF3{ crSum.x + tapK.x * ws, crSum.y + tapK.y * ws, crSum.z + tapK.z * ws };
		}

		const float sideX = -0.5f * fx * ( 1.0f - fx );
		const float sideY = -0.5f * fy * ( 1.0f - fy );
		const float invCrNorm = denoiserDiv( 1.0f, denoiserMax( 1.0f - sideX * sideY, 1.0e-4f ) );
		// Anti-ringing clamp against local 2x2 compatible core box, followed by uniform Karis
		// luminance cap so cross-channel combinations never approach luma >= 1.0.
		finalKaris = DenoiserF3{
			denoiserClamp( crSum.x * invCrNorm, minCoreKaris.x, maxCoreKaris.x ),
			denoiserClamp( crSum.y * invCrNorm, minCoreKaris.y, maxCoreKaris.y ),
			denoiserClamp( crSum.z * invCrNorm, minCoreKaris.z, maxCoreKaris.z )
		};
	}

	const float finalL = denoiserLuminance( finalKaris );
	const float capL = denoiserMin( maxCoreKarisLuma, 0.9995f );
	if ( finalL > capL && finalL > kDenoiserEps ) {
		const float s = denoiserDiv( capL, finalL );
		finalKaris = DenoiserF3{ finalKaris.x * s, finalKaris.y * s, finalKaris.z * s };
	}

	outValid = true;
	outAccum = denoiserKarisDecompress( finalKaris );
	outMoments = DenoiserF2{ momSum.x * invW, momSum.y * invW };
	outHistLen = lenSum * invW;
}

inline void denoiserEvalTemporalPixel( uint32_t x, uint32_t y, ORRA_DENOISE_CONST_REF( DenoiserUniforms ) u,
									   ORRA_DENOISE_DEVICE_CPTR( DenoiserGBufferSample ) currGbuf,
									   ORRA_DENOISE_DEVICE_CPTR( DenoiserGBufferSample ) prevGbuf,
									   ORRA_DENOISE_DEVICE_CPTR( DenoiserSignalSample ) currSignal,
									   ORRA_DENOISE_DEVICE_CPTR( DenoiserHistoryPixel ) prevHistory,
									   ORRA_DENOISE_THREAD_REF( DenoiserHistoryPixel ) outHistory,
									   ORRA_DENOISE_THREAD_REF( DenoiserSignalSample ) outAtrousSeed,
									   ORRA_DENOISE_THREAD_REF( uint32_t ) outFireflyCount,
									   ORRA_DENOISE_THREAD_REF( uint32_t ) outDisoccludedCount,
									   ORRA_DENOISE_THREAD_REF( uint32_t ) outNanInfCount,
									   ORRA_DENOISE_THREAD_REF( uint32_t ) outValidCount ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	outFireflyCount = 0u;
	outDisoccludedCount = 0u;
	outNanInfCount = 0u;
	outValidCount = 0u;

	const uint32_t w = u.width;
	const uint32_t h = u.height;
	const uint32_t idx = y * w + x;

	const DenoiserGBufferSample cg = currGbuf[idx];
	const DenoiserSignalSample cs = currSignal[idx];

	bool hadNan = false;
	DenoiserF3 diffCurr = denoiserSanitizeRgb( denoiserXyz( cs.diffuseRgbHitDist ), hadNan );
	DenoiserF3 specCurr = denoiserSanitizeRgb( denoiserXyz( cs.specularRgbHitDist ), hadNan );
	const float specHitDist =
		denoiserMax( denoiserSanitizeNonNeg( cs.specularRgbHitDist.w, hadNan ),
					 denoiserSanitizeNonNeg( cg.hitDistanceM, hadNan ) );
	if ( hadNan ) {
		outNanInfCount = 1u;
	}

	if ( !denoiserSurfaceValid( cg ) ) {
		const float ld = denoiserLuminance( diffCurr );
		const float ls = denoiserLuminance( specCurr );
		outHistory.diffuseAccumMomentMean = denoiserMakeF4From3( diffCurr, ld );
		outHistory.specularAccumMomentMean = denoiserMakeF4From3( specCurr, ls );
		outHistory.momentsDiffuseMean2 = ld * ld;
		outHistory.momentsSpecMean2 = ls * ls;
		outHistory.historyLengthDiffuseQ4 = denoiserHistoryLenToQ4( 1.0f );
		outHistory.historyLengthSpecQ4 = denoiserHistoryLenToQ4( 1.0f );
		outHistory.flags = kDenoiserHistoryInvalidSurface;

		outAtrousSeed.diffuseRgbHitDist = denoiserMakeF4From3( diffCurr, 0.0f );
		outAtrousSeed.specularRgbHitDist = denoiserMakeF4From3( specCurr, 0.0f );
		return;
	}

	outValidCount = 1u;
	uint32_t histFlags = kDenoiserHistoryValid;

	// 1. Gather excluding-center compatible 3x3 neighbor luminances for robust firefly rejection.
	float diffNbrLumas[8] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	float specNbrLumas[8] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	uint32_t nbrCount = 0u;

	for ( int32_t dy = -1; dy <= 1; ++dy ) {
		const int32_t ny = int32_t( y ) + dy;
		if ( ny < 0 || ny >= int32_t( h ) ) {
			continue;
		}
		for ( int32_t dx = -1; dx <= 1; ++dx ) {
			if ( dx == 0 && dy == 0 ) {
				continue;
			}
			const int32_t nx = int32_t( x ) + dx;
			if ( nx < 0 || nx >= int32_t( w ) ) {
				continue;
			}
			const uint32_t nidx = uint32_t( ny ) * w + uint32_t( nx );
			const DenoiserGBufferSample ng = currGbuf[nidx];
			if ( !denoiserSurfacesCompatible( cg, ng, u.disocclusionNormalCos, u.disocclusionDepthRel ) ) {
				continue;
			}
			bool tmpNan = false;
			const DenoiserF3 nd = denoiserSanitizeRgb( denoiserXyz( currSignal[nidx].diffuseRgbHitDist ), tmpNan );
			const DenoiserF3 ns = denoiserSanitizeRgb( denoiserXyz( currSignal[nidx].specularRgbHitDist ), tmpNan );
			diffNbrLumas[nbrCount] = denoiserLuminance( nd );
			specNbrLumas[nbrCount] = denoiserLuminance( ns );
			++nbrCount;
		}
	}

	float diffFireflyCeiling = 1.0e30f;
	float specFireflyCeiling = 1.0e30f;
	if ( ( u.flags & kDenoiserFlagFireflySuppression ) != 0u && nbrCount >= 2u ) {
		const float clampMult = denoiserMax( u.fireflyLumaClamp, 1.0f );
		const float diffMed = denoiserMedianUpTo8( diffNbrLumas, nbrCount );
		const float specMed = denoiserMedianUpTo8( specNbrLumas, nbrCount );
		diffFireflyCeiling = denoiserMax( diffMed, 0.05f ) * clampMult;
		specFireflyCeiling = denoiserMax( specMed, 0.05f ) * clampMult;

		const float diffLumaC = denoiserLuminance( diffCurr );
		if ( diffLumaC > diffFireflyCeiling && diffLumaC > kDenoiserEps ) {
			const float scale = denoiserDiv( diffFireflyCeiling, diffLumaC );
			diffCurr = DenoiserF3{ diffCurr.x * scale, diffCurr.y * scale, diffCurr.z * scale };
			histFlags |= kDenoiserHistoryFireflyDiffuse;
			outFireflyCount = 1u;
		}
		const float specLumaC = denoiserLuminance( specCurr );
		if ( specLumaC > specFireflyCeiling && specLumaC > kDenoiserEps ) {
			const float scale = denoiserDiv( specFireflyCeiling, specLumaC );
			specCurr = DenoiserF3{ specCurr.x * scale, specCurr.y * scale, specCurr.z * scale };
			histFlags |= kDenoiserHistoryFireflySpecular;
			outFireflyCount = 1u;
		}
	}

	// 2. Compute compatible 3x3 Karis-compressed YCoCg moments (mean & sigma) & spatial luminance variance.
	const DenoiserF3 diffCurrKaris = denoiserKarisCompress( diffCurr );
	const DenoiserF3 specCurrKaris = denoiserKarisCompress( specCurr );
	DenoiserF3 diffYcM1 = denoiserRgbToYCoCg( diffCurrKaris );
	DenoiserF3 diffYcM2 = DenoiserF3{ diffYcM1.x * diffYcM1.x, diffYcM1.y * diffYcM1.y, diffYcM1.z * diffYcM1.z };
	DenoiserF3 specYcM1 = denoiserRgbToYCoCg( specCurrKaris );
	DenoiserF3 specYcM2 = DenoiserF3{ specYcM1.x * specYcM1.x, specYcM1.y * specYcM1.y, specYcM1.z * specYcM1.z };
	float diffMaxKarisLuma = denoiserLuminance( diffCurrKaris );
	float specMaxKarisLuma = denoiserLuminance( specCurrKaris );
	float diffLumaM1 = denoiserLuminance( diffCurr );
	float diffLumaM2 = diffLumaM1 * diffLumaM1;
	float specLumaM1 = denoiserLuminance( specCurr );
	float specLumaM2 = specLumaM1 * specLumaM1;
	float statCount = 1.0f;

	for ( int32_t dy = -1; dy <= 1; ++dy ) {
		const int32_t ny = int32_t( y ) + dy;
		if ( ny < 0 || ny >= int32_t( h ) ) {
			continue;
		}
		for ( int32_t dx = -1; dx <= 1; ++dx ) {
			if ( dx == 0 && dy == 0 ) {
				continue;
			}
			const int32_t nx = int32_t( x ) + dx;
			if ( nx < 0 || nx >= int32_t( w ) ) {
				continue;
			}
			const uint32_t nidx = uint32_t( ny ) * w + uint32_t( nx );
			const DenoiserGBufferSample ng = currGbuf[nidx];
			if ( !denoiserSurfacesCompatible( cg, ng, u.disocclusionNormalCos, u.disocclusionDepthRel ) ) {
				continue;
			}
			bool tmpNan = false;
			DenoiserF3 nd = denoiserSanitizeRgb( denoiserXyz( currSignal[nidx].diffuseRgbHitDist ), tmpNan );
			DenoiserF3 ns = denoiserSanitizeRgb( denoiserXyz( currSignal[nidx].specularRgbHitDist ), tmpNan );
			const float ndL = denoiserLuminance( nd );
			if ( ndL > diffFireflyCeiling && ndL > kDenoiserEps ) {
				const float s = denoiserDiv( diffFireflyCeiling, ndL );
				nd = DenoiserF3{ nd.x * s, nd.y * s, nd.z * s };
			}
			const float nsL = denoiserLuminance( ns );
			if ( nsL > specFireflyCeiling && nsL > kDenoiserEps ) {
				const float s = denoiserDiv( specFireflyCeiling, nsL );
				ns = DenoiserF3{ ns.x * s, ns.y * s, ns.z * s };
			}
			const DenoiserF3 ndKaris = denoiserKarisCompress( nd );
			const DenoiserF3 nsKaris = denoiserKarisCompress( ns );
			diffMaxKarisLuma = denoiserMax( diffMaxKarisLuma, denoiserLuminance( ndKaris ) );
			specMaxKarisLuma = denoiserMax( specMaxKarisLuma, denoiserLuminance( nsKaris ) );
			const DenoiserF3 ndYc = denoiserRgbToYCoCg( ndKaris );
			const DenoiserF3 nsYc = denoiserRgbToYCoCg( nsKaris );
			diffYcM1 = DenoiserF3{ diffYcM1.x + ndYc.x, diffYcM1.y + ndYc.y, diffYcM1.z + ndYc.z };
			diffYcM2 = DenoiserF3{ diffYcM2.x + ndYc.x * ndYc.x, diffYcM2.y + ndYc.y * ndYc.y,
								   diffYcM2.z + ndYc.z * ndYc.z };
			specYcM1 = DenoiserF3{ specYcM1.x + nsYc.x, specYcM1.y + nsYc.y, specYcM1.z + nsYc.z };
			specYcM2 = DenoiserF3{ specYcM2.x + nsYc.x * nsYc.x, specYcM2.y + nsYc.y * nsYc.y,
								   specYcM2.z + nsYc.z * nsYc.z };
			const float cdl = denoiserLuminance( nd );
			const float csl = denoiserLuminance( ns );
			diffLumaM1 += cdl;
			diffLumaM2 += cdl * cdl;
			specLumaM1 += csl;
			specLumaM2 += csl * csl;
			statCount += 1.0f;
		}
	}

	const float invStat = denoiserDiv( 1.0f, statCount );
	diffYcM1 = DenoiserF3{ diffYcM1.x * invStat, diffYcM1.y * invStat, diffYcM1.z * invStat };
	diffYcM2 = DenoiserF3{ diffYcM2.x * invStat, diffYcM2.y * invStat, diffYcM2.z * invStat };
	specYcM1 = DenoiserF3{ specYcM1.x * invStat, specYcM1.y * invStat, specYcM1.z * invStat };
	specYcM2 = DenoiserF3{ specYcM2.x * invStat, specYcM2.y * invStat, specYcM2.z * invStat };

	const DenoiserF3 diffYcSig = DenoiserF3{
		denoiserSqrt( denoiserMax( diffYcM2.x - diffYcM1.x * diffYcM1.x, 0.0f ) ),
		denoiserSqrt( denoiserMax( diffYcM2.y - diffYcM1.y * diffYcM1.y, 0.0f ) ),
		denoiserSqrt( denoiserMax( diffYcM2.z - diffYcM1.z * diffYcM1.z, 0.0f ) )
	};
	const DenoiserF3 specYcSig = DenoiserF3{
		denoiserSqrt( denoiserMax( specYcM2.x - specYcM1.x * specYcM1.x, 0.0f ) ),
		denoiserSqrt( denoiserMax( specYcM2.y - specYcM1.y * specYcM1.y, 0.0f ) ),
		denoiserSqrt( denoiserMax( specYcM2.z - specYcM1.z * specYcM1.z, 0.0f ) )
	};

	diffLumaM1 *= invStat;
	diffLumaM2 *= invStat;
	specLumaM1 *= invStat;
	specLumaM2 *= invStat;
	const float spatialDiffVar = denoiserMax( diffLumaM2 - diffLumaM1 * diffLumaM1, 0.0f );
	const float spatialSpecVar = denoiserMax( specLumaM2 - specLumaM1 * specLumaM1, 0.0f );

	// 3. Reproject diffuse (surface MV) and specular (ReBLUR hit-distance parallax virtual MV).
	const DenoiserF2 currUv =
		DenoiserF2{ denoiserDiv( float( x ) + 0.5f, float( w ) ), denoiserDiv( float( y ) + 0.5f, float( h ) ) };
	const DenoiserF2 surfMv = DenoiserF2{ denoiserIsFinite( cg.motionVecXY.x ) ? cg.motionVecXY.x : 0.0f,
										  denoiserIsFinite( cg.motionVecXY.y ) ? cg.motionVecXY.y : 0.0f };
	bool usedVirtualMv = false;
	const DenoiserF2 specMv = denoiserComputeSpecularMotionUv(
		currUv, surfMv, denoiserXyz( cg.worldPosLinearDepth ), cg.normalRoughness.w, specHitDist, u, usedVirtualMv );
	if ( usedVirtualMv ) {
		histFlags |= kDenoiserHistoryVirtualMvUsed;
	}

	const bool doTemporal = ( ( u.flags & kDenoiserFlagTemporalAccum ) != 0u ) &&
							( ( u.flags & kDenoiserFlagHasHistory ) != 0u ) && ( u.frameIndex > 0u );

	const float gamma = denoiserMax( u.prevCameraPosAndGamma.w, 0.25f );
	const float currDiffLuma = denoiserLuminance( diffCurr );
	const float currSpecLuma = denoiserLuminance( specCurr );

	DenoiserF3 diffAccum = diffCurr;
	DenoiserF2 diffMom = DenoiserF2{ currDiffLuma, currDiffLuma * currDiffLuma };
	float diffHistLen = 1.0f;

	DenoiserF3 specAccum = specCurr;
	DenoiserF2 specMom = DenoiserF2{ currSpecLuma, currSpecLuma * currSpecLuma };
	float specHistLen = 1.0f;

	bool anyDisoccluded = false;

	if ( doTemporal ) {
		// Diffuse temporal accumulation
		bool prevDiffOk = false;
		DenoiserF3 prevDiffRgb = DenoiserF3{ 0.0f, 0.0f, 0.0f };
		DenoiserF2 prevDiffMom = DenoiserF2{ 0.0f, 0.0f };
		float prevDiffLen = 0.0f;
		const DenoiserF2 prevDiffUv = DenoiserF2{ currUv.x + surfMv.x, currUv.y + surfMv.y };
		denoiserReprojectChannelBilinear( prevDiffUv, w, h, cg, prevGbuf, prevHistory, u, false, prevDiffOk,
										  prevDiffRgb, prevDiffMom, prevDiffLen );
		if ( prevDiffOk ) {
			const DenoiserF3 prevYc = denoiserRgbToYCoCg( denoiserKarisCompress( prevDiffRgb ) );
			const DenoiserF3 clampedYc = DenoiserF3{
				denoiserClamp( prevYc.x, diffYcM1.x - gamma * diffYcSig.x, diffYcM1.x + gamma * diffYcSig.x ),
				denoiserClamp( prevYc.y, diffYcM1.y - gamma * diffYcSig.y, diffYcM1.y + gamma * diffYcSig.y ),
				denoiserClamp( prevYc.z, diffYcM1.z - gamma * diffYcSig.z, diffYcM1.z + gamma * diffYcSig.z )
			};
			const float clampShift = denoiserAbs( clampedYc.x - prevYc.x );
			if ( clampShift > 0.25f * denoiserMax( diffYcM1.x, prevYc.x ) + 0.05f ) {
				prevDiffLen = denoiserMin( prevDiffLen, 2.0f );
			}
			DenoiserF3 clampedKaris = denoiserYCoCgToRgb( clampedYc );
			const float clampedKarisL = denoiserLuminance( clampedKaris );
			if ( clampedKarisL > diffMaxKarisLuma && clampedKarisL > kDenoiserEps ) {
				const float ls = denoiserDiv( diffMaxKarisLuma, clampedKarisL );
				clampedKaris = DenoiserF3{ clampedKaris.x * ls, clampedKaris.y * ls, clampedKaris.z * ls };
			}
			const DenoiserF3 clampedPrevRgb = denoiserKarisDecompress( clampedKaris );
			const float maxD = float( u.maxAccumFramesDiffuse > 0u ? u.maxAccumFramesDiffuse : 1u );
			diffHistLen = denoiserMin( prevDiffLen + 1.0f, maxD );
			const float alphaD = denoiserMax( denoiserDiv( 1.0f, diffHistLen ), denoiserDiv( 1.0f, maxD ) );
			diffAccum = denoiserMix3( clampedPrevRgb, diffCurr, alphaD );
			diffMom = DenoiserF2{ denoiserMix( prevDiffMom.x, currDiffLuma, alphaD ),
								  denoiserMix( prevDiffMom.y, currDiffLuma * currDiffLuma, alphaD ) };
		} else {
			anyDisoccluded = true;
		}

		// Specular temporal accumulation (validating reflector surface continuity at surface-motion UV
		// before accepting virtual parallax specular history!)
		bool prevSpecOk = false;
		DenoiserF3 prevSpecRgb = DenoiserF3{ 0.0f, 0.0f, 0.0f };
		DenoiserF2 prevSpecMom = DenoiserF2{ 0.0f, 0.0f };
		float prevSpecLen = 0.0f;
		const bool reflectorSurfaceValid =
			prevDiffOk || denoiserSurfaceCompatibleAtUv( prevDiffUv, w, h, cg, prevGbuf, u );
		if ( reflectorSurfaceValid ) {
			const DenoiserF2 prevSpecUv = DenoiserF2{ currUv.x + specMv.x, currUv.y + specMv.y };
			denoiserReprojectChannelBilinear( prevSpecUv, w, h, cg, prevGbuf, prevHistory, u, true, prevSpecOk,
											  prevSpecRgb, prevSpecMom, prevSpecLen );
		}
		if ( prevSpecOk ) {
			const DenoiserF3 prevYc = denoiserRgbToYCoCg( denoiserKarisCompress( prevSpecRgb ) );
			const DenoiserF3 clampedYc = DenoiserF3{
				denoiserClamp( prevYc.x, specYcM1.x - gamma * specYcSig.x, specYcM1.x + gamma * specYcSig.x ),
				denoiserClamp( prevYc.y, specYcM1.y - gamma * specYcSig.y, specYcM1.y + gamma * specYcSig.y ),
				denoiserClamp( prevYc.z, specYcM1.z - gamma * specYcSig.z, specYcM1.z + gamma * specYcSig.z )
			};
			const float clampShift = denoiserAbs( clampedYc.x - prevYc.x );
			if ( clampShift > 0.25f * denoiserMax( specYcM1.x, prevYc.x ) + 0.05f ) {
				prevSpecLen = denoiserMin( prevSpecLen, 2.0f );
			}
			DenoiserF3 clampedKaris = denoiserYCoCgToRgb( clampedYc );
			const float clampedKarisL = denoiserLuminance( clampedKaris );
			if ( clampedKarisL > specMaxKarisLuma && clampedKarisL > kDenoiserEps ) {
				const float ls = denoiserDiv( specMaxKarisLuma, clampedKarisL );
				clampedKaris = DenoiserF3{ clampedKaris.x * ls, clampedKaris.y * ls, clampedKaris.z * ls };
			}
			const DenoiserF3 clampedPrevRgb = denoiserKarisDecompress( clampedKaris );
			const float maxS = float( u.maxAccumFramesSpecular > 0u ? u.maxAccumFramesSpecular : 1u );
			specHistLen = denoiserMin( prevSpecLen + 1.0f, maxS );
			const float alphaS = denoiserMax( denoiserDiv( 1.0f, specHistLen ), denoiserDiv( 1.0f, maxS ) );
			specAccum = denoiserMix3( clampedPrevRgb, specCurr, alphaS );
			specMom = DenoiserF2{ denoiserMix( prevSpecMom.x, currSpecLuma, alphaS ),
								  denoiserMix( prevSpecMom.y, currSpecLuma * currSpecLuma, alphaS ) };
		} else {
			anyDisoccluded = true;
		}
	}

	if ( anyDisoccluded ) {
		histFlags |= kDenoiserHistoryDisoccluded;
		outDisoccludedCount = 1u;
	}

	const float tempDiffVar = denoiserMax( diffMom.y - diffMom.x * diffMom.x, 0.0f );
	const float tempSpecVar = denoiserMax( specMom.y - specMom.x * specMom.x, 0.0f );
	// SVGF cold-start variance fallback: use 3x3 spatial variance while historyLength < 4.
	const float effDiffVar = ( diffHistLen < 4.0f ) ? denoiserMax( tempDiffVar, spatialDiffVar ) : tempDiffVar;
	const float effSpecVar = ( specHistLen < 4.0f ) ? denoiserMax( tempSpecVar, spatialSpecVar ) : tempSpecVar;

	outHistory.diffuseAccumMomentMean = denoiserMakeF4From3( diffAccum, diffMom.x );
	outHistory.specularAccumMomentMean = denoiserMakeF4From3( specAccum, specMom.x );
	outHistory.momentsDiffuseMean2 = diffMom.y;
	outHistory.momentsSpecMean2 = specMom.y;
	outHistory.historyLengthDiffuseQ4 = denoiserHistoryLenToQ4( diffHistLen );
	outHistory.historyLengthSpecQ4 = denoiserHistoryLenToQ4( specHistLen );
	outHistory.flags = histFlags;

	outAtrousSeed.diffuseRgbHitDist = denoiserMakeF4From3( diffAccum, effDiffVar );
	outAtrousSeed.specularRgbHitDist = denoiserMakeF4From3( specAccum, effSpecVar );
}

// ============================================================================
// Stage 2: Variance-Guided 5x5 A-Trous Edge-Stopping Wavelet Filter
// ============================================================================

inline DenoiserSignalSample denoiserEvalAtrousStepPixel( uint32_t x, uint32_t y,
														 ORRA_DENOISE_CONST_REF( DenoiserUniforms ) u,
														 ORRA_DENOISE_DEVICE_CPTR( DenoiserGBufferSample ) gbuf,
														 ORRA_DENOISE_DEVICE_CPTR( DenoiserSignalSample ) src ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	const uint32_t w = u.width;
	const uint32_t h = u.height;
	const uint32_t idx = y * w + x;

	const DenoiserGBufferSample cg = gbuf[idx];
	const DenoiserSignalSample cs = src[idx];
	if ( !denoiserSurfaceValid( cg ) || ( u.flags & kDenoiserFlagAtrousSpatial ) == 0u ) {
		return cs;
	}

	const DenoiserF3 cNormal = denoiserSafeNormalize3( denoiserXyz( cg.normalRoughness ) );
	const float cDepth = cg.worldPosLinearDepth.w;
	const DenoiserF3 cDiff = denoiserXyz( cs.diffuseRgbHitDist );
	const DenoiserF3 cSpec = denoiserXyz( cs.specularRgbHitDist );
	const float cDiffLuma = denoiserLuminance( cDiff );
	const float cSpecLuma = denoiserLuminance( cSpec );
	const float phiDepth = denoiserMax( u.phiDepth, 1.0e-5f );
	const float phiNormal = denoiserMax( u.phiNormal, 0.5f );
	const float phiLuma = denoiserMax( u.phiLuminance, 1.0e-3f );

	// 3x3 Gaussian variance pre-filter over geometrically compatible neighbors (SVGF Sec. 4.3).
	const float gKernel[3] = { 0.25f, 0.5f, 0.25f };
	float diffVarSum = 0.0f;
	float specVarSum = 0.0f;
	float varWSum = 0.0f;
	for ( int32_t dy = -1; dy <= 1; ++dy ) {
		const int32_t ny = int32_t( y ) + dy;
		if ( ny < 0 || ny >= int32_t( h ) ) {
			continue;
		}
		for ( int32_t dx = -1; dx <= 1; ++dx ) {
			const int32_t nx = int32_t( x ) + dx;
			if ( nx < 0 || nx >= int32_t( w ) ) {
				continue;
			}
			const uint32_t nidx = uint32_t( ny ) * w + uint32_t( nx );
			const DenoiserGBufferSample ng = gbuf[nidx];
			if ( !denoiserSurfaceValid( ng ) || ng.meshId != cg.meshId ) {
				continue;
			}
			const float nDepth = ng.worldPosLinearDepth.w;
			const float minD = denoiserMax( denoiserMin( cDepth, nDepth ), 1.0e-4f );
			const float wD = denoiserExpNeg( denoiserDiv( denoiserDiv( denoiserAbs( nDepth - cDepth ), minD ), phiDepth ) );
			if ( wD <= 1.0e-5f ) {
				continue;
			}
			const DenoiserF3 nNormal = denoiserSafeNormalize3( denoiserXyz( ng.normalRoughness ) );
			const float wN = denoiserSafePow01( denoiserDot3( cNormal, nNormal ), phiNormal );
			if ( wN <= 1.0e-5f ) {
				continue;
			}
			const float gw = gKernel[dy + 1] * gKernel[dx + 1] * wD * wN;
			diffVarSum += denoiserMax( src[nidx].diffuseRgbHitDist.w, 0.0f ) * gw;
			specVarSum += denoiserMax( src[nidx].specularRgbHitDist.w, 0.0f ) * gw;
			varWSum += gw;
		}
	}
	const float filtDiffVar = ( varWSum > kDenoiserEps ) ? denoiserDiv( diffVarSum, varWSum )
														 : denoiserMax( cs.diffuseRgbHitDist.w, 0.0f );
	const float filtSpecVar = ( varWSum > kDenoiserEps ) ? denoiserDiv( specVarSum, varWSum )
														 : denoiserMax( cs.specularRgbHitDist.w, 0.0f );
	const float sigmaDiff = denoiserSqrt( filtDiffVar );
	const float sigmaSpec = denoiserSqrt( filtSpecVar );

	// 5x5 B3-spline wavelet weights [1/16, 1/4, 3/8, 1/4, 1/16].
	const float b3[5] = { 0.0625f, 0.25f, 0.375f, 0.25f, 0.0625f };
	const int32_t step = int32_t( u.atrousStepSize > 0u ? u.atrousStepSize : 1u );

	const float centerW = b3[2] * b3[2];
	DenoiserF3 diffSum = DenoiserF3{ cDiff.x * centerW, cDiff.y * centerW, cDiff.z * centerW };
	DenoiserF3 specSum = DenoiserF3{ cSpec.x * centerW, cSpec.y * centerW, cSpec.z * centerW };
	float diffVarAccum = centerW * centerW * denoiserMax( cs.diffuseRgbHitDist.w, 0.0f );
	float specVarAccum = centerW * centerW * denoiserMax( cs.specularRgbHitDist.w, 0.0f );
	float wDiffSum = centerW;
	float wSpecSum = centerW;

	const float denomDiffLuma = phiLuma * sigmaDiff + 1.0e-4f;
	const float denomSpecLuma = phiLuma * sigmaSpec + 1.0e-4f;

	for ( int32_t ky = -2; ky <= 2; ++ky ) {
		const int32_t ny = int32_t( y ) + ky * step;
		if ( ny < 0 || ny >= int32_t( h ) ) {
			continue;
		}
		const float wy = b3[ky + 2];
		for ( int32_t kx = -2; kx <= 2; ++kx ) {
			if ( kx == 0 && ky == 0 ) {
				continue;
			}
			const int32_t nx = int32_t( x ) + kx * step;
			if ( nx < 0 || nx >= int32_t( w ) ) {
				continue;
			}
			const uint32_t nidx = uint32_t( ny ) * w + uint32_t( nx );
			const DenoiserGBufferSample ng = gbuf[nidx];
			if ( !denoiserSurfaceValid( ng ) || ng.meshId != cg.meshId ) {
				continue;
			}
			const float nDepth = ng.worldPosLinearDepth.w;
			const float minD = denoiserMax( denoiserMin( cDepth, nDepth ), 1.0e-4f );
			const float relD = denoiserDiv( denoiserAbs( nDepth - cDepth ), minD );
			const float wDepth = denoiserExpNeg( denoiserDiv( relD, phiDepth ) );
			if ( wDepth <= 1.0e-6f ) {
				continue;
			}

			const DenoiserF3 nNormal = denoiserSafeNormalize3( denoiserXyz( ng.normalRoughness ) );
			const float wNormal = denoiserSafePow01( denoiserDot3( cNormal, nNormal ), phiNormal );
			if ( wNormal <= 1.0e-6f ) {
				continue;
			}

			const float wGeom = wy * b3[kx + 2] * wDepth * wNormal;
			const DenoiserSignalSample ns = src[nidx];
			const DenoiserF3 nDiff = denoiserXyz( ns.diffuseRgbHitDist );
			const DenoiserF3 nSpec = denoiserXyz( ns.specularRgbHitDist );

			const float wLumaD =
				denoiserExpNeg( denoiserDiv( denoiserAbs( cDiffLuma - denoiserLuminance( nDiff ) ), denomDiffLuma ) );
			const float wLumaS =
				denoiserExpNeg( denoiserDiv( denoiserAbs( cSpecLuma - denoiserLuminance( nSpec ) ), denomSpecLuma ) );

			const float wd = wGeom * wLumaD;
			const float ws = wGeom * wLumaS;

			diffSum = DenoiserF3{ diffSum.x + nDiff.x * wd, diffSum.y + nDiff.y * wd, diffSum.z + nDiff.z * wd };
			specSum = DenoiserF3{ specSum.x + nSpec.x * ws, specSum.y + nSpec.y * ws, specSum.z + nSpec.z * ws };
			diffVarAccum += wd * wd * denoiserMax( ns.diffuseRgbHitDist.w, 0.0f );
			specVarAccum += ws * ws * denoiserMax( ns.specularRgbHitDist.w, 0.0f );
			wDiffSum += wd;
			wSpecSum += ws;
		}
	}

	const float invWD = denoiserDiv( 1.0f, denoiserMax( wDiffSum, kDenoiserEps ) );
	const float invWS = denoiserDiv( 1.0f, denoiserMax( wSpecSum, kDenoiserEps ) );

	DenoiserSignalSample out{};
	out.diffuseRgbHitDist =
		DenoiserF4{ diffSum.x * invWD, diffSum.y * invWD, diffSum.z * invWD, diffVarAccum * invWD * invWD };
	out.specularRgbHitDist =
		DenoiserF4{ specSum.x * invWS, specSum.y * invWS, specSum.z * invWS, specVarAccum * invWS * invWS };
	return out;
}

// ============================================================================
// Stage 3: Compact 8 -> 8 -> 4 Neural Ray-Reconstruction Residual Refiner
// ============================================================================

inline float denoiserSoftsign( float x ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	return denoiserDiv( x, 1.0f + denoiserAbs( x ) );
}

inline DenoiserSignalSample
denoiserEvalNeuralReconstructPixel( uint32_t x, uint32_t y, ORRA_DENOISE_CONST_REF( DenoiserUniforms ) u,
									ORRA_DENOISE_CONST_REF( DenoiserNeuralWeights ) weights,
									ORRA_DENOISE_DEVICE_CPTR( DenoiserGBufferSample ) gbuf,
									ORRA_DENOISE_DEVICE_CPTR( DenoiserHistoryPixel ) history,
									ORRA_DENOISE_DEVICE_CPTR( DenoiserSignalSample ) atrousIn,
									ORRA_DENOISE_DEVICE_CPTR( DenoiserSignalSample ) rawSignal ) {
	ORRA_DENOISE_NO_FP_CONTRACT
	const uint32_t w = u.width;
	const uint32_t h = u.height;
	const uint32_t idx = y * w + x;

	const DenoiserGBufferSample cg = gbuf[idx];
	const DenoiserSignalSample as = atrousIn[idx];
	const DenoiserSignalSample rs = rawSignal[idx];

	bool tmpNan = false;
	const DenoiserF3 filtDiff = denoiserSanitizeRgb( denoiserXyz( as.diffuseRgbHitDist ), tmpNan );
	const DenoiserF3 filtSpec = denoiserSanitizeRgb( denoiserXyz( as.specularRgbHitDist ), tmpNan );
	const float diffHitDist = denoiserSanitizeNonNeg( rs.diffuseRgbHitDist.w, tmpNan );
	const float specHitDist =
		denoiserMax( denoiserSanitizeNonNeg( rs.specularRgbHitDist.w, tmpNan ),
					 denoiserSanitizeNonNeg( cg.hitDistanceM, tmpNan ) );

	const float blendW = denoiserClamp( u.neuralBlendWeight, 0.0f, 1.0f );
	if ( !denoiserSurfaceValid( cg ) || ( u.flags & kDenoiserFlagNeuralReconstruct ) == 0u || blendW <= 1.0e-6f ) {
		DenoiserSignalSample passthrough{};
		passthrough.diffuseRgbHitDist = denoiserMakeF4From3( filtDiff, diffHitDist );
		passthrough.specularRgbHitDist = denoiserMakeF4From3( filtSpec, specHitDist );
		return passthrough;
	}

	const DenoiserHistoryPixel ch = history[idx];
	const DenoiserF3 rawDiff = denoiserSanitizeRgb( denoiserXyz( ch.diffuseAccumMomentMean ), tmpNan );
	const DenoiserF3 rawSpec = denoiserSanitizeRgb( denoiserXyz( ch.specularAccumMomentMean ), tmpNan );
	const float diffVar = denoiserSanitizeNonNeg( as.diffuseRgbHitDist.w, tmpNan );
	const float specVar = denoiserSanitizeNonNeg( as.specularRgbHitDist.w, tmpNan );

	// Strictly edge-stopped 3x3 compatible local guide (0% bleed across mesh/depth/normal/luma edges).
	const DenoiserF3 cNormal = denoiserSafeNormalize3( denoiserXyz( cg.normalRoughness ) );
	const float cDepth = cg.worldPosLinearDepth.w;
	const float phiDepth = denoiserMax( u.phiDepth, 1.0e-5f );
	const float phiNormal = denoiserMax( u.phiNormal, 0.5f );
	const float phiLuma = denoiserMax( u.phiLuminance, 1.0e-3f );
	const float cFiltDiffLuma = denoiserLuminance( filtDiff );
	const float cFiltSpecLuma = denoiserLuminance( filtSpec );
	const float denomGuideDiff = phiLuma * denoiserSqrt( diffVar ) + 1.0e-4f;
	const float denomGuideSpec = phiLuma * denoiserSqrt( specVar ) + 1.0e-4f;

	DenoiserF3 guideDiffSum = filtDiff;
	DenoiserF3 guideSpecSum = filtSpec;
	float guideDiffWSum = 1.0f;
	float guideSpecWSum = 1.0f;

	for ( int32_t dy = -1; dy <= 1; ++dy ) {
		const int32_t ny = int32_t( y ) + dy;
		if ( ny < 0 || ny >= int32_t( h ) ) {
			continue;
		}
		for ( int32_t dx = -1; dx <= 1; ++dx ) {
			if ( dx == 0 && dy == 0 ) {
				continue;
			}
			const int32_t nx = int32_t( x ) + dx;
			if ( nx < 0 || nx >= int32_t( w ) ) {
				continue;
			}
			const uint32_t nidx = uint32_t( ny ) * w + uint32_t( nx );
			const DenoiserGBufferSample ng = gbuf[nidx];
			if ( !denoiserSurfaceValid( ng ) || ng.meshId != cg.meshId ) {
				continue;
			}
			const float nDepth = ng.worldPosLinearDepth.w;
			const float minD = denoiserMax( denoiserMin( cDepth, nDepth ), 1.0e-4f );
			const float wD = denoiserExpNeg( denoiserDiv( denoiserDiv( denoiserAbs( nDepth - cDepth ), minD ), phiDepth ) );
			if ( wD <= 1.0e-5f ) {
				continue;
			}
			const DenoiserF3 nNormal = denoiserSafeNormalize3( denoiserXyz( ng.normalRoughness ) );
			const float wN = denoiserSafePow01( denoiserDot3( cNormal, nNormal ), phiNormal );
			if ( wN <= 1.0e-5f ) {
				continue;
			}
			const float gwBase = ( ( dx == 0 || dy == 0 ) ? 0.5f : 0.25f ) * wD * wN;
			const DenoiserF3 nd = denoiserSanitizeRgb( denoiserXyz( atrousIn[nidx].diffuseRgbHitDist ), tmpNan );
			const DenoiserF3 ns = denoiserSanitizeRgb( denoiserXyz( atrousIn[nidx].specularRgbHitDist ), tmpNan );
			const float wLd =
				denoiserExpNeg( denoiserDiv( denoiserAbs( cFiltDiffLuma - denoiserLuminance( nd ) ), denomGuideDiff ) );
			const float wLs =
				denoiserExpNeg( denoiserDiv( denoiserAbs( cFiltSpecLuma - denoiserLuminance( ns ) ), denomGuideSpec ) );
			const float gwd = gwBase * wLd;
			const float gws = gwBase * wLs;
			guideDiffSum =
				DenoiserF3{ guideDiffSum.x + nd.x * gwd, guideDiffSum.y + nd.y * gwd, guideDiffSum.z + nd.z * gwd };
			guideSpecSum =
				DenoiserF3{ guideSpecSum.x + ns.x * gws, guideSpecSum.y + ns.y * gws, guideSpecSum.z + ns.z * gws };
			guideDiffWSum += gwd;
			guideSpecWSum += gws;
		}
	}
	const float invGWD = denoiserDiv( 1.0f, guideDiffWSum );
	const float invGWS = denoiserDiv( 1.0f, guideSpecWSum );
	const DenoiserF3 guideDiff =
		DenoiserF3{ guideDiffSum.x * invGWD, guideDiffSum.y * invGWD, guideDiffSum.z * invGWD };
	const DenoiserF3 guideSpec =
		DenoiserF3{ guideSpecSum.x * invGWS, guideSpecSum.y * invGWS, guideSpecSum.z * invGWS };

	// Build 8 normalized physical input features.
	const float filtDiffL = denoiserLuminance( filtDiff );
	const float filtSpecL = denoiserLuminance( filtSpec );
	const float rawDiffL = denoiserLuminance( rawDiff );
	const float rawSpecL = denoiserLuminance( rawSpec );
	const float maxAcc = float( u.maxAccumFramesDiffuse > 0u ? u.maxAccumFramesDiffuse : 1u );
	const float histConf = denoiserDiv(
		denoiserMin( denoiserHistoryLenFromQ4( ch.historyLengthDiffuseQ4 ),
					 denoiserHistoryLenFromQ4( ch.historyLengthSpecQ4 ) ),
		maxAcc );

	float feat[8] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	feat[0] = denoiserClamp( denoiserLog1pSafe( filtDiffL ) * 0.5f, 0.0f, 4.0f );
	feat[1] = denoiserClamp( denoiserLog1pSafe( filtSpecL ) * 0.5f, 0.0f, 4.0f );
	feat[2] = denoiserClamp( denoiserDiv( denoiserSqrt( diffVar ), filtDiffL + 0.1f ), 0.0f, 4.0f ) * 0.25f;
	feat[3] = denoiserClamp( denoiserDiv( denoiserSqrt( specVar ), filtSpecL + 0.1f ), 0.0f, 4.0f ) * 0.25f;
	feat[4] = denoiserClamp( denoiserIsFinite( cg.normalRoughness.w ) ? cg.normalRoughness.w : 0.5f, 0.0f, 1.0f );
	feat[5] = denoiserClamp( denoiserDiv( rawDiffL - filtDiffL, filtDiffL + 0.1f ), -1.0f, 1.0f );
	feat[6] = denoiserClamp( denoiserDiv( rawSpecL - filtSpecL, filtSpecL + 0.1f ), -1.0f, 1.0f );
	feat[7] = denoiserClamp( 1.0f - histConf, 0.0f, 1.0f );

	// Layer 1: 8 -> 8 with bounded algebraic softsign activation (exact CPU/GPU parity).
	const bool q16 = ( u.flags & kDenoiserFlagQuantizeWeightsFp16 ) != 0u;
	float hidden[8] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	for ( uint32_t j = 0u; j < 8u; ++j ) {
		float acc = q16 ? denoiserQuantizeFp16( weights.b1[j] ) : weights.b1[j];
		const uint32_t row = j * 8u;
		for ( uint32_t i = 0u; i < 8u; ++i ) {
			const float wij = q16 ? denoiserQuantizeFp16( weights.w1[row + i] ) : weights.w1[row + i];
			acc += wij * feat[i];
		}
		hidden[j] = denoiserSoftsign( acc );
	}

	// Layer 2: 8 -> 4 residual control gates.
	float outGate[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	for ( uint32_t k = 0u; k < 4u; ++k ) {
		float acc = q16 ? denoiserQuantizeFp16( weights.b2[k] ) : weights.b2[k];
		const uint32_t row = k * 8u;
		for ( uint32_t j = 0u; j < 8u; ++j ) {
			const float wkj = q16 ? denoiserQuantizeFp16( weights.w2[row + j] ) : weights.w2[row + j];
			acc += wkj * hidden[j];
		}
		outGate[k] = denoiserSoftsign( acc );
	}

	// Variance-gated edge-stopped residual refinement + clean micro-detail recovery (zero DC bias!).
	const float resMax = denoiserMax( u.neuralResidualMax, 0.0f );
	const float diffNoiseGate = denoiserClamp( feat[2] * 2.5f, 0.0f, 1.0f );
	const float specNoiseGate = denoiserClamp( feat[3] * 2.5f, 0.0f, 1.0f );
	const float diffSmoothAlpha =
		denoiserClamp( 0.5f * ( outGate[0] + 1.0f ), 0.0f, 1.0f ) * diffNoiseGate * blendW;
	const float specSmoothAlpha =
		denoiserClamp( 0.5f * ( outGate[1] + 1.0f ), 0.0f, 1.0f ) * specNoiseGate * blendW;

	const float diffDetailAlpha =
		denoiserClamp( outGate[2], 0.0f, 1.0f ) * ( 1.0f - diffNoiseGate ) * blendW * resMax;
	const float specDetailAlpha =
		denoiserClamp( outGate[3], 0.0f, 1.0f ) * ( 1.0f - specNoiseGate ) * blendW * resMax;

	const DenoiserF3 diffBlended = denoiserMix3( filtDiff, guideDiff, diffSmoothAlpha );
	const DenoiserF3 specBlended = denoiserMix3( filtSpec, guideSpec, specSmoothAlpha );

	const DenoiserF3 diffDetailDelta = DenoiserF3{
		denoiserClamp( ( rawDiff.x - filtDiff.x ) * diffDetailAlpha, -resMax * ( filtDiff.x + 0.05f ),
					   resMax * ( filtDiff.x + 0.05f ) ),
		denoiserClamp( ( rawDiff.y - filtDiff.y ) * diffDetailAlpha, -resMax * ( filtDiff.y + 0.05f ),
					   resMax * ( filtDiff.y + 0.05f ) ),
		denoiserClamp( ( rawDiff.z - filtDiff.z ) * diffDetailAlpha, -resMax * ( filtDiff.z + 0.05f ),
					   resMax * ( filtDiff.z + 0.05f ) )
	};
	const DenoiserF3 specDetailDelta = DenoiserF3{
		denoiserClamp( ( rawSpec.x - filtSpec.x ) * specDetailAlpha, -resMax * ( filtSpec.x + 0.05f ),
					   resMax * ( filtSpec.x + 0.05f ) ),
		denoiserClamp( ( rawSpec.y - filtSpec.y ) * specDetailAlpha, -resMax * ( filtSpec.y + 0.05f ),
					   resMax * ( filtSpec.y + 0.05f ) ),
		denoiserClamp( ( rawSpec.z - filtSpec.z ) * specDetailAlpha, -resMax * ( filtSpec.z + 0.05f ),
					   resMax * ( filtSpec.z + 0.05f ) )
	};

	const DenoiserF3 finalDiff = DenoiserF3{
		denoiserMax( diffBlended.x + diffDetailDelta.x, 0.0f ),
		denoiserMax( diffBlended.y + diffDetailDelta.y, 0.0f ),
		denoiserMax( diffBlended.z + diffDetailDelta.z, 0.0f )
	};
	const DenoiserF3 finalSpec = DenoiserF3{
		denoiserMax( specBlended.x + specDetailDelta.x, 0.0f ),
		denoiserMax( specBlended.y + specDetailDelta.y, 0.0f ),
		denoiserMax( specBlended.z + specDetailDelta.z, 0.0f )
	};

	DenoiserSignalSample out{};
	out.diffuseRgbHitDist = denoiserMakeF4From3( finalDiff, diffHitDist );
	out.specularRgbHitDist = denoiserMakeF4From3( finalSpec, specHitDist );
	return out;
}

#undef ORRA_DENOISE_CONST
#undef ORRA_DENOISE_THREAD
#undef ORRA_DENOISE_CONST_REF
#undef ORRA_DENOISE_DEVICE_CPTR
#undef ORRA_DENOISE_THREAD_REF
#undef ORRA_DENOISE_THREAD_CREF
#undef ORRA_DENOISE_NO_FP_CONTRACT

} // namespace denoising
} // namespace render
} // namespace engine

#endif // ORRA_ENGINE_RENDER_DENOISING_SPATIOTEMPORAL_DENOISER_AND_RAY_RECONSTRUCTION_H
