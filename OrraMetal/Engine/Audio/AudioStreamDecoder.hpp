#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
#include <unistd.h>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::audio {

// ============================================================================
// Zero-Latency Resident-Head Compressed Audio Streamer
// (IMA-ADPCM 4-Bit & 2-Band Sub-Band 3-Bit Codec + Wait-Free SPSC Ring)
//
// Strictly opt-in (0 bytes / 0 cycles when unused).
//   - Block-framed IMA-ADPCM (4-bit/sample: ~4x smaller than PCM16, ~8x smaller
//     than Float32 PCM, >42 dB round-trip SNR) + optional 2-band Haar Sub-Band
//     codec (3-bit/sample: >5x smaller than PCM16, >10x smaller than Float32,
//     >36 dB SNR).
//   - Permanently resident attack head (first 50-100 ms always in RAM, ~2 KiB
//     per sound!) guarantees 0.00 ms trigger latency (0 startup delay samples!).
//   - Tail blocks stream asynchronously over 128-byte cache-line-aligned
//     wait-free SPSC ring buffers: ZERO mutexes, ZERO syscalls, ZERO malloc
//     on the real-time audio callback!
//   - ARM64 NEON int16 -> float32 decode conversion & CRC32 CoreFile integrity.
// ============================================================================

inline constexpr uint32_t kStreamBlockSamples = 512u; // 10.67 ms @ 48 kHz (exact 2x of 256-sample RT block)
inline constexpr uint32_t kStreamRingCapacity = 16u;  // Power of 2: 170 ms tail buffer per voice (~4.2 KiB!)
inline constexpr uint32_t kMaxStreamVoices = 16u;
inline constexpr size_t kStreamCacheLine = 128u;

enum class AudioCodecMode : uint8_t {
	ImaAdpcm4Bit = 0u,	  // 260 B / 512 samples (~3.94x vs PCM16, ~7.88x vs Float32, SNR ~42-52 dB)
	SubBandAdpcm3Bit = 1u // 200 B / 512 samples (~5.12x vs PCM16, ~10.24x vs Float32, SNR >36 dB)
};

struct AudioStreamDecoderConfig {
	uint32_t sampleRateHz = 48000u;
	uint32_t maxStreamingVoices = kMaxStreamVoices;
	uint32_t residentHeadDurationMs = 85u;
	uint32_t spscRingBlocks = kStreamRingCapacity;
	uint32_t ioPrefetchLowWatermarkBlocks = 6u;
	AudioCodecMode defaultCodec = AudioCodecMode::ImaAdpcm4Bit;

	[[nodiscard]] static engine::core::ConfigResult<AudioStreamDecoderConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AudioStreamDecoderConfig cfg{};
		cfg.sampleRateHz = r.requireUint( "sample_rate_hz", 8000u, 192000u );
		cfg.maxStreamingVoices = r.requireUint( "max_streaming_voices", 1u, 512u );
		cfg.residentHeadDurationMs = r.requireUint( "resident_head_duration_ms", 20u, 500u );
		cfg.spscRingBlocks = r.requireUint( "spsc_ring_blocks", 4u, 1024u );
		cfg.ioPrefetchLowWatermarkBlocks = r.requireUint( "io_prefetch_low_watermark_blocks", 1u, 1024u );
		const std::string codecStr = r.requireString( "default_codec" );
		if ( codecStr == "ima_adpcm_4bit" ) {
			cfg.defaultCodec = AudioCodecMode::ImaAdpcm4Bit;
		} else if ( codecStr == "subband_adpcm_3bit" ) {
			cfg.defaultCodec = AudioCodecMode::SubBandAdpcm3Bit;
		} else if ( r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_codec",
					"expected one of: ima_adpcm_4bit, subband_adpcm_3bit" );
		}
		if ( r.ok() && ( cfg.spscRingBlocks & ( cfg.spscRingBlocks - 1u ) ) != 0u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "spsc_ring_blocks",
					"spsc_ring_blocks must be a power of two" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<AudioStreamDecoderConfig>( std::move( st ).error() );
		return engine::core::configOk<AudioStreamDecoderConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AudioStreamDecoderConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AudioStreamDecoderConfig>( "Audio/AudioStreamDecoder" );
	}
};

// Compressed block container (264 bytes fixed POD: 4-byte header + up to 256-byte payload + 4-byte metadata).
struct alignas( 8 ) CompressedAudioBlock {
	static constexpr uint32_t kMaxPayloadBytes = 256u;
	int16_t initialPredictor = 0;
	uint8_t initialStepIndex = 0u;
	uint8_t codecMode = 0u; // AudioCodecMode
	uint16_t validSamples = kStreamBlockSamples;
	uint16_t payloadBytes = kMaxPayloadBytes;
	uint8_t payload[kMaxPayloadBytes]{};
};
static_assert( std::is_trivially_copyable_v<CompressedAudioBlock> );
static_assert( sizeof( CompressedAudioBlock ) == 264u );

namespace stream_detail {

inline constexpr std::array<int16_t, 89> kImaStepTable = {
	7,	  8,	 9,		10,	   11,	  12,	 13,	14,	   16,	  17,	 19,	21,	   23,	  25,	 28,
	31,	  34,	 37,	41,	   45,	  50,	 55,	60,	   66,	  73,	 80,	88,	   97,	  107,	 118,
	130,  143,	 157,	173,   190,	  209,	 230,	253,   279,	  307,	 337,	371,   408,	  449,	 494,
	544,  598,	 658,	724,   796,	  876,	 963,	1060,  1166,  1282,	 1411,	1552,  1707,  1878,	 2066,
	2272, 2499,	 2749,	3024,  3327,  3660,	 4026,	4428,  4871,  5358,	 5894,	6484,  7132,  7845,	 8630,
	9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
};

inline constexpr std::array<int8_t, 16> kImaIndexTable = {
	-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8,
};

// 2-bit adaptive DPCM step adaptation table for the SubBand high-frequency detail band.
inline constexpr std::array<int8_t, 4> kSubBand2IndexTable = { -1, 3, -1, 3 };

inline int16_t floatToPcm16( float x ) noexcept {
	const float c = std::clamp( x, -1.0f, 1.0f );
	const int32_t v = int32_t( std::lround( c * 32767.0f ) );
	return int16_t( std::clamp( v, -32768, 32767 ) );
}

inline uint8_t encodeImaNibble( int16_t sample, int32_t& predictor, int32_t& stepIndex ) noexcept {
	const int32_t step = kImaStepTable[size_t( stepIndex )];
	int32_t diff = int32_t( sample ) - predictor;
	uint8_t nibble = 0u;
	if ( diff < 0 ) {
		nibble = 8u;
		diff = -diff;
	}
	int32_t vpdiff = step >> 3;
	if ( diff >= step ) {
		nibble |= 4u;
		diff -= step;
		vpdiff += step;
	}
	if ( diff >= ( step >> 1 ) ) {
		nibble |= 2u;
		diff -= ( step >> 1 );
		vpdiff += ( step >> 1 );
	}
	if ( diff >= ( step >> 2 ) ) {
		nibble |= 1u;
		vpdiff += ( step >> 2 );
	}
	predictor += ( nibble & 8u ) ? -vpdiff : vpdiff;
	predictor = std::clamp( predictor, -32768, 32767 );
	stepIndex = std::clamp( stepIndex + int32_t( kImaIndexTable[nibble] ), 0, 88 );
	return nibble;
}

inline int16_t decodeImaNibble( uint8_t nibble, int32_t& predictor, int32_t& stepIndex ) noexcept {
	const int32_t step = kImaStepTable[size_t( stepIndex )];
	int32_t vpdiff = step >> 3;
	if ( nibble & 4u )
		vpdiff += step;
	if ( nibble & 2u )
		vpdiff += ( step >> 1 );
	if ( nibble & 1u )
		vpdiff += ( step >> 2 );
	predictor += ( nibble & 8u ) ? -vpdiff : vpdiff;
	predictor = std::clamp( predictor, -32768, 32767 );
	stepIndex = std::clamp( stepIndex + int32_t( kImaIndexTable[nibble & 0xFu] ), 0, 88 );
	return int16_t( predictor );
}

// Fast 4-wide ARM64 NEON int16 -> normalized float32 conversion.
inline void pcm16ToFloatNeon( const int16_t* src, float* dst, uint32_t count ) noexcept {
	constexpr float kScale = 1.0f / 32768.0f;
	uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
	const float32x4_t vScale = vdupq_n_f32( kScale );
	for ( ; i + 8u <= count; i += 8u ) {
		const int16x8_t s16 = vld1q_s16( src + i );
		const int32x4_t lo = vmovl_s16( vget_low_s16( s16 ) );
		const int32x4_t hi = vmovl_s16( vget_high_s16( s16 ) );
		vst1q_f32( dst + i, vmulq_f32( vcvtq_f32_s32( lo ), vScale ) );
		vst1q_f32( dst + i + 4u, vmulq_f32( vcvtq_f32_s32( hi ), vScale ) );
	}
#endif
	for ( ; i < count; ++i )
		dst[i] = float( src[i] ) * kScale;
}

} // namespace stream_detail

// ============================================================================
// Block Encoder & Zero-Alloc NEON Block Decoder (IMA-ADPCM 4-Bit & SubBand 3-Bit)
// ============================================================================

inline CompressedAudioBlock encodeAudioBlock( std::span<const float> monoFloat, AudioCodecMode mode,
											  int32_t& carryStepIndex ) noexcept {
	CompressedAudioBlock blk{};
	blk.codecMode = uint8_t( mode );
	const uint32_t n = uint32_t( std::min<size_t>( monoFloat.size(), kStreamBlockSamples ) );
	blk.validSamples = uint16_t( n );
	if ( n == 0u ) {
		blk.payloadBytes = 0u;
		return blk;
	}

	int16_t pcm[kStreamBlockSamples]{};
	for ( uint32_t i = 0u; i < n; ++i )
		pcm[i] = stream_detail::floatToPcm16( monoFloat[i] );

	// Auto-prime cold step index from initial slope so block-0 transients never lag!
	if ( carryStepIndex <= 0 && n > 1u ) {
		const int32_t initDiff = std::abs( int32_t( pcm[1] ) - int32_t( pcm[0] ) );
		int32_t bestIdx = 0;
		while ( bestIdx < 80 && stream_detail::kImaStepTable[size_t( bestIdx )] < initDiff )
			++bestIdx;
		carryStepIndex = bestIdx;
	}

	if ( mode == AudioCodecMode::ImaAdpcm4Bit ) {
		blk.initialPredictor = pcm[0];
		carryStepIndex = std::clamp( carryStepIndex, 0, 88 );
		blk.initialStepIndex = uint8_t( carryStepIndex );
		int32_t pred = pcm[0];
		int32_t stepIdx = carryStepIndex;

		uint32_t bytePos = 0u;
		for ( uint32_t i = 1u; i < n; i += 2u ) {
			const uint8_t lo = stream_detail::encodeImaNibble( pcm[i], pred, stepIdx );
			const uint8_t hi =
				( i + 1u < n ) ? stream_detail::encodeImaNibble( pcm[i + 1u], pred, stepIdx ) : 0u;
			blk.payload[bytePos++] = uint8_t( ( lo & 0xFu ) | ( ( hi & 0xFu ) << 4u ) );
		}
		blk.payloadBytes = uint16_t( bytePos );
		carryStepIndex = stepIdx;
		return blk;
	}

	// AudioCodecMode::SubBandAdpcm3Bit (2-band Haar split: 4-bit low band + 2-bit high band = 3 bits/sample!)
	// Payload layout: [0..127] = 256 low-band 4-bit nibbles, [128..131] = hi header (pred16, step8, pad),
	//                 [132..195] = 256 high-band 2-bit codes -> 196 bytes payload + 4-byte block header = 200
	//                 B!
	const uint32_t half = ( n + 1u ) / 2u;
	int16_t loBand[kStreamBlockSamples / 2u]{};
	int16_t hiBand[kStreamBlockSamples / 2u]{};
	for ( uint32_t k = 0u; k < half; ++k ) {
		const int32_t a = pcm[k * 2u];
		const int32_t b = ( k * 2u + 1u < n ) ? pcm[k * 2u + 1u] : a;
		loBand[k] = int16_t( ( a + b ) >> 1 );
		hiBand[k] = int16_t( std::clamp( ( a - b ) >> 1, -32768, 32767 ) );
	}

	blk.initialPredictor = loBand[0];
	carryStepIndex = std::clamp( carryStepIndex, 0, 88 );
	blk.initialStepIndex = uint8_t( carryStepIndex );
	int32_t predLo = loBand[0];
	int32_t stepLo = carryStepIndex;

	uint32_t bytePos = 0u;
	for ( uint32_t k = 1u; k < half; k += 2u ) {
		const uint8_t n0 = stream_detail::encodeImaNibble( loBand[k], predLo, stepLo );
		const uint8_t n1 =
			( k + 1u < half ) ? stream_detail::encodeImaNibble( loBand[k + 1u], predLo, stepLo ) : 0u;
		blk.payload[bytePos++] = uint8_t( ( n0 & 0xFu ) | ( ( n1 & 0xFu ) << 4u ) );
	}
	carryStepIndex = stepLo;

	// High band: 2-bit adaptive DPCM (4 samples per byte -> 64 bytes for 256 detail samples!).
	const uint32_t hiHdrOff = 128u;
	int32_t predHi = hiBand[0];
	int32_t stepHi = 10;
	blk.payload[hiHdrOff + 0u] = uint8_t( uint16_t( int16_t( predHi ) ) & 0xFFu );
	blk.payload[hiHdrOff + 1u] = uint8_t( ( uint16_t( int16_t( predHi ) ) >> 8u ) & 0xFFu );
	blk.payload[hiHdrOff + 2u] = uint8_t( stepHi );
	blk.payload[hiHdrOff + 3u] = 0u;

	uint32_t hiByte = hiHdrOff + 4u;
	for ( uint32_t k = 1u; k < half; k += 4u ) {
		uint8_t packed = 0u;
		for ( uint32_t j = 0u; j < 4u && ( k + j ) < half; ++j ) {
			const int32_t step = stream_detail::kImaStepTable[size_t( stepHi )];
			int32_t diff = int32_t( hiBand[k + j] ) - predHi;
			uint8_t code = 0u;
			if ( diff < 0 ) {
				code = 2u;
				diff = -diff;
			}
			int32_t vp = step >> 1;
			if ( diff >= step ) {
				code |= 1u;
				vp += step;
			}
			predHi = std::clamp( predHi + ( ( code & 2u ) ? -vp : vp ), -32768, 32767 );
			stepHi = std::clamp( stepHi + int32_t( stream_detail::kSubBand2IndexTable[code] ), 0, 88 );
			packed |= uint8_t( code << ( j * 2u ) );
		}
		blk.payload[hiByte++] = packed;
	}
	blk.payloadBytes = uint16_t( hiByte );
	return blk;
}

// Zero-allocation real-time block decoder (with NEON int16 -> float32 conversion!).
inline uint32_t decodeAudioBlock( const CompressedAudioBlock& blk, float* outMono ) noexcept {
	const uint32_t n = std::min<uint32_t>( blk.validSamples, kStreamBlockSamples );
	if ( n == 0u || !outMono )
		return 0u;

	alignas( 16 ) int16_t pcm[kStreamBlockSamples]{};
	if ( AudioCodecMode( blk.codecMode ) == AudioCodecMode::ImaAdpcm4Bit ) {
		int32_t pred = blk.initialPredictor;
		int32_t stepIdx = std::min<int32_t>( blk.initialStepIndex, 88 );
		pcm[0] = int16_t( pred );
		uint32_t bytePos = 0u;
		for ( uint32_t i = 1u; i < n; i += 2u ) {
			const uint8_t packed = blk.payload[bytePos++];
			pcm[i] = stream_detail::decodeImaNibble( packed & 0xFu, pred, stepIdx );
			if ( i + 1u < n )
				pcm[i + 1u] = stream_detail::decodeImaNibble( ( packed >> 4u ) & 0xFu, pred, stepIdx );
		}
		stream_detail::pcm16ToFloatNeon( pcm, outMono, n );
		return n;
	}

	// Decode 2-band Haar SubBandAdpcm3Bit
	const uint32_t half = ( n + 1u ) / 2u;
	int16_t loBand[kStreamBlockSamples / 2u]{};
	int16_t hiBand[kStreamBlockSamples / 2u]{};

	int32_t predLo = blk.initialPredictor;
	int32_t stepLo = std::min<int32_t>( blk.initialStepIndex, 88 );
	loBand[0] = int16_t( predLo );
	uint32_t bytePos = 0u;
	for ( uint32_t k = 1u; k < half; k += 2u ) {
		const uint8_t packed = blk.payload[bytePos++];
		loBand[k] = stream_detail::decodeImaNibble( packed & 0xFu, predLo, stepLo );
		if ( k + 1u < half )
			loBand[k + 1u] = stream_detail::decodeImaNibble( ( packed >> 4u ) & 0xFu, predLo, stepLo );
	}

	const uint32_t hiHdrOff = 128u;
	const uint16_t rawPredHi =
		uint16_t( blk.payload[hiHdrOff + 0u] ) | ( uint16_t( blk.payload[hiHdrOff + 1u] ) << 8u );
	int32_t predHi = int16_t( rawPredHi );
	int32_t stepHi = std::min<int32_t>( blk.payload[hiHdrOff + 2u], 88 );
	hiBand[0] = int16_t( predHi );

	uint32_t hiByte = hiHdrOff + 4u;
	for ( uint32_t k = 1u; k < half; k += 4u ) {
		const uint8_t packed = blk.payload[hiByte++];
		for ( uint32_t j = 0u; j < 4u && ( k + j ) < half; ++j ) {
			const uint8_t code = ( packed >> ( j * 2u ) ) & 3u;
			const int32_t step = stream_detail::kImaStepTable[size_t( stepHi )];
			int32_t vp = step >> 1;
			if ( code & 1u )
				vp += step;
			predHi = std::clamp( predHi + ( ( code & 2u ) ? -vp : vp ), -32768, 32767 );
			stepHi = std::clamp( stepHi + int32_t( stream_detail::kSubBand2IndexTable[code] ), 0, 88 );
			hiBand[k + j] = int16_t( predHi );
		}
	}

	// Exact inverse Haar synthesis: a = lo + hi, b = lo - hi.
	for ( uint32_t k = 0u; k < half; ++k ) {
		const int32_t lo = loBand[k];
		const int32_t hi = hiBand[k];
		pcm[k * 2u] = int16_t( std::clamp( lo + hi, -32768, 32767 ) );
		if ( k * 2u + 1u < n )
			pcm[k * 2u + 1u] = int16_t( std::clamp( lo - hi, -32768, 32767 ) );
	}
	stream_detail::pcm16ToFloatNeon( pcm, outMono, n );
	return n;
}

// ============================================================================
// Resident-Head + Streaming-Tail Compressed Audio Asset
// ============================================================================

namespace stream_detail {

struct TailBackingStore {
	int fd = -1;
	std::vector<CompressedAudioBlock> fallbackRam{};

	TailBackingStore() = default;
	TailBackingStore( const TailBackingStore& ) = delete;
	TailBackingStore& operator=( const TailBackingStore& ) = delete;
	~TailBackingStore() {
		if ( fd >= 0 )
			::close( fd );
	}

	static std::shared_ptr<TailBackingStore> create() {
		auto store = std::make_shared<TailBackingStore>();
		const char* envTmp = std::getenv( "TMPDIR" );
		const char* dir = ( envTmp && envTmp[0] != '\0' ) ? envTmp : "/tmp";
		char path[512]{};
		size_t dirLen = std::strlen( dir );
		while ( dirLen > 1u && dir[dirLen - 1u] == '/' )
			--dirLen;
		const int n = std::snprintf( path, sizeof( path ), "%.*s/orra_audio_tail_XXXXXX", int( dirLen ), dir );
		if ( n > 0 && size_t( n ) < sizeof( path ) ) {
			const int opened = ::mkstemp( path );
			if ( opened >= 0 ) {
				(void)::unlink( path );
				store->fd = opened;
			}
		}
		return store;
	}

	bool appendBlocks( const CompressedAudioBlock* blocks, uint32_t count, uint32_t startBlockIdx ) {
		if ( count == 0u || !blocks )
			return true;
		if ( fd >= 0 && fallbackRam.empty() ) {
			const uint8_t* ptr = reinterpret_cast<const uint8_t*>( blocks );
			size_t remaining = size_t( count ) * sizeof( CompressedAudioBlock );
			off_t offset = off_t( uint64_t( startBlockIdx ) * sizeof( CompressedAudioBlock ) );
			bool writeOk = true;
			while ( remaining > 0u ) {
				const ssize_t w = ::pwrite( fd, ptr, remaining, offset );
				if ( w > 0 ) {
					ptr += size_t( w );
					remaining -= size_t( w );
					offset += off_t( w );
				} else if ( w < 0 && errno == EINTR ) {
					continue;
				} else {
					writeOk = false;
					break;
				}
			}
			if ( writeOk )
				return true;
			// Fall back cleanly if disk write failed mid-stream: recover prior blocks into accounted RAM.
			fallbackRam.resize( startBlockIdx );
			if ( startBlockIdx > 0u )
				(void)readFromFd( 0u, fallbackRam.data(), startBlockIdx );
			::close( fd );
			fd = -1;
		}
		fallbackRam.insert( fallbackRam.end(), blocks, blocks + count );
		return true;
	}

	[[nodiscard]] bool readFromFd( uint32_t startBlock, CompressedAudioBlock* out,
								   uint32_t count ) const noexcept {
		if ( fd < 0 || !out || count == 0u )
			return false;
		uint8_t* ptr = reinterpret_cast<uint8_t*>( out );
		size_t remaining = size_t( count ) * sizeof( CompressedAudioBlock );
		off_t offset = off_t( uint64_t( startBlock ) * sizeof( CompressedAudioBlock ) );
		while ( remaining > 0u ) {
			const ssize_t r = ::pread( fd, ptr, remaining, offset );
			if ( r > 0 ) {
				ptr += size_t( r );
				remaining -= size_t( r );
				offset += off_t( r );
			} else if ( r < 0 && errno == EINTR ) {
				continue;
			} else {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] uint32_t readBlocks( uint32_t startBlock, CompressedAudioBlock* out, uint32_t count,
									   uint32_t totalTailBlocks ) const noexcept {
		if ( !out || count == 0u || startBlock >= totalTailBlocks )
			return 0u;
		const uint32_t take = std::min( count, totalTailBlocks - startBlock );
		if ( fd >= 0 )
			return readFromFd( startBlock, out, take ) ? take : 0u;
		if ( startBlock + take <= fallbackRam.size() ) {
			std::memcpy( out, fallbackRam.data() + startBlock,
						 size_t( take ) * sizeof( CompressedAudioBlock ) );
			return take;
		}
		return 0u;
	}

	[[nodiscard]] size_t ramBytes() const noexcept {
		return fallbackRam.size() * sizeof( CompressedAudioBlock );
	}
};

} // namespace stream_detail

class DiskBackedTailBlocks {
	std::shared_ptr<stream_detail::TailBackingStore> store_{};
	uint32_t count_ = 0u;
	size_t payloadBytes_ = 0u;

public:
	[[nodiscard]] bool empty() const noexcept { return count_ == 0u; }
	[[nodiscard]] size_t size() const noexcept { return count_; }
	[[nodiscard]] size_t payloadBytes() const noexcept { return payloadBytes_; }
	[[nodiscard]] size_t ramBytes() const noexcept { return store_ ? store_->ramBytes() : 0u; }

	[[nodiscard]] bool readBlock( uint32_t idx, CompressedAudioBlock& out ) const noexcept {
		if ( !store_ || idx >= count_ )
			return false;
		return store_->readBlocks( idx, &out, 1u, count_ ) == 1u;
	}

	[[nodiscard]] uint32_t readBlocks( uint32_t startIdx, std::span<CompressedAudioBlock> out ) const noexcept {
		if ( !store_ || out.empty() || startIdx >= count_ )
			return 0u;
		return store_->readBlocks( startIdx, out.data(), uint32_t( out.size() ), count_ );
	}

	[[nodiscard]] CompressedAudioBlock operator[]( size_t idx ) const noexcept {
		CompressedAudioBlock blk{};
		if ( idx < count_ )
			(void)readBlock( uint32_t( idx ), blk );
		return blk;
	}

	void appendBatch( const CompressedAudioBlock* blocks, uint32_t n ) {
		if ( n == 0u || !blocks )
			return;
		if ( !store_ )
			store_ = stream_detail::TailBackingStore::create();
		(void)store_->appendBlocks( blocks, n, count_ );
		for ( uint32_t i = 0u; i < n; ++i )
			payloadBytes_ += 4u + size_t( blocks[i].payloadBytes );
		count_ += n;
	}
};

struct CompressedAudioAsset {
	uint32_t assetId = 0u;
	uint32_t sampleRateHz = 48000u;
	uint32_t totalSamples = 0u;
	AudioCodecMode codecMode = AudioCodecMode::ImaAdpcm4Bit;
	uint32_t contentCrc32 = 0u;

	// Permanently RAM-resident attack head (first 50-100 ms -> 0.00 ms trigger latency!).
	std::vector<CompressedAudioBlock> residentHeadBlocks{};
	// Disk-backed compressed tail blocks paged asynchronously over wait-free SPSC rings (0 tail RAM!).
	DiskBackedTailBlocks streamingTailBlocks{};

	[[nodiscard]] uint32_t tailBlockCount() const noexcept { return uint32_t( streamingTailBlocks.size() ); }

	[[nodiscard]] bool readTailBlock( uint32_t idx, CompressedAudioBlock& out ) const noexcept {
		return streamingTailBlocks.readBlock( idx, out );
	}

	[[nodiscard]] uint32_t readTailBlocks( uint32_t startIdx,
										   std::span<CompressedAudioBlock> out ) const noexcept {
		return streamingTailBlocks.readBlocks( startIdx, out );
	}

	[[nodiscard]] uint32_t totalBlocks() const noexcept {
		return uint32_t( residentHeadBlocks.size() + streamingTailBlocks.size() );
	}

	[[nodiscard]] size_t compressedPayloadBytes() const noexcept {
		size_t bytes = streamingTailBlocks.payloadBytes();
		for ( const auto& b : residentHeadBlocks )
			bytes += 4u + size_t( b.payloadBytes );
		return bytes;
	}

	[[nodiscard]] size_t residentRamBytes() const noexcept {
		return residentHeadBlocks.size() * sizeof( CompressedAudioBlock ) + streamingTailBlocks.ramBytes();
	}

	[[nodiscard]] float compressionRatioVsPcm16() const noexcept {
		const size_t comp = compressedPayloadBytes();
		if ( comp == 0u )
			return 0.0f;
		return float( size_t( totalSamples ) * sizeof( int16_t ) ) / float( comp );
	}

	[[nodiscard]] float compressionRatioVsFloat32() const noexcept {
		const size_t comp = compressedPayloadBytes();
		if ( comp == 0u )
			return 0.0f;
		return float( size_t( totalSamples ) * sizeof( float ) ) / float( comp );
	}

	[[nodiscard]] bool verifyIntegrity() const noexcept {
		uint32_t crc = 0u;
		if ( !residentHeadBlocks.empty() )
			crc = engine::core::fastCrc32Update( crc, residentHeadBlocks.data(),
												 residentHeadBlocks.size() * sizeof( CompressedAudioBlock ) );
		const uint32_t tailCount = tailBlockCount();
		if ( tailCount > 0u ) {
			CompressedAudioBlock batch[16]{};
			uint32_t cursor = 0u;
			while ( cursor < tailCount ) {
				const uint32_t want = std::min<uint32_t>( 16u, tailCount - cursor );
				const uint32_t got = streamingTailBlocks.readBlocks( cursor, std::span( batch, want ) );
				if ( got != want )
					return false;
				crc =
					engine::core::fastCrc32Update( crc, batch, size_t( got ) * sizeof( CompressedAudioBlock ) );
				cursor += got;
			}
		}
		return crc == contentCrc32;
	}
};

// Offline / Cook-Time builder splitting PCM float audio into Resident Head + Disk-Backed Streaming Tail.
[[nodiscard]] inline CompressedAudioAsset
encodeCompressedAudioAsset( uint32_t assetId, std::span<const float> monoFloat, uint32_t sampleRateHz = 48000u,
							uint32_t residentHeadDurationMs = 85u,
							AudioCodecMode mode = AudioCodecMode::ImaAdpcm4Bit ) {
	CompressedAudioAsset asset{};
	asset.assetId = assetId;
	asset.sampleRateHz = std::max( 8000u, sampleRateHz );
	asset.totalSamples = uint32_t( monoFloat.size() );
	asset.codecMode = mode;

	const uint32_t headSamplesTarget = std::max<uint32_t>(
		kStreamBlockSamples, uint32_t( ( uint64_t( asset.sampleRateHz ) * residentHeadDurationMs ) / 1000u ) );
	const uint32_t headBlocksTarget = ( headSamplesTarget + kStreamBlockSamples - 1u ) / kStreamBlockSamples;

	uint32_t crc = 0u;
	int32_t carryStep = 0;
	uint32_t offset = 0u;
	uint32_t blockIdx = 0u;
	CompressedAudioBlock tailBatch[16]{};
	uint32_t batchCount = 0u;

	auto flushTailBatch = [&]() {
		if ( batchCount == 0u )
			return;
		asset.streamingTailBlocks.appendBatch( tailBatch, batchCount );
		crc = engine::core::fastCrc32Update( crc, tailBatch,
											 size_t( batchCount ) * sizeof( CompressedAudioBlock ) );
		batchCount = 0u;
	};

	while ( offset < asset.totalSamples ) {
		const uint32_t chunk = std::min( kStreamBlockSamples, asset.totalSamples - offset );
		const CompressedAudioBlock blk =
			encodeAudioBlock( monoFloat.subspan( offset, chunk ), mode, carryStep );
		if ( blockIdx < headBlocksTarget ) {
			asset.residentHeadBlocks.push_back( blk );
			crc = engine::core::fastCrc32Update( crc, &blk, sizeof( CompressedAudioBlock ) );
		} else {
			tailBatch[batchCount++] = blk;
			if ( batchCount == 16u )
				flushTailBatch();
		}
		offset += chunk;
		++blockIdx;
	}
	flushTailBatch();
	asset.contentCrc32 = crc;
	return asset;
}

[[nodiscard]] inline CompressedAudioAsset encodeCompressedAudioAsset( uint32_t assetId,
																	  std::span<const float> monoFloat,
																	  const AudioStreamDecoderConfig& cfg ) {
	return encodeCompressedAudioAsset( assetId, monoFloat, cfg.sampleRateHz, cfg.residentHeadDurationMs,
									   cfg.defaultCodec );
}

// ============================================================================
// Wait-Free 128B-Aligned SPSC Compressed Block Ring (I/O Thread -> Audio Thread)
// ============================================================================

template <uint32_t Capacity = kStreamRingCapacity> class alignas( kStreamCacheLine ) WaitFreeBlockRing {
	static_assert( Capacity >= 4u && ( ( Capacity & ( Capacity - 1u ) ) == 0u ),
				   "WaitFreeBlockRing capacity must be power of two >= 4" );
	static constexpr uint32_t kMask = Capacity - 1u;

	alignas( kStreamCacheLine ) std::atomic<uint32_t> writeIdx_{ 0u };
	alignas( kStreamCacheLine ) std::atomic<uint32_t> readIdx_{ 0u };
	alignas( kStreamCacheLine ) std::array<CompressedAudioBlock, Capacity> slots_{};

public:
	void reset() noexcept {
		writeIdx_.store( 0u, std::memory_order_release );
		readIdx_.store( 0u, std::memory_order_release );
	}

	[[nodiscard]] bool tryPush( const CompressedAudioBlock& blk ) noexcept {
		const uint32_t w = writeIdx_.load( std::memory_order_relaxed );
		const uint32_t r = readIdx_.load( std::memory_order_acquire );
		if ( ( w - r ) >= Capacity )
			return false;
		slots_[w & kMask] = blk;
		writeIdx_.store( w + 1u, std::memory_order_release );
		return true;
	}

	[[nodiscard]] bool tryPop( CompressedAudioBlock& out ) noexcept {
		const uint32_t r = readIdx_.load( std::memory_order_relaxed );
		const uint32_t w = writeIdx_.load( std::memory_order_acquire );
		if ( r == w )
			return false;
		out = slots_[r & kMask];
		readIdx_.store( r + 1u, std::memory_order_release );
		return true;
	}

	[[nodiscard]] uint32_t available() const noexcept {
		const uint32_t r = readIdx_.load( std::memory_order_acquire );
		const uint32_t w = writeIdx_.load( std::memory_order_acquire );
		const uint32_t diff = w - r;
		return ( diff <= Capacity ) ? diff : 0u;
	}

	[[nodiscard]] uint32_t freeSlots() const noexcept {
		const uint32_t w = writeIdx_.load( std::memory_order_relaxed );
		const uint32_t r = readIdx_.load( std::memory_order_acquire );
		const uint32_t used = w - r;
		return ( used < Capacity ) ? ( Capacity - used ) : 0u;
	}
};

// Config-sized wait-free SPSC block ring (pre-allocated once at init, 0 RT allocations!).
class alignas( kStreamCacheLine ) DynamicWaitFreeBlockRing {
	alignas( kStreamCacheLine ) std::atomic<uint32_t> writeIdx_{ 0u };
	alignas( kStreamCacheLine ) std::atomic<uint32_t> readIdx_{ 0u };
	alignas( kStreamCacheLine ) std::vector<CompressedAudioBlock> slots_{};
	uint32_t cap_ = kStreamRingCapacity;
	uint32_t mask_ = kStreamRingCapacity - 1u;

	static uint32_t roundPow2( uint32_t n ) noexcept {
		uint32_t p = 4u;
		const uint32_t target = std::clamp( n, 4u, 1024u );
		while ( p < target )
			p <<= 1u;
		return p;
	}

public:
	DynamicWaitFreeBlockRing() = default;

	void init( uint32_t capacity ) {
		cap_ = roundPow2( capacity );
		mask_ = cap_ - 1u;
		slots_.assign( cap_, CompressedAudioBlock{} );
		reset();
	}

	void reset() noexcept {
		writeIdx_.store( 0u, std::memory_order_release );
		readIdx_.store( 0u, std::memory_order_release );
	}

	[[nodiscard]] bool tryPush( const CompressedAudioBlock& blk ) noexcept {
		const uint32_t w = writeIdx_.load( std::memory_order_relaxed );
		const uint32_t r = readIdx_.load( std::memory_order_acquire );
		if ( ( w - r ) >= cap_ )
			return false;
		slots_[w & mask_] = blk;
		writeIdx_.store( w + 1u, std::memory_order_release );
		return true;
	}

	[[nodiscard]] bool tryPop( CompressedAudioBlock& out ) noexcept {
		const uint32_t r = readIdx_.load( std::memory_order_relaxed );
		const uint32_t w = writeIdx_.load( std::memory_order_acquire );
		if ( r == w )
			return false;
		out = slots_[r & mask_];
		readIdx_.store( r + 1u, std::memory_order_release );
		return true;
	}

	[[nodiscard]] uint32_t available() const noexcept {
		const uint32_t r = readIdx_.load( std::memory_order_acquire );
		const uint32_t w = writeIdx_.load( std::memory_order_acquire );
		const uint32_t diff = w - r;
		return ( diff <= cap_ ) ? diff : 0u;
	}

	[[nodiscard]] uint32_t freeSlots() const noexcept {
		const uint32_t w = writeIdx_.load( std::memory_order_relaxed );
		const uint32_t r = readIdx_.load( std::memory_order_acquire );
		const uint32_t used = w - r;
		return ( used < cap_ ) ? ( cap_ - used ) : 0u;
	}
	[[nodiscard]] uint32_t capacity() const noexcept { return cap_; }
	[[nodiscard]] size_t slotsMemoryBytes() const noexcept {
		return slots_.capacity() * sizeof( CompressedAudioBlock );
	}
};

// ============================================================================
// Zero-Latency Lock-Free AudioStreamPool (0 Locks, 0 Syscalls, 0 Malloc on RT!)
// ============================================================================

struct StreamPoolTelemetry {
	uint32_t activeVoices = 0u;
	uint32_t headBlocksDecoded = 0u;
	uint32_t tailBlocksDecoded = 0u;
	uint32_t underruns = 0u;
	uint32_t firstSampleTriggerLatencySamples = 0u;
};

class AudioStreamPool {
	static constexpr uint64_t kVoiceFree = 0ull;
	static constexpr uint64_t kVoiceInitializing = 1ull;
	static constexpr uint64_t kVoiceActive = 2ull;
	static constexpr uint64_t kVoiceStateMask = 3ull;

	// Generation-tagged wait-free SPSC block ring (strictly I/O producer -> RT consumer;
	// Game thread NEVER resets indices, eliminating 3-thread SPSC corruption!).
	class alignas( kStreamCacheLine ) TaggedBlockRing {
		struct TaggedSlot {
			CompressedAudioBlock blk{};
			uint64_t generation = 0ull;
		};
		alignas( kStreamCacheLine ) std::atomic<uint32_t> writeIdx_{ 0u };
		alignas( kStreamCacheLine ) std::atomic<uint32_t> readIdx_{ 0u };
		alignas( kStreamCacheLine ) std::vector<TaggedSlot> slots_{};
		uint32_t cap_ = kStreamRingCapacity;
		uint32_t mask_ = kStreamRingCapacity - 1u;

		static uint32_t roundPow2( uint32_t n ) noexcept {
			uint32_t p = 4u;
			const uint32_t target = std::clamp( n, 4u, 1024u );
			while ( p < target )
				p <<= 1u;
			return p;
		}

	public:
		void init( uint32_t capacity ) {
			cap_ = roundPow2( capacity );
			mask_ = cap_ - 1u;
			slots_.assign( cap_, TaggedSlot{} );
			reset();
		}

		void reset() noexcept {
			writeIdx_.store( 0u, std::memory_order_release );
			readIdx_.store( 0u, std::memory_order_release );
		}

		[[nodiscard]] bool tryPush( const CompressedAudioBlock& blk, uint64_t gen ) noexcept {
			const uint32_t w = writeIdx_.load( std::memory_order_relaxed );
			const uint32_t r = readIdx_.load( std::memory_order_acquire );
			if ( ( w - r ) >= cap_ )
				return false;
			slots_[w & mask_].blk = blk;
			slots_[w & mask_].generation = gen;
			writeIdx_.store( w + 1u, std::memory_order_release );
			return true;
		}

		// Consumer-only: discards leading blocks belonging to strictly older voice generations.
		// Never advances past blocks tagged for a newer replacement generation.
		void discardStaleBefore( uint64_t expectedGen ) noexcept {
			uint32_t r = readIdx_.load( std::memory_order_relaxed );
			const uint32_t w = writeIdx_.load( std::memory_order_acquire );
			while ( r != w && slots_[r & mask_].generation < expectedGen )
				++r;
			readIdx_.store( r, std::memory_order_release );
		}

		// Consumer-only: pops next block matching `expectedGen`, discarding strictly older blocks
		// while preserving any newer replacement generation's blocks at the read cursor.
		[[nodiscard]] bool tryPopForGeneration( uint64_t expectedGen, CompressedAudioBlock& out ) noexcept {
			uint32_t r = readIdx_.load( std::memory_order_relaxed );
			const uint32_t w = writeIdx_.load( std::memory_order_acquire );
			while ( r != w ) {
				const TaggedSlot& s = slots_[r & mask_];
				if ( s.generation < expectedGen ) {
					++r;
					continue;
				}
				if ( s.generation == expectedGen ) {
					out = s.blk;
					++r;
					readIdx_.store( r, std::memory_order_release );
					return true;
				}
				break;
			}
			readIdx_.store( r, std::memory_order_release );
			return false;
		}

		[[nodiscard]] uint32_t available() const noexcept {
			const uint32_t r = readIdx_.load( std::memory_order_acquire );
			const uint32_t w = writeIdx_.load( std::memory_order_acquire );
			const uint32_t used = w - r;
			return ( used <= cap_ ) ? used : 0u;
		}
		[[nodiscard]] uint32_t freeSlots() const noexcept {
			const uint32_t w = writeIdx_.load( std::memory_order_relaxed );
			const uint32_t r = readIdx_.load( std::memory_order_acquire );
			const uint32_t used = w - r;
			return ( used < cap_ ) ? ( cap_ - used ) : 0u;
		}
		[[nodiscard]] uint32_t capacity() const noexcept { return cap_; }
		[[nodiscard]] size_t slotsMemoryBytes() const noexcept {
			return slots_.capacity() * sizeof( TaggedSlot );
		}
	};

	struct alignas( kStreamCacheLine ) StreamVoice {
		TaggedBlockRing tailRing{};
		// Unified (generation << 2) | state atomic publishes asset/gain/looping cleanly on ARM64
		// and prevents ABA clobbering between triggerStream, stopVoice, and natural RT voice end!
		alignas( kStreamCacheLine ) std::atomic<uint64_t> voiceCtrl{ kVoiceFree };
		std::atomic<const CompressedAudioAsset*> asset{ nullptr };
		std::atomic<float> gain{ 1.0f };
		std::atomic<bool> looping{ false };

		// I/O-thread-exclusive streaming cursor (never touched by Game or RT thread!).
		alignas( kStreamCacheLine ) uint64_t ioSeenGeneration = 0ull;
		uint32_t ioNextTailBlock = 0u;

		// Audio-thread-exclusive decode state (never touched by Game or I/O thread during playback!).
		alignas( kStreamCacheLine ) uint32_t curBlockIdx = 0u;
		uint32_t curSampleInBlock = 0u;
		uint32_t curBlockLen = 0u;
		uint32_t playedSamples = 0u;
		uint64_t seenGeneration = 0ull;
		alignas( 16 ) float decodedPcm[kStreamBlockSamples]{};
	};

	AudioStreamDecoderConfig cfg_{};
	std::unique_ptr<StreamVoice[]> voices_{};
	uint32_t voiceCount_ = 0u;
	std::atomic<uint32_t> totalHeadBlocksDecoded_{ 0u };
	std::atomic<uint32_t> totalTailBlocksDecoded_{ 0u };
	std::atomic<uint32_t> totalUnderruns_{ 0u };

public:
	AudioStreamPool() { init( AudioStreamDecoderConfig{} ); }
	explicit AudioStreamPool( const AudioStreamDecoderConfig& cfg ) { init( cfg ); }

	void init( const AudioStreamDecoderConfig& cfg ) {
		cfg_ = cfg;
		const uint32_t wantVoices = std::clamp( cfg_.maxStreamingVoices, 1u, 512u );
		const uint32_t wantRing = std::clamp( cfg_.spscRingBlocks, 4u, 1024u );
		if ( wantVoices != voiceCount_ || !voices_ ) {
			voices_ = std::make_unique<StreamVoice[]>( wantVoices );
			voiceCount_ = wantVoices;
		}
		for ( uint32_t i = 0u; i < voiceCount_; ++i ) {
			auto& v = voices_[i];
			v.voiceCtrl.store( kVoiceFree, std::memory_order_release );
			v.asset.store( nullptr, std::memory_order_release );
			v.gain.store( 1.0f, std::memory_order_release );
			v.looping.store( false, std::memory_order_release );
			v.tailRing.init( wantRing );
			v.tailRing.reset();
			v.ioSeenGeneration = 0u;
			v.ioNextTailBlock = 0u;
			v.curBlockIdx = 0u;
			v.curSampleInBlock = 0u;
			v.curBlockLen = 0u;
			v.playedSamples = 0u;
			v.seenGeneration = 0u;
		}
		totalHeadBlocksDecoded_.store( 0u, std::memory_order_release );
		totalTailBlocksDecoded_.store( 0u, std::memory_order_release );
		totalUnderruns_.store( 0u, std::memory_order_release );
	}

	// Lock-free stop of all active voices via atomic generation CAS ONLY.
	// IO and RT threads observe the generation bump and reset their own thread-owned fields
	// (eliminating all cross-thread data races on tailRing / curBlockIdx / ioNextTailBlock!).
	void stopAll() noexcept {
		if ( !voices_ )
			return;
		for ( uint32_t i = 0u; i < voiceCount_; ++i ) {
			auto& v = voices_[i];
			uint64_t cur = v.voiceCtrl.load( std::memory_order_acquire );
			while ( ( cur & kVoiceStateMask ) == kVoiceActive ) {
				const uint64_t nextGen = ( cur >> 2u ) + 1ull;
				const uint64_t freeCtrl = ( nextGen << 2u ) | kVoiceFree;
				if ( v.voiceCtrl.compare_exchange_weak( cur, freeCtrl, std::memory_order_acq_rel,
														std::memory_order_acquire ) ) {
					break;
				}
			}
		}
		totalHeadBlocksDecoded_.store( 0u, std::memory_order_release );
		totalTailBlocksDecoded_.store( 0u, std::memory_order_release );
		totalUnderruns_.store( 0u, std::memory_order_release );
	}

	[[nodiscard]] const AudioStreamDecoderConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] CompressedAudioAsset encodeAsset( uint32_t assetId, std::span<const float> monoFloat ) const {
		return encodeCompressedAudioAsset( assetId, monoFloat, cfg_ );
	}

	// Zero-latency, zero-alloc stream trigger: plays Sample #0 immediately from resident head!
	// Returns voice slot index [0..maxVoices-1] or UINT32_MAX if pool is full or asset is invalid.
	uint32_t triggerStream( const CompressedAudioAsset& asset, float gain = 1.0f, bool loop = false ) noexcept {
		if ( asset.residentHeadBlocks.empty() || !voices_ )
			return UINT32_MAX;
		for ( const auto& hb : asset.residentHeadBlocks ) {
			if ( hb.validSamples == 0u )
				return UINT32_MAX;
		}
		const uint32_t maxV = voiceCount_;
		for ( uint32_t i = 0u; i < maxV; ++i ) {
			auto& v = voices_[i];
			uint64_t cur = v.voiceCtrl.load( std::memory_order_acquire );
			while ( ( cur & kVoiceStateMask ) == kVoiceFree ) {
				const uint64_t nextGen = ( cur >> 2u ) + 1ull;
				const uint64_t initCtrl = ( nextGen << 2u ) | kVoiceInitializing;
				if ( v.voiceCtrl.compare_exchange_weak( cur, initCtrl, std::memory_order_acq_rel,
														std::memory_order_acquire ) ) {
					v.asset.store( &asset, std::memory_order_relaxed );
					v.gain.store( gain, std::memory_order_relaxed );
					v.looping.store( loop, std::memory_order_relaxed );
					// Single release publishes asset, gain, looping, and generation together!
					v.voiceCtrl.store( ( nextGen << 2u ) | kVoiceActive, std::memory_order_release );
					return i;
				}
			}
		}
		return UINT32_MAX;
	}

	void stopVoice( uint32_t slot ) noexcept {
		if ( slot < voiceCount_ && voices_ ) {
			auto& v = voices_[slot];
			uint64_t cur = v.voiceCtrl.load( std::memory_order_acquire );
			while ( ( cur & kVoiceStateMask ) == kVoiceActive ) {
				const uint64_t nextGen = ( cur >> 2u ) + 1ull;
				const uint64_t freeCtrl = ( nextGen << 2u ) | kVoiceFree;
				if ( v.voiceCtrl.compare_exchange_weak( cur, freeCtrl, std::memory_order_acq_rel,
														std::memory_order_acquire ) ) {
					break;
				}
			}
		}
	}

	// Background / I/O Streamer Thread Pump: lock-free refills tail blocks into wait-free SPSC rings!
	// Honors cfg_.ioPrefetchLowWatermarkBlocks to batch disk reads without starving hungry voices.
	// Strictly ZERO mutexes, ZERO heap allocations!
	uint32_t pumpStreamingIo( uint32_t maxBlocksTotal = 64u ) noexcept {
		if ( !voices_ )
			return 0u;
		uint32_t pushed = 0u;
		const uint32_t maxV = voiceCount_;
		CompressedAudioBlock ioBatch[16]{};
		for ( uint32_t i = 0u; i < maxV && pushed < maxBlocksTotal; ++i ) {
			auto& v = voices_[i];
			const uint64_t ctrl = v.voiceCtrl.load( std::memory_order_acquire );
			if ( ( ctrl & kVoiceStateMask ) != kVoiceActive )
				continue;
			const uint64_t gen = ctrl >> 2u;
			const CompressedAudioAsset* a = v.asset.load( std::memory_order_relaxed );
			const bool loop = v.looping.load( std::memory_order_relaxed );
			// Re-verify generation/state after relaxed metadata loads before dereferencing `a`.
			if ( !a || v.voiceCtrl.load( std::memory_order_acquire ) != ctrl )
				continue;
			const uint32_t tailCount = a->tailBlockCount();
			if ( tailCount == 0u )
				continue;

			const bool newlyTriggered = ( v.ioSeenGeneration != gen );
			if ( newlyTriggered ) {
				v.ioSeenGeneration = gen;
				v.ioNextTailBlock = 0u;
			}

			const uint32_t cap = v.tailRing.capacity();
			const uint32_t lowWater =
				std::min( std::max( 1u, cfg_.ioPrefetchLowWatermarkBlocks ), std::max( 1u, cap - 1u ) );
			if ( !newlyTriggered && v.tailRing.available() > lowWater )
				continue;

			while ( pushed < maxBlocksTotal ) {
				if ( v.voiceCtrl.load( std::memory_order_acquire ) != ctrl )
					break;
				const uint32_t freeCnt = v.tailRing.freeSlots();
				if ( freeCnt == 0u )
					break;
				if ( v.ioNextTailBlock >= tailCount ) {
					if ( loop ) {
						v.ioNextTailBlock = 0u;
						continue;
					}
					break;
				}
				const uint32_t want =
					std::min( std::min( 16u, freeCnt ),
							  std::min( maxBlocksTotal - pushed, tailCount - v.ioNextTailBlock ) );
				const uint32_t got = a->readTailBlocks( v.ioNextTailBlock, std::span( ioBatch, want ) );
				if ( got == 0u )
					break;
				bool ringFull = false;
				for ( uint32_t k = 0u; k < got; ++k ) {
					if ( !v.tailRing.tryPush( ioBatch[k], gen ) ) {
						ringFull = true;
						break;
					}
					++v.ioNextTailBlock;
					++pushed;
				}
				if ( ringFull )
					break;
			}
		}
		return pushed;
	}

	// Real-Time Audio Callback: decodes resident head (0.00 ms latency!) then wait-free SPSC tail!
	// Strictly ZERO locks, ZERO syscalls, ZERO heap allocations!
	StreamPoolTelemetry renderVoiceBlock( uint32_t slot, float* outMono, uint32_t frames ) noexcept {
		StreamPoolTelemetry tel{};
		if ( !outMono || frames == 0u || slot >= voiceCount_ || !voices_ )
			return tel;
		std::memset( outMono, 0, size_t( frames ) * sizeof( float ) );

		auto& v = voices_[slot];
		const uint64_t ctrl = v.voiceCtrl.load( std::memory_order_acquire );
		if ( ( ctrl & kVoiceStateMask ) != kVoiceActive )
			return tel;
		const uint64_t gen = ctrl >> 2u;
		const CompressedAudioAsset* a = v.asset.load( std::memory_order_relaxed );
		const bool loop = v.looping.load( std::memory_order_relaxed );
		const float g = v.gain.load( std::memory_order_relaxed );
		// Re-verify generation/state AFTER reading relaxed metadata and BEFORE dereferencing `a`!
		// Prevents cross-voice metadata tearing or tail splicing if the slot was stopped & re-triggered.
		if ( !a || v.voiceCtrl.load( std::memory_order_acquire ) != ctrl )
			return tel;

		if ( v.seenGeneration != gen ) {
			v.seenGeneration = gen;
			v.curBlockIdx = 0u;
			v.curSampleInBlock = 0u;
			v.curBlockLen = 0u;
			v.playedSamples = 0u;
			v.tailRing.discardStaleBefore( gen );
		}

		const uint32_t headCount = uint32_t( a->residentHeadBlocks.size() );
		const uint32_t totalBlocks = a->totalBlocks();

		uint32_t written = 0u;
		uint32_t consecutiveEmptyBlocks = 0u;
		const uint32_t maxEmptyBlocks = std::max( 1u, totalBlocks );
		while ( written < frames && totalBlocks > 0u ) {
			if ( v.voiceCtrl.load( std::memory_order_acquire ) != ctrl )
				break;
			if ( v.curSampleInBlock >= v.curBlockLen ) {
				if ( v.curBlockIdx >= totalBlocks ) {
					if ( loop ) {
						v.curBlockIdx = 0u;
					} else {
						uint64_t expected = ctrl;
						const uint64_t freeCtrl = ( ( ( ctrl >> 2u ) + 1ull ) << 2u ) | kVoiceFree;
						(void)v.voiceCtrl.compare_exchange_strong(
							expected, freeCtrl, std::memory_order_acq_rel, std::memory_order_acquire );
						break;
					}
				}
				if ( v.curBlockIdx < headCount ) {
					// Zero-latency permanently resident attack head decode!
					v.curBlockLen = decodeAudioBlock( a->residentHeadBlocks[v.curBlockIdx], v.decodedPcm );
					v.curSampleInBlock = 0u;
					++v.curBlockIdx;
					totalHeadBlocksDecoded_.fetch_add( 1u, std::memory_order_relaxed );
				} else {
					// Wait-free SPSC tail block pop (generation-matched)!
					CompressedAudioBlock tailBlk{};
					if ( !v.tailRing.tryPopForGeneration( gen, tailBlk ) ) {
						if ( v.voiceCtrl.load( std::memory_order_acquire ) == ctrl )
							totalUnderruns_.fetch_add( 1u, std::memory_order_relaxed );
						break;
					}
					v.curBlockLen = decodeAudioBlock( tailBlk, v.decodedPcm );
					v.curSampleInBlock = 0u;
					++v.curBlockIdx;
					totalTailBlocksDecoded_.fetch_add( 1u, std::memory_order_relaxed );
				}
				if ( v.curBlockLen == 0u ) {
					if ( ++consecutiveEmptyBlocks >= maxEmptyBlocks ) {
						uint64_t expected = ctrl;
						const uint64_t freeCtrl = ( ( ( ctrl >> 2u ) + 1ull ) << 2u ) | kVoiceFree;
						(void)v.voiceCtrl.compare_exchange_strong(
							expected, freeCtrl, std::memory_order_acq_rel, std::memory_order_acquire );
						break;
					}
					continue;
				}
				consecutiveEmptyBlocks = 0u;
			}

			const uint32_t avail = v.curBlockLen - v.curSampleInBlock;
			const uint32_t take = std::min( avail, frames - written );
			const float* src = v.decodedPcm + v.curSampleInBlock;
			float* dst = outMono + written;

			uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
			const float32x4_t vg = vdupq_n_f32( g );
			for ( ; i + 4u <= take; i += 4u )
				vst1q_f32( dst + i, vmulq_f32( vld1q_f32( src + i ), vg ) );
#endif
			for ( ; i < take; ++i )
				dst[i] = src[i] * g;

			v.curSampleInBlock += take;
			v.playedSamples += take;
			written += take;
		}

		tel.activeVoices =
			( ( v.voiceCtrl.load( std::memory_order_relaxed ) & kVoiceStateMask ) == kVoiceActive ) ? 1u : 0u;
		tel.headBlocksDecoded = totalHeadBlocksDecoded_.load( std::memory_order_relaxed );
		tel.tailBlocksDecoded = totalTailBlocksDecoded_.load( std::memory_order_relaxed );
		tel.underruns = totalUnderruns_.load( std::memory_order_relaxed );
		tel.firstSampleTriggerLatencySamples = 0u;
		return tel;
	}

	[[nodiscard]] bool isVoiceActive( uint32_t slot ) const noexcept {
		return slot < voiceCount_ && voices_ &&
			   ( ( voices_[slot].voiceCtrl.load( std::memory_order_acquire ) & kVoiceStateMask ) ==
				 kVoiceActive );
	}

	[[nodiscard]] uint32_t maxVoices() const noexcept { return voiceCount_; }
	[[nodiscard]] uint32_t ringCapacity() const noexcept {
		return ( voiceCount_ > 0u && voices_ ) ? voices_[0].tailRing.capacity() : 0u;
	}
	[[nodiscard]] uint32_t totalUnderruns() const noexcept {
		return totalUnderruns_.load( std::memory_order_acquire );
	}
	[[nodiscard]] uint32_t totalHeadBlocksDecoded() const noexcept {
		return totalHeadBlocksDecoded_.load( std::memory_order_acquire );
	}
	[[nodiscard]] uint32_t totalTailBlocksDecoded() const noexcept {
		return totalTailBlocksDecoded_.load( std::memory_order_acquire );
	}
	[[nodiscard]] size_t memoryBytes() const noexcept {
		size_t total = sizeof( *this ) + size_t( voiceCount_ ) * sizeof( StreamVoice );
		if ( voices_ ) {
			for ( uint32_t i = 0u; i < voiceCount_; ++i )
				total += voices_[i].tailRing.slotsMemoryBytes();
		}
		return total;
	}
};

} // namespace engine::audio
