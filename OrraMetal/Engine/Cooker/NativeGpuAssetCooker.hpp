#pragma once

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Cooker/NativeGpuAssetCooker.h"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Persistence/Frontier/Sha256.hpp"
#include "Engine/Render/Neural/NeuralTextureCompression.h"
#include "Engine/Render/Visibility/GpuVisibility.h"
#include "Engine/World/ClusterLodDag.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <iterator>
#include <limits>
#include <numeric>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <unistd.h>
#include <utility>
#include <vector>

#if defined( __APPLE__ )
#include <Accelerate/Accelerate.h>
#include <compression.h>
#endif

namespace engine::cooker {

using engine::core::Uuid;

// ============================================================================
// Typed Cooker Errors (composes cleanly with engine::fx::Result)
// ============================================================================
enum class NativeCookError : uint8_t {
	Ok = 0,
	Disabled,
	InvalidInput,
	EmptyMesh,
	InvalidTopology,
	NonFiniteGeometry,
	MemoryBudgetExceeded,
	LimitExceeded,
	CompressionFailed,
	DecompressionFailed,
	BadMagic,
	UnsupportedVersion,
	TruncatedBundle,
	SizeMismatch,
	CorruptHeaderCrc,
	CorruptChunkMagic,
	CorruptChunkChecksum,
	CorruptChunkHash,
	ChunkOutOfBounds,
	MetalUnavailable,
	ShaderCompileFailed,
	PipelineCreateFailed,
	GpuDispatchFailed,
	MetalIoFailed,
	IoError,
};

[[nodiscard]] constexpr const char* nativeCookErrorName( NativeCookError err ) noexcept {
	switch ( err ) {
		case NativeCookError::Ok:
			return "Ok";
		case NativeCookError::Disabled:
			return "Disabled";
		case NativeCookError::InvalidInput:
			return "InvalidInput";
		case NativeCookError::EmptyMesh:
			return "EmptyMesh";
		case NativeCookError::InvalidTopology:
			return "InvalidTopology";
		case NativeCookError::NonFiniteGeometry:
			return "NonFiniteGeometry";
		case NativeCookError::MemoryBudgetExceeded:
			return "MemoryBudgetExceeded";
		case NativeCookError::LimitExceeded:
			return "LimitExceeded";
		case NativeCookError::CompressionFailed:
			return "CompressionFailed";
		case NativeCookError::DecompressionFailed:
			return "DecompressionFailed";
		case NativeCookError::BadMagic:
			return "BadMagic";
		case NativeCookError::UnsupportedVersion:
			return "UnsupportedVersion";
		case NativeCookError::TruncatedBundle:
			return "TruncatedBundle";
		case NativeCookError::SizeMismatch:
			return "SizeMismatch";
		case NativeCookError::CorruptHeaderCrc:
			return "CorruptHeaderCrc";
		case NativeCookError::CorruptChunkMagic:
			return "CorruptChunkMagic";
		case NativeCookError::CorruptChunkChecksum:
			return "CorruptChunkChecksum";
		case NativeCookError::CorruptChunkHash:
			return "CorruptChunkHash";
		case NativeCookError::ChunkOutOfBounds:
			return "ChunkOutOfBounds";
		case NativeCookError::MetalUnavailable:
			return "MetalUnavailable";
		case NativeCookError::ShaderCompileFailed:
			return "ShaderCompileFailed";
		case NativeCookError::PipelineCreateFailed:
			return "PipelineCreateFailed";
		case NativeCookError::GpuDispatchFailed:
			return "GpuDispatchFailed";
		case NativeCookError::MetalIoFailed:
			return "MetalIoFailed";
		case NativeCookError::IoError:
			return "IoError";
	}
	return "UnknownNativeCookError";
}

// ============================================================================
// Mirrored Strict JSON Config (Engine/Config/Cooker/native_gpu_asset_cooker_config.json)
// ============================================================================
struct NativeGpuAssetCookerConfig {
	bool enabled = true;
	uint32_t maxMeshletVertices = 64u;
	uint32_t maxMeshletTriangles = 124u;
	uint32_t vertexCacheSize = 32u;
	uint32_t maxLodLevels = 4u;
	float lodSimplifyRatio = 0.45f;
	float lodErrorThresholdM = 0.002f;
	float minMonotonicErrorRatio = 1.25f;
	uint32_t astcBlockWidth = 4u;
	uint32_t astcBlockHeight = 4u;
	float kaiserAlpha = 4.0f;
	float kaiserRadius = 3.0f;
	uint32_t ntcTileSize = 8u;
	uint32_t ntcLatentChannels = 2u;
	uint32_t ntcQuantBits = 4u;
	uint32_t textureQualityIterations = 2u;
	std::string chunkCompressionCodec = "lzfse";
	uint32_t chunkCompressionLevel = 5u;
	uint32_t chunkBlockSizeBytes = 262144u;
	uint32_t sectionAlignmentBytes = 64u;
	uint32_t threadWorkerBudget = 18u;
	uint32_t memoryBudgetMib = 512u;
	bool verifyChecksumOnUnpack = true;
	bool enableGpuAcceleration = true;
	float minTargetPsnrDb = 30.0f;

	[[nodiscard]] ChunkCompressionCodec resolvedChunkCodec() const noexcept {
		if ( chunkCompressionCodec == "lz4" ) {
			return kChunkLz4;
		}
		if ( chunkCompressionCodec == "lzfse" ) {
			return kChunkLzfse;
		}
		return kChunkUncompressed;
	}

	[[nodiscard]] CookedTextureCodec resolvedAstcCodec() const noexcept {
		if ( astcBlockWidth == 6u && astcBlockHeight == 6u ) {
			return kCodecAstc6x6Ldr;
		}
		if ( astcBlockWidth == 8u && astcBlockHeight == 8u ) {
			return kCodecAstc8x8Ldr;
		}
		return kCodecAstc4x4Ldr;
	}

	[[nodiscard]] static engine::core::ConfigResult<NativeGpuAssetCookerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		NativeGpuAssetCookerConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );
		cfg.maxMeshletVertices = r.requireUint( "max_meshlet_vertices", 3u, 256u );
		cfg.maxMeshletTriangles = r.requireUint( "max_meshlet_triangles", 1u, 1024u );
		cfg.vertexCacheSize = r.requireUint( "vertex_cache_size", 8u, 128u );
		cfg.maxLodLevels = r.requireUint( "max_lod_levels", 1u, 16u );
		cfg.lodSimplifyRatio = r.requireFloat( "lod_simplify_ratio", 0.1f, 0.95f );
		cfg.lodErrorThresholdM = r.requireFloat( "lod_error_threshold_m", 1e-5f, 100.0f );
		cfg.minMonotonicErrorRatio = r.requireFloat( "min_monotonic_error_ratio", 1.01f, 16.0f );
		cfg.astcBlockWidth = r.requireUint( "astc_block_width", 4u, 8u );
		cfg.astcBlockHeight = r.requireUint( "astc_block_height", 4u, 8u );
		cfg.kaiserAlpha = r.requireFloat( "kaiser_alpha", 0.5f, 12.0f );
		cfg.kaiserRadius = r.requireFloat( "kaiser_radius", 1.0f, 8.0f );
		cfg.ntcTileSize = r.requireUint( "ntc_tile_size", 8u, 16u );
		cfg.ntcLatentChannels = r.requireUint( "ntc_latent_channels", 1u, 4u );
		cfg.ntcQuantBits = r.requireUint( "ntc_quant_bits", 4u, 8u );
		cfg.textureQualityIterations = r.requireUint( "texture_quality_iterations", 1u, 16u );
		cfg.chunkCompressionCodec = r.requireString( "chunk_compression_codec" );
		cfg.chunkCompressionLevel = r.requireUint( "chunk_compression_level", 0u, 9u );
		cfg.chunkBlockSizeBytes = r.requirePowerOfTwoUint( "chunk_block_size_bytes", 4096u, 16777216u );
		cfg.sectionAlignmentBytes = r.requirePowerOfTwoUint( "section_alignment_bytes", 16u, 65536u );
		cfg.threadWorkerBudget = r.requireUint( "thread_worker_budget", 1u, 256u );
		cfg.memoryBudgetMib = r.requireUint( "memory_budget_mib", 1u, 65536u );
		cfg.verifyChecksumOnUnpack = r.requireBool( "verify_checksum_on_unpack" );
		cfg.enableGpuAcceleration = r.requireBool( "enable_gpu_acceleration" );
		cfg.minTargetPsnrDb = r.requireFloat( "min_target_psnr_db", 10.0f, 80.0f );

		if ( r.ok() ) {
			const bool validAstcW =
				( cfg.astcBlockWidth == 4u || cfg.astcBlockWidth == 6u || cfg.astcBlockWidth == 8u );
			if ( !validAstcW || cfg.astcBlockWidth != cfg.astcBlockHeight ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "astc_block_width",
						"ASTC block footprint must be square 4x4, 6x6, or 8x8" );
			}
		}
		if ( r.ok() && cfg.ntcTileSize != 8u && cfg.ntcTileSize != 16u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "ntc_tile_size",
					"ntc_tile_size must be 8 or 16" );
		}
		if ( r.ok() && cfg.ntcQuantBits != 4u && cfg.ntcQuantBits != 8u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "ntc_quant_bits",
					"ntc_quant_bits must be 4 or 8" );
		}
		if ( r.ok() && cfg.chunkCompressionCodec != "uncompressed" && cfg.chunkCompressionCodec != "lz4" &&
			 cfg.chunkCompressionCodec != "lzfse" ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "chunk_compression_codec",
					"chunk_compression_codec must be 'uncompressed', 'lz4', or 'lzfse'" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<NativeGpuAssetCookerConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<NativeGpuAssetCookerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const NativeGpuAssetCookerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<NativeGpuAssetCookerConfig>( "Cooker/NativeGpuAssetCooker" );
	}
};

// ============================================================================
// Cooked Meshlet + ClusterLodDag Output Container
// ============================================================================
struct CookedLodLevelSpan {
	uint32_t lodLevel = 0u;
	uint32_t firstMeshlet = 0u;
	uint32_t meshletCount = 0u;
	uint32_t vertexCount = 0u;
	uint32_t triangleCount = 0u;
	float maxGeometricErrorM = 0.0f;
};

struct CookedMeshAssetV2 {
	std::array<float, 3> boundsMin{ 0.0f, 0.0f, 0.0f };
	std::array<float, 3> boundsMax{ 0.0f, 0.0f, 0.0f };
	std::vector<QuantizedVertex16> quantizedVertices;
	std::vector<uint32_t> optimizedIndices;
	std::vector<CookVertex> lodVertices;
	std::vector<uint32_t> meshletVertexIndices;
	std::vector<uint8_t> meshletPrimIndices;
	std::vector<CookedMeshletV2> meshlets;
	std::vector<CookedLodLevelSpan> lodSpans;
	std::vector<engine::world::ClusterDagNode> dagNodes;
	CookerThroughputStats stats{};
};

struct CookedMipLevelData {
	uint32_t width = 0u;
	uint32_t height = 0u;
	uint32_t blocksX = 0u;
	uint32_t blocksY = 0u;
	uint32_t bytesPerRow = 0u;
	CookedTextureCodec codec = kCodecRgba8Unorm;
	std::vector<uint8_t> bytes;
};

struct StreamChunkInput {
	std::span<const uint8_t> payload{};
	uint16_t mipOrLodLevel = 0u;
	uint16_t flags = kChunkFlagNone;
};

namespace detail {

[[nodiscard]] inline uint32_t expandBits8( uint32_t v ) noexcept {
	v &= 0xFFu;
	v = ( v | ( v << 8u ) ) & 0x0000F00Fu;
	v = ( v | ( v << 4u ) ) & 0x000C30C3u;
	v = ( v | ( v << 2u ) ) & 0x00249249u;
	return v;
}

// Skilling (2004) exact 24-bit 3D Hilbert curve index (256^3 = 16.7M spatial cells)
// enabling a blazing 2-pass 12-bit LSD radix sort in L1 cache.
[[nodiscard]] inline uint32_t hilbertIndex3D8( uint32_t ix, uint32_t iy, uint32_t iz ) noexcept {
	uint32_t x[3] = { ix & 255u, iy & 255u, iz & 255u };
	uint32_t q = 1u << 7u;
	while ( q > 1u ) {
		const uint32_t p = q - 1u;
		for ( uint32_t i = 0u; i < 3u; ++i ) {
			if ( ( x[i] & q ) != 0u ) {
				x[0] ^= p;
			} else {
				const uint32_t t = ( x[0] ^ x[i] ) & p;
				x[0] ^= t;
				x[i] ^= t;
			}
		}
		q >>= 1u;
	}
	for ( uint32_t i = 1u; i < 3u; ++i ) {
		x[i] ^= x[i - 1u];
	}
	uint32_t t = 0u;
	q = 1u << 7u;
	while ( q > 1u ) {
		if ( ( x[2] & q ) != 0u ) {
			t ^= ( q - 1u );
		}
		q >>= 1u;
	}
	for ( uint32_t i = 0u; i < 3u; ++i ) {
		x[i] ^= t;
	}
	return ( expandBits8( x[0] ) << 2u ) | ( expandBits8( x[1] ) << 1u ) | expandBits8( x[2] );
}

[[nodiscard]] inline simd_float4 computeRitterSphere( std::span<const simd_float3> pts ) noexcept {
	if ( pts.empty() ) {
		return simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f };
	}
	simd_float3 bmin = pts[0];
	simd_float3 bmax = pts[0];
	for ( size_t i = 1u; i < pts.size(); ++i ) {
		bmin = simd_min( bmin, pts[i] );
		bmax = simd_max( bmax, pts[i] );
	}
	simd_float3 center = ( bmin + bmax ) * 0.5f;
	float radSq = 0.0f;
	for ( const auto& p : pts ) {
		radSq = std::max( radSq, simd_length_squared( p - center ) );
	}
	float radius = std::sqrt( radSq );
	for ( int pass = 0; pass < 2; ++pass ) {
		for ( const auto& p : pts ) {
			const simd_float3 d = p - center;
			const float dSq = simd_length_squared( d );
			if ( dSq > radius * radius ) {
				const float dist = std::sqrt( dSq );
				const float newR = 0.5f * ( radius + dist );
				center += d * ( ( newR - radius ) / dist );
				radius = newR;
			}
		}
	}
	for ( const auto& p : pts ) {
		const float dist = simd_length( p - center );
		if ( dist > radius ) {
			radius = dist;
		}
	}
	return simd_float4{ center.x, center.y, center.z, radius + 1e-5f };
}

[[nodiscard]] inline simd_float4 mergeSpheresExact( simd_float4 a, simd_float4 b ) noexcept {
	const simd_float3 da = b.xyz - a.xyz;
	const float dist = simd_length( da );
	if ( dist + b.w <= a.w ) {
		return a;
	}
	if ( dist + a.w <= b.w ) {
		return b;
	}
	const float newR = 0.5f * ( a.w + b.w + dist );
	const simd_float3 newC = ( dist > 1e-7f ) ? ( a.xyz + da * ( ( newR - a.w ) / dist ) ) : a.xyz;
	return simd_float4{ newC.x, newC.y, newC.z, newR + 1e-5f };
}

struct Quadric4x4 {
	float a00 = 0.0f, a01 = 0.0f, a02 = 0.0f, a03 = 0.0f;
	float a11 = 0.0f, a12 = 0.0f, a13 = 0.0f;
	float a22 = 0.0f, a23 = 0.0f;
	float a33 = 0.0f;
	float totalArea = 0.0f;

	void addPlane( float a, float b, float c, float d, float weight ) noexcept {
		a00 += weight * a * a;
		a01 += weight * a * b;
		a02 += weight * a * c;
		a03 += weight * a * d;
		a11 += weight * b * b;
		a12 += weight * b * c;
		a13 += weight * b * d;
		a22 += weight * c * c;
		a23 += weight * c * d;
		a33 += weight * d * d;
		totalArea += weight;
	}

	void add( const Quadric4x4& o ) noexcept {
		a00 += o.a00;
		a01 += o.a01;
		a02 += o.a02;
		a03 += o.a03;
		a11 += o.a11;
		a12 += o.a12;
		a13 += o.a13;
		a22 += o.a22;
		a23 += o.a23;
		a33 += o.a33;
		totalArea += o.totalArea;
	}

	[[nodiscard]] float evaluate( simd_float3 p ) const noexcept {
		const float x = p.x, y = p.y, z = p.z;
		const float e = a00 * x * x + 2.0f * a01 * x * y + 2.0f * a02 * x * z + 2.0f * a03 * x +
						a11 * y * y + 2.0f * a12 * y * z + 2.0f * a13 * y + a22 * z * z + 2.0f * a23 * z +
						a33;
		return std::max( 0.0f, e );
	}

	[[nodiscard]] bool solveOptimal( simd_float3& outPos ) const noexcept {
		const double m00 = double( a00 ), m01 = double( a01 ), m02 = double( a02 );
		const double m11 = double( a11 ), m12 = double( a12 ), m22 = double( a22 );
		const double det = m00 * ( m11 * m22 - m12 * m12 ) - m01 * ( m01 * m22 - m12 * m02 ) +
						   m02 * ( m01 * m12 - m11 * m02 );
		const double trace = std::max( m00 + m11 + m22, 1e-12 );
		if ( std::fabs( det ) <= 1e-6 * trace * trace * trace ) {
			return false;
		}
		const double b0 = -double( a03 ), b1 = -double( a13 ), b2 = -double( a23 );
		const double invDet = 1.0 / det;
		const double x = ( b0 * ( m11 * m22 - m12 * m12 ) - m01 * ( b1 * m22 - m12 * b2 ) +
						   m02 * ( b1 * m12 - m11 * b2 ) ) *
						 invDet;
		const double y = ( m00 * ( b1 * m22 - m12 * b2 ) - b0 * ( m01 * m22 - m12 * m02 ) +
						   m02 * ( m01 * b2 - b1 * m02 ) ) *
						 invDet;
		const double z = ( m00 * ( m11 * b2 - b1 * m12 ) - m01 * ( m01 * b2 - b1 * m02 ) +
						   b0 * ( m01 * m12 - m11 * m02 ) ) *
						 invDet;
		if ( !std::isfinite( x ) || !std::isfinite( y ) || !std::isfinite( z ) ) {
			return false;
		}
		outPos = simd_float3{ static_cast<float>( x ), static_cast<float>( y ), static_cast<float>( z ) };
		return true;
	}
};

[[nodiscard]] inline uint32_t readBits128( const uint32_t blk[4], uint32_t bitPos, uint32_t bitCount ) noexcept {
	uint32_t out = 0u;
	for ( uint32_t b = 0u; b < bitCount; ++b ) {
		const uint32_t p = bitPos + b;
		const uint32_t bit = ( blk[p >> 5u] >> ( p & 31u ) ) & 1u;
		out |= ( bit << b );
	}
	return out;
}

[[nodiscard]] inline uint32_t readBitsReversed128( const uint32_t blk[4], uint32_t logicalBitPos,
												   uint32_t bitCount ) noexcept {
	uint32_t out = 0u;
	for ( uint32_t b = 0u; b < bitCount; ++b ) {
		const uint32_t p = 127u - ( logicalBitPos + b );
		const uint32_t bit = ( blk[p >> 5u] >> ( p & 31u ) ) & 1u;
		out |= ( bit << b );
	}
	return out;
}

inline void writeBits128( uint32_t blk[4], uint32_t bitPos, uint32_t bitCount, uint32_t val ) noexcept {
	for ( uint32_t b = 0u; b < bitCount; ++b ) {
		if ( ( ( val >> b ) & 1u ) != 0u ) {
			const uint32_t p = bitPos + b;
			blk[p >> 5u] |= ( 1u << ( p & 31u ) );
		}
	}
}

inline void writeBitsReversed128( uint32_t blk[4], uint32_t logicalBitPos, uint32_t bitCount,
								  uint32_t val ) noexcept {
	for ( uint32_t b = 0u; b < bitCount; ++b ) {
		if ( ( ( val >> b ) & 1u ) != 0u ) {
			const uint32_t p = 127u - ( logicalBitPos + b );
			blk[p >> 5u] |= ( 1u << ( p & 31u ) );
		}
	}
}

[[nodiscard]] inline uint32_t astcInfillWeightCpu( uint32_t s, uint32_t t, uint32_t blockW, uint32_t blockH,
												   uint32_t gridW, uint32_t gridH,
												   const uint32_t* unqWeights ) noexcept {
	if ( gridW == blockW && gridH == blockH ) {
		return unqWeights[t * gridW + s];
	}
	const uint32_t Ds = ( 1024u + ( blockW >> 1u ) ) / ( blockW - 1u );
	const uint32_t Dt = ( 1024u + ( blockH >> 1u ) ) / ( blockH - 1u );
	const uint32_t cs = Ds * s;
	const uint32_t ct = Dt * t;
	const uint32_t gs = ( cs * ( gridW - 1u ) + 32u ) >> 6u;
	const uint32_t gt = ( ct * ( gridH - 1u ) + 32u ) >> 6u;
	const uint32_t js = gs >> 4u;
	const uint32_t fs = gs & 15u;
	const uint32_t jt = gt >> 4u;
	const uint32_t ft = gt & 15u;
	const uint32_t w11 = ( fs * ft + 8u ) >> 4u;
	const uint32_t w10 = ft - w11;
	const uint32_t w01 = fs - w11;
	const uint32_t w00 = 16u - fs - ft + w11;
	const uint32_t p00 = unqWeights[jt * gridW + js];
	const uint32_t p01 = ( js + 1u < gridW ) ? unqWeights[jt * gridW + js + 1u] : 0u;
	const uint32_t p10 = ( jt + 1u < gridH ) ? unqWeights[( jt + 1u ) * gridW + js] : 0u;
	const uint32_t p11 =
		( js + 1u < gridW && jt + 1u < gridH ) ? unqWeights[( jt + 1u ) * gridW + js + 1u] : 0u;
	return ( p00 * w00 + p01 * w01 + p10 * w10 + p11 * w11 + 8u ) >> 4u;
}

[[nodiscard]] inline float besselI0Cpu( float x ) noexcept {
	float sum = 1.0f;
	float term = 1.0f;
	const float hx = 0.5f * x;
	const float hx2 = hx * hx;
	for ( uint32_t k = 1u; k <= 12u; ++k ) {
		const float fk = static_cast<float>( k );
		term *= hx2 / ( fk * fk );
		sum += term;
	}
	return sum;
}

[[nodiscard]] inline float kaiserWeightCpu( float x, float radius, float alpha, float invI0 ) noexcept {
	const float ax = std::fabs( x );
	if ( ax >= radius ) {
		return 0.0f;
	}
	const float ratio = ax / radius;
	const float sinc = ( ax < 1e-5f ) ? 1.0f : ( std::sin( 3.14159265f * x ) / ( 3.14159265f * x ) );
	return sinc * besselI0Cpu( alpha * std::sqrt( std::max( 0.0f, 1.0f - ratio * ratio ) ) ) * invI0;
}

[[nodiscard]] inline float srgbToLinearCpu( float c ) noexcept {
	const float x = std::clamp( c, 0.0f, 1.0f );
	return ( x <= 0.04045f ) ? ( x * ( 1.0f / 12.92f ) )
							 : std::pow( ( x + 0.055f ) * ( 1.0f / 1.055f ), 2.4f );
}

[[nodiscard]] inline float linearToSrgbCpu( float c ) noexcept {
	const float x = std::clamp( c, 0.0f, 1.0f );
	return ( x <= 0.0031308f ) ? ( x * 12.92f ) : ( 1.055f * std::pow( x, 1.0f / 2.4f ) - 0.055f );
}

inline uint32_t computeOrckV2HeaderCrc( const OrckV2BundleHeader& hdr,
										std::span<const uint8_t> chunkTableBytes = {} ) noexcept {
	OrckV2BundleHeader copy = hdr;
	copy.headerCrc32 = 0u;
	uint32_t crc = engine::core::fastCrc32Update( 0u, &copy, sizeof( copy ) );
	if ( !chunkTableBytes.empty() ) {
		crc = engine::core::fastCrc32Update( crc, chunkTableBytes.data(), chunkTableBytes.size() );
	}
	return crc;
}

inline std::vector<uint8_t>& cookerCompressionScratch( size_t needed ) {
	static thread_local std::vector<uint8_t> scratch;
	if ( scratch.size() < needed ) {
		scratch.resize( needed );
	}
	return scratch;
}

[[nodiscard]] inline bool checkedAddU64( uint64_t a, uint64_t b, uint64_t& out ) noexcept {
	if ( a > UINT64_MAX - b ) {
		return false;
	}
	out = a + b;
	return true;
}

[[nodiscard]] inline bool checkedAlignUpU64( uint64_t value, uint64_t alignment, uint64_t& out ) noexcept {
	if ( alignment <= 1u ) {
		out = value;
		return true;
	}
	const uint64_t rem = value % alignment;
	if ( rem == 0u ) {
		out = value;
		return true;
	}
	return checkedAddU64( value, alignment - rem, out );
}

} // namespace detail

// ============================================================================
// QuantizedVertex16 Pack / Unpack (3x leaner than CookVertex)
// ============================================================================
[[nodiscard]] inline QuantizedVertex16 packQuantizedVertex16( const CookVertex& v,
															  const std::array<float, 3>& bmin,
															  const std::array<float, 3>& bmax,
															  uint16_t flags = 0u ) noexcept {
	QuantizedVertex16 q{};
	const float p[3] = { v.px, v.py, v.pz };
	for ( uint32_t c = 0u; c < 3u; ++c ) {
		const float center = 0.5f * ( bmin[c] + bmax[c] );
		const float halfExt = std::max( 0.5f * ( bmax[c] - bmin[c] ), 1e-5f );
		const float norm = std::clamp( ( p[c] - center ) / halfExt, -1.0f, 1.0f );
		q.pos[c] = static_cast<int16_t>(
			std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( norm * 32767.0f ) ), -32767, 32767 ) );
	}
	const simd_float3 n{ v.nx, v.ny, v.nz };
	const simd_float3 t{ v.tx, v.ty, v.tz };
	q.octNormal = cookerPackOctNormal16( n );
	// Encode tangent against the reconstructed octahedral normal (re-orthogonalized onto its
	// tangent plane) so decoder basis-pole switching at |n.z| == 0.999 never flips tangents 180 deg!
	const simd_float3 reconN = cookerUnpackOctNormal16( q.octNormal );
	const simd_float3 projT = t - reconN * simd_dot( t, reconN );
	const float projLen = simd_length( projT );
	const simd_float3 orthoT = ( projLen > 1e-6f ) ? ( projT / projLen ) : t;
	q.uv[0] = static_cast<uint16_t>(
		std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( std::clamp( v.u, 0.0f, 1.0f ) * 65535.0f ) ),
							 0, 65535 ) );
	q.uv[1] = static_cast<uint16_t>(
		std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( std::clamp( v.v, 0.0f, 1.0f ) * 65535.0f ) ),
							 0, 65535 ) );
	q.tangentSign = cookerPackTangentSign16( orthoT, reconN, v.tw );
	q.flags = flags;
	return q;
}

[[nodiscard]] inline CookVertex unpackQuantizedVertex16( const QuantizedVertex16& q,
														 const std::array<float, 3>& bmin,
														 const std::array<float, 3>& bmax ) noexcept {
	CookVertex v{};
	float p[3] = {};
	for ( uint32_t c = 0u; c < 3u; ++c ) {
		const float center = 0.5f * ( bmin[c] + bmax[c] );
		const float halfExt = std::max( 0.5f * ( bmax[c] - bmin[c] ), 1e-5f );
		p[c] = center + ( static_cast<float>( q.pos[c] ) * ( 1.0f / 32767.0f ) ) * halfExt;
	}
	v.px = p[0];
	v.py = p[1];
	v.pz = p[2];
	const simd_float3 n = cookerUnpackOctNormal16( q.octNormal );
	v.nx = n.x;
	v.ny = n.y;
	v.nz = n.z;
	const simd_float3 up =
		( std::fabs( n.z ) < 0.999f ) ? simd_float3{ 0.0f, 0.0f, 1.0f } : simd_float3{ 1.0f, 0.0f, 0.0f };
	const simd_float3 b0 = simd_normalize( simd_cross( up, n ) );
	const simd_float3 b1 = simd_cross( n, b0 );
	const float angle =
		( static_cast<float>( q.tangentSign >> 1u ) * ( 1.0f / 32767.0f ) ) * 6.28318530718f;
	const simd_float3 t = b0 * std::cos( angle ) + b1 * std::sin( angle );
	v.tx = t.x;
	v.ty = t.y;
	v.tz = t.z;
	v.tw = cookerUnpackTangentSign( q.tangentSign );
	v.u = static_cast<float>( q.uv[0] ) * ( 1.0f / 65535.0f );
	v.v = static_cast<float>( q.uv[1] ) * ( 1.0f / 65535.0f );
	return v;
}

// ============================================================================
// Exact O(1)-Per-Index FIFO ACMR + Forsyth Linear-Speed Vertex Cache Optimizer
// ============================================================================
[[nodiscard]] inline float computeAcmr( std::span<const uint32_t> indices, size_t vertexCount,
										uint32_t cacheSize ) {
	const size_t triCount = indices.size() / 3u;
	if ( triCount == 0u || vertexCount == 0u || cacheSize == 0u ) {
		return 0.0f;
	}
	const uint32_t* idx = indices.data();
	const size_t count = triCount * 3u;
	uint64_t misses = 0u;
	constexpr size_t kDirectTimestampMaxVertices = 16u * 1024u * 1024u;
	const uint64_t effCache = std::min<uint64_t>( cacheSize, count );
	if ( vertexCount <= kDirectTimestampMaxVertices ) {
		if ( effCache <= 0x7FFFFFFFull && count <= 0x7FFFFFFFull ) {
			std::vector<uint32_t> timestamps( vertexCount, 0u );
			const uint32_t cSize = static_cast<uint32_t>( effCache );
			uint32_t time = cSize + 1u;
			uint32_t* ts = timestamps.data();
			for ( size_t i = 0u; i < count; ++i ) {
				const uint32_t v = idx[i];
				if ( static_cast<size_t>( v ) < vertexCount && time - ts[v] > cSize ) {
					ts[v] = time++;
					++misses;
				}
			}
		} else {
			std::vector<uint64_t> timestamps( vertexCount, 0u );
			uint64_t time = effCache + 1ull;
			uint64_t* ts = timestamps.data();
			for ( size_t i = 0u; i < count; ++i ) {
				const uint32_t v = idx[i];
				if ( static_cast<size_t>( v ) < vertexCount && time - ts[v] > effCache ) {
					ts[v] = time++;
					++misses;
				}
			}
		}
	} else {
		// Sparse / extreme-index fallback (e.g. indices containing UINT32_MAX):
		// exact FIFO ring avoids multi-GiB timestamp-table allocation.
		const size_t ringCap = static_cast<size_t>( effCache );
		std::vector<uint32_t> fifo( ringCap, 0u );
		size_t validCount = 0u;
		size_t writePos = 0u;
		for ( size_t i = 0u; i < count; ++i ) {
			const uint32_t v = idx[i];
			if ( static_cast<size_t>( v ) >= vertexCount ) {
				continue;
			}
			bool hit = false;
			for ( size_t k = 0u; k < validCount; ++k ) {
				if ( fifo[k] == v ) {
					hit = true;
					break;
				}
			}
			if ( !hit ) {
				fifo[writePos] = v;
				writePos = ( writePos + 1u == ringCap ) ? 0u : ( writePos + 1u );
				if ( validCount < ringCap ) {
					++validCount;
				}
				++misses;
			}
		}
	}
	return static_cast<float>( static_cast<double>( misses ) / static_cast<double>( triCount ) );
}

[[nodiscard]] inline float computeAcmr( std::span<const uint32_t> indices, uint32_t cacheSize ) {
	const size_t triCount = indices.size() / 3u;
	if ( triCount == 0u || cacheSize == 0u ) {
		return 0.0f;
	}
	uint32_t maxV = 0u;
	const size_t count = triCount * 3u;
	for ( size_t i = 0u; i < count; ++i ) {
		maxV = std::max( maxV, indices[i] );
	}
	return computeAcmr( indices, static_cast<size_t>( maxV ) + 1u, cacheSize );
}

inline void optimizeVertexCacheForsyth( std::span<const uint32_t> indices, uint32_t vertexCount,
										uint32_t cacheSize, std::vector<uint32_t>& outIndices,
										float& outAcmrBefore, float& outAcmrAfter ) {
	const uint32_t triCount = static_cast<uint32_t>( indices.size() / 3u );
	outIndices.resize( static_cast<size_t>( triCount ) * 3u );
	if ( triCount == 0u || vertexCount == 0u ) {
		outAcmrBefore = 0.0f;
		outAcmrAfter = 0.0f;
		return;
	}

	outAcmrBefore = computeAcmr( indices, vertexCount, cacheSize );

	// Classic 16-entry Forsyth scoring window achieves near-optimal ACMR on 16..64-entry
	// hardware FIFOs while cutting per-triangle cache maintenance work by >2x.
	const uint32_t effCache = std::clamp<uint32_t>( cacheSize, 8u, 16u );
	std::array<float, 16> cacheScoreLut{};
	constexpr float kLastTriScore = 0.75f;
	const float cacheScale = 1.0f / static_cast<float>( std::max<uint32_t>( effCache - 3u, 1u ) );
	for ( uint32_t p = 0u; p < effCache; ++p ) {
		if ( p < 3u ) {
			cacheScoreLut[p] = kLastTriScore;
		} else {
			const float s = 1.0f - static_cast<float>( p - 3u ) * cacheScale;
			cacheScoreLut[p] = std::pow( std::max( s, 0.0f ), 1.5f );
		}
	}
	constexpr uint32_t kValLutSize = 64u;
	std::array<float, kValLutSize> valenceScoreLut{};
	valenceScoreLut[0] = -1.0f;
	for ( uint32_t v = 1u; v < kValLutSize; ++v ) {
		valenceScoreLut[v] = 2.0f * std::pow( static_cast<float>( v ), -0.5f );
	}
	auto calcVertScore = [&]( int32_t cachePos, uint32_t valence ) noexcept -> float {
		if ( valence == 0u ) {
			return -1.0f;
		}
		float score = ( cachePos >= 0 && static_cast<uint32_t>( cachePos ) < effCache )
						  ? cacheScoreLut[static_cast<uint32_t>( cachePos )]
						  : 0.0f;
		score += ( valence < kValLutSize ) ? valenceScoreLut[valence]
										   : ( 2.0f / std::sqrt( static_cast<float>( valence ) ) );
		return score;
	};

	const uint32_t* idxPtr = indices.data();
	std::vector<uint32_t> vertValence( vertexCount, 0u );
	for ( uint32_t i = 0u; i < triCount * 3u; ++i ) {
		++vertValence[idxPtr[i]];
	}
	std::vector<uint32_t> adjOffset( vertexCount + 1u, 0u );
	for ( uint32_t v = 0u; v < vertexCount; ++v ) {
		adjOffset[v + 1u] = adjOffset[v] + vertValence[v];
	}
	std::vector<uint32_t> adjTris( adjOffset[vertexCount], 0u );
	std::vector<uint32_t> writeCursor( adjOffset.begin(), adjOffset.begin() + vertexCount );
	for ( uint32_t t = 0u; t < triCount; ++t ) {
		adjTris[writeCursor[idxPtr[t * 3u + 0u]]++] = t;
		adjTris[writeCursor[idxPtr[t * 3u + 1u]]++] = t;
		adjTris[writeCursor[idxPtr[t * 3u + 2u]]++] = t;
	}

	std::vector<int16_t> vertCachePos( vertexCount, -1 );
	std::vector<float> vertScore( vertexCount, 0.0f );
	for ( uint32_t v = 0u; v < vertexCount; ++v ) {
		vertScore[v] = calcVertScore( -1, vertValence[v] );
	}
	std::vector<uint8_t> triEmitted( triCount, 0u );
	std::vector<uint32_t> liveStart( adjOffset.begin(), adjOffset.begin() + vertexCount );

	std::array<uint32_t, 20> cache{};
	uint32_t cacheLen = 0u;
	uint32_t scanCursor = 0u;

	uint32_t* outPtr = outIndices.data();
	const uint32_t* adjPtr = adjTris.data();
	const uint32_t* offPtr = adjOffset.data();
	uint32_t* livePtr = liveStart.data();
	uint32_t* valPtr = vertValence.data();
	int16_t* posPtr = vertCachePos.data();
	float* scorePtr = vertScore.data();
	uint8_t* emitPtr = triEmitted.data();

	auto findFallbackTri = [&]() noexcept -> uint32_t {
		while ( scanCursor < triCount && emitPtr[scanCursor] != 0u ) {
			++scanCursor;
		}
		return ( scanCursor < triCount ) ? scanCursor : 0xFFFFFFFFu;
	};

	uint32_t nextTri = findFallbackTri();
	uint32_t emittedCount = 0u;

	while ( emittedCount < triCount && nextTri != 0xFFFFFFFFu ) {
		const uint32_t v0 = idxPtr[nextTri * 3u + 0u];
		const uint32_t v1 = idxPtr[nextTri * 3u + 1u];
		const uint32_t v2 = idxPtr[nextTri * 3u + 2u];
		outPtr[emittedCount * 3u + 0u] = v0;
		outPtr[emittedCount * 3u + 1u] = v1;
		outPtr[emittedCount * 3u + 2u] = v2;
		++emittedCount;
		emitPtr[nextTri] = 1u;

		const uint32_t triVerts[3] = { v0, v1, v2 };
		for ( uint32_t k = 0u; k < 3u; ++k ) {
			const uint32_t v = triVerts[k];
			if ( valPtr[v] > 0u ) {
				--valPtr[v];
			}
			const int16_t oldPos = posPtr[v];
			uint32_t moveEnd = ( oldPos >= 0 ) ? static_cast<uint32_t>( oldPos ) : cacheLen;
			if ( oldPos < 0 ) {
				if ( cacheLen < effCache + 3u ) {
					++cacheLen;
				} else {
					moveEnd = effCache + 2u;
					posPtr[cache[moveEnd]] = -1;
				}
			}
			for ( uint32_t p = moveEnd; p > 0u; --p ) {
				const uint32_t shifted = cache[p - 1u];
				cache[p] = shifted;
				posPtr[shifted] = static_cast<int16_t>( p );
			}
			cache[0] = v;
			posPtr[v] = 0;
		}

		for ( uint32_t p = 0u; p < cacheLen; ++p ) {
			const uint32_t cv = cache[p];
			if ( p >= effCache ) {
				posPtr[cv] = -1;
				scorePtr[cv] = calcVertScore( -1, valPtr[cv] );
			} else {
				scorePtr[cv] = calcVertScore( static_cast<int32_t>( p ), valPtr[cv] );
			}
		}
		if ( cacheLen > effCache ) {
			cacheLen = effCache;
		}

		uint32_t bestTri = 0xFFFFFFFFu;
		float bestScore = -1.0f;
		for ( uint32_t p = 0u; p < cacheLen; ++p ) {
			const uint32_t cv = cache[p];
			if ( valPtr[cv] == 0u ) {
				continue;
			}
			uint32_t cur = livePtr[cv];
			const uint32_t end = offPtr[cv + 1u];
			while ( cur < end && emitPtr[adjPtr[cur]] != 0u ) {
				++cur;
			}
			livePtr[cv] = cur;
			for ( uint32_t a = cur; a < end; ++a ) {
				const uint32_t cand = adjPtr[a];
				if ( emitPtr[cand] != 0u ) {
					continue;
				}
				const float sc = scorePtr[idxPtr[cand * 3u + 0u]] + scorePtr[idxPtr[cand * 3u + 1u]] +
								 scorePtr[idxPtr[cand * 3u + 2u]];
				if ( sc > bestScore ) {
					bestScore = sc;
					bestTri = cand;
				}
			}
		}
		nextTri = ( bestTri != 0xFFFFFFFFu ) ? bestTri : findFallbackTri();
	}

	outAcmrAfter = computeAcmr( outIndices, vertexCount, cacheSize );
}

// ============================================================================
// 3D Hilbert-Curve Spatial Meshlet Builder + Bounds / Normal Cones + QEM LODs
// ============================================================================
namespace detail {

inline void buildHilbertMeshletsForLevel( std::span<const CookVertex> levelVerts,
										  std::span<const uint32_t> levelIndices, uint32_t baseVertexOffset,
										  const std::array<float, 3>& bmin, const std::array<float, 3>& bmax,
										  uint32_t lodLevel, float maxGeometricErrorM,
										  const NativeGpuAssetCookerConfig& cfg,
										  std::vector<CookedMeshletV2>& outMeshlets,
										  std::vector<uint32_t>& outVertIndices,
										  std::vector<uint8_t>& outPrimIndices ) {
	const uint32_t triCount = static_cast<uint32_t>( levelIndices.size() / 3u );
	if ( triCount == 0u || levelVerts.empty() ) {
		return;
	}
	const float invEx = 255.0f / std::max( bmax[0] - bmin[0], 1e-5f );
	const float invEy = 255.0f / std::max( bmax[1] - bmin[1], 1e-5f );
	const float invEz = 255.0f / std::max( bmax[2] - bmin[2], 1e-5f );

	struct TriKey {
		uint32_t key;
		uint32_t triIdx;
	};
	std::vector<TriKey> triKeys( triCount );
	const CookVertex* vPtr = levelVerts.data();
	const uint32_t* iPtr = levelIndices.data();

	auto fillKey = [&]( size_t t ) {
		const CookVertex& va = vPtr[iPtr[t * 3u + 0u]];
		const CookVertex& vb = vPtr[iPtr[t * 3u + 1u]];
		const CookVertex& vc = vPtr[iPtr[t * 3u + 2u]];
		const float cx = ( va.px + vb.px + vc.px ) * ( 1.0f / 3.0f );
		const float cy = ( va.py + vb.py + vc.py ) * ( 1.0f / 3.0f );
		const float cz = ( va.pz + vb.pz + vc.pz ) * ( 1.0f / 3.0f );
		const uint32_t ix = static_cast<uint32_t>( std::clamp( ( cx - bmin[0] ) * invEx, 0.0f, 255.0f ) );
		const uint32_t iy = static_cast<uint32_t>( std::clamp( ( cy - bmin[1] ) * invEy, 0.0f, 255.0f ) );
		const uint32_t iz = static_cast<uint32_t>( std::clamp( ( cz - bmin[2] ) * invEz, 0.0f, 255.0f ) );
		triKeys[t] = TriKey{ hilbertIndex3D8( ix, iy, iz ), static_cast<uint32_t>( t ) };
	};
	if ( triCount >= 4096u && cfg.threadWorkerBudget > 1u ) {
		engine::core::allCoreTeam().parallelForDeterministic( triCount, fillKey,
			::engine::jobs::workerCeiling( cfg.threadWorkerBudget ) );
	} else {
		for ( size_t t = 0u; t < triCount; ++t ) {
			fillKey( t );
		}
	}

	// O(N) 2-pass 12-bit LSD radix sort over 24-bit 3D Hilbert space-filling curve (fits in L1D).
	std::vector<TriKey> scratch( triCount );
	std::array<uint32_t, 4096> counts{};
	for ( uint32_t pass = 0u; pass < 2u; ++pass ) {
		const uint32_t shift = pass * 12u;
		counts.fill( 0u );
		for ( uint32_t i = 0u; i < triCount; ++i ) {
			++counts[( triKeys[i].key >> shift ) & 4095u];
		}
		uint32_t prefix = 0u;
		for ( uint32_t b = 0u; b < 4096u; ++b ) {
			const uint32_t c = counts[b];
			counts[b] = prefix;
			prefix += c;
		}
		for ( uint32_t i = 0u; i < triCount; ++i ) {
			const uint32_t bucket = ( triKeys[i].key >> shift ) & 4095u;
			scratch[counts[bucket]++] = triKeys[i];
		}
		triKeys.swap( scratch );
	}

	const uint32_t maxVerts = std::clamp<uint32_t>( cfg.maxMeshletVertices, 3u, 256u );
	const uint32_t maxTris = std::max<uint32_t>( cfg.maxMeshletTriangles, 1u );
	const uint32_t firstNewMeshlet = static_cast<uint32_t>( outMeshlets.size() );

	std::vector<uint32_t> vertEpoch( levelVerts.size(), 0u );
	std::vector<uint8_t> vertLocalIdx( levelVerts.size(), 0u );
	uint32_t curEpoch = 1u;

	CookedMeshletV2 cur{};
	cur.vertexOffset = static_cast<uint32_t>( outVertIndices.size() );
	cur.primOffset = static_cast<uint32_t>( outPrimIndices.size() );
	cur.lodLevel = lodLevel;
	cur.parentClusterId = kCookerNoParentCluster;
	cur.maxGeometricErrorM = maxGeometricErrorM;
	cur.flags = kMeshletFlagQuantized16 | ( ( lodLevel == 0u ) ? kMeshletFlagLodLeaf : 0u );

	auto flushCurrent = [&]() {
		if ( cur.triCount == 0u ) {
			return;
		}
		outMeshlets.push_back( cur );
		++curEpoch;
		if ( curEpoch == 0u ) {
			std::fill( vertEpoch.begin(), vertEpoch.end(), 0u );
			curEpoch = 1u;
		}
		cur = {};
		cur.vertexOffset = static_cast<uint32_t>( outVertIndices.size() );
		cur.primOffset = static_cast<uint32_t>( outPrimIndices.size() );
		cur.lodLevel = lodLevel;
		cur.parentClusterId = kCookerNoParentCluster;
		cur.maxGeometricErrorM = maxGeometricErrorM;
		cur.flags = kMeshletFlagQuantized16 | ( ( lodLevel == 0u ) ? kMeshletFlagLodLeaf : 0u );
	};

	for ( uint32_t s = 0u; s < triCount; ++s ) {
		const uint32_t t = triKeys[s].triIdx;
		const uint32_t i0 = iPtr[t * 3u + 0u];
		const uint32_t i1 = iPtr[t * 3u + 1u];
		const uint32_t i2 = iPtr[t * 3u + 2u];
		if ( i0 == i1 || i1 == i2 || i2 == i0 ) {
			continue;
		}
		const uint32_t add0 = ( vertEpoch[i0] == curEpoch ) ? 0u : 1u;
		const uint32_t add1 = ( vertEpoch[i1] == curEpoch || i1 == i0 ) ? 0u : 1u;
		const uint32_t add2 = ( vertEpoch[i2] == curEpoch || i2 == i0 || i2 == i1 ) ? 0u : 1u;
		if ( cur.triCount >= maxTris || cur.vertexCount + add0 + add1 + add2 > maxVerts ) {
			flushCurrent();
		}

		const uint32_t corners[3] = { i0, i1, i2 };
		for ( uint32_t k = 0u; k < 3u; ++k ) {
			const uint32_t vi = corners[k];
			if ( vertEpoch[vi] != curEpoch ) {
				vertEpoch[vi] = curEpoch;
				vertLocalIdx[vi] = static_cast<uint8_t>( cur.vertexCount );
				outVertIndices.push_back( baseVertexOffset + vi );
				++cur.vertexCount;
			}
			outPrimIndices.push_back( vertLocalIdx[vi] );
		}
		++cur.triCount;
	}
	flushCurrent();

	// Zero-allocation parallel Ritter bounding spheres (padded for worst-case QuantizedVertex16
	// rounding so rendered quantized vertices never escape culling spheres) & backface normal cones.
	const float quantHalfX = 0.5f * std::max( 0.5f * ( bmax[0] - bmin[0] ), 1e-5f ) * ( 1.0f / 32767.0f );
	const float quantHalfY = 0.5f * std::max( 0.5f * ( bmax[1] - bmin[1] ), 1e-5f ) * ( 1.0f / 32767.0f );
	const float quantHalfZ = 0.5f * std::max( 0.5f * ( bmax[2] - bmin[2] ), 1e-5f ) * ( 1.0f / 32767.0f );
	const float quantRadiusPadM =
		std::sqrt( quantHalfX * quantHalfX + quantHalfY * quantHalfY + quantHalfZ * quantHalfZ ) + 1e-5f;

	const uint32_t newCount = static_cast<uint32_t>( outMeshlets.size() ) - firstNewMeshlet;
	auto computeBoundsForOne = [&]( size_t localIdx ) {
		CookedMeshletV2& ml = outMeshlets[firstNewMeshlet + localIdx];
		std::array<simd_float3, 256> pts{};
		const uint32_t vCount = std::min<uint32_t>( ml.vertexCount, 256u );
		for ( uint32_t i = 0u; i < vCount; ++i ) {
			const uint32_t gv = outVertIndices[ml.vertexOffset + i] - baseVertexOffset;
			pts[i] = simd_float3{ vPtr[gv].px, vPtr[gv].py, vPtr[gv].pz };
		}
		const simd_float4 sph = computeRitterSphere( std::span<const simd_float3>( pts.data(), vCount ) );
		ml.boundCenter[0] = sph.x;
		ml.boundCenter[1] = sph.y;
		ml.boundCenter[2] = sph.z;
		ml.boundRadius = sph.w + quantRadiusPadM;

		simd_float3 avgNormal{ 0.0f, 0.0f, 0.0f };
		uint32_t validNormals = 0u;
		for ( uint32_t t = 0u; t < ml.triCount; ++t ) {
			const uint8_t l0 = outPrimIndices[ml.primOffset + t * 3u + 0u];
			const uint8_t l1 = outPrimIndices[ml.primOffset + t * 3u + 1u];
			const uint8_t l2 = outPrimIndices[ml.primOffset + t * 3u + 2u];
			const simd_float3 cr = simd_cross( pts[l1] - pts[l0], pts[l2] - pts[l0] );
			const float len = simd_length( cr );
			if ( len > 1e-8f ) {
				avgNormal += cr / len;
				++validNormals;
			}
		}
		const float avgLen = simd_length( avgNormal );
		if ( avgLen <= 1e-5f || validNormals == 0u ) {
			ml.coneAxis[0] = 0.0f;
			ml.coneAxis[1] = 0.0f;
			ml.coneAxis[2] = 1.0f;
			ml.coneCutoff = 1.0f;
		} else {
			const simd_float3 axis = avgNormal / avgLen;
			float minDot = 1.0f;
			for ( uint32_t t = 0u; t < ml.triCount; ++t ) {
				const uint8_t l0 = outPrimIndices[ml.primOffset + t * 3u + 0u];
				const uint8_t l1 = outPrimIndices[ml.primOffset + t * 3u + 1u];
				const uint8_t l2 = outPrimIndices[ml.primOffset + t * 3u + 2u];
				const simd_float3 cr = simd_cross( pts[l1] - pts[l0], pts[l2] - pts[l0] );
				const float len = simd_length( cr );
				if ( len > 1e-8f ) {
					minDot = std::min( minDot, simd_dot( cr / len, axis ) );
				}
			}
			ml.coneAxis[0] = axis.x;
			ml.coneAxis[1] = axis.y;
			ml.coneAxis[2] = axis.z;
			if ( minDot <= 0.1f ) {
				ml.coneCutoff = 1.0f;
			} else {
				const float sinHalf = std::sqrt( std::max( 0.0f, 1.0f - minDot * minDot ) );
				ml.coneCutoff = std::min( 1.0f, sinHalf + 0.01f );
			}
		}
	};

	if ( newCount >= 32u && cfg.threadWorkerBudget > 1u ) {
		engine::core::allCoreTeam().parallelForDeterministic( newCount, computeBoundsForOne,
			::engine::jobs::workerCeiling( cfg.threadWorkerBudget ) );
	} else {
		for ( size_t i = 0u; i < newCount; ++i ) {
			computeBoundsForOne( i );
		}
	}
}

// Lindstrom Out-of-Core QEM spatial-cell simplification (zero per-node malloc via FlatHashMap).
inline bool simplifyMeshQemLevel( std::span<const CookVertex> srcVerts,
								  std::span<const uint32_t> srcIndices, const std::array<float, 3>& bmin,
								  const std::array<float, 3>& bmax, float targetRatio,
								  std::vector<CookVertex>& outVerts, std::vector<uint32_t>& outIndices,
								  float& outMeasuredErrorM ) {
	const uint32_t vCount = static_cast<uint32_t>( srcVerts.size() );
	const uint32_t triCount = static_cast<uint32_t>( srcIndices.size() / 3u );
	if ( vCount < 6u || triCount < 4u ) {
		return false;
	}

	const CookVertex* svPtr = srcVerts.data();
	const uint32_t* siPtr = srcIndices.data();

	const float ex = std::max( bmax[0] - bmin[0], 1e-4f );
	const float ey = std::max( bmax[1] - bmin[1], 1e-4f );
	const float ez = std::max( bmax[2] - bmin[2], 1e-4f );
	const float surfAreaProxy = std::max( ex * ey + ey * ez + ez * ex, 1e-6f );
	const float targetVerts = std::max( 6.0f, static_cast<float>( vCount ) * targetRatio );
	float cellSize = std::sqrt( surfAreaProxy / ( targetVerts * 1.35f ) );
	cellSize = std::max( cellSize, std::max( ex, std::max( ey, ez ) ) / 1024.0f );

	struct CellAccum {
		Quadric4x4 q{};
		simd_float3 posSum{ 0.0f, 0.0f, 0.0f };
		simd_float3 normSum{ 0.0f, 0.0f, 0.0f };
		simd_float3 tanSum{ 0.0f, 0.0f, 0.0f };
		float uSum = 0.0f;
		float vSum = 0.0f;
		float twSum = 0.0f;
		simd_float3 cellMin{ 1e30f, 1e30f, 1e30f };
		simd_float3 cellMax{ -1e30f, -1e30f, -1e30f };
		uint32_t count = 0u;
	};

	std::vector<uint32_t> remap( vCount, 0u );
	std::vector<CellAccum> cells;
	std::vector<uint32_t> candIndices;
	candIndices.reserve( srcIndices.size() );
	engine::core::FlatHashMap<uint64_t, uint32_t> cellMap;
	cellMap.reserve( static_cast<size_t>( targetVerts * 2.0f ) + 32u );

	for ( int attempt = 0; attempt < 3; ++attempt ) {
		const float invCell = 1.0f / std::max( cellSize, 1e-6f );
		cellMap.clear();
		cells.clear();
		cells.reserve( static_cast<size_t>( targetVerts * 1.25f ) + 16u );

		for ( uint32_t v = 0u; v < vCount; ++v ) {
			const CookVertex& sv = svPtr[v];
			const uint64_t gx = static_cast<uint64_t>(
				std::max<int64_t>( 0, static_cast<int64_t>( std::floor( ( sv.px - bmin[0] ) * invCell ) ) ) ) &
								0x1FFFFFull;
			const uint64_t gy = static_cast<uint64_t>(
				std::max<int64_t>( 0, static_cast<int64_t>( std::floor( ( sv.py - bmin[1] ) * invCell ) ) ) ) &
								0x1FFFFFull;
			const uint64_t gz = static_cast<uint64_t>(
				std::max<int64_t>( 0, static_cast<int64_t>( std::floor( ( sv.pz - bmin[2] ) * invCell ) ) ) ) &
								0x1FFFFFull;
			const uint64_t key = ( gx << 42u ) | ( gy << 21u ) | gz;
			uint32_t cid = 0u;
			if ( const uint32_t* existing = cellMap.findPtr( key ) ) {
				cid = *existing;
			} else {
				cid = static_cast<uint32_t>( cells.size() );
				cells.emplace_back();
				cellMap.insert_or_assign( key, cid );
			}
			remap[v] = cid;
			CellAccum& c = cells[cid];
			const simd_float3 p{ sv.px, sv.py, sv.pz };
			c.posSum += p;
			c.normSum += simd_float3{ sv.nx, sv.ny, sv.nz };
			c.tanSum += simd_float3{ sv.tx, sv.ty, sv.tz };
			c.uSum += sv.u;
			c.vSum += sv.v;
			c.twSum += sv.tw;
			c.cellMin = simd_min( c.cellMin, p );
			c.cellMax = simd_max( c.cellMax, p );
			++c.count;
		}

		candIndices.clear();
		for ( uint32_t t = 0u; t < triCount; ++t ) {
			const uint32_t a = remap[siPtr[t * 3u + 0u]];
			const uint32_t b = remap[siPtr[t * 3u + 1u]];
			const uint32_t c = remap[siPtr[t * 3u + 2u]];
			if ( a != b && b != c && c != a ) {
				candIndices.push_back( a );
				candIndices.push_back( b );
				candIndices.push_back( c );
			}
		}
		const uint32_t newTris = static_cast<uint32_t>( candIndices.size() / 3u );
		if ( newTris >= 2u && newTris < static_cast<uint32_t>( static_cast<float>( triCount ) * 0.92f ) ) {
			break;
		}
		cellSize *= ( newTris < 2u ) ? 0.55f : 1.55f;
	}

	const uint32_t finalTris = static_cast<uint32_t>( candIndices.size() / 3u );
	if ( finalTris == 0u || finalTris >= triCount ) {
		return false;
	}

	// Accumulate area-weighted plane quadrics directly into final cells (zero per-vertex Q array!).
	for ( uint32_t t = 0u; t < triCount; ++t ) {
		const uint32_t i0 = siPtr[t * 3u + 0u];
		const uint32_t i1 = siPtr[t * 3u + 1u];
		const uint32_t i2 = siPtr[t * 3u + 2u];
		const uint32_t c0 = remap[i0];
		const uint32_t c1 = remap[i1];
		const uint32_t c2 = remap[i2];
		const simd_float3 p0{ svPtr[i0].px, svPtr[i0].py, svPtr[i0].pz };
		const simd_float3 p1{ svPtr[i1].px, svPtr[i1].py, svPtr[i1].pz };
		const simd_float3 p2{ svPtr[i2].px, svPtr[i2].py, svPtr[i2].pz };
		const simd_float3 cr = simd_cross( p1 - p0, p2 - p0 );
		const float twiceArea = simd_length( cr );
		if ( twiceArea <= 1e-8f ) {
			continue;
		}
		const simd_float3 n = cr / twiceArea;
		const float d = -simd_dot( n, p0 );
		const float area = 0.5f * twiceArea;
		cells[c0].q.addPlane( n.x, n.y, n.z, d, area );
		if ( c1 != c0 ) {
			cells[c1].q.addPlane( n.x, n.y, n.z, d, area );
		}
		if ( c2 != c0 && c2 != c1 ) {
			cells[c2].q.addPlane( n.x, n.y, n.z, d, area );
		}
	}

	outVerts.resize( cells.size() );
	float maxErrM = 0.0f;
	for ( size_t ci = 0u; ci < cells.size(); ++ci ) {
		const CellAccum& c = cells[ci];
		const float invN = 1.0f / static_cast<float>( std::max<uint32_t>( c.count, 1u ) );
		const simd_float3 centroid = c.posSum * invN;
		simd_float3 optPos = centroid;
		if ( c.q.solveOptimal( optPos ) ) {
			const simd_float3 pad = simd_float3{ cellSize * 0.25f, cellSize * 0.25f, cellSize * 0.25f };
			optPos = simd_clamp( optPos, c.cellMin - pad, c.cellMax + pad );
		} else {
			optPos = centroid;
		}
		const float qErr =
			( c.q.totalArea > 1e-8f ) ? std::sqrt( c.q.evaluate( optPos ) / c.q.totalArea ) : 0.0f;
		const float cellDiagErr = 0.5f * simd_length( c.cellMax - c.cellMin );
		maxErrM = std::max( maxErrM, std::max( qErr, cellDiagErr ) );

		CookVertex& ov = outVerts[ci];
		ov.px = optPos.x;
		ov.py = optPos.y;
		ov.pz = optPos.z;
		const float nLen = simd_length( c.normSum );
		const simd_float3 n = ( nLen > 1e-6f ) ? ( c.normSum / nLen ) : simd_float3{ 0.0f, 0.0f, 1.0f };
		ov.nx = n.x;
		ov.ny = n.y;
		ov.nz = n.z;
		const float tLen = simd_length( c.tanSum );
		const simd_float3 tan = ( tLen > 1e-6f ) ? ( c.tanSum / tLen ) : simd_float3{ 1.0f, 0.0f, 0.0f };
		ov.tx = tan.x;
		ov.ty = tan.y;
		ov.tz = tan.z;
		ov.tw = ( c.twSum < 0.0f ) ? -1.0f : 1.0f;
		ov.u = c.uSum * invN;
		ov.v = c.vSum * invN;
	}

	outIndices = std::move( candIndices );
	outMeasuredErrorM = maxErrM;
	return true;
}

} // namespace detail

// ============================================================================
// High-Speed Native C++20 Meshlet & ClusterLodDag Cooker
// ============================================================================
[[nodiscard]] inline fx::Result<CookedMeshAssetV2, NativeCookError>
cookMeshToMeshletsAndLodDag( std::span<const CookVertex> vertices, std::span<const uint32_t> indices,
							 const NativeGpuAssetCookerConfig& cfg ) {
	if ( !cfg.enabled ) {
		return fx::Result<CookedMeshAssetV2, NativeCookError>::failure( NativeCookError::Disabled );
	}
	if ( vertices.empty() || indices.empty() ) {
		return fx::Result<CookedMeshAssetV2, NativeCookError>::failure( NativeCookError::EmptyMesh );
	}
	if ( ( indices.size() % 3u ) != 0u ) {
		return fx::Result<CookedMeshAssetV2, NativeCookError>::failure( NativeCookError::InvalidTopology );
	}

	const uint64_t estWorkingBytes =
		uint64_t( vertices.size() ) * ( sizeof( CookVertex ) + sizeof( QuantizedVertex16 ) + 64ull ) +
		uint64_t( indices.size() ) * 16ull;
	const uint64_t budgetBytes = uint64_t( cfg.memoryBudgetMib ) * 1024ull * 1024ull;
	if ( estWorkingBytes > budgetBytes ) {
		return fx::Result<CookedMeshAssetV2, NativeCookError>::failure( NativeCookError::MemoryBudgetExceeded );
	}

	const auto tStart = std::chrono::steady_clock::now();

	std::array<float, 3> bmin{ std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
							   std::numeric_limits<float>::max() };
	std::array<float, 3> bmax{ -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
							   -std::numeric_limits<float>::max() };
	for ( const auto& v : vertices ) {
		if ( !std::isfinite( v.px ) || !std::isfinite( v.py ) || !std::isfinite( v.pz ) ||
			 !std::isfinite( v.nx ) || !std::isfinite( v.ny ) || !std::isfinite( v.nz ) ||
			 !std::isfinite( v.u ) || !std::isfinite( v.v ) ) {
			return fx::Result<CookedMeshAssetV2, NativeCookError>::failure( NativeCookError::NonFiniteGeometry );
		}
		bmin[0] = std::min( bmin[0], v.px );
		bmin[1] = std::min( bmin[1], v.py );
		bmin[2] = std::min( bmin[2], v.pz );
		bmax[0] = std::max( bmax[0], v.px );
		bmax[1] = std::max( bmax[1], v.py );
		bmax[2] = std::max( bmax[2], v.pz );
	}
	const uint32_t vCount = static_cast<uint32_t>( vertices.size() );
	for ( const uint32_t idx : indices ) {
		if ( idx >= vCount ) {
			return fx::Result<CookedMeshAssetV2, NativeCookError>::failure( NativeCookError::InvalidTopology );
		}
	}

	CookedMeshAssetV2 out{};

	float acmrBefore = 0.0f;
	float acmrAfter = 0.0f;
	optimizeVertexCacheForsyth( indices, vCount, cfg.vertexCacheSize, out.optimizedIndices, acmrBefore,
								acmrAfter );

	// 1. Build all simplified LOD levels first so unified AABB & QuantizedVertex16 cover EVERY emitted
	//    LOD vertex in exact global index order (zero OOB indices for coarse LOD meshlets!).
	struct CookedLevelSource {
		uint32_t level = 0u;
		uint32_t baseVertexOffset = 0u;
		uint32_t vertexCount = 0u;
		float levelErrM = 0.0f;
		std::vector<uint32_t> indices{};
	};

	out.lodVertices.assign( vertices.begin(), vertices.end() );
	std::vector<CookedLevelSource> levelSources;
	levelSources.reserve( cfg.maxLodLevels );
	levelSources.push_back( CookedLevelSource{ 0u, 0u, vCount, 0.0f, out.optimizedIndices } );

	float prevLevelErrM = 0.0f;
	for ( uint32_t level = 1u; level < cfg.maxLodLevels; ++level ) {
		const CookedLevelSource& prevSrc = levelSources.back();
		const std::span<const CookVertex> prevVertSpan( out.lodVertices.data() + prevSrc.baseVertexOffset,
														prevSrc.vertexCount );
		std::vector<CookVertex> nextVerts;
		std::vector<uint32_t> nextIndices;
		float measuredErrM = 0.0f;
		if ( !detail::simplifyMeshQemLevel( prevVertSpan, prevSrc.indices, bmin, bmax, cfg.lodSimplifyRatio,
											nextVerts, nextIndices, measuredErrM ) ) {
			break;
		}
		if ( out.lodVertices.size() + nextVerts.size() > std::numeric_limits<uint32_t>::max() ) {
			return fx::Result<CookedMeshAssetV2, NativeCookError>::failure( NativeCookError::LimitExceeded );
		}
		const float minNextErr =
			( level == 1u ) ? cfg.lodErrorThresholdM : ( prevLevelErrM * cfg.minMonotonicErrorRatio );
		float levelErrM = std::max( measuredErrM, minNextErr );
		const uint16_t prevHalf = engine::world::dagFloatToHalf( prevLevelErrM * 100.0f );
		while ( engine::world::dagFloatToHalf( levelErrM * 100.0f ) <= prevHalf && levelErrM < 600.0f ) {
			levelErrM = std::max( levelErrM * 1.05f, prevLevelErrM + 1e-4f );
		}

		for ( const CookVertex& nv : nextVerts ) {
			bmin[0] = std::min( bmin[0], nv.px );
			bmin[1] = std::min( bmin[1], nv.py );
			bmin[2] = std::min( bmin[2], nv.pz );
			bmax[0] = std::max( bmax[0], nv.px );
			bmax[1] = std::max( bmax[1], nv.py );
			bmax[2] = std::max( bmax[2], nv.pz );
		}
		const uint32_t baseOff = static_cast<uint32_t>( out.lodVertices.size() );
		const uint32_t nextVCount = static_cast<uint32_t>( nextVerts.size() );
		out.lodVertices.insert( out.lodVertices.end(), nextVerts.begin(), nextVerts.end() );
		levelSources.push_back( CookedLevelSource{ level, baseOff, nextVCount, levelErrM, std::move( nextIndices ) } );
		prevLevelErrM = levelErrM;
	}

	out.boundsMin = bmin;
	out.boundsMax = bmax;

	// 2. Pack EVERY emitted LOD level's vertices into QuantizedVertex16 in global index order.
	const size_t totalLodVerts = out.lodVertices.size();
	out.quantizedVertices.resize( totalLodVerts );
	auto packRange = [&]( size_t i ) {
		out.quantizedVertices[i] = packQuantizedVertex16( out.lodVertices[i], bmin, bmax, 0u );
	};
	if ( totalLodVerts >= 4096u && cfg.threadWorkerBudget > 1u ) {
		engine::core::allCoreTeam().parallelForDeterministic( totalLodVerts, packRange,
			::engine::jobs::workerCeiling( cfg.threadWorkerBudget ) );
	} else {
		for ( size_t i = 0u; i < totalLodVerts; ++i ) {
			packRange( i );
		}
	}

	// 3. Build 3D Hilbert meshlets for every LOD level & wire contiguous parent->child ClusterDagNode ranges.
	out.meshletVertexIndices.reserve( indices.size() * 2u );
	out.meshletPrimIndices.reserve( indices.size() * 2u );
	out.meshlets.reserve( ( indices.size() / 3u ) / std::max<uint32_t>( cfg.maxMeshletTriangles / 2u, 1u ) +
						  16u );

	std::vector<uint32_t> dagChildFirst;
	std::vector<uint32_t> dagChildCount;

	for ( size_t li = 0u; li < levelSources.size(); ++li ) {
		const CookedLevelSource& src = levelSources[li];
		const std::span<const CookVertex> lvlVertSpan( out.lodVertices.data() + src.baseVertexOffset,
													   src.vertexCount );
		const uint32_t firstMl = static_cast<uint32_t>( out.meshlets.size() );
		const size_t prevVertIdxSz = out.meshletVertexIndices.size();
		const size_t prevPrimIdxSz = out.meshletPrimIndices.size();

		detail::buildHilbertMeshletsForLevel( lvlVertSpan, src.indices, src.baseVertexOffset, bmin, bmax,
											  src.level, src.levelErrM, cfg, out.meshlets,
											  out.meshletVertexIndices, out.meshletPrimIndices );
		uint32_t mlCount = static_cast<uint32_t>( out.meshlets.size() ) - firstMl;
		if ( mlCount == 0u ) {
			out.meshletVertexIndices.resize( prevVertIdxSz );
			out.meshletPrimIndices.resize( prevPrimIdxSz );
			break;
		}

		// Ensure enough coarse parents exist so every parent holds <= kDagMaxChildrenPerNode (15) children.
		if ( li > 0u ) {
			const CookedLodLevelSpan& prevSpan = out.lodSpans.back();
			const uint32_t levelTris = static_cast<uint32_t>( src.indices.size() / 3u );
			const uint32_t minParentsNeeded =
				( prevSpan.meshletCount + engine::world::kDagMaxChildrenPerNode - 1u ) /
				engine::world::kDagMaxChildrenPerNode;
			if ( mlCount < minParentsNeeded && levelTris >= minParentsNeeded ) {
				out.meshlets.resize( firstMl );
				out.meshletVertexIndices.resize( prevVertIdxSz );
				out.meshletPrimIndices.resize( prevPrimIdxSz );
				NativeGpuAssetCookerConfig splitCfg = cfg;
				splitCfg.maxMeshletTriangles = std::max<uint32_t>( 1u, levelTris / minParentsNeeded );
				detail::buildHilbertMeshletsForLevel( lvlVertSpan, src.indices, src.baseVertexOffset, bmin, bmax,
													  src.level, src.levelErrM, splitCfg, out.meshlets,
													  out.meshletVertexIndices, out.meshletPrimIndices );
				mlCount = static_cast<uint32_t>( out.meshlets.size() ) - firstMl;
			}
			if ( mlCount < minParentsNeeded || levelTris < minParentsNeeded ) {
				out.meshlets.resize( firstMl );
				out.meshletVertexIndices.resize( prevVertIdxSz );
				out.meshletPrimIndices.resize( prevPrimIdxSz );
				break;
			}
		}

		dagChildFirst.resize( out.meshlets.size(), engine::world::kDagNoChild );
		dagChildCount.resize( out.meshlets.size(), 0u );

		if ( li > 0u ) {
			const CookedLodLevelSpan& prevSpan = out.lodSpans.back();
			std::vector<uint32_t> parentBucketCount( mlCount, 0u );
			std::vector<std::vector<uint32_t>> parentBuckets( mlCount );

			for ( uint32_t ci = 0u; ci < prevSpan.meshletCount; ++ci ) {
				CookedMeshletV2& child = out.meshlets[prevSpan.firstMeshlet + ci];
				const simd_float3 cc{ child.boundCenter[0], child.boundCenter[1], child.boundCenter[2] };
				uint32_t bestCapParent = mlCount;
				float bestCapDistSq = std::numeric_limits<float>::max();
				uint32_t bestAnyParent = 0u;
				float bestAnyDistSq = std::numeric_limits<float>::max();
				for ( uint32_t pi = 0u; pi < mlCount; ++pi ) {
					const CookedMeshletV2& par = out.meshlets[firstMl + pi];
					const simd_float3 pc{ par.boundCenter[0], par.boundCenter[1], par.boundCenter[2] };
					const float dSq = simd_length_squared( pc - cc );
					if ( dSq < bestAnyDistSq ) {
						bestAnyDistSq = dSq;
						bestAnyParent = pi;
					}
					if ( parentBucketCount[pi] < engine::world::kDagMaxChildrenPerNode && dSq < bestCapDistSq ) {
						bestCapDistSq = dSq;
						bestCapParent = pi;
					}
				}
				const uint32_t chosenRel = ( bestCapParent < mlCount ) ? bestCapParent : bestAnyParent;
				child.parentClusterId = firstMl + chosenRel;
				++parentBucketCount[chosenRel];
				parentBuckets[chosenRel].push_back( ci );
			}

			// Reorder prevSpan contiguously by parentClusterId so every parent has an exact contiguous
			// child range [firstChild .. firstChild + childCount - 1] as required by ClusterDagNode!
			std::vector<CookedMeshletV2> reorderedMl;
			std::vector<uint32_t> reorderedFirst;
			std::vector<uint32_t> reorderedCount;
			reorderedMl.reserve( prevSpan.meshletCount );
			reorderedFirst.reserve( prevSpan.meshletCount );
			reorderedCount.reserve( prevSpan.meshletCount );
			std::vector<uint32_t> oldToNew( prevSpan.meshletCount, 0u );

			for ( uint32_t pi = 0u; pi < mlCount; ++pi ) {
				const uint32_t startIdx = prevSpan.firstMeshlet + static_cast<uint32_t>( reorderedMl.size() );
				const uint32_t cnt = static_cast<uint32_t>( parentBuckets[pi].size() );
				if ( cnt > 0u ) {
					dagChildFirst[firstMl + pi] = startIdx;
					dagChildCount[firstMl + pi] =
						std::min<uint32_t>( cnt, engine::world::kDagMaxChildrenPerNode );
				}
				for ( const uint32_t oldCi : parentBuckets[pi] ) {
					const uint32_t newIdx = prevSpan.firstMeshlet + static_cast<uint32_t>( reorderedMl.size() );
					oldToNew[oldCi] = newIdx;
					reorderedMl.push_back( out.meshlets[prevSpan.firstMeshlet + oldCi] );
					reorderedFirst.push_back( dagChildFirst[prevSpan.firstMeshlet + oldCi] );
					reorderedCount.push_back( dagChildCount[prevSpan.firstMeshlet + oldCi] );
				}
			}
			for ( uint32_t ci = 0u; ci < prevSpan.meshletCount; ++ci ) {
				out.meshlets[prevSpan.firstMeshlet + ci] = reorderedMl[ci];
				dagChildFirst[prevSpan.firstMeshlet + ci] = reorderedFirst[ci];
				dagChildCount[prevSpan.firstMeshlet + ci] = reorderedCount[ci];
			}

			// Remap finer level's parentClusterId to the reordered indices of prevSpan.
			if ( li >= 2u ) {
				const CookedLodLevelSpan& grandChildSpan = out.lodSpans[li - 2u];
				for ( uint32_t gi = 0u; gi < grandChildSpan.meshletCount; ++gi ) {
					CookedMeshletV2& gc = out.meshlets[grandChildSpan.firstMeshlet + gi];
					if ( gc.parentClusterId >= prevSpan.firstMeshlet &&
						 gc.parentClusterId < prevSpan.firstMeshlet + prevSpan.meshletCount ) {
						gc.parentClusterId = oldToNew[gc.parentClusterId - prevSpan.firstMeshlet];
					}
				}
			}

			// Strictly expand each parent's bounding sphere to enclose all of its children.
			for ( uint32_t pi = 0u; pi < mlCount; ++pi ) {
				const uint32_t cnt = dagChildCount[firstMl + pi];
				if ( cnt == 0u ) {
					continue;
				}
				const uint32_t cStart = dagChildFirst[firstMl + pi];
				CookedMeshletV2& par = out.meshlets[firstMl + pi];
				simd_float4 merged{ par.boundCenter[0], par.boundCenter[1], par.boundCenter[2], par.boundRadius };
				for ( uint32_t k = 0u; k < cnt; ++k ) {
					const CookedMeshletV2& ch = out.meshlets[cStart + k];
					merged = detail::mergeSpheresExact(
						merged, simd_float4{ ch.boundCenter[0], ch.boundCenter[1], ch.boundCenter[2], ch.boundRadius } );
				}
				for ( uint32_t k = 0u; k < cnt; ++k ) {
					const CookedMeshletV2& ch = out.meshlets[cStart + k];
					const float needR =
						simd_length( simd_float3{ ch.boundCenter[0] - merged.x, ch.boundCenter[1] - merged.y,
												  ch.boundCenter[2] - merged.z } ) +
						ch.boundRadius;
					if ( needR > merged.w ) {
						merged.w = needR + 1e-5f;
					}
				}
				par.boundCenter[0] = merged.x;
				par.boundCenter[1] = merged.y;
				par.boundCenter[2] = merged.z;
				par.boundRadius = merged.w;
			}
		}

		out.lodSpans.push_back( CookedLodLevelSpan{ src.level, firstMl, mlCount, src.vertexCount,
													static_cast<uint32_t>( src.indices.size() / 3u ),
													src.levelErrM } );
	}

	if ( !out.lodSpans.empty() ) {
		const CookedLodLevelSpan& topSpan = out.lodSpans.back();
		for ( uint32_t i = 0u; i < topSpan.meshletCount; ++i ) {
			out.meshlets[topSpan.firstMeshlet + i].flags |= kMeshletFlagLodRoot;
		}
	}

	out.dagNodes.resize( out.meshlets.size() );
	for ( uint32_t i = 0u; i < static_cast<uint32_t>( out.meshlets.size() ); ++i ) {
		const CookedMeshletV2& ml = out.meshlets[i];
		engine::world::ClusterDagNode node{};
		node.boundSphere = simd_float4{ ml.boundCenter[0] * 100.0f, ml.boundCenter[1] * 100.0f,
										ml.boundCenter[2] * 100.0f, ml.boundRadius * 100.0f };
		node.selfErrorHalf = engine::world::dagFloatToHalf( ml.maxGeometricErrorM * 100.0f );
		if ( ml.parentClusterId != kCookerNoParentCluster && ml.parentClusterId < out.meshlets.size() ) {
			const CookedMeshletV2& par = out.meshlets[ml.parentClusterId];
			node.parentSphere = simd_float4{ par.boundCenter[0] * 100.0f, par.boundCenter[1] * 100.0f,
											 par.boundCenter[2] * 100.0f, par.boundRadius * 100.0f };
			node.parentErrorHalf = engine::world::dagFloatToHalf( par.maxGeometricErrorM * 100.0f );
		} else {
			node.parentSphere = node.boundSphere;
			node.parentErrorHalf = engine::world::kDagHalfPosInf;
		}
		node.normalConeAxisCutoff[0] = static_cast<int8_t>(
			std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( ml.coneAxis[0] * 127.0f ) ), -127, 127 ) );
		node.normalConeAxisCutoff[1] = static_cast<int8_t>(
			std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( ml.coneAxis[1] * 127.0f ) ), -127, 127 ) );
		node.normalConeAxisCutoff[2] = static_cast<int8_t>(
			std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( ml.coneAxis[2] * 127.0f ) ), -127, 127 ) );
		node.normalConeAxisCutoff[3] = static_cast<int8_t>(
			std::clamp<int32_t>( static_cast<int32_t>( std::ceil( ml.coneCutoff * 127.0f ) ), 0, 127 ) );
		uint32_t dagFlags = engine::world::kDagFlagNone;
		const uint32_t cFirst = dagChildFirst[i];
		const uint32_t cCount = dagChildCount[i];
		if ( ( ml.flags & kMeshletFlagLodLeaf ) != 0u || cCount == 0u ) {
			dagFlags |= engine::world::kDagFlagLeaf;
		}
		if ( ( ml.flags & kMeshletFlagLodRoot ) != 0u ) {
			dagFlags |= engine::world::kDagFlagRoot;
		}
		node.childAndFlags = engine::world::dagPackChildAndFlags(
			( cCount > 0u ) ? cFirst : engine::world::kDagNoChild, cCount, 1u, dagFlags );
		node.meshletAndPage = engine::world::dagPackMeshletAndPage( i & 0x7FFFFu, ml.lodLevel & 0x1FFFu );
		out.dagNodes[i] = node;
	}

	const auto tEnd = std::chrono::steady_clock::now();
	const float elapsedMs = std::chrono::duration<float, std::milli>( tEnd - tStart ).count();
	const uint32_t trisIn = static_cast<uint32_t>( indices.size() / 3u );

	out.stats.trianglesIn = trisIn;
	out.stats.meshletsOut = static_cast<uint32_t>( out.meshlets.size() );
	out.stats.lodLevelsOut = static_cast<uint32_t>( out.lodSpans.size() );
	out.stats.acmrBefore = acmrBefore;
	out.stats.acmrAfter = acmrAfter;
	out.stats.cookTimeMs = elapsedMs;
	out.stats.throughputTrisPerMs =
		( elapsedMs > 1e-6f ) ? ( static_cast<float>( trisIn ) / elapsedMs ) : 0.0f;

	return fx::Result<CookedMeshAssetV2, NativeCookError>::success( std::move( out ) );
}

[[nodiscard]] inline CookMeshletDesc toOrckV1MeshletDesc( const CookedMeshletV2& ml,
														   uint32_t materialIndex = 0u ) noexcept {
	CookMeshletDesc d{};
	d.vertexOffset = ml.vertexOffset;
	d.vertexCount = ml.vertexCount;
	d.primitiveOffset = ml.primOffset;
	d.triangleCount = ml.triCount;
	d.boundCenter[0] = ml.boundCenter[0];
	d.boundCenter[1] = ml.boundCenter[1];
	d.boundCenter[2] = ml.boundCenter[2];
	d.boundRadius = ml.boundRadius;
	d.coneApex[0] = ml.boundCenter[0];
	d.coneApex[1] = ml.boundCenter[1];
	d.coneApex[2] = ml.boundCenter[2];
	d.coneCutoff = ml.coneCutoff;
	d.coneAxis[0] = ml.coneAxis[0];
	d.coneAxis[1] = ml.coneAxis[1];
	d.coneAxis[2] = ml.coneAxis[2];
	d.materialIndex = materialIndex;
	return d;
}

[[nodiscard]] inline engine::render::visibility::QueryInstance
toVisibilityQueryInstance( const CookedMeshletV2& ml, simd_int3 worldCellM, simd_float3 localOffsetCm,
						   uint32_t setupIndex, uint32_t objectIndex,
						   uint32_t filterMask = engine::render::visibility::kVisFilterMain ) noexcept {
	engine::render::visibility::QueryInstance qi{};
	qi.worldCellM = worldCellM;
	qi.localOffsetCm = localOffsetCm;
	qi.localBoundsCenterRadius = simd_make_float4( ml.boundCenter[0] * 100.0f, ml.boundCenter[1] * 100.0f,
												   ml.boundCenter[2] * 100.0f, ml.boundRadius * 100.0f );
	const float rCm = ml.boundRadius * 100.0f;
	qi.localBoundsExtent = simd_make_float3( rCm, rCm, rCm );
	qi.normalConeAxisCutoff =
		simd_make_float4( ml.coneAxis[0], ml.coneAxis[1], ml.coneAxis[2], ml.coneCutoff );
	qi.setupIndex = setupIndex;
	qi.objectIndex = objectIndex;
	qi.filterMask = filterMask;
	qi.parentInstanceId = engine::render::visibility::kVisNoParent;
	return qi;
}

// ============================================================================
// Apple Accelerate SIMD PSNR Metric & CPU Reference Texture Encoders / Decoders
// ============================================================================
[[nodiscard]] inline float computePsnrDb( std::span<const uint8_t> refRgba, std::span<const uint8_t> testRgba,
										  bool includeAlpha = false ) noexcept {
	const size_t n = std::min( refRgba.size(), testRgba.size() );
	const size_t pixelCount = n / 4u;
	if ( pixelCount == 0u ) {
		return 0.0f;
	}

	double mse = 0.0;
#if defined( __APPLE__ )
	if ( includeAlpha ) {
		const size_t count = pixelCount * 4u;
		constexpr size_t kChunkFloats = 4096u;
		alignas( 16 ) float a[kChunkFloats];
		alignas( 16 ) float b[kChunkFloats];
		alignas( 16 ) float diff[kChunkFloats];
		double sumSq = 0.0;
		for ( size_t off = 0u; off < count; off += kChunkFloats ) {
			const size_t chunk = std::min<size_t>( kChunkFloats, count - off );
			vDSP_vfltu8( refRgba.data() + off, 1, a, 1, chunk );
			vDSP_vfltu8( testRgba.data() + off, 1, b, 1, chunk );
			vDSP_vsub( b, 1, a, 1, diff, 1, chunk );
			float chunkSumSq = 0.0f;
			vDSP_svesq( diff, 1, &chunkSumSq, chunk );
			sumSq += static_cast<double>( chunkSumSq );
		}
		mse = sumSq / static_cast<double>( count );
	} else
#endif
	{
		double sumSq = 0.0;
		const uint32_t chCount = includeAlpha ? 4u : 3u;
		for ( size_t p = 0u; p < pixelCount; ++p ) {
			const size_t off = p * 4u;
			for ( uint32_t c = 0u; c < chCount; ++c ) {
				const double d =
					static_cast<double>( refRgba[off + c] ) - static_cast<double>( testRgba[off + c] );
				sumSq += d * d;
			}
		}
		mse = sumSq / static_cast<double>( pixelCount * chCount );
	}
	if ( !std::isfinite( mse ) ) {
		return 0.0f;
	}
	if ( mse <= 1e-12 ) {
		return 99.0f;
	}
	return static_cast<float>( 10.0 * std::log10( ( 255.0 * 255.0 ) / mse ) );
}

[[nodiscard]] inline std::vector<uint8_t> cookKaiserMipDownsampleCpu( std::span<const uint8_t> srcRgba,
																	  uint32_t srcW, uint32_t srcH,
																	  uint32_t dstW, uint32_t dstH,
																	  float kaiserAlpha, float kaiserRadius,
																	  bool isSrgb ) {
	std::vector<uint8_t> dst( static_cast<size_t>( dstW ) * static_cast<size_t>( dstH ) * 4u, 0u );
	if ( srcW == 0u || srcH == 0u || dstW == 0u || dstH == 0u ||
		 srcRgba.size() < static_cast<size_t>( srcW ) * static_cast<size_t>( srcH ) * 4u ) {
		return dst;
	}
	const float scaleX = static_cast<float>( srcW ) / static_cast<float>( dstW );
	const float scaleY = static_cast<float>( srcH ) / static_cast<float>( dstH );
	const float radius = std::max( kaiserRadius, 1.0f );
	const float alpha = std::max( kaiserAlpha, 0.5f );
	const float invI0 = 1.0f / std::max( detail::besselI0Cpu( alpha ), 1e-6f );
	const float radSrcX = radius * std::max( scaleX, 1.0f );
	const float radSrcY = radius * std::max( scaleY, 1.0f );
	const float invScaleX = 1.0f / std::max( scaleX, 1.0f );
	const float invScaleY = 1.0f / std::max( scaleY, 1.0f );

	for ( uint32_t dy = 0u; dy < dstH; ++dy ) {
		const float cy = ( static_cast<float>( dy ) + 0.5f ) * scaleY - 0.5f;
		const int32_t yMin = std::max<int32_t>( 0, static_cast<int32_t>( std::floor( cy - radSrcY ) ) );
		const int32_t yMax = std::min<int32_t>( static_cast<int32_t>( srcH ) - 1,
												static_cast<int32_t>( std::ceil( cy + radSrcY ) ) );
		for ( uint32_t dx = 0u; dx < dstW; ++dx ) {
			const float cx = ( static_cast<float>( dx ) + 0.5f ) * scaleX - 0.5f;
			const int32_t xMin = std::max<int32_t>( 0, static_cast<int32_t>( std::floor( cx - radSrcX ) ) );
			const int32_t xMax = std::min<int32_t>( static_cast<int32_t>( srcW ) - 1,
													static_cast<int32_t>( std::ceil( cx + radSrcX ) ) );
			float acc[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
			float wSum = 0.0f;
			for ( int32_t sy = yMin; sy <= yMax; ++sy ) {
				const float wy = detail::kaiserWeightCpu( ( static_cast<float>( sy ) - cy ) * invScaleY, radius,
														  alpha, invI0 );
				if ( std::fabs( wy ) < 1e-7f ) {
					continue;
				}
				const size_t rowBase = static_cast<size_t>( sy ) * static_cast<size_t>( srcW );
				for ( int32_t sx = xMin; sx <= xMax; ++sx ) {
					const float wx = detail::kaiserWeightCpu( ( static_cast<float>( sx ) - cx ) * invScaleX,
															  radius, alpha, invI0 );
					const float w = wx * wy;
					if ( std::fabs( w ) < 1e-7f ) {
						continue;
					}
					const size_t off = ( rowBase + static_cast<size_t>( sx ) ) * 4u;
					float cf[4] = {
						static_cast<float>( srcRgba[off + 0u] ) * ( 1.0f / 255.0f ),
						static_cast<float>( srcRgba[off + 1u] ) * ( 1.0f / 255.0f ),
						static_cast<float>( srcRgba[off + 2u] ) * ( 1.0f / 255.0f ),
						static_cast<float>( srcRgba[off + 3u] ) * ( 1.0f / 255.0f ),
					};
					if ( isSrgb ) {
						cf[0] = detail::srgbToLinearCpu( cf[0] );
						cf[1] = detail::srgbToLinearCpu( cf[1] );
						cf[2] = detail::srgbToLinearCpu( cf[2] );
					}
					for ( uint32_t c = 0u; c < 4u; ++c ) {
						acc[c] += cf[c] * w;
					}
					wSum += w;
				}
			}
			float outC[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
			if ( std::fabs( wSum ) > 1e-6f ) {
				for ( uint32_t c = 0u; c < 4u; ++c ) {
					outC[c] = std::clamp( acc[c] / wSum, 0.0f, 1.0f );
				}
			}
			if ( isSrgb ) {
				outC[0] = detail::linearToSrgbCpu( outC[0] );
				outC[1] = detail::linearToSrgbCpu( outC[1] );
				outC[2] = detail::linearToSrgbCpu( outC[2] );
			}
			const size_t dstOff = ( static_cast<size_t>( dy ) * static_cast<size_t>( dstW ) + dx ) * 4u;
			for ( uint32_t c = 0u; c < 4u; ++c ) {
				dst[dstOff + c] = static_cast<uint8_t>(
					std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( outC[c] * 255.0f ) ), 0, 255 ) );
			}
		}
	}
	return dst;
}

// Pure C++20 reference ASTC 4x4/6x6/8x8 CEM-8 (opaque) + CEM-12 (RGBA) encoder (mirrors Metal kernel for CPU<->GPU parity!).
[[nodiscard]] inline fx::Result<std::vector<uint8_t>, NativeCookError>
encodeAstcLdrBlocksCpu( std::span<const uint8_t> srcRgba, uint32_t width, uint32_t height, uint32_t blockW,
						uint32_t blockH, uint32_t qualityIters = 2u ) {
	if ( width == 0u || height == 0u || ( blockW != 4u && blockW != 6u && blockW != 8u ) || blockW != blockH ||
		 srcRgba.size() != static_cast<size_t>( width ) * static_cast<size_t>( height ) * 4u ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::InvalidInput );
	}
	const uint32_t blocksX = ( width + blockW - 1u ) / blockW;
	const uint32_t blocksY = ( height + blockH - 1u ) / blockH;
	std::vector<uint8_t> out( static_cast<size_t>( blocksX ) * static_cast<size_t>( blocksY ) * 16u, 0u );

	auto evalCandidate = [&]( const simd_float3* px, uint32_t gridW, uint32_t gridH, uint32_t weightBitWidth,
							  uint32_t blockModeCode, simd_float3 initE0, simd_float3 initE1,
							  uint32_t outBlk[4] ) -> float {
		const uint32_t texelCount = blockW * blockH;
		const uint32_t gridCount = gridW * gridH;
		const uint32_t maxQ = ( 1u << weightBitWidth ) - 1u;
		simd_float3 e0 = initE0;
		simd_float3 e1 = initE1;
		uint32_t qW[32] = {};
		uint32_t unqW[32] = {};
		const uint32_t passes = std::clamp<uint32_t>( qualityIters, 1u, 6u );
		for ( uint32_t pass = 0u; pass < passes; ++pass ) {
			const simd_float3 dir = e1 - e0;
			const float lenSq = simd_dot( dir, dir );
			const float invLenSq = ( lenSq > 1e-5f ) ? ( 1.0f / lenSq ) : 0.0f;
			float num[32] = {};
			float den[32] = {};
			if ( gridW == blockW && gridH == blockH ) {
				for ( uint32_t i = 0u; i < texelCount; ++i ) {
					num[i] = ( invLenSq > 0.0f ) ? std::clamp( simd_dot( px[i] - e0, dir ) * invLenSq, 0.0f, 1.0f )
												 : 0.0f;
					den[i] = 1.0f;
				}
			} else {
				const uint32_t Ds = ( 1024u + ( blockW >> 1u ) ) / ( blockW - 1u );
				const uint32_t Dt = ( 1024u + ( blockH >> 1u ) ) / ( blockH - 1u );
				for ( uint32_t ty = 0u; ty < blockH; ++ty ) {
					const uint32_t gt = ( Dt * ty * ( gridH - 1u ) + 32u ) >> 6u;
					const uint32_t jt = gt >> 4u;
					const uint32_t ft = gt & 15u;
					for ( uint32_t tx = 0u; tx < blockW; ++tx ) {
						const float t = ( invLenSq > 0.0f )
											? std::clamp( simd_dot( px[ty * blockW + tx] - e0, dir ) * invLenSq,
														  0.0f, 1.0f )
											: 0.0f;
						const uint32_t gs = ( Ds * tx * ( gridW - 1u ) + 32u ) >> 6u;
						const uint32_t js = gs >> 4u;
						const uint32_t fs = gs & 15u;
						const uint32_t w11 = ( fs * ft + 8u ) >> 4u;
						const uint32_t w10 = ft - w11;
						const uint32_t w01 = fs - w11;
						const uint32_t w00 = 16u - fs - ft + w11;
						num[jt * gridW + js] += static_cast<float>( w00 ) * t;
						den[jt * gridW + js] += static_cast<float>( w00 );
						if ( js + 1u < gridW && w01 > 0u ) {
							num[jt * gridW + js + 1u] += static_cast<float>( w01 ) * t;
							den[jt * gridW + js + 1u] += static_cast<float>( w01 );
						}
						if ( jt + 1u < gridH && w10 > 0u ) {
							num[( jt + 1u ) * gridW + js] += static_cast<float>( w10 ) * t;
							den[( jt + 1u ) * gridW + js] += static_cast<float>( w10 );
						}
						if ( js + 1u < gridW && jt + 1u < gridH && w11 > 0u ) {
							num[( jt + 1u ) * gridW + js + 1u] += static_cast<float>( w11 ) * t;
							den[( jt + 1u ) * gridW + js + 1u] += static_cast<float>( w11 );
						}
					}
				}
			}
			for ( uint32_t k = 0u; k < gridCount; ++k ) {
				const float tg = ( den[k] > 1e-6f ) ? std::clamp( num[k] / den[k], 0.0f, 1.0f ) : 0.0f;
				const uint32_t q = std::min<uint32_t>(
					static_cast<uint32_t>( std::lrintf( tg * static_cast<float>( maxQ ) ) ), maxQ );
				qW[k] = q;
				unqW[k] =
					( weightBitWidth == 3u ) ? cookerAstcUnquantWeight3( q ) : cookerAstcUnquantWeight2( q );
			}
			float a00 = 0.0f, a01 = 0.0f, a11 = 0.0f;
			simd_float3 b0{ 0.0f, 0.0f, 0.0f };
			simd_float3 b1{ 0.0f, 0.0f, 0.0f };
			for ( uint32_t ty = 0u; ty < blockH; ++ty ) {
				for ( uint32_t tx = 0u; tx < blockW; ++tx ) {
					const float wf =
						static_cast<float>( detail::astcInfillWeightCpu( tx, ty, blockW, blockH, gridW, gridH, unqW ) ) *
						( 1.0f / 64.0f );
					const float omw = 1.0f - wf;
					const simd_float3 c = px[ty * blockW + tx];
					a00 += omw * omw;
					a01 += omw * wf;
					a11 += wf * wf;
					b0 += omw * c;
					b1 += wf * c;
				}
			}
			const float det = a00 * a11 - a01 * a01;
			if ( det > 1e-4f ) {
				const float invDet = 1.0f / det;
				e0 = simd_clamp( ( a11 * b0 - a01 * b1 ) * invDet, simd_float3{ 0.0f, 0.0f, 0.0f },
								 simd_float3{ 255.0f, 255.0f, 255.0f } );
				e1 = simd_clamp( ( a00 * b1 - a01 * b0 ) * invDet, simd_float3{ 0.0f, 0.0f, 0.0f },
								 simd_float3{ 255.0f, 255.0f, 255.0f } );
			}
		}
		uint32_t r0 = static_cast<uint32_t>( std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( e0.x ) ), 0, 255 ) );
		uint32_t g0 = static_cast<uint32_t>( std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( e0.y ) ), 0, 255 ) );
		uint32_t b0 = static_cast<uint32_t>( std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( e0.z ) ), 0, 255 ) );
		uint32_t r1 = static_cast<uint32_t>( std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( e1.x ) ), 0, 255 ) );
		uint32_t g1 = static_cast<uint32_t>( std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( e1.y ) ), 0, 255 ) );
		uint32_t b1 = static_cast<uint32_t>( std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( e1.z ) ), 0, 255 ) );
		if ( r0 + g0 + b0 > r1 + g1 + b1 ) {
			std::swap( r0, r1 );
			std::swap( g0, g1 );
			std::swap( b0, b1 );
			for ( uint32_t k = 0u; k < gridCount; ++k ) {
				qW[k] = maxQ - qW[k];
				unqW[k] =
					( weightBitWidth == 3u ) ? cookerAstcUnquantWeight3( qW[k] ) : cookerAstcUnquantWeight2( qW[k] );
			}
		}
		const uint32_t R0 = r0 * 257u, G0 = g0 * 257u, B0 = b0 * 257u;
		const uint32_t R1 = r1 * 257u, G1 = g1 * 257u, B1 = b1 * 257u;
		float sse = 0.0f;
		for ( uint32_t ty = 0u; ty < blockH; ++ty ) {
			for ( uint32_t tx = 0u; tx < blockW; ++tx ) {
				const uint32_t w = detail::astcInfillWeightCpu( tx, ty, blockW, blockH, gridW, gridH, unqW );
				const uint32_t omw = 64u - w;
				const float dr = float( ( ( R0 * omw + R1 * w + 32u ) >> 6u ) >> 8u ) - px[ty * blockW + tx].x;
				const float dg = float( ( ( G0 * omw + G1 * w + 32u ) >> 6u ) >> 8u ) - px[ty * blockW + tx].y;
				const float db = float( ( ( B0 * omw + B1 * w + 32u ) >> 6u ) >> 8u ) - px[ty * blockW + tx].z;
				sse += dr * dr + dg * dg + db * db;
			}
		}
		outBlk[0] = outBlk[1] = outBlk[2] = outBlk[3] = 0u;
		detail::writeBits128( outBlk, 0u, 11u, blockModeCode );
		detail::writeBits128( outBlk, 11u, 2u, 0u );
		detail::writeBits128( outBlk, 13u, 4u, kAstcCemLdrRgbDirect );
		detail::writeBits128( outBlk, 17u, 8u, r0 );
		detail::writeBits128( outBlk, 25u, 8u, r1 );
		detail::writeBits128( outBlk, 33u, 8u, g0 );
		detail::writeBits128( outBlk, 41u, 8u, g1 );
		detail::writeBits128( outBlk, 49u, 8u, b0 );
		detail::writeBits128( outBlk, 57u, 8u, b1 );
		for ( uint32_t k = 0u; k < gridCount; ++k ) {
			detail::writeBitsReversed128( outBlk, k * weightBitWidth, weightBitWidth, qW[k] );
		}
		return sse;
	};

	auto evalCandidateRgba = [&]( const simd_float4* px, uint32_t gridW, uint32_t gridH, uint32_t weightBitWidth,
								  uint32_t blockModeCode, simd_float4 initE0, simd_float4 initE1,
								  uint32_t outBlk[4] ) -> float {
		const uint32_t texelCount = blockW * blockH;
		const uint32_t gridCount = gridW * gridH;
		const uint32_t maxQ = ( 1u << weightBitWidth ) - 1u;
		simd_float4 e0 = initE0;
		simd_float4 e1 = initE1;
		uint32_t qW[32] = {};
		uint32_t unqW[32] = {};
		const uint32_t passes = std::clamp<uint32_t>( qualityIters, 1u, 6u );
		for ( uint32_t pass = 0u; pass < passes; ++pass ) {
			const simd_float4 dir = e1 - e0;
			const float lenSq = simd_dot( dir, dir );
			const float invLenSq = ( lenSq > 1e-5f ) ? ( 1.0f / lenSq ) : 0.0f;
			float num[32] = {};
			float den[32] = {};
			if ( gridW == blockW && gridH == blockH ) {
				for ( uint32_t i = 0u; i < texelCount; ++i ) {
					num[i] = ( invLenSq > 0.0f ) ? std::clamp( simd_dot( px[i] - e0, dir ) * invLenSq, 0.0f, 1.0f )
												 : 0.0f;
					den[i] = 1.0f;
				}
			} else {
				const uint32_t Ds = ( 1024u + ( blockW >> 1u ) ) / ( blockW - 1u );
				const uint32_t Dt = ( 1024u + ( blockH >> 1u ) ) / ( blockH - 1u );
				for ( uint32_t ty = 0u; ty < blockH; ++ty ) {
					const uint32_t gt = ( Dt * ty * ( gridH - 1u ) + 32u ) >> 6u;
					const uint32_t jt = gt >> 4u;
					const uint32_t ft = gt & 15u;
					for ( uint32_t tx = 0u; tx < blockW; ++tx ) {
						const float t = ( invLenSq > 0.0f )
											? std::clamp( simd_dot( px[ty * blockW + tx] - e0, dir ) * invLenSq,
														  0.0f, 1.0f )
											: 0.0f;
						const uint32_t gs = ( Ds * tx * ( gridW - 1u ) + 32u ) >> 6u;
						const uint32_t js = gs >> 4u;
						const uint32_t fs = gs & 15u;
						const uint32_t w11 = ( fs * ft + 8u ) >> 4u;
						const uint32_t w10 = ft - w11;
						const uint32_t w01 = fs - w11;
						const uint32_t w00 = 16u - fs - ft + w11;
						num[jt * gridW + js] += static_cast<float>( w00 ) * t;
						den[jt * gridW + js] += static_cast<float>( w00 );
						if ( js + 1u < gridW && w01 > 0u ) {
							num[jt * gridW + js + 1u] += static_cast<float>( w01 ) * t;
							den[jt * gridW + js + 1u] += static_cast<float>( w01 );
						}
						if ( jt + 1u < gridH && w10 > 0u ) {
							num[( jt + 1u ) * gridW + js] += static_cast<float>( w10 ) * t;
							den[( jt + 1u ) * gridW + js] += static_cast<float>( w10 );
						}
						if ( js + 1u < gridW && jt + 1u < gridH && w11 > 0u ) {
							num[( jt + 1u ) * gridW + js + 1u] += static_cast<float>( w11 ) * t;
							den[( jt + 1u ) * gridW + js + 1u] += static_cast<float>( w11 );
						}
					}
				}
			}
			for ( uint32_t k = 0u; k < gridCount; ++k ) {
				const float tg = ( den[k] > 1e-6f ) ? std::clamp( num[k] / den[k], 0.0f, 1.0f ) : 0.0f;
				const uint32_t q = std::min<uint32_t>(
					static_cast<uint32_t>( std::lrintf( tg * static_cast<float>( maxQ ) ) ), maxQ );
				qW[k] = q;
				unqW[k] =
					( weightBitWidth == 3u ) ? cookerAstcUnquantWeight3( q ) : cookerAstcUnquantWeight2( q );
			}
			float a00 = 0.0f, a01 = 0.0f, a11 = 0.0f;
			simd_float4 b0{ 0.0f, 0.0f, 0.0f, 0.0f };
			simd_float4 b1{ 0.0f, 0.0f, 0.0f, 0.0f };
			for ( uint32_t ty = 0u; ty < blockH; ++ty ) {
				for ( uint32_t tx = 0u; tx < blockW; ++tx ) {
					const float wf =
						static_cast<float>( detail::astcInfillWeightCpu( tx, ty, blockW, blockH, gridW, gridH, unqW ) ) *
						( 1.0f / 64.0f );
					const float omw = 1.0f - wf;
					const simd_float4 c = px[ty * blockW + tx];
					a00 += omw * omw;
					a01 += omw * wf;
					a11 += wf * wf;
					b0 += omw * c;
					b1 += wf * c;
				}
			}
			const float det = a00 * a11 - a01 * a01;
			if ( det > 1e-4f ) {
				const float invDet = 1.0f / det;
				e0 = simd_clamp( ( a11 * b0 - a01 * b1 ) * invDet, simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f },
								 simd_float4{ 255.0f, 255.0f, 255.0f, 255.0f } );
				e1 = simd_clamp( ( a00 * b1 - a01 * b0 ) * invDet, simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f },
								 simd_float4{ 255.0f, 255.0f, 255.0f, 255.0f } );
			}
		}
		uint32_t r0 = static_cast<uint32_t>( std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( e0.x ) ), 0, 255 ) );
		uint32_t g0 = static_cast<uint32_t>( std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( e0.y ) ), 0, 255 ) );
		uint32_t b0 = static_cast<uint32_t>( std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( e0.z ) ), 0, 255 ) );
		uint32_t a0 = static_cast<uint32_t>( std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( e0.w ) ), 0, 255 ) );
		uint32_t r1 = static_cast<uint32_t>( std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( e1.x ) ), 0, 255 ) );
		uint32_t g1 = static_cast<uint32_t>( std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( e1.y ) ), 0, 255 ) );
		uint32_t b1 = static_cast<uint32_t>( std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( e1.z ) ), 0, 255 ) );
		uint32_t a1 = static_cast<uint32_t>( std::clamp<int32_t>( static_cast<int32_t>( std::lrintf( e1.w ) ), 0, 255 ) );
		if ( r0 + g0 + b0 > r1 + g1 + b1 ) {
			std::swap( r0, r1 );
			std::swap( g0, g1 );
			std::swap( b0, b1 );
			std::swap( a0, a1 );
			for ( uint32_t k = 0u; k < gridCount; ++k ) {
				qW[k] = maxQ - qW[k];
				unqW[k] =
					( weightBitWidth == 3u ) ? cookerAstcUnquantWeight3( qW[k] ) : cookerAstcUnquantWeight2( qW[k] );
			}
		}
		const uint32_t R0 = r0 * 257u, G0 = g0 * 257u, B0 = b0 * 257u, A0 = a0 * 257u;
		const uint32_t R1 = r1 * 257u, G1 = g1 * 257u, B1 = b1 * 257u, A1 = a1 * 257u;
		float sse = 0.0f;
		for ( uint32_t ty = 0u; ty < blockH; ++ty ) {
			for ( uint32_t tx = 0u; tx < blockW; ++tx ) {
				const uint32_t w = detail::astcInfillWeightCpu( tx, ty, blockW, blockH, gridW, gridH, unqW );
				const uint32_t omw = 64u - w;
				const simd_float4 ref = px[ty * blockW + tx];
				const float dr = float( ( ( R0 * omw + R1 * w + 32u ) >> 6u ) >> 8u ) - ref.x;
				const float dg = float( ( ( G0 * omw + G1 * w + 32u ) >> 6u ) >> 8u ) - ref.y;
				const float db = float( ( ( B0 * omw + B1 * w + 32u ) >> 6u ) >> 8u ) - ref.z;
				const float da = float( ( ( A0 * omw + A1 * w + 32u ) >> 6u ) >> 8u ) - ref.w;
				sse += dr * dr + dg * dg + db * db + da * da;
			}
		}
		outBlk[0] = outBlk[1] = outBlk[2] = outBlk[3] = 0u;
		detail::writeBits128( outBlk, 0u, 11u, blockModeCode );
		detail::writeBits128( outBlk, 11u, 2u, 0u );
		detail::writeBits128( outBlk, 13u, 4u, kAstcCemLdrRgbaDirect );
		detail::writeBits128( outBlk, 17u, 8u, r0 );
		detail::writeBits128( outBlk, 25u, 8u, r1 );
		detail::writeBits128( outBlk, 33u, 8u, g0 );
		detail::writeBits128( outBlk, 41u, 8u, g1 );
		detail::writeBits128( outBlk, 49u, 8u, b0 );
		detail::writeBits128( outBlk, 57u, 8u, b1 );
		detail::writeBits128( outBlk, 65u, 8u, a0 );
		detail::writeBits128( outBlk, 73u, 8u, a1 );
		for ( uint32_t k = 0u; k < gridCount; ++k ) {
			detail::writeBitsReversed128( outBlk, k * weightBitWidth, weightBitWidth, qW[k] );
		}
		return sse;
	};

	const uint32_t texelCount = blockW * blockH;
	for ( uint32_t by = 0u; by < blocksY; ++by ) {
		for ( uint32_t bx = 0u; bx < blocksX; ++bx ) {
			simd_float4 px4[64]{};
			simd_float4 sum4{ 0.0f, 0.0f, 0.0f, 0.0f };
			simd_float3 cmin{ 255.0f, 255.0f, 255.0f };
			simd_float3 cmax{ 0.0f, 0.0f, 0.0f };
			float minAlpha = 255.0f;
			for ( uint32_t ty = 0u; ty < blockH; ++ty ) {
				const uint32_t sy = std::min( by * blockH + ty, height - 1u );
				for ( uint32_t tx = 0u; tx < blockW; ++tx ) {
					const uint32_t sx = std::min( bx * blockW + tx, width - 1u );
					const size_t off = ( static_cast<size_t>( sy ) * width + sx ) * 4u;
					const simd_float4 c4{ float( srcRgba[off + 0u] ), float( srcRgba[off + 1u] ),
										  float( srcRgba[off + 2u] ), float( srcRgba[off + 3u] ) };
					px4[ty * blockW + tx] = c4;
					sum4 += c4;
					const simd_float3 c3{ c4.x, c4.y, c4.z };
					cmin = simd_min( cmin, c3 );
					cmax = simd_max( cmax, c3 );
					minAlpha = std::min( minAlpha, c4.w );
				}
			}

			uint32_t bestBlk[4] = {};
			if ( minAlpha >= 255.0f ) {
				simd_float3 px[64]{};
				for ( uint32_t i = 0u; i < texelCount; ++i ) {
					px[i] = simd_float3{ px4[i].x, px4[i].y, px4[i].z };
				}
				const simd_float3 mu{ sum4.x / static_cast<float>( texelCount ),
									  sum4.y / static_cast<float>( texelCount ),
									  sum4.z / static_cast<float>( texelCount ) };
				float c00 = 0.0f, c01 = 0.0f, c02 = 0.0f, c11 = 0.0f, c12 = 0.0f, c22 = 0.0f;
				simd_float3 bestDev{ 0.0f, 0.0f, 0.0f };
				float bestDistSq = 0.0f;
				for ( uint32_t i = 0u; i < texelCount; ++i ) {
					const simd_float3 d = px[i] - mu;
					const float dSq = simd_dot( d, d );
					if ( dSq > bestDistSq ) {
						bestDistSq = dSq;
						bestDev = d;
					}
					c00 += d.x * d.x;
					c01 += d.x * d.y;
					c02 += d.x * d.z;
					c11 += d.y * d.y;
					c12 += d.y * d.z;
					c22 += d.z * d.z;
				}
				// Seed from furthest deviation from mean (avoids orthogonal cmax-cmin collapse on opponent colors).
				simd_float3 axis = ( bestDistSq > 1e-6f ) ? bestDev : ( cmax - cmin );
				if ( simd_dot( axis, axis ) < 1e-6f ) {
					axis = simd_float3{ 1.0f, 1.0f, 1.0f };
				}
				axis = simd_normalize( axis );
				for ( uint32_t iter = 0u; iter < 6u; ++iter ) {
					simd_float3 nv{ c00 * axis.x + c01 * axis.y + c02 * axis.z,
									c01 * axis.x + c11 * axis.y + c12 * axis.z,
									c02 * axis.x + c12 * axis.y + c22 * axis.z };
					float nLen = simd_length( nv );
					if ( nLen < 1e-7f && iter == 0u ) {
						if ( c00 >= c11 && c00 >= c22 ) {
							nv = simd_float3{ c00, c01, c02 };
						} else if ( c11 >= c22 ) {
							nv = simd_float3{ c01, c11, c12 };
						} else {
							nv = simd_float3{ c02, c12, c22 };
						}
						nLen = simd_length( nv );
					}
					if ( nLen < 1e-7f ) {
						break;
					}
					axis = nv / nLen;
				}
				float tMin = 1e9f;
				float tMax = -1e9f;
				for ( uint32_t i = 0u; i < texelCount; ++i ) {
					const float proj = simd_dot( px[i] - mu, axis );
					tMin = std::min( tMin, proj );
					tMax = std::max( tMax, proj );
				}
				const simd_float3 initE0 = simd_clamp( mu + axis * tMin, simd_float3{ 0.0f, 0.0f, 0.0f },
													   simd_float3{ 255.0f, 255.0f, 255.0f } );
				const simd_float3 initE1 = simd_clamp( mu + axis * tMax, simd_float3{ 0.0f, 0.0f, 0.0f },
													   simd_float3{ 255.0f, 255.0f, 255.0f } );

				const float bestSse =
					evalCandidate( px, 4u, 4u, 3u, kAstcBlockMode4x4Bit3, initE0, initE1, bestBlk );
				if ( blockW == 6u ) {
					uint32_t altBlk[4] = {};
					if ( evalCandidate( px, 5u, 5u, 2u, kAstcBlockMode5x5Bit2, initE0, initE1, altBlk ) < bestSse ) {
						std::memcpy( bestBlk, altBlk, sizeof( bestBlk ) );
					}
				} else if ( blockW == 8u ) {
					uint32_t altBlk[4] = {};
					if ( evalCandidate( px, 6u, 5u, 2u, kAstcBlockMode6x5Bit2, initE0, initE1, altBlk ) < bestSse ) {
						std::memcpy( bestBlk, altBlk, sizeof( bestBlk ) );
					}
				}
			} else {
				// Non-opaque block: encode all 4 RGBA channels via Khronos ASTC CEM=12 (LDR RGBA Direct).
				const simd_float4 mu = sum4 / static_cast<float>( texelCount );
				float cov[16] = {};
				simd_float4 bestDev{ 0.0f, 0.0f, 0.0f, 0.0f };
				float bestDistSq = 0.0f;
				for ( uint32_t i = 0u; i < texelCount; ++i ) {
					const simd_float4 d = px4[i] - mu;
					const float dSq = simd_dot( d, d );
					if ( dSq > bestDistSq ) {
						bestDistSq = dSq;
						bestDev = d;
					}
					const float r[4] = { d.x, d.y, d.z, d.w };
					for ( uint32_t a = 0u; a < 4u; ++a ) {
						for ( uint32_t b = 0u; b < 4u; ++b ) {
							cov[a * 4u + b] += r[a] * r[b];
						}
					}
				}
				auto maxVarCol = [&]() noexcept -> simd_float4 {
					uint32_t bestCol = 0u;
					float bestDiag = cov[0];
					for ( uint32_t c = 1u; c < 4u; ++c ) {
						if ( cov[c * 4u + c] > bestDiag ) {
							bestDiag = cov[c * 4u + c];
							bestCol = c;
						}
					}
					if ( bestDiag <= 1e-8f ) {
						return simd_float4{ 1.0f, 0.0f, 0.0f, 0.0f };
					}
					const simd_float4 col{ cov[bestCol * 4u + 0u], cov[bestCol * 4u + 1u], cov[bestCol * 4u + 2u],
										   cov[bestCol * 4u + 3u] };
					const float l = simd_length( col );
					return ( l > 1e-8f ) ? ( col / l ) : simd_float4{ 1.0f, 0.0f, 0.0f, 0.0f };
				};
				simd_float4 axis = ( bestDistSq > 1e-6f ) ? ( bestDev / std::sqrt( bestDistSq ) ) : maxVarCol();
				for ( uint32_t iter = 0u; iter < 8u; ++iter ) {
					simd_float4 nv{ cov[0] * axis.x + cov[1] * axis.y + cov[2] * axis.z + cov[3] * axis.w,
									cov[4] * axis.x + cov[5] * axis.y + cov[6] * axis.z + cov[7] * axis.w,
									cov[8] * axis.x + cov[9] * axis.y + cov[10] * axis.z + cov[11] * axis.w,
									cov[12] * axis.x + cov[13] * axis.y + cov[14] * axis.z + cov[15] * axis.w };
					float nLen = simd_length( nv );
					if ( nLen < 1e-7f && iter == 0u ) {
						const simd_float4 fb = maxVarCol();
						nv = simd_float4{ cov[0] * fb.x + cov[1] * fb.y + cov[2] * fb.z + cov[3] * fb.w,
										  cov[4] * fb.x + cov[5] * fb.y + cov[6] * fb.z + cov[7] * fb.w,
										  cov[8] * fb.x + cov[9] * fb.y + cov[10] * fb.z + cov[11] * fb.w,
										  cov[12] * fb.x + cov[13] * fb.y + cov[14] * fb.z + cov[15] * fb.w };
						nLen = simd_length( nv );
					}
					if ( nLen < 1e-7f ) {
						break;
					}
					axis = nv / nLen;
				}
				float tMin = 1e9f;
				float tMax = -1e9f;
				for ( uint32_t i = 0u; i < texelCount; ++i ) {
					const float proj = simd_dot( px4[i] - mu, axis );
					tMin = std::min( tMin, proj );
					tMax = std::max( tMax, proj );
				}
				const simd_float4 initE0 = simd_clamp( mu + axis * tMin, simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f },
													   simd_float4{ 255.0f, 255.0f, 255.0f, 255.0f } );
				const simd_float4 initE1 = simd_clamp( mu + axis * tMax, simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f },
													   simd_float4{ 255.0f, 255.0f, 255.0f, 255.0f } );

				float bestSse =
					evalCandidateRgba( px4, 4u, 4u, 2u, kAstcBlockMode4x4Bit2, initE0, initE1, bestBlk );
				{
					uint32_t altBlk[4] = {};
					const float altSse =
						evalCandidateRgba( px4, 4u, 3u, 3u, kAstcBlockMode4x3Bit3, initE0, initE1, altBlk );
					if ( altSse < bestSse ) {
						bestSse = altSse;
						std::memcpy( bestBlk, altBlk, sizeof( bestBlk ) );
					}
				}
				if ( blockW >= 6u ) {
					uint32_t altBlk[4] = {};
					const float altSse54 =
						evalCandidateRgba( px4, 5u, 4u, 2u, kAstcBlockMode5x4Bit2, initE0, initE1, altBlk );
					if ( altSse54 < bestSse ) {
						bestSse = altSse54;
						std::memcpy( bestBlk, altBlk, sizeof( bestBlk ) );
					}
					const float altSse53 =
						evalCandidateRgba( px4, 5u, 3u, 3u, kAstcBlockMode5x3Bit3, initE0, initE1, altBlk );
					if ( altSse53 < bestSse ) {
						std::memcpy( bestBlk, altBlk, sizeof( bestBlk ) );
					}
				}
			}
			std::memcpy( out.data() + ( static_cast<size_t>( by ) * blocksX + bx ) * 16u, bestBlk, 16u );
		}
	}
	return fx::Result<std::vector<uint8_t>, NativeCookError>::success( std::move( out ) );
}

// Khronos ASTC 1.0 spec-compliant software decoder oracle (supports Row-1 CEM=8 RGB & CEM=12 RGBA 4x4/6x6/8x8 blocks).
[[nodiscard]] inline fx::Result<std::vector<uint8_t>, NativeCookError>
decodeAstcLdrBlocksCpu( std::span<const uint8_t> astcBytes, uint32_t width, uint32_t height, uint32_t blockW,
						uint32_t blockH ) {
	if ( width == 0u || height == 0u || ( blockW != 4u && blockW != 6u && blockW != 8u ) ||
		 blockW != blockH ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::InvalidInput );
	}
	const uint32_t blocksX = ( width + blockW - 1u ) / blockW;
	const uint32_t blocksY = ( height + blockH - 1u ) / blockH;
	if ( astcBytes.size() < static_cast<size_t>( blocksX ) * static_cast<size_t>( blocksY ) * 16u ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::SizeMismatch );
	}

	std::vector<uint8_t> out( static_cast<size_t>( width ) * static_cast<size_t>( height ) * 4u, 255u );
	for ( uint32_t by = 0u; by < blocksY; ++by ) {
		for ( uint32_t bx = 0u; bx < blocksX; ++bx ) {
			uint32_t blk[4] = {};
			std::memcpy( blk, astcBytes.data() + ( static_cast<size_t>( by ) * blocksX + bx ) * 16u, 16u );

			const uint32_t mode = detail::readBits128( blk, 0u, 11u );
			const uint32_t partCountMinus1 = detail::readBits128( blk, 11u, 2u );
			const uint32_t cem = detail::readBits128( blk, 13u, 4u );
			if ( partCountMinus1 != 0u || ( cem != kAstcCemLdrRgbDirect && cem != kAstcCemLdrRgbaDirect ) ) {
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
					NativeCookError::InvalidInput );
			}
			if ( ( mode & 3u ) == 0u || ( ( mode >> 2u ) & 3u ) != 0u || ( ( mode >> 9u ) & 3u ) != 0u ) {
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
					NativeCookError::InvalidInput );
			}
			const uint32_t baseQuant = ( ( mode >> 4u ) & 1u ) | ( ( mode & 3u ) << 1u );
			const uint32_t gridH = ( ( mode >> 5u ) & 3u ) + 2u;
			const uint32_t gridW = ( ( mode >> 7u ) & 3u ) + 4u;
			const uint32_t weightBitWidth = ( baseQuant == 7u ) ? 3u : ( ( baseQuant == 4u ) ? 2u : 0u );
			const uint32_t endpointBits = ( cem == kAstcCemLdrRgbaDirect ) ? 64u : 48u;
			if ( weightBitWidth == 0u || gridW > blockW || gridH > blockH ||
				 17u + endpointBits + gridW * gridH * weightBitWidth > 128u ) {
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
					NativeCookError::InvalidInput );
			}

			const uint32_t v0 = detail::readBits128( blk, 17u, 8u );
			const uint32_t v1 = detail::readBits128( blk, 25u, 8u );
			const uint32_t v2 = detail::readBits128( blk, 33u, 8u );
			const uint32_t v3 = detail::readBits128( blk, 41u, 8u );
			const uint32_t v4 = detail::readBits128( blk, 49u, 8u );
			const uint32_t v5 = detail::readBits128( blk, 57u, 8u );
			const uint32_t v6 = ( cem == kAstcCemLdrRgbaDirect ) ? detail::readBits128( blk, 65u, 8u ) : 255u;
			const uint32_t v7 = ( cem == kAstcCemLdrRgbaDirect ) ? detail::readBits128( blk, 73u, 8u ) : 255u;
			uint32_t e0[4] = { v0, v2, v4, v6 };
			uint32_t e1[4] = { v1, v3, v5, v7 };
			if ( v1 + v3 + v5 < v0 + v2 + v4 ) {
				e0[0] = ( v1 + v5 ) >> 1u;
				e0[1] = ( v3 + v5 ) >> 1u;
				e0[2] = v5;
				e0[3] = v7;
				e1[0] = ( v0 + v4 ) >> 1u;
				e1[1] = ( v2 + v4 ) >> 1u;
				e1[2] = v4;
				e1[3] = v6;
			}

			uint32_t unqWeights[32] = {};
			const uint32_t gridCount = gridW * gridH;
			for ( uint32_t k = 0u; k < gridCount; ++k ) {
				const uint32_t q = detail::readBitsReversed128( blk, k * weightBitWidth, weightBitWidth );
				unqWeights[k] =
					( weightBitWidth == 3u ) ? cookerAstcUnquantWeight3( q ) : cookerAstcUnquantWeight2( q );
			}

			const uint32_t C0[4] = { e0[0] * 257u, e0[1] * 257u, e0[2] * 257u, e0[3] * 257u };
			const uint32_t C1[4] = { e1[0] * 257u, e1[1] * 257u, e1[2] * 257u, e1[3] * 257u };
			for ( uint32_t ty = 0u; ty < blockH; ++ty ) {
				const uint32_t py = by * blockH + ty;
				if ( py >= height ) {
					continue;
				}
				for ( uint32_t tx = 0u; tx < blockW; ++tx ) {
					const uint32_t px = bx * blockW + tx;
					if ( px >= width ) {
						continue;
					}
					const uint32_t w =
						detail::astcInfillWeightCpu( tx, ty, blockW, blockH, gridW, gridH, unqWeights );
					const uint32_t omw = 64u - w;
					const size_t off = ( static_cast<size_t>( py ) * width + px ) * 4u;
					out[off + 0u] = static_cast<uint8_t>( ( ( C0[0] * omw + C1[0] * w + 32u ) >> 6u ) >> 8u );
					out[off + 1u] = static_cast<uint8_t>( ( ( C0[1] * omw + C1[1] * w + 32u ) >> 6u ) >> 8u );
					out[off + 2u] = static_cast<uint8_t>( ( ( C0[2] * omw + C1[2] * w + 32u ) >> 6u ) >> 8u );
					out[off + 3u] = static_cast<uint8_t>( ( ( C0[3] * omw + C1[3] * w + 32u ) >> 6u ) >> 8u );
				}
			}
		}
	}
	return fx::Result<std::vector<uint8_t>, NativeCookError>::success( std::move( out ) );
}

// Khronos / Direct3D BC7 Mode 6 spec-compliant software decoder oracle.
[[nodiscard]] inline fx::Result<std::vector<uint8_t>, NativeCookError>
decodeBc7Mode6BlocksCpu( std::span<const uint8_t> bc7Bytes, uint32_t width, uint32_t height ) {
	if ( width == 0u || height == 0u ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::InvalidInput );
	}
	const uint32_t blocksX = ( width + 3u ) / 4u;
	const uint32_t blocksY = ( height + 3u ) / 4u;
	if ( bc7Bytes.size() < static_cast<size_t>( blocksX ) * static_cast<size_t>( blocksY ) * 16u ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::SizeMismatch );
	}

	std::vector<uint8_t> out( static_cast<size_t>( width ) * static_cast<size_t>( height ) * 4u, 0u );
	for ( uint32_t by = 0u; by < blocksY; ++by ) {
		for ( uint32_t bx = 0u; bx < blocksX; ++bx ) {
			uint32_t blk[4] = {};
			std::memcpy( blk, bc7Bytes.data() + ( static_cast<size_t>( by ) * blocksX + bx ) * 16u, 16u );

			const uint32_t mode = detail::readBits128( blk, 0u, 7u );
			if ( mode != kBc7Mode6PrefixBits ) {
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
					NativeCookError::InvalidInput );
			}
			const uint32_t p0 = detail::readBits128( blk, 63u, 1u );
			const uint32_t p1 = detail::readBits128( blk, 64u, 1u );
			const uint32_t ep0[4] = {
				( detail::readBits128( blk, 7u, 7u ) << 1u ) | p0,
				( detail::readBits128( blk, 21u, 7u ) << 1u ) | p0,
				( detail::readBits128( blk, 35u, 7u ) << 1u ) | p0,
				( detail::readBits128( blk, 49u, 7u ) << 1u ) | p0,
			};
			const uint32_t ep1[4] = {
				( detail::readBits128( blk, 14u, 7u ) << 1u ) | p1,
				( detail::readBits128( blk, 28u, 7u ) << 1u ) | p1,
				( detail::readBits128( blk, 42u, 7u ) << 1u ) | p1,
				( detail::readBits128( blk, 56u, 7u ) << 1u ) | p1,
			};
			for ( uint32_t i = 0u; i < 16u; ++i ) {
				const uint32_t idx = ( i == 0u ) ? detail::readBits128( blk, 65u, 3u )
												 : detail::readBits128( blk, 68u + ( i - 1u ) * 4u, 4u );
				const uint32_t w = cookerBc7Weight4( idx );
				const uint32_t omw = 64u - w;
				const uint32_t px = bx * 4u + ( i & 3u );
				const uint32_t py = by * 4u + ( i >> 2u );
				if ( px < width && py < height ) {
					const size_t off = ( static_cast<size_t>( py ) * width + px ) * 4u;
					for ( uint32_t c = 0u; c < 4u; ++c ) {
						out[off + c] = static_cast<uint8_t>( ( ep0[c] * omw + ep1[c] * w + 32u ) >> 6u );
					}
				}
			}
		}
	}
	return fx::Result<std::vector<uint8_t>, NativeCookError>::success( std::move( out ) );
}

// Pure C++20 NTC software decoder matching Metal kernel `cookDecodeNtcLatentBlocks`.
[[nodiscard]] inline fx::Result<std::vector<uint8_t>, NativeCookError>
decodeNtcLatentBlocksCpu( std::span<const uint8_t> ntcBytes, uint32_t width, uint32_t height,
						  uint32_t tileDim ) {
	if ( width == 0u || height == 0u || ( tileDim != 8u && tileDim != 16u ) ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::InvalidInput );
	}
	const uint32_t blocksX = ( width + tileDim - 1u ) / tileDim;
	const uint32_t blocksY = ( height + tileDim - 1u ) / tileDim;
	const size_t tileBytes = ( tileDim == 16u ) ? sizeof( NtcLatentTile64 ) : sizeof( NtcLatentTile32 );
	if ( ntcBytes.size() < static_cast<size_t>( blocksX ) * static_cast<size_t>( blocksY ) * tileBytes ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::SizeMismatch );
	}

	std::vector<uint8_t> out( static_cast<size_t>( width ) * static_cast<size_t>( height ) * 4u, 0u );
	for ( uint32_t y = 0u; y < height; ++y ) {
		const uint32_t by = y / tileDim;
		const uint32_t ly = y - by * tileDim;
		for ( uint32_t x = 0u; x < width; ++x ) {
			const uint32_t bx = x / tileDim;
			const uint32_t lx = x - bx * tileDim;
			const size_t tileIdx = static_cast<size_t>( by ) * blocksX + bx;
			simd_float4 color{ 0.0f, 0.0f, 0.0f, 1.0f };

			if ( tileDim == 8u ) {
				NtcLatentTile32 t{};
				std::memcpy( &t, ntcBytes.data() + tileIdx * sizeof( NtcLatentTile32 ), sizeof( t ) );
				const simd_float4 mu =
					simd_float4{ float( t.meanRgba[0] ), float( t.meanRgba[1] ), float( t.meanRgba[2] ),
								 float( t.meanRgba[3] ) } *
					( 1.0f / 255.0f );
				simd_float4 e0 = simd_float4{ float( t.dir0[0] ), float( t.dir0[1] ), float( t.dir0[2] ),
											  float( t.dir0[3] ) } *
								 ( 1.0f / 127.0f );
				simd_float4 e1 = simd_float4{ float( t.dir1[0] ), float( t.dir1[1] ), float( t.dir1[2] ),
											  float( t.dir1[3] ) } *
								 ( 1.0f / 127.0f );
				const float l0 = simd_length( e0 );
				e0 = ( l0 > 1e-5f ) ? ( e0 / l0 ) : simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f };
				const float l1 = simd_length( e1 );
				e1 = ( l1 > 1e-5f ) ? ( e1 / l1 ) : simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f };
				const float s0 = cookerHalfBitsToFloat( t.scale0Half );
				const float s1 = cookerHalfBitsToFloat( t.scale1Half );

				const float fu = static_cast<float>( lx ) * ( 3.0f / 7.0f );
				const float fv = static_cast<float>( ly ) * ( 3.0f / 7.0f );
				const uint32_t ix = std::min<uint32_t>( static_cast<uint32_t>( std::floor( fu ) ), 2u );
				const uint32_t iy = std::min<uint32_t>( static_cast<uint32_t>( std::floor( fv ) ), 2u );
				const float fx = fu - static_cast<float>( ix );
				const float fy = fv - static_cast<float>( iy );
				const simd_float2 q00 = cookerUnpackNibblePair( t.latentPairs[iy * 4u + ix], 1.0f / 7.0f );
				const simd_float2 q10 = cookerUnpackNibblePair( t.latentPairs[iy * 4u + ix + 1u], 1.0f / 7.0f );
				const simd_float2 q01 =
					cookerUnpackNibblePair( t.latentPairs[( iy + 1u ) * 4u + ix], 1.0f / 7.0f );
				const simd_float2 q11 =
					cookerUnpackNibblePair( t.latentPairs[( iy + 1u ) * 4u + ix + 1u], 1.0f / 7.0f );
				const simd_float2 row0 = q00 * ( 1.0f - fx ) + q10 * fx;
				const simd_float2 row1 = q01 * ( 1.0f - fx ) + q11 * fx;
				const simd_float2 z = row0 * ( 1.0f - fy ) + row1 * fy;
				color = simd_clamp( mu + e0 * ( s0 * z.x ) + e1 * ( s1 * z.y ),
									simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f },
									simd_float4{ 1.0f, 1.0f, 1.0f, 1.0f } );
			} else {
				NtcLatentTile64 t{};
				std::memcpy( &t, ntcBytes.data() + tileIdx * sizeof( NtcLatentTile64 ), sizeof( t ) );
				const simd_float4 mu =
					simd_float4{ float( t.meanRgba[0] ), float( t.meanRgba[1] ), float( t.meanRgba[2] ),
								 float( t.meanRgba[3] ) } *
					( 1.0f / 255.0f );
				simd_float4 e0 = simd_float4{ float( t.dir0[0] ), float( t.dir0[1] ), float( t.dir0[2] ),
											  float( t.dir0[3] ) } *
								 ( 1.0f / 127.0f );
				simd_float4 e1 = simd_float4{ float( t.dir1[0] ), float( t.dir1[1] ), float( t.dir1[2] ),
											  float( t.dir1[3] ) } *
								 ( 1.0f / 127.0f );
				const float l0 = simd_length( e0 );
				e0 = ( l0 > 1e-5f ) ? ( e0 / l0 ) : simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f };
				const float l1 = simd_length( e1 );
				e1 = ( l1 > 1e-5f ) ? ( e1 / l1 ) : simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f };
				const float s0 = cookerHalfBitsToFloat( t.scale0Half );
				const float s1 = cookerHalfBitsToFloat( t.scale1Half );

				auto loadFine = [&]( uint32_t gx, uint32_t gy ) noexcept -> float {
					const uint32_t idx = gy * 8u + gx;
					const simd_float2 pair = cookerUnpackNibblePair( t.latentFine[idx >> 1u], 1.0f / 7.0f );
					return ( ( idx & 1u ) == 0u ) ? pair.x : pair.y;
				};
				const float fu0 = static_cast<float>( lx ) * ( 7.0f / 15.0f );
				const float fv0 = static_cast<float>( ly ) * ( 7.0f / 15.0f );
				const uint32_t ix0 = std::min<uint32_t>( static_cast<uint32_t>( std::floor( fu0 ) ), 6u );
				const uint32_t iy0 = std::min<uint32_t>( static_cast<uint32_t>( std::floor( fv0 ) ), 6u );
				const float fx0 = fu0 - static_cast<float>( ix0 );
				const float fy0 = fv0 - static_cast<float>( iy0 );
				const float z0 = ( loadFine( ix0, iy0 ) * ( 1.0f - fx0 ) + loadFine( ix0 + 1u, iy0 ) * fx0 ) *
									 ( 1.0f - fy0 ) +
								 ( loadFine( ix0, iy0 + 1u ) * ( 1.0f - fx0 ) +
								   loadFine( ix0 + 1u, iy0 + 1u ) * fx0 ) *
									 fy0;

				const float fu1 = static_cast<float>( lx ) * ( 3.0f / 15.0f );
				const float fv1 = static_cast<float>( ly ) * ( 3.0f / 15.0f );
				const uint32_t ix1 = std::min<uint32_t>( static_cast<uint32_t>( std::floor( fu1 ) ), 2u );
				const uint32_t iy1 = std::min<uint32_t>( static_cast<uint32_t>( std::floor( fv1 ) ), 2u );
				const float fx1 = fu1 - static_cast<float>( ix1 );
				const float fy1 = fv1 - static_cast<float>( iy1 );
				const float c00 = static_cast<float>( t.latentCoarse[iy1 * 4u + ix1] ) * ( 1.0f / 127.0f );
				const float c10 = static_cast<float>( t.latentCoarse[iy1 * 4u + ix1 + 1u] ) * ( 1.0f / 127.0f );
				const float c01 =
					static_cast<float>( t.latentCoarse[( iy1 + 1u ) * 4u + ix1] ) * ( 1.0f / 127.0f );
				const float c11 =
					static_cast<float>( t.latentCoarse[( iy1 + 1u ) * 4u + ix1 + 1u] ) * ( 1.0f / 127.0f );
				const float z1 = ( c00 * ( 1.0f - fx1 ) + c10 * fx1 ) * ( 1.0f - fy1 ) +
								 ( c01 * ( 1.0f - fx1 ) + c11 * fx1 ) * fy1;
				color = simd_clamp( mu + e0 * ( s0 * z0 ) + e1 * ( s1 * z1 ),
									simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f },
									simd_float4{ 1.0f, 1.0f, 1.0f, 1.0f } );
			}
			const size_t dstOff = ( static_cast<size_t>( y ) * width + x ) * 4u;
			out[dstOff + 0u] = static_cast<uint8_t>( std::lrintf( color.x * 255.0f ) );
			out[dstOff + 1u] = static_cast<uint8_t>( std::lrintf( color.y * 255.0f ) );
			out[dstOff + 2u] = static_cast<uint8_t>( std::lrintf( color.z * 255.0f ) );
			out[dstOff + 3u] = static_cast<uint8_t>( std::lrintf( color.w * 255.0f ) );
		}
	}
	return fx::Result<std::vector<uint8_t>, NativeCookError>::success( std::move( out ) );
}

// ============================================================================
// Zero-Copy ORCK v2 Streaming Chunk Packer & Unpacker (Apple LZFSE / LZ4)
// Backward-compatible with ORCK v1 magic/prefix!
// ============================================================================
[[nodiscard]] inline fx::Result<uint32_t, NativeCookError>
inspectOrckBundleVersion( std::span<const uint8_t> bytes ) noexcept {
	if ( bytes.size() < 16u ) {
		return fx::Result<uint32_t, NativeCookError>::failure( NativeCookError::TruncatedBundle );
	}
	uint32_t magic = 0u;
	uint32_t version = 0u;
	std::memcpy( &magic, bytes.data(), sizeof( magic ) );
	std::memcpy( &version, bytes.data() + 4u, sizeof( version ) );
	if ( magic != kOrckV2Magic ) {
		return fx::Result<uint32_t, NativeCookError>::failure( NativeCookError::BadMagic );
	}
	if ( version != kOrckV1Version && version != kOrckV2Version ) {
		return fx::Result<uint32_t, NativeCookError>::failure( NativeCookError::UnsupportedVersion );
	}
	return fx::Result<uint32_t, NativeCookError>::success( version );
}

[[nodiscard]] inline fx::Result<std::vector<uint8_t>, NativeCookError>
packOrckV2StreamBundle( const Uuid& bundleUuid, std::span<const StreamChunkInput> chunks,
						const NativeGpuAssetCookerConfig& cfg, ChunkCompressionCodec overrideCodec,
						CookedTextureCodec texCodec = kCodecAstc4x4Ldr, uint32_t meshletV2Count = 0u,
						uint32_t quantizedVertexCount = 0u, uint32_t dagNodeCount = 0u,
						std::span<const uint8_t> v1CompatBytes = {} ) {
	if ( !cfg.enabled ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::Disabled );
	}
	const uint64_t budgetBytes = uint64_t( cfg.memoryBudgetMib ) * 1024ull * 1024ull;
	if ( chunks.size() > UINT32_MAX || v1CompatBytes.size() > UINT32_MAX ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::LimitExceeded );
	}
	if ( uint64_t( v1CompatBytes.size() ) > budgetBytes ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MemoryBudgetExceeded );
	}
	const uint64_t align = std::max<uint64_t>( cfg.sectionAlignmentBytes, 16u );
	uint64_t chunkTableOffset = 0u;
	if ( !detail::checkedAlignUpU64( sizeof( OrckV2BundleHeader ), align, chunkTableOffset ) ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::LimitExceeded );
	}
	if ( chunks.size() > UINT64_MAX / sizeof( CookedStreamChunkHeader ) ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::LimitExceeded );
	}
	const uint64_t chunkTableBytes = uint64_t( chunks.size() ) * sizeof( CookedStreamChunkHeader );
	uint64_t tableEnd = 0u;
	uint64_t payloadOffset = 0u;
	if ( !detail::checkedAddU64( chunkTableOffset, chunkTableBytes, tableEnd ) ||
		 !detail::checkedAlignUpU64( tableEnd, align, payloadOffset ) ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::LimitExceeded );
	}
	if ( payloadOffset > budgetBytes ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MemoryBudgetExceeded );
	}

	std::vector<CookedStreamChunkHeader> chunkHeaders( chunks.size() );
	std::vector<std::vector<uint8_t>> encodedPayloads( chunks.size() );

	for ( size_t i = 0u; i < chunks.size(); ++i ) {
		const auto& src = chunks[i];
		if ( src.payload.size() > UINT32_MAX ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::LimitExceeded );
		}
		if ( uint64_t( src.payload.size() ) > budgetBytes ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
				NativeCookError::MemoryBudgetExceeded );
		}
		CookedStreamChunkHeader ch{};
		ch.chunkMagic = kCookedStreamChunkMagic;
		ch.codec = static_cast<uint32_t>( overrideCodec );
		ch.uncompressedBytes = static_cast<uint32_t>( src.payload.size() );
		ch.crc32 = engine::core::fastCrc32( src.payload );
		ch.mipOrLodLevel = src.mipOrLodLevel;
		ch.flags = static_cast<uint16_t>( src.flags | kChunkFlagMtlIoReady );
		const auto sha = engine::persistence::frontier::Sha256::hash( src.payload );
		std::memcpy( ch.contentSha256Prefix, sha.data(), sizeof( ch.contentSha256Prefix ) );

		if ( overrideCodec == kChunkUncompressed || src.payload.empty() ) {
			ch.codec = static_cast<uint32_t>( kChunkUncompressed );
			encodedPayloads[i].assign( src.payload.begin(), src.payload.end() );
			ch.compressedBytes = static_cast<uint32_t>( encodedPayloads[i].size() );
		} else {
#if defined( __APPLE__ )
			const compression_algorithm algo =
				( overrideCodec == kChunkLz4 ) ? COMPRESSION_LZ4 : COMPRESSION_LZFSE;
			const size_t scratchBytes = compression_encode_scratch_buffer_size( algo );
			void* scratch = scratchBytes ? detail::cookerCompressionScratch( scratchBytes ).data() : nullptr;
			const uint64_t extraCap = std::max<uint64_t>( uint64_t( src.payload.size() ) / 4u, 4096u );
			uint64_t cap64 = 0u;
			if ( !detail::checkedAddU64( uint64_t( src.payload.size() ), extraCap, cap64 ) ||
				 cap64 > static_cast<uint64_t>( SIZE_MAX ) ) {
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
					NativeCookError::LimitExceeded );
			}
			const size_t cap = static_cast<size_t>( cap64 );
			encodedPayloads[i].resize( cap );
			const size_t got = compression_encode_buffer( encodedPayloads[i].data(), cap, src.payload.data(),
														  src.payload.size(), scratch, algo );
			if ( got == 0u ) {
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
					NativeCookError::CompressionFailed );
			}
			if ( got > UINT32_MAX ) {
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
					NativeCookError::LimitExceeded );
			}
			encodedPayloads[i].resize( got );
			ch.compressedBytes = static_cast<uint32_t>( got );
#else
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
				NativeCookError::CompressionFailed );
#endif
		}
		chunkHeaders[i] = ch;
	}

	uint64_t cursor = payloadOffset;
	for ( size_t i = 0u; i < chunkHeaders.size(); ++i ) {
		if ( !detail::checkedAlignUpU64( cursor, align, cursor ) ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::LimitExceeded );
		}
		chunkHeaders[i].fileOffset = cursor;
		if ( !detail::checkedAddU64( cursor, uint64_t( chunkHeaders[i].compressedBytes ), cursor ) ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::LimitExceeded );
		}
		if ( cursor > budgetBytes ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
				NativeCookError::MemoryBudgetExceeded );
		}
	}

	uint32_t v1Offset = 0u;
	if ( !v1CompatBytes.empty() ) {
		if ( !detail::checkedAlignUpU64( cursor, align, cursor ) ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::LimitExceeded );
		}
		if ( cursor > UINT32_MAX ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::LimitExceeded );
		}
		v1Offset = static_cast<uint32_t>( cursor );
		if ( !detail::checkedAddU64( cursor, uint64_t( v1CompatBytes.size() ), cursor ) ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::LimitExceeded );
		}
	}
	if ( !detail::checkedAlignUpU64( cursor, align, cursor ) || cursor > static_cast<uint64_t>( SIZE_MAX ) ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::LimitExceeded );
	}
	if ( cursor > budgetBytes ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MemoryBudgetExceeded );
	}

	OrckV2BundleHeader hdr{};
	hdr.magic = kOrckV2Magic;
	hdr.version = kOrckV2Version;
	hdr.schemaVersion = kOrckV2SchemaVersion;
	hdr.flags = kOrraCookFlagLittleEndianArm64 | ( v1CompatBytes.empty() ? 0u : ( 1u << 1u ) );
	hdr.totalBytes = cursor;
	std::memcpy( hdr.bundleUuid, bundleUuid.bytes.data(), sizeof( hdr.bundleUuid ) );
	hdr.chunkCount = static_cast<uint32_t>( chunkHeaders.size() );
	hdr.meshletV2Count = meshletV2Count;
	hdr.quantizedVertexCount = quantizedVertexCount;
	hdr.dagNodeCount = dagNodeCount;
	hdr.textureCodec = static_cast<uint32_t>( texCodec );
	hdr.chunkCompressionCodec = static_cast<uint32_t>( overrideCodec );
	hdr.chunkTableOffset = chunkTableOffset;
	hdr.payloadOffset = payloadOffset;
	hdr.v1CompatOffset = v1Offset;
	hdr.v1CompatBytes = static_cast<uint32_t>( v1CompatBytes.size() );
	const std::span<const uint8_t> chunkTableSpan(
		reinterpret_cast<const uint8_t*>( chunkHeaders.data() ),
		chunkHeaders.size() * sizeof( CookedStreamChunkHeader ) );
	hdr.headerCrc32 = detail::computeOrckV2HeaderCrc( hdr, chunkTableSpan );

	std::vector<uint8_t> out( static_cast<size_t>( cursor ), 0u );
	std::memcpy( out.data(), &hdr, sizeof( hdr ) );
	if ( !chunkHeaders.empty() ) {
		std::memcpy( out.data() + chunkTableOffset, chunkHeaders.data(),
					 chunkHeaders.size() * sizeof( CookedStreamChunkHeader ) );
	}
	for ( size_t i = 0u; i < chunkHeaders.size(); ++i ) {
		if ( !encodedPayloads[i].empty() ) {
			std::memcpy( out.data() + chunkHeaders[i].fileOffset, encodedPayloads[i].data(),
						 encodedPayloads[i].size() );
		}
	}
	if ( !v1CompatBytes.empty() ) {
		std::memcpy( out.data() + v1Offset, v1CompatBytes.data(), v1CompatBytes.size() );
	}
	return fx::Result<std::vector<uint8_t>, NativeCookError>::success( std::move( out ) );
}

class OrckV2StreamBundleView {
	const uint8_t* base_ = nullptr;
	size_t totalBytes_ = 0u;
	OrckV2BundleHeader hdr_{};

public:
	OrckV2StreamBundleView() = default;

	[[nodiscard]] static fx::Result<OrckV2StreamBundleView, NativeCookError>
	open( std::span<const uint8_t> bytes, const NativeGpuAssetCookerConfig& cfg ) noexcept {
		if ( bytes.size() < sizeof( OrckV2BundleHeader ) ) {
			return fx::Result<OrckV2StreamBundleView, NativeCookError>::failure(
				NativeCookError::TruncatedBundle );
		}
		OrckV2BundleHeader h{};
		std::memcpy( &h, bytes.data(), sizeof( h ) );
		if ( h.magic != kOrckV2Magic ) {
			return fx::Result<OrckV2StreamBundleView, NativeCookError>::failure( NativeCookError::BadMagic );
		}
		if ( h.version != kOrckV2Version || h.schemaVersion != kOrckV2SchemaVersion ) {
			return fx::Result<OrckV2StreamBundleView, NativeCookError>::failure(
				NativeCookError::UnsupportedVersion );
		}
		if ( h.totalBytes != bytes.size() ) {
			return fx::Result<OrckV2StreamBundleView, NativeCookError>::failure( NativeCookError::SizeMismatch );
		}
		if ( h.chunkCount > ( bytes.size() / sizeof( CookedStreamChunkHeader ) ) ) {
			return fx::Result<OrckV2StreamBundleView, NativeCookError>::failure(
				NativeCookError::TruncatedBundle );
		}
		const uint64_t tableBytes = uint64_t( h.chunkCount ) * sizeof( CookedStreamChunkHeader );
		if ( h.chunkTableOffset > bytes.size() || tableBytes > bytes.size() - h.chunkTableOffset ) {
			return fx::Result<OrckV2StreamBundleView, NativeCookError>::failure(
				NativeCookError::TruncatedBundle );
		}
		if ( cfg.verifyChecksumOnUnpack ) {
			const std::span<const uint8_t> chunkTableSpan( bytes.data() + h.chunkTableOffset,
														   static_cast<size_t>( tableBytes ) );
			if ( detail::computeOrckV2HeaderCrc( h, chunkTableSpan ) != h.headerCrc32 ) {
				return fx::Result<OrckV2StreamBundleView, NativeCookError>::failure(
					NativeCookError::CorruptHeaderCrc );
			}
		}
		if ( h.v1CompatBytes > 0u &&
			 ( h.v1CompatOffset > bytes.size() || h.v1CompatBytes > bytes.size() - h.v1CompatOffset ) ) {
			return fx::Result<OrckV2StreamBundleView, NativeCookError>::failure(
				NativeCookError::TruncatedBundle );
		}
		for ( uint32_t i = 0u; i < h.chunkCount; ++i ) {
			CookedStreamChunkHeader ch{};
			std::memcpy( &ch, bytes.data() + h.chunkTableOffset + i * sizeof( CookedStreamChunkHeader ),
						 sizeof( ch ) );
			if ( ch.chunkMagic != kCookedStreamChunkMagic ) {
				return fx::Result<OrckV2StreamBundleView, NativeCookError>::failure(
					NativeCookError::CorruptChunkMagic );
			}
			if ( ch.fileOffset > bytes.size() || ch.compressedBytes > bytes.size() - ch.fileOffset ) {
				return fx::Result<OrckV2StreamBundleView, NativeCookError>::failure(
					NativeCookError::ChunkOutOfBounds );
			}
		}

		OrckV2StreamBundleView view{};
		view.base_ = bytes.data();
		view.totalBytes_ = bytes.size();
		view.hdr_ = h;
		return fx::Result<OrckV2StreamBundleView, NativeCookError>::success( view );
	}

	[[nodiscard]] const OrckV2BundleHeader& header() const noexcept { return hdr_; }
	[[nodiscard]] size_t totalBytes() const noexcept { return totalBytes_; }
	[[nodiscard]] uint32_t chunkCount() const noexcept { return hdr_.chunkCount; }

	[[nodiscard]] CookedStreamChunkHeader chunkHeader( uint32_t index ) const noexcept {
		CookedStreamChunkHeader ch{};
		if ( !base_ || index >= hdr_.chunkCount ) {
			return ch;
		}
		std::memcpy( &ch, base_ + hdr_.chunkTableOffset + index * sizeof( CookedStreamChunkHeader ),
					 sizeof( ch ) );
		return ch;
	}

	[[nodiscard]] std::span<const uint8_t> embeddedV1CompatBytes() const noexcept {
		if ( !base_ || hdr_.v1CompatBytes == 0u ) {
			return {};
		}
		return { base_ + hdr_.v1CompatOffset, hdr_.v1CompatBytes };
	}

	[[nodiscard]] fx::Result<std::vector<uint8_t>, NativeCookError>
	unpackChunk( uint32_t index, const NativeGpuAssetCookerConfig& cfg ) const {
		if ( !base_ || index >= hdr_.chunkCount ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
				NativeCookError::ChunkOutOfBounds );
		}
		const CookedStreamChunkHeader ch = chunkHeader( index );
		if ( ch.chunkMagic != kCookedStreamChunkMagic ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
				NativeCookError::CorruptChunkMagic );
		}
		const uint64_t memoryBudgetBytes = uint64_t( cfg.memoryBudgetMib ) * 1024ull * 1024ull;
		if ( uint64_t( ch.uncompressedBytes ) > memoryBudgetBytes ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
				NativeCookError::MemoryBudgetExceeded );
		}
		const uint8_t* srcPtr = base_ + ch.fileOffset;
		std::vector<uint8_t> decoded;

		if ( ch.uncompressedBytes == 0u ) {
			if ( ch.compressedBytes != 0u ) {
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
					NativeCookError::SizeMismatch );
			}
		} else {
			if ( ch.codec == static_cast<uint32_t>( kChunkUncompressed ) ) {
				if ( ch.compressedBytes != ch.uncompressedBytes ) {
					return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
						NativeCookError::SizeMismatch );
				}
				decoded.resize( ch.uncompressedBytes );
				std::memcpy( decoded.data(), srcPtr, ch.uncompressedBytes );
			} else if ( ch.codec == static_cast<uint32_t>( kChunkLz4 ) ||
						ch.codec == static_cast<uint32_t>( kChunkLzfse ) ) {
#if defined( __APPLE__ )
				if ( ch.compressedBytes == 0u ) {
					return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
						NativeCookError::DecompressionFailed );
				}
				const compression_algorithm algo =
					( ch.codec == static_cast<uint32_t>( kChunkLz4 ) ) ? COMPRESSION_LZ4 : COMPRESSION_LZFSE;
				const size_t scratchBytes = compression_decode_scratch_buffer_size( algo );
				void* scratch = scratchBytes ? detail::cookerCompressionScratch( scratchBytes ).data() : nullptr;
				// +1 sentinel byte distinguishes exact-size output from truncated buffer-full decode
				// even when verify_checksum_on_unpack == false.
				const size_t expectedLen = static_cast<size_t>( ch.uncompressedBytes );
				decoded.resize( expectedLen + 1u );
				const size_t got = compression_decode_buffer( decoded.data(), decoded.size(), srcPtr,
															  ch.compressedBytes, scratch, algo );
				if ( got != expectedLen ) {
					return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
						NativeCookError::DecompressionFailed );
				}
				decoded.resize( expectedLen );
#else
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
					NativeCookError::DecompressionFailed );
#endif
			} else {
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
					NativeCookError::UnsupportedVersion );
			}
		}

		if ( cfg.verifyChecksumOnUnpack ) {
			const uint32_t actualCrc = engine::core::fastCrc32( decoded );
			if ( actualCrc != ch.crc32 ) {
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
					NativeCookError::CorruptChunkChecksum );
			}
			const auto actualSha = engine::persistence::frontier::Sha256::hash( decoded );
			if ( std::memcmp( actualSha.data(), ch.contentSha256Prefix, sizeof( ch.contentSha256Prefix ) ) !=
				 0 ) {
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
					NativeCookError::CorruptChunkHash );
			}
		}
		return fx::Result<std::vector<uint8_t>, NativeCookError>::success( std::move( decoded ) );
	}
};

[[nodiscard]] inline fx::Result<std::vector<uint8_t>, NativeCookError>
unpackOrckV2Chunk( std::span<const uint8_t> bundleBytes, uint32_t chunkIndex,
				   const NativeGpuAssetCookerConfig& cfg ) {
	auto viewRes = OrckV2StreamBundleView::open( bundleBytes, cfg );
	if ( !viewRes ) {
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( viewRes.error() );
	}
	return viewRes.value().unpackChunk( chunkIndex, cfg );
}

// ============================================================================
// Metal 3.1 GPU Accelerator + Live MTLIOCommandQueue Hardware Readback
// ============================================================================
#ifdef __OBJC__
class NativeGpuAssetCookerMetal {
	id<MTLDevice> device_ = nil;
	id<MTLCommandQueue> cmdQueue_ = nil;
	id<MTLLibrary> library_ = nil;
	id<MTLComputePipelineState> psoKaiser_ = nil;
	id<MTLComputePipelineState> psoAstc_ = nil;
	id<MTLComputePipelineState> psoBc7_ = nil;
	id<MTLComputePipelineState> psoNtcEnc_ = nil;
	id<MTLComputePipelineState> psoNtcDec_ = nil;
	id<MTLComputePipelineState> psoHwSample_ = nil;
	id<MTLIOCommandQueue> ioQueue_ = nil;
	std::string lastError_{};

	static std::string readFileString( const std::string& path ) {
		std::ifstream ifs( path );
		if ( !ifs ) {
			return {};
		}
		return std::string{ std::istreambuf_iterator<char>( ifs ), std::istreambuf_iterator<char>() };
	}

	static std::string stripPragmaOnce( std::string s ) {
		const std::string tag = "#pragma once";
		size_t pos = s.find( tag );
		while ( pos != std::string::npos ) {
			const size_t eol = s.find( '\n', pos );
			s.erase( pos, ( eol == std::string::npos ) ? ( s.size() - pos ) : ( eol - pos + 1u ) );
			pos = s.find( tag );
		}
		return s;
	}

	bool buildPso( NSString* fnName, __strong id<MTLComputePipelineState>& outPso ) {
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			lastError_ = std::string( "Missing Metal kernel function: " ) + fnName.UTF8String;
			return false;
		}
		NSError* err = nil;
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			lastError_ = std::string( "Pipeline compile failed for " ) + fnName.UTF8String + ": " +
						 ( err ? err.localizedDescription.UTF8String : "unknown" );
			return false;
		}
		return true;
	}

public:
	NativeGpuAssetCookerMetal() = default;

	[[nodiscard]] const std::string& lastError() const noexcept { return lastError_; }
	[[nodiscard]] bool isReady() const noexcept {
		return device_ != nil && cmdQueue_ != nil && psoKaiser_ != nil && psoAstc_ != nil &&
			   psoBc7_ != nil && psoNtcEnc_ != nil && psoNtcDec_ != nil && psoHwSample_ != nil;
	}

	[[nodiscard]] fx::Result<fx::Unit, NativeCookError>
	initializeFromFiles( id<MTLDevice> gpu, const std::string& headerPath, const std::string& metalPath ) {
		if ( gpu == nil ) {
			lastError_ = "MTLDevice is nil";
			return fx::Result<fx::Unit, NativeCookError>::failure( NativeCookError::MetalUnavailable );
		}
		const std::string headerSrc = stripPragmaOnce( readFileString( headerPath ) );
		std::string metalSrc = stripPragmaOnce( readFileString( metalPath ) );
		if ( headerSrc.empty() || metalSrc.empty() ) {
			lastError_ = "Failed to read cooker Metal shader/header files";
			return fx::Result<fx::Unit, NativeCookError>::failure( NativeCookError::IoError );
		}
		const std::string incA = "#include \"Engine/Cooker/NativeGpuAssetCooker.h\"";
		const std::string incB = "#include \"NativeGpuAssetCooker.h\"";
		size_t pos = metalSrc.find( incA );
		if ( pos != std::string::npos ) {
			metalSrc.replace( pos, incA.size(), headerSrc );
		} else if ( ( pos = metalSrc.find( incB ) ) != std::string::npos ) {
			metalSrc.replace( pos, incB.size(), headerSrc );
		} else {
			metalSrc = headerSrc + "\n" + metalSrc;
		}
		return initializeFromSource( gpu, metalSrc );
	}

	[[nodiscard]] fx::Result<fx::Unit, NativeCookError>
	initializeFromSource( id<MTLDevice> gpu, const std::string& combinedMetalSource ) {
		device_ = nil;
		cmdQueue_ = nil;
		library_ = nil;
		psoKaiser_ = nil;
		psoAstc_ = nil;
		psoBc7_ = nil;
		psoNtcEnc_ = nil;
		psoNtcDec_ = nil;
		psoHwSample_ = nil;
		ioQueue_ = nil;
		lastError_.clear();
		if ( gpu == nil ) {
			lastError_ = "MTLDevice is nil";
			return fx::Result<fx::Unit, NativeCookError>::failure( NativeCookError::MetalUnavailable );
		}
		device_ = gpu;
		cmdQueue_ = [device_ newCommandQueue];
		if ( cmdQueue_ == nil ) {
			lastError_ = "Failed to create MTLCommandQueue";
			return fx::Result<fx::Unit, NativeCookError>::failure( NativeCookError::MetalUnavailable );
		}

		MTLCompileOptions* opts = [MTLCompileOptions new];
		if ( @available( macOS 14.0, * ) ) {
			opts.languageVersion = MTLLanguageVersion3_1;
		}
		if ( @available( macOS 15.0, * ) ) {
			opts.mathMode = MTLMathModeSafe;
			opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
		}
		NSError* err = nil;
		library_ = [device_ newLibraryWithSource:[NSString stringWithUTF8String:combinedMetalSource.c_str()]
										 options:opts
										   error:&err];
		if ( library_ == nil ) {
			lastError_ = std::string( "Metal 3.1 shader compilation failed: " ) +
						 ( err ? err.localizedDescription.UTF8String : "unknown" );
			return fx::Result<fx::Unit, NativeCookError>::failure( NativeCookError::ShaderCompileFailed );
		}

		if ( !buildPso( @"cookKaiserMipDownsample", psoKaiser_ ) ||
			 !buildPso( @"cookEncodeAstcLdrBlocks", psoAstc_ ) ||
			 !buildPso( @"cookEncodeBc7Mode6Blocks", psoBc7_ ) ||
			 !buildPso( @"cookEncodeNtcLatentBlocks", psoNtcEnc_ ) ||
			 !buildPso( @"cookDecodeNtcLatentBlocks", psoNtcDec_ ) ||
			 !buildPso( @"cookSampleHardwareTextureToRgba8", psoHwSample_ ) ) {
			return fx::Result<fx::Unit, NativeCookError>::failure( NativeCookError::PipelineCreateFailed );
		}

		if ( @available( macOS 13.0, * ) ) {
			MTLIOCommandQueueDescriptor* ioDesc = [MTLIOCommandQueueDescriptor new];
			ioDesc.type = MTLIOCommandQueueTypeConcurrent;
			ioDesc.priority = MTLIOPriorityHigh;
			ioDesc.maxCommandBufferCount = 32;
			ioQueue_ = [device_ newIOCommandQueueWithDescriptor:ioDesc error:&err];
			if ( ioQueue_ == nil ) {
				lastError_ = std::string( "MTLIOCommandQueue creation failed: " ) +
							 ( err ? err.localizedDescription.UTF8String : "unknown" );
				return fx::Result<fx::Unit, NativeCookError>::failure( NativeCookError::MetalIoFailed );
			}
		}

		return fx::Result<fx::Unit, NativeCookError>::success( fx::Unit{} );
	}

	[[nodiscard]] fx::Result<std::vector<CookedMipLevelData>, NativeCookError>
	generateKaiserMipchainGpu( std::span<const uint8_t> baseRgba, uint32_t width, uint32_t height,
							   const NativeGpuAssetCookerConfig& cfg, bool isSrgb = false ) {
		if ( !cfg.enabled ) {
			return fx::Result<std::vector<CookedMipLevelData>, NativeCookError>::failure(
				NativeCookError::Disabled );
		}
		if ( !isReady() ) {
			return fx::Result<std::vector<CookedMipLevelData>, NativeCookError>::failure(
				NativeCookError::MetalUnavailable );
		}
		const size_t baseBytes = static_cast<size_t>( width ) * static_cast<size_t>( height ) * 4u;
		if ( width == 0u || height == 0u || baseRgba.size() != baseBytes ) {
			return fx::Result<std::vector<CookedMipLevelData>, NativeCookError>::failure(
				NativeCookError::InvalidInput );
		}

		std::vector<CookedMipLevelData> mips;
		CookedMipLevelData m0{};
		m0.width = width;
		m0.height = height;
		m0.blocksX = width;
		m0.blocksY = height;
		m0.bytesPerRow = width * 4u;
		m0.codec = kCodecRgba8Unorm;
		m0.bytes.assign( baseRgba.begin(), baseRgba.end() );
		mips.push_back( std::move( m0 ) );

		uint32_t curW = width;
		uint32_t curH = height;
		uint32_t level = 1u;
		while ( curW > 1u || curH > 1u ) {
			const uint32_t nextW = std::max<uint32_t>( 1u, curW >> 1u );
			const uint32_t nextH = std::max<uint32_t>( 1u, curH >> 1u );
			const auto& srcBytes = mips.back().bytes;
			const size_t dstBytes = static_cast<size_t>( nextW ) * static_cast<size_t>( nextH ) * 4u;

			id<MTLBuffer> srcBuf = [device_ newBufferWithBytes:srcBytes.data()
														length:srcBytes.size()
													   options:MTLResourceStorageModeShared];
			id<MTLBuffer> dstBuf = [device_ newBufferWithLength:dstBytes options:MTLResourceStorageModeShared];
			if ( srcBuf == nil || dstBuf == nil ) {
				return fx::Result<std::vector<CookedMipLevelData>, NativeCookError>::failure(
					NativeCookError::GpuDispatchFailed );
			}

			CookerUniformsGpu u{};
			u.srcWidth = curW;
			u.srcHeight = curH;
			u.dstWidth = nextW;
			u.dstHeight = nextH;
			u.codec = static_cast<uint32_t>( kCodecRgba8Unorm );
			u.mipLevel = level;
			u.kaiserAlpha = cfg.kaiserAlpha;
			u.kaiserRadius = cfg.kaiserRadius;
			u.flags = isSrgb ? static_cast<uint32_t>( kCookerUniformFlagSrgb ) : 0u;

			id<MTLCommandBuffer> cmd = [cmdQueue_ commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			[enc setComputePipelineState:psoKaiser_];
			[enc setBuffer:srcBuf offset:0 atIndex:0];
			[enc setBuffer:dstBuf offset:0 atIndex:1];
			[enc setBytes:&u length:sizeof( u ) atIndex:2];
			[enc dispatchThreads:MTLSizeMake( nextW, nextH, 1u ) threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
			[enc endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			if ( cmd.status != MTLCommandBufferStatusCompleted ) {
				return fx::Result<std::vector<CookedMipLevelData>, NativeCookError>::failure(
					NativeCookError::GpuDispatchFailed );
			}

			CookedMipLevelData ml{};
			ml.width = nextW;
			ml.height = nextH;
			ml.blocksX = nextW;
			ml.blocksY = nextH;
			ml.bytesPerRow = nextW * 4u;
			ml.codec = kCodecRgba8Unorm;
			ml.bytes.resize( dstBytes );
			std::memcpy( ml.bytes.data(), dstBuf.contents, dstBytes );
			mips.push_back( std::move( ml ) );
			curW = nextW;
			curH = nextH;
			++level;
		}
		return fx::Result<std::vector<CookedMipLevelData>, NativeCookError>::success( std::move( mips ) );
	}

	[[nodiscard]] fx::Result<CookedMipLevelData, NativeCookError>
	encodeTextureGpu( std::span<const uint8_t> srcRgba, uint32_t width, uint32_t height,
					  CookedTextureCodec codec, const NativeGpuAssetCookerConfig& cfg,
					  CookerThroughputStats* outStats = nullptr, uint32_t ntcTileOverride = 0u ) {
		if ( !cfg.enabled ) {
			return fx::Result<CookedMipLevelData, NativeCookError>::failure( NativeCookError::Disabled );
		}
		if ( !isReady() ) {
			return fx::Result<CookedMipLevelData, NativeCookError>::failure( NativeCookError::MetalUnavailable );
		}
		const size_t rawBytes = static_cast<size_t>( width ) * static_cast<size_t>( height ) * 4u;
		if ( width == 0u || height == 0u || srcRgba.size() != rawBytes ) {
			return fx::Result<CookedMipLevelData, NativeCookError>::failure( NativeCookError::InvalidInput );
		}

		const auto t0 = std::chrono::steady_clock::now();

		if ( codec == kCodecRgba8Unorm ) {
			CookedMipLevelData out{};
			out.width = width;
			out.height = height;
			out.blocksX = width;
			out.blocksY = height;
			out.bytesPerRow = width * 4u;
			out.codec = codec;
			out.bytes.assign( srcRgba.begin(), srcRgba.end() );
			return fx::Result<CookedMipLevelData, NativeCookError>::success( std::move( out ) );
		}

		uint32_t bw = 4u;
		uint32_t bh = 4u;
		uint32_t bytesPerBlock = 16u;
		id<MTLComputePipelineState> pso = nil;
		uint32_t uFlags = 0u;

		switch ( codec ) {
			case kCodecAstc4x4Ldr:
				bw = bh = 4u;
				bytesPerBlock = 16u;
				pso = psoAstc_;
				break;
			case kCodecAstc6x6Ldr:
				bw = bh = 6u;
				bytesPerBlock = 16u;
				pso = psoAstc_;
				break;
			case kCodecAstc8x8Ldr:
				bw = bh = 8u;
				bytesPerBlock = 16u;
				pso = psoAstc_;
				break;
			case kCodecBc7Unorm:
				bw = bh = 4u;
				bytesPerBlock = 16u;
				pso = psoBc7_;
				break;
			case kCodecNtcLatent: {
				const uint32_t td = ( ntcTileOverride == 8u || ntcTileOverride == 16u ) ? ntcTileOverride
																						: cfg.ntcTileSize;
				bw = bh = td;
				bytesPerBlock = ( td == 16u ) ? kNtcTile64Bytes : kNtcTile32Bytes;
				pso = psoNtcEnc_;
				if ( td == 16u ) {
					uFlags |= static_cast<uint32_t>( kCookerUniformFlagNtcTile16 );
				}
				break;
			}
			default:
				return fx::Result<CookedMipLevelData, NativeCookError>::failure( NativeCookError::InvalidInput );
		}

		const uint32_t blocksX = ( width + bw - 1u ) / bw;
		const uint32_t blocksY = ( height + bh - 1u ) / bh;
		const size_t dstBytes = static_cast<size_t>( blocksX ) * static_cast<size_t>( blocksY ) * bytesPerBlock;

		id<MTLBuffer> srcBuf = [device_ newBufferWithBytes:srcRgba.data()
													length:srcRgba.size()
												   options:MTLResourceStorageModeShared];
		id<MTLBuffer> dstBuf = [device_ newBufferWithLength:dstBytes options:MTLResourceStorageModeShared];
		if ( srcBuf == nil || dstBuf == nil ) {
			return fx::Result<CookedMipLevelData, NativeCookError>::failure( NativeCookError::GpuDispatchFailed );
		}

		CookerUniformsGpu u{};
		u.srcWidth = width;
		u.srcHeight = height;
		u.dstWidth = width;
		u.dstHeight = height;
		u.blockW = bw;
		u.blockH = bh;
		u.blocksX = blocksX;
		u.blocksY = blocksY;
		u.codec = static_cast<uint32_t>( codec );
		u.kaiserAlpha = cfg.kaiserAlpha;
		u.kaiserRadius = cfg.kaiserRadius;
		u.ntcChannels = cfg.ntcLatentChannels;
		u.ntcQuantBits = cfg.ntcQuantBits;
		u.flags = uFlags;
		u.qualityIterations = cfg.textureQualityIterations;

		id<MTLCommandBuffer> cmd = [cmdQueue_ commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBuffer:srcBuf offset:0 atIndex:0];
		[enc setBuffer:dstBuf offset:0 atIndex:1];
		[enc setBytes:&u length:sizeof( u ) atIndex:2];
		[enc dispatchThreads:MTLSizeMake( blocksX, blocksY, 1u ) threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			return fx::Result<CookedMipLevelData, NativeCookError>::failure( NativeCookError::GpuDispatchFailed );
		}

		CookedMipLevelData out{};
		out.width = width;
		out.height = height;
		out.blocksX = blocksX;
		out.blocksY = blocksY;
		out.bytesPerRow = blocksX * bytesPerBlock;
		out.codec = codec;
		out.bytes.resize( dstBytes );
		std::memcpy( out.bytes.data(), dstBuf.contents, dstBytes );

		const auto t1 = std::chrono::steady_clock::now();
		if ( outStats != nullptr ) {
			outStats->rawTextureBytes = rawBytes;
			outStats->cookedTextureBytes = dstBytes;
			outStats->textureRatio =
				( dstBytes > 0u ) ? static_cast<float>( double( rawBytes ) / double( dstBytes ) ) : 0.0f;
			outStats->cookTimeMs = std::chrono::duration<float, std::milli>( t1 - t0 ).count();
		}
		return fx::Result<CookedMipLevelData, NativeCookError>::success( std::move( out ) );
	}

	[[nodiscard]] fx::Result<std::vector<uint8_t>, NativeCookError>
	decodeNtcGpu( std::span<const uint8_t> ntcBytes, uint32_t width, uint32_t height, uint32_t tileDim ) {
		if ( !isReady() ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MetalUnavailable );
		}
		if ( width == 0u || height == 0u || ( tileDim != 8u && tileDim != 16u ) ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::InvalidInput );
		}
		if ( uint64_t( width ) > ( static_cast<uint64_t>( SIZE_MAX ) / 4u ) / uint64_t( height ) ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::LimitExceeded );
		}
		const uint32_t blocksX = ( width + tileDim - 1u ) / tileDim;
		const uint32_t blocksY = ( height + tileDim - 1u ) / tileDim;
		const uint64_t tileBytes =
			( tileDim == 16u ) ? uint64_t( sizeof( NtcLatentTile64 ) ) : uint64_t( sizeof( NtcLatentTile32 ) );
		const uint64_t requiredBytes = uint64_t( blocksX ) * uint64_t( blocksY ) * tileBytes;
		if ( requiredBytes == 0u || uint64_t( ntcBytes.size() ) < requiredBytes ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::SizeMismatch );
		}
		const size_t dstBytes = static_cast<size_t>( width ) * static_cast<size_t>( height ) * 4u;

		id<MTLBuffer> srcBuf = [device_ newBufferWithBytes:ntcBytes.data()
													length:static_cast<NSUInteger>( requiredBytes )
												   options:MTLResourceStorageModeShared];
		id<MTLBuffer> dstBuf = [device_ newBufferWithLength:dstBytes options:MTLResourceStorageModeShared];
		if ( srcBuf == nil || dstBuf == nil ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::GpuDispatchFailed );
		}

		CookerUniformsGpu u{};
		u.srcWidth = width;
		u.srcHeight = height;
		u.blockW = tileDim;
		u.blockH = tileDim;
		u.blocksX = blocksX;
		u.blocksY = blocksY;
		u.codec = static_cast<uint32_t>( kCodecNtcLatent );
		u.flags = ( tileDim == 16u ) ? static_cast<uint32_t>( kCookerUniformFlagNtcTile16 ) : 0u;

		id<MTLCommandBuffer> cmd = [cmdQueue_ commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoNtcDec_];
		[enc setBuffer:srcBuf offset:0 atIndex:0];
		[enc setBuffer:dstBuf offset:0 atIndex:1];
		[enc setBytes:&u length:sizeof( u ) atIndex:2];
		[enc dispatchThreads:MTLSizeMake( width, height, 1u ) threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::GpuDispatchFailed );
		}

		std::vector<uint8_t> out( dstBytes );
		std::memcpy( out.data(), dstBuf.contents, dstBytes );
		return fx::Result<std::vector<uint8_t>, NativeCookError>::success( std::move( out ) );
	}

	[[nodiscard]] fx::Result<std::vector<uint8_t>, NativeCookError>
	hardwareDecodeBlockTextureGpu( const CookedMipLevelData& mip ) {
		if ( !isReady() ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MetalUnavailable );
		}
		if ( mip.width == 0u || mip.height == 0u ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::InvalidInput );
		}
		MTLPixelFormat fmt = MTLPixelFormatInvalid;
		uint32_t bw = 4u;
		uint32_t bh = 4u;
		switch ( mip.codec ) {
			case kCodecAstc4x4Ldr:
				fmt = MTLPixelFormatASTC_4x4_LDR;
				bw = bh = 4u;
				break;
			case kCodecAstc6x6Ldr:
				fmt = MTLPixelFormatASTC_6x6_LDR;
				bw = bh = 6u;
				break;
			case kCodecAstc8x8Ldr:
				fmt = MTLPixelFormatASTC_8x8_LDR;
				bw = bh = 8u;
				break;
			case kCodecBc7Unorm:
				fmt = MTLPixelFormatBC7_RGBAUnorm;
				bw = bh = 4u;
				break;
			default:
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::InvalidInput );
		}
		const uint32_t blocksX = ( mip.width + bw - 1u ) / bw;
		const uint32_t blocksY = ( mip.height + bh - 1u ) / bh;
		const uint64_t minRowBytes = uint64_t( blocksX ) * 16ull;
		if ( uint64_t( mip.bytesPerRow ) < minRowBytes ||
			 uint64_t( mip.bytes.size() ) < uint64_t( mip.bytesPerRow ) * uint64_t( blocksY ) ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::SizeMismatch );
		}
		if ( uint64_t( mip.width ) > ( static_cast<uint64_t>( SIZE_MAX ) / 4u ) / uint64_t( mip.height ) ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::LimitExceeded );
		}

		MTLTextureDescriptor* td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																					  width:mip.width
																					 height:mip.height
																				  mipmapped:NO];
		td.storageMode = MTLStorageModeShared;
		td.usage = MTLTextureUsageShaderRead;
		id<MTLTexture> tex = [device_ newTextureWithDescriptor:td];
		if ( tex == nil ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::GpuDispatchFailed );
		}
		[tex replaceRegion:MTLRegionMake2D( 0u, 0u, mip.width, mip.height )
			   mipmapLevel:0u
				 withBytes:mip.bytes.data()
			   bytesPerRow:mip.bytesPerRow];

		const size_t dstBytes = static_cast<size_t>( mip.width ) * static_cast<size_t>( mip.height ) * 4u;
		id<MTLBuffer> dstBuf = [device_ newBufferWithLength:dstBytes options:MTLResourceStorageModeShared];
		if ( dstBuf == nil ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::GpuDispatchFailed );
		}
		CookerUniformsGpu u{};
		u.srcWidth = mip.width;
		u.srcHeight = mip.height;

		id<MTLCommandBuffer> cmd = [cmdQueue_ commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoHwSample_];
		[enc setTexture:tex atIndex:0];
		[enc setBuffer:dstBuf offset:0 atIndex:0];
		[enc setBytes:&u length:sizeof( u ) atIndex:1];
		[enc dispatchThreads:MTLSizeMake( mip.width, mip.height, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::GpuDispatchFailed );
		}

		std::vector<uint8_t> out( dstBytes );
		std::memcpy( out.data(), dstBuf.contents, dstBytes );
		return fx::Result<std::vector<uint8_t>, NativeCookError>::success( std::move( out ) );
	}

	[[nodiscard]] fx::Result<std::vector<uint8_t>, NativeCookError>
	writeAndReadbackMtlIoStream( const std::string& filePath, std::span<const uint8_t> payload,
								 ChunkCompressionCodec codec, uint32_t chunkBlockBytes ) {
		if ( !isReady() || ioQueue_ == nil ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MetalIoFailed );
		}
		if ( filePath.empty() || payload.empty() ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::InvalidInput );
		}

		if ( @available( macOS 14.0, * ) ) {
			if ( codec == kChunkUncompressed ) {
				const int fd = ::open( filePath.c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0644 );
				if ( fd < 0 ) {
					return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::IoError );
				}
				size_t written = 0u;
				while ( written < payload.size() ) {
					const ssize_t n = ::write( fd, payload.data() + written, payload.size() - written );
					if ( n < 0 && errno == EINTR ) {
						continue;
					}
					if ( n <= 0 ) {
						::close( fd );
						return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
							NativeCookError::IoError );
					}
					written += static_cast<size_t>( n );
				}
				::close( fd );
			} else {
				const MTLIOCompressionMethod method =
					( codec == kChunkLz4 ) ? MTLIOCompressionMethodLZ4 : MTLIOCompressionMethodLZFSE;
				const size_t effChunk =
					std::max<size_t>( chunkBlockBytes, MTLIOCompressionContextDefaultChunkSize() );
				MTLIOCompressionContext ctx =
					MTLIOCreateCompressionContext( filePath.c_str(), method, effChunk );
				if ( ctx == nullptr ) {
					return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
						NativeCookError::MetalIoFailed );
				}
				MTLIOCompressionContextAppendData( ctx, payload.data(), payload.size() );
				const MTLIOCompressionStatus flushStatus = MTLIOFlushAndDestroyCompressionContext( ctx );
				if ( flushStatus != MTLIOCompressionStatusComplete ) {
					return fx::Result<std::vector<uint8_t>, NativeCookError>::failure(
						NativeCookError::CompressionFailed );
				}
			}

			NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:filePath.c_str()]];
			NSError* err = nil;
			id<MTLIOFileHandle> handle = nil;
			if ( codec == kChunkUncompressed ) {
				handle = [device_ newIOFileHandleWithURL:url error:&err];
			} else {
				const MTLIOCompressionMethod method =
					( codec == kChunkLz4 ) ? MTLIOCompressionMethodLZ4 : MTLIOCompressionMethodLZFSE;
				handle = [device_ newIOFileHandleWithURL:url compressionMethod:method error:&err];
			}
			if ( handle == nil ) {
				lastError_ = std::string( "newIOFileHandleWithURL failed: " ) +
							 ( err ? err.localizedDescription.UTF8String : "unknown" );
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MetalIoFailed );
			}

			id<MTLBuffer> dstBuf = [device_ newBufferWithLength:payload.size()
														options:MTLResourceStorageModeShared];
			id<MTLIOCommandBuffer> ioCmd = [ioQueue_ commandBuffer];
			if ( dstBuf == nil || ioCmd == nil ) {
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MetalIoFailed );
			}
			[ioCmd loadBuffer:dstBuf offset:0 size:payload.size() sourceHandle:handle sourceHandleOffset:0];
			[ioCmd commit];
			[ioCmd waitUntilCompleted];
			if ( ioCmd.status != MTLIOStatusComplete ) {
				lastError_ = "MTLIOCommandBuffer failed to complete";
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MetalIoFailed );
			}

			std::vector<uint8_t> readback( payload.size() );
			std::memcpy( readback.data(), dstBuf.contents, payload.size() );
			return fx::Result<std::vector<uint8_t>, NativeCookError>::success( std::move( readback ) );
		}
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MetalIoFailed );
	}

	// Read a byte range directly from an existing serialized ORCK v2 artifact file via MTLIOCommandQueue.
	[[nodiscard]] fx::Result<std::vector<uint8_t>, NativeCookError>
	readbackFileRangeMtlIo( const std::string& filePath, uint64_t sourceOffset, size_t byteLength ) {
		if ( !isReady() || ioQueue_ == nil ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MetalIoFailed );
		}
		if ( filePath.empty() || byteLength == 0u ) {
			return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::InvalidInput );
		}
		if ( @available( macOS 14.0, * ) ) {
			NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:filePath.c_str()]];
			NSError* err = nil;
			id<MTLIOFileHandle> handle = [device_ newIOFileHandleWithURL:url error:&err];
			if ( handle == nil ) {
				lastError_ = std::string( "newIOFileHandleWithURL failed: " ) +
							 ( err ? err.localizedDescription.UTF8String : "unknown" );
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MetalIoFailed );
			}
			id<MTLBuffer> dstBuf = [device_ newBufferWithLength:byteLength
														options:MTLResourceStorageModeShared];
			id<MTLIOCommandBuffer> ioCmd = [ioQueue_ commandBuffer];
			if ( dstBuf == nil || ioCmd == nil ) {
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MetalIoFailed );
			}
			[ioCmd loadBuffer:dstBuf
					   offset:0
						 size:byteLength
				 sourceHandle:handle
		   sourceHandleOffset:static_cast<NSUInteger>( sourceOffset )];
			[ioCmd commit];
			[ioCmd waitUntilCompleted];
			if ( ioCmd.status != MTLIOStatusComplete ) {
				lastError_ = "MTLIOCommandBuffer range readback failed to complete";
				return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MetalIoFailed );
			}
			std::vector<uint8_t> readback( byteLength );
			std::memcpy( readback.data(), dstBuf.contents, byteLength );
			return fx::Result<std::vector<uint8_t>, NativeCookError>::success( std::move( readback ) );
		}
		return fx::Result<std::vector<uint8_t>, NativeCookError>::failure( NativeCookError::MetalIoFailed );
	}
};
#endif // __OBJC__

} // namespace engine::cooker
