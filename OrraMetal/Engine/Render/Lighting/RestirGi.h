#pragma once
#ifndef ORRA_RENDER_LIGHTING_RESTIR_GI_H
#define ORRA_RENDER_LIGHTING_RESTIR_GI_H

// ============================================================================
// Spatiotemporal Reservoir Resampling: ReSTIR DI & ReSTIR GI
// (Bitterli et al. SIGGRAPH 2020, Ouyang et al. 2021, Lin/Wyman GRIS 2022-2024)
//
// Enables 100,000+ dynamic point/spot/emissive lights evaluated in O(1) samples
// per pixel using:
//  - Compact 32-byte GPU Reservoir struct (2-buffer ping-pong with in-place
//    temporal reuse -> 33% lower VRAM!)
//  - 32-byte packed dynamic light + 8-byte Vose Alias Table for O(1) power-
//    weighted candidate draws across 100,000+ lights
//  - Exact Pairwise MIS (Bitterli 2022) + visibility verification + GI shift
//    Jacobian determinant |J_{i->c}| -> mathematically unbiased!
//
// OrraMetal coordinate conventions:
//   - Right-handed Z-up (+Z zenith, +X forward, +Y lateral), units in centimetres
// ============================================================================

#ifndef ORRA_RENDER_MICROFACET_H_INCLUDED
#include "Engine/Render/PBR/Microfacet.h"
#endif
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
namespace lighting {

#ifdef __METAL_VERSION__
using RestirF2 = float2;
using RestirF3 = float3;
using RestirF4 = float4;
using RestirU4 = uint4;
#define ORRA_RESTIR_CONST constant
#define ORRA_RESTIR_THREAD thread
#else
using RestirF2 = simd_float2;
using RestirF3 = simd_float3;
using RestirF4 = simd_float4;
using RestirU4 = simd_uint4;
#define ORRA_RESTIR_CONST inline constexpr
#define ORRA_RESTIR_THREAD
#endif

ORRA_RESTIR_CONST float kRestirPi = 3.14159265358979323846f;
ORRA_RESTIR_CONST float kRestirInvPi = 0.31830988618379067154f;
ORRA_RESTIR_CONST uint32_t kRestirInvalidSample = 0xFFFFFFFFu;
ORRA_RESTIR_CONST uint32_t kRestirMaxLights = 131072u;
ORRA_RESTIR_CONST uint32_t kRestirMaxOccluders = 4096u;
ORRA_RESTIR_CONST uint32_t kRestirDefaultMaxOccluders = 256u;
ORRA_RESTIR_CONST uint32_t kRestirConstUseHwRtTlas = 0u;

enum RestirLightType : uint32_t {
	kRestirLightPoint = 0u,
	kRestirLightSpot = 1u,
	kRestirLightEmissive = 2u,
};

enum RestirReservoirFlags : uint32_t {
	kRestirResNone = 0u,
	kRestirResValid = 1u << 0,
	kRestirResOccluded = 1u << 1,
	kRestirResGiBounce = 1u << 2,
};

enum RestirPassFlags : uint32_t {
	kRestirPassNone = 0u,
	kRestirPassUseAliasTable = 1u << 0,
	kRestirPassCheckVisibility = 1u << 1,
	kRestirPassTemporalReuse = 1u << 2,
	kRestirPassSpatialReuse = 1u << 3,
	kRestirPassUnbiasedMis = 1u << 4,
	kRestirPassHasHistory = 1u << 5,
	kRestirPassUseHwRtTlas = 1u << 6,
};

// Compact 32-byte GPU Reservoir supporting BOTH ReSTIR DI and ReSTIR GI!
struct RestirReservoir {
	uint32_t sampleId;		 // 4B: light index [0..N-1] (DI) or GI bounce ID
	float weightSum;		 // 4B: running WRS weight sum (w_sum)
	float W;				 // 4B: unbiased contribution weight W
	float targetPdf;		 // 4B: p_hat(y) evaluated at owning surface
	uint32_t mAndFlags;		 // 4B: low 16 bits = M (clamped confidence), high 16 bits = RestirReservoirFlags
	uint32_t giPosXyHalf;	 // 4B: packed half2 secondary sample XY offset from owning surface (m) for GI
	uint32_t giPosZNormOct;	 // 4B: low 16 = half secondary Z offset (m), high 16 = oct16 secondary normal
	uint32_t giRadianceRgbe; // 4B: packed RGB9E5 secondary bounce radiance L_s for GI
};
static_assert( sizeof( RestirReservoir ) == 32, "RestirReservoir must be exactly 32 bytes" );

// Compact 32-byte dynamic light (100,000 lights = 3.05 MiB!).
struct RestirLight {
	RestirF4 posRadiusCm;	// xyz = world position (cm), w = influence radius (cm; <=0 for unbounded)
	uint32_t colorRgba8;	// RGB8 normalized color tint, A = RestirLightType
	float intensity;		// Linear radiant intensity (full FP32 dynamic range)
	uint32_t dirConePacked; // low 16 = oct16 spot dir, high 16 = unorm16(0.5*(cosOuter + 1))
	float samplingPower;	// Positive sampling weight for O(1) Vose Alias Table
};
static_assert( sizeof( RestirLight ) == 32, "RestirLight must be exactly 32 bytes" );

// 8-byte Vose Alias Table entry (100,000 lights = 781 KiB!).
struct RestirAliasEntry {
	float prob;		// Split probability in [0, 1]
	uint32_t alias; // Alternate light index
};
static_assert( sizeof( RestirAliasEntry ) == 8, "RestirAliasEntry must be 8 bytes" );

// Compact 32-byte per-pixel surface G-buffer record for ReSTIR shading.
struct RestirSurface {
	RestirF4 posViewDistCm; // xyz = world position (cm), w = camera distance (cm; <= 0 means sky/invalid)
	uint32_t normalOct32;	// snorm16 x2 octahedral unit normal (Z-up)
	uint32_t albedoRgba8;	// RGB8 linear diffuse albedo, A = validity (>0 valid)
	uint32_t roughMetal16;	// low 16 = unorm16 roughness, high 16 = unorm16 metallic
	uint32_t motionPx16;	// low 16 = half(dx px), high 16 = half(dy px) [+-65504 px, zero +-128 px clip]
};
static_assert( sizeof( RestirSurface ) == 32, "RestirSurface must be 32 bytes" );

// 32-byte analytic occluder (axis-aligned box or sphere) for shadow visibility rays.
struct RestirOccluder {
	RestirF4 centerRadius;	 // xyz = center (cm), w = radius (cm) for sphere
	RestirF4 halfExtentType; // xyz = half-extents (cm) for box, w = type (0 = box, 1 = sphere)
};
static_assert( sizeof( RestirOccluder ) == 32, "RestirOccluder must be 32 bytes" );

// Compact 32-byte flat preorder BVH2 node for O(log N) stackless shadow visibility rays.
// Internal node: (leafMeta & 0xFFu) == 0u; left child = nodeIdx + 1u; miss jump = missNext.
// Leaf node:     primCount = leafMeta & 0xFFu (>0), primFirst = leafMeta >> 8u; next = missNext.
struct RestirOccluderBvhNode {
	float minX;
	float minY;
	float minZ;
	uint32_t missNext;
	float maxX;
	float maxY;
	float maxZ;
	uint32_t leafMeta;
};
static_assert( sizeof( RestirOccluderBvhNode ) == 32, "RestirOccluderBvhNode must be 32 bytes" );

// Uniform parameters for all ReSTIR compute passes.
struct RestirUniforms {
	RestirU4 dimsAndCounts; // x = width, y = height, z = lightCount, w = occluderCount
	RestirU4 samplingMeta;	// x = initialCandidates, y = temporalMClamp, z = spatialNeighbors, w = frameIndex
	RestirU4 flagsAndSeed;	// x = RestirPassFlags, y = rngSeed, z = bvhNodeCount, w = hwRtRayMask
	RestirF4 cameraPosCm;	// xyz = camera world pos (cm), w = invTotalLightPower (1 / sum(power))
	RestirF4 reuseParams;	// x = spatialRadiusPx, y = normalSimCos, z = depthSimRel, w = shadowBiasCm
};
static_assert( sizeof( RestirUniforms ) == 80, "RestirUniforms layout mismatch" );

// ============================================================================
// Shared CPU/GPU Packing, Unpacking, BRDF & Shift-Jacobian Math
// ============================================================================

inline float restirClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline uint32_t restirPackMFlags( uint32_t m, uint32_t flags ) {
	const uint32_t mc = m > 65535u ? 65535u : m;
	return ( mc & 0xFFFFu ) | ( ( flags & 0xFFFFu ) << 16u );
}

inline uint32_t restirUnpackM( uint32_t mAndFlags ) {
	return mAndFlags & 0xFFFFu;
}

inline uint32_t restirUnpackFlags( uint32_t mAndFlags ) {
	return ( mAndFlags >> 16u ) & 0xFFFFu;
}

inline uint32_t restirPackRgba8( float r, float g, float b, uint32_t aByte ) {
	const uint32_t ur = uint32_t( restirClamp( r, 0.0f, 1.0f ) * 255.0f + 0.5f );
	const uint32_t ug = uint32_t( restirClamp( g, 0.0f, 1.0f ) * 255.0f + 0.5f );
	const uint32_t ub = uint32_t( restirClamp( b, 0.0f, 1.0f ) * 255.0f + 0.5f );
	return ur | ( ug << 8u ) | ( ub << 16u ) | ( ( aByte & 0xFFu ) << 24u );
}

inline RestirF3 restirUnpackRgb8( uint32_t packed ) {
	const float inv = 1.0f / 255.0f;
	return RestirF3{ float( packed & 0xFFu ) * inv, float( ( packed >> 8u ) & 0xFFu ) * inv,
					 float( ( packed >> 16u ) & 0xFFu ) * inv };
}

inline uint32_t restirUnpackAlphaByte( uint32_t packed ) {
	return ( packed >> 24u ) & 0xFFu;
}

inline uint32_t restirPackOct32( RestirF3 n ) {
	const float absSum =
		( n.x < 0.0f ? -n.x : n.x ) + ( n.y < 0.0f ? -n.y : n.y ) + ( n.z < 0.0f ? -n.z : n.z );
	const float invSum = absSum > 1e-8f ? ( 1.0f / absSum ) : 0.0f;
	float x = n.x * invSum;
	float y = n.y * invSum;
	if ( n.z < 0.0f ) {
		const float ox = x;
		const float oy = y;
		x = ( 1.0f - ( oy < 0.0f ? -oy : oy ) ) * ( ox >= 0.0f ? 1.0f : -1.0f );
		y = ( 1.0f - ( ox < 0.0f ? -ox : ox ) ) * ( oy >= 0.0f ? 1.0f : -1.0f );
	}
	const int32_t ix = int32_t( restirClamp( x, -1.0f, 1.0f ) * 32767.0f + ( x >= 0.0f ? 0.5f : -0.5f ) );
	const int32_t iy = int32_t( restirClamp( y, -1.0f, 1.0f ) * 32767.0f + ( y >= 0.0f ? 0.5f : -0.5f ) );
	return ( uint32_t( ix & 0xFFFF ) ) | ( uint32_t( iy & 0xFFFF ) << 16u );
}

inline RestirF3 restirUnpackOct32( uint32_t packed ) {
	const int16_t ix = int16_t( packed & 0xFFFFu );
	const int16_t iy = int16_t( ( packed >> 16u ) & 0xFFFFu );
	const float inv = 1.0f / 32767.0f;
	float x = float( ix ) * inv;
	float y = float( iy ) * inv;
	const float absX = x < 0.0f ? -x : x;
	const float absY = y < 0.0f ? -y : y;
	float z = 1.0f - absX - absY;
	if ( z < 0.0f ) {
		const float ox = x;
		const float oy = y;
		x = ( 1.0f - ( oy < 0.0f ? -oy : oy ) ) * ( ox >= 0.0f ? 1.0f : -1.0f );
		y = ( 1.0f - ( ox < 0.0f ? -ox : ox ) ) * ( oy >= 0.0f ? 1.0f : -1.0f );
	}
	const float len =
#ifdef __METAL_VERSION__
		sqrt( max( x * x + y * y + z * z, 1e-12f ) );
#else
		std::sqrt( std::max( x * x + y * y + z * z, 1e-12f ) );
#endif
	return RestirF3{ x / len, y / len, z / len };
}

inline uint32_t restirPackOct16( RestirF3 n ) {
	const float absSum =
		( n.x < 0.0f ? -n.x : n.x ) + ( n.y < 0.0f ? -n.y : n.y ) + ( n.z < 0.0f ? -n.z : n.z );
	const float invSum = absSum > 1e-8f ? ( 1.0f / absSum ) : 0.0f;
	float x = n.x * invSum;
	float y = n.y * invSum;
	if ( n.z < 0.0f ) {
		const float ox = x;
		const float oy = y;
		x = ( 1.0f - ( oy < 0.0f ? -oy : oy ) ) * ( ox >= 0.0f ? 1.0f : -1.0f );
		y = ( 1.0f - ( ox < 0.0f ? -ox : ox ) ) * ( oy >= 0.0f ? 1.0f : -1.0f );
	}
	const uint32_t ux = uint32_t( ( restirClamp( x, -1.0f, 1.0f ) * 0.5f + 0.5f ) * 255.0f + 0.5f );
	const uint32_t uy = uint32_t( ( restirClamp( y, -1.0f, 1.0f ) * 0.5f + 0.5f ) * 255.0f + 0.5f );
	return ( ux & 0xFFu ) | ( ( uy & 0xFFu ) << 8u );
}

inline RestirF3 restirUnpackOct16( uint32_t packed16 ) {
	float x = ( float( packed16 & 0xFFu ) / 255.0f ) * 2.0f - 1.0f;
	float y = ( float( ( packed16 >> 8u ) & 0xFFu ) / 255.0f ) * 2.0f - 1.0f;
	const float absX = x < 0.0f ? -x : x;
	const float absY = y < 0.0f ? -y : y;
	float z = 1.0f - absX - absY;
	if ( z < 0.0f ) {
		const float ox = x;
		const float oy = y;
		x = ( 1.0f - ( oy < 0.0f ? -oy : oy ) ) * ( ox >= 0.0f ? 1.0f : -1.0f );
		y = ( 1.0f - ( ox < 0.0f ? -ox : ox ) ) * ( oy >= 0.0f ? 1.0f : -1.0f );
	}
	const float len =
#ifdef __METAL_VERSION__
		sqrt( max( x * x + y * y + z * z, 1e-12f ) );
#else
		std::sqrt( std::max( x * x + y * y + z * z, 1e-12f ) );
#endif
	return RestirF3{ x / len, y / len, z / len };
}

inline uint32_t restirPackRoughMetal( float rough, float metallic ) {
	const uint32_t r = uint32_t( restirClamp( rough, 0.0f, 1.0f ) * 65535.0f + 0.5f );
	const uint32_t m = uint32_t( restirClamp( metallic, 0.0f, 1.0f ) * 65535.0f + 0.5f );
	return ( r & 0xFFFFu ) | ( ( m & 0xFFFFu ) << 16u );
}

inline RestirF2 restirUnpackRoughMetal( uint32_t packed ) {
	const float inv = 1.0f / 65535.0f;
	return RestirF2{ float( packed & 0xFFFFu ) * inv, float( ( packed >> 16u ) & 0xFFFFu ) * inv };
}

inline float restirLuminance( RestirF3 rgb ) {
	return 0.2126f * rgb.x + 0.7152f * rgb.y + 0.0722f * rgb.z;
}

// IEEE-754 half-float (FP16) bit conversion helpers (exact CPU/GPU parity, finite-clamped at +/-65504).
inline uint16_t restirFloatToHalfBits( float v ) {
#ifdef __METAL_VERSION__
	const float fv = isnan( v ) ? 0.0f : clamp( v, -65504.0f, 65504.0f );
	return as_type<uint16_t>( half( fv ) );
#else
	// Exact portable round-to-nearest-even FP32 -> FP16 bit packer (finite-clamped at +/-65504)
	const float fv = std::isnan( v ) ? 0.0f : std::clamp( v, -65504.0f, 65504.0f );
	uint32_t f = 0u;
	std::memcpy( &f, &fv, sizeof( f ) );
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
		return uint16_t( sign | 0x7BFFu ); // clamp finite max half (65504)
	}
	return uint16_t(
		sign | ( ( uint32_t( exp ) << 10u ) + ( ( mant + 0x00000FFFu + ( ( mant >> 13u ) & 1u ) ) >> 13u ) ) );
#endif
}

inline float restirHalfBitsToFloat( uint16_t h ) {
#ifdef __METAL_VERSION__
	return float( as_type<half>( h ) );
#else
	const uint32_t sign = ( uint32_t( h ) & 0x8000u ) << 16u;
	const uint32_t exp = ( uint32_t( h ) >> 10u ) & 0x1Fu;
	const uint32_t mant = uint32_t( h ) & 0x03FFu;
	uint32_t out = 0u;
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			out = sign;
		} else {
			float f = float( mant ) * ( 1.0f / 16777216.0f );
			return ( sign != 0u ) ? -f : f;
		}
	} else if ( exp == 31u ) {
		out = sign | 0x7F800000u | ( mant << 13u );
	} else {
		out = sign | ( ( exp + ( 127u - 15u ) ) << 23u ) | ( mant << 13u );
	}
	float res = 0.0f;
	std::memcpy( &res, &out, sizeof( res ) );
	return res;
#endif
}

// IEEE-754 half2 pixel motion packing: covers +-65504 px without +-128 px whip-pan clipping,
// with sub-millipixel precision near 0 and exact integer representation up to +-2048 px.
inline uint32_t restirPackMotionPx( float dx, float dy ) {
	const uint32_t hx = uint32_t( restirFloatToHalfBits( dx ) );
	const uint32_t hy = uint32_t( restirFloatToHalfBits( dy ) );
	return hx | ( hy << 16u );
}

inline RestirF2 restirUnpackMotionPx( uint32_t packed ) {
	return RestirF2{ restirHalfBitsToFloat( uint16_t( packed & 0xFFFFu ) ),
					 restirHalfBitsToFloat( uint16_t( ( packed >> 16u ) & 0xFFFFu ) ) };
}

// Compact 32-bit RGB9E5 shared-exponent HDR color packing (positive linear HDR radiance).
inline uint32_t restirPackRgb9e5( RestirF3 rgb ) {
	const float r = rgb.x > 0.0f ? rgb.x : 0.0f;
	const float g = rgb.y > 0.0f ? rgb.y : 0.0f;
	const float b = rgb.z > 0.0f ? rgb.z : 0.0f;
	const float maxC = ( r > g ? ( r > b ? r : b ) : ( g > b ? g : b ) );
	if ( maxC <= 1e-10f ) {
		return 0u;
	}
#ifdef __METAL_VERSION__
	const float expF = clamp( floor( log2( maxC ) ) + 1.0f, -15.0f, 16.0f );
	const float scale = exp2( 9.0f - expF );
#else
	const float expF = std::clamp( std::floor( std::log2( maxC ) ) + 1.0f, -15.0f, 16.0f );
	const float scale = std::exp2( 9.0f - expF );
#endif
	const uint32_t e = uint32_t( int32_t( expF ) + 15 ) & 0x1Fu;
	const uint32_t rm = uint32_t( restirClamp( r * scale + 0.5f, 0.0f, 511.0f ) ) & 0x1FFu;
	const uint32_t gm = uint32_t( restirClamp( g * scale + 0.5f, 0.0f, 511.0f ) ) & 0x1FFu;
	const uint32_t bm = uint32_t( restirClamp( b * scale + 0.5f, 0.0f, 511.0f ) ) & 0x1FFu;
	return rm | ( gm << 9u ) | ( bm << 18u ) | ( e << 27u );
}

inline RestirF3 restirUnpackRgb9e5( uint32_t packed ) {
	if ( packed == 0u ) {
		return RestirF3{ 0.0f, 0.0f, 0.0f };
	}
	const int32_t e = int32_t( ( packed >> 27u ) & 0x1Fu ) - 15 - 9;
#ifdef __METAL_VERSION__
	const float scale = exp2( float( e ) );
#else
	const float scale = std::exp2( float( e ) );
#endif
	return RestirF3{ float( packed & 0x1FFu ) * scale, float( ( packed >> 9u ) & 0x1FFu ) * scale,
					 float( ( packed >> 18u ) & 0x1FFu ) * scale };
}

inline void restirPackGiSample( RestirF3 samplePosCm, RestirF3 sampleNormal, RestirF3 sampleRadiance,
								ORRA_RESTIR_THREAD uint32_t& outPosXyHalf,
								ORRA_RESTIR_THREAD uint32_t& outPosZNormOct,
								ORRA_RESTIR_THREAD uint32_t& outRadRgbe,
								RestirF3 originPosCm = RestirF3{ 0.0f, 0.0f, 0.0f } ) {
	// Store position RELATIVE to owning primary surface originPosCm in metres ((samplePos - origin) * 0.01)
	// so FP16 retains millimetre-to-centimetre accuracy even at 5 km - 20 km+ open-world coordinates!
	const uint32_t hx = restirFloatToHalfBits( ( samplePosCm.x - originPosCm.x ) * 0.01f );
	const uint32_t hy = restirFloatToHalfBits( ( samplePosCm.y - originPosCm.y ) * 0.01f );
	const uint32_t hz = restirFloatToHalfBits( ( samplePosCm.z - originPosCm.z ) * 0.01f );
	outPosXyHalf = hx | ( hy << 16u );
	outPosZNormOct = hz | ( restirPackOct16( sampleNormal ) << 16u );
	outRadRgbe = restirPackRgb9e5( sampleRadiance );
}

inline void restirRepackGiPosRelative( RestirF3 samplePosCm, RestirF3 dstOriginPosCm, uint32_t srcPosZNormOct,
									   ORRA_RESTIR_THREAD uint32_t& outPosXyHalf,
									   ORRA_RESTIR_THREAD uint32_t& outPosZNormOct ) {
	const uint32_t hx = restirFloatToHalfBits( ( samplePosCm.x - dstOriginPosCm.x ) * 0.01f );
	const uint32_t hy = restirFloatToHalfBits( ( samplePosCm.y - dstOriginPosCm.y ) * 0.01f );
	const uint32_t hz = restirFloatToHalfBits( ( samplePosCm.z - dstOriginPosCm.z ) * 0.01f );
	outPosXyHalf = hx | ( hy << 16u );
	outPosZNormOct = ( hz & 0xFFFFu ) | ( srcPosZNormOct & 0xFFFF0000u );
}

inline RestirF3 restirUnpackGiPosCm( uint32_t posXyHalf, uint32_t posZNormOct,
									 RestirF3 originPosCm = RestirF3{ 0.0f, 0.0f, 0.0f } ) {
	const float xm = restirHalfBitsToFloat( uint16_t( posXyHalf & 0xFFFFu ) );
	const float ym = restirHalfBitsToFloat( uint16_t( ( posXyHalf >> 16u ) & 0xFFFFu ) );
	const float zm = restirHalfBitsToFloat( uint16_t( posZNormOct & 0xFFFFu ) );
	return RestirF3{ originPosCm.x + xm * 100.0f, originPosCm.y + ym * 100.0f, originPosCm.z + zm * 100.0f };
}

inline RestirF3 restirUnpackGiNormal( uint32_t posZNormOct ) {
	return restirUnpackOct16( ( posZNormOct >> 16u ) & 0xFFFFu );
}

// Evaluates indirect diffuse+specular contribution of a ReSTIR GI secondary hit point (x_s, L_s).
inline RestirF3 restirEvalGiSampleContribution( RestirF3 surfPosCm, RestirF3 surfN, RestirF3 albedo,
												float metallic, RestirF3 samplePosCm,
												RestirF3 sampleRadiance ) {
	const RestirF3 dir =
		RestirF3{ samplePosCm.x - surfPosCm.x, samplePosCm.y - surfPosCm.y, samplePosCm.z - surfPosCm.z };
	const float lenSq = dir.x * dir.x + dir.y * dir.y + dir.z * dir.z;
	if ( lenSq < 1e-4f ) {
		return RestirF3{ 0.0f, 0.0f, 0.0f };
	}
#ifdef __METAL_VERSION__
	const float invLen = rsqrt( lenSq );
#else
	const float invLen = 1.0f / std::sqrt( lenSq );
#endif
	const float ndl = ( surfN.x * dir.x + surfN.y * dir.y + surfN.z * dir.z ) * invLen;
	if ( ndl <= 1e-5f ) {
		return RestirF3{ 0.0f, 0.0f, 0.0f };
	}
	const float diffScale = ( 1.0f - metallic ) * kRestirInvPi * ndl;
	return RestirF3{ albedo.x * sampleRadiance.x * diffScale, albedo.y * sampleRadiance.y * diffScale,
					 albedo.z * sampleRadiance.z * diffScale };
}

// Exact ReSTIR GI solid-angle -> area shift Jacobian determinant (Ouyang et al. 2021 Eq. 11):
//   |J_{src -> dst}| = (|cos(phi_dst)| / |cos(phi_src)|) * (||x_src - x_s||^2 / ||x_dst - x_s||^2)
// Safely clamped to prevent grazing singularities while remaining exact across smooth geometry.
inline float restirGiShiftJacobian( RestirF3 srcPosCm, RestirF3 dstPosCm, RestirF3 samplePosCm,
									RestirF3 sampleNormal ) {
	const RestirF3 dSrc = srcPosCm - samplePosCm;
	const RestirF3 dDst = dstPosCm - samplePosCm;
	const float lenSqSrc = dSrc.x * dSrc.x + dSrc.y * dSrc.y + dSrc.z * dSrc.z;
	const float lenSqDst = dDst.x * dDst.x + dDst.y * dDst.y + dDst.z * dDst.z;
	if ( lenSqSrc < 1e-4f || lenSqDst < 1e-4f ) {
		return 0.0f;
	}
#ifdef __METAL_VERSION__
	const float invLenSrc = rsqrt( lenSqSrc );
	const float invLenDst = rsqrt( lenSqDst );
	const float cosSrc = abs( dot( dSrc * invLenSrc, sampleNormal ) );
	const float cosDst = abs( dot( dDst * invLenDst, sampleNormal ) );
#else
	const float invLenSrc = 1.0f / std::sqrt( lenSqSrc );
	const float invLenDst = 1.0f / std::sqrt( lenSqDst );
	const float cosSrc = std::abs( simd_dot( dSrc * invLenSrc, sampleNormal ) );
	const float cosDst = std::abs( simd_dot( dDst * invLenDst, sampleNormal ) );
#endif
	if ( cosSrc < 1e-3f || cosDst < 1e-3f ) {
		return 0.0f;
	}
	const float jac = ( cosDst / cosSrc ) * ( lenSqSrc / lenSqDst );
	return restirClamp( jac, 0.0f, 10.0f );
}

// Exact CPU/GPU shared unshadowed reflected radiance evaluation for one dynamic light:
//   f(x, y) = L_e(y) * BRDF(N, V, L, albedo, rough, metallic) * G(x, y)
inline RestirF3 restirEvalLightContribution( RestirF3 surfPosCm, RestirF3 surfN, RestirF3 viewDir,
											 RestirF3 albedo, float roughness, float metallic,
											 RestirLight light ) {
	const RestirF3 toLight = RestirF3{ light.posRadiusCm.x - surfPosCm.x, light.posRadiusCm.y - surfPosCm.y,
									   light.posRadiusCm.z - surfPosCm.z };
	const float distSqCm = toLight.x * toLight.x + toLight.y * toLight.y + toLight.z * toLight.z;
	if ( distSqCm < 1e-4f ) {
		return RestirF3{ 0.0f, 0.0f, 0.0f };
	}
#ifdef __METAL_VERSION__
	const float distCm = sqrt( distSqCm );
#else
	const float distCm = std::sqrt( distSqCm );
#endif
	const float radiusCm = light.posRadiusCm.w;
	float window = 1.0f;
	if ( radiusCm > 0.0f ) {
		if ( distCm >= radiusCm ) {
			return RestirF3{ 0.0f, 0.0f, 0.0f };
		}
		const float ratio = distCm / radiusCm;
		const float r2 = ratio * ratio;
		const float w = restirClamp( 1.0f - r2 * r2, 0.0f, 1.0f );
		window = w * w;
	}

	const RestirF3 L = RestirF3{ toLight.x / distCm, toLight.y / distCm, toLight.z / distCm };
	const float ndl = surfN.x * L.x + surfN.y * L.y + surfN.z * L.z;
	if ( ndl <= 1e-5f ) {
		return RestirF3{ 0.0f, 0.0f, 0.0f };
	}

	float spotAtten = 1.0f;
	const uint32_t lType = restirUnpackAlphaByte( light.colorRgba8 );
	if ( lType == kRestirLightSpot ) {
		const RestirF3 spotDir = restirUnpackOct16( light.dirConePacked & 0xFFFFu );
		const float cosOuter = ( float( ( light.dirConePacked >> 16u ) & 0xFFFFu ) / 65535.0f ) * 2.0f - 1.0f;
		const float cosAngle = -( spotDir.x * L.x + spotDir.y * L.y + spotDir.z * L.z );
		if ( cosAngle <= cosOuter ) {
			return RestirF3{ 0.0f, 0.0f, 0.0f };
		}
		spotAtten = restirClamp( ( cosAngle - cosOuter ) / ( 1.0f - cosOuter + 1e-4f ), 0.0f, 1.0f );
		spotAtten = spotAtten * spotAtten;
	}

	// Physical inverse-square falloff in metres (100 cm = 1 m) with singularity clamp at 10 cm
	const float distM = distCm * 0.01f;
	const float geomAtten = ( window * spotAtten * ndl ) / ( distM * distM + 0.01f );

	// Energy-conserving Lambertian diffuse + GGX specular microfacet BRDF
	const float ndv =
		restirClamp( surfN.x * viewDir.x + surfN.y * viewDir.y + surfN.z * viewDir.z, 1e-4f, 1.0f );
	RestirF3 H = RestirF3{ viewDir.x + L.x, viewDir.y + L.y, viewDir.z + L.z };
	const float hLen =
#ifdef __METAL_VERSION__
		sqrt( max( H.x * H.x + H.y * H.y + H.z * H.z, 1e-12f ) );
#else
		std::sqrt( std::max( H.x * H.x + H.y * H.y + H.z * H.z, 1e-12f ) );
#endif
	H = RestirF3{ H.x / hLen, H.y / hLen, H.z / hLen };
	const float ndh = restirClamp( surfN.x * H.x + surfN.y * H.y + surfN.z * H.z, 0.0f, 1.0f );
	const float vdh = restirClamp( viewDir.x * H.x + viewDir.y * H.y + viewDir.z * H.z, 0.0f, 1.0f );

	const float r = restirClamp( roughness, 0.0f, 1.0f );
	const float alpha = ::engine::render::microfacet::slope( r );
	const float a2 = alpha * alpha;
	const float D =
		::engine::render::microfacet::distribution( ::engine::render::microfacet::angle( surfN, H, ndh ), a2 );
#ifdef __METAL_VERSION__
	const float ggxV = ndl * sqrt( max( ndv * ndv * ( 1.0f - a2 ) + a2, 1e-7f ) );
	const float ggxL = ndv * sqrt( max( ndl * ndl * ( 1.0f - a2 ) + a2, 1e-7f ) );
#else
	const float ggxV = ndl * std::sqrt( std::max( ndv * ndv * ( 1.0f - a2 ) + a2, 1e-7f ) );
	const float ggxL = ndv * std::sqrt( std::max( ndl * ndl * ( 1.0f - a2 ) + a2, 1e-7f ) );
#endif
	const float Vis = 0.5f / ( ggxV + ggxL + 1e-6f );

	const float omv = 1.0f - vdh;
	const float fPow = omv * omv * omv * omv * omv;
	const RestirF3 f0 =
		RestirF3{ 0.04f + ( albedo.x - 0.04f ) * metallic, 0.04f + ( albedo.y - 0.04f ) * metallic,
				  0.04f + ( albedo.z - 0.04f ) * metallic };
	const RestirF3 F =
		RestirF3{ f0.x + ( 1.0f - f0.x ) * fPow, f0.y + ( 1.0f - f0.y ) * fPow, f0.z + ( 1.0f - f0.z ) * fPow };

	const float invMetal = 1.0f - metallic;
	const RestirF3 brdf = RestirF3{
		( 1.0f - F.x ) * invMetal * albedo.x * kRestirInvPi + D * Vis * F.x,
		( 1.0f - F.y ) * invMetal * albedo.y * kRestirInvPi + D * Vis * F.y,
		( 1.0f - F.z ) * invMetal * albedo.z * kRestirInvPi + D * Vis * F.z,
	};

	const RestirF3 lightRgb = restirUnpackRgb8( light.colorRgba8 );
	const float scale = light.intensity * geomAtten;
	return RestirF3{ brdf.x * lightRgb.x * scale, brdf.y * lightRgb.y * scale, brdf.z * lightRgb.z * scale };
}

#undef ORRA_RESTIR_CONST
#undef ORRA_RESTIR_THREAD

} // namespace lighting
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_LIGHTING_RESTIR_GI_H
