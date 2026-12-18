#pragma once
#ifndef ORRA_RENDER_NEURAL_NEURAL_TEXTURE_COMPRESSION_H
#define ORRA_RENDER_NEURAL_NEURAL_TEXTURE_COMPRESSION_H

// ============================================================================
// Neural Texture Compression (NTC)
// Based on Vaidyanathan et al. / NVIDIA (SIGGRAPH 2023-2025):
// Random-Access Neural Compression of Material Textures
//
// Compresses 12 co-registered PBR material channels simultaneously:
//   0..2 : Albedo R, G, B
//   3..4 : Tangent Normal X, Y (packed [0, 1])
//   5    : Roughness
//   6    : Metallic
//   7    : Porosity
//   8    : Anisotropy
//   9    : Curvature
//   10   : Wear
//   11   : Thickness
//
// Compact 4-Octave Quantized Latent Pyramid + ~7.5 KiB Shared FP16 MLP:
//   - Level 0 (W/2  x H/2,  2 ch, 4-bit signed packed in uint8) : 64 KiB @ 512^2
//   - Level 1 (W/4  x H/4,  4 ch, 4-bit signed packed in uint8) : 32 KiB @ 512^2
//   - Level 2 (W/8  x H/8,  4 ch, 8-bit signed int8)            : 16 KiB @ 512^2
//   - Level 3 (W/16 x H/16, 4 ch, 8-bit signed int8)            :  4 KiB @ 512^2
//   - Shared FP16 MLP (16 -> 48 -> 48 -> 12, 3,840 halfs)       : 7.5 KiB
//   TOTAL @ 512x512x12ch = 123.5 KiB (~24.9x < RGBA8, ~6.2x < ASTC 4x4!)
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
using NtcF2 = float2;
using NtcF4 = float4;
using NtcU4 = uint4;
#define ORRA_NTC_CONST constant
#else
using NtcF2 = simd_float2;
using NtcF4 = simd_float4;
using NtcU4 = simd_uint4;
#define ORRA_NTC_CONST inline constexpr
#endif

ORRA_NTC_CONST uint32_t kNtcChannelCount = 12u;
ORRA_NTC_CONST uint32_t kNtcNumLevels = 4u;

// Per-level channel counts (sum = 14 latents + 2 sub-texel phase coords = 16 MLP inputs)
ORRA_NTC_CONST uint32_t kNtcLevel0Ch = 2u; // 4-bit signed (1 byte / latent texel)
ORRA_NTC_CONST uint32_t kNtcLevel1Ch = 4u; // 4-bit signed (2 bytes / latent texel)
ORRA_NTC_CONST uint32_t kNtcLevel2Ch = 4u; // 8-bit signed (4 bytes / latent texel)
ORRA_NTC_CONST uint32_t kNtcLevel3Ch = 4u; // 8-bit signed (4 bytes / latent texel)
ORRA_NTC_CONST uint32_t kNtcLatentDim = kNtcLevel0Ch + kNtcLevel1Ch + kNtcLevel2Ch + kNtcLevel3Ch; // 14

ORRA_NTC_CONST uint32_t kNtcInputDim = 16u;
ORRA_NTC_CONST uint32_t kNtcHiddenDim = 48u;
ORRA_NTC_CONST uint32_t kNtcOutputDim = kNtcChannelCount; // 12

// Packed FP16 MLP parameter layout (3,756 active + 84 pad = 3,840 halfs = 7,680 B = 7.5 KiB!)
ORRA_NTC_CONST uint32_t kNtcW0Offset = 0u;
ORRA_NTC_CONST uint32_t kNtcW0Count = kNtcHiddenDim * kNtcInputDim; // 768
ORRA_NTC_CONST uint32_t kNtcB0Offset = kNtcW0Offset + kNtcW0Count;
ORRA_NTC_CONST uint32_t kNtcB0Count = kNtcHiddenDim; // 48
ORRA_NTC_CONST uint32_t kNtcW1Offset = kNtcB0Offset + kNtcB0Count;
ORRA_NTC_CONST uint32_t kNtcW1Count = kNtcHiddenDim * kNtcHiddenDim; // 2304
ORRA_NTC_CONST uint32_t kNtcB1Offset = kNtcW1Offset + kNtcW1Count;
ORRA_NTC_CONST uint32_t kNtcB1Count = kNtcHiddenDim; // 48
ORRA_NTC_CONST uint32_t kNtcW2Offset = kNtcB1Offset + kNtcB1Count;
ORRA_NTC_CONST uint32_t kNtcW2Count = kNtcOutputDim * kNtcHiddenDim; // 576
ORRA_NTC_CONST uint32_t kNtcB2Offset = kNtcW2Offset + kNtcW2Count;
ORRA_NTC_CONST uint32_t kNtcB2Count = kNtcOutputDim; // 12
ORRA_NTC_CONST uint32_t kNtcMlpParamCount = 3840u;	 // 7,680 bytes FP16 (~7.5 KiB)

ORRA_NTC_CONST float kNtcLeakySlope = 0.05f;
ORRA_NTC_CONST float kNtcQuant4Scale = 1.0f / 7.0f;
ORRA_NTC_CONST float kNtcQuant8Scale = 1.0f / 127.0f;

enum NtcMaterialChannel : uint32_t {
	kNtcAlbedoR = 0u,
	kNtcAlbedoG = 1u,
	kNtcAlbedoB = 2u,
	kNtcNormalX = 3u,
	kNtcNormalY = 4u,
	kNtcRoughness = 5u,
	kNtcMetallic = 6u,
	kNtcPorosity = 7u,
	kNtcAnisotropy = 8u,
	kNtcCurvature = 9u,
	kNtcWear = 10u,
	kNtcThickness = 11u,
};

// Uniform descriptor binding compressed latent byte offsets & pyramid dimensions
struct NtcUniforms {
	NtcU4 texDims;	   // x = texW, y = texH, z = writeLinearOut, w = reserved
	NtcU4 gridWidths;  // x = w0, y = w1, z = w2, w = w3
	NtcU4 gridHeights; // x = h0, y = h1, z = h2, w = h3
	NtcU4 byteOffsets; // x = off0, y = off1, z = off2, w = off3 (byte offsets into packed latent buffer)
	NtcF4 quantScales; // x = scale0 (4-bit), y = scale1 (4-bit), z = scale2 (8-bit), w = scale3 (8-bit)
};
static_assert( sizeof( NtcUniforms ) == 80, "NtcUniforms must be 80 bytes" );

// Pack two 4-bit signed integers q0, q1 in [-7, +7] into one uint8_t
inline uint8_t ntcPackNibblePair( int32_t q0, int32_t q1 ) {
	const uint32_t u0 = uint32_t( ( q0 < -7 ? -7 : ( q0 > 7 ? 7 : q0 ) ) + 8 ) & 0xFu;
	const uint32_t u1 = uint32_t( ( q1 < -7 ? -7 : ( q1 > 7 ? 7 : q1 ) ) + 8 ) & 0xFu;
	return uint8_t( u0 | ( u1 << 4u ) );
}

inline NtcF2 ntcUnpackNibblePair( uint8_t byteVal, float scale ) {
	const float v0 = float( int32_t( byteVal & 0xFu ) - 8 ) * scale;
	const float v1 = float( int32_t( ( byteVal >> 4u ) & 0xFu ) - 8 ) * scale;
	return NtcF2{ v0, v1 };
}

inline uint16_t ntcFloatToHalfBits( float v ) {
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

inline float ntcHalfBitsToFloat( uint16_t h ) {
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

#endif // ORRA_RENDER_NEURAL_NEURAL_TEXTURE_COMPRESSION_H
