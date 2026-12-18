#pragma once
#ifndef ORRA_RENDER_NEURAL_NEURAL_RADIANCE_CACHE_H
#define ORRA_RENDER_NEURAL_NEURAL_RADIANCE_CACHE_H

// ============================================================================
// Online-Trained Neural Radiance Cache (NRC)
// Based on Mueller et al. (SIGGRAPH 2021-2025): Real-Time Neural Radiance
// Caching for Path Tracing + Multi-Resolution Spatial Hash Encoding
//
// Architecture (fits 100% inside ~112 KiB L2/SLC-resident GPU memory!):
//   - 6-Level Multi-Resolution Spatial Hash Grid (4^3 -> 128^3, T=512, F=2)
//     Output: 12 trilinearly interpolated spatial features
//   - 20 Auxiliary Surface/Directional/Positional features (normal, view dir,
//     mirror reflection dir, roughness triplet, NdotV, macro pos encoding)
//   - 2-Hidden-Layer FP16 MLP: 32 -> 32 (LeakyReLU) -> 32 (LeakyReLU) -> 3 RGB
//   - Exact Online Every-Frame Backprop (`nrcTrainKernel`) with 32-wide
//     SIMD-group gradient reduction (`simd_sum`) + per-cell hit-normalized
//     spatial hash gradients + FP32 Adam / EMA-smoothed FP16 inference sync
//   - Optional infinite-bounce suffix tail self-bootstrapping
//
// OrraMetal coordinate conventions:
//   - Right-handed Z-up (+Z zenith, +X forward, +Y lateral), units in cm
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#endif

namespace engine {
namespace render {
namespace neural {

#ifdef __METAL_VERSION__
using NrcF2 = float2;
using NrcF3 = float3;
using NrcF4 = float4;
using NrcU4 = uint4;
#define ORRA_NRC_CONST constant
#else
using NrcF2 = simd_float2;
using NrcF3 = simd_float3;
using NrcF4 = simd_float4;
using NrcU4 = simd_uint4;
#define ORRA_NRC_CONST inline constexpr
#endif

// Fixed network dimensions (aligned to Apple GPU 32-lane SIMD & half4 registers)
ORRA_NRC_CONST uint32_t kNrcHashLevels = 6u;
ORRA_NRC_CONST uint32_t kNrcHashEntriesPerLevel = 512u;
ORRA_NRC_CONST uint32_t kNrcHashFeaturesPerEntry = 2u;
ORRA_NRC_CONST uint32_t kNrcHashTotalEntries = kNrcHashLevels * kNrcHashEntriesPerLevel; // 3,072
ORRA_NRC_CONST uint32_t kNrcHashTotalFloats =
	kNrcHashTotalEntries * kNrcHashFeaturesPerEntry; // 6,144 (12 KiB FP16)

ORRA_NRC_CONST uint32_t kNrcInputDim = 32u;	 // 12 hash + 20 surface/dir/pos
ORRA_NRC_CONST uint32_t kNrcHiddenDim = 32u; // 2 hidden layers of width 32
ORRA_NRC_CONST uint32_t kNrcOutputDim = 3u;	 // Linear HDR RGB radiance

// Packed MLP parameter layout (2,240 params total = 4,480 B FP16, 8,960 B FP32)
ORRA_NRC_CONST uint32_t kNrcW0Offset = 0u;
ORRA_NRC_CONST uint32_t kNrcW0Count = kNrcHiddenDim * kNrcInputDim; // 1024
ORRA_NRC_CONST uint32_t kNrcB0Offset = kNrcW0Offset + kNrcW0Count;
ORRA_NRC_CONST uint32_t kNrcB0Count = kNrcHiddenDim; // 32
ORRA_NRC_CONST uint32_t kNrcW1Offset = kNrcB0Offset + kNrcB0Count;
ORRA_NRC_CONST uint32_t kNrcW1Count = kNrcHiddenDim * kNrcHiddenDim; // 1024
ORRA_NRC_CONST uint32_t kNrcB1Offset = kNrcW1Offset + kNrcW1Count;
ORRA_NRC_CONST uint32_t kNrcB1Count = kNrcHiddenDim; // 32
ORRA_NRC_CONST uint32_t kNrcW2Offset = kNrcB1Offset + kNrcB1Count;
ORRA_NRC_CONST uint32_t kNrcW2Count = kNrcOutputDim * kNrcHiddenDim; // 96
ORRA_NRC_CONST uint32_t kNrcB2Offset = kNrcW2Offset + kNrcW2Count;
ORRA_NRC_CONST uint32_t kNrcB2Count = kNrcOutputDim; // 3
ORRA_NRC_CONST uint32_t kNrcMlpParamCount = 2240u;	 // 2211 active + 29 pad for 128B alignment

ORRA_NRC_CONST float kNrcPi = 3.14159265358979323846f;
ORRA_NRC_CONST float kNrcLeakySlope = 0.01f;

// Instant-NGP spatial hash primes (Mueller et al. 2022)
ORRA_NRC_CONST uint32_t kNrcPrimeX = 1u;
ORRA_NRC_CONST uint32_t kNrcPrimeY = 2654435761u;
ORRA_NRC_CONST uint32_t kNrcPrimeZ = 805459861u;

// 48-byte compact inference query (position, view dir, surface normal, roughness)
struct NrcQuery {
	NrcF4 posRough;		// xyz = world position (cm), w = perceptual roughness [0.02..1]
	NrcF4 dirNormValid; // xyz = outgoing view dir (unit), w = validity (>0 active)
	NrcF4 normalPad;	// xyz = surface normal (unit, Z-up), w = reserved
};
static_assert( sizeof( NrcQuery ) == 48, "NrcQuery must be 48 bytes" );

// 96-byte sparse online training sample (supports direct target + infinite-bounce tail bootstrap!)
struct NrcTrainSample {
	NrcF4 posRough;			 // xyz = vertex pos (cm), w = roughness
	NrcF4 dirWeight;		 // xyz = outgoing view dir (unit), w = sample loss weight (>0 active)
	NrcF4 normalPad;		 // xyz = surface normal (unit), w = hasTailBootstrap (>0.5 enabled)
	NrcF4 targetRgbPad;		 // xyz = local path-traced suffix RGB radiance, w = oct28(tailViewDir) bits
	NrcF4 tailPosRough;		 // xyz = suffix tail pos (cm) for infinite-bounce bootstrap, w = tail roughness
	NrcF4 tailThroughputDir; // xyz = path throughput RGB to tail vertex, w = oct28(tailNormal) bits
};
static_assert( sizeof( NrcTrainSample ) == 96, "NrcTrainSample must be 96 bytes" );

// GPU Uniform buffer for training, optimization, and inference passes
struct NrcUniforms {
	NrcU4 dimsAndCounts;	   // x = inferW, y = inferH, z = trainCount, w = stepIndex (1-based)
	NrcU4 hashMeta;			   // x = hashLevels, y = entriesPerLevel, z = baseRes, w = maxRes
	NrcF4 worldOriginCm;	   // xyz = world min corner (cm), w = emaAlpha
	NrcF4 worldInvSpan;		   // xyz = 1 / worldSpanCm, w = gradientClip
	NrcF4 optParams;		   // x = mlpLr, y = hashLr, z = beta1, w = beta2
	NrcF4 regParams;		   // x = adamEps, y = weightDecay, z = bootstrapFlag, w = invTrainCount
	float invOneMinusBeta1Pow; // Host-precomputed 1 / max(1 - beta1^step, 1e-6)
	float invOneMinusBeta2Pow; // Host-precomputed 1 / max(1 - beta2^step, 1e-6)
	float adamBiasPad0;
	float adamBiasPad1;
};
static_assert( sizeof( NrcUniforms ) == 112, "NrcUniforms must be 112 bytes" );

// Lightweight training diagnostics readback (16 bytes)
struct NrcTrainStats {
	float lossSum; // Accumulated MSE across batch (scaled by 1e4 in atomic uint or float)
	uint32_t sampleCount;
	uint32_t stepIndex;
	uint32_t pad0;
};
static_assert( sizeof( NrcTrainStats ) == 16, "NrcTrainStats must be 16 bytes" );

// Exact spatial hash function shared by CPU reference and Metal GPU kernels
inline uint32_t nrcSpatialHash( uint32_t ix, uint32_t iy, uint32_t iz, uint32_t level, uint32_t entriesMask ) {
	const uint32_t h = ( ix * kNrcPrimeX ) ^ ( iy * kNrcPrimeY ) ^ ( iz * kNrcPrimeZ ) ^ ( level * 19349663u );
	return h & entriesMask;
}

// Compute geometric grid resolution for level l in [0, L-1]
inline float nrcLevelResolution( uint32_t level, uint32_t numLevels, uint32_t baseRes, uint32_t maxRes ) {
	if ( numLevels <= 1u ) {
		return float( baseRes );
	}
	const float ratio = float( maxRes ) / float( baseRes );
	const float t = float( level ) / float( numLevels - 1u );
#ifdef __METAL_VERSION__
	return float( baseRes ) * pow( ratio, t );
#else
	return float( baseRes ) * std::pow( ratio, t );
#endif
}

// Safe 28-bit octahedron unit-vector packer (14 bits/axis, ~0.01 deg accuracy).
// Top nibble 0x4 guarantees exponent bits [30..23] in [128..159], so bitcasting to float
// NEVER produces NaN, Inf, subnormal, or negative-zero bit patterns on CPU or GPU!
inline uint32_t nrcPackOct28( NrcF3 n ) {
#ifdef __METAL_VERSION__
	const float l1 = fabs( n.x ) + fabs( n.y ) + fabs( n.z );
	float2 p = ( l1 > 1e-8f ) ? ( float2( n.x, n.y ) / l1 ) : float2( 0.0f, 0.0f );
	if ( n.z < 0.0f ) {
		const float ox = ( 1.0f - fabs( p.y ) ) * ( p.x >= 0.0f ? 1.0f : -1.0f );
		const float oy = ( 1.0f - fabs( p.x ) ) * ( p.y >= 0.0f ? 1.0f : -1.0f );
		p = float2( ox, oy );
	}
	const float2 u = clamp( p * 0.5f + 0.5f, float2( 0.0f ), float2( 1.0f ) );
	const uint32_t qx = uint32_t( round( u.x * 16383.0f ) ) & 0x3FFFu;
	const uint32_t qy = uint32_t( round( u.y * 16383.0f ) ) & 0x3FFFu;
#else
	const float l1 = std::fabs( n.x ) + std::fabs( n.y ) + std::fabs( n.z );
	float px = ( l1 > 1e-8f ) ? ( n.x / l1 ) : 0.0f;
	float py = ( l1 > 1e-8f ) ? ( n.y / l1 ) : 0.0f;
	if ( n.z < 0.0f ) {
		const float ox = ( 1.0f - std::fabs( py ) ) * ( px >= 0.0f ? 1.0f : -1.0f );
		const float oy = ( 1.0f - std::fabs( px ) ) * ( py >= 0.0f ? 1.0f : -1.0f );
		px = ox;
		py = oy;
	}
	const float ux = std::clamp( px * 0.5f + 0.5f, 0.0f, 1.0f );
	const float uy = std::clamp( py * 0.5f + 0.5f, 0.0f, 1.0f );
	const uint32_t qx = static_cast<uint32_t>( std::round( ux * 16383.0f ) ) & 0x3FFFu;
	const uint32_t qy = static_cast<uint32_t>( std::round( uy * 16383.0f ) ) & 0x3FFFu;
#endif
	return 0x40000000u | ( qy << 14u ) | qx;
}

inline NrcF3 nrcUnpackOct28( uint32_t bits ) {
	const float ux = float( bits & 0x3FFFu ) * ( 1.0f / 16383.0f );
	const float uy = float( ( bits >> 14u ) & 0x3FFFu ) * ( 1.0f / 16383.0f );
	float px = ux * 2.0f - 1.0f;
	float py = uy * 2.0f - 1.0f;
#ifdef __METAL_VERSION__
	const float pz = 1.0f - fabs( px ) - fabs( py );
	if ( pz < 0.0f ) {
		const float ox = ( 1.0f - fabs( py ) ) * ( px >= 0.0f ? 1.0f : -1.0f );
		const float oy = ( 1.0f - fabs( px ) ) * ( py >= 0.0f ? 1.0f : -1.0f );
		px = ox;
		py = oy;
	}
	return normalize( float3( px, py, pz ) );
#else
	const float pz = 1.0f - std::fabs( px ) - std::fabs( py );
	if ( pz < 0.0f ) {
		const float ox = ( 1.0f - std::fabs( py ) ) * ( px >= 0.0f ? 1.0f : -1.0f );
		const float oy = ( 1.0f - std::fabs( px ) ) * ( py >= 0.0f ? 1.0f : -1.0f );
		px = ox;
		py = oy;
	}
	const float len = std::sqrt( px * px + py * py + pz * pz );
	const float inv = ( len > 1e-8f ) ? ( 1.0f / len ) : 1.0f;
	return simd_make_float3( px * inv, py * inv, pz * inv );
#endif
}

inline uint16_t nrcFloatToHalfBits( float v ) {
#ifdef __METAL_VERSION__
	return as_type<uint16_t>( half( v ) );
#else
	uint32_t f = 0u;
	std::memcpy( &f, &v, sizeof( f ) );
	const uint32_t sign = ( f >> 16u ) & 0x8000u;
	const int32_t exp = int32_t( ( f >> 23u ) & 0xFFu ) - 127 + 15;
	const uint32_t mant = f & 0x007FFFFFu;
	if ( exp <= 0 ) {
		if ( exp < -10 ) {
			return uint16_t( sign );
		}
		const uint32_t shifted = mant | 0x00800000u;
		const uint32_t shift = uint32_t( 14 - exp );
		const uint32_t halfBit = 1u << ( shift - 1u );
		const uint32_t rem = shifted & ( ( 1u << shift ) - 1u );
		uint32_t rounded = shifted >> shift;
		if ( rem > halfBit || ( rem == halfBit && ( rounded & 1u ) != 0u ) ) {
			++rounded;
		}
		return uint16_t( sign | rounded );
	}
	if ( exp >= 31 || ( exp == 30 && mant >= 0x007FF000u ) ) {
		return uint16_t( sign | 0x7BFFu );
	}
	return uint16_t(
		sign | ( ( uint32_t( exp ) << 10u ) + ( ( mant + 0x00000FFFu + ( ( mant >> 13u ) & 1u ) ) >> 13u ) ) );
#endif
}

inline float nrcHalfBitsToFloat( uint16_t h ) {
#ifdef __METAL_VERSION__
	return float( as_type<half>( h ) );
#else
	const uint32_t sign = uint32_t( h & 0x8000u ) << 16u;
	const uint32_t exp = ( h >> 10u ) & 0x1Fu;
	const uint32_t mant = h & 0x03FFu;
	uint32_t f = 0u;
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			f = sign;
		} else {
			int32_t e = -14;
			uint32_t m = mant;
			while ( ( m & 0x0400u ) == 0u ) {
				m <<= 1u;
				--e;
			}
			m &= 0x03FFu;
			f = sign | ( uint32_t( e + 127 ) << 23u ) | ( m << 13u );
		}
	} else if ( exp == 31u ) {
		f = sign | 0x7F800000u | ( mant << 13u );
	} else {
		f = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.0f;
	std::memcpy( &out, &f, sizeof( out ) );
	return out;
#endif
}

} // namespace neural
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_NEURAL_NEURAL_RADIANCE_CACHE_H
