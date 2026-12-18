#pragma once
#ifndef ORRA_ENGINE_COOKER_NATIVE_GPU_ASSET_COOKER_H
#define ORRA_ENGINE_COOKER_NATIVE_GPU_ASSET_COOKER_H

// ============================================================================
// OrraMetal Native GPU Asset Cooker (ORCK v2) — Shared C++20 / Metal 3.1 ABI
//
// Zero-copy binary & GPU compute POD structures for:
//   - Quantized 16-byte geometry vertices (QuantizedVertex16)
//   - Hierarchical LOD meshlets with Ritter spheres & normal cones (CookedMeshletV2)
//   - MTLIOCommandQueue-ready LZFSE/LZ4 streaming chunks (CookedStreamChunkHeader)
//   - GPU Kaiser mipchain, ASTC 4x4/6x6/8x8, BC7 Mode 6, & NTC tile uniforms
//   - ORCK v2 bundle header (prefix-compatible with ORCK v1 CookBundleHeader)
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_COOKER_CONST constant
#define ORRA_COOKER_INLINE inline
#define ORRA_COOKER_FLOAT2 float2
#define ORRA_COOKER_FLOAT3 float3
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_COOKER_CONST inline constexpr
#define ORRA_COOKER_INLINE inline
#define ORRA_COOKER_FLOAT2 simd_float2
#define ORRA_COOKER_FLOAT3 simd_float3
#endif

namespace engine {
namespace cooker {

// Binary format magic & version constants ("ORCK" and "OCHK").
ORRA_COOKER_CONST uint32_t kOrckV2Magic = 0x4B43524Fu;
ORRA_COOKER_CONST uint32_t kOrckV1Version = 1u;
ORRA_COOKER_CONST uint32_t kOrckV2Version = 2u;
ORRA_COOKER_CONST uint32_t kOrckV2SchemaVersion = 2u;
ORRA_COOKER_CONST uint32_t kCookedStreamChunkMagic = 0x4B48434Fu;
ORRA_COOKER_CONST uint32_t kCookerNoParentCluster = 0xFFFFFFFFu;

// Immutable ASTC / BC7 / NTC hardware bit-encoding specification constants.
// ASTC 2D Row-1 block modes (D=0, H=0, single-partition):
//   CEM=8 (LDR RGB Direct, 48 endpoint bits):
//     0x053: 4x4 weight grid, 3-bit weights (48 weight bits, 63 color bits >= 48)
//     0x0E2: 5x5 weight grid, 2-bit weights (50 weight bits, 61 color bits >= 48)
//     0x162: 6x5 weight grid, 2-bit weights (60 weight bits, 51 color bits >= 48)
//   CEM=12 (LDR RGBA Direct, 64 endpoint bits):
//     0x042: 4x4 weight grid, 2-bit weights (32 weight bits, 79 color bits >= 64)
//     0x033: 4x3 weight grid, 3-bit weights (36 weight bits, 75 color bits >= 64)
//     0x0C2: 5x4 weight grid, 2-bit weights (40 weight bits, 71 color bits >= 64)
//     0x0B3: 5x3 weight grid, 3-bit weights (45 weight bits, 66 color bits >= 64)
ORRA_COOKER_CONST uint32_t kAstcBlockMode4x4Bit3 = 0x053u;
ORRA_COOKER_CONST uint32_t kAstcBlockMode5x5Bit2 = 0x0E2u;
ORRA_COOKER_CONST uint32_t kAstcBlockMode6x5Bit2 = 0x162u;
ORRA_COOKER_CONST uint32_t kAstcBlockMode4x4Bit2 = 0x042u;
ORRA_COOKER_CONST uint32_t kAstcBlockMode4x3Bit3 = 0x033u;
ORRA_COOKER_CONST uint32_t kAstcBlockMode5x4Bit2 = 0x0C2u;
ORRA_COOKER_CONST uint32_t kAstcBlockMode5x3Bit3 = 0x0B3u;
ORRA_COOKER_CONST uint32_t kAstcCemLdrRgbDirect = 8u;
ORRA_COOKER_CONST uint32_t kAstcCemLdrRgbaDirect = 12u;
ORRA_COOKER_CONST uint32_t kBc7Mode6PrefixBits = 0x40u;
ORRA_COOKER_CONST uint32_t kNtcTile32Bytes = 32u;
ORRA_COOKER_CONST uint32_t kNtcTile64Bytes = 64u;

enum CookedTextureCodec : uint32_t {
	kCodecRgba8Unorm = 0u,
	kCodecAstc4x4Ldr = 1u,
	kCodecAstc6x6Ldr = 2u,
	kCodecAstc8x8Ldr = 3u,
	kCodecBc7Unorm = 4u,
	kCodecBc6hHdr = 5u,
	kCodecNtcLatent = 6u,
};

enum ChunkCompressionCodec : uint32_t {
	kChunkUncompressed = 0u,
	kChunkLz4 = 1u,
	kChunkLzfse = 2u,
};

enum CookedMeshletFlag : uint32_t {
	kMeshletFlagNone = 0u,
	kMeshletFlagTwoSided = 1u << 0u,
	kMeshletFlagQuantized16 = 1u << 1u,
	kMeshletFlagLodLeaf = 1u << 2u,
	kMeshletFlagLodRoot = 1u << 3u,
};

enum CookedChunkFlag : uint16_t {
	kChunkFlagNone = 0u,
	kChunkFlagTextureMip = 1u << 0u,
	kChunkFlagMeshletStream = 1u << 1u,
	kChunkFlagLodDag = 1u << 2u,
	kChunkFlagNtcLatent = 1u << 3u,
	kChunkFlagMtlIoReady = 1u << 4u,
};

enum CookerUniformFlag : uint32_t {
	kCookerUniformFlagNone = 0u,
	kCookerUniformFlagSrgb = 1u << 0u,
	kCookerUniformFlagAlphaPremul = 1u << 1u,
	kCookerUniformFlagNtcTile16 = 1u << 2u,
	kCookerUniformFlagHighQuality = 1u << 3u,
};

// ============================================================================
// 16-Byte Quantized Geometry Vertex (3x leaner than 48 B CookVertex)
// ============================================================================
struct QuantizedVertex16 {
	int16_t pos[3];		  // snorm16 position in mesh AABB [boundsMin, boundsMax]
	uint16_t octNormal;	  // packed 8x2 octahedral unit normal (low=ox+127, high=oy+127)
	uint16_t uv[2];		  // unorm16 UV coordinates
	uint16_t tangentSign; // bit 0: handedness (0=+1, 1=-1); bits 1..15: tangent frame angle
	uint16_t flags;		  // material/seam bitmask
};
static_assert( sizeof( QuantizedVertex16 ) == 16, "QuantizedVertex16 must be exactly 16 bytes" );

// ============================================================================
// 64-Byte Hierarchical GPU-Visibility Meshlet Descriptor (ORCK v2)
// ============================================================================
struct CookedMeshletV2 {
	float boundCenter[3];	  // Ritter bounding sphere center
	float boundRadius;		  // Ritter bounding sphere radius (>= 0)
	float coneAxis[3];		  // Unit backface normal-cone axis
	float coneCutoff;		  // sin(halfAngle) cutoff (>= 1.0 disables cone culling)
	uint32_t vertexOffset;	  // First index in meshlet vertex-index array
	uint32_t primOffset;	  // First byte in uint8 local primitive-index array
	uint32_t vertexCount;	  // Unique local vertices in this meshlet
	uint32_t triCount;		  // Local triangles in this meshlet
	uint32_t lodLevel;		  // 0 = finest leaf, 1..N = progressively simplified LODs
	uint32_t parentClusterId; // Parent cluster index at lodLevel+1 (kCookerNoParentCluster for root)
	float maxGeometricErrorM; // Monotone upper bound on geometric simplification error (metres)
	uint32_t flags;			  // CookedMeshletFlag bitmask
};
static_assert( sizeof( CookedMeshletV2 ) == 64, "CookedMeshletV2 must be exactly 64 bytes" );

// ============================================================================
// 48-Byte MTLIOCommandQueue-Ready Streaming Chunk Header ("OCHK")
// ============================================================================
struct CookedStreamChunkHeader {
	uint32_t chunkMagic;			 // kCookedStreamChunkMagic (0x4B48434F)
	uint32_t codec;					 // ChunkCompressionCodec (maps 1:1 to MTLIOCompressionMethod)
	uint32_t uncompressedBytes;		 // Exact decoded payload byte count
	uint32_t compressedBytes;		 // Exact stored byte count on disk
	uint64_t fileOffset;			 // Byte offset of stored chunk payload inside stream bundle
	uint32_t crc32;					 // Hardware IEEE-802.3 CRC32 over uncompressed payload
	uint16_t mipOrLodLevel;			 // Mip index or LOD depth
	uint16_t flags;					 // CookedChunkFlag bitmask
	uint8_t contentSha256Prefix[16]; // First 128 bits of FIPS 180-4 SHA-256 over uncompressed payload
};
static_assert( sizeof( CookedStreamChunkHeader ) == 48, "CookedStreamChunkHeader must be exactly 48 bytes" );

// ============================================================================
// 96-Byte Metal 3.1 Compute Uniforms for Mip & Texture Block/NTC Encoding
// ============================================================================
struct CookerUniformsGpu {
	uint32_t srcWidth;
	uint32_t srcHeight;
	uint32_t dstWidth;
	uint32_t dstHeight;
	uint32_t blockW;
	uint32_t blockH;
	uint32_t blocksX;
	uint32_t blocksY;
	uint32_t codec;
	uint32_t mipLevel;
	float kaiserAlpha;
	float kaiserRadius;
	uint32_t ntcChannels;
	uint32_t ntcQuantBits;
	uint32_t flags;
	uint32_t qualityIterations;
	float boundsMin[4];
	float boundsMax[4];
};
static_assert( sizeof( CookerUniformsGpu ) == 96, "CookerUniformsGpu must be exactly 96 bytes" );

// ============================================================================
// 64-Byte Cooker Throughput & Quality Telemetry POD
// ============================================================================
struct CookerThroughputStats {
	uint64_t rawTextureBytes;
	uint64_t cookedTextureBytes;
	uint64_t compressedChunkBytes;
	uint32_t trianglesIn;
	uint32_t meshletsOut;
	uint32_t lodLevelsOut;
	uint32_t chunkCount;
	float acmrBefore;
	float acmrAfter;
	float textureRatio;
	float psnrDb;
	float cookTimeMs;
	float throughputTrisPerMs;
};
static_assert( sizeof( CookerThroughputStats ) == 64, "CookerThroughputStats must be exactly 64 bytes" );

// ============================================================================
// 96-Byte ORCK v2 Bundle Header (Prefix-Compatible with ORCK v1 Bytes 0..39)
// ============================================================================
struct OrckV2BundleHeader {
	uint32_t magic;					// kOrckV2Magic ("ORCK")
	uint32_t version;				// kOrckV2Version (2)
	uint32_t schemaVersion;			// kOrckV2SchemaVersion (2)
	uint32_t flags;					// Bit 0: little-endian ARM64, Bit 1: embedded v1 compat section
	uint64_t totalBytes;			// Total bundle size in bytes
	uint8_t bundleUuid[16];			// Matches CookBundleHeader::bundleUuid at offset 24
	uint32_t chunkCount;			// Number of CookedStreamChunkHeader records
	uint32_t meshletV2Count;		// Number of CookedMeshletV2 descriptors across all LODs
	uint32_t quantizedVertexCount;	// Number of QuantizedVertex16 entries
	uint32_t dagNodeCount;			// Number of ClusterDagNode hierarchy nodes
	uint32_t textureCodec;			// Primary CookedTextureCodec
	uint32_t chunkCompressionCodec; // Primary ChunkCompressionCodec
	uint64_t chunkTableOffset;		// Byte offset of CookedStreamChunkHeader[chunkCount]
	uint64_t payloadOffset;			// Byte offset of aligned chunk payload region
	uint32_t v1CompatOffset;		// Optional offset of embedded ORCK v1 bundle (0 = none)
	uint32_t v1CompatBytes;			// Optional byte length of embedded ORCK v1 bundle
	uint32_t headerCrc32;			// CRC32 over OrckV2BundleHeader (headerCrc32 zeroed) + chunk table
	uint32_t reserved;
};
static_assert( sizeof( OrckV2BundleHeader ) == 96, "OrckV2BundleHeader must be exactly 96 bytes" );

// ============================================================================
// GPU Neural Texture Compression (NTC) PCA + Bilinear Quantized Latent Tiles
//   - NtcLatentTile32:  8x8 RGBA8 tile (256 B raw) -> 32 B (8.0x compression)
//   - NtcLatentTile64: 16x16 RGBA8 tile (1024 B raw) -> 64 B (16.0x compression)
// ============================================================================
struct NtcLatentTile32 {
	uint8_t meanRgba[4];	 // Tile mean RGBA8
	int8_t dir0[4];			 // Unit PCA eigenvector 0 (snorm8 [-127..127])
	int8_t dir1[4];			 // Unit PCA eigenvector 1 (snorm8 [-127..127])
	uint16_t scale0Half;	 // IEEE-754 binary16 scale for PCA0
	uint16_t scale1Half;	 // IEEE-754 binary16 scale for PCA1
	uint8_t latentPairs[16]; // 4x4 bilinear latent grid, 2ch x 4-bit signed nibble pairs
};
static_assert( sizeof( NtcLatentTile32 ) == 32, "NtcLatentTile32 must be exactly 32 bytes" );

struct NtcLatentTile64 {
	uint8_t meanRgba[4];	  // Tile mean RGBA8
	int8_t dir0[4];			  // Unit PCA eigenvector 0 (snorm8 [-127..127])
	int8_t dir1[4];			  // Unit PCA eigenvector 1 (snorm8 [-127..127])
	uint16_t scale0Half;	  // IEEE-754 binary16 scale for PCA0
	uint16_t scale1Half;	  // IEEE-754 binary16 scale for PCA1
	uint8_t latentFine[32];	  // 8x8 fine latent grid for PCA0 (4-bit signed, 2 per byte)
	int8_t latentCoarse[16];  // 4x4 coarse latent grid for PCA1 (8-bit signed)
};
static_assert( sizeof( NtcLatentTile64 ) == 64, "NtcLatentTile64 must be exactly 64 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<QuantizedVertex16> );
static_assert( std::is_trivially_copyable_v<CookedMeshletV2> );
static_assert( std::is_trivially_copyable_v<CookedStreamChunkHeader> );
static_assert( std::is_trivially_copyable_v<CookerUniformsGpu> );
static_assert( std::is_trivially_copyable_v<CookerThroughputStats> );
static_assert( std::is_trivially_copyable_v<OrckV2BundleHeader> );
static_assert( std::is_trivially_copyable_v<NtcLatentTile32> );
static_assert( std::is_trivially_copyable_v<NtcLatentTile64> );

static_assert( offsetof( CookedStreamChunkHeader, fileOffset ) == 16 );
static_assert( offsetof( CookedStreamChunkHeader, contentSha256Prefix ) == 32 );
static_assert( offsetof( OrckV2BundleHeader, totalBytes ) == 16 );
static_assert( offsetof( OrckV2BundleHeader, bundleUuid ) == 24 );
static_assert( offsetof( OrckV2BundleHeader, headerCrc32 ) == 88 );
#endif

// ============================================================================
// Shared Bit-Exact Codec & Quantization Helpers (C++20 / Metal 3.1)
// ============================================================================

ORRA_COOKER_INLINE uint32_t cookerAstcUnquantWeight2( uint32_t q ) {
	const uint32_t u = ( ( q & 3u ) << 4u ) | ( ( q & 3u ) << 2u ) | ( q & 3u );
	return ( u > 32u ) ? ( u + 1u ) : u;
}

ORRA_COOKER_INLINE uint32_t cookerAstcUnquantWeight3( uint32_t q ) {
	const uint32_t u = ( ( q & 7u ) << 3u ) | ( q & 7u );
	return ( u > 32u ) ? ( u + 1u ) : u;
}

ORRA_COOKER_CONST uint32_t kBc7Weight4Table[16] = { 0u,  4u,  9u,  13u, 17u, 21u, 26u, 30u,
													34u, 38u, 43u, 47u, 51u, 55u, 60u, 64u };

ORRA_COOKER_INLINE uint32_t cookerBc7Weight4( uint32_t idx ) {
	return kBc7Weight4Table[idx & 15u];
}

ORRA_COOKER_INLINE uint8_t cookerPackNibblePair( int32_t q0, int32_t q1 ) {
	const int32_t c0 = ( q0 < -7 ) ? -7 : ( ( q0 > 7 ) ? 7 : q0 );
	const int32_t c1 = ( q1 < -7 ) ? -7 : ( ( q1 > 7 ) ? 7 : q1 );
	const uint32_t u0 = static_cast<uint32_t>( c0 + 8 ) & 0xFu;
	const uint32_t u1 = static_cast<uint32_t>( c1 + 8 ) & 0xFu;
	return static_cast<uint8_t>( u0 | ( u1 << 4u ) );
}

ORRA_COOKER_INLINE ORRA_COOKER_FLOAT2 cookerUnpackNibblePair( uint8_t byteVal, float scale ) {
	const float v0 = static_cast<float>( static_cast<int32_t>( byteVal & 0xFu ) - 8 ) * scale;
	const float v1 = static_cast<float>( static_cast<int32_t>( ( byteVal >> 4u ) & 0xFu ) - 8 ) * scale;
	return ORRA_COOKER_FLOAT2{ v0, v1 };
}

ORRA_COOKER_INLINE uint16_t cookerFloatToHalfBits( float v ) {
#ifdef __METAL_VERSION__
	return as_type<uint16_t>( half( v ) );
#else
	if ( !std::isfinite( v ) ) {
		return 0u;
	}
	uint32_t f = 0u;
	std::memcpy( &f, &v, sizeof( f ) );
	const uint32_t sign = ( f >> 16u ) & 0x8000u;
	const int32_t exp = static_cast<int32_t>( ( f >> 23u ) & 0xFFu ) - 127 + 15;
	const uint32_t mant = f & 0x007FFFFFu;
	if ( exp <= 0 ) {
		if ( exp < -10 ) {
			return static_cast<uint16_t>( sign );
		}
		const uint32_t shifted = mant | 0x00800000u;
		const uint32_t shift = static_cast<uint32_t>( 14 - exp );
		const uint32_t halfBit = 1u << ( shift - 1u );
		const uint32_t rem = shifted & ( ( 1u << shift ) - 1u );
		uint32_t rounded = shifted >> shift;
		if ( rem > halfBit || ( rem == halfBit && ( rounded & 1u ) != 0u ) ) {
			++rounded;
		}
		return static_cast<uint16_t>( sign | rounded );
	}
	if ( exp >= 31 || ( exp == 30 && mant >= 0x007FF000u ) ) {
		return static_cast<uint16_t>( sign | 0x7BFFu );
	}
	return static_cast<uint16_t>(
		sign | ( ( static_cast<uint32_t>( exp ) << 10u ) +
				 ( ( mant + 0x00000FFFu + ( ( mant >> 13u ) & 1u ) ) >> 13u ) ) );
#endif
}

ORRA_COOKER_INLINE float cookerHalfBitsToFloat( uint16_t h ) {
#ifdef __METAL_VERSION__
	return float( as_type<half>( h ) );
#else
	const uint32_t sign = static_cast<uint32_t>( h & 0x8000u ) << 16u;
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
			f = sign | ( static_cast<uint32_t>( e + 127 ) << 23u ) | ( m << 13u );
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

ORRA_COOKER_INLINE uint16_t cookerPackOctNormal16( ORRA_COOKER_FLOAT3 n ) {
#ifdef __METAL_VERSION__
	const float len = length( n );
	const float3 u = ( len > 1e-6f ) ? ( n / len ) : float3( 0.0f, 0.0f, 1.0f );
	const float invL1 = 1.0f / max( abs( u.x ) + abs( u.y ) + abs( u.z ), 1e-6f );
	float ox = u.x * invL1;
	float oy = u.y * invL1;
	if ( u.z < 0.0f ) {
		const float sx = ( ox >= 0.0f ) ? 1.0f : -1.0f;
		const float sy = ( oy >= 0.0f ) ? 1.0f : -1.0f;
		const float nx = ( 1.0f - abs( oy ) ) * sx;
		const float ny = ( 1.0f - abs( ox ) ) * sy;
		ox = nx;
		oy = ny;
	}
	const int32_t qx = clamp( int32_t( round( clamp( ox, -1.0f, 1.0f ) * 127.0f ) ), -127, 127 );
	const int32_t qy = clamp( int32_t( round( clamp( oy, -1.0f, 1.0f ) * 127.0f ) ), -127, 127 );
	const uint32_t bx = uint32_t( qx + 127 ) & 0xFFu;
	const uint32_t by = uint32_t( qy + 127 ) & 0xFFu;
	return uint16_t( bx | ( by << 8u ) );
#else
	const float len = simd_length( n );
	const simd_float3 u = ( len > 1e-6f ) ? ( n / len ) : simd_float3{ 0.0f, 0.0f, 1.0f };
	const float invL1 = 1.0f / std::max( std::fabs( u.x ) + std::fabs( u.y ) + std::fabs( u.z ), 1e-6f );
	float ox = u.x * invL1;
	float oy = u.y * invL1;
	if ( u.z < 0.0f ) {
		const float sx = ( ox >= 0.0f ) ? 1.0f : -1.0f;
		const float sy = ( oy >= 0.0f ) ? 1.0f : -1.0f;
		const float nx = ( 1.0f - std::fabs( oy ) ) * sx;
		const float ny = ( 1.0f - std::fabs( ox ) ) * sy;
		ox = nx;
		oy = ny;
	}
	ox = std::clamp( ox, -1.0f, 1.0f );
	oy = std::clamp( oy, -1.0f, 1.0f );
	const int32_t qx = std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( ox * 127.0f ) ), -127, 127 );
	const int32_t qy = std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( oy * 127.0f ) ), -127, 127 );
	const uint32_t bx = static_cast<uint32_t>( qx + 127 ) & 0xFFu;
	const uint32_t by = static_cast<uint32_t>( qy + 127 ) & 0xFFu;
	return static_cast<uint16_t>( bx | ( by << 8u ) );
#endif
}

ORRA_COOKER_INLINE ORRA_COOKER_FLOAT3 cookerUnpackOctNormal16( uint16_t packed ) {
	const float fx = static_cast<float>( static_cast<int32_t>( packed & 0xFFu ) - 127 ) * ( 1.0f / 127.0f );
	const float fy =
		static_cast<float>( static_cast<int32_t>( ( packed >> 8u ) & 0xFFu ) - 127 ) * ( 1.0f / 127.0f );
#ifdef __METAL_VERSION__
	float3 n = float3( fx, fy, 1.0f - abs( fx ) - abs( fy ) );
	const float t = saturate( -n.z );
	n.x += ( n.x >= 0.0f ) ? -t : t;
	n.y += ( n.y >= 0.0f ) ? -t : t;
	return normalize( n );
#else
	const float nz = 1.0f - std::fabs( fx ) - std::fabs( fy );
	const float t = std::clamp( -nz, 0.0f, 1.0f );
	const float nx = fx + ( ( fx >= 0.0f ) ? -t : t );
	const float ny = fy + ( ( fy >= 0.0f ) ? -t : t );
	const simd_float3 v{ nx, ny, nz };
	const float len = simd_length( v );
	return ( len > 1e-6f ) ? ( v / len ) : simd_float3{ 0.0f, 0.0f, 1.0f };
#endif
}

ORRA_COOKER_INLINE uint16_t cookerPackTangentSign16( ORRA_COOKER_FLOAT3 tangent, ORRA_COOKER_FLOAT3 normal,
													 float handednessSign ) {
#ifdef __METAL_VERSION__
	const float3 n = ( length( normal ) > 1e-6f ) ? normalize( normal ) : float3( 0.0f, 0.0f, 1.0f );
	const float3 up = ( abs( n.z ) < 0.999f ) ? float3( 0.0f, 0.0f, 1.0f ) : float3( 1.0f, 0.0f, 0.0f );
	const float3 b0 = normalize( cross( up, n ) );
	const float3 b1 = cross( n, b0 );
	const float angle = atan2( dot( tangent, b1 ), dot( tangent, b0 ) );
	const float norm = fract( angle * ( 1.0f / 6.28318530718f ) + 1.0f );
	const uint32_t qAngle = min( uint32_t( round( norm * 32767.0f ) ), 32767u );
	const uint32_t signBit = ( handednessSign < 0.0f ) ? 1u : 0u;
	return uint16_t( ( qAngle << 1u ) | signBit );
#else
	const float nLen = simd_length( normal );
	const simd_float3 n = ( nLen > 1e-6f ) ? ( normal / nLen ) : simd_float3{ 0.0f, 0.0f, 1.0f };
	const simd_float3 up =
		( std::fabs( n.z ) < 0.999f ) ? simd_float3{ 0.0f, 0.0f, 1.0f } : simd_float3{ 1.0f, 0.0f, 0.0f };
	const simd_float3 b0 = simd_normalize( simd_cross( up, n ) );
	const simd_float3 b1 = simd_cross( n, b0 );
	const float angle = std::atan2( simd_dot( tangent, b1 ), simd_dot( tangent, b0 ) );
	float norm = angle * ( 1.0f / 6.28318530718f );
	if ( norm < 0.0f ) {
		norm += 1.0f;
	}
	norm = std::clamp( norm, 0.0f, 1.0f );
	const uint32_t qAngle =
		std::min<uint32_t>( static_cast<uint32_t>( std::lrintf( norm * 32767.0f ) ), 32767u );
	const uint32_t signBit = ( handednessSign < 0.0f ) ? 1u : 0u;
	return static_cast<uint16_t>( ( qAngle << 1u ) | signBit );
#endif
}

ORRA_COOKER_INLINE float cookerUnpackTangentSign( uint16_t packed ) {
	return ( ( packed & 1u ) != 0u ) ? -1.0f : 1.0f;
}

} // namespace cooker
} // namespace engine

#undef ORRA_COOKER_CONST
#undef ORRA_COOKER_INLINE
#undef ORRA_COOKER_FLOAT2
#undef ORRA_COOKER_FLOAT3

#endif // ORRA_ENGINE_COOKER_NATIVE_GPU_ASSET_COOKER_H
