// Comprehensive End-to-End Verification Suite for Lane W1-ImportAudio:
//   - OrraMetal/Engine/Import/StandardAssetImporters.hpp
//   - OrraMetal/Engine/Config/Import/standard_asset_importers_config.json
//   - OrraMetal/Engine/Audio/AudioCodecs.hpp
//   - OrraMetal/Engine/Config/Audio/audio_codecs_config.json
//   - OrraMetal/Engine/Audio/AudioStreamDecoder.hpp (multi-format codec integration)

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/API/AudioStudio.hpp"
#include "Engine/Audio/AudioCodecs.hpp"
#include "Engine/Audio/AudioStreamDecoder.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Import/StandardAssetImporters.hpp"

#include <zlib.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <new>
#include <pthread.h>
#include <span>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

std::atomic<pthread_t> gTrackThread{ nullptr };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	const pthread_t target = gTrackThread.load( std::memory_order_relaxed );
	if ( target != nullptr && pthread_equal( pthread_self(), target ) != 0 ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_relaxed );
		gTrackThread.store( pthread_self(), std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackThread.store( nullptr, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::audio;
using namespace engine::core;
using namespace engine::importers;

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

[[nodiscard]] bool nearF( float a, float b, float eps = 1e-4f ) noexcept {
	return std::fabs( a - b ) <= eps;
}

// ============================================================================
// Binary Fixture Helpers (LE Writers, Base64, Zlib, LZ4, USD Int Compression,
// ZIP/USDZ, Ogawa, WAV, RFC 9639 FLAC BitWriter)
// ============================================================================

void appendU8( std::vector<uint8_t>& b, uint8_t v ) {
	b.push_back( v );
}
void appendU16LE( std::vector<uint8_t>& b, uint16_t v ) {
	b.push_back( static_cast<uint8_t>( v & 0xFFu ) );
	b.push_back( static_cast<uint8_t>( ( v >> 8u ) & 0xFFu ) );
}
void appendI16LE( std::vector<uint8_t>& b, int16_t v ) {
	appendU16LE( b, static_cast<uint16_t>( v ) );
}
void appendU32LE( std::vector<uint8_t>& b, uint32_t v ) {
	b.push_back( static_cast<uint8_t>( v & 0xFFu ) );
	b.push_back( static_cast<uint8_t>( ( v >> 8u ) & 0xFFu ) );
	b.push_back( static_cast<uint8_t>( ( v >> 16u ) & 0xFFu ) );
	b.push_back( static_cast<uint8_t>( ( v >> 24u ) & 0xFFu ) );
}
void appendI32LE( std::vector<uint8_t>& b, int32_t v ) {
	appendU32LE( b, static_cast<uint32_t>( v ) );
}
void appendU64LE( std::vector<uint8_t>& b, uint64_t v ) {
	appendU32LE( b, static_cast<uint32_t>( v & 0xFFFFFFFFull ) );
	appendU32LE( b, static_cast<uint32_t>( ( v >> 32u ) & 0xFFFFFFFFull ) );
}
void appendI64LE( std::vector<uint8_t>& b, int64_t v ) {
	appendU64LE( b, static_cast<uint64_t>( v ) );
}
void appendF32LE( std::vector<uint8_t>& b, float v ) {
	uint32_t bits = 0u;
	std::memcpy( &bits, &v, sizeof( bits ) );
	appendU32LE( b, bits );
}
void appendF64LE( std::vector<uint8_t>& b, double v ) {
	uint64_t bits = 0ull;
	std::memcpy( &bits, &v, sizeof( bits ) );
	appendU64LE( b, bits );
}
void appendStr( std::vector<uint8_t>& b, std::string_view s ) {
	b.insert( b.end(), s.begin(), s.end() );
}

[[nodiscard]] std::string encodeBase64( std::span<const uint8_t> data ) {
	static constexpr char kAlpha[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string out;
	out.reserve( ( ( data.size() + 2u ) / 3u ) * 4u );
	for ( size_t i = 0u; i < data.size(); i += 3u ) {
		const uint32_t b0 = data[i];
		const uint32_t b1 = ( i + 1u < data.size() ) ? data[i + 1u] : 0u;
		const uint32_t b2 = ( i + 2u < data.size() ) ? data[i + 2u] : 0u;
		const uint32_t tri = ( b0 << 16u ) | ( b1 << 8u ) | b2;
		out.push_back( kAlpha[( tri >> 18u ) & 0x3Fu] );
		out.push_back( kAlpha[( tri >> 12u ) & 0x3Fu] );
		out.push_back( ( i + 1u < data.size() ) ? kAlpha[( tri >> 6u ) & 0x3Fu] : '=' );
		out.push_back( ( i + 2u < data.size() ) ? kAlpha[tri & 0x3Fu] : '=' );
	}
	return out;
}

[[nodiscard]] std::vector<uint8_t> zlibCompressBytes( std::span<const uint8_t> src, bool rawDeflate = false ) {
	z_stream zs{};
	const int rcInit = rawDeflate ? ::deflateInit2( &zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8,
													Z_DEFAULT_STRATEGY )
								  : ::deflateInit( &zs, Z_DEFAULT_COMPRESSION );
	CHECK( rcInit == Z_OK );
	std::vector<uint8_t> out( ::compressBound( static_cast<uLong>( src.size() ) ) + 64u );
	zs.next_in = const_cast<Bytef*>( reinterpret_cast<const Bytef*>( src.data() ) );
	zs.avail_in = static_cast<uInt>( src.size() );
	zs.next_out = reinterpret_cast<Bytef*>( out.data() );
	zs.avail_out = static_cast<uInt>( out.size() );
	const int rc = ::deflate( &zs, Z_FINISH );
	CHECK( rc == Z_STREAM_END );
	out.resize( zs.total_out );
	::deflateEnd( &zs );
	return out;
}

// Genuine LZ4 block encoder with simple repeated-pattern matching + literal runs.
[[nodiscard]] std::vector<uint8_t> encodeLz4Block( std::span<const uint8_t> src ) {
	std::vector<uint8_t> out;
	if ( src.empty() ) {
		return out;
	}
	// Check for an exact match run inside the buffer to exercise LZ4 match back-references too.
	size_t litStart = 0u;
	size_t pos = 0u;
	while ( pos < src.size() ) {
		size_t bestOff = 0u;
		size_t bestLen = 0u;
		if ( pos + 12u < src.size() ) {
			const size_t minSearch = ( pos > 256u ) ? ( pos - 256u ) : 0u;
			for ( size_t cand = minSearch; cand < pos; ++cand ) {
				size_t m = 0u;
				while ( pos + m + 5u < src.size() && src[cand + m] == src[pos + m] && m < 64u ) {
					++m;
				}
				if ( m >= 4u && m > bestLen ) {
					bestLen = m;
					bestOff = pos - cand;
				}
			}
		}
		if ( bestLen >= 4u ) {
			const size_t litLen = pos - litStart;
			const uint8_t litNib = static_cast<uint8_t>( std::min<size_t>( litLen, 15u ) );
			const uint8_t matNib = static_cast<uint8_t>( std::min<size_t>( bestLen - 4u, 15u ) );
			out.push_back( static_cast<uint8_t>( ( litNib << 4u ) | matNib ) );
			if ( litLen >= 15u ) {
				size_t rem = litLen - 15u;
				while ( rem >= 255u ) {
					out.push_back( 255u );
					rem -= 255u;
				}
				out.push_back( static_cast<uint8_t>( rem ) );
			}
			out.insert( out.end(), src.begin() + static_cast<ptrdiff_t>( litStart ),
						src.begin() + static_cast<ptrdiff_t>( pos ) );
			appendU16LE( out, static_cast<uint16_t>( bestOff ) );
			if ( bestLen - 4u >= 15u ) {
				size_t rem = ( bestLen - 4u ) - 15u;
				while ( rem >= 255u ) {
					out.push_back( 255u );
					rem -= 255u;
				}
				out.push_back( static_cast<uint8_t>( rem ) );
			}
			pos += bestLen;
			litStart = pos;
		} else {
			++pos;
		}
	}
	// Emit final literal sequence (no match bytes at end of block).
	const size_t remLit = src.size() - litStart;
	if ( remLit > 0u || out.empty() ) {
		const uint8_t litNib = static_cast<uint8_t>( std::min<size_t>( remLit, 15u ) );
		out.push_back( static_cast<uint8_t>( litNib << 4u ) );
		if ( remLit >= 15u ) {
			size_t rem = remLit - 15u;
			while ( rem >= 255u ) {
				out.push_back( 255u );
				rem -= 255u;
			}
			out.push_back( static_cast<uint8_t>( rem ) );
		}
		out.insert( out.end(), src.begin() + static_cast<ptrdiff_t>( litStart ), src.end() );
	}
	return out;
}

[[nodiscard]] std::vector<uint8_t> encodeUsdFast( std::span<const uint8_t> src ) {
	std::vector<uint8_t> out;
	out.push_back( 0u ); // TfFastCompression single-chunk marker
	const auto lz4 = encodeLz4Block( src );
	out.insert( out.end(), lz4.begin(), lz4.end() );
	return out;
}

template <class IntT>
[[nodiscard]] std::vector<uint8_t> encodeUsdCompressedInts( const std::vector<IntT>& vals ) {
	const size_t n = vals.size();
	std::vector<int32_t> deltas( n, 0 );
	int64_t prev = 0;
	for ( size_t i = 0u; i < n; ++i ) {
		deltas[i] = static_cast<int32_t>( int64_t( vals[i] ) - prev );
		prev = int64_t( vals[i] );
	}
	const int32_t commonVal = ( n > 1u ) ? deltas[1] : 0;
	const size_t codeBytes = ( n + 3u ) / 4u;
	std::vector<uint8_t> encoded( 4u + codeBytes, 0u );
	encoded[0] = static_cast<uint8_t>( commonVal & 0xFF );
	encoded[1] = static_cast<uint8_t>( ( commonVal >> 8 ) & 0xFF );
	encoded[2] = static_cast<uint8_t>( ( commonVal >> 16 ) & 0xFF );
	encoded[3] = static_cast<uint8_t>( ( commonVal >> 24 ) & 0xFF );
	for ( size_t i = 0u; i < n; ++i ) {
		const int32_t d = deltas[i];
		uint8_t code = 3u;
		if ( d == commonVal ) {
			code = 0u;
		} else if ( d >= -128 && d <= 127 ) {
			code = 1u;
			encoded.push_back( static_cast<uint8_t>( static_cast<int8_t>( d ) ) );
		} else if ( d >= -32768 && d <= 32767 ) {
			code = 2u;
			appendI16LE( encoded, static_cast<int16_t>( d ) );
		} else {
			code = 3u;
			appendI32LE( encoded, d );
		}
		encoded[4u + ( i >> 2u )] |= static_cast<uint8_t>( code << ( ( i & 3u ) * 2u ) );
	}
	return encodeUsdFast( encoded );
}

// ============================================================================
// Test 1: Strict Mirrored JSON Configs & Negative Controls
// ============================================================================

void testConfigsAndNegativeControls() {
	std::cout << "[Test 1] Strict mirrored JSON configs + negative controls...\n";
	ConfigRegistry reg;

	auto impRes = StandardAssetImportersConfig::loadDefaultConfig( reg );
	CHECK( bool(impRes) );
	if ( impRes ) {
		const auto& c = *impRes.value();
		CHECK( c.schemaVersion == 1u );
		CHECK( c.maxFileBytes == 536870912ull );
		CHECK( c.maxDecompressedBytes == 536870912ull );
		CHECK( c.maxVerticesPerMesh == 0u );
		CHECK( c.maxNestingDepth == 128u );
		CHECK( c.generateMissingNormals );
		CHECK( c.computeSha256Provenance );
		CHECK( nearF( c.defaultIor, 1.5f ) );
	}

	auto audRes = AudioCodecsConfig::loadDefaultConfig( reg );
	CHECK( bool(audRes) );
	if ( audRes ) {
		const auto& c = *audRes.value();
		CHECK( c.schemaVersion == 1u );
		CHECK( c.maxDecodedFrames == 0ull );
		CHECK( c.maxChannels == 16u );
		CHECK( c.ringCapacityFrames == 16384u );
		CHECK( c.decodeChunkFrames == 1024u );
		CHECK( c.verifyFlacCrc );
		CHECK( c.enableAppleAudioToolbox );
		CHECK( c.defaultOutputSampleRateHz == 48000u );
	}

	// Negative controls for StandardAssetImportersConfig
	{
		auto badUnknown = parseConfigJson( R"({
			"schema_version": 1, "max_file_bytes": 1000, "max_decompressed_bytes": 1000,
			"max_vertices_per_mesh": 0, "max_indices_per_mesh": 0, "max_nodes": 0,
			"max_meshes": 0, "max_materials": 0, "max_curves": 0, "max_nesting_depth": 64,
			"generate_missing_normals": true, "triangulate_polygons": true,
			"normalize_skin_weights": true, "compute_sha256_provenance": true,
			"allow_external_uris": false, "default_metallic": 0.0, "default_roughness": 0.5,
			"default_ior": 1.5, "typo_key": 123
		})" );
		CHECK( bool(badUnknown) );
		auto r = StandardAssetImportersConfig::fromConfig( badUnknown.value().asObject(), "<test>" );
		CHECK( !r && r.error().code == ConfigErrorCode::UnknownKey );

		auto badVer = parseConfigJson( R"({"schema_version": 99})" );
		auto rVer = StandardAssetImportersConfig::fromConfig( badVer.value().asObject(), "<test>" );
		CHECK( !rVer && rVer.error().code == ConfigErrorCode::SchemaVersionMismatch );

		auto badRange = parseConfigJson( R"({
			"schema_version": 1, "max_file_bytes": 1000, "max_decompressed_bytes": 1000,
			"max_vertices_per_mesh": 0, "max_indices_per_mesh": 0, "max_nodes": 0,
			"max_meshes": 0, "max_materials": 0, "max_curves": 0, "max_nesting_depth": 64,
			"generate_missing_normals": true, "triangulate_polygons": true,
			"normalize_skin_weights": true, "compute_sha256_provenance": true,
			"allow_external_uris": false, "default_metallic": 0.0, "default_roughness": 0.5,
			"default_ior": 9.9
		})" );
		auto rRange = StandardAssetImportersConfig::fromConfig( badRange.value().asObject(), "<test>" );
		CHECK( !rRange && rRange.error().code == ConfigErrorCode::RangeViolation );
	}

	// Negative controls for AudioCodecsConfig
	{
		auto badPow2 = parseConfigJson( R"({
			"schema_version": 1, "max_file_bytes": 1024, "max_decoded_frames": 0,
			"max_channels": 8, "ring_capacity_frames": 1000, "decode_chunk_frames": 256,
			"verify_flac_crc": true, "enable_apple_audiotoolbox": true,
			"default_output_sample_rate_hz": 48000
		})" );
		auto rPow2 = AudioCodecsConfig::fromConfig( badPow2.value().asObject(), "<test>" );
		CHECK( !rPow2 && rPow2.error().code == ConfigErrorCode::RangeViolation );

		auto badType = parseConfigJson( R"({
			"schema_version": 1, "max_file_bytes": 1024, "max_decoded_frames": 0,
			"max_channels": 8, "ring_capacity_frames": 1024, "decode_chunk_frames": 256,
			"verify_flac_crc": "yes", "enable_apple_audiotoolbox": true,
			"default_output_sample_rate_hz": 48000
		})" );
		auto rType = AudioCodecsConfig::fromConfig( badType.value().asObject(), "<test>" );
		CHECK( !rType && rType.error().code == ConfigErrorCode::TypeMismatch );

		auto badMissing = parseConfigJson( R"({"schema_version": 1})" );
		auto rMiss = AudioCodecsConfig::fromConfig( badMissing.value().asObject(), "<test>" );
		CHECK( !rMiss && rMiss.error().code == ConfigErrorCode::MissingRequiredKey );
	}
}

// ============================================================================
// Test 2: Complete Binary .glb & Standalone .gltf 2.0 Importer Proof
// ============================================================================

[[nodiscard]] std::vector<uint8_t> buildTestGlbFixture() {
	std::vector<uint8_t> bin;

	auto align4 = [&]() {
		while ( ( bin.size() & 3u ) != 0u ) {
			bin.push_back( 0u );
		}
	};

	// BV 0: Positions (4 * VEC3 f32 = 48 B)
	const size_t offPos = bin.size();
	const float posData[12] = { 0.f, 0.f, 0.f, 10.f, 0.f, 0.f, 10.f, 10.f, 0.f, 0.f, 10.f, 0.f };
	for ( float f : posData ) {
		appendF32LE( bin, f );
	}
	const size_t lenPos = bin.size() - offPos;

	// BV 1: Interleaved attributes (byteStride = 24):
	//   +0: NORMAL (VEC3 f32, 12B)
	//   +12: TEXCOORD_0 (VEC2 normalized u16, 4B)
	//   +16: COLOR_0 (VEC4 normalized u8, 4B)
	//   +20: JOINTS_0 (VEC4 u8, 4B)
	align4();
	const size_t offInterleaved = bin.size();
	const uint16_t uvU16[8] = { 0u, 0u, 65535u, 0u, 65535u, 65535u, 0u, 65535u };
	for ( uint32_t v = 0u; v < 4u; ++v ) {
		appendF32LE( bin, 0.f );
		appendF32LE( bin, 0.f );
		appendF32LE( bin, 1.f );
		appendU16LE( bin, uvU16[v * 2u + 0u] );
		appendU16LE( bin, uvU16[v * 2u + 1u] );
		appendU8( bin, 255u );
		appendU8( bin, 128u );
		appendU8( bin, 0u );
		appendU8( bin, 255u );
		appendU8( bin, 0u );
		appendU8( bin, 1u );
		appendU8( bin, 0u );
		appendU8( bin, 0u );
	}
	const size_t lenInterleaved = bin.size() - offInterleaved;

	// BV 2: WEIGHTS_0 (4 * VEC4 f32 = 64 B)
	align4();
	const size_t offWeights = bin.size();
	for ( uint32_t v = 0u; v < 4u; ++v ) {
		appendF32LE( bin, 0.75f );
		appendF32LE( bin, 0.25f );
		appendF32LE( bin, 0.0f );
		appendF32LE( bin, 0.0f );
	}
	const size_t lenWeights = bin.size() - offWeights;

	// BV 3: Indices (6 * u16 = 12 B)
	align4();
	const size_t offIndices = bin.size();
	const uint16_t idxData[6] = { 0u, 1u, 2u, 0u, 2u, 3u };
	for ( uint16_t i : idxData ) {
		appendU16LE( bin, i );
	}
	const size_t lenIndices = bin.size() - offIndices;

	// BV 4: Morph POSITION delta (4 * VEC3 f32 = 48 B)
	align4();
	const size_t offMorph = bin.size();
	const float morphData[12] = { 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 5.f, 0.f, 0.f, 0.f };
	for ( float f : morphData ) {
		appendF32LE( bin, f );
	}
	const size_t lenMorph = bin.size() - offMorph;

	// BV 5: Inverse Bind Matrices (2 * MAT4 f32 = 128 B)
	align4();
	const size_t offIbm = bin.size();
	const float ibm0[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
	const float ibm1[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, -5, 0, 1 };
	for ( float f : ibm0 ) {
		appendF32LE( bin, f );
	}
	for ( float f : ibm1 ) {
		appendF32LE( bin, f );
	}
	const size_t lenIbm = bin.size() - offIbm;

	// BV 6: Anim times (3 * f32) + translation (3 * VEC3 f32) + rotation STEP (3 * VEC4 f32)
	align4();
	const size_t offAnim = bin.size();
	const float times[3] = { 0.0f, 0.5f, 1.0f };
	for ( float t : times ) {
		appendF32LE( bin, t );
	}
	const float trans[9] = { 0.f, 0.f, 0.f, 5.f, 0.f, 0.f, 10.f, 0.f, 0.f };
	for ( float v : trans ) {
		appendF32LE( bin, v );
	}
	const float rots[12] = { 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.3826834f, 0.9238795f, 0.f, 0.f, 0.7071068f, 0.7071068f };
	for ( float v : rots ) {
		appendF32LE( bin, v );
	}
	const size_t lenAnim = bin.size() - offAnim;

	// BV 7: Sparse override for position vertex 0 -> (1, 2, 3)
	align4();
	const size_t offSparseIdx = bin.size();
	appendU16LE( bin, 0u );
	const size_t lenSparseIdx = 2u;
	align4();
	const size_t offSparseVal = bin.size();
	appendF32LE( bin, 1.f );
	appendF32LE( bin, 2.f );
	appendF32LE( bin, 3.f );
	const size_t lenSparseVal = 12u;

	// BV 9: Embedded PNG signature bytes
	align4();
	const size_t offImg = bin.size();
	const uint8_t pngHeader[8] = { 0x89u, 'P', 'N', 'G', 0x0Du, 0x0Au, 0x1Au, 0x0Au };
	bin.insert( bin.end(), pngHeader, pngHeader + 8 );
	const size_t lenImg = 8u;
	align4();

	std::ostringstream js;
	js << R"({"asset":{"version":"2.0","generator":"OrraTest"},)"
	   << R"("buffers":[{"byteLength":)" << bin.size() << R"(}],)"
	   << R"("bufferViews":[)"
	   << R"({"buffer":0,"byteOffset":)" << offPos << R"(,"byteLength":)" << lenPos << R"(},)"
	   << R"({"buffer":0,"byteOffset":)" << offInterleaved << R"(,"byteLength":)" << lenInterleaved
	   << R"(,"byteStride":24},)"
	   << R"({"buffer":0,"byteOffset":)" << offWeights << R"(,"byteLength":)" << lenWeights << R"(},)"
	   << R"({"buffer":0,"byteOffset":)" << offIndices << R"(,"byteLength":)" << lenIndices << R"(},)"
	   << R"({"buffer":0,"byteOffset":)" << offMorph << R"(,"byteLength":)" << lenMorph << R"(},)"
	   << R"({"buffer":0,"byteOffset":)" << offIbm << R"(,"byteLength":)" << lenIbm << R"(},)"
	   << R"({"buffer":0,"byteOffset":)" << offAnim << R"(,"byteLength":)" << lenAnim << R"(},)"
	   << R"({"buffer":0,"byteOffset":)" << offSparseIdx << R"(,"byteLength":)" << lenSparseIdx << R"(},)"
	   << R"({"buffer":0,"byteOffset":)" << offSparseVal << R"(,"byteLength":)" << lenSparseVal << R"(},)"
	   << R"({"buffer":0,"byteOffset":)" << offImg << R"(,"byteLength":)" << lenImg << R"(}],)"
	   << R"("accessors":[)"
	   << R"({"bufferView":0,"componentType":5126,"count":4,"type":"VEC3","sparse":{"count":1,"indices":{"bufferView":7,"byteOffset":0,"componentType":5123},"values":{"bufferView":8,"byteOffset":0}}},)"
	   << R"({"bufferView":1,"byteOffset":0,"componentType":5126,"count":4,"type":"VEC3"},)"
	   << R"({"bufferView":1,"byteOffset":12,"componentType":5123,"normalized":true,"count":4,"type":"VEC2"},)"
	   << R"({"bufferView":1,"byteOffset":16,"componentType":5121,"normalized":true,"count":4,"type":"VEC4"},)"
	   << R"({"bufferView":1,"byteOffset":20,"componentType":5121,"count":4,"type":"VEC4"},)"
	   << R"({"bufferView":2,"byteOffset":0,"componentType":5126,"count":4,"type":"VEC4"},)"
	   << R"({"bufferView":3,"byteOffset":0,"componentType":5123,"count":6,"type":"SCALAR"},)"
	   << R"({"bufferView":4,"byteOffset":0,"componentType":5126,"count":4,"type":"VEC3"},)"
	   << R"({"bufferView":5,"byteOffset":0,"componentType":5126,"count":2,"type":"MAT4"},)"
	   << R"({"bufferView":6,"byteOffset":0,"componentType":5126,"count":3,"type":"SCALAR"},)"
	   << R"({"bufferView":6,"byteOffset":12,"componentType":5126,"count":3,"type":"VEC3"},)"
	   << R"({"bufferView":6,"byteOffset":48,"componentType":5126,"count":3,"type":"VEC4"}],)"
	   << R"("images":[{"name":"albedo_png","bufferView":9,"mimeType":"image/png"}],)"
	   << R"("textures":[{"source":0}],)"
	   << R"("materials":[{"name":"CoatSheenGlass","pbrMetallicRoughness":{"baseColorFactor":[0.9,0.8,0.7,1.0],"metallicFactor":0.85,"roughnessFactor":0.22,"baseColorTexture":{"index":0,"texCoord":0}},"emissiveFactor":[0.1,0.2,0.3],"doubleSided":true,"extensions":{"KHR_materials_clearcoat":{"clearcoatFactor":0.7,"clearcoatRoughnessFactor":0.1},"KHR_materials_sheen":{"sheenColorFactor":[0.4,0.5,0.6],"sheenRoughnessFactor":0.3},"KHR_materials_transmission":{"transmissionFactor":0.45},"KHR_materials_ior":{"ior":1.62}}}],)"
	   << R"("meshes":[{"name":"HeroQuad","extras":{"targetNames":["LiftCorner"]},"primitives":[{"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":2,"COLOR_0":3,"JOINTS_0":4,"WEIGHTS_0":5},"indices":6,"material":0,"mode":4,"targets":[{"POSITION":7}]},{"attributes":{"POSITION":0},"mode":5}]}],)"
	   << R"("nodes":[{"name":"Root","children":[1,2]},{"name":"MeshNode","mesh":0,"skin":0,"translation":[1,2,3]},{"name":"Joint0","children":[3]},{"name":"Joint1","translation":[0,5,0]}],)"
	   << R"("skins":[{"name":"HeroRig","skeleton":2,"joints":[2,3],"inverseBindMatrices":8}],)"
	   << R"("animations":[{"name":"SlideTurn","samplers":[{"input":9,"output":10,"interpolation":"LINEAR"},{"input":9,"output":11,"interpolation":"STEP"}],"channels":[{"sampler":0,"target":{"node":1,"path":"translation"}},{"sampler":1,"target":{"node":2,"path":"rotation"}}]}]})";

	std::string jsonStr = js.str();
	while ( ( jsonStr.size() & 3u ) != 0u ) {
		jsonStr.push_back( ' ' );
	}

	const uint32_t totalLen = static_cast<uint32_t>( 12u + 8u + jsonStr.size() + 8u + bin.size() );
	std::vector<uint8_t> glb;
	glb.reserve( totalLen );
	appendStr( glb, "glTF" );
	appendU32LE( glb, 2u );
	appendU32LE( glb, totalLen );
	appendU32LE( glb, static_cast<uint32_t>( jsonStr.size() ) );
	appendU32LE( glb, 0x4E4F534Au ); // "JSON"
	appendStr( glb, jsonStr );
	appendU32LE( glb, static_cast<uint32_t>( bin.size() ) );
	appendU32LE( glb, 0x004E4942u ); // "BIN\0"
	glb.insert( glb.end(), bin.begin(), bin.end() );
	return glb;
}

void testGltfAndGlbImporter( const StandardAssetImportersConfig& cfg ) {
	std::cout << "[Test 2] Binary .glb + standalone .gltf 2.0 importer...\n";
	StandardAssetImporter importer( cfg );

	const auto glbBytes = buildTestGlbFixture();
	CHECK( StandardAssetImporter::detectFormat( glbBytes ) == ImportFormat::GlbBinary );
	auto res = importer.importBytes( glbBytes, "hero.glb" );
	CHECK( bool(res) );
	if ( !res ) {
		std::cerr << "  GLB error: " << res.error().formatError() << "\n";
		return;
	}
	const ImportedScene& sc = res.value();
	CHECK( sc.provenance.format == ImportFormat::GlbBinary );
	CHECK( sc.provenance.formatVersion == "2.0" );
	CHECK( sc.provenance.sha256Hex.size() == 64u );
	CHECK( sc.meshes.size() == 2u );
	if ( sc.meshes.size() == 2u ) {
		const ImportedMesh& m0 = sc.meshes[0];
		CHECK( m0.positions.size() == 4u );
		// Sparse accessor overrode vertex 0 from (0,0,0) -> (1,2,3)!
		CHECK( nearF( m0.positions[0].x, 1.f ) && nearF( m0.positions[0].y, 2.f ) &&
			   nearF( m0.positions[0].z, 3.f ) );
		CHECK( nearF( m0.positions[2].x, 10.f ) && nearF( m0.positions[2].y, 10.f ) );
		CHECK( m0.normals.size() == 4u && nearF( m0.normals[3].z, 1.f ) );
		CHECK( m0.uv0.size() == 4u && nearF( m0.uv0[2].x, 1.f ) && nearF( m0.uv0[2].y, 1.f ) );
		CHECK( m0.colors.size() == 4u && nearF( m0.colors[0].x, 1.f ) &&
			   nearF( m0.colors[0].y, 128.f / 255.f, 0.01f ) );
		CHECK( m0.indices.size() == 6u && m0.indices[0] == 0u && m0.indices[5] == 3u );
		CHECK( m0.skinWeights.size() == 4u );
		CHECK( m0.skinWeights[0].joints[0] == 0u && m0.skinWeights[0].joints[1] == 1u );
		CHECK( nearF( m0.skinWeights[0].weights[0], 0.75f ) && nearF( m0.skinWeights[0].weights[1], 0.25f ) );
		CHECK( m0.morphTargets.size() == 1u && m0.morphTargets[0].name == "LiftCorner" );
		CHECK( m0.morphTargets[0].positionDeltas.size() == 4u &&
			   nearF( m0.morphTargets[0].positionDeltas[2].z, 5.f ) );

		// Second primitive: TRIANGLE_STRIP (4 verts -> 2 triangles = 6 indices, alternating winding)
		const ImportedMesh& m1 = sc.meshes[1];
		CHECK( m1.indices.size() == 6u );
		CHECK( m1.indices[0] == 0u && m1.indices[1] == 1u && m1.indices[2] == 2u );
		CHECK( m1.indices[3] == 1u && m1.indices[4] == 3u && m1.indices[5] == 2u );

		// Direct conversion to canonical engine::core::Mesh & BridgeScenePackage
		SceneConfig sceneCfg{};
		auto engMesh = m0.toEngineMesh( sceneCfg, 0.22f );
		CHECK( bool(engMesh) && engMesh.value().vertices.size() == 4u &&
			   engMesh.value().indices.size() == 6u );
	}
	CHECK( sc.materials.size() == 1u );
	if ( !sc.materials.empty() ) {
		const ImportedMaterial& mat = sc.materials[0];
		CHECK( mat.name == "CoatSheenGlass" );
		CHECK( nearF( mat.metallicFactor, 0.85f ) && nearF( mat.roughnessFactor, 0.22f ) );
		CHECK( nearF( mat.clearcoatFactor, 0.7f ) && nearF( mat.clearcoatRoughnessFactor, 0.1f ) );
		CHECK( nearF( mat.sheenColorFactor.x, 0.4f ) && nearF( mat.sheenColorFactor.z, 0.6f ) &&
			   nearF( mat.sheenRoughnessFactor, 0.3f ) );
		CHECK( nearF( mat.transmissionFactor, 0.45f ) && nearF( mat.ior, 1.62f ) );
		CHECK( mat.doubleSided && mat.baseColorTexture.imageIndex == 0 );
	}
	CHECK( sc.images.size() == 1u && sc.images[0].bytes.size() == 8u && sc.images[0].bytes[1] == 'P' );
	CHECK( sc.nodes.size() == 4u && sc.nodes[1].parentIndex == 0 && sc.nodes[3].parentIndex == 2 );
	CHECK( sc.skeletons.size() == 1u && sc.skeletons[0].inverseBindMatrices.size() == 2u );
	CHECK( nearF( sc.skeletons[0].inverseBindMatrices[1].columns[3].y, -5.f ) );
	CHECK( sc.animations.size() == 1u && sc.animations[0].channels.size() == 2u );
	CHECK( nearF( sc.animations[0].durationSec, 1.0f ) );
	CHECK( sc.animations[0].channels[0].interpolation == AnimationInterpolation::Linear );
	CHECK( sc.animations[0].channels[1].interpolation == AnimationInterpolation::Step );

	const auto bridgePkg = sc.toBridgeScenePackage();
	CHECK( bridgePkg.meshes.size() == 2u && bridgePkg.hasSkeleton && bridgePkg.skeleton.joints.size() == 2u );

	// Standalone .gltf JSON with base64 data URI buffer
	std::vector<uint8_t> triBin;
	const float triPos[9] = { 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f };
	for ( float f : triPos ) {
		appendF32LE( triBin, f );
	}
	const std::string gltfText =
		std::string( R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":36,"uri":"data:application/octet-stream;base64,)" ) +
		encodeBase64( triBin ) +
		R"("}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],"meshes":[{"name":"B64Tri","primitives":[{"attributes":{"POSITION":0}}]}]})";
	const std::span<const uint8_t> gltfBytes( reinterpret_cast<const uint8_t*>( gltfText.data() ),
											  gltfText.size() );
	auto gltfRes = importer.importBytes( gltfBytes, "b64.gltf" );
	CHECK( bool(gltfRes) );
	if ( gltfRes ) {
		CHECK( gltfRes.value().provenance.format == ImportFormat::GltfJson );
		CHECK( gltfRes.value().meshes.size() == 1u && gltfRes.value().meshes[0].positions.size() == 3u );
		CHECK( nearF( gltfRes.value().meshes[0].positions[1].x, 1.f ) );
	}
}

// ============================================================================
// Test 3: OpenUSD (.usda, Binary .usdc Crate v0.8.0, and .usdz ZIP Archive)
// ============================================================================

[[nodiscard]] std::vector<uint8_t> buildBinaryUsdCrateFixture() {
	using namespace engine::importers::detail::usd::crate;

	// Build raw data section starting right after 88-byte bootstrap header!
	std::vector<uint8_t> file( 88u, 0u );
	std::memcpy( file.data(), "PXR-USDC", 8u );
	file[8] = 0u;
	file[9] = 8u;
	file[10] = 0u; // v0.8.0

	auto makeRep = []( CrateTypeEnum ty, bool isArr, bool isInl, bool isComp, uint64_t payload ) -> uint64_t {
		return ( isArr ? kRepIsArrayBit : 0ull ) | ( isInl ? kRepIsInlinedBit : 0ull ) |
			   ( isComp ? kRepIsCompressedBit : 0ull ) |
			   ( static_cast<uint64_t>( static_cast<uint8_t>( ty ) ) << 48u ) | ( payload & kRepPayloadMask );
	};

	// Tokens table
	const std::vector<std::string> tokens = {
		"",					 // 0
		"World",			 // 1
		"CrateQuad",		 // 2
		"GroomStrands",		 // 3
		"MatGold",			 // 4
		"PreviewSurface",	 // 5
		"typeName",			 // 6
		"Mesh",				 // 7
		"BasisCurves",		 // 8
		"Material",			 // 9
		"Shader",			 // 10
		"default",			 // 11
		"points",			 // 12
		"faceVertexCounts",	 // 13
		"faceVertexIndices", // 14
		"primvars:st",		 // 15
		"material:binding",	 // 16
		"targetPaths",		 // 17
		"curveVertexCounts", // 18
		"widths",			 // 19
		"info:id",			 // 20
		"UsdPreviewSurface", // 21
		"inputs:metallic",	 // 22
		"inputs:roughness",	 // 23
		"inputs:diffuseColor", // 24
	};

	// Write out-of-line arrays & values before TOC sections.
	// 1) Mesh points (4 * Vec3f, LZ4-compressed!)
	const uint64_t offMeshPoints = file.size();
	appendU64LE( file, 4u );
	{
		std::vector<uint8_t> rawPts;
		const float pts[12] = { 0.f, 0.f, 0.f, 2.f, 0.f, 0.f, 2.f, 2.f, 0.f, 0.f, 2.f, 0.f };
		for ( float f : pts ) {
			appendF32LE( rawPts, f );
		}
		const auto comp = encodeUsdFast( rawPts );
		appendU64LE( file, comp.size() );
		file.insert( file.end(), comp.begin(), comp.end() );
	}
	// 2) faceVertexCounts = [4] (uncompressed)
	const uint64_t offFvc = file.size();
	appendU64LE( file, 1u );
	appendI32LE( file, 4 );
	// 3) faceVertexIndices = [0, 1, 2, 3] (Usd_IntegerCompression!)
	const uint64_t offFvi = file.size();
	appendU64LE( file, 4u );
	{
		const auto comp = encodeUsdCompressedInts<int32_t>( { 0, 1, 2, 3 } );
		appendU64LE( file, comp.size() );
		file.insert( file.end(), comp.begin(), comp.end() );
	}
	// 4) primvars:st (4 * Vec2f uncompressed)
	const uint64_t offUvs = file.size();
	appendU64LE( file, 4u );
	const float uvs[8] = { 0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f };
	for ( float f : uvs ) {
		appendF32LE( file, f );
	}
	// 5) PathListOp for material:binding -> path index 13 ("/World/MatGold")
	const uint64_t offMatBind = file.size();
	appendU8( file, 0x03u ); // isExplicit | hasExplicitItems
	appendU64LE( file, 1u );
	appendU32LE( file, 13u );

	// 6) BasisCurves points (5 * Vec3f uncompressed)
	const uint64_t offCurvePts = file.size();
	appendU64LE( file, 5u );
	const float cPts[15] = { 0, 0, 0, 0, 0, 1, 0, 0, 2, 1, 0, 0, 1, 0, 1 };
	for ( float f : cPts ) {
		appendF32LE( file, f );
	}
	// 7) curveVertexCounts = [3, 2]
	const uint64_t offCvc = file.size();
	appendU64LE( file, 2u );
	appendI32LE( file, 3 );
	appendI32LE( file, 2 );
	// 8) widths = [0.05, 0.04, 0.02, 0.05, 0.03]
	const uint64_t offWidths = file.size();
	appendU64LE( file, 5u );
	const float widths[5] = { 0.05f, 0.04f, 0.02f, 0.05f, 0.03f };
	for ( float w : widths ) {
		appendF32LE( file, w );
	}
	// 9) diffuseColor = (0.95, 0.78, 0.25) out-of-line Vec3f
	const uint64_t offDiffColor = file.size();
	appendF32LE( file, 0.95f );
	appendF32LE( file, 0.78f );
	appendF32LE( file, 0.25f );

	auto floatBits = []( float f ) -> uint64_t {
		uint32_t b = 0u;
		std::memcpy( &b, &f, sizeof( b ) );
		return b;
	};

	// Fields:
	const std::vector<std::pair<uint32_t, uint64_t>> fields = {
		{ 6u, makeRep( CrateTypeEnum::Token, false, true, false, 7u ) },			  // 0: typeName="Mesh"
		{ 6u, makeRep( CrateTypeEnum::Token, false, true, false, 8u ) },			  // 1: typeName="BasisCurves"
		{ 6u, makeRep( CrateTypeEnum::Token, false, true, false, 9u ) },			  // 2: typeName="Material"
		{ 6u, makeRep( CrateTypeEnum::Token, false, true, false, 10u ) },			  // 3: typeName="Shader"
		{ 11u, makeRep( CrateTypeEnum::Vec3f, true, false, true, offMeshPoints ) },	  // 4: default=mesh points (comp)
		{ 11u, makeRep( CrateTypeEnum::Int, true, false, false, offFvc ) },			  // 5: default=fvc
		{ 11u, makeRep( CrateTypeEnum::Int, true, false, true, offFvi ) },			  // 6: default=fvi (comp)
		{ 11u, makeRep( CrateTypeEnum::Vec2f, true, false, false, offUvs ) },		  // 7: default=uvs
		{ 17u, makeRep( CrateTypeEnum::PathListOp, false, false, false, offMatBind ) }, // 8: targetPaths=MatGold
		{ 11u, makeRep( CrateTypeEnum::Vec3f, true, false, false, offCurvePts ) },	  // 9: default=curve pts
		{ 11u, makeRep( CrateTypeEnum::Int, true, false, false, offCvc ) },			  // 10: default=cvc
		{ 11u, makeRep( CrateTypeEnum::Float, true, false, false, offWidths ) },	  // 11: default=widths
		{ 11u, makeRep( CrateTypeEnum::Token, false, true, false, 21u ) },			  // 12: default="UsdPreviewSurface"
		{ 11u, makeRep( CrateTypeEnum::Float, false, true, false, floatBits( 0.92f ) ) }, // 13: metallic=0.92
		{ 11u, makeRep( CrateTypeEnum::Float, false, true, false, floatBits( 0.18f ) ) }, // 14: roughness=0.18
		{ 11u, makeRep( CrateTypeEnum::Vec3f, false, false, false, offDiffColor ) },	  // 15: diffuseColor
	};

	// Fieldsets (each single field followed by ~0u sentinel -> fieldset index = fieldIdx * 2!)
	std::vector<uint32_t> fieldSets;
	for ( uint32_t i = 0u; i < static_cast<uint32_t>( fields.size() ); ++i ) {
		fieldSets.push_back( i );
		fieldSets.push_back( 0xFFFFFFFFu );
	}

	// Path tree (19 nodes):
	//  0: /                         child=1, no sib -> jump=-1
	//  1: /World                    child=2, no sib -> jump=-1
	//  2:   /World/CrateQuad        child=3, sib=8  -> jump=+6
	//  3:     .points               no child, sib=4 -> jump=0
	//  4:     .faceVertexCounts     no child, sib=5 -> jump=0
	//  5:     .faceVertexIndices    no child, sib=6 -> jump=0
	//  6:     .primvars:st          no child, sib=7 -> jump=0
	//  7:     .material:binding     leaf            -> jump=-2
	//  8:   /World/GroomStrands     child=9, sib=13 -> jump=+5
	//  9:     .points               no child, sib=10-> jump=0
	// 10:     .curveVertexCounts    no child, sib=11-> jump=0
	// 11:     .widths               leaf            -> jump=-2 (Wait: 12 unused if sib=12! Let's pack 18 nodes!)
	// Let's index cleanly 0..17:
	//  0: / (tok 0, jump -1)
	//  1: /World (tok 1, jump -1)
	//  2: /World/CrateQuad (tok 2, jump +6 -> sib at 8)
	//  3: .points (tok -12, jump 0)
	//  4: .faceVertexCounts (tok -13, jump 0)
	//  5: .faceVertexIndices (tok -14, jump 0)
	//  6: .primvars:st (tok -15, jump 0)
	//  7: .material:binding (tok -16, jump -2)
	//  8: /World/GroomStrands (tok 3, jump +4 -> sib at 12)
	//  9: .points (tok -12, jump 0)
	// 10: .curveVertexCounts (tok -18, jump 0)
	// 11: .widths (tok -19, jump -2)
	// 12: /World/MatGold (tok 4, jump -1) -> NOTE: path index of MatGold is 12! Fix offMatBind!
	// 13: /World/MatGold/PreviewSurface (tok 5, jump -1)
	// 14: .info:id (tok -20, jump 0)
	// 15: .inputs:metallic (tok -22, jump 0)
	// 16: .inputs:roughness (tok -23, jump 0)
	// 17: .inputs:diffuseColor (tok -24, jump -2)
	// Patch offMatBind path index to 12:
	file[offMatBind + 9u] = 12u;
	file[offMatBind + 10u] = 0u;
	file[offMatBind + 11u] = 0u;
	file[offMatBind + 12u] = 0u;

	const std::vector<uint32_t> pathIdxs = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17 };
	const std::vector<int32_t> elemToks = {
		0, 1, 2, -12, -13, -14, -15, -16, 3, -12, -18, -19, 4, 5, -20, -22, -23, -24,
	};
	const std::vector<int32_t> jumps = {
		-1, -1, 6, 0, 0, 0, 0, -2, 4, 0, 0, -2, -1, -1, 0, 0, 0, -2,
	};

	// Specs: (pathIdx, fieldSetIdx, specType: 6=Prim, 1=Attr, 7=Rel)
	const std::vector<uint32_t> spPaths = { 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17 };
	const std::vector<uint32_t> spFs = { 0, 8, 10, 12, 14, 16, 2, 18, 20, 22, 4, 6, 24, 26, 28, 30 };
	const std::vector<uint32_t> spTypes = { 6, 1, 1, 1, 1, 7, 6, 1, 1, 1, 6, 6, 1, 1, 1, 1 };

	struct SecRec {
		std::string name;
		uint64_t start;
		uint64_t size;
	};
	std::vector<SecRec> secs;

	// Write TOKENS section
	{
		const uint64_t start = file.size();
		std::vector<uint8_t> rawTok;
		for ( const auto& t : tokens ) {
			rawTok.insert( rawTok.end(), t.begin(), t.end() );
			rawTok.push_back( 0u );
		}
		const auto comp = encodeUsdFast( rawTok );
		appendU64LE( file, tokens.size() );
		appendU64LE( file, rawTok.size() );
		appendU64LE( file, comp.size() );
		file.insert( file.end(), comp.begin(), comp.end() );
		secs.push_back( SecRec{ "TOKENS", start, file.size() - start } );
	}
	// Write STRINGS section
	{
		const uint64_t start = file.size();
		appendU64LE( file, 0u );
		secs.push_back( SecRec{ "STRINGS", start, file.size() - start } );
	}
	// Write FIELDS section
	{
		const uint64_t start = file.size();
		std::vector<uint32_t> fToks;
		std::vector<uint8_t> rawReps;
		for ( const auto& [ti, rep] : fields ) {
			fToks.push_back( ti );
			appendU64LE( rawReps, rep );
		}
		const auto compToks = encodeUsdCompressedInts<uint32_t>( fToks );
		const auto compReps = encodeUsdFast( rawReps );
		appendU64LE( file, fields.size() );
		appendU64LE( file, compToks.size() );
		file.insert( file.end(), compToks.begin(), compToks.end() );
		appendU64LE( file, compReps.size() );
		file.insert( file.end(), compReps.begin(), compReps.end() );
		secs.push_back( SecRec{ "FIELDS", start, file.size() - start } );
	}
	// Write FIELDSETS section
	{
		const uint64_t start = file.size();
		const auto compFs = encodeUsdCompressedInts<uint32_t>( fieldSets );
		appendU64LE( file, fieldSets.size() );
		appendU64LE( file, compFs.size() );
		file.insert( file.end(), compFs.begin(), compFs.end() );
		secs.push_back( SecRec{ "FIELDSETS", start, file.size() - start } );
	}
	// Write PATHS section
	{
		const uint64_t start = file.size();
		const auto cPi = encodeUsdCompressedInts<uint32_t>( pathIdxs );
		const auto cEt = encodeUsdCompressedInts<int32_t>( elemToks );
		const auto cJp = encodeUsdCompressedInts<int32_t>( jumps );
		appendU64LE( file, pathIdxs.size() );
		appendU64LE( file, pathIdxs.size() );
		appendU64LE( file, cPi.size() );
		file.insert( file.end(), cPi.begin(), cPi.end() );
		appendU64LE( file, cEt.size() );
		file.insert( file.end(), cEt.begin(), cEt.end() );
		appendU64LE( file, cJp.size() );
		file.insert( file.end(), cJp.begin(), cJp.end() );
		secs.push_back( SecRec{ "PATHS", start, file.size() - start } );
	}
	// Write SPECS section
	{
		const uint64_t start = file.size();
		const auto cSp = encodeUsdCompressedInts<uint32_t>( spPaths );
		const auto cSf = encodeUsdCompressedInts<uint32_t>( spFs );
		const auto cSt = encodeUsdCompressedInts<uint32_t>( spTypes );
		appendU64LE( file, spPaths.size() );
		appendU64LE( file, cSp.size() );
		file.insert( file.end(), cSp.begin(), cSp.end() );
		appendU64LE( file, cSf.size() );
		file.insert( file.end(), cSf.begin(), cSf.end() );
		appendU64LE( file, cSt.size() );
		file.insert( file.end(), cSt.begin(), cSt.end() );
		secs.push_back( SecRec{ "SPECS", start, file.size() - start } );
	}

	// Write TOC and patch bootstrap header tocOffset at byte 16!
	const uint64_t tocOff = file.size();
	for ( size_t i = 0u; i < 8u; ++i ) {
		file[16u + i] = static_cast<uint8_t>( ( tocOff >> ( i * 8u ) ) & 0xFFu );
	}
	appendU64LE( file, secs.size() );
	for ( const auto& s : secs ) {
		std::array<char, 16> nm{};
		std::memcpy( nm.data(), s.name.data(), std::min<size_t>( 15u, s.name.size() ) );
		file.insert( file.end(), nm.begin(), nm.end() );
		appendI64LE( file, static_cast<int64_t>( s.start ) );
		appendI64LE( file, static_cast<int64_t>( s.size ) );
	}
	return file;
}

[[nodiscard]] std::vector<uint8_t> buildZipArchive(
	const std::vector<std::tuple<std::string, std::vector<uint8_t>, bool>>& files ) {
	std::vector<uint8_t> out;
	struct CdRec {
		std::string name;
		uint16_t method;
		uint32_t compSz;
		uint32_t uncompSz;
		uint32_t lfhOff;
	};
	std::vector<CdRec> cds;
	for ( const auto& [name, raw, useDeflate] : files ) {
		const uint32_t lfhOff = static_cast<uint32_t>( out.size() );
		const std::vector<uint8_t> payload = useDeflate ? zlibCompressBytes( raw, true ) : raw;
		const uint16_t method = useDeflate ? 8u : 0u;
		appendU32LE( out, 0x04034B50u );
		appendU16LE( out, 20u );
		appendU16LE( out, 0u );
		appendU16LE( out, method );
		appendU16LE( out, 0u );
		appendU16LE( out, 0u );
		appendU32LE( out, 0u );
		appendU32LE( out, static_cast<uint32_t>( payload.size() ) );
		appendU32LE( out, static_cast<uint32_t>( raw.size() ) );
		appendU16LE( out, static_cast<uint16_t>( name.size() ) );
		appendU16LE( out, 0u );
		appendStr( out, name );
		out.insert( out.end(), payload.begin(), payload.end() );
		cds.push_back( CdRec{ name, method, static_cast<uint32_t>( payload.size() ),
							  static_cast<uint32_t>( raw.size() ), lfhOff } );
	}
	const uint32_t cdOff = static_cast<uint32_t>( out.size() );
	for ( const auto& c : cds ) {
		appendU32LE( out, 0x02014B50u );
		appendU16LE( out, 20u );
		appendU16LE( out, 20u );
		appendU16LE( out, 0u );
		appendU16LE( out, c.method );
		appendU16LE( out, 0u );
		appendU16LE( out, 0u );
		appendU32LE( out, 0u );
		appendU32LE( out, c.compSz );
		appendU32LE( out, c.uncompSz );
		appendU16LE( out, static_cast<uint16_t>( c.name.size() ) );
		appendU16LE( out, 0u );
		appendU16LE( out, 0u );
		appendU16LE( out, 0u );
		appendU16LE( out, 0u );
		appendU32LE( out, 0u );
		appendU32LE( out, c.lfhOff );
		appendStr( out, c.name );
	}
	const uint32_t cdSz = static_cast<uint32_t>( out.size() - cdOff );
	appendU32LE( out, 0x06054B50u );
	appendU16LE( out, 0u );
	appendU16LE( out, 0u );
	appendU16LE( out, static_cast<uint16_t>( cds.size() ) );
	appendU16LE( out, static_cast<uint16_t>( cds.size() ) );
	appendU32LE( out, cdSz );
	appendU32LE( out, cdOff );
	appendU16LE( out, 0u );
	return out;
}

void testUsdUsdaCrateAndUsdzImporters( const StandardAssetImportersConfig& cfg ) {
	std::cout << "[Test 3] OpenUSD (.usda + Binary .usdc Crate + .usdz ZIP)...\n";
	StandardAssetImporter importer( cfg );

	// 3A: ASCII .usda
	const std::string usdaText = R"(#usda 1.0
(
    upAxis = "Z"
    metersPerUnit = 0.01
)
def Xform "World"
{
    double3 xformOp:translate = (1.0, 2.0, 3.0)
    def Mesh "Plate"
    {
        point3f[] points = [(0, 0, 0), (4, 0, 0), (4, 4, 0), (0, 4, 0)]
        int[] faceVertexCounts = [4]
        int[] faceVertexIndices = [0, 1, 2, 3]
        normal3f[] normals = [(0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1)]
        texCoord2f[] primvars:st = [(0, 0), (1, 0), (1, 1), (0, 1)]
        float3[] extent = [(0, 0, 0), (4, 4, 0)]
        rel material:binding = </World/PlateMat>
    }
    def BasisCurves "Locks"
    {
        uniform token basis = "catmullRom"
        uniform token wrap = "nonperiodic"
        point3f[] points = [(0, 0, 0), (0, 0, 2), (0, 0, 4), (1, 0, 0), (1, 0, 2)]
        int[] curveVertexCounts = [3, 2]
        float[] widths = [0.06, 0.04, 0.01, 0.06, 0.02]
    }
    def Material "PlateMat"
    {
        def Shader "PBR"
        {
            uniform token info:id = "UsdPreviewSurface"
            color3f inputs:diffuseColor = (0.2, 0.4, 0.8)
            float inputs:metallic = 0.65
            float inputs:roughness = 0.35
            float inputs:clearcoat = 0.5
            float inputs:ior = 1.54
        }
    }
}
)";
	auto usdaRes = importer.importBytes(
		std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( usdaText.data() ), usdaText.size() ),
		"scene.usda" );
	CHECK( bool(usdaRes) );
	if ( usdaRes ) {
		const auto& sc = usdaRes.value();
		CHECK( sc.provenance.format == ImportFormat::UsdAscii );
		CHECK( sc.meshes.size() == 1u );
		CHECK( sc.meshes[0].positions.size() == 4u && sc.meshes[0].indices.size() == 6u );
		CHECK( sc.meshes[0].materialIndex == 0 );
		CHECK( sc.materials.size() == 1u && nearF( sc.materials[0].metallicFactor, 0.65f ) &&
			   nearF( sc.materials[0].clearcoatFactor, 0.5f ) && nearF( sc.materials[0].ior, 1.54f ) );
		CHECK( sc.hairGrooms.size() == 1u && sc.hairGrooms[0].basis == "catmullRom" &&
			   sc.hairGrooms[0].curveVertexCounts.size() == 2u && sc.hairGrooms[0].controlPoints.size() == 5u &&
			   sc.hairGrooms[0].widths.size() == 5u );
	}

	// 3B: Binary .usdc Crate v0.8.0 (real LZ4 + Usd_IntegerCompression!)
	const auto usdcBytes = buildBinaryUsdCrateFixture();
	CHECK( StandardAssetImporter::detectFormat( usdcBytes ) == ImportFormat::UsdCrateBinary );
	auto usdcRes = importer.importBytes( usdcBytes, "asset.usdc" );
	CHECK( bool(usdcRes) );
	if ( !usdcRes ) {
		std::cerr << "  USDC error: " << usdcRes.error().formatError() << "\n";
	} else {
		const auto& sc = usdcRes.value();
		CHECK( sc.provenance.format == ImportFormat::UsdCrateBinary );
		CHECK( sc.provenance.formatVersion == "0.8.0" );
		CHECK( sc.meshes.size() == 1u );
		if ( !sc.meshes.empty() ) {
			CHECK( sc.meshes[0].name == "CrateQuad" );
			CHECK( sc.meshes[0].positions.size() == 4u && nearF( sc.meshes[0].positions[2].x, 2.f ) &&
				   nearF( sc.meshes[0].positions[2].y, 2.f ) );
			CHECK( sc.meshes[0].indices.size() == 6u && sc.meshes[0].indices[4] == 2u &&
				   sc.meshes[0].indices[5] == 3u );
			CHECK( sc.meshes[0].uv0.size() == 4u && nearF( sc.meshes[0].uv0[2].x, 1.f ) );
			CHECK( sc.meshes[0].materialIndex == 0 );
		}
		CHECK( sc.materials.size() == 1u );
		if ( !sc.materials.empty() ) {
			CHECK( nearF( sc.materials[0].baseColorFactor.x, 0.95f ) &&
				   nearF( sc.materials[0].metallicFactor, 0.92f ) &&
				   nearF( sc.materials[0].roughnessFactor, 0.18f ) );
		}
		CHECK( sc.hairGrooms.size() == 1u );
		if ( !sc.hairGrooms.empty() ) {
			CHECK( sc.hairGrooms[0].controlPoints.size() == 5u );
			CHECK( sc.hairGrooms[0].curveVertexCounts.size() == 2u &&
				   sc.hairGrooms[0].curveVertexCounts[0] == 3u && sc.hairGrooms[0].curveVertexCounts[1] == 2u );
			CHECK( sc.hairGrooms[0].widths.size() == 5u && nearF( sc.hairGrooms[0].widths[0], 0.05f ) );
		}
	}

	// 3C: .usdz ZIP archive packaging binary .usdc + deflated embedded PNG texture!
	const std::vector<uint8_t> dummyPng = { 0x89u, 'P', 'N', 'G', 0x0Du, 0x0Au, 0x1Au, 0x0Au, 0x11u, 0x22u };
	const auto usdzBytes = buildZipArchive( {
		{ "root.usdc", usdcBytes, false },
		{ "textures/gold.png", dummyPng, true },
	} );
	CHECK( StandardAssetImporter::detectFormat( usdzBytes ) == ImportFormat::UsdzArchive );
	auto usdzRes = importer.importBytes( usdzBytes, "package.usdz" );
	CHECK( bool(usdzRes) );
	if ( usdzRes ) {
		const auto& sc = usdzRes.value();
		CHECK( sc.provenance.format == ImportFormat::UsdzArchive );
		CHECK( sc.meshes.size() == 1u && sc.meshes[0].indices.size() == 6u );
		CHECK( sc.hairGrooms.size() == 1u && sc.hairGrooms[0].controlPoints.size() == 5u );
		CHECK( sc.images.size() == 1u && sc.images[0].bytes == dummyPng );
	}
}

// ============================================================================
// Test 4: Binary FBX v7.5 (64-bit, zlib-compressed arrays) & ASCII FBX Proof
// ============================================================================

struct FbxBinBuilder {
	std::vector<uint8_t> buf;

	FbxBinBuilder() {
		static constexpr uint8_t kMagic[23] = { 'K', 'a', 'y', 'd', 'a', 'r', 'a', ' ', 'F', 'B', 'X', ' ',
												'B', 'i', 'n', 'a', 'r', 'y', ' ', ' ', 0x00, 0x1A, 0x00 };
		buf.insert( buf.end(), kMagic, kMagic + sizeof( kMagic ) );
		appendU32LE( buf, 7500u ); // FBX v7.5 (64-bit node headers)
	}

	void writeNullSentinel64() { buf.insert( buf.end(), 25u, 0u ); }

	struct Prop {
		std::vector<uint8_t> encoded;
	};

	static Prop pInt64( int64_t v ) {
		Prop p;
		p.encoded.push_back( 'L' );
		appendI64LE( p.encoded, v );
		return p;
	}
	static Prop pDouble( double v ) {
		Prop p;
		p.encoded.push_back( 'D' );
		appendF64LE( p.encoded, v );
		return p;
	}
	static Prop pString( std::string_view s ) {
		Prop p;
		p.encoded.push_back( 'S' );
		appendU32LE( p.encoded, static_cast<uint32_t>( s.size() ) );
		appendStr( p.encoded, s );
		return p;
	}
	static Prop pDoubleArrayZlib( const std::vector<double>& vals ) {
		std::vector<uint8_t> raw;
		raw.reserve( vals.size() * 8u );
		for ( double d : vals ) {
			appendF64LE( raw, d );
		}
		const auto comp = zlibCompressBytes( raw, false );
		Prop p;
		p.encoded.push_back( 'd' );
		appendU32LE( p.encoded, static_cast<uint32_t>( vals.size() ) );
		appendU32LE( p.encoded, 1u ); // zlib compressed!
		appendU32LE( p.encoded, static_cast<uint32_t>( comp.size() ) );
		p.encoded.insert( p.encoded.end(), comp.begin(), comp.end() );
		return p;
	}
	static Prop pInt32ArrayZlib( const std::vector<int32_t>& vals ) {
		std::vector<uint8_t> raw;
		raw.reserve( vals.size() * 4u );
		for ( int32_t v : vals ) {
			appendI32LE( raw, v );
		}
		const auto comp = zlibCompressBytes( raw, false );
		Prop p;
		p.encoded.push_back( 'i' );
		appendU32LE( p.encoded, static_cast<uint32_t>( vals.size() ) );
		appendU32LE( p.encoded, 1u ); // zlib compressed!
		appendU32LE( p.encoded, static_cast<uint32_t>( comp.size() ) );
		p.encoded.insert( p.encoded.end(), comp.begin(), comp.end() );
		return p;
	}
	static Prop pInt64ArrayRaw( const std::vector<int64_t>& vals ) {
		Prop p;
		p.encoded.push_back( 'l' );
		appendU32LE( p.encoded, static_cast<uint32_t>( vals.size() ) );
		appendU32LE( p.encoded, 0u );
		appendU32LE( p.encoded, static_cast<uint32_t>( vals.size() * 8u ) );
		for ( int64_t v : vals ) {
			appendI64LE( p.encoded, v );
		}
		return p;
	}
	static Prop pFloatArrayRaw( const std::vector<float>& vals ) {
		Prop p;
		p.encoded.push_back( 'f' );
		appendU32LE( p.encoded, static_cast<uint32_t>( vals.size() ) );
		appendU32LE( p.encoded, 0u );
		appendU32LE( p.encoded, static_cast<uint32_t>( vals.size() * 4u ) );
		for ( float v : vals ) {
			appendF32LE( p.encoded, v );
		}
		return p;
	}

	template <class Fn>
	void writeNode( std::string_view name, const std::vector<Prop>& props, Fn&& writeChildrenFn,
					bool hasChildren ) {
		const size_t hdrPos = buf.size();
		appendU64LE( buf, 0u ); // placeholder endOffset
		appendU64LE( buf, props.size() );
		size_t propBytes = 0u;
		for ( const auto& p : props ) {
			propBytes += p.encoded.size();
		}
		appendU64LE( buf, propBytes );
		appendU8( buf, static_cast<uint8_t>( name.size() ) );
		appendStr( buf, name );
		for ( const auto& p : props ) {
			buf.insert( buf.end(), p.encoded.begin(), p.encoded.end() );
		}
		if ( hasChildren ) {
			writeChildrenFn();
			writeNullSentinel64();
		}
		const uint64_t endOff = buf.size();
		for ( size_t i = 0u; i < 8u; ++i ) {
			buf[hdrPos + i] = static_cast<uint8_t>( ( endOff >> ( i * 8u ) ) & 0xFFu );
		}
	}

	void writeLeaf( std::string_view name, const std::vector<Prop>& props ) {
		writeNode( name, props, []() {}, false );
	}
};

[[nodiscard]] std::vector<uint8_t> buildBinaryFbx75Fixture() {
	FbxBinBuilder fb;
	using P = FbxBinBuilder;
	const std::string geoName( "QuadGeo\0\x01" "Geometry", 17u );
	const std::string mdlName( "QuadModel\0\x01" "Model", 16u );
	const std::string matName( "SteelMat\0\x01" "Material", 18u );
	const std::string skinName( "RigSkin\0\x01" "Deformer", 17u );
	const std::string clusName( "RootBone\0\x01" "SubDeformer", 21u );
	const std::string cnName( "T\0\x01" "AnimCurveNode", 16u );

	fb.writeNode(
		"Objects", {},
		[&]() {
			fb.writeNode(
				"Geometry", { P::pInt64( 100 ), P::pString( geoName ), P::pString( "Mesh" ) },
				[&]() {
					fb.writeLeaf( "Vertices", { P::pDoubleArrayZlib( { 0, 0, 0, 6, 0, 0, 6, 6, 0, 0, 6, 0 } ) } );
					fb.writeLeaf( "PolygonVertexIndex",
								  { P::pInt32ArrayZlib( { 0, 1, 2, ~3 } ) } ); // negative-XOR quad end!
					fb.writeNode(
						"LayerElementNormal", { P::pInt64( 0 ) },
						[&]() {
							fb.writeLeaf( "MappingInformationType", { P::pString( "ByPolygonVertex" ) } );
							fb.writeLeaf( "ReferenceInformationType", { P::pString( "Direct" ) } );
							fb.writeLeaf( "Normals",
										  { P::pDoubleArrayZlib( { 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1 } ) } );
						},
						true );
					fb.writeNode(
						"LayerElementUV", { P::pInt64( 0 ) },
						[&]() {
							fb.writeLeaf( "MappingInformationType", { P::pString( "ByPolygonVertex" ) } );
							fb.writeLeaf( "ReferenceInformationType", { P::pString( "IndexToDirect" ) } );
							fb.writeLeaf( "UV", { P::pDoubleArrayZlib( { 0, 0, 1, 0, 1, 1, 0, 1 } ) } );
							fb.writeLeaf( "UVIndex", { P::pInt32ArrayZlib( { 0, 1, 2, 3 } ) } );
						},
						true );
				},
				true );

			fb.writeNode(
				"Model", { P::pInt64( 200 ), P::pString( mdlName ), P::pString( "Mesh" ) },
				[&]() {
					fb.writeNode(
						"Properties70", {},
						[&]() {
							fb.writeLeaf( "P", { P::pString( "Lcl Translation" ), P::pString( "Lcl Translation" ),
												 P::pString( "" ), P::pString( "A" ), P::pDouble( 5.0 ),
												 P::pDouble( 10.0 ), P::pDouble( 15.0 ) } );
							fb.writeLeaf( "P", { P::pString( "Lcl Scaling" ), P::pString( "Lcl Scaling" ),
												 P::pString( "" ), P::pString( "A" ), P::pDouble( 2.0 ),
												 P::pDouble( 2.0 ), P::pDouble( 2.0 ) } );
						},
						true );
				},
				true );

			fb.writeNode(
				"Material", { P::pInt64( 300 ), P::pString( matName ), P::pString( "" ) },
				[&]() {
					fb.writeNode(
						"Properties70", {},
						[&]() {
							fb.writeLeaf( "P", { P::pString( "DiffuseColor" ), P::pString( "Color" ),
												 P::pString( "" ), P::pString( "A" ), P::pDouble( 0.6 ),
												 P::pDouble( 0.7 ), P::pDouble( 0.8 ) } );
							fb.writeLeaf( "P", { P::pString( "Roughness" ), P::pString( "Number" ),
												 P::pString( "" ), P::pString( "A" ), P::pDouble( 0.25 ) } );
							fb.writeLeaf( "P", { P::pString( "Metallic" ), P::pString( "Number" ),
												 P::pString( "" ), P::pString( "A" ), P::pDouble( 0.9 ) } );
						},
						true );
				},
				true );

			fb.writeNode( "Deformer", { P::pInt64( 400 ), P::pString( skinName ), P::pString( "Skin" ) },
						  []() {}, false );
			fb.writeNode(
				"Deformer", { P::pInt64( 401 ), P::pString( clusName ), P::pString( "Cluster" ) },
				[&]() {
					fb.writeLeaf( "Indexes", { P::pInt32ArrayZlib( { 0, 1, 2, 3 } ) } );
					fb.writeLeaf( "Weights", { P::pDoubleArrayZlib( { 1.0, 1.0, 1.0, 1.0 } ) } );
					fb.writeLeaf( "TransformLink",
								  { P::pDoubleArrayZlib(
									  { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 } ) } );
				},
				true );

			fb.writeNode( "AnimationCurveNode", { P::pInt64( 500 ), P::pString( cnName ), P::pString( "" ) },
						  []() {}, false );
			fb.writeNode(
				"AnimationCurve", { P::pInt64( 501 ), P::pString( "CurveX" ), P::pString( "" ) },
				[&]() {
					fb.writeLeaf( "KeyTime", { P::pInt64ArrayRaw( { 0ll, 46186158000ll } ) } );
					fb.writeLeaf( "KeyValueFloat", { P::pFloatArrayRaw( { 5.0f, 25.0f } ) } );
				},
				true );
		},
		true );

	fb.writeNode(
		"Connections", {},
		[&]() {
			fb.writeLeaf( "C", { P::pString( "OO" ), P::pInt64( 100 ), P::pInt64( 200 ) } );
			fb.writeLeaf( "C", { P::pString( "OO" ), P::pInt64( 300 ), P::pInt64( 200 ) } );
			fb.writeLeaf( "C", { P::pString( "OO" ), P::pInt64( 400 ), P::pInt64( 100 ) } );
			fb.writeLeaf( "C", { P::pString( "OO" ), P::pInt64( 401 ), P::pInt64( 400 ) } );
			fb.writeLeaf( "C", { P::pString( "OP" ), P::pInt64( 501 ), P::pInt64( 500 ), P::pString( "d|X" ) } );
			fb.writeLeaf( "C", { P::pString( "OP" ), P::pInt64( 500 ), P::pInt64( 200 ),
								 P::pString( "Lcl Translation" ) } );
		},
		true );

	fb.writeNullSentinel64();
	return fb.buf;
}

void testFbxImporters( const StandardAssetImportersConfig& cfg ) {
	std::cout << "[Test 4] Binary FBX v7.5 (zlib) + ASCII FBX importer...\n";
	StandardAssetImporter importer( cfg );

	const auto fbxBytes = buildBinaryFbx75Fixture();
	CHECK( StandardAssetImporter::detectFormat( fbxBytes ) == ImportFormat::FbxBinary );
	auto res = importer.importBytes( fbxBytes, "quad.fbx" );
	CHECK( bool(res) );
	if ( !res ) {
		std::cerr << "  FBX error: " << res.error().formatError() << "\n";
	} else {
		const auto& sc = res.value();
		CHECK( sc.provenance.format == ImportFormat::FbxBinary );
		CHECK( sc.provenance.formatVersion == "7500" );
		CHECK( sc.meshes.size() == 1u );
		if ( !sc.meshes.empty() ) {
			const auto& m = sc.meshes[0];
			CHECK( m.name == "QuadGeo" );
			CHECK( m.positions.size() == 4u && nearF( m.positions[2].x, 6.f ) && nearF( m.positions[2].y, 6.f ) );
			CHECK( m.indices.size() == 6u );
			CHECK( m.normals.size() == 4u && nearF( m.normals[0].z, 1.f ) );
			CHECK( m.uv0.size() == 4u && nearF( m.uv0[2].x, 1.f ) && nearF( m.uv0[2].y, 1.f ) );
			CHECK( m.materialIndex == 0 );
			CHECK( m.skinWeights.size() == 4u && nearF( m.skinWeights[0].weights[0], 1.f ) );
		}
		CHECK( sc.materials.size() == 1u && sc.materials[0].name == "SteelMat" );
		CHECK( nearF( sc.materials[0].baseColorFactor.x, 0.6f ) &&
			   nearF( sc.materials[0].roughnessFactor, 0.25f ) &&
			   nearF( sc.materials[0].metallicFactor, 0.9f ) );
		CHECK( sc.nodes.size() == 1u && nearF( sc.nodes[0].translation.x, 5.f ) &&
			   nearF( sc.nodes[0].translation.z, 15.f ) && nearF( sc.nodes[0].scale.x, 2.f ) );
		CHECK( sc.animations.size() == 1u && sc.animations[0].channels.size() == 1u );
		if ( !sc.animations.empty() && !sc.animations[0].channels.empty() ) {
			const auto& ch = sc.animations[0].channels[0];
			CHECK( ch.times.size() == 2u && nearF( ch.times[1], 1.0f ) );
			CHECK( ch.values.size() == 6u && nearF( ch.values[3], 25.0f ) );
		}
	}

	// ASCII FBX fallback
	const std::string asciiFbx = R"(; FBX 7.4.0 project file
Objects:  {
	Geometry: 10, "Geometry::AsciiTri", "Mesh" {
		Vertices: *9 {
			a: 0.0,0.0,0.0, 3.0,0.0,0.0, 0.0,4.0,0.0
		}
		PolygonVertexIndex: *3 {
			a: 0,1,-3
		}
	}
	Model: 20, "Model::AsciiNode", "Mesh" {
		Properties70:  {
			P: "Lcl Translation", "Lcl Translation", "", "A", 1.5, 2.5, 3.5
		}
	}
}
Connections:  {
	C: "OO",10,20
}
)";
	auto asciiRes = importer.importBytes(
		std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( asciiFbx.data() ), asciiFbx.size() ),
		"ascii.fbx" );
	CHECK( bool(asciiRes) );
	if ( asciiRes ) {
		CHECK( asciiRes.value().provenance.format == ImportFormat::FbxAscii );
		CHECK( asciiRes.value().meshes.size() == 1u && asciiRes.value().meshes[0].indices.size() == 3u );
		CHECK( nearF( asciiRes.value().meshes[0].positions[1].x, 3.f ) );
		CHECK( asciiRes.value().nodes.size() == 1u && nearF( asciiRes.value().nodes[0].translation.y, 2.5f ) );
	}
}

// ============================================================================
// Test 5: Binary Alembic (.abc) Ogawa Archive Importer Proof
// ============================================================================

struct OgawaBuilder {
	std::vector<uint8_t> buf;

	OgawaBuilder() {
		appendStr( buf, "Ogawa" );
		appendU8( buf, 0xFFu ); // frozen
		appendU8( buf, 0x00u );
		appendU8( buf, 0x01u ); // v0.1
		appendU64LE( buf, 0u ); // rootGroupOffset placeholder
	}

	[[nodiscard]] uint64_t writeData( std::span<const uint8_t> payload ) {
		const uint64_t off = buf.size();
		appendU64LE( buf, payload.size() );
		buf.insert( buf.end(), payload.begin(), payload.end() );
		return off | 0x8000000000000000ull;
	}

	[[nodiscard]] uint64_t writeSampleData( std::span<const uint8_t> rawValues ) {
		std::vector<uint8_t> blob( 16u, 0xABu ); // 16-byte Alembic sample digest key
		blob.insert( blob.end(), rawValues.begin(), rawValues.end() );
		return writeData( blob );
	}

	[[nodiscard]] uint64_t writeDims( uint64_t dim0 ) {
		std::vector<uint8_t> d;
		appendU64LE( d, dim0 );
		return writeData( d );
	}

	[[nodiscard]] uint64_t writeGroup( const std::vector<uint64_t>& children ) {
		const uint64_t off = buf.size();
		appendU64LE( buf, children.size() );
		for ( uint64_t c : children ) {
			appendU64LE( buf, c );
		}
		return off;
	}

	void setRootGroup( uint64_t rootOff ) {
		for ( size_t i = 0u; i < 8u; ++i ) {
			buf[8u + i] = static_cast<uint8_t>( ( rootOff >> ( i * 8u ) ) & 0xFFu );
		}
	}
};

void appendAbcPropHeader( std::vector<uint8_t>& hdr, uint8_t propType, uint8_t pod, uint8_t extent,
						  uint32_t nextSamples, uint32_t tsIdx, std::string_view name ) {
	// sizeHint=2 (uint32), hasTimeSampling=1, firstLastChanged=2, mdIndex=0 (empty)
	const uint32_t info = uint32_t( propType & 3u ) | ( 2u << 2u ) | ( uint32_t( pod & 0xFu ) << 4u ) |
						  ( ( propType != 0u ) ? 0x100u : 0u ) | ( 2u << 9u ) |
						  ( uint32_t( extent ) << 12u ) | ( 0u << 20u );
	appendU32LE( hdr, info );
	if ( propType != 0u ) {
		appendU32LE( hdr, nextSamples );
		appendU32LE( hdr, tsIdx );
	}
	appendU32LE( hdr, static_cast<uint32_t>( name.size() ) );
	appendStr( hdr, name );
}

[[nodiscard]] std::vector<uint8_t> buildBinaryAlembicOgawaFixture() {
	OgawaBuilder og;

	// Archive version (1) & file version (10700)
	std::vector<uint8_t> v0, v1;
	appendI32LE( v0, 1 );
	appendI32LE( v1, 10700 );
	const uint64_t archVerData = og.writeData( v0 );
	const uint64_t fileVerData = og.writeData( v1 );

	// TimeSamplings: ts0 = default 0.0, ts1 = 24 fps (0.0, 1/24, ...)
	std::vector<uint8_t> tsBuf;
	appendU32LE( tsBuf, 1u );
	appendF64LE( tsBuf, 0.0 );
	appendU32LE( tsBuf, 1u );
	appendF64LE( tsBuf, 0.0 );
	appendU32LE( tsBuf, 2u );
	appendF64LE( tsBuf, 1.0 / 24.0 );
	appendU32LE( tsBuf, 1u );
	appendF64LE( tsBuf, 0.0 );
	const uint64_t tsData = og.writeData( tsBuf );

	// Indexed MetaData (index 1=Xform, 2=PolyMesh, 3=Curves)
	std::vector<uint8_t> mdBuf;
	auto addMd = [&]( std::string_view s ) {
		appendU32LE( mdBuf, static_cast<uint32_t>( s.size() ) );
		appendStr( mdBuf, s );
	};
	addMd( "schema=AbcGeom_Xform_v3" );
	addMd( "schema=AbcGeom_PolyMesh_v1" );
	addMd( "schema=AbcGeom_Curves_v1" );
	const uint64_t mdData = og.writeData( mdBuf );

	// 1) PolyMesh object ("HeroMesh")
	std::vector<uint8_t> pRaw, fiRaw, fcRaw, nRaw, uvRaw, bndRaw;
	const float pts[12] = { 0, 0, 0, 5, 0, 0, 5, 5, 0, 0, 5, 0 };
	for ( float f : pts ) {
		appendF32LE( pRaw, f );
	}
	for ( int32_t idx : { 0, 1, 2, 3 } ) {
		appendI32LE( fiRaw, idx );
	}
	appendI32LE( fcRaw, 4 );
	for ( int i = 0; i < 4; ++i ) {
		appendF32LE( nRaw, 0.f );
		appendF32LE( nRaw, 0.f );
		appendF32LE( nRaw, 1.f );
	}
	const float uvs[8] = { 0, 0, 1, 0, 1, 1, 0, 1 };
	for ( float f : uvs ) {
		appendF32LE( uvRaw, f );
	}
	for ( double b : { 0.0, 0.0, 0.0, 5.0, 5.0, 0.0 } ) {
		appendF64LE( bndRaw, b );
	}

	const uint64_t pmPGrp = og.writeGroup( { og.writeSampleData( pRaw ), og.writeDims( 4u ) } );
	const uint64_t pmFiGrp = og.writeGroup( { og.writeSampleData( fiRaw ), og.writeDims( 4u ) } );
	const uint64_t pmFcGrp = og.writeGroup( { og.writeSampleData( fcRaw ), og.writeDims( 1u ) } );
	const uint64_t pmNGrp = og.writeGroup( { og.writeSampleData( nRaw ), og.writeDims( 4u ) } );
	const uint64_t pmUvValsGrp = og.writeGroup( { og.writeSampleData( uvRaw ), og.writeDims( 4u ) } );
	std::vector<uint8_t> uvHdr;
	appendAbcPropHeader( uvHdr, 2u, 10u, 2u, 1u, 0u, ".vals" );
	const uint64_t pmUvComp = og.writeGroup( { pmUvValsGrp, og.writeData( uvHdr ) } );
	const uint64_t pmBndGrp = og.writeGroup( { og.writeSampleData( bndRaw ) } );

	std::vector<uint8_t> pmGeomHdr;
	appendAbcPropHeader( pmGeomHdr, 2u, 10u, 3u, 1u, 0u, "P" );
	appendAbcPropHeader( pmGeomHdr, 2u, 6u, 1u, 1u, 0u, ".faceIndices" );
	appendAbcPropHeader( pmGeomHdr, 2u, 6u, 1u, 1u, 0u, ".faceCounts" );
	appendAbcPropHeader( pmGeomHdr, 2u, 10u, 3u, 1u, 0u, "N" );
	appendAbcPropHeader( pmGeomHdr, 0u, 0u, 0u, 0u, 0u, "uv" );
	appendAbcPropHeader( pmGeomHdr, 1u, 11u, 6u, 1u, 0u, ".selfBnds" );
	const uint64_t pmGeomComp =
		og.writeGroup( { pmPGrp, pmFiGrp, pmFcGrp, pmNGrp, pmUvComp, pmBndGrp, og.writeData( pmGeomHdr ) } );
	std::vector<uint8_t> pmRootPropHdr;
	appendAbcPropHeader( pmRootPropHdr, 0u, 0u, 0u, 0u, 0u, ".geom" );
	const uint64_t pmRootProp = og.writeGroup( { pmGeomComp, og.writeData( pmRootPropHdr ) } );
	const uint64_t pmObjGrp = og.writeGroup( { pmRootProp, og.writeData( {} ) } );

	// 2) Curves object ("HairGroom")
	std::vector<uint8_t> cpRaw, nvRaw, wdRaw, knRaw;
	const float cpts[15] = { 0, 0, 0, 0, 1, 0, 0, 2, 0, 1, 0, 0, 1, 1, 0 };
	for ( float f : cpts ) {
		appendF32LE( cpRaw, f );
	}
	appendI32LE( nvRaw, 3 );
	appendI32LE( nvRaw, 2 );
	for ( float w : { 0.08f, 0.05f, 0.02f, 0.08f, 0.03f } ) {
		appendF32LE( wdRaw, w );
	}
	for ( float k : { 0.f, 0.f, 0.5f, 1.f, 1.f } ) {
		appendF32LE( knRaw, k );
	}
	const uint64_t cvPGrp = og.writeGroup( { og.writeSampleData( cpRaw ), og.writeDims( 5u ) } );
	const uint64_t cvNvGrp = og.writeGroup( { og.writeSampleData( nvRaw ), og.writeDims( 2u ) } );
	const uint64_t cvWdGrp = og.writeGroup( { og.writeSampleData( wdRaw ), og.writeDims( 5u ) } );
	const uint64_t cvKnGrp = og.writeGroup( { og.writeSampleData( knRaw ), og.writeDims( 5u ) } );

	std::vector<uint8_t> cvGeomHdr;
	appendAbcPropHeader( cvGeomHdr, 2u, 10u, 3u, 1u, 0u, "P" );
	appendAbcPropHeader( cvGeomHdr, 2u, 6u, 1u, 1u, 0u, "nVertices" );
	appendAbcPropHeader( cvGeomHdr, 2u, 10u, 1u, 1u, 0u, "width" );
	appendAbcPropHeader( cvGeomHdr, 2u, 10u, 1u, 1u, 0u, ".knots" );
	const uint64_t cvGeomComp =
		og.writeGroup( { cvPGrp, cvNvGrp, cvWdGrp, cvKnGrp, og.writeData( cvGeomHdr ) } );
	std::vector<uint8_t> cvRootPropHdr;
	appendAbcPropHeader( cvRootPropHdr, 0u, 0u, 0u, 0u, 0u, ".geom" );
	const uint64_t cvRootProp = og.writeGroup( { cvGeomComp, og.writeData( cvRootPropHdr ) } );
	const uint64_t cvObjGrp = og.writeGroup( { cvRootProp, og.writeData( {} ) } );

	// 3) Parent Xform object ("RigRoot") with 2 time-sampled translations!
	std::vector<uint8_t> opsRaw = { 0x10u }; // opType 1 = Translate
	std::vector<uint8_t> xfVal0, xfVal1;
	for ( double d : { 1.0, 2.0, 3.0 } ) {
		appendF64LE( xfVal0, d );
	}
	for ( double d : { 4.0, 5.0, 6.0 } ) {
		appendF64LE( xfVal1, d );
	}
	const uint64_t xfOpsGrp = og.writeGroup( { og.writeSampleData( opsRaw ) } );
	const uint64_t xfValsGrp = og.writeGroup( { og.writeSampleData( xfVal0 ), og.writeSampleData( xfVal1 ) } );
	std::vector<uint8_t> xfHdr;
	appendAbcPropHeader( xfHdr, 1u, 1u, 1u, 1u, 0u, ".ops" );
	appendAbcPropHeader( xfHdr, 1u, 11u, 3u, 2u, 1u, ".vals" ); // 2 samples on ts1 (24fps)
	const uint64_t xfComp = og.writeGroup( { xfOpsGrp, xfValsGrp, og.writeData( xfHdr ) } );
	std::vector<uint8_t> xfRootPropHdr;
	appendAbcPropHeader( xfRootPropHdr, 0u, 0u, 0u, 0u, 0u, ".xform" );
	const uint64_t xfRootProp = og.writeGroup( { xfComp, og.writeData( xfRootPropHdr ) } );

	std::vector<uint8_t> xfChildHdrs;
	appendU32LE( xfChildHdrs, 8u );
	appendStr( xfChildHdrs, "HeroMesh" );
	appendU8( xfChildHdrs, 2u ); // PolyMesh metadata
	appendU32LE( xfChildHdrs, 9u );
	appendStr( xfChildHdrs, "HairGroom" );
	appendU8( xfChildHdrs, 3u ); // Curves metadata
	const uint64_t xfObjGrp = og.writeGroup( { xfRootProp, pmObjGrp, cvObjGrp, og.writeData( xfChildHdrs ) } );

	// Root object "/"
	const uint64_t rootObjProp = og.writeGroup( { og.writeData( {} ) } );
	std::vector<uint8_t> rootChildHdrs;
	appendU32LE( rootChildHdrs, 7u );
	appendStr( rootChildHdrs, "RigRoot" );
	appendU8( rootChildHdrs, 1u ); // Xform metadata
	const uint64_t rootObjGrp = og.writeGroup( { rootObjProp, xfObjGrp, og.writeData( rootChildHdrs ) } );

	const uint64_t archiveRoot =
		og.writeGroup( { archVerData, fileVerData, rootObjGrp, tsData, mdData } );
	og.setRootGroup( archiveRoot );
	return og.buf;
}

void testAlembicOgawaImporter( const StandardAssetImportersConfig& cfg ) {
	std::cout << "[Test 5] Binary Alembic (.abc) Ogawa archive importer...\n";
	StandardAssetImporter importer( cfg );

	const auto abcBytes = buildBinaryAlembicOgawaFixture();
	CHECK( StandardAssetImporter::detectFormat( abcBytes ) == ImportFormat::AlembicOgawa );
	auto res = importer.importBytes( abcBytes, "character.abc" );
	CHECK( bool(res) );
	if ( !res ) {
		std::cerr << "  Alembic error: " << res.error().formatError() << "\n";
		return;
	}
	const auto& sc = res.value();
	CHECK( sc.provenance.format == ImportFormat::AlembicOgawa );
	CHECK( sc.meshes.size() == 1u );
	if ( !sc.meshes.empty() ) {
		const auto& m = sc.meshes[0];
		CHECK( m.name == "HeroMesh" );
		CHECK( m.positions.size() == 4u && nearF( m.positions[2].x, 5.f ) && nearF( m.positions[2].y, 5.f ) );
		CHECK( m.indices.size() == 6u );
		CHECK( m.normals.size() == 4u && nearF( m.normals[0].z, 1.f ) );
		CHECK( m.uv0.size() == 4u && nearF( m.uv0[2].x, 1.f ) && nearF( m.uv0[2].y, 1.f ) );
		CHECK( m.bounds.valid && nearF( m.bounds.max.x, 5.f ) );
	}
	CHECK( sc.hairGrooms.size() == 1u );
	if ( !sc.hairGrooms.empty() ) {
		const auto& g = sc.hairGrooms[0];
		CHECK( g.name == "HairGroom" );
		CHECK( g.controlPoints.size() == 5u && nearF( g.controlPoints[2].y, 2.f ) );
		CHECK( g.curveVertexCounts.size() == 2u && g.curveVertexCounts[0] == 3u && g.curveVertexCounts[1] == 2u );
		CHECK( g.widths.size() == 5u && nearF( g.widths[0], 0.08f ) );
		CHECK( g.knots.size() == 5u && nearF( g.knots[2], 0.5f ) );
	}
	CHECK( sc.nodes.size() == 3u );
	CHECK( sc.nodes[0].name == "RigRoot" && nearF( sc.nodes[0].translation.x, 1.f ) &&
		   nearF( sc.nodes[0].translation.z, 3.f ) );
	CHECK( sc.animations.size() == 1u && sc.animations[0].channels.size() == 1u );
	if ( !sc.animations.empty() && !sc.animations[0].channels.empty() ) {
		const auto& ch = sc.animations[0].channels[0];
		CHECK( ch.times.size() == 2u && nearF( ch.times[1], 1.f / 24.f, 1e-3f ) );
		CHECK( ch.values.size() == 6u && nearF( ch.values[3], 4.f ) && nearF( ch.values[5], 6.f ) );
	}
}

// ============================================================================
// Test 6: Malformed / Truncated / Corrupt / Over-Limit Negative Controls
// ============================================================================

void testImporterNegativeControls( const StandardAssetImportersConfig& cfg ) {
	std::cout << "[Test 6] Asset importer malformed/truncated/corrupt/over-limit negative controls...\n";
	StandardAssetImporter importer( cfg );

	// Empty & unknown magic
	{
		auto rEmpty = importer.importBytes( {}, "empty.glb" );
		CHECK( !rEmpty && rEmpty.error().code == ImportErrorCode::TruncatedData );
		const std::array<uint8_t, 8> junk = { 0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02, 0x03, 0x04 };
		auto rJunk = importer.importBytes( junk, "unknown.bin" );
		CHECK( !rJunk && rJunk.error().code == ImportErrorCode::UnsupportedFormat );
	}
	// GLB truncated & chunk overflow
	{
		auto glb = buildTestGlbFixture();
		auto rTrunc = importer.importBytes( std::span<const uint8_t>( glb.data(), 16u ), "trunc.glb" );
		CHECK( !rTrunc && rTrunc.error().code == ImportErrorCode::TruncatedData );
		auto rCut = importer.importBytes( std::span<const uint8_t>( glb.data(), glb.size() / 2u ), "cut.glb" );
		CHECK( !rCut && rCut.error().code == ImportErrorCode::TruncatedData );

		// Enforce configured vertex limit!
		StandardAssetImportersConfig strictCfg = cfg;
		strictCfg.maxVerticesPerMesh = 2u;
		StandardAssetImporter strictImp( strictCfg );
		auto rLim = strictImp.importBytes( glb, "over_limit.glb" );
		CHECK( !rLim && rLim.error().code == ImportErrorCode::LimitExceeded );
	}
	// USDC truncated & corrupt LZ4
	{
		auto usdc = buildBinaryUsdCrateFixture();
		auto rTrunc = importer.importBytes( std::span<const uint8_t>( usdc.data(), 40u ), "trunc.usdc" );
		CHECK( !rTrunc && rTrunc.error().code == ImportErrorCode::TruncatedData );
		auto corrupt = usdc;
		// Corrupt TOC offset beyond file end
		corrupt[16] = 0xFFu;
		corrupt[17] = 0xFFu;
		corrupt[18] = 0xFFu;
		auto rBad = importer.importBytes( corrupt, "bad.usdc" );
		CHECK( !rBad && rBad.error().code == ImportErrorCode::CorruptData );
		// Corrupt USDZ missing EOCD
		const std::array<uint8_t, 32> badZip = { 'P', 'K', 0x03, 0x04, 0, 0, 0, 0 };
		auto rZip = importer.importBytes( badZip, "bad.usdz" );
		CHECK( !rZip && rZip.error().code == ImportErrorCode::BadMagic );
	}
	// FBX truncated & corrupt zlib stream
	{
		auto fbx = buildBinaryFbx75Fixture();
		auto rTrunc = importer.importBytes( std::span<const uint8_t>( fbx.data(), 20u ), "trunc.fbx" );
		CHECK( !rTrunc && rTrunc.error().code == ImportErrorCode::TruncatedData );
		auto rCut = importer.importBytes( std::span<const uint8_t>( fbx.data(), 80u ), "cut.fbx" );
		CHECK( !rCut );
	}
	// Alembic Ogawa truncated, unfrozen, OOB root
	{
		auto abc = buildBinaryAlembicOgawaFixture();
		auto rTrunc = importer.importBytes( std::span<const uint8_t>( abc.data(), 10u ), "trunc.abc" );
		CHECK( !rTrunc && rTrunc.error().code == ImportErrorCode::TruncatedData );
		auto unfrozen = abc;
		unfrozen[5] = 0x00u;
		auto rUnf = importer.importBytes( unfrozen, "unfrozen.abc" );
		CHECK( !rUnf && rUnf.error().code == ImportErrorCode::CorruptData );
		auto badRoot = abc;
		badRoot[8] = 0xFFu;
		badRoot[9] = 0xFFu;
		badRoot[10] = 0xFFu;
		auto rOob = importer.importBytes( badRoot, "oob.abc" );
		CHECK( !rOob && rOob.error().code == ImportErrorCode::CorruptData );
	}
}

// ============================================================================
// Test 7: WAV / RIFF Decoder Proof (16-bit, 24-bit, Float32, Extensible, smpl)
// ============================================================================

[[nodiscard]] std::vector<uint8_t> buildWavFile( uint16_t formatTag, uint16_t channels, uint32_t sampleRate,
												 uint16_t bitsPerSample, std::span<const uint8_t> pcmBytes,
												 bool addJunkAndSmpl, bool extensible ) {
	std::vector<uint8_t> body;
	appendStr( body, "WAVE" );

	if ( addJunkAndSmpl ) {
		appendStr( body, "JUNK" );
		appendU32LE( body, 5u ); // odd size to verify 2-byte word alignment pad skipping!
		body.insert( body.end(), 5u, 0xAAu );
		appendU8( body, 0u ); // pad byte
	}

	// fmt chunk
	appendStr( body, "fmt " );
	const uint32_t fmtSz = extensible ? 40u : 16u;
	appendU32LE( body, fmtSz );
	appendU16LE( body, extensible ? 0xFFFEu : formatTag );
	appendU16LE( body, channels );
	appendU32LE( body, sampleRate );
	const uint16_t blockAlign = static_cast<uint16_t>( channels * ( bitsPerSample / 8u ) );
	appendU32LE( body, sampleRate * blockAlign );
	appendU16LE( body, blockAlign );
	appendU16LE( body, bitsPerSample );
	if ( extensible ) {
		appendU16LE( body, 22u );
		appendU16LE( body, bitsPerSample );
		appendU32LE( body, ( channels == 2u ) ? 3u : 4u );
		static constexpr std::array<uint8_t, 16> kPcmGuid = { 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00,
															  0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71 };
		static constexpr std::array<uint8_t, 16> kFltGuid = { 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00,
															  0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71 };
		const auto& g = ( formatTag == 3u ) ? kFltGuid : kPcmGuid;
		body.insert( body.end(), g.begin(), g.end() );
	}

	if ( addJunkAndSmpl ) {
		appendStr( body, "smpl" );
		appendU32LE( body, 36u + 24u );
		for ( int i = 0; i < 7; ++i ) {
			appendU32LE( body, 0u );
		}
		appendU32LE( body, 1u ); // 1 loop
		appendU32LE( body, 0u );
		// Loop struct (24 B)
		appendU32LE( body, 42u ); // cueId
		appendU32LE( body, 0u );  // forward loop
		appendU32LE( body, 4u );  // startFrame
		appendU32LE( body, 12u ); // endFrame
		appendU32LE( body, 0u );  // fraction
		appendU32LE( body, 0u );  // infinite playCount
	}

	appendStr( body, "data" );
	appendU32LE( body, static_cast<uint32_t>( pcmBytes.size() ) );
	body.insert( body.end(), pcmBytes.begin(), pcmBytes.end() );

	std::vector<uint8_t> wav;
	appendStr( wav, "RIFF" );
	appendU32LE( wav, static_cast<uint32_t>( body.size() ) );
	wav.insert( wav.end(), body.begin(), body.end() );
	return wav;
}

void testWavDecoder( const AudioCodecsConfig& cfg ) {
	std::cout << "[Test 7] Native WAV/RIFF decoder (16-bit, 24-bit, float32, Extensible, smpl)...\n";
	AudioCodecDecoder dec( cfg );

	// 16-bit stereo PCM + JUNK + smpl loop point
	std::vector<int16_t> s16 = { 0, 16384, -16384, 32767, -32768, 1234, -5678, 8192 };
	std::vector<uint8_t> raw16;
	for ( int16_t v : s16 ) {
		appendI16LE( raw16, v );
	}
	const auto wav16 = buildWavFile( 1u, 2u, 48000u, 16u, raw16, true, false );
	auto r16 = dec.decodeBytes( wav16, "s16.wav" );
	CHECK( bool(r16) );
	if ( r16 ) {
		CHECK( r16.value().info.sampleRateHz == 48000u && r16.value().info.channels == 2u &&
			   r16.value().frameCount() == 4u );
		CHECK( r16.value().info.loopPoints.size() == 1u && r16.value().info.loopPoints[0].startFrame == 4u &&
			   r16.value().info.loopPoints[0].endFrame == 12u );
		for ( size_t i = 0u; i < s16.size(); ++i ) {
			CHECK( r16.value().interleavedPcm[i] == static_cast<float>( s16[i] ) / 32768.0f );
		}
	}

	// 24-bit mono PCM (bit-exact!)
	std::vector<int32_t> s24 = { 0, 4194304, -4194304, 8388607, -8388608 };
	std::vector<uint8_t> raw24;
	for ( int32_t v : s24 ) {
		raw24.push_back( static_cast<uint8_t>( v & 0xFF ) );
		raw24.push_back( static_cast<uint8_t>( ( v >> 8 ) & 0xFF ) );
		raw24.push_back( static_cast<uint8_t>( ( v >> 16 ) & 0xFF ) );
	}
	const auto wav24 = buildWavFile( 1u, 1u, 44100u, 24u, raw24, false, false );
	auto r24 = dec.decodeBytes( wav24, "s24.wav" );
	CHECK( bool(r24) );
	if ( r24 ) {
		CHECK( r24.value().info.bitsPerSample == 24u && r24.value().frameCount() == 5u );
		for ( size_t i = 0u; i < s24.size(); ++i ) {
			CHECK( r24.value().interleavedPcm[i] == static_cast<float>( s24[i] ) / 8388608.0f );
		}
	}

	// Float32 WAVE_FORMAT_EXTENSIBLE
	std::vector<float> f32 = { -1.0f, -0.25f, 0.0f, 0.375f, 0.75f, 1.0f };
	std::vector<uint8_t> rawF32;
	for ( float f : f32 ) {
		appendF32LE( rawF32, f );
	}
	const auto wavF32 = buildWavFile( 3u, 2u, 48000u, 32u, rawF32, false, true );
	auto rF32 = dec.decodeBytes( wavF32, "f32_ext.wav" );
	CHECK( bool(rF32) );
	if ( rF32 ) {
		CHECK( rF32.value().frameCount() == 3u );
		for ( size_t i = 0u; i < f32.size(); ++i ) {
			CHECK( rF32.value().interleavedPcm[i] == f32[i] );
		}
	}

	// Negative control: truncated WAV
	auto rBad = dec.decodeBytes( std::span<const uint8_t>( wav16.data(), 18u ), "bad.wav" );
	CHECK( !rBad && rBad.error().code == AudioCodecErrorCode::TruncatedData );
}

// ============================================================================
// Test 8: Complete RFC 9639 Lossless FLAC Proof (All 4 Subframes + Stereo + CRC)
// ============================================================================

class FlacBitWriter {
	std::vector<uint8_t> bytes_{};
	uint8_t curByte_ = 0u;
	uint32_t bitsInCur_ = 0u;

public:
	void writeBits( uint64_t val, uint32_t count ) {
		for ( uint32_t i = 0u; i < count; ++i ) {
			const uint32_t shift = count - 1u - i;
			const uint8_t bit = static_cast<uint8_t>( ( val >> shift ) & 1ull );
			curByte_ = static_cast<uint8_t>( ( curByte_ << 1u ) | bit );
			++bitsInCur_;
			if ( bitsInCur_ == 8u ) {
				bytes_.push_back( curByte_ );
				curByte_ = 0u;
				bitsInCur_ = 0u;
			}
		}
	}

	void writeSignedBits( int64_t val, uint32_t count ) {
		const uint64_t mask = ( count == 64u ) ? ~0ull : ( ( 1ull << count ) - 1ull );
		writeBits( static_cast<uint64_t>( val ) & mask, count );
	}

	void writeRiceResidual( int64_t s, uint32_t rp ) {
		const uint64_t u = ( s >= 0 ) ? ( static_cast<uint64_t>( s ) << 1u )
									  : ( ( static_cast<uint64_t>( -s ) << 1u ) - 1ull );
		const uint64_t q = u >> rp;
		const uint64_t r = u & ( ( 1ull << rp ) - 1ull );
		for ( uint64_t i = 0u; i < q; ++i ) {
			writeBits( 0u, 1u );
		}
		writeBits( 1u, 1u );
		writeBits( r, rp );
	}

	void alignZeroPad() {
		if ( bitsInCur_ > 0u ) {
			writeBits( 0u, 8u - bitsInCur_ );
		}
	}

	[[nodiscard]] const std::vector<uint8_t>& bytes() const noexcept { return bytes_; }
};

struct FlacTestBundle {
	std::vector<uint8_t> flacBytes;
	std::vector<int32_t> expectedInterleavedI32;
	size_t frame1HeaderByteOffset = 0u;
	size_t frame2PayloadByteOffset = 0u;
};

[[nodiscard]] FlacTestBundle buildRfc9639FlacTestStream() {
	FlacTestBundle out{};
	constexpr uint32_t kBlock = 16u;
	constexpr uint32_t kSr = 48000u;
	constexpr uint32_t kCh = 2u;
	constexpr uint32_t kBps = 16u;
	constexpr uint32_t kTotalFrames = kBlock * 3u;

	// Stream marker + STREAMINFO (34 bytes, isLast = 1)
	appendStr( out.flacBytes, "fLaC" );
	appendU8( out.flacBytes, 0x80u ); // isLast=1, type=0 (STREAMINFO)
	appendU8( out.flacBytes, 0x00u );
	appendU8( out.flacBytes, 0x00u );
	appendU8( out.flacBytes, 34u );
	FlacBitWriter si;
	si.writeBits( kBlock, 16u );	   // minBlockSize
	si.writeBits( kBlock, 16u );	   // maxBlockSize
	si.writeBits( 0u, 24u );		   // minFrameSize
	si.writeBits( 0u, 24u );		   // maxFrameSize
	si.writeBits( kSr, 20u );		   // sampleRate
	si.writeBits( kCh - 1u, 3u );	   // channels - 1
	si.writeBits( kBps - 1u, 5u );	   // bps - 1
	si.writeBits( kTotalFrames, 36u ); // totalSamples
	for ( int i = 0; i < 16; ++i ) {
		si.writeBits( 0u, 8u ); // MD5
	}
	out.flacBytes.insert( out.flacBytes.end(), si.bytes().begin(), si.bytes().end() );

	auto appendFrame = [&]( uint32_t frameIdx, uint32_t chAssign, auto&& writeSubframesFn ) {
		FlacBitWriter fw;
		fw.writeBits( 0x3FFEu, 14u ); // sync
		fw.writeBits( 0u, 1u );		  // reserved
		fw.writeBits( 0u, 1u );		  // fixed blocksize
		fw.writeBits( 6u, 4u );		  // uncommon 8-bit blocksize
		fw.writeBits( 10u, 4u );	  // 48000 Hz
		fw.writeBits( chAssign, 4u ); // channel assignment
		fw.writeBits( 4u, 3u );		  // 16-bit
		fw.writeBits( 0u, 1u );		  // reserved
		fw.writeBits( frameIdx, 8u ); // UTF-8 single-byte frame number (< 128)
		fw.writeBits( kBlock - 1u, 8u );
		const uint8_t crc8 = codec_detail::flacCrc8( fw.bytes() );
		fw.writeBits( crc8, 8u );
		writeSubframesFn( fw );
		fw.alignZeroPad();
		const uint16_t crc16 = codec_detail::flacCrc16( fw.bytes() );
		fw.writeBits( crc16, 16u );
		out.flacBytes.insert( out.flacBytes.end(), fw.bytes().begin(), fw.bytes().end() );
	};

	// Frame 0: Independent stereo (chAssign=1): Ch0=CONSTANT(-12345), Ch1=VERBATIM
	{
		std::array<int32_t, kBlock> L{}, R{};
		for ( uint32_t i = 0u; i < kBlock; ++i ) {
			L[i] = -12345;
			R[i] = static_cast<int32_t>( -30000 + static_cast<int32_t>( i ) * 4000 );
			out.expectedInterleavedI32.push_back( L[i] );
			out.expectedInterleavedI32.push_back( R[i] );
		}
		appendFrame( 0u, 1u, [&]( FlacBitWriter& fw ) {
			// Subframe 0: CONSTANT (0b000000), wasted=0
			fw.writeBits( 0u, 1u );
			fw.writeBits( 0u, 6u );
			fw.writeBits( 0u, 1u );
			fw.writeSignedBits( L[0], 16u );
			// Subframe 1: VERBATIM (0b000001), wasted=0
			fw.writeBits( 0u, 1u );
			fw.writeBits( 1u, 6u );
			fw.writeBits( 0u, 1u );
			for ( uint32_t i = 0u; i < kBlock; ++i ) {
				fw.writeSignedBits( R[i], 16u );
			}
		} );
	}

	// Frame 1: Mid-Side stereo (chAssign=10): Ch0(Mid)=FIXED order 2 + Rice, Ch1(Side, 17b)=FIXED order 1 + Rice
	out.frame1HeaderByteOffset = out.flacBytes.size();
	{
		std::array<int32_t, kBlock> L{}, R{}, M{}, S{};
		for ( uint32_t i = 0u; i < kBlock; ++i ) {
			const int32_t ii = static_cast<int32_t>( i );
			L[i] = 1000 + ii * 150 + ( ( i & 1u ) ? 17 : -9 );
			R[i] = -500 + ii * 120 + ( ( i & 1u ) ? -4 : 12 );
			S[i] = L[i] - R[i];
			M[i] = ( L[i] + R[i] ) >> 1;
			out.expectedInterleavedI32.push_back( L[i] );
			out.expectedInterleavedI32.push_back( R[i] );
		}
		appendFrame( 1u, 10u, [&]( FlacBitWriter& fw ) {
			// Subframe 0 (Mid, 16-bit): FIXED order 2 (subType = 8 + 2 = 10), Rice method 0, partOrder=1 (2 parts)
			fw.writeBits( 0u, 1u );
			fw.writeBits( 10u, 6u );
			fw.writeBits( 0u, 1u );
			fw.writeSignedBits( M[0], 16u );
			fw.writeSignedBits( M[1], 16u );
			fw.writeBits( 0u, 2u ); // Rice
			fw.writeBits( 1u, 4u ); // 2 partitions of 8 samples
			// Partition 0 (6 samples: i=2..7), rp=7
			fw.writeBits( 7u, 4u );
			for ( uint32_t i = 2u; i < 8u; ++i ) {
				fw.writeRiceResidual( int64_t( M[i] ) - ( 2 * int64_t( M[i - 1u] ) - int64_t( M[i - 2u] ) ), 7u );
			}
			// Partition 1 (8 samples: i=8..15), rp=7
			fw.writeBits( 7u, 4u );
			for ( uint32_t i = 8u; i < kBlock; ++i ) {
				fw.writeRiceResidual( int64_t( M[i] ) - ( 2 * int64_t( M[i - 1u] ) - int64_t( M[i - 2u] ) ), 7u );
			}

			// Subframe 1 (Side, 17-bit!): FIXED order 1 (subType = 8 + 1 = 9), Rice method 0, partOrder=0
			fw.writeBits( 0u, 1u );
			fw.writeBits( 9u, 6u );
			fw.writeBits( 0u, 1u );
			fw.writeSignedBits( S[0], 17u );
			fw.writeBits( 0u, 2u ); // Rice
			fw.writeBits( 0u, 4u ); // 1 partition
			fw.writeBits( 7u, 4u ); // rp=7
			for ( uint32_t i = 1u; i < kBlock; ++i ) {
				fw.writeRiceResidual( int64_t( S[i] ) - int64_t( S[i - 1u] ), 7u );
			}
		} );
	}

	// Frame 2: Left-Side stereo (chAssign=8):
	//   Ch0(Left, 16-bit) = LPC order 4 + Rice2 (part0=Rice2, part1=Escape!)
	//   Ch1(Side, 17-bit) = FIXED order 0 + Wasted bits = 2!
	out.frame2PayloadByteOffset = out.flacBytes.size() + 10u;
	{
		std::array<int32_t, kBlock> L{}, R{}, S{};
		for ( uint32_t i = 0u; i < kBlock; ++i ) {
			const int32_t ii = static_cast<int32_t>( i );
			L[i] = static_cast<int32_t>( 4000.0 * std::sin( 0.4 * double( ii ) ) );
			const int32_t sideMultipleOf4 = ( 200 - ii * 25 ) * 4;
			S[i] = sideMultipleOf4;
			R[i] = L[i] - S[i];
			out.expectedInterleavedI32.push_back( L[i] );
			out.expectedInterleavedI32.push_back( R[i] );
		}
		appendFrame( 2u, 8u, [&]( FlacBitWriter& fw ) {
			// Subframe 0 (Left, 16-bit): LPC order 4 -> subType = 32 + (4 - 1) = 35
			constexpr std::array<int64_t, 4> coefs = { 1024, -256, 128, -64 };
			fw.writeBits( 0u, 1u );
			fw.writeBits( 35u, 6u );
			fw.writeBits( 0u, 1u );
			for ( uint32_t i = 0u; i < 4u; ++i ) {
				fw.writeSignedBits( L[i], 16u );
			}
			fw.writeBits( 11u, 4u );	  // qlpPrecision = 12 bits
			fw.writeSignedBits( 10, 5u ); // qlpShift = 10
			for ( int64_t c : coefs ) {
				fw.writeSignedBits( c, 12u );
			}
			fw.writeBits( 1u, 2u ); // Rice2 (5-bit param, escape=31)
			fw.writeBits( 1u, 4u ); // 2 partitions (8 samples each)
			// Part 0: 4 residuals (i=4..7), rp=10
			fw.writeBits( 10u, 5u );
			for ( uint32_t i = 4u; i < 8u; ++i ) {
				const int64_t pred = ( coefs[0] * L[i - 1u] + coefs[1] * L[i - 2u] + coefs[2] * L[i - 3u] +
									   coefs[3] * L[i - 4u] ) >>
									 10;
				fw.writeRiceResidual( int64_t( L[i] ) - pred, 10u );
			}
			// Part 1: ESCAPE partition (riceParam=31, rawBits=16) for i=8..15
			fw.writeBits( 31u, 5u );
			fw.writeBits( 16u, 5u );
			for ( uint32_t i = 8u; i < kBlock; ++i ) {
				const int64_t pred = ( coefs[0] * L[i - 1u] + coefs[1] * L[i - 2u] + coefs[2] * L[i - 3u] +
									   coefs[3] * L[i - 4u] ) >>
									 10;
				fw.writeSignedBits( int64_t( L[i] ) - pred, 16u );
			}

			// Subframe 1 (Side, 17-bit, wastedBits=2 -> effBps=15): FIXED order 0 (subType = 8)
			fw.writeBits( 0u, 1u );
			fw.writeBits( 8u, 6u );
			fw.writeBits( 1u, 1u ); // wastedFlag = 1
			fw.writeBits( 0u, 1u ); // unary 0 -> z=1 -> wastedBits = 2
			fw.writeBits( 1u, 1u );
			fw.writeBits( 0u, 2u ); // Rice
			fw.writeBits( 0u, 4u ); // 1 partition
			fw.writeBits( 8u, 4u ); // rp=8
			for ( uint32_t i = 0u; i < kBlock; ++i ) {
				fw.writeRiceResidual( int64_t( S[i] ) >> 2, 8u );
			}
		} );
	}

	return out;
}

void testFlacLosslessDecoder( const AudioCodecsConfig& cfg ) {
	std::cout << "[Test 8] RFC 9639 lossless FLAC decoder (CONSTANT/VERBATIM/FIXED/LPC + Rice/Rice2 + Mid-Side/Left-Side + CRC)...\n";
	AudioCodecDecoder dec( cfg );
	const auto bundle = buildRfc9639FlacTestStream();
	CHECK( AudioCodecDecoder::detectFormat( bundle.flacBytes ) == AudioContainerFormat::Flac );

	std::vector<int32_t> bitExactI32;
	auto res = dec.decodeBytes( bundle.flacBytes, "lossless.flac", &bitExactI32 );
	CHECK( bool(res) );
	if ( !res ) {
		std::cerr << "  FLAC decode error: " << res.error().formatError() << "\n";
		return;
	}
	const auto& buf = res.value();
	CHECK( buf.info.sampleRateHz == 48000u && buf.info.channels == 2u && buf.info.bitsPerSample == 16u );
	CHECK( buf.frameCount() == 48u );
	CHECK( bitExactI32.size() == bundle.expectedInterleavedI32.size() );
	for ( size_t i = 0u; i < std::min( bitExactI32.size(), bundle.expectedInterleavedI32.size() ); ++i ) {
		CHECK( bitExactI32[i] == bundle.expectedInterleavedI32[i] );
		const float expF = static_cast<float>( bundle.expectedInterleavedI32[i] ) / 32768.0f;
		CHECK( buf.interleavedPcm[i] == expF );
	}

	// Negative control 1: flip 1 bit in Frame 1 header -> CRC-8 rejection!
	{
		auto corruptHdr = bundle.flacBytes;
		corruptHdr[bundle.frame1HeaderByteOffset + 3u] ^= 0x10u;
		auto rCrc8 = dec.decodeBytes( corruptHdr, "bad_crc8.flac" );
		CHECK( !rCrc8 && rCrc8.error().code == AudioCodecErrorCode::CorruptCrc );
	}
	// Negative control 2: flip 1 bit in Frame 2 payload -> CRC-16 rejection!
	{
		auto corruptPay = bundle.flacBytes;
		corruptPay[corruptPay.size() - 4u] ^= 0x01u;
		auto rCrc16 = dec.decodeBytes( corruptPay, "bad_crc16.flac" );
		CHECK( !rCrc16 && rCrc16.error().code == AudioCodecErrorCode::CorruptCrc );
	}
}

// ============================================================================
// Test 9: Apple AudioToolbox (CAF/ALAC & M4A/AAC) + Zero-Alloc Streaming Ring
//         + AudioStreamDecoder.hpp Integration Proof
// ============================================================================

[[nodiscard]] double goertzelMagnitude( std::span<const float> interleaved, uint32_t channels,
										uint32_t channelIdx, double targetHz, double sampleRateHz ) noexcept {
	const size_t n = interleaved.size() / channels;
	double re = 0.0, im = 0.0;
	const double w = 6.28318530717958647692 * targetHz / sampleRateHz;
	for ( size_t i = 0u; i < n; ++i ) {
		const double x = static_cast<double>( interleaved[i * channels + channelIdx] );
		re += x * std::cos( w * double( i ) );
		im -= x * std::sin( w * double( i ) );
	}
	return 2.0 * std::hypot( re, im ) / double( std::max<size_t>( 1u, n ) );
}

void testAppleAudioToolboxAndZeroAllocStreaming( const AudioCodecsConfig& cfg ) {
	std::cout << "[Test 9] Apple AudioToolbox (ALAC CAF + AAC M4A) + 0-alloc streaming ring + AudioStreamDecoder...\n";
	AudioCodecDecoder dec( cfg );

	constexpr uint32_t kSr = 48000u;
	constexpr uint32_t kCh = 2u;
	constexpr uint32_t kFrames = 12000u; // 250 ms
	std::vector<float> sineStereo( size_t( kFrames ) * kCh, 0.0f );
	for ( uint32_t f = 0u; f < kFrames; ++f ) {
		const double t = double( f ) / double( kSr );
		sineStereo[size_t( f ) * 2u + 0u] = static_cast<float>( 0.5 * std::sin( 2.0 * M_PI * 440.0 * t ) );
		sineStereo[size_t( f ) * 2u + 1u] = static_cast<float>( 0.5 * std::sin( 2.0 * M_PI * 880.0 * t ) );
	}

	const std::string pidStr = std::to_string( static_cast<long>( ::getpid() ) );
	const std::filesystem::path cafPath = "/tmp/orra_codec_test_alac_" + pidStr + ".caf";
	const std::filesystem::path m4aPath = "/tmp/orra_codec_test_aac_" + pidStr + ".m4a";

#if defined( __APPLE__ )
	// 9A: Generate & decode lossless ALAC inside CAF via ExtAudioFileOpenURL + AudioFileOpenWithCallbacks!
	auto wCaf = codec_detail::writeAppleAudioFile( cafPath, kAudioFileCAFType, kAudioFormatAppleLossless, kSr,
												   kCh, sineStereo );
	CHECK( bool(wCaf) );
	if ( !wCaf ) {
		std::cerr << "  ALAC CAF encode error: " << wCaf.error().formatError() << "\n";
	} else {
		auto rCafFile = dec.decodeFile( cafPath );
		CHECK( bool(rCafFile) );
		if ( rCafFile ) {
			const auto& b = rCafFile.value();
			CHECK( b.info.sampleRateHz == kSr && b.info.channels == kCh );
			CHECK( b.frameCount() == kFrames );
			float maxErr = 0.0f;
			for ( size_t i = 0u; i < std::min( b.interleavedPcm.size(), sineStereo.size() ); ++i ) {
				maxErr = std::max( maxErr, std::fabs( b.interleavedPcm[i] - sineStereo[i] ) );
			}
			CHECK( maxErr < 1e-4f ); // 16-bit ALAC quantization accuracy
		}

		// Also verify in-memory AudioFileOpenWithCallbacks + ExtAudioFileWrapAudioFileID path!
		std::ifstream ifs( cafPath, std::ios::binary );
		std::vector<uint8_t> cafBytes( ( std::istreambuf_iterator<char>( ifs ) ),
									   std::istreambuf_iterator<char>() );
		auto rCafMem = dec.decodeBytes( cafBytes, "alac.caf" );
		CHECK( bool(rCafMem) && rCafMem.value().frameCount() == kFrames );
	}

	// 9B: Generate & decode AAC inside M4A via ExtAudioFileOpenURL!
	auto wM4a =
		codec_detail::writeAppleAudioFile( m4aPath, kAudioFileM4AType, kAudioFormatMPEG4AAC, kSr, kCh, sineStereo );
	CHECK( bool(wM4a) );
	if ( !wM4a ) {
		std::cerr << "  AAC M4A encode error: " << wM4a.error().formatError() << "\n";
	} else {
		auto rM4a = dec.decodeFile( m4aPath );
		CHECK( bool(rM4a) );
		if ( rM4a ) {
			const auto& b = rM4a.value();
			CHECK( b.info.sampleRateHz == kSr && b.info.channels == kCh && b.frameCount() >= kFrames - 2048u );
			const double magL440 = goertzelMagnitude( b.interleavedPcm, 2u, 0u, 440.0, double( kSr ) );
			const double magR880 = goertzelMagnitude( b.interleavedPcm, 2u, 1u, 880.0, double( kSr ) );
			const double magL880 = goertzelMagnitude( b.interleavedPcm, 2u, 0u, 880.0, double( kSr ) );
			CHECK( magL440 > 0.35 && magR880 > 0.35 && magL880 < 0.05 );
		}
	}

	// 9C: Zero-allocation steady-state RT streaming ring proof on AudioToolbox ALAC CAF!
	{
		ZeroAllocAudioStreamDecoder streamer( cfg );
		auto openRes = streamer.openFile( cafPath );
		CHECK( bool(openRes) );
		if ( openRes ) {
			std::array<float, 512> rtBlock{};
			uint64_t totalRead = 0u;
			// Prime ring before RT measurement
			(void)streamer.pumpDecode( 4096u );
			uint64_t rtAllocs = 0u;
			while ( totalRead < kFrames ) {
				(void)streamer.pumpDecode( 1024u );
				const uint32_t want =
					static_cast<uint32_t>( std::min<uint64_t>( 256u, kFrames - totalRead ) );
				{
					ScopedZeroAllocProbe probe;
					const uint32_t got = streamer.readFramesRt( rtBlock.data(), want );
					rtAllocs += probe.allocations();
					CHECK( got == want );
					totalRead += got;
				}
			}
			CHECK( rtAllocs == 0ull );
			CHECK( streamer.totalUnderruns() == 0ull );
		}
	}
#endif

	// 9D: Strictly ZERO allocations on BOTH producer `pumpDecode` AND consumer `readFramesRt` for FLAC & WAV!
	{
		const auto flacBundle = buildRfc9639FlacTestStream();
		ZeroAllocAudioStreamDecoder flacStream( cfg );
		auto openFlac = flacStream.openBytes( flacBundle.flacBytes, "stream.flac" );
		CHECK( bool(openFlac) );
		if ( openFlac ) {
			std::vector<float> outF32( 48u * 2u, 0.0f );
			uint64_t bothAllocs = 0u;
			{
				ScopedZeroAllocProbe probe;
				const uint32_t pushed = flacStream.pumpDecode( 48u );
				const uint32_t popped = flacStream.readFramesRt( outF32.data(), 48u );
				bothAllocs = probe.allocations();
				CHECK( pushed == 48u && popped == 48u );
			}
			CHECK( bothAllocs == 0ull );
			CHECK( flacStream.totalUnderruns() == 0ull );
			for ( size_t i = 0u; i < outF32.size(); ++i ) {
				CHECK( outF32[i] == static_cast<float>( flacBundle.expectedInterleavedI32[i] ) / 32768.0f );
			}
		}

		// Clean wiring into AudioStreamDecoder.hpp (`AudioStreamPool::encodeEncodedAsset`)!
		ConfigRegistry reg;
		auto streamCfgRes = AudioStreamDecoderConfig::loadDefaultConfig( reg );
		CHECK( bool(streamCfgRes) );
		AudioStreamPool pool( streamCfgRes ? *streamCfgRes.value() : AudioStreamDecoderConfig{} );
		auto cookedRes = pool.encodeEncodedAsset( 777u, flacBundle.flacBytes, "stream.flac", cfg );
		CHECK( bool(cookedRes) );
		if ( cookedRes ) {
			const CompressedAudioAsset& asset = cookedRes.value();
			CHECK( asset.verifyIntegrity() );
			CHECK( asset.totalSamples == 48u );
			const uint32_t voice = pool.triggerStream( asset, 1.0f, false );
			CHECK( voice != UINT32_MAX );
			std::array<float, 48> rtMono{};
			uint64_t poolRtAllocs = 0u;
			{
				ScopedZeroAllocProbe probe;
				const auto tel = pool.renderVoiceBlock( voice, rtMono.data(), 48u );
				poolRtAllocs = probe.allocations();
				CHECK( tel.firstSampleTriggerLatencySamples == 0u );
				CHECK( tel.underruns == 0u );
			}
			CHECK( poolRtAllocs == 0ull );
			double energy = 0.0;
			for ( float s : rtMono ) {
				energy += double( s ) * double( s );
			}
			CHECK( energy > 0.1 );
		}
	}

	std::error_code ec;
	(void)std::filesystem::remove( cafPath, ec );
	(void)std::filesystem::remove( m4aPath, ec );
}

// ============================================================================
// Test 10: AssetImportCookWorker Failed-tryPublish Zero-Orphan + ID-Matched
//          Time-Gated Bounded processTick + Cooker Handoff & SHA-256 Digest
// ============================================================================

void testAssetImportCookWorkerAndBackpressure( const StandardAssetImportersConfig& cfg ) {
	std::cout << "[Test 10] AssetImportCookWorker zero-orphan tryPublish + ID-matched bounded processTick...\n";
	const auto glbBytes = buildTestGlbFixture();
	const auto fbxBytes = buildBinaryFbx75Fixture();

	// 10A: Unregistered EventBus channel MUST fail cleanly and leave ZERO orphaned pending requests!
	{
		engine::events::EventBus emptyBus;
		AssetImportCookWorker worker( cfg, 2u );
		auto rBytes = worker.enqueueBytes( emptyBus, 1001u, glbBytes, "unreg.glb" );
		CHECK( !rBytes && rBytes.error() == engine::events::EventError::ChannelUnregistered );
		CHECK( worker.pendingCount() == 0u && worker.dueCount() == 0u );

		auto rFile = worker.enqueueFile( emptyBus, 1002u, "/tmp/unreg_asset.glb" );
		CHECK( !rFile && rFile.error() == engine::events::EventError::ChannelUnregistered );
		CHECK( worker.pendingCount() == 0u && worker.dueCount() == 0u );
	}

	// 10B: EventBus staging overflow / backpressure MUST roll back pending entry (0 orphans!).
	{
		engine::events::EventBusConfig tightCfg{};
		tightCfg.stagingChunkBytes = 128u;
		tightCfg.minBaseStagingChunks = 1u;
		tightCfg.extraBaseStagingChunks = 0u;
		tightCfg.overflowSlabChunks = 1u;
		tightCfg.maxOverflowSlabs = 0u;
		tightCfg.defaultOverflowPolicy = engine::events::OverflowPolicy::StrictFail;
		engine::events::EventBus tightBus( tightCfg );
		tightBus.registerEvent<AssetImportRequestEvent>();

		AssetImportCookWorker worker( cfg, 4u );
		size_t accepted = 0u;
		bool sawOverflow = false;
		for ( uint32_t i = 0u; i < 4096u; ++i ) {
			auto r = worker.enqueueBytes( tightBus, 2000u + i, glbBytes, "burst.glb" );
			if ( r ) {
				++accepted;
			} else {
				CHECK( r.error() == engine::events::EventError::StagingOverflow );
				sawOverflow = true;
				break;
			}
		}
		CHECK( sawOverflow );
		CHECK( worker.pendingCount() == accepted );
	}

	// 10C: ID-matched, time-gated, bounded per-tick processing + SHA-256 same-size edit invalidation!
	{
		// Construct a valid same-size edited GLB (modifies vertex 1 X from 10.0f -> 12.5f in BIN chunk).
		std::vector<uint8_t> editedGlb = glbBytes;
		CHECK( editedGlb.size() > 40u );
		const uint32_t jsonChunkLen = static_cast<uint32_t>( editedGlb[12] ) |
									  ( static_cast<uint32_t>( editedGlb[13] ) << 8u ) |
									  ( static_cast<uint32_t>( editedGlb[14] ) << 16u ) |
									  ( static_cast<uint32_t>( editedGlb[15] ) << 24u );
		const size_t binVertex1XOff = 20u + size_t( jsonChunkLen ) + 8u + 12u;
		CHECK( binVertex1XOff + 4u <= editedGlb.size() );
		const float editedX = 12.5f;
		std::memcpy( editedGlb.data() + binVertex1XOff, &editedX, sizeof( editedX ) );
		CHECK( editedGlb.size() == glbBytes.size() );

		engine::events::EventBus bus;
		engine::tick::SystemScheduler sched( bus, false );
		AssetImportCookWorker worker( cfg, 1u ); // Strict bound: 1 request per tick!
		const engine::tick::DomainId domId =
			static_cast<engine::tick::DomainId>( engine::tick::Domain::Count ) + 1u;
		worker.registerWithScheduler( sched, bus, domId, false );

		engine::events::EventCursor<AssetImportedEvent> importedCursor{};
		engine::events::EventCursor<AssetDependencyChangedEvent> depCursor{};

		auto e1 = worker.enqueueBytes( bus, 500u, glbBytes, "hero_v1.glb", {}, 1'000'000ull );
		auto e2 = worker.enqueueBytes( bus, 501u, fbxBytes, "prop.fbx", {}, 1'000'000ull );
		auto e3 = worker.enqueueBytes( bus, 500u, editedGlb, "hero_v2.glb", {}, 50'000'000ull );
		auto e4 = worker.enqueueBytes( bus, 502u, glbBytes, "late.glb", {}, 100'000'000ull );
		CHECK( bool(e1) && bool(e2) && bool(e3) && bool(e4) );
		const uint64_t req1 = e1.value();
		const uint64_t req2 = e2.value();
		const uint64_t req3 = e3.value();
		const uint64_t req4 = e4.value();
		CHECK( worker.pendingCount() == 4u );

		// Tick 1 at t = 1 ms: maxRequestsPerTick=1 processes ONLY req1; req2 carried over in dueRequestIds_;
		// future requests req3 (50 ms) & req4 (100 ms) are NOT indiscriminately drained!
		(void)sched.advanceTo( 1'000'000ull );
		CHECK( worker.hasCompleted( req1 ) );
		CHECK( !worker.hasCompleted( req2 ) );
		CHECK( !worker.hasCompleted( req3 ) );
		CHECK( !worker.hasCompleted( req4 ) );
		CHECK( worker.dueCount() == 1u );
		CHECK( worker.pendingCount() == 3u );

		// Verify cooker handoff & bridge package preserve meshes, materials, skeletons, anims & SHA-256!
		auto h1Opt = worker.takeCompleted( req1 );
		CHECK( h1Opt.has_value() && bool(*h1Opt) );
		if ( h1Opt && *h1Opt ) {
			const auto& ho = h1Opt->value();
			CHECK( !ho.fullMeshes.empty() && !ho.fullMaterials.empty() && !ho.skeletons.empty() &&
				   !ho.animations.empty() && !ho.nodeHierarchy.empty() );
			CHECK( ho.combinedContentSha256Hex.size() == 64u );
		}

		// Tick 2 at t = 2 ms: carryover wakeAfter(1) finishes req2; req3 & req4 still held until their timestamps!
		(void)sched.advanceTo( 2'000'000ull );
		CHECK( worker.hasCompleted( req2 ) );
		CHECK( !worker.hasCompleted( req3 ) );
		CHECK( !worker.hasCompleted( req4 ) );
		CHECK( worker.dueCount() == 0u );
		CHECK( worker.pendingCount() == 2u );
		auto h2Opt = worker.takeCompleted( req2 );
		CHECK( h2Opt.has_value() && bool(*h2Opt) );

		// Tick 3 at t = 50 ms: wakeAt(50 ms) processes req3 (same assetId=500, same byte size, edited BIN),
		// emitting AssetDependencyChangedEvent with sameSizeEdit == 1 while req4 (100 ms) stays untouched!
		(void)sched.advanceTo( 50'000'000ull );
		CHECK( worker.hasCompleted( req3 ) );
		CHECK( !worker.hasCompleted( req4 ) );
		CHECK( worker.pendingCount() == 1u );
		auto h3Opt = worker.takeCompleted( req3 );
		CHECK( h3Opt.has_value() && bool(*h3Opt) );

		(void)sched.flushPendingEvents();
		auto depSliceRes = bus.tryDrain<AssetDependencyChangedEvent>( depCursor );
		CHECK( bool(depSliceRes) && depSliceRes.value().size() == 1u );
		if ( depSliceRes && depSliceRes.value().size() == 1u ) {
			const auto& dEv = depSliceRes.value()[0].payload;
			CHECK( dEv.assetId == 500u );
			CHECK( dEv.sameSizeEdit == 1u );
			CHECK( dEv.previousByteSize == dEv.currentByteSize );
			CHECK( dEv.previousCombinedSha256 != dEv.currentCombinedSha256 );
		}

		// Tick 4 at t = 100 ms: finishes req4 and transitions EventDriven worker cleanly back to asleep!
		(void)sched.advanceTo( 100'000'000ull );
		CHECK( worker.hasCompleted( req4 ) );
		CHECK( worker.pendingCount() == 0u && worker.dueCount() == 0u );
		CHECK( sched.stats( domId ).asleep );

		(void)sched.flushPendingEvents();
		auto impSliceRes = bus.tryDrain<AssetImportedEvent>( importedCursor );
		CHECK( bool(impSliceRes) && impSliceRes.value().size() == 4u );
	}
}

// ============================================================================
// Test 11: Native Pure C++20 RFC 3533 Ogg + Xiph Vorbis I Multichannel Decoder
//          (Stereo Residue 1 + Quad 4-Ch Residue 2 + LOOPSTART + CRC-32)
// ============================================================================

class VorbisLsbBitWriter {
	std::vector<uint8_t> bytes_{};
	uint8_t curByte_ = 0u;
	uint32_t bitPos_ = 0u;

public:
	void writeBits( uint32_t val, uint32_t count ) {
		for ( uint32_t i = 0u; i < count; ++i ) {
			const uint8_t bit = static_cast<uint8_t>( ( val >> i ) & 1u );
			curByte_ = static_cast<uint8_t>( curByte_ | ( bit << bitPos_ ) );
			if ( ++bitPos_ == 8u ) {
				bytes_.push_back( curByte_ );
				curByte_ = 0u;
				bitPos_ = 0u;
			}
		}
	}

	void writeMsbCodeword( uint32_t sym, uint32_t bitLen ) {
		for ( uint32_t i = 0u; i < bitLen; ++i ) {
			const uint32_t bit = ( sym >> ( bitLen - 1u - i ) ) & 1u;
			writeBits( bit, 1u );
		}
	}

	[[nodiscard]] std::vector<uint8_t> finish() {
		if ( bitPos_ > 0u ) {
			bytes_.push_back( curByte_ );
			curByte_ = 0u;
			bitPos_ = 0u;
		}
		return bytes_;
	}
};

void appendOggPage( std::vector<uint8_t>& out, uint8_t headerType, int64_t granulePos, uint32_t serialNo,
					uint32_t pageSeqNo, const std::vector<std::vector<uint8_t>>& packets ) {
	const size_t pageStart = out.size();
	std::vector<uint8_t> segTable;
	for ( const auto& pkt : packets ) {
		size_t rem = pkt.size();
		while ( rem >= 255u ) {
			segTable.push_back( 255u );
			rem -= 255u;
		}
		segTable.push_back( static_cast<uint8_t>( rem ) );
	}
	appendStr( out, "OggS" );
	appendU8( out, 0u );
	appendU8( out, headerType );
	appendU64LE( out, static_cast<uint64_t>( granulePos ) );
	appendU32LE( out, serialNo );
	appendU32LE( out, pageSeqNo );
	appendU32LE( out, 0u ); // CRC placeholder
	appendU8( out, static_cast<uint8_t>( segTable.size() ) );
	out.insert( out.end(), segTable.begin(), segTable.end() );
	for ( const auto& pkt : packets ) {
		out.insert( out.end(), pkt.begin(), pkt.end() );
	}
	const uint32_t crc =
		codec_detail::oggPageCrc32( std::span<const uint8_t>( out.data() + pageStart, out.size() - pageStart ) );
	out[pageStart + 22u] = static_cast<uint8_t>( crc & 0xFFu );
	out[pageStart + 23u] = static_cast<uint8_t>( ( crc >> 8u ) & 0xFFu );
	out[pageStart + 24u] = static_cast<uint8_t>( ( crc >> 16u ) & 0xFFu );
	out[pageStart + 25u] = static_cast<uint8_t>( ( crc >> 24u ) & 0xFFu );
}

[[nodiscard]] std::vector<uint8_t> buildSyntheticOggVorbisStream( uint32_t channels, uint32_t sampleRateHz,
																  const std::vector<double>& freqsHz,
																  uint32_t totalTrimmedFrames,
																  uint16_t residueType,
																  uint64_t loopStart = 64ull,
																  uint64_t loopLen = 128ull ) {
	constexpr uint32_t kN = 256u;
	constexpr uint32_t kHalfN = kN / 2u;
	constexpr uint32_t kPartSize = 16u;
	constexpr uint32_t kSerial = 0x564F5242u;
	constexpr double kPi = 3.14159265358979323846;

	std::array<double, kN> win{};
	for ( uint32_t i = 0u; i < kHalfN; ++i ) {
		const double s = std::sin( ( double( i ) + 0.5 ) / double( kHalfN ) * ( 0.5 * kPi ) );
		const double w = std::sin( 0.5 * kPi * s * s );
		win[i] = w;
		win[kN - 1u - i] = w;
	}

	std::vector<uint8_t> ogg;
	uint32_t pageSeq = 0u;

	// Packet 0: Vorbis Identification Header (30 B, BOS)
	{
		std::vector<uint8_t> id;
		appendU8( id, 1u );
		appendStr( id, "vorbis" );
		appendU32LE( id, 0u );
		appendU8( id, static_cast<uint8_t>( channels ) );
		appendU32LE( id, sampleRateHz );
		appendU32LE( id, 0u );
		appendU32LE( id, 0u );
		appendU32LE( id, 0u );
		appendU8( id, 0x88u ); // bs0=256 (2^8), bs1=256 (2^8)
		appendU8( id, 1u );
		appendOggPage( ogg, 0x02u, 0, kSerial, pageSeq++, { id } );
	}

	// Packet 1: Vorbis Comment Header with LOOPSTART & LOOPLENGTH tags
	{
		std::vector<uint8_t> com;
		appendU8( com, 3u );
		appendStr( com, "vorbis" );
		const std::string vendor = "OrraMetalVorbisTest";
		appendU32LE( com, static_cast<uint32_t>( vendor.size() ) );
		appendStr( com, vendor );
		const std::string tag0 = "LOOPSTART=" + std::to_string( loopStart );
		const std::string tag1 = "LOOPLENGTH=" + std::to_string( loopLen );
		appendU32LE( com, 2u );
		appendU32LE( com, static_cast<uint32_t>( tag0.size() ) );
		appendStr( com, tag0 );
		appendU32LE( com, static_cast<uint32_t>( tag1.size() ) );
		appendStr( com, tag1 );
		appendU8( com, 1u );
		appendOggPage( ogg, 0x00u, 0, kSerial, pageSeq++, { com } );
	}

	// Packet 2: Vorbis Setup Header
	{
		std::vector<uint8_t> setup;
		appendU8( setup, 5u );
		appendStr( setup, "vorbis" );

		VorbisLsbBitWriter bw;
		bw.writeBits( 1u, 8u ); // 2 codebooks

		// Codebook 0: classbook (dims=1, entries=2, ordered, len=1, lutType=0)
		bw.writeBits( 0x564342u, 24u );
		bw.writeBits( 1u, 16u );
		bw.writeBits( 2u, 24u );
		bw.writeBits( 1u, 1u ); // ordered
		bw.writeBits( 0u, 5u ); // curLen = 1
		bw.writeBits( 2u, 2u ); // ilog(2) = 2 bits -> 2 entries of len 1
		bw.writeBits( 0u, 4u ); // lutType = 0

		// Codebook 1: 512-level uniform VQ quantizer covering [-2.0, +1.9921875] step 1/128 (9-bit fixed len)
		bw.writeBits( 0x564342u, 24u );
		bw.writeBits( 1u, 16u );
		bw.writeBits( 512u, 24u );
		bw.writeBits( 1u, 1u );	   // ordered
		bw.writeBits( 8u, 5u );	   // curLen = 9
		bw.writeBits( 512u, 10u ); // ilog(512) = 10 bits -> 512 entries of len 9
		bw.writeBits( 1u, 4u );	   // lutType = 1 (512^1 = 512 multipliers)
		const uint32_t rawMin = ( 1u << 31u ) | ( 789u << 21u ) | 1u; // -2.0f
		const uint32_t rawDelta = ( 781u << 21u ) | 1u;				  // 1/128 = 0.0078125f
		bw.writeBits( rawMin, 32u );
		bw.writeBits( rawDelta, 32u );
		bw.writeBits( 8u, 4u ); // valBits = 9
		bw.writeBits( 0u, 1u ); // seqP = 0
		for ( uint32_t e = 0u; e < 512u; ++e ) {
			bw.writeBits( e, 9u );
		}

		// Time domain transforms: 1 zero entry
		bw.writeBits( 0u, 6u );
		bw.writeBits( 0u, 16u );

		// Floor 1: 0 partitions (flat curve from x=0 to x=128)
		bw.writeBits( 0u, 6u ); // 1 floor
		bw.writeBits( 1u, 16u );
		bw.writeBits( 0u, 5u ); // 0 partitions
		bw.writeBits( 0u, 2u ); // multiplier = 1
		bw.writeBits( 7u, 4u ); // rangeBits = 7 -> xList[1] = 128

		// Residue: type 1 (per-channel) or type 2 (interleaved across all channels)
		const uint32_t resEnd = ( residueType == 2u ) ? ( kHalfN * channels ) : kHalfN;
		bw.writeBits( 0u, 6u ); // 1 residue
		bw.writeBits( residueType, 16u );
		bw.writeBits( 0u, 24u );			 // begin
		bw.writeBits( resEnd, 24u );		 // end
		bw.writeBits( kPartSize - 1u, 24u ); // partitionSize = 16
		bw.writeBits( 0u, 6u );				 // classifications = 1
		bw.writeBits( 0u, 8u );				 // classbook = 0
		bw.writeBits( 1u, 3u );				 // cascade low = bit 0 set (pass 0 active)
		bw.writeBits( 0u, 1u );				 // hasHigh = 0
		bw.writeBits( 1u, 8u );				 // books[0][0] = codebook 1

		// Mapping 0: 1 submap, uncoupled
		bw.writeBits( 0u, 6u ); // 1 mapping
		bw.writeBits( 0u, 16u );
		bw.writeBits( 0u, 1u ); // hasSubmaps = 0
		bw.writeBits( 0u, 1u ); // hasCoupling = 0
		bw.writeBits( 0u, 2u ); // reserved
		bw.writeBits( 0u, 8u ); // time
		bw.writeBits( 0u, 8u ); // floor 0
		bw.writeBits( 0u, 8u ); // residue 0

		// Mode 0: blockFlag=0 (256), mapping=0
		bw.writeBits( 0u, 6u ); // 1 mode
		bw.writeBits( 0u, 1u );
		bw.writeBits( 0u, 16u );
		bw.writeBits( 0u, 16u );
		bw.writeBits( 0u, 8u );
		bw.writeBits( 1u, 1u ); // framing bit

		const auto bits = bw.finish();
		setup.insert( setup.end(), bits.begin(), bits.end() );
		appendOggPage( ogg, 0x00u, 0, kSerial, pageSeq++, { setup } );
	}

	// Audio Packets: 1 priming block + ceil(totalTrimmedFrames / 128) emission blocks
	const uint32_t emitBlocks = ( totalTrimmedFrames + kHalfN - 1u ) / kHalfN;
	const uint32_t totalBlocks = emitBlocks + 1u;
	const uint32_t partsPerBlock =
		( ( residueType == 2u ) ? ( kHalfN * channels ) : kHalfN ) / kPartSize;
	const uint32_t effChannels = ( residueType == 2u ) ? 1u : channels;

	std::vector<std::vector<uint32_t>> specSyms( channels, std::vector<uint32_t>( kHalfN, 256u ) );

	for ( uint32_t b = 0u; b < totalBlocks; ++b ) {
		// Forward MDCT of continuous per-channel sine wave over [b*128 - 128, b*128 + 128)
		for ( uint32_t ch = 0u; ch < channels; ++ch ) {
			const double freq = ( ch < freqsHz.size() ) ? freqsHz[ch] : 440.0;
			const double omega = 2.0 * kPi * freq / double( sampleRateHz );
			std::array<double, kN> wx{};
			for ( uint32_t t = 0u; t < kN; ++t ) {
				const int64_t sampleTime = int64_t( b ) * int64_t( kHalfN ) - int64_t( kHalfN ) + int64_t( t );
				const double x = 0.55 * std::sin( omega * double( sampleTime ) );
				wx[t] = win[t] * x;
			}
			for ( uint32_t k = 0u; k < kHalfN; ++k ) {
				double sum = 0.0;
				const double kTerm = ( 2.0 * kPi / double( kN ) ) * ( double( k ) + 0.5 );
				for ( uint32_t t = 0u; t < kN; ++t ) {
					sum += wx[t] * std::cos( kTerm * ( double( t ) + 0.5 + double( kN ) * 0.25 ) );
				}
				const double coeff = ( 4.0 / double( kN ) ) * sum;
				const long q = std::lround( ( coeff + 2.0 ) * 128.0 );
				specSyms[ch][k] = static_cast<uint32_t>( std::clamp<long>( q, 0L, 511L ) );
			}
		}

		VorbisLsbBitWriter pbw;
		pbw.writeBits( 0u, 1u ); // audio packetType = 0; modeBits = ilog(0) = 0
		for ( uint32_t ch = 0u; ch < channels; ++ch ) {
			pbw.writeBits( 1u, 1u );   // Floor 1 nonzero = 1
			pbw.writeBits( 255u, 8u ); // y0 = 255 (1.0f)
			pbw.writeBits( 255u, 8u ); // y1 = 255 (1.0f)
		}
		for ( uint32_t p = 0u; p < partsPerBlock; ++p ) {
			for ( uint32_t j = 0u; j < effChannels; ++j ) {
				pbw.writeBits( 0u, 1u ); // classbook symbol 0 (1-bit codeword '0')
			}
			const uint32_t baseOff = p * kPartSize;
			for ( uint32_t j = 0u; j < effChannels; ++j ) {
				for ( uint32_t i = 0u; i < kPartSize; ++i ) {
					uint32_t sym = 256u;
					if ( residueType == 2u ) {
						const uint32_t inter = baseOff + i;
						sym = specSyms[inter % channels][inter / channels];
					} else {
						sym = specSyms[j][baseOff + i];
					}
					pbw.writeMsbCodeword( sym, 9u );
				}
			}
		}
		const bool isLast = ( b + 1u == totalBlocks );
		const int64_t gran =
			isLast ? static_cast<int64_t>( totalTrimmedFrames ) : static_cast<int64_t>( b * kHalfN );
		appendOggPage( ogg, isLast ? 0x04u : 0x00u, gran, kSerial, pageSeq++, { pbw.finish() } );
	}
	return ogg;
}

void testOggVorbisMultichannelDecoder( const AudioCodecsConfig& cfg ) {
	std::cout << "[Test 11] Native Pure C++20 Ogg/Vorbis I multichannel decoder (Stereo + Quad + Seek + CRC)...\n";
	AudioCodecDecoder dec( cfg );

	// 11A: Stereo Ogg/Vorbis (Residue Type 1, L=440 Hz, R=880 Hz, exact granulePos=2000 EOS trim)
	const auto oggStereo = buildSyntheticOggVorbisStream( 2u, 48000u, { 440.0, 880.0 }, 2000u, 1u, 64ull, 128ull );
	CHECK( AudioCodecDecoder::detectFormat( oggStereo, "stereo.ogg" ) == AudioContainerFormat::OggVorbis );
	auto rStereo = dec.decodeBytes( oggStereo, "stereo.ogg" );
	CHECK( bool(rStereo) );
	if ( rStereo ) {
		const auto& b = rStereo.value();
		CHECK( b.info.format == AudioContainerFormat::OggVorbis );
		CHECK( b.info.channels == 2u && b.info.channelLayout == engine::audio::AudioChannelLayout::Stereo );
		CHECK( b.info.sampleRateHz == 48000u && b.frameCount() == 2000u );
		CHECK( b.info.loopPoints.size() == 1u && b.info.loopPoints[0].startFrame == 64ull &&
			   b.info.loopPoints[0].endFrame == 191ull );
		const double magL440 = goertzelMagnitude( b.interleavedPcm, 2u, 0u, 440.0, 48000.0 );
		const double magR880 = goertzelMagnitude( b.interleavedPcm, 2u, 1u, 880.0, 48000.0 );
		const double magL880 = goertzelMagnitude( b.interleavedPcm, 2u, 0u, 880.0, 48000.0 );
		const double magR440 = goertzelMagnitude( b.interleavedPcm, 2u, 1u, 440.0, 48000.0 );
		CHECK( magL440 > 0.45 && magR880 > 0.45 && magL880 < 0.03 && magR440 < 0.03 );

		// Zero-allocation streaming & exact sample-accurate seek parity on Ogg/Vorbis!
		ZeroAllocAudioStreamDecoder stream( cfg );
		auto oRes = stream.openBytes( oggStereo, "stereo.ogg" );
		CHECK( bool(oRes) );
		if ( oRes ) {
			std::vector<float> chunk( 256u * 2u, 0.0f );
			uint64_t zeroAllocs = 0ull;
			{
				ScopedZeroAllocProbe probe;
				const bool seekOk = stream.seekFrame( 256u );
				const uint32_t pushed = stream.pumpDecode( 256u );
				const uint32_t got = stream.readFramesRt( chunk.data(), 256u );
				zeroAllocs = probe.allocations();
				CHECK( seekOk && pushed >= 256u && got == 256u );
			}
			CHECK( zeroAllocs == 0ull );
			for ( size_t i = 0u; i < 256u * 2u; ++i ) {
				CHECK( chunk[i] == b.interleavedPcm[256u * 2u + i] );
			}
		}
	}

	// 11B: 4-Channel Quad Ogg/Vorbis (Residue Type 2 interleaved across 4 channels: 440/660/880/1100 Hz!)
	const auto oggQuad =
		buildSyntheticOggVorbisStream( 4u, 48000u, { 440.0, 660.0, 880.0, 1100.0 }, 1600u, 2u, 0ull, 0ull );
	auto rQuad = dec.decodeBytes( oggQuad, "quad.ogg" );
	CHECK( bool(rQuad) );
	if ( rQuad ) {
		const auto& b = rQuad.value();
		CHECK( b.info.channels == 4u && b.info.channelLayout == engine::audio::AudioChannelLayout::Quad );
		CHECK( b.frameCount() == 1600u );
		const std::array<double, 4> fqs = { 440.0, 660.0, 880.0, 1100.0 };
		for ( uint32_t ch = 0u; ch < 4u; ++ch ) {
			const double onCh = goertzelMagnitude( b.interleavedPcm, 4u, ch, fqs[ch], 48000.0 );
			const double offCh = goertzelMagnitude( b.interleavedPcm, 4u, ch, fqs[( ch + 1u ) & 3u], 48000.0 );
			CHECK( onCh > 0.45 && offCh < 0.03 );
		}
	}

	// 11C: Negative control — corrupt Ogg page CRC-32 MUST reject with CorruptCrc!
	auto badCrcOgg = oggStereo;
	badCrcOgg[badCrcOgg.size() - 5u] ^= 0x5Au;
	auto rBadCrc = dec.decodeBytes( badCrcOgg, "bad_crc.ogg" );
	CHECK( !rBadCrc && rBadCrc.error().code == AudioCodecErrorCode::CorruptCrc );
}

// ============================================================================
// Test 12: Full-Fidelity Multichannel Runtime Streaming (`DecodedVoicePool` +
//          `AudioStudio` + `HrtfAmbisonicsDecoder` + `AudioStreamSchedulerWorker`)
//          Proves ZERO Mono ADPCM Collapse & ZERO Audio-Callback Allocations!
// ============================================================================

[[nodiscard]] std::vector<uint8_t> buildMultichannelFloat32Wav( uint32_t channels, uint32_t sampleRate,
																uint32_t channelMask,
																std::span<const float> interleavedPcm,
																bool addSmplLoop = false,
																uint32_t loopStart = 0u,
																uint32_t loopEndInclusive = 0u ) {
	std::vector<uint8_t> body;
	appendStr( body, "WAVE" );
	appendStr( body, "fmt " );
	appendU32LE( body, 40u );	 // WAVE_FORMAT_EXTENSIBLE
	appendU16LE( body, 0xFFFEu );
	appendU16LE( body, static_cast<uint16_t>( channels ) );
	appendU32LE( body, sampleRate );
	const uint16_t blockAlign = static_cast<uint16_t>( channels * 4u );
	appendU32LE( body, sampleRate * blockAlign );
	appendU16LE( body, blockAlign );
	appendU16LE( body, 32u );
	appendU16LE( body, 22u );
	appendU16LE( body, 32u );
	appendU32LE( body, channelMask );
	static constexpr std::array<uint8_t, 16> kFltGuid = { 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00,
														  0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71 };
	body.insert( body.end(), kFltGuid.begin(), kFltGuid.end() );

	if ( addSmplLoop ) {
		appendStr( body, "smpl" );
		appendU32LE( body, 36u + 24u );
		for ( int i = 0; i < 7; ++i ) {
			appendU32LE( body, 0u );
		}
		appendU32LE( body, 1u );
		appendU32LE( body, 0u );
		appendU32LE( body, 1u );
		appendU32LE( body, 0u );
		appendU32LE( body, loopStart );
		appendU32LE( body, loopEndInclusive );
		appendU32LE( body, 0u );
		appendU32LE( body, 0u );
	}

	appendStr( body, "data" );
	appendU32LE( body, static_cast<uint32_t>( interleavedPcm.size() * sizeof( float ) ) );
	for ( float v : interleavedPcm ) {
		appendF32LE( body, v );
	}

	std::vector<uint8_t> wav;
	appendStr( wav, "RIFF" );
	appendU32LE( wav, static_cast<uint32_t>( body.size() ) );
	wav.insert( wav.end(), body.begin(), body.end() );
	return wav;
}

[[nodiscard]] std::pair<std::vector<uint8_t>, std::vector<int32_t>> buildQuad4ChFlacStream() {
	constexpr uint32_t kBlock = 32u;
	constexpr uint32_t kSr = 48000u;
	constexpr uint32_t kCh = 4u;

	std::vector<uint8_t> flac;
	std::vector<int32_t> expected;
	expected.reserve( kBlock * kCh );

	appendStr( flac, "fLaC" );
	appendU8( flac, 0x80u );
	appendU8( flac, 0u );
	appendU8( flac, 0u );
	appendU8( flac, 34u );
	FlacBitWriter si;
	si.writeBits( kBlock, 16u );
	si.writeBits( kBlock, 16u );
	si.writeBits( 0u, 24u );
	si.writeBits( 0u, 24u );
	si.writeBits( kSr, 20u );
	si.writeBits( kCh - 1u, 3u );
	si.writeBits( 15u, 5u ); // 16-bit
	si.writeBits( kBlock, 36u );
	for ( int i = 0; i < 16; ++i ) {
		si.writeBits( 0u, 8u );
	}
	flac.insert( flac.end(), si.bytes().begin(), si.bytes().end() );

	std::array<std::array<int32_t, kBlock>, kCh> chData{};
	for ( uint32_t i = 0u; i < kBlock; ++i ) {
		const int32_t ii = static_cast<int32_t>( i );
		chData[0][i] = 9876;
		chData[1][i] = -24000 + ii * 1500;
		chData[2][i] = 1200 + ii * 220 + ( ( i & 1u ) ? 31 : -19 );
		chData[3][i] = -3000 + ii * ii * 12 - ii * 90;
		for ( uint32_t c = 0u; c < kCh; ++c ) {
			expected.push_back( chData[c][i] );
		}
	}

	FlacBitWriter fw;
	fw.writeBits( 0x3FFEu, 14u );
	fw.writeBits( 0u, 1u );
	fw.writeBits( 0u, 1u );
	fw.writeBits( 6u, 4u ); // 8-bit blocksize - 1
	fw.writeBits( 10u, 4u ); // 48000 Hz
	fw.writeBits( 3u, 4u );	 // 4 independent channels (Quad)
	fw.writeBits( 4u, 3u );	 // 16-bit
	fw.writeBits( 0u, 1u );
	fw.writeBits( 0u, 8u ); // frame 0
	fw.writeBits( kBlock - 1u, 8u );
	fw.writeBits( codec_detail::flacCrc8( fw.bytes() ), 8u );

	// Ch0: CONSTANT
	fw.writeBits( 0u, 1u );
	fw.writeBits( 0u, 6u );
	fw.writeBits( 0u, 1u );
	fw.writeSignedBits( chData[0][0], 16u );

	// Ch1: VERBATIM
	fw.writeBits( 0u, 1u );
	fw.writeBits( 1u, 6u );
	fw.writeBits( 0u, 1u );
	for ( uint32_t i = 0u; i < kBlock; ++i ) {
		fw.writeSignedBits( chData[1][i], 16u );
	}

	// Ch2: FIXED order 1 + Rice
	fw.writeBits( 0u, 1u );
	fw.writeBits( 9u, 6u );
	fw.writeBits( 0u, 1u );
	fw.writeSignedBits( chData[2][0], 16u );
	fw.writeBits( 0u, 2u );
	fw.writeBits( 0u, 4u );
	fw.writeBits( 8u, 4u );
	for ( uint32_t i = 1u; i < kBlock; ++i ) {
		fw.writeRiceResidual( int64_t( chData[2][i] ) - int64_t( chData[2][i - 1u] ), 8u );
	}

	// Ch3: FIXED order 2 + Rice
	fw.writeBits( 0u, 1u );
	fw.writeBits( 10u, 6u );
	fw.writeBits( 0u, 1u );
	fw.writeSignedBits( chData[3][0], 16u );
	fw.writeSignedBits( chData[3][1], 16u );
	fw.writeBits( 0u, 2u );
	fw.writeBits( 0u, 4u );
	fw.writeBits( 6u, 4u );
	for ( uint32_t i = 2u; i < kBlock; ++i ) {
		fw.writeRiceResidual(
			int64_t( chData[3][i] ) - ( 2 * int64_t( chData[3][i - 1u] ) - int64_t( chData[3][i - 2u] ) ), 6u );
	}

	fw.alignZeroPad();
	fw.writeBits( codec_detail::flacCrc16( fw.bytes() ), 16u );
	flac.insert( flac.end(), fw.bytes().begin(), fw.bytes().end() );
	return { std::move( flac ), std::move( expected ) };
}

void testMultichannelDecodedPlaybackAndAudioStudio() {
	std::cout << "[Test 12] Full-fidelity multichannel WAV(5.1)/FLAC(Quad)/Ambisonics/Ogg-Vorbis via AudioStudio...\n";
	ConfigRegistry reg;
	engine::api::AudioStudio studio;
	auto initRes = studio.initialize( reg );
	CHECK( bool(initRes) );
	if ( !initRes ) {
		return;
	}

	// 12A: 6-Channel 5.1 WAVE_FORMAT_EXTENSIBLE (dwChannelMask=0x3F) with smpl loop [32..95] (64 frames):
	//      Verify BIT-EXACT 6-channel float32 parity, exact loop wraparound, exact seek, and 0 RT allocs!
	{
		constexpr uint32_t kFrames = 256u;
		constexpr uint32_t kCh = 6u;
		std::vector<float> src51( size_t( kFrames ) * kCh, 0.0f );
		for ( uint32_t f = 0u; f < kFrames; ++f ) {
			for ( uint32_t c = 0u; c < kCh; ++c ) {
				const float sign = ( ( c & 1u ) != 0u ) ? -1.0f : 1.0f;
				src51[size_t( f ) * kCh + c] = 0.08f * float( c + 1u ) + sign * 0.0005f * float( f );
			}
		}
		const auto wav51 = buildMultichannelFloat32Wav( kCh, 48000u, 0x3Fu, src51, true, 32u, 95u );
		auto hRes = studio.playDecodedBytes( wav51, "surround51.wav", MixBusId::Ambient, 1.0f, true );
		CHECK( bool(hRes) );
		if ( hRes ) {
			const auto h = hRes.value();
			CHECK( studio.decodedVoices().voiceChannelCount( h.slot ) == 6u );
			CHECK( studio.decodedVoices().voiceChannelLayout( h.slot ) == engine::audio::AudioChannelLayout::Surround51 );
			CHECK( studio.decodedVoices().voiceSampleRateHz( h.slot ) == 48000u );

			std::vector<float> out51( 160u * kCh, 0.0f );
			uint64_t rtAllocs = 0ull;
			{
				ScopedZeroAllocProbe probe;
				const uint32_t mixed = studio.processMultichannelDecodedRtBlock( out51.data(), kCh, 160u );
				rtAllocs = probe.allocations();
				CHECK( mixed == 1u );
			}
			CHECK( rtAllocs == 0ull );
			CHECK( studio.decodedVoices().voiceLoopWrapCount( h ) >= 1ull );
			for ( uint32_t f = 0u; f < 160u; ++f ) {
				const uint32_t srcF = ( f < 96u ) ? f : ( 32u + ( ( f - 96u ) % 64u ) );
				for ( uint32_t c = 0u; c < kCh; ++c ) {
					CHECK( out51[size_t( f ) * kCh + c] == src51[size_t( srcF ) * kCh + c] );
				}
			}

			// Exact frame seek inside loop range -> frames [48..95] then wraps to [32..47] BIT-EXACT!
			CHECK( studio.seekDecodedVoice( h, 48u, true ) );
			std::vector<float> outSeek( 64u * kCh, 0.0f );
			{
				ScopedZeroAllocProbe probe;
				const uint32_t mixed = studio.processMultichannelDecodedRtBlock( outSeek.data(), kCh, 64u );
				rtAllocs = probe.allocations();
				CHECK( mixed == 1u );
			}
			CHECK( rtAllocs == 0ull );
			for ( uint32_t f = 0u; f < 64u; ++f ) {
				const uint32_t srcF = ( f < 48u ) ? ( 48u + f ) : ( 32u + ( f - 48u ) );
				for ( uint32_t c = 0u; c < kCh; ++c ) {
					CHECK( outSeek[size_t( f ) * kCh + c] == src51[size_t( srcF ) * kCh + c] );
				}
			}
			studio.stopDecodedVoice( h );
		}
	}

	// 12B: 4-Channel Quad Lossless FLAC -> BIT-EXACT 4-channel float32 playback (NEVER mono ADPCM!)
	{
		const auto [quadFlac, expI32] = buildQuad4ChFlacStream();
		auto hRes = studio.playDecodedBytes( quadFlac, "quad.flac", MixBusId::Ambient, 1.0f, false );
		CHECK( bool(hRes) );
		if ( hRes ) {
			const auto h = hRes.value();
			CHECK( studio.decodedVoices().voiceChannelCount( h.slot ) == 4u );
			CHECK( studio.decodedVoices().voiceChannelLayout( h.slot ) == engine::audio::AudioChannelLayout::Quad );
			CHECK( studio.decodedVoices().voiceFormat( h.slot ) == AudioContainerFormat::Flac );

			std::vector<float> out4( 64u * 4u, 0.0f );
			uint64_t rtAllocs = 0ull;
			{
				ScopedZeroAllocProbe probe;
				const uint32_t mixed = studio.processMultichannelDecodedRtBlock( out4.data(), 4u, 64u );
				rtAllocs = probe.allocations();
				CHECK( mixed == 1u );
			}
			CHECK( rtAllocs == 0ull );
			// First 32 frames bit-exact across all 4 channels; tail [32..63] cleanly zero-padded & voice freed!
			for ( size_t i = 0u; i < 32u * 4u; ++i ) {
				CHECK( out4[i] == static_cast<float>( expI32[i] ) / 32768.0f );
			}
			for ( size_t i = 32u * 4u; i < 64u * 4u; ++i ) {
				CHECK( out4[i] == 0.0f );
			}
			CHECK( !studio.decodedVoices().isVoiceActive( h ) );
		}
	}

	// 12C: 4-Channel Ambisonics 1st-Order ACN/SN3D -> HrtfAmbisonicsDecoder binaural stereo in processRtBlock
	{
		constexpr uint32_t kFrames = 512u;
		constexpr double kPi = 3.14159265358979323846;
		std::vector<float> hoaPcm( size_t( kFrames ) * 4u, 0.0f );
		for ( uint32_t f = 0u; f < kFrames; ++f ) {
			const float s = static_cast<float>( 0.4 * std::sin( 2.0 * kPi * 1000.0 * double( f ) / 48000.0 ) );
			hoaPcm[size_t( f ) * 4u + 0u] = s; // ACN 0: W (omni)
			hoaPcm[size_t( f ) * 4u + 1u] = s; // ACN 1: Y (+left dipole)
			hoaPcm[size_t( f ) * 4u + 2u] = 0.0f;
			hoaPcm[size_t( f ) * 4u + 3u] = 0.0f;
		}
		const auto wavHoa = buildMultichannelFloat32Wav( 4u, 48000u, 0u, hoaPcm );
		auto hRes = studio.playDecodedBytes( wavHoa, "ambix_foa.wav", MixBusId::Ambient, 1.0f, false, 0ull,
											 0ull, true, nullptr, 0u, engine::audio::AudioChannelLayout::Ambisonics1stOrder );
		CHECK( bool(hRes) );
		if ( hRes ) {
			const auto h = hRes.value();
			CHECK( studio.decodedVoices().isVoiceAmbisonics( h.slot ) );
			std::vector<float> outL( 256u, 0.0f );
			std::vector<float> outR( 256u, 0.0f );
			uint64_t rtAllocs = 0ull;
			{
				ScopedZeroAllocProbe probe;
				const auto rep = studio.processRtBlock( outL.data(), outR.data(), 256u );
				rtAllocs = probe.allocations();
				CHECK( rep.framesRendered == 256u );
			}
			CHECK( rtAllocs == 0ull );
			double energyL = 0.0;
			double energyR = 0.0;
			for ( uint32_t i = 0u; i < 256u; ++i ) {
				CHECK( std::isfinite( outL[i] ) && std::isfinite( outR[i] ) );
				energyL += double( outL[i] ) * double( outL[i] );
				energyR += double( outR[i] ) * double( outR[i] );
			}
			CHECK( energyL > 0.01 && energyL > energyR * 1.2 );
			studio.stopDecodedVoice( h );
		}
	}

	// 12D: Event-Driven AudioStreamSchedulerWorker + Ogg/Vorbis Stereo + 44.1 kHz Resampling + 0 RT Allocs!
	{
		engine::events::EventBus bus;
		engine::tick::SystemScheduler sched( bus, false );
		AudioStreamSchedulerWorker streamWorker;
		const engine::tick::DomainId streamDomId =
			static_cast<engine::tick::DomainId>( engine::tick::Domain::Count ) + 2u;
		studio.registerStreamWorkerWithScheduler( streamWorker, sched, bus, streamDomId, 60u );
		engine::events::EventCursor<AudioStreamReadyEvent> readyCursor{};

		const auto oggStereo = buildSyntheticOggVorbisStream( 2u, 48000u, { 440.0, 880.0 }, 1536u, 1u );
		auto hRes = studio.playDecodedBytes( oggStereo, "music.ogg", MixBusId::Music, 1.0f, false, 0ull, 0ull,
											 false, &bus, 0u );
		CHECK( bool(hRes) );
		if ( hRes ) {
			const auto h = hRes.value();
			(void)sched.advanceBy( 20'000'000ull );
			(void)sched.flushPendingEvents();
			CHECK( streamWorker.totalTicksExecuted() >= 1ull );

			auto readyRes = bus.tryDrain<AudioStreamReadyEvent>( readyCursor );
			CHECK( bool(readyRes) && readyRes.value().size() >= 1u );
			if ( readyRes && !readyRes.value().empty() ) {
				const auto& rev = readyRes.value()[0].payload;
				CHECK( rev.channels == 2u && rev.format == AudioContainerFormat::OggVorbis &&
					   rev.channelLayout == engine::audio::AudioChannelLayout::Stereo );
			}

			std::vector<float> outSt( 1024u * 2u, 0.0f );
			uint64_t rtAllocs = 0ull;
			{
				ScopedZeroAllocProbe probe;
				const uint32_t mixed = studio.processMultichannelDecodedRtBlock( outSt.data(), 2u, 1024u );
				rtAllocs = probe.allocations();
				CHECK( mixed == 1u );
			}
			CHECK( rtAllocs == 0ull );
			const double magL440 = goertzelMagnitude( outSt, 2u, 0u, 440.0, 48000.0 );
			const double magR880 = goertzelMagnitude( outSt, 2u, 1u, 880.0, 48000.0 );
			const double magL880 = goertzelMagnitude( outSt, 2u, 0u, 880.0, 48000.0 );
			CHECK( magL440 > 0.45 && magR880 > 0.45 && magL880 < 0.03 );

			studio.stopDecodedVoice( h );
			(void)sched.advanceBy( 40'000'000ull );
			CHECK( sched.stats( streamDomId ).asleep );
		}

		// 44.1 kHz Stereo WAV resampled cleanly to 48 kHz in AudioStudio::processRtBlock with 0 RT allocs!
		constexpr double kPi = 3.14159265358979323846;
		std::vector<float> pcm441( 1024u * 2u, 0.0f );
		for ( uint32_t f = 0u; f < 1024u; ++f ) {
			pcm441[size_t( f ) * 2u + 0u] =
				static_cast<float>( 0.5 * std::sin( 2.0 * kPi * 440.0 * double( f ) / 44100.0 ) );
			pcm441[size_t( f ) * 2u + 1u] =
				static_cast<float>( 0.5 * std::sin( 2.0 * kPi * 880.0 * double( f ) / 44100.0 ) );
		}
		const auto wav441 = buildMultichannelFloat32Wav( 2u, 44100u, 0x03u, pcm441 );
		auto h441 = studio.playDecodedBytes( wav441, "tone441.wav", MixBusId::Dialogue, 1.0f, false );
		CHECK( bool(h441) );
		if ( h441 ) {
			std::vector<float> outL( 512u, 0.0f );
			std::vector<float> outR( 512u, 0.0f );
			uint64_t rtAllocs = 0ull;
			{
				ScopedZeroAllocProbe probe;
				const auto rep = studio.processRtBlock( outL.data(), outR.data(), 512u );
				rtAllocs = probe.allocations();
				CHECK( rep.framesRendered == 512u );
			}
			CHECK( rtAllocs == 0ull );
			std::vector<float> inter( 512u * 2u, 0.0f );
			for ( uint32_t i = 0u; i < 512u; ++i ) {
				CHECK( std::isfinite( outL[i] ) && std::isfinite( outR[i] ) );
				inter[size_t( i ) * 2u + 0u] = outL[i];
				inter[size_t( i ) * 2u + 1u] = outR[i];
			}
			const double magL440 = goertzelMagnitude( inter, 2u, 0u, 440.0, 48000.0 );
			const double magR880 = goertzelMagnitude( inter, 2u, 1u, 880.0, 48000.0 );
			if ( !( magL440 > 0.15 && magR880 > 0.15 ) ) {
				std::fprintf( stderr, "  [diag 44.1->48k] magL440=%.5f magR880=%.5f\n", magL440, magR880 );
			}
			CHECK( magL440 > 0.15 && magR880 > 0.15 );
			studio.stopDecodedVoice( h441.value() );
		}

		// Negative control: truncated WAV mid-payload fails loudly without corrupting voice slots!
		auto truncWav = wav441;
		truncWav.resize( 30u );
		auto badOpen = studio.playDecodedBytes( truncWav, "trunc.wav" );
		CHECK( !badOpen );
	}
}

} // namespace

int main() {
	@autoreleasepool {
		testConfigsAndNegativeControls();

		ConfigRegistry reg;
		const auto impCfg = *StandardAssetImportersConfig::loadDefaultConfig( reg ).value();
		const auto audCfg = *AudioCodecsConfig::loadDefaultConfig( reg ).value();

		testGltfAndGlbImporter( impCfg );
		testUsdUsdaCrateAndUsdzImporters( impCfg );
		testFbxImporters( impCfg );
		testAlembicOgawaImporter( impCfg );
		testImporterNegativeControls( impCfg );
		testWavDecoder( audCfg );
		testFlacLosslessDecoder( audCfg );
		testAppleAudioToolboxAndZeroAllocStreaming( audCfg );
		testAssetImportCookWorkerAndBackpressure( impCfg );
		testOggVorbisMultichannelDecoder( audCfg );
		testMultichannelDecodedPlaybackAndAudioStudio();

		if ( gFailures != 0 ) {
			std::cerr << "\nStandardImportersAndAudioCodecsTest FAILED with " << gFailures << " failure(s).\n";
			return 1;
		}
		std::cout << "\nStandardImportersAndAudioCodecsTest PASSED (all 12 suites green, 0 RT allocs).\n";
		return 0;
	}
}
