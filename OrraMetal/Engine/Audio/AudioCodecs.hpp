#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __APPLE__ )
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#endif

namespace engine::audio {

// ============================================================================
// OrraMetal Production Multi-Format Native Audio Codec Suite
//
// Strictly Engine-generic, lockless hot paths, 0 steady-state audio-thread
// allocations:
//   1. Native WAV / RIFF / RF64 Decoder:
//      PCM 8u / 16s / 24s / 32s, IEEE float32 / float64, WAVE_FORMAT_EXTENSIBLE,
//      arbitrary chunk skipping (JUNK/LIST/bext/fact/cue/iXML), `smpl` loop points.
//   2. Native Pure C++20 Lossless FLAC Decoder (RFC 9639):
//      fLaC marker, STREAMINFO, CRC-8 header & CRC-16 footer verification,
//      UTF-8 frame/sample numbers, CONSTANT / VERBATIM / FIXED (0..4) /
//      LPC (1..32), Rice (0000) & Rice2 (0001) + escape partitions, wasted bits,
//      Independent / Left-Side / Right-Side / Mid-Side stereo decorrelation.
//   3. Native Apple CoreAudio / AudioToolbox Hardware-Accelerated Decoder:
//      AAC/M4A, MP3, ALAC, Opus, CAF, AIFF via ExtAudioFileOpenURL and
//      AudioFileOpenWithCallbacks + ExtAudioFileWrapAudioFileID + ExtAudioFileRead.
//   4. Zero-Allocation Streaming SPSC Ring Decoder (`ZeroAllocAudioStreamDecoder`):
//      Pre-allocated 128-byte cache-line-aligned wait-free SPSC Float32 ring +
//      pre-allocated decode scratch buffers: 0 locks, 0 RT heap allocations.
// ============================================================================

inline constexpr size_t kAudioCodecCacheLine = 128u;

// ============================================================================
// Strict Mirrored Config Schema
// Mirrors: OrraMetal/Engine/Config/Audio/audio_codecs_config.json
// ============================================================================

struct AudioCodecsConfig {
	uint32_t schemaVersion = 1u;
	uint64_t maxFileBytes = 536870912ull; // 0 = unbounded
	uint64_t maxDecodedFrames = 0ull;	  // 0 = unbounded
	uint32_t maxChannels = 16u;
	uint32_t ringCapacityFrames = 16384u;
	uint32_t decodeChunkFrames = 1024u;
	bool verifyFlacCrc = true;
	bool enableAppleAudioToolbox = true;
	uint32_t defaultOutputSampleRateHz = 48000u;

	[[nodiscard]] constexpr bool operator==( const AudioCodecsConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<AudioCodecsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		AudioCodecsConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.maxFileBytes = static_cast<uint64_t>( r.requireInt64AtLeast( "max_file_bytes", 0ll ) );
		cfg.maxDecodedFrames = static_cast<uint64_t>( r.requireInt64AtLeast( "max_decoded_frames", 0ll ) );
		cfg.maxChannels = r.requireUint( "max_channels", 1u, 64u );
		cfg.ringCapacityFrames = r.requirePowerOfTwoUint( "ring_capacity_frames", 256u, 1048576u );
		cfg.decodeChunkFrames = r.requireUint( "decode_chunk_frames", 64u, 65536u );
		cfg.verifyFlacCrc = r.requireBool( "verify_flac_crc" );
		cfg.enableAppleAudioToolbox = r.requireBool( "enable_apple_audiotoolbox" );
		cfg.defaultOutputSampleRateHz = r.requireUint( "default_output_sample_rate_hz", 8000u, 384000u );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AudioCodecsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<AudioCodecsConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AudioCodecsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AudioCodecsConfig>( "Audio/AudioCodecs" );
	}
};

// ============================================================================
// Formats, Diagnostics & Decoded Audio Structures
// ============================================================================

enum class AudioContainerFormat : uint8_t {
	Unknown = 0u,
	WavRiff = 1u,
	Flac = 2u,
	AacM4a = 3u,
	Mp3 = 4u,
	Alac = 5u,
	Opus = 6u,
	Caf = 7u,
	Aiff = 8u,
	OggVorbis = 9u,
};

[[nodiscard]] inline constexpr std::string_view audioContainerFormatName( AudioContainerFormat fmt ) noexcept {
	switch ( fmt ) {
		case AudioContainerFormat::Unknown:
			return "unknown";
		case AudioContainerFormat::WavRiff:
			return "wav_riff";
		case AudioContainerFormat::Flac:
			return "flac";
		case AudioContainerFormat::AacM4a:
			return "aac_m4a";
		case AudioContainerFormat::Mp3:
			return "mp3";
		case AudioContainerFormat::Alac:
			return "alac";
		case AudioContainerFormat::Opus:
			return "opus";
		case AudioContainerFormat::Caf:
			return "caf";
		case AudioContainerFormat::Aiff:
			return "aiff";
		case AudioContainerFormat::OggVorbis:
			return "ogg_vorbis";
	}
	return "unknown";
}

enum class AudioChannelLayout : uint8_t {
	Unknown = 0u,
	Mono = 1u,
	Stereo = 2u,
	Quad = 3u,
	Surround51 = 4u,
	Surround71 = 5u,
	Ambisonics1stOrder = 6u,
	Ambisonics2ndOrder = 7u,
	Ambisonics3rdOrder = 8u,
	Custom = 9u,
};

[[nodiscard]] inline constexpr std::string_view audioChannelLayoutName( AudioChannelLayout layout ) noexcept {
	switch ( layout ) {
		case AudioChannelLayout::Unknown:
			return "unknown";
		case AudioChannelLayout::Mono:
			return "mono";
		case AudioChannelLayout::Stereo:
			return "stereo";
		case AudioChannelLayout::Quad:
			return "quad";
		case AudioChannelLayout::Surround51:
			return "surround_5_1";
		case AudioChannelLayout::Surround71:
			return "surround_7_1";
		case AudioChannelLayout::Ambisonics1stOrder:
			return "ambisonics_1st_order";
		case AudioChannelLayout::Ambisonics2ndOrder:
			return "ambisonics_2nd_order";
		case AudioChannelLayout::Ambisonics3rdOrder:
			return "ambisonics_3rd_order";
		case AudioChannelLayout::Custom:
			return "custom";
	}
	return "unknown";
}

[[nodiscard]] inline constexpr AudioChannelLayout inferDefaultChannelLayout( uint32_t channels,
																			 uint32_t wavChannelMask = 0u ) noexcept {
	if ( wavChannelMask != 0u ) {
		if ( channels == 1u && wavChannelMask == 0x4u ) {
			return AudioChannelLayout::Mono;
		}
		if ( channels == 2u && wavChannelMask == 0x3u ) {
			return AudioChannelLayout::Stereo;
		}
		if ( channels == 4u && ( wavChannelMask == 0x33u || wavChannelMask == 0x107u ) ) {
			return AudioChannelLayout::Quad;
		}
		if ( channels == 6u && ( wavChannelMask == 0x3Fu || wavChannelMask == 0x60Fu ) ) {
			return AudioChannelLayout::Surround51;
		}
		if ( channels == 8u && ( wavChannelMask == 0x63Fu || wavChannelMask == 0xFFu ) ) {
			return AudioChannelLayout::Surround71;
		}
	}
	switch ( channels ) {
		case 0u:
			return AudioChannelLayout::Unknown;
		case 1u:
			return AudioChannelLayout::Mono;
		case 2u:
			return AudioChannelLayout::Stereo;
		case 4u:
			return AudioChannelLayout::Quad;
		case 6u:
			return AudioChannelLayout::Surround51;
		case 8u:
			return AudioChannelLayout::Surround71;
		case 9u:
			return AudioChannelLayout::Ambisonics2ndOrder;
		case 16u:
			return AudioChannelLayout::Ambisonics3rdOrder;
		default:
			return AudioChannelLayout::Custom;
	}
}

enum class AudioCodecErrorCode : uint8_t {
	None = 0u,
	FileNotFound = 1u,
	IoError = 2u,
	UnsupportedFormat = 3u,
	BadMagic = 4u,
	TruncatedData = 5u,
	CorruptHeader = 6u,
	CorruptCrc = 7u,
	CorruptFrame = 8u,
	UnsupportedFeature = 9u,
	LimitExceeded = 10u,
	PlatformCodecError = 11u,
};

[[nodiscard]] inline constexpr std::string_view audioCodecErrorName( AudioCodecErrorCode code ) noexcept {
	switch ( code ) {
		case AudioCodecErrorCode::None:
			return "None";
		case AudioCodecErrorCode::FileNotFound:
			return "FileNotFound";
		case AudioCodecErrorCode::IoError:
			return "IoError";
		case AudioCodecErrorCode::UnsupportedFormat:
			return "UnsupportedFormat";
		case AudioCodecErrorCode::BadMagic:
			return "BadMagic";
		case AudioCodecErrorCode::TruncatedData:
			return "TruncatedData";
		case AudioCodecErrorCode::CorruptHeader:
			return "CorruptHeader";
		case AudioCodecErrorCode::CorruptCrc:
			return "CorruptCrc";
		case AudioCodecErrorCode::CorruptFrame:
			return "CorruptFrame";
		case AudioCodecErrorCode::UnsupportedFeature:
			return "UnsupportedFeature";
		case AudioCodecErrorCode::LimitExceeded:
			return "LimitExceeded";
		case AudioCodecErrorCode::PlatformCodecError:
			return "PlatformCodecError";
	}
	return "Unknown";
}

struct AudioCodecError {
	AudioCodecErrorCode code = AudioCodecErrorCode::None;
	AudioContainerFormat format = AudioContainerFormat::Unknown;
	size_t byteOffset = 0u;
	std::string message{};

	[[nodiscard]] std::string formatError() const {
		std::ostringstream oss;
		oss << '[' << audioCodecErrorName( code ) << '/' << audioContainerFormatName( format ) << ']';
		if ( byteOffset > 0u ) {
			oss << " @" << byteOffset;
		}
		if ( !message.empty() ) {
			oss << ' ' << message;
		}
		return oss.str();
	}
};

template <class T> using AudioCodecResult = engine::fx::Result<T, AudioCodecError>;

template <class T> [[nodiscard]] inline AudioCodecResult<T> audioCodecOk( T value ) {
	return AudioCodecResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline AudioCodecResult<T> audioCodecErr( AudioCodecError err ) {
	return AudioCodecResult<T>::failure( std::move( err ) );
}

template <class T>
[[nodiscard]] inline AudioCodecResult<T> audioCodecErr( AudioCodecErrorCode code, AudioContainerFormat fmt,
														size_t byteOffset, std::string message ) {
	return AudioCodecResult<T>::failure( AudioCodecError{ code, fmt, byteOffset, std::move( message ) } );
}

struct AudioLoopPoint {
	uint32_t cueId = 0u;
	uint32_t type = 0u;
	uint64_t startFrame = 0u;
	uint64_t endFrame = 0u;
	uint32_t playCount = 0u;
};

struct DecodedAudioInfo {
	AudioContainerFormat format = AudioContainerFormat::Unknown;
	uint32_t sampleRateHz = 0u;
	uint32_t channels = 0u;
	uint32_t bitsPerSample = 0u;
	uint64_t totalFrames = 0u;
	AudioChannelLayout channelLayout = AudioChannelLayout::Unknown;
	uint32_t channelMask = 0u;
	std::array<uint8_t, 16> md5Signature{};
	std::vector<AudioLoopPoint> loopPoints{};
};

struct DecodedAudioBuffer {
	DecodedAudioInfo info{};
	std::vector<float> interleavedPcm{};

	[[nodiscard]] uint64_t frameCount() const noexcept {
		return ( info.channels > 0u ) ? ( interleavedPcm.size() / info.channels ) : 0ull;
	}

	[[nodiscard]] std::vector<float> toMono() const {
		const size_t frames = static_cast<size_t>( frameCount() );
		std::vector<float> mono( frames, 0.0f );
		if ( info.channels == 0u || frames == 0u ) {
			return mono;
		}
		if ( info.channels == 1u ) {
			std::memcpy( mono.data(), interleavedPcm.data(), frames * sizeof( float ) );
			return mono;
		}
		const float invCh = 1.0f / static_cast<float>( info.channels );
		for ( size_t f = 0u; f < frames; ++f ) {
			float sum = 0.0f;
			for ( uint32_t c = 0u; c < info.channels; ++c ) {
				sum += interleavedPcm[f * info.channels + c];
			}
			mono[f] = sum * invCh;
		}
		return mono;
	}

	[[nodiscard]] std::vector<float> extractChannelPlanar( uint32_t channel ) const {
		const size_t frames = static_cast<size_t>( frameCount() );
		std::vector<float> out( frames, 0.0f );
		if ( channel >= info.channels ) {
			return out;
		}
		for ( size_t f = 0u; f < frames; ++f ) {
			out[f] = interleavedPcm[f * info.channels + channel];
		}
		return out;
	}
};

namespace codec_detail {

[[nodiscard]] inline uint16_t rdU16LE( const uint8_t* p ) noexcept {
	return static_cast<uint16_t>( uint16_t( p[0] ) | ( uint16_t( p[1] ) << 8u ) );
}

[[nodiscard]] inline int16_t rdI16LE( const uint8_t* p ) noexcept {
	return static_cast<int16_t>( rdU16LE( p ) );
}

[[nodiscard]] inline uint32_t rdU32LE( const uint8_t* p ) noexcept {
	return uint32_t( p[0] ) | ( uint32_t( p[1] ) << 8u ) | ( uint32_t( p[2] ) << 16u ) |
		   ( uint32_t( p[3] ) << 24u );
}

[[nodiscard]] inline int32_t rdI32LE( const uint8_t* p ) noexcept {
	return static_cast<int32_t>( rdU32LE( p ) );
}

[[nodiscard]] inline uint64_t rdU64LE( const uint8_t* p ) noexcept {
	return uint64_t( rdU32LE( p ) ) | ( uint64_t( rdU32LE( p + 4u ) ) << 32u );
}

[[nodiscard]] inline float rdF32LE( const uint8_t* p ) noexcept {
	const uint32_t bits = rdU32LE( p );
	float v = 0.0f;
	std::memcpy( &v, &bits, sizeof( v ) );
	return v;
}

[[nodiscard]] inline double rdF64LE( const uint8_t* p ) noexcept {
	const uint64_t bits = rdU64LE( p );
	double v = 0.0;
	std::memcpy( &v, &bits, sizeof( v ) );
	return v;
}

[[nodiscard]] inline std::string lowerAscii( std::string_view sv ) {
	std::string out;
	out.reserve( sv.size() );
	for ( unsigned char ch : sv ) {
		out.push_back( static_cast<char>( std::tolower( ch ) ) );
	}
	return out;
}

[[nodiscard]] inline AudioContainerFormat detectAudioFormat( std::span<const uint8_t> bytes,
															 std::string_view hint = {} ) noexcept {
	if ( bytes.size() >= 12u &&
		 ( std::memcmp( bytes.data(), "RIFF", 4u ) == 0 || std::memcmp( bytes.data(), "RF64", 4u ) == 0 ) &&
		 std::memcmp( bytes.data() + 8u, "WAVE", 4u ) == 0 ) {
		return AudioContainerFormat::WavRiff;
	}
	if ( bytes.size() >= 4u && std::memcmp( bytes.data(), "fLaC", 4u ) == 0 ) {
		return AudioContainerFormat::Flac;
	}
	if ( bytes.size() >= 4u && std::memcmp( bytes.data(), "caff", 4u ) == 0 ) {
		return AudioContainerFormat::Caf;
	}
	if ( bytes.size() >= 12u && std::memcmp( bytes.data(), "FORM", 4u ) == 0 &&
		 ( std::memcmp( bytes.data() + 8u, "AIFF", 4u ) == 0 ||
		   std::memcmp( bytes.data() + 8u, "AIFC", 4u ) == 0 ) ) {
		return AudioContainerFormat::Aiff;
	}
	if ( bytes.size() >= 12u && std::memcmp( bytes.data() + 4u, "ftyp", 4u ) == 0 ) {
		return AudioContainerFormat::AacM4a;
	}
	if ( bytes.size() >= 4u && std::memcmp( bytes.data(), "OggS", 4u ) == 0 ) {
		if ( bytes.size() >= 28u ) {
			const size_t segs = bytes[26];
			const size_t payOff = 27u + segs;
			if ( payOff + 7u <= bytes.size() && std::memcmp( bytes.data() + payOff, "\x01vorbis", 7u ) == 0 ) {
				return AudioContainerFormat::OggVorbis;
			}
			if ( payOff + 8u <= bytes.size() && std::memcmp( bytes.data() + payOff, "OpusHead", 8u ) == 0 ) {
				return AudioContainerFormat::Opus;
			}
		}
		const size_t dot = hint.find_last_of( '.' );
		if ( dot != std::string_view::npos ) {
			const std::string ext = lowerAscii( hint.substr( dot ) );
			if ( ext == ".opus" ) {
				return AudioContainerFormat::Opus;
			}
		}
		return AudioContainerFormat::OggVorbis;
	}
	if ( bytes.size() >= 3u && std::memcmp( bytes.data(), "ID3", 3u ) == 0 ) {
		return AudioContainerFormat::Mp3;
	}
	if ( bytes.size() >= 2u && bytes[0] == 0xFFu && ( bytes[1] & 0xE0u ) == 0xE0u ) {
		return ( ( bytes[1] & 0x06u ) == 0x00u ) ? AudioContainerFormat::AacM4a : AudioContainerFormat::Mp3;
	}

	const size_t dot = hint.find_last_of( '.' );
	if ( dot != std::string_view::npos ) {
		const std::string ext = lowerAscii( hint.substr( dot ) );
		if ( ext == ".wav" || ext == ".wave" ) {
			return AudioContainerFormat::WavRiff;
		}
		if ( ext == ".flac" ) {
			return AudioContainerFormat::Flac;
		}
		if ( ext == ".m4a" || ext == ".aac" || ext == ".mp4" ) {
			return AudioContainerFormat::AacM4a;
		}
		if ( ext == ".mp3" ) {
			return AudioContainerFormat::Mp3;
		}
		if ( ext == ".alac" ) {
			return AudioContainerFormat::Alac;
		}
		if ( ext == ".ogg" || ext == ".oga" ) {
			return AudioContainerFormat::OggVorbis;
		}
		if ( ext == ".opus" ) {
			return AudioContainerFormat::Opus;
		}
		if ( ext == ".caf" ) {
			return AudioContainerFormat::Caf;
		}
		if ( ext == ".aif" || ext == ".aiff" || ext == ".aifc" ) {
			return AudioContainerFormat::Aiff;
		}
	}
	return AudioContainerFormat::Unknown;
}

[[nodiscard]] inline AudioCodecResult<engine::fx::Unit>
validateOggContainerFraming( std::span<const uint8_t> bytes, AudioContainerFormat fmt ) {
	if ( bytes.size() < 28u ) {
		return audioCodecErr<engine::fx::Unit>( AudioCodecErrorCode::TruncatedData, fmt, 0u,
												"Ogg container smaller than 28-byte minimum page header" );
	}
	if ( std::memcmp( bytes.data(), "OggS", 4u ) != 0 ) {
		return audioCodecErr<engine::fx::Unit>( AudioCodecErrorCode::BadMagic, fmt, 0u,
												"invalid OggS page capture pattern" );
	}
	if ( bytes[4] != 0u ) {
		return audioCodecErr<engine::fx::Unit>( AudioCodecErrorCode::CorruptHeader, fmt, 4u,
												"unsupported Ogg page structure version (expected 0)" );
	}
	const size_t segCount = bytes[26];
	if ( 27u + segCount > bytes.size() ) {
		return audioCodecErr<engine::fx::Unit>( AudioCodecErrorCode::TruncatedData, fmt, 27u,
												"truncated Ogg page segment table" );
	}
	size_t payloadBytes = 0u;
	for ( size_t i = 0u; i < segCount; ++i ) {
		payloadBytes += bytes[27u + i];
	}
	if ( 27u + segCount + payloadBytes > bytes.size() ) {
		return audioCodecErr<engine::fx::Unit>( AudioCodecErrorCode::TruncatedData, fmt, 27u + segCount,
												"truncated Ogg page payload" );
	}
	return audioCodecOk<engine::fx::Unit>( engine::fx::Unit{} );
}

// ============================================================================
// Codec 1: Full Native WAV / RIFF / RF64 Decoder (Zero-Alloc Streaming Ready)
// ============================================================================

enum class WavSampleEncoding : uint8_t {
	None = 0u,
	PcmU8 = 1u,
	PcmS16 = 2u,
	PcmS24 = 3u,
	PcmS32 = 4u,
	Float32 = 5u,
	Float64 = 6u,
};

struct WavParsedStream {
	DecodedAudioInfo info{};
	WavSampleEncoding encoding = WavSampleEncoding::None;
	uint32_t blockAlign = 0u;
	size_t dataOffset = 0u;
	size_t dataBytes = 0u;
	uint64_t readFrameCursor = 0u;

	void seekFrame( uint64_t targetFrame ) noexcept {
		readFrameCursor = std::min( targetFrame, info.totalFrames );
	}

	// Strictly zero-allocation streaming decode directly into caller-owned FP32 buffer!
	[[nodiscard]] uint32_t decodeFramesInto( std::span<const uint8_t> sourceBytes, float* outInterleaved,
											 uint32_t maxFrames ) noexcept {
		if ( !outInterleaved || maxFrames == 0u || readFrameCursor >= info.totalFrames || blockAlign == 0u ||
			 info.channels == 0u ) {
			return 0u;
		}
		const uint32_t avail = static_cast<uint32_t>(
			std::min<uint64_t>( maxFrames, info.totalFrames - readFrameCursor ) );
		const size_t baseOff = dataOffset + static_cast<size_t>( readFrameCursor ) * blockAlign;
		if ( baseOff > sourceBytes.size() || size_t( avail ) * blockAlign > sourceBytes.size() - baseOff ) {
			return 0u;
		}
		const uint32_t chCount = info.channels;
		const uint32_t bytesPerSample = blockAlign / chCount;

		for ( uint32_t f = 0u; f < avail; ++f ) {
			const uint8_t* framePtr = sourceBytes.data() + baseOff + size_t( f ) * blockAlign;
			float* dst = outInterleaved + size_t( f ) * chCount;
			for ( uint32_t c = 0u; c < chCount; ++c ) {
				const uint8_t* sp = framePtr + size_t( c ) * bytesPerSample;
				switch ( encoding ) {
					case WavSampleEncoding::PcmU8:
						dst[c] = ( static_cast<float>( static_cast<int32_t>( sp[0] ) - 128 ) ) / 128.0f;
						break;
					case WavSampleEncoding::PcmS16:
						dst[c] = static_cast<float>( rdI16LE( sp ) ) / 32768.0f;
						break;
					case WavSampleEncoding::PcmS24: {
						int32_t s24 = int32_t( sp[0] ) | ( int32_t( sp[1] ) << 8 ) | ( int32_t( sp[2] ) << 16 );
						if ( ( s24 & 0x800000 ) != 0 ) {
							s24 |= static_cast<int32_t>( 0xFF000000u );
						}
						dst[c] = static_cast<float>( s24 ) / 8388608.0f;
						break;
					}
					case WavSampleEncoding::PcmS32:
						dst[c] = static_cast<float>( static_cast<double>( rdI32LE( sp ) ) / 2147483648.0 );
						break;
					case WavSampleEncoding::Float32:
						dst[c] = rdF32LE( sp );
						break;
					case WavSampleEncoding::Float64:
						dst[c] = static_cast<float>( rdF64LE( sp ) );
						break;
					case WavSampleEncoding::None:
						dst[c] = 0.0f;
						break;
				}
			}
		}
		readFrameCursor += avail;
		return avail;
	}
};

[[nodiscard]] inline AudioCodecResult<WavParsedStream> parseWavHeader( std::span<const uint8_t> bytes,
																	   const AudioCodecsConfig& cfg ) {
	constexpr AudioContainerFormat kFmt = AudioContainerFormat::WavRiff;
	if ( bytes.size() < 12u ) {
		return audioCodecErr<WavParsedStream>( AudioCodecErrorCode::TruncatedData, kFmt, 0u,
											   "WAV smaller than 12-byte RIFF header" );
	}
	const bool isRf64 = ( std::memcmp( bytes.data(), "RF64", 4u ) == 0 );
	const bool isRiff = ( std::memcmp( bytes.data(), "RIFF", 4u ) == 0 );
	if ( ( !isRiff && !isRf64 ) || std::memcmp( bytes.data() + 8u, "WAVE", 4u ) != 0 ) {
		return audioCodecErr<WavParsedStream>( AudioCodecErrorCode::BadMagic, kFmt, 0u,
											   "invalid RIFF/RF64 WAVE header" );
	}

	WavParsedStream st{};
	st.info.format = kFmt;
	bool foundFmt = false;
	bool foundData = false;
	uint64_t rf64DataSize = 0ull;

	static constexpr std::array<uint8_t, 16> kSubTypePcm = {
		0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x10u, 0x00u,
		0x80u, 0x00u, 0x00u, 0xAAu, 0x00u, 0x38u, 0x9Bu, 0x71u,
	};
	static constexpr std::array<uint8_t, 16> kSubTypeFloat = {
		0x03u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x10u, 0x00u,
		0x80u, 0x00u, 0x00u, 0xAAu, 0x00u, 0x38u, 0x9Bu, 0x71u,
	};

	size_t cur = 12u;
	while ( cur + 8u <= bytes.size() ) {
		const char* id = reinterpret_cast<const char*>( bytes.data() + cur );
		uint64_t chunkSz = rdU32LE( bytes.data() + cur + 4u );
		cur += 8u;
		if ( isRf64 && std::memcmp( id, "data", 4u ) == 0 && chunkSz == 0xFFFFFFFFull && rf64DataSize > 0ull ) {
			chunkSz = rf64DataSize;
		}
		if ( chunkSz > bytes.size() - cur ) {
			return audioCodecErr<WavParsedStream>( AudioCodecErrorCode::TruncatedData, kFmt, cur - 8u,
												   "WAV chunk extends past end of file" );
		}

		if ( std::memcmp( id, "ds64", 4u ) == 0 && chunkSz >= 24u ) {
			rf64DataSize = rdU64LE( bytes.data() + cur + 8u );
		} else if ( std::memcmp( id, "fmt ", 4u ) == 0 ) {
			if ( chunkSz < 16u ) {
				return audioCodecErr<WavParsedStream>( AudioCodecErrorCode::CorruptHeader, kFmt, cur,
													   "WAV fmt chunk smaller than 16 bytes" );
			}
			uint16_t formatTag = rdU16LE( bytes.data() + cur + 0u );
			const uint16_t channels = rdU16LE( bytes.data() + cur + 2u );
			const uint32_t sampleRate = rdU32LE( bytes.data() + cur + 4u );
			const uint16_t blockAlign = rdU16LE( bytes.data() + cur + 12u );
			const uint16_t bitsPerSample = rdU16LE( bytes.data() + cur + 14u );

			if ( channels == 0u || channels > cfg.maxChannels || sampleRate == 0u || blockAlign == 0u ) {
				return audioCodecErr<WavParsedStream>( AudioCodecErrorCode::CorruptHeader, kFmt, cur,
													   "WAV invalid channels/sampleRate/blockAlign" );
			}
			uint32_t channelMask = 0u;
			if ( formatTag == 0xFFFEu ) {
				if ( chunkSz < 40u ) {
					return audioCodecErr<WavParsedStream>( AudioCodecErrorCode::CorruptHeader, kFmt, cur,
														   "WAVE_FORMAT_EXTENSIBLE fmt chunk < 40 bytes" );
				}
				channelMask = rdU32LE( bytes.data() + cur + 20u );
				const uint8_t* guid = bytes.data() + cur + 24u;
				if ( std::memcmp( guid, kSubTypePcm.data(), 16u ) == 0 ) {
					formatTag = 0x0001u;
				} else if ( std::memcmp( guid, kSubTypeFloat.data(), 16u ) == 0 ) {
					formatTag = 0x0003u;
				} else {
					return audioCodecErr<WavParsedStream>( AudioCodecErrorCode::UnsupportedFeature, kFmt, cur,
														   "unsupported WAVE_FORMAT_EXTENSIBLE SubFormat GUID" );
				}
			}

			if ( formatTag == 0x0001u ) {
				switch ( bitsPerSample ) {
					case 8u:
						st.encoding = WavSampleEncoding::PcmU8;
						break;
					case 16u:
						st.encoding = WavSampleEncoding::PcmS16;
						break;
					case 24u:
						st.encoding = WavSampleEncoding::PcmS24;
						break;
					case 32u:
						st.encoding = WavSampleEncoding::PcmS32;
						break;
					default:
						return audioCodecErr<WavParsedStream>( AudioCodecErrorCode::UnsupportedFeature, kFmt, cur,
															   "unsupported WAV PCM bit depth" );
				}
			} else if ( formatTag == 0x0003u ) {
				if ( bitsPerSample == 32u ) {
					st.encoding = WavSampleEncoding::Float32;
				} else if ( bitsPerSample == 64u ) {
					st.encoding = WavSampleEncoding::Float64;
				} else {
					return audioCodecErr<WavParsedStream>( AudioCodecErrorCode::UnsupportedFeature, kFmt, cur,
														   "unsupported WAV IEEE float bit depth" );
				}
			} else {
				return audioCodecErr<WavParsedStream>( AudioCodecErrorCode::UnsupportedFeature, kFmt, cur,
													   "unsupported WAV formatTag" );
			}

			if ( blockAlign < static_cast<uint32_t>( channels ) * ( bitsPerSample / 8u ) ) {
				return audioCodecErr<WavParsedStream>( AudioCodecErrorCode::CorruptHeader, kFmt, cur,
													   "WAV blockAlign smaller than channel sample frame" );
			}
			st.info.channels = channels;
			st.info.sampleRateHz = sampleRate;
			st.info.bitsPerSample = bitsPerSample;
			st.info.channelMask = channelMask;
			st.info.channelLayout = inferDefaultChannelLayout( channels, channelMask );
			st.blockAlign = blockAlign;
			foundFmt = true;
		} else if ( std::memcmp( id, "smpl", 4u ) == 0 && chunkSz >= 36u ) {
			const uint32_t numLoops = rdU32LE( bytes.data() + cur + 28u );
			size_t lOff = cur + 36u;
			for ( uint32_t l = 0u; l < numLoops && lOff + 24u <= cur + chunkSz; ++l, lOff += 24u ) {
				AudioLoopPoint lp{};
				lp.cueId = rdU32LE( bytes.data() + lOff + 0u );
				lp.type = rdU32LE( bytes.data() + lOff + 4u );
				lp.startFrame = rdU32LE( bytes.data() + lOff + 8u );
				lp.endFrame = rdU32LE( bytes.data() + lOff + 12u );
				lp.playCount = rdU32LE( bytes.data() + lOff + 20u );
				st.info.loopPoints.push_back( lp );
			}
		} else if ( std::memcmp( id, "data", 4u ) == 0 ) {
			st.dataOffset = cur;
			st.dataBytes = static_cast<size_t>( chunkSz );
			foundData = true;
		}

		cur += static_cast<size_t>( chunkSz );
		if ( ( chunkSz & 1ull ) != 0ull && cur < bytes.size() ) {
			++cur; // RIFF 2-byte word alignment pad byte
		}
	}

	if ( !foundFmt || !foundData ) {
		if ( cur < bytes.size() ) {
			return audioCodecErr<WavParsedStream>( AudioCodecErrorCode::TruncatedData, kFmt, cur,
												   "truncated WAV chunk header before required 'fmt '/'data'" );
		}
		return audioCodecErr<WavParsedStream>( AudioCodecErrorCode::CorruptHeader, kFmt, 0u,
											   "WAV missing required 'fmt ' or 'data' chunk" );
	}
	st.info.totalFrames = st.dataBytes / st.blockAlign;
	if ( cfg.maxDecodedFrames > 0u && st.info.totalFrames > cfg.maxDecodedFrames ) {
		return audioCodecErr<WavParsedStream>( AudioCodecErrorCode::LimitExceeded, kFmt, st.dataOffset,
											   "WAV frame count exceeds max_decoded_frames" );
	}
	return audioCodecOk<WavParsedStream>( std::move( st ) );
}

[[nodiscard]] inline AudioCodecResult<DecodedAudioBuffer> decodeWavBytes( std::span<const uint8_t> bytes,
																		  const AudioCodecsConfig& cfg ) {
	auto hdrRes = parseWavHeader( bytes, cfg );
	if ( !hdrRes ) {
		return audioCodecErr<DecodedAudioBuffer>( std::move( hdrRes ).error() );
	}
	WavParsedStream st = std::move( hdrRes ).value();
	DecodedAudioBuffer out{};
	out.info = st.info;
	const size_t totalSamples = static_cast<size_t>( st.info.totalFrames ) * st.info.channels;
	out.interleavedPcm.resize( totalSamples );
	uint64_t decoded = 0u;
	while ( decoded < st.info.totalFrames ) {
		const uint32_t want =
			static_cast<uint32_t>( std::min<uint64_t>( 65536ull, st.info.totalFrames - decoded ) );
		const uint32_t got =
			st.decodeFramesInto( bytes, out.interleavedPcm.data() + decoded * st.info.channels, want );
		if ( got == 0u ) {
			break;
		}
		decoded += got;
	}
	return audioCodecOk<DecodedAudioBuffer>( std::move( out ) );
}

// ============================================================================
// Codec 2: Complete Native Pure C++20 Lossless FLAC Decoder (RFC 9639)
// ============================================================================

inline constexpr std::array<uint8_t, 256> kFlacCrc8Table = []() constexpr {
	std::array<uint8_t, 256> t{};
	for ( uint32_t i = 0u; i < 256u; ++i ) {
		uint8_t c = static_cast<uint8_t>( i );
		for ( int k = 0; k < 8; ++k ) {
			c = ( ( c & 0x80u ) != 0u ) ? static_cast<uint8_t>( ( c << 1u ) ^ 0x07u )
										: static_cast<uint8_t>( c << 1u );
		}
		t[i] = c;
	}
	return t;
}();

inline constexpr std::array<uint16_t, 256> kFlacCrc16Table = []() constexpr {
	std::array<uint16_t, 256> t{};
	for ( uint32_t i = 0u; i < 256u; ++i ) {
		uint16_t c = static_cast<uint16_t>( i << 8u );
		for ( int k = 0; k < 8; ++k ) {
			c = ( ( c & 0x8000u ) != 0u ) ? static_cast<uint16_t>( ( c << 1u ) ^ 0x8005u )
										  : static_cast<uint16_t>( c << 1u );
		}
		t[i] = c;
	}
	return t;
}();

[[nodiscard]] inline uint8_t flacCrc8( std::span<const uint8_t> data ) noexcept {
	uint8_t crc = 0u;
	for ( uint8_t b : data ) {
		crc = kFlacCrc8Table[crc ^ b];
	}
	return crc;
}

[[nodiscard]] inline uint16_t flacCrc16( std::span<const uint8_t> data ) noexcept {
	uint16_t crc = 0u;
	for ( uint8_t b : data ) {
		crc = static_cast<uint16_t>( ( crc << 8u ) ^ kFlacCrc16Table[( ( crc >> 8u ) ^ b ) & 0xFFu] );
	}
	return crc;
}

class FlacBitReader {
	std::span<const uint8_t> src_{};
	size_t bytePos_ = 0u;
	uint32_t bitPos_ = 0u; // 0..7, MSB-first

public:
	FlacBitReader() = default;
	FlacBitReader( std::span<const uint8_t> src, size_t startByte ) noexcept
		: src_( src ), bytePos_( startByte ), bitPos_( 0u ) {}

	[[nodiscard]] size_t bytePosition() const noexcept { return bytePos_; }
	[[nodiscard]] uint32_t bitOffset() const noexcept { return bitPos_; }
	[[nodiscard]] bool eof() const noexcept { return bytePos_ >= src_.size(); }

	[[nodiscard]] bool readBits( uint32_t count, uint64_t& out ) noexcept {
		if ( count == 0u ) {
			out = 0ull;
			return true;
		}
		if ( count > 57u ) {
			return false;
		}
		uint64_t val = 0ull;
		uint32_t rem = count;
		while ( rem > 0u ) {
			if ( bytePos_ >= src_.size() ) {
				return false;
			}
			const uint32_t avail = 8u - bitPos_;
			const uint32_t take = std::min( rem, avail );
			const uint32_t shift = avail - take;
			const uint32_t mask = ( 1u << take ) - 1u;
			const uint32_t bits = ( static_cast<uint32_t>( src_[bytePos_] ) >> shift ) & mask;
			val = ( val << take ) | bits;
			bitPos_ += take;
			if ( bitPos_ == 8u ) {
				bitPos_ = 0u;
				++bytePos_;
			}
			rem -= take;
		}
		out = val;
		return true;
	}

	[[nodiscard]] bool readSignedBits( uint32_t count, int64_t& out ) noexcept {
		if ( count == 0u ) {
			out = 0;
			return true;
		}
		uint64_t u = 0ull;
		if ( !readBits( count, u ) ) {
			return false;
		}
		const uint64_t signBit = 1ull << ( count - 1u );
		if ( ( u & signBit ) != 0ull ) {
			u |= ~( ( signBit << 1u ) - 1ull );
		}
		out = static_cast<int64_t>( u );
		return true;
	}

	[[nodiscard]] bool readUnaryZeros( uint32_t& outCount ) noexcept {
		uint32_t zeros = 0u;
		while ( true ) {
			if ( bytePos_ >= src_.size() ) {
				return false;
			}
			const uint8_t b = static_cast<uint8_t>( src_[bytePos_] << bitPos_ );
			if ( b == 0u ) {
				zeros += ( 8u - bitPos_ );
				bitPos_ = 0u;
				++bytePos_;
				if ( zeros > ( 1u << 24u ) ) {
					return false;
				}
				continue;
			}
			uint32_t lead = 0u;
			uint8_t probe = b;
			while ( ( probe & 0x80u ) == 0u ) {
				++lead;
				probe = static_cast<uint8_t>( probe << 1u );
			}
			zeros += lead;
			bitPos_ += lead + 1u;
			if ( bitPos_ >= 8u ) {
				bitPos_ -= 8u;
				++bytePos_;
			}
			outCount = zeros;
			return true;
		}
	}

	[[nodiscard]] bool readUtf8CodedUint( bool allow36Bit, uint64_t& out ) noexcept {
		if ( bitPos_ != 0u || bytePos_ >= src_.size() ) {
			return false;
		}
		const uint8_t b0 = src_[bytePos_++];
		if ( ( b0 & 0x80u ) == 0u ) {
			out = b0;
			return true;
		}
		uint32_t lead = 0u;
		for ( uint8_t m = 0x80u; ( b0 & m ) != 0u; m >>= 1u ) {
			++lead;
		}
		const uint32_t maxBytes = allow36Bit ? 7u : 6u;
		if ( lead < 2u || lead > maxBytes ) {
			return false;
		}
		uint64_t val = ( lead < 7u ) ? static_cast<uint64_t>( b0 & ( ( 1u << ( 7u - lead ) ) - 1u ) ) : 0ull;
		for ( uint32_t i = 1u; i < lead; ++i ) {
			if ( bytePos_ >= src_.size() ) {
				return false;
			}
			const uint8_t c = src_[bytePos_++];
			if ( ( c & 0xC0u ) != 0x80u ) {
				return false;
			}
			val = ( val << 6u ) | static_cast<uint64_t>( c & 0x3Fu );
		}
		out = val;
		return true;
	}

	void alignToByte() noexcept {
		if ( bitPos_ != 0u ) {
			bitPos_ = 0u;
			++bytePos_;
		}
	}
};

struct FlacStreamInfo {
	uint16_t minBlockSize = 0u;
	uint16_t maxBlockSize = 0u;
	uint32_t minFrameSize = 0u;
	uint32_t maxFrameSize = 0u;
	uint32_t sampleRateHz = 0u;
	uint32_t channels = 0u;
	uint32_t bitsPerSample = 0u;
	uint64_t totalSamples = 0ull;
	std::array<uint8_t, 16> md5{};
};

class FlacStreamParser {
	std::span<const uint8_t> src_{};
	FlacStreamInfo streamInfo_{};
	size_t firstFrameOffset_ = 0u;
	size_t frameCursor_ = 0u;
	bool verifyCrc_ = true;

	[[nodiscard]] bool decodeResiduals( FlacBitReader& br, uint32_t blockSize, uint32_t predictorOrder,
										int64_t* outSamples ) noexcept {
		uint64_t method = 0u;
		uint64_t partOrder = 0u;
		if ( !br.readBits( 2u, method ) || !br.readBits( 4u, partOrder ) ) {
			return false;
		}
		if ( method > 1u || partOrder > 15u ) {
			return false;
		}
		const uint32_t numPartitions = 1u << static_cast<uint32_t>( partOrder );
		if ( ( blockSize % numPartitions ) != 0u ) {
			return false;
		}
		const uint32_t partSamples = blockSize >> static_cast<uint32_t>( partOrder );
		if ( partSamples < predictorOrder ) {
			return false;
		}
		const uint32_t paramBits = ( method == 0u ) ? 4u : 5u;
		const uint32_t escapeVal = ( method == 0u ) ? 15u : 31u;

		uint32_t idx = predictorOrder;
		for ( uint32_t p = 0u; p < numPartitions; ++p ) {
			const uint32_t count = ( p == 0u ) ? ( partSamples - predictorOrder ) : partSamples;
			uint64_t riceParam = 0u;
			if ( !br.readBits( paramBits, riceParam ) ) {
				return false;
			}
			if ( riceParam == escapeVal ) {
				uint64_t rawBits = 0u;
				if ( !br.readBits( 5u, rawBits ) ) {
					return false;
				}
				if ( rawBits == 0u ) {
					for ( uint32_t i = 0u; i < count; ++i ) {
						outSamples[idx++] = 0;
					}
				} else {
					for ( uint32_t i = 0u; i < count; ++i ) {
						int64_t s = 0;
						if ( !br.readSignedBits( static_cast<uint32_t>( rawBits ), s ) ) {
							return false;
						}
						outSamples[idx++] = s;
					}
				}
			} else {
				const uint32_t rp = static_cast<uint32_t>( riceParam );
				for ( uint32_t i = 0u; i < count; ++i ) {
					uint32_t q = 0u;
					uint64_t r = 0u;
					if ( !br.readUnaryZeros( q ) || !br.readBits( rp, r ) ) {
						return false;
					}
					const uint64_t u = ( static_cast<uint64_t>( q ) << rp ) | r;
					// Zigzag signed decode: 0->0, 1->-1, 2->1, 3->-2, 4->2, ...
					const int64_t s =
						static_cast<int64_t>( ( u >> 1u ) ^ static_cast<uint64_t>( -static_cast<int64_t>( u & 1u ) ) );
					outSamples[idx++] = s;
				}
			}
		}
		return idx == blockSize;
	}

	[[nodiscard]] bool decodeSubframe( FlacBitReader& br, uint32_t blockSize, uint32_t subBps,
									   int64_t* outSamples ) noexcept {
		uint64_t zeroPad = 0u;
		uint64_t subType = 0u;
		uint64_t wastedFlag = 0u;
		if ( !br.readBits( 1u, zeroPad ) || zeroPad != 0u || !br.readBits( 6u, subType ) ||
			 !br.readBits( 1u, wastedFlag ) ) {
			return false;
		}
		uint32_t wastedBits = 0u;
		if ( wastedFlag != 0u ) {
			uint32_t z = 0u;
			if ( !br.readUnaryZeros( z ) ) {
				return false;
			}
			wastedBits = z + 1u;
			if ( wastedBits >= subBps ) {
				return false;
			}
		}
		const uint32_t effBps = subBps - wastedBits;

		if ( subType == 0u ) {
			// SUBFRAME_CONSTANT
			int64_t val = 0;
			if ( !br.readSignedBits( effBps, val ) ) {
				return false;
			}
			for ( uint32_t i = 0u; i < blockSize; ++i ) {
				outSamples[i] = val;
			}
		} else if ( subType == 1u ) {
			// SUBFRAME_VERBATIM
			for ( uint32_t i = 0u; i < blockSize; ++i ) {
				if ( !br.readSignedBits( effBps, outSamples[i] ) ) {
					return false;
				}
			}
		} else if ( subType >= 8u && subType <= 12u ) {
			// SUBFRAME_FIXED (orders 0..4)
			const uint32_t order = static_cast<uint32_t>( subType & 0x7u );
			if ( order > blockSize ) {
				return false;
			}
			for ( uint32_t i = 0u; i < order; ++i ) {
				if ( !br.readSignedBits( effBps, outSamples[i] ) ) {
					return false;
				}
			}
			if ( !decodeResiduals( br, blockSize, order, outSamples ) ) {
				return false;
			}
			switch ( order ) {
				case 0u:
					break;
				case 1u:
					for ( uint32_t i = 1u; i < blockSize; ++i ) {
						outSamples[i] += outSamples[i - 1u];
					}
					break;
				case 2u:
					for ( uint32_t i = 2u; i < blockSize; ++i ) {
						outSamples[i] += 2 * outSamples[i - 1u] - outSamples[i - 2u];
					}
					break;
				case 3u:
					for ( uint32_t i = 3u; i < blockSize; ++i ) {
						outSamples[i] += 3 * outSamples[i - 1u] - 3 * outSamples[i - 2u] + outSamples[i - 3u];
					}
					break;
				case 4u:
					for ( uint32_t i = 4u; i < blockSize; ++i ) {
						outSamples[i] += 4 * outSamples[i - 1u] - 6 * outSamples[i - 2u] +
										 4 * outSamples[i - 3u] - outSamples[i - 4u];
					}
					break;
				default:
					return false;
			}
		} else if ( subType >= 32u && subType <= 63u ) {
			// SUBFRAME_LPC (orders 1..32)
			const uint32_t order = static_cast<uint32_t>( ( subType & 0x1Fu ) + 1u );
			if ( order > blockSize ) {
				return false;
			}
			for ( uint32_t i = 0u; i < order; ++i ) {
				if ( !br.readSignedBits( effBps, outSamples[i] ) ) {
					return false;
				}
			}
			uint64_t rawPrec = 0u;
			int64_t qlpShift = 0;
			if ( !br.readBits( 4u, rawPrec ) || rawPrec == 15u || !br.readSignedBits( 5u, qlpShift ) ||
				 qlpShift < 0 ) {
				return false;
			}
			const uint32_t qlpPrec = static_cast<uint32_t>( rawPrec ) + 1u;
			std::array<int64_t, 32> coefs{};
			for ( uint32_t j = 0u; j < order; ++j ) {
				if ( !br.readSignedBits( qlpPrec, coefs[j] ) ) {
					return false;
				}
			}
			if ( !decodeResiduals( br, blockSize, order, outSamples ) ) {
				return false;
			}
			for ( uint32_t i = order; i < blockSize; ++i ) {
				int64_t sum = 0;
				for ( uint32_t j = 0u; j < order; ++j ) {
					sum += coefs[j] * outSamples[i - 1u - j];
				}
				outSamples[i] += ( sum >> qlpShift );
			}
		} else {
			return false;
		}

		if ( wastedBits > 0u ) {
			for ( uint32_t i = 0u; i < blockSize; ++i ) {
				outSamples[i] =
					static_cast<int64_t>( static_cast<uint64_t>( outSamples[i] ) << wastedBits );
			}
		}
		return true;
	}

public:
	[[nodiscard]] AudioCodecResult<DecodedAudioInfo> open( std::span<const uint8_t> bytes,
														   const AudioCodecsConfig& cfg ) {
		constexpr AudioContainerFormat kFmt = AudioContainerFormat::Flac;
		src_ = bytes;
		verifyCrc_ = cfg.verifyFlacCrc;
		if ( bytes.size() < 42u ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::TruncatedData, kFmt, 0u,
													"FLAC stream smaller than marker + STREAMINFO" );
		}
		if ( std::memcmp( bytes.data(), "fLaC", 4u ) != 0 ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::BadMagic, kFmt, 0u,
													"invalid FLAC stream marker (expected 'fLaC')" );
		}

		size_t cur = 4u;
		bool sawStreamInfo = false;
		bool isLast = false;
		while ( !isLast ) {
			if ( cur + 4u > bytes.size() ) {
				return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::TruncatedData, kFmt, cur,
														"truncated FLAC metadata block header" );
			}
			const uint8_t b0 = bytes[cur];
			isLast = ( ( b0 & 0x80u ) != 0u );
			const uint8_t blockType = static_cast<uint8_t>( b0 & 0x7Fu );
			const uint32_t blockLen = ( uint32_t( bytes[cur + 1u] ) << 16u ) |
									  ( uint32_t( bytes[cur + 2u] ) << 8u ) | uint32_t( bytes[cur + 3u] );
			cur += 4u;
			if ( blockType == 127u || blockLen > bytes.size() - cur ) {
				return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::CorruptHeader, kFmt, cur - 4u,
														"invalid FLAC metadata block type or length" );
			}
			if ( !sawStreamInfo ) {
				if ( blockType != 0u || blockLen != 34u ) {
					return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::CorruptHeader, kFmt, cur,
															"first FLAC metadata block must be 34-byte STREAMINFO" );
				}
				const uint8_t* p = bytes.data() + cur;
				streamInfo_.minBlockSize = static_cast<uint16_t>( ( uint16_t( p[0] ) << 8u ) | p[1] );
				streamInfo_.maxBlockSize = static_cast<uint16_t>( ( uint16_t( p[2] ) << 8u ) | p[3] );
				streamInfo_.minFrameSize =
					( uint32_t( p[4] ) << 16u ) | ( uint32_t( p[5] ) << 8u ) | uint32_t( p[6] );
				streamInfo_.maxFrameSize =
					( uint32_t( p[7] ) << 16u ) | ( uint32_t( p[8] ) << 8u ) | uint32_t( p[9] );
				streamInfo_.sampleRateHz = ( uint32_t( p[10] ) << 12u ) | ( uint32_t( p[11] ) << 4u ) |
										   ( uint32_t( p[12] ) >> 4u );
				streamInfo_.channels = ( ( uint32_t( p[12] ) >> 1u ) & 0x7u ) + 1u;
				streamInfo_.bitsPerSample =
					( ( ( uint32_t( p[12] ) & 1u ) << 4u ) | ( uint32_t( p[13] ) >> 4u ) ) + 1u;
				streamInfo_.totalSamples = ( uint64_t( p[13] & 0x0Fu ) << 32u ) |
										   ( uint64_t( p[14] ) << 24u ) | ( uint64_t( p[15] ) << 16u ) |
										   ( uint64_t( p[16] ) << 8u ) | uint64_t( p[17] );
				std::memcpy( streamInfo_.md5.data(), p + 18u, 16u );
				if ( streamInfo_.sampleRateHz == 0u || streamInfo_.channels == 0u ||
					 streamInfo_.channels > cfg.maxChannels || streamInfo_.bitsPerSample < 4u ||
					 streamInfo_.bitsPerSample > 32u || streamInfo_.maxBlockSize < 16u ) {
					return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::CorruptHeader, kFmt, cur,
															"invalid FLAC STREAMINFO parameters" );
				}
				sawStreamInfo = true;
			}
			cur += blockLen;
		}
		if ( !sawStreamInfo ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::CorruptHeader, kFmt, 4u,
													"FLAC missing STREAMINFO block" );
		}
		if ( cfg.maxDecodedFrames > 0u && streamInfo_.totalSamples > cfg.maxDecodedFrames ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::LimitExceeded, kFmt, 4u,
													"FLAC totalSamples exceeds max_decoded_frames" );
		}
		firstFrameOffset_ = cur;
		frameCursor_ = cur;

		DecodedAudioInfo info{};
		info.format = kFmt;
		info.sampleRateHz = streamInfo_.sampleRateHz;
		info.channels = streamInfo_.channels;
		info.bitsPerSample = streamInfo_.bitsPerSample;
		info.totalFrames = streamInfo_.totalSamples;
		info.channelLayout = inferDefaultChannelLayout( streamInfo_.channels );
		info.md5Signature = streamInfo_.md5;
		return audioCodecOk<DecodedAudioInfo>( std::move( info ) );
	}

	[[nodiscard]] const FlacStreamInfo& streamInfo() const noexcept { return streamInfo_; }
	[[nodiscard]] bool atEnd() const noexcept { return frameCursor_ >= src_.size(); }
	void reset() noexcept { frameCursor_ = firstFrameOffset_; }

	// Zero-allocation exact sample-accurate seek: scans frames from stream start into caller scratch
	// until reaching the frame containing `targetFrame`, returning exact intra-frame skip & length.
	[[nodiscard]] bool seekFrame( uint64_t targetFrame, int64_t* channelScratch, uint32_t scratchStrideFrames,
								  float* frameScratch, uint32_t& outSkipInFrame,
								  uint32_t& outFrameLen ) noexcept {
		reset();
		outSkipInFrame = 0u;
		outFrameLen = 0u;
		if ( targetFrame == 0ull ) {
			return true;
		}
		uint64_t pos = 0ull;
		while ( !atEnd() ) {
			auto fr = decodeNextFrameInto( channelScratch, scratchStrideFrames, frameScratch, nullptr );
			if ( !fr || fr.value() == 0u ) {
				return false;
			}
			const uint32_t n = fr.value();
			if ( targetFrame < pos + n ) {
				outSkipInFrame = static_cast<uint32_t>( targetFrame - pos );
				outFrameLen = n;
				return true;
			}
			pos += n;
		}
		return targetFrame == pos;
	}

	// Decodes one FLAC frame into caller-owned pre-allocated scratch buffers (ZERO heap allocations!).
	// `channelScratch` must have capacity >= channels * maxBlockSize int64_t elements.
	// `outInterleaved` (if non-null) must have capacity >= channels * maxBlockSize floats.
	// `outInt32Interleaved` (if non-null) receives bit-exact signed integer PCM samples!
	[[nodiscard]] AudioCodecResult<uint32_t>
	decodeNextFrameInto( int64_t* channelScratch, uint32_t scratchStrideFrames, float* outInterleaved,
						 int32_t* outInt32Interleaved = nullptr ) noexcept {
		constexpr AudioContainerFormat kFmt = AudioContainerFormat::Flac;
		if ( frameCursor_ >= src_.size() ) {
			return audioCodecOk<uint32_t>( 0u );
		}
		const size_t frameStart = frameCursor_;
		FlacBitReader br( src_, frameStart );

		uint64_t sync = 0u, res0 = 0u, blockingStrategy = 0u;
		uint64_t bsCode = 0u, srCode = 0u, chAssign = 0u, bpsCode = 0u, res1 = 0u;
		if ( !br.readBits( 14u, sync ) || sync != 0x3FFEu || !br.readBits( 1u, res0 ) || res0 != 0u ||
			 !br.readBits( 1u, blockingStrategy ) || !br.readBits( 4u, bsCode ) || !br.readBits( 4u, srCode ) ||
			 !br.readBits( 4u, chAssign ) || !br.readBits( 3u, bpsCode ) || !br.readBits( 1u, res1 ) ||
			 res1 != 0u ) {
			return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptFrame, kFmt, frameStart,
											"invalid FLAC frame sync or header bitfields" );
		}

		uint64_t codedNumber = 0u;
		if ( !br.readUtf8CodedUint( blockingStrategy != 0u, codedNumber ) ) {
			return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptFrame, kFmt, br.bytePosition(),
											"invalid UTF-8 coded frame/sample number" );
		}

		// Decode block size
		uint32_t blockSize = 0u;
		if ( bsCode == 0u ) {
			return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptFrame, kFmt, frameStart,
											"reserved FLAC block size code 0" );
		} else if ( bsCode == 1u ) {
			blockSize = 192u;
		} else if ( bsCode >= 2u && bsCode <= 5u ) {
			blockSize = 576u << ( static_cast<uint32_t>( bsCode ) - 2u );
		} else if ( bsCode == 6u ) {
			uint64_t v = 0u;
			if ( !br.readBits( 8u, v ) ) {
				return audioCodecErr<uint32_t>( AudioCodecErrorCode::TruncatedData, kFmt, br.bytePosition(),
												"truncated 8-bit FLAC block size" );
			}
			blockSize = static_cast<uint32_t>( v ) + 1u;
		} else if ( bsCode == 7u ) {
			uint64_t v = 0u;
			if ( !br.readBits( 16u, v ) ) {
				return audioCodecErr<uint32_t>( AudioCodecErrorCode::TruncatedData, kFmt, br.bytePosition(),
												"truncated 16-bit FLAC block size" );
			}
			blockSize = static_cast<uint32_t>( v ) + 1u;
		} else {
			blockSize = 256u << ( static_cast<uint32_t>( bsCode ) - 8u );
		}
		if ( blockSize == 0u || blockSize > scratchStrideFrames ) {
			return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptFrame, kFmt, frameStart,
											"FLAC frame blockSize exceeds scratch stride / maxBlockSize" );
		}

		// Decode sample rate
		if ( srCode == 12u ) {
			uint64_t dummy = 0u;
			if ( !br.readBits( 8u, dummy ) ) {
				return audioCodecErr<uint32_t>( AudioCodecErrorCode::TruncatedData, kFmt, br.bytePosition(),
												"truncated 8-bit sample rate" );
			}
		} else if ( srCode == 13u || srCode == 14u ) {
			uint64_t dummy = 0u;
			if ( !br.readBits( 16u, dummy ) ) {
				return audioCodecErr<uint32_t>( AudioCodecErrorCode::TruncatedData, kFmt, br.bytePosition(),
												"truncated 16-bit sample rate" );
			}
		} else if ( srCode == 15u ) {
			return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptFrame, kFmt, frameStart,
											"invalid FLAC sample rate code 15" );
		}

		// Frame header CRC-8 verification FIRST (RFC 9639 §9.1) so any header bit-flip
		// reports CorruptCrc rather than a spurious reserved-field/channel-mismatch error!
		const size_t crc8BytePos = br.bytePosition();
		uint64_t storedCrc8 = 0u;
		if ( !br.readBits( 8u, storedCrc8 ) ) {
			return audioCodecErr<uint32_t>( AudioCodecErrorCode::TruncatedData, kFmt, crc8BytePos,
											"truncated FLAC header CRC-8" );
		}
		if ( verifyCrc_ ) {
			const uint8_t computedCrc8 = flacCrc8( src_.subspan( frameStart, crc8BytePos - frameStart ) );
			if ( computedCrc8 != static_cast<uint8_t>( storedCrc8 ) ) {
				return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptCrc, kFmt, crc8BytePos,
												"FLAC frame header CRC-8 mismatch" );
			}
		}

		// Decode channels & sample bit depth (after header CRC-8 passes)
		uint32_t channels = 0u;
		if ( chAssign <= 7u ) {
			channels = static_cast<uint32_t>( chAssign ) + 1u;
		} else if ( chAssign <= 10u ) {
			channels = 2u;
		} else {
			return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptFrame, kFmt, frameStart,
											"reserved FLAC channel assignment" );
		}
		if ( channels != streamInfo_.channels ) {
			return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptFrame, kFmt, frameStart,
											"FLAC frame channel count mismatch vs STREAMINFO" );
		}

		uint32_t frameBps = streamInfo_.bitsPerSample;
		switch ( bpsCode ) {
			case 0u:
				frameBps = streamInfo_.bitsPerSample;
				break;
			case 1u:
				frameBps = 8u;
				break;
			case 2u:
				frameBps = 12u;
				break;
			case 4u:
				frameBps = 16u;
				break;
			case 5u:
				frameBps = 20u;
				break;
			case 6u:
				frameBps = 24u;
				break;
			case 7u:
				frameBps = 32u;
				break;
			default:
				return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptFrame, kFmt, frameStart,
												"reserved FLAC sample size code 3" );
		}

		// Decode all subframes (accounting for extra +1 bit on side channel!)
		for ( uint32_t ch = 0u; ch < channels; ++ch ) {
			uint32_t subBps = frameBps;
			if ( ( chAssign == 8u && ch == 1u ) || ( chAssign == 9u && ch == 0u ) ||
				 ( chAssign == 10u && ch == 1u ) ) {
				subBps += 1u;
			}
			int64_t* dstCh = channelScratch + size_t( ch ) * scratchStrideFrames;
			if ( !decodeSubframe( br, blockSize, subBps, dstCh ) ) {
				return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptFrame, kFmt, br.bytePosition(),
												"FLAC subframe decode error" );
			}
		}

		// Zero-pad to byte boundary and verify CRC-16 footer
		br.alignToByte();
		const size_t crc16BytePos = br.bytePosition();
		uint64_t storedCrc16 = 0u;
		if ( !br.readBits( 16u, storedCrc16 ) ) {
			return audioCodecErr<uint32_t>( AudioCodecErrorCode::TruncatedData, kFmt, crc16BytePos,
											"truncated FLAC frame CRC-16 footer" );
		}
		if ( verifyCrc_ ) {
			const uint16_t computedCrc16 = flacCrc16( src_.subspan( frameStart, crc16BytePos - frameStart ) );
			if ( computedCrc16 != static_cast<uint16_t>( storedCrc16 ) ) {
				return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptCrc, kFmt, crc16BytePos,
												"FLAC frame footer CRC-16 mismatch" );
			}
		}
		frameCursor_ = br.bytePosition();

		// Stereo channel decorrelation (exact RFC 9639 integer arithmetic)
		if ( chAssign == 8u ) {
			// Left / Side: right = left - side
			int64_t* left = channelScratch;
			int64_t* side = channelScratch + scratchStrideFrames;
			for ( uint32_t i = 0u; i < blockSize; ++i ) {
				side[i] = left[i] - side[i];
			}
		} else if ( chAssign == 9u ) {
			// Right / Side: left = side + right
			int64_t* side = channelScratch;
			int64_t* right = channelScratch + scratchStrideFrames;
			for ( uint32_t i = 0u; i < blockSize; ++i ) {
				side[i] = side[i] + right[i];
			}
		} else if ( chAssign == 10u ) {
			// Mid / Side: mid = (mid * 2) + (side & 1), left = (mid + side) >> 1, right = (mid - side) >> 1
			int64_t* mid = channelScratch;
			int64_t* side = channelScratch + scratchStrideFrames;
			for ( uint32_t i = 0u; i < blockSize; ++i ) {
				const int64_t s = side[i];
				const int64_t m = ( mid[i] * 2 ) + ( s & 1 );
				mid[i] = ( m + s ) >> 1;
				side[i] = ( m - s ) >> 1;
			}
		}

		// Interleave into FP32 (and optional bit-exact int32 output)
		const double invScale = 1.0 / static_cast<double>( 1ull << ( frameBps - 1u ) );
		if ( outInterleaved ) {
			for ( uint32_t i = 0u; i < blockSize; ++i ) {
				for ( uint32_t ch = 0u; ch < channels; ++ch ) {
					const int64_t sample = channelScratch[size_t( ch ) * scratchStrideFrames + i];
					outInterleaved[size_t( i ) * channels + ch] = static_cast<float>( double( sample ) * invScale );
				}
			}
		}
		if ( outInt32Interleaved ) {
			for ( uint32_t i = 0u; i < blockSize; ++i ) {
				for ( uint32_t ch = 0u; ch < channels; ++ch ) {
					outInt32Interleaved[size_t( i ) * channels + ch] =
						static_cast<int32_t>( channelScratch[size_t( ch ) * scratchStrideFrames + i] );
				}
			}
		}
		return audioCodecOk<uint32_t>( blockSize );
	}
};

[[nodiscard]] inline AudioCodecResult<DecodedAudioBuffer>
decodeFlacBytes( std::span<const uint8_t> bytes, const AudioCodecsConfig& cfg,
				 std::vector<int32_t>* outBitExactInt32 = nullptr ) {
	FlacStreamParser parser{};
	auto infoRes = parser.open( bytes, cfg );
	if ( !infoRes ) {
		return audioCodecErr<DecodedAudioBuffer>( std::move( infoRes ).error() );
	}
	DecodedAudioBuffer out{};
	out.info = std::move( infoRes ).value();
	const uint32_t maxBlock = std::max<uint32_t>( 16u, parser.streamInfo().maxBlockSize );
	const uint32_t ch = out.info.channels;
	std::vector<int64_t> chScratch( size_t( ch ) * maxBlock, 0 );
	std::vector<float> frameF32( size_t( ch ) * maxBlock, 0.0f );
	std::vector<int32_t> frameI32;
	if ( outBitExactInt32 ) {
		outBitExactInt32->clear();
		frameI32.resize( size_t( ch ) * maxBlock, 0 );
	}
	if ( out.info.totalFrames > 0u ) {
		out.interleavedPcm.reserve( static_cast<size_t>( out.info.totalFrames ) * ch );
		if ( outBitExactInt32 ) {
			outBitExactInt32->reserve( static_cast<size_t>( out.info.totalFrames ) * ch );
		}
	}

	uint64_t totalDecodedFrames = 0u;
	while ( !parser.atEnd() ) {
		auto fr = parser.decodeNextFrameInto( chScratch.data(), maxBlock, frameF32.data(),
											  outBitExactInt32 ? frameI32.data() : nullptr );
		if ( !fr ) {
			return audioCodecErr<DecodedAudioBuffer>( std::move( fr ).error() );
		}
		const uint32_t nFrames = fr.value();
		if ( nFrames == 0u ) {
			break;
		}
		totalDecodedFrames += nFrames;
		if ( cfg.maxDecodedFrames > 0u && totalDecodedFrames > cfg.maxDecodedFrames ) {
			return audioCodecErr<DecodedAudioBuffer>( AudioCodecErrorCode::LimitExceeded,
													  AudioContainerFormat::Flac, 0u,
													  "FLAC decoded frames exceed max_decoded_frames" );
		}
		const size_t nSamples = size_t( nFrames ) * ch;
		out.interleavedPcm.insert( out.interleavedPcm.end(), frameF32.begin(),
								   frameF32.begin() + static_cast<ptrdiff_t>( nSamples ) );
		if ( outBitExactInt32 ) {
			outBitExactInt32->insert( outBitExactInt32->end(), frameI32.begin(),
									  frameI32.begin() + static_cast<ptrdiff_t>( nSamples ) );
		}
	}
	out.info.totalFrames = totalDecodedFrames;
	return audioCodecOk<DecodedAudioBuffer>( std::move( out ) );
}

// ============================================================================
// Codec 3: Complete Native Pure C++20 Ogg (RFC 3533) + Vorbis I Multichannel
// Decoder (Arbitrary Channels: Mono, Stereo, Quad, 5.1, 7.1, Ambisonics+)
// ============================================================================

inline constexpr std::array<uint32_t, 256> kOggCrc32Table = []() constexpr {
	std::array<uint32_t, 256> t{};
	for ( uint32_t i = 0u; i < 256u; ++i ) {
		uint32_t r = i << 24u;
		for ( int k = 0; k < 8; ++k ) {
			r = ( ( r & 0x80000000u ) != 0u ) ? ( ( r << 1u ) ^ 0x04C11DB7u ) : ( r << 1u );
		}
		t[i] = r;
	}
	return t;
}();

[[nodiscard]] inline uint32_t oggPageCrc32( std::span<const uint8_t> pageBytes ) noexcept {
	uint32_t crc = 0u;
	for ( size_t i = 0u; i < pageBytes.size(); ++i ) {
		const uint8_t b = ( i >= 22u && i < 26u ) ? 0u : pageBytes[i];
		crc = ( crc << 8u ) ^ kOggCrc32Table[( ( crc >> 24u ) ^ b ) & 0xFFu];
	}
	return crc;
}

inline constexpr std::array<float, 256> kVorbisFloor1InverseDbTable = {
	1.0649863e-07f, 1.1341951e-07f, 1.2079015e-07f, 1.2863978e-07f, 1.3699951e-07f, 1.4590251e-07f,
	1.5538408e-07f, 1.6548181e-07f, 1.7623575e-07f, 1.8768855e-07f, 1.9988561e-07f, 2.1287530e-07f,
	2.2670913e-07f, 2.4144197e-07f, 2.5713223e-07f, 2.7384213e-07f, 2.9163793e-07f, 3.1059021e-07f,
	3.3077411e-07f, 3.5226968e-07f, 3.7516214e-07f, 3.9954229e-07f, 4.2550680e-07f, 4.5315863e-07f,
	4.8260743e-07f, 5.1396998e-07f, 5.4737065e-07f, 5.8294187e-07f, 6.2082472e-07f, 6.6116941e-07f,
	7.0413592e-07f, 7.4989464e-07f, 7.9862701e-07f, 8.5052630e-07f, 9.0579828e-07f, 9.6466216e-07f,
	1.0273513e-06f, 1.0941144e-06f, 1.1652161e-06f, 1.2409384e-06f, 1.3215816e-06f, 1.4074654e-06f,
	1.4989305e-06f, 1.5963394e-06f, 1.7000785e-06f, 1.8105592e-06f, 1.9282195e-06f, 2.0535261e-06f,
	2.1869758e-06f, 2.3290978e-06f, 2.4804557e-06f, 2.6416497e-06f, 2.8133190e-06f, 2.9961443e-06f,
	3.1908506e-06f, 3.3982101e-06f, 3.6190449e-06f, 3.8542308e-06f, 4.1047004e-06f, 4.3714470e-06f,
	4.6555282e-06f, 4.9580707e-06f, 5.2802740e-06f, 5.6234160e-06f, 5.9888572e-06f, 6.3780469e-06f,
	6.7925283e-06f, 7.2339451e-06f, 7.7040476e-06f, 8.2047000e-06f, 8.7378876e-06f, 9.3057248e-06f,
	9.9104632e-06f, 1.0554501e-05f, 1.1240392e-05f, 1.1970856e-05f, 1.2748789e-05f, 1.3577278e-05f,
	1.4459606e-05f, 1.5399272e-05f, 1.6400004e-05f, 1.7465768e-05f, 1.8600792e-05f, 1.9809576e-05f,
	2.1096914e-05f, 2.2467911e-05f, 2.3928002e-05f, 2.5482978e-05f, 2.7139006e-05f, 2.8902651e-05f,
	3.0780908e-05f, 3.2781225e-05f, 3.4911534e-05f, 3.7180282e-05f, 3.9596466e-05f, 4.2169667e-05f,
	4.4910090e-05f, 4.7828601e-05f, 5.0936773e-05f, 5.4246931e-05f, 5.7772202e-05f, 6.1526565e-05f,
	6.5524908e-05f, 6.9783085e-05f, 7.4317983e-05f, 7.9147585e-05f, 8.4291040e-05f, 8.9768747e-05f,
	9.5602426e-05f, 0.00010181521f, 0.00010843174f, 0.00011547824f, 0.00012298267f, 0.00013097477f,
	0.00013948625f, 0.00014855085f, 0.00015820453f, 0.00016848555f, 0.00017943469f, 0.00019109536f,
	0.00020351382f, 0.00021673929f, 0.00023082423f, 0.00024582449f, 0.00026179955f, 0.00027881276f,
	0.00029693158f, 0.00031622787f, 0.00033677814f, 0.00035866388f, 0.00038197188f, 0.00040679456f,
	0.00043323036f, 0.00046138411f, 0.00049136745f, 0.00052329927f, 0.00055730621f, 0.00059352311f,
	0.00063209358f, 0.00067317058f, 0.00071691700f, 0.00076350630f, 0.00081312324f, 0.00086596457f,
	0.00092223983f, 0.00098217216f, 0.0010459992f,	0.0011139742f,	0.0011863665f,	0.0012634633f,
	0.0013455702f,	0.0014330129f,	0.0015261382f,	0.0016253153f,	0.0017309374f,	0.0018434235f,
	0.0019632195f,	0.0020908006f,	0.0022266726f,	0.0023713743f,	0.0025254795f,	0.0026895994f,
	0.0028643847f,	0.0030505286f,	0.0032487691f,	0.0034598925f,	0.0036847358f,	0.0039241906f,
	0.0041792066f,	0.0044507950f,	0.0047400328f,	0.0050480668f,	0.0053761186f,	0.0057254891f,
	0.0060975636f,	0.0064938176f,	0.0069158225f,	0.0073652516f,	0.0078438871f,	0.0083536271f,
	0.0088964928f,	0.0094746370f,	0.010090352f,	0.010746080f,	0.011444421f,	0.012188144f,
	0.012980198f,	0.013823725f,	0.014722068f,	0.015678791f,	0.016697687f,	0.017782797f,
	0.018938423f,	0.020169149f,	0.021479854f,	0.022875735f,	0.024362330f,	0.025945531f,
	0.027631618f,	0.029427276f,	0.031339626f,	0.033376252f,	0.035545228f,	0.037855157f,
	0.040315199f,	0.042935108f,	0.045725273f,	0.048696758f,	0.051861348f,	0.055231591f,
	0.058820850f,	0.062643361f,	0.066714279f,	0.071049749f,	0.075666962f,	0.080584227f,
	0.085821044f,	0.091398179f,	0.097337747f,	0.10366330f,	0.11039993f,	0.11757434f,
	0.12521498f,	0.13335215f,	0.14201813f,	0.15124727f,	0.16107617f,	0.17154380f,
	0.18269168f,	0.19456402f,	0.20720788f,	0.22067342f,	0.23501402f,	0.25028656f,
	0.26655159f,	0.28387361f,	0.30232132f,	0.32196786f,	0.34289114f,	0.36517414f,
	0.38890521f,	0.41417847f,	0.44109412f,	0.46975890f,	0.50028648f,	0.53279791f,
	0.56742212f,	0.60429640f,	0.64356699f,	0.68538959f,	0.72993007f,	0.77736504f,
	0.82788260f,	0.88168307f,	0.93897980f,	1.00000000f,
};

[[nodiscard]] inline uint32_t vorbisIlog( int32_t x ) noexcept {
	uint32_t r = 0u;
	while ( x > 0 ) {
		++r;
		x >>= 1;
	}
	return r;
}

[[nodiscard]] inline float vorbisFloat32Unpack( uint32_t x ) noexcept {
	int32_t mantissa = static_cast<int32_t>( x & 0x1FFFFFu );
	const uint32_t sign = x & 0x80000000u;
	const int32_t exp = static_cast<int32_t>( ( x & 0x7FE00000u ) >> 21u );
	if ( sign != 0u ) {
		mantissa = -mantissa;
	}
	return std::ldexp( static_cast<float>( mantissa ), exp - 788 );
}

[[nodiscard]] inline uint32_t vorbisLookup1Values( uint32_t entries, uint32_t dimensions ) noexcept {
	if ( dimensions == 0u || entries == 0u ) {
		return 0u;
	}
	uint32_t r = static_cast<uint32_t>( std::floor( std::pow( double( entries ), 1.0 / double( dimensions ) ) ) );
	auto powFits = []( uint32_t base, uint32_t exp, uint32_t limit ) noexcept -> bool {
		uint64_t acc = 1ull;
		for ( uint32_t i = 0u; i < exp; ++i ) {
			acc *= base;
			if ( acc > limit ) {
				return false;
			}
		}
		return true;
	};
	while ( powFits( r + 1u, dimensions, entries ) ) {
		++r;
	}
	while ( r > 0u && !powFits( r, dimensions, entries ) ) {
		--r;
	}
	return r;
}

class VorbisBitReader {
	const uint8_t* data_ = nullptr;
	size_t size_ = 0u;
	size_t bytePos_ = 0u;
	uint32_t bitPos_ = 0u; // 0..7, LSB-first

public:
	VorbisBitReader() = default;
	explicit VorbisBitReader( std::span<const uint8_t> src ) noexcept
		: data_( src.data() ), size_( src.size() ), bytePos_( 0u ), bitPos_( 0u ) {}

	[[nodiscard]] bool eof() const noexcept { return bytePos_ >= size_; }

	[[nodiscard]] bool readBits( uint32_t count, uint32_t& out ) noexcept {
		if ( count == 0u ) {
			out = 0u;
			return true;
		}
		if ( count > 32u ) {
			return false;
		}
		uint32_t val = 0u;
		uint32_t shiftOut = 0u;
		uint32_t rem = count;
		while ( rem > 0u ) {
			if ( bytePos_ >= size_ ) {
				return false;
			}
			const uint32_t avail = 8u - bitPos_;
			const uint32_t take = std::min( rem, avail );
			const uint32_t mask = ( 1u << take ) - 1u;
			const uint32_t bits = ( static_cast<uint32_t>( data_[bytePos_] ) >> bitPos_ ) & mask;
			val |= ( bits << shiftOut );
			shiftOut += take;
			bitPos_ += take;
			if ( bitPos_ == 8u ) {
				bitPos_ = 0u;
				++bytePos_;
			}
			rem -= take;
		}
		out = val;
		return true;
	}

	[[nodiscard]] int32_t readBit() noexcept {
		if ( bytePos_ >= size_ ) {
			return -1;
		}
		const int32_t b = ( data_[bytePos_] >> bitPos_ ) & 1;
		if ( ++bitPos_ == 8u ) {
			bitPos_ = 0u;
			++bytePos_;
		}
		return b;
	}
};

struct VorbisCodebook {
	struct TrieNode {
		int32_t child[2]{ -1, -1 };
		int32_t symbol = -1;
		bool full = false;
	};

	uint32_t dimensions = 0u;
	uint32_t entries = 0u;
	uint8_t lookupType = 0u;
	uint32_t usedCount = 0u;
	int32_t singleSymbol = -1;
	std::vector<TrieNode> trie{};
	std::vector<float> vqValues{}; // entries * dimensions if lookupType != 0

	[[nodiscard]] bool insertCodeword( int32_t nodeIdx, uint32_t remDepth, int32_t sym ) {
		if ( trie[static_cast<size_t>( nodeIdx )].full || trie[static_cast<size_t>( nodeIdx )].symbol >= 0 ) {
			return false;
		}
		if ( remDepth == 0u ) {
			if ( trie[static_cast<size_t>( nodeIdx )].child[0] != -1 ||
				 trie[static_cast<size_t>( nodeIdx )].child[1] != -1 ) {
				return false;
			}
			trie[static_cast<size_t>( nodeIdx )].symbol = sym;
			trie[static_cast<size_t>( nodeIdx )].full = true;
			return true;
		}
		for ( int branch = 0; branch < 2; ++branch ) {
			int32_t c = trie[static_cast<size_t>( nodeIdx )].child[branch];
			if ( c == -1 ) {
				c = static_cast<int32_t>( trie.size() );
				trie.push_back( TrieNode{} );
				trie[static_cast<size_t>( nodeIdx )].child[branch] = c;
			}
			if ( insertCodeword( c, remDepth - 1u, sym ) ) {
				const int32_t l = trie[static_cast<size_t>( nodeIdx )].child[0];
				const int32_t r = trie[static_cast<size_t>( nodeIdx )].child[1];
				trie[static_cast<size_t>( nodeIdx )].full =
					( l != -1 && trie[static_cast<size_t>( l )].full && r != -1 &&
					  trie[static_cast<size_t>( r )].full );
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] int32_t decodeScalar( VorbisBitReader& br ) const noexcept {
		if ( trie.empty() ) {
			return -1;
		}
		int32_t node = 0;
		while ( node >= 0 ) {
			const TrieNode& n = trie[static_cast<size_t>( node )];
			if ( n.symbol >= 0 ) {
				return n.symbol;
			}
			const int32_t bit = br.readBit();
			if ( bit < 0 ) {
				return -1;
			}
			node = n.child[bit];
		}
		return -1;
	}
};

struct VorbisFloor1 {
	uint8_t partitions = 0u;
	std::array<uint8_t, 32> partitionClassList{};
	std::array<uint8_t, 16> classDimensions{};
	std::array<uint8_t, 16> classSubclasses{};
	std::array<uint8_t, 16> classMasterbooks{};
	std::array<std::array<int16_t, 8>, 16> subclassBooks{};
	uint8_t multiplier = 1u;
	uint8_t rangeBits = 0u;
	uint32_t values = 2u;
	std::array<uint16_t, 65> xList{};
	std::array<uint8_t, 65> sortedOrder{};
	std::array<uint8_t, 65> lowNeighbor{};
	std::array<uint8_t, 65> highNeighbor{};
};

struct VorbisResidue {
	uint16_t type = 0u;
	uint32_t begin = 0u;
	uint32_t end = 0u;
	uint32_t partitionSize = 1u;
	uint8_t classifications = 1u;
	uint8_t classbook = 0u;
	std::array<uint8_t, 64> cascade{};
	std::array<std::array<int16_t, 8>, 64> books{};
};

struct VorbisMapping {
	uint8_t submaps = 1u;
	uint8_t couplingSteps = 0u;
	std::array<uint8_t, 256> couplingMag{};
	std::array<uint8_t, 256> couplingAng{};
	std::vector<uint8_t> channelMux{};
	std::array<uint8_t, 16> submapFloor{};
	std::array<uint8_t, 16> submapResidue{};
};

struct VorbisMode {
	uint8_t blockFlag = 0u;
	uint8_t mapping = 0u;
};

struct VorbisImdctPlan {
	uint32_t n = 0u;
	uint32_t m = 0u; // n / 4
	std::vector<float> preCos{};
	std::vector<float> preSin{};
	std::vector<float> fftCos{};
	std::vector<float> fftSin{};
	std::vector<uint32_t> bitRev{};
	std::vector<float> slopeWindow{}; // length n / 2

	void init( uint32_t blockSize ) {
		n = blockSize;
		m = blockSize / 4u;
		preCos.resize( m );
		preSin.resize( m );
		constexpr double kPi = 3.14159265358979323846;
		const double twoPiOverN = ( 2.0 * kPi ) / double( n );
		for ( uint32_t k = 0u; k < m; ++k ) {
			const double angle = twoPiOverN * ( double( k ) + 0.125 );
			preCos[k] = static_cast<float>( std::cos( angle ) );
			preSin[k] = static_cast<float>( std::sin( angle ) );
		}
		fftCos.resize( m / 2u );
		fftSin.resize( m / 2u );
		for ( uint32_t k = 0u; k < m / 2u; ++k ) {
			const double angle = ( -2.0 * kPi * double( k ) ) / double( m );
			fftCos[k] = static_cast<float>( std::cos( angle ) );
			fftSin[k] = static_cast<float>( std::sin( angle ) );
		}
		uint32_t bits = 0u;
		while ( ( 1u << bits ) < m ) {
			++bits;
		}
		bitRev.resize( m );
		for ( uint32_t i = 0u; i < m; ++i ) {
			uint32_t x = i;
			uint32_t rev = 0u;
			for ( uint32_t b = 0u; b < bits; ++b ) {
				rev = ( rev << 1u ) | ( x & 1u );
				x >>= 1u;
			}
			bitRev[i] = rev;
		}
		const uint32_t half = n / 2u;
		slopeWindow.resize( half );
		for ( uint32_t i = 0u; i < half; ++i ) {
			const double s = std::sin( ( double( i ) + 0.5 ) / double( half ) * ( 0.5 * kPi ) );
			slopeWindow[i] = static_cast<float>( std::sin( 0.5 * kPi * s * s ) );
		}
	}

	// Zero-allocation exact Vorbis I IMDCT (spec section 4.3.5):
	//   y[t] = sum_{k=0}^{N/2-1} X[k] * cos( 2*pi/N * (t + 0.5 + N/4) * (k + 0.5) )
	// `workRe`, `workIm` each >= m floats; `cScratch` >= N/2 floats; `out` >= N floats.
	void execute( const float* inSpec, float* outTime, float* workRe, float* workIm,
				  float* cScratch ) const noexcept {
		const uint32_t half = n / 2u;
		for ( uint32_t k = 0u; k < m; ++k ) {
			const float xr = inSpec[2u * k];
			const float xi = inSpec[half - 1u - 2u * k];
			const float c = preCos[k];
			const float s = preSin[k];
			const uint32_t r = bitRev[k];
			// (xr + j*xi) * (c - j*s)
			workRe[r] = xr * c + xi * s;
			workIm[r] = xi * c - xr * s;
		}
		// Iterative Cooley-Tukey radix-2 FFT of size m (forward sign exp(-j*2*pi*k*q/m))
		for ( uint32_t len = 2u; len <= m; len <<= 1u ) {
			const uint32_t halfLen = len >> 1u;
			const uint32_t step = m / len;
			for ( uint32_t base = 0u; base < m; base += len ) {
				for ( uint32_t j = 0u; j < halfLen; ++j ) {
					const uint32_t tw = j * step;
					const float wr = fftCos[tw];
					const float wi = fftSin[tw];
					const uint32_t u = base + j;
					const uint32_t v = u + halfLen;
					const float tr = wr * workRe[v] - wi * workIm[v];
					const float ti = wr * workIm[v] + wi * workRe[v];
					workRe[v] = workRe[u] - tr;
					workIm[v] = workIm[u] - ti;
					workRe[u] += tr;
					workIm[u] += ti;
				}
			}
		}
		// Post-twiddle -> c[0 .. N/2-1]
		for ( uint32_t q = 0u; q < m; ++q ) {
			const float c = preCos[q];
			const float s = preSin[q];
			const float wr = workRe[q] * c + workIm[q] * s;
			const float wi = workIm[q] * c - workRe[q] * s;
			cScratch[2u * q] = wr;
			cScratch[half - 1u - 2u * q] = -wi;
		}
		// Exact 4-quadrant Vorbis I symmetry unfolding
		for ( uint32_t i = 0u; i < m; ++i ) {
			outTime[i] = cScratch[m + i];
			outTime[m + i] = -cScratch[half - 1u - i];
			outTime[half + i] = -cScratch[m - 1u - i];
			outTime[half + m + i] = -cScratch[i];
		}
	}
};

class OggVorbisStreamParser {
	struct OggPageInfo {
		size_t pageStart = 0u;
		size_t payloadStart = 0u;
		uint8_t headerType = 0u;
		int64_t granulePos = -1;
		uint32_t serialNo = 0u;
		uint8_t numSegments = 0u;
		const uint8_t* segTable = nullptr;
	};

	std::span<const uint8_t> src_{};
	DecodedAudioInfo info_{};
	bool verifyCrc_ = true;
	uint32_t blockSize0_ = 0u;
	uint32_t blockSize1_ = 0u;
	uint32_t serialNo_ = 0u;
	size_t audioStartPageOffset_ = 0u;
	size_t pageCursor_ = 0u;
	uint8_t segCursor_ = 0u;
	size_t segPayloadCursor_ = 0u;
	OggPageInfo curPage_{};
	bool hasCurPage_ = false;
	bool reachedEos_ = false;
	int64_t lastPacketGranule_ = -1;
	uint64_t totalEmittedFrames_ = 0ull;

	std::vector<VorbisCodebook> codebooks_{};
	std::vector<VorbisFloor1> floors_{};
	std::vector<VorbisResidue> residues_{};
	std::vector<VorbisMapping> mappings_{};
	std::vector<VorbisMode> modes_{};
	VorbisImdctPlan imdct0_{};
	VorbisImdctPlan imdct1_{};

	// Pre-allocated steady-state decode scratch buffers (0 heap allocations during packet decode!).
	std::vector<uint8_t> packetScratch_{};
	std::vector<float> spectrumScratch_{}; // channels * (bs1/2)
	std::vector<float> floorScratch_{};	   // channels * (bs1/2)
	std::vector<uint8_t> nonzeroFlags_{};  // channels
	std::vector<uint8_t> doNotDecode_{};   // channels
	std::vector<int32_t> residueClassBuf_{};
	std::vector<float> imdctOutScratch_{}; // bs1
	std::vector<float> imdctWorkRe_{};	   // bs1 / 4
	std::vector<float> imdctWorkIm_{};	   // bs1 / 4
	std::vector<float> imdctCScratch_{};   // bs1 / 2
	std::vector<float> overlapBuffer_{};   // channels * (bs1/2)
	bool hasPrevBlock_ = false;
	uint8_t prevBlockFlag_ = 0u;

	[[nodiscard]] AudioCodecResult<bool> loadNextOggPage() noexcept {
		constexpr AudioContainerFormat kFmt = AudioContainerFormat::OggVorbis;
		while ( pageCursor_ < src_.size() ) {
			if ( src_.size() - pageCursor_ < 27u ) {
				return audioCodecErr<bool>( AudioCodecErrorCode::TruncatedData, kFmt, pageCursor_,
											"truncated Ogg page header" );
			}
			const uint8_t* p = src_.data() + pageCursor_;
			if ( std::memcmp( p, "OggS", 4u ) != 0 || p[4] != 0u ) {
				return audioCodecErr<bool>( AudioCodecErrorCode::BadMagic, kFmt, pageCursor_,
											"invalid OggS page capture pattern or version" );
			}
			const uint8_t nSeg = p[26];
			if ( src_.size() - pageCursor_ < 27u + nSeg ) {
				return audioCodecErr<bool>( AudioCodecErrorCode::TruncatedData, kFmt, pageCursor_,
											"truncated Ogg segment table" );
			}
			size_t bodyBytes = 0u;
			for ( uint32_t i = 0u; i < nSeg; ++i ) {
				bodyBytes += p[27u + i];
			}
			const size_t totalPageBytes = 27u + nSeg + bodyBytes;
			if ( totalPageBytes > src_.size() - pageCursor_ ) {
				return audioCodecErr<bool>( AudioCodecErrorCode::TruncatedData, kFmt, pageCursor_,
											"truncated Ogg page payload" );
			}
			if ( verifyCrc_ ) {
				const uint32_t storedCrc = rdU32LE( p + 22u );
				const uint32_t computedCrc = oggPageCrc32( src_.subspan( pageCursor_, totalPageBytes ) );
				if ( storedCrc != computedCrc ) {
					return audioCodecErr<bool>( AudioCodecErrorCode::CorruptCrc, kFmt, pageCursor_ + 22u,
												"Ogg page CRC-32 mismatch" );
				}
			}
			curPage_.pageStart = pageCursor_;
			curPage_.payloadStart = pageCursor_ + 27u + nSeg;
			curPage_.headerType = p[5];
			curPage_.granulePos = static_cast<int64_t>( rdU64LE( p + 6u ) );
			curPage_.serialNo = rdU32LE( p + 14u );
			curPage_.numSegments = nSeg;
			curPage_.segTable = p + 27u;
			pageCursor_ += totalPageBytes;
			segCursor_ = 0u;
			segPayloadCursor_ = curPage_.payloadStart;
			hasCurPage_ = true;
			if ( serialNo_ == 0u ) {
				serialNo_ = curPage_.serialNo;
			}
			if ( curPage_.serialNo == serialNo_ ) {
				return audioCodecOk<bool>( true );
			}
		}
		hasCurPage_ = false;
		return audioCodecOk<bool>( false );
	}

	// Reads next logical Vorbis packet into `packetScratch_` (0 allocations once pre-reserved!).
	[[nodiscard]] AudioCodecResult<bool> readNextPacket( bool allowGrow, bool& outIsEosPage ) {
		outIsEosPage = false;
		lastPacketGranule_ = -1;
		size_t pktLen = 0u;
		bool started = false;
		while ( true ) {
			if ( !hasCurPage_ || segCursor_ >= curPage_.numSegments ) {
				auto np = loadNextOggPage();
				if ( !np ) {
					return np;
				}
				if ( !np.value() ) {
					reachedEos_ = true;
					return audioCodecOk<bool>( false );
				}
			}
			while ( segCursor_ < curPage_.numSegments ) {
				const uint8_t segLen = curPage_.segTable[segCursor_++];
				if ( segLen > 0u ) {
					if ( pktLen + segLen > packetScratch_.size() ) {
						if ( !allowGrow ) {
							return audioCodecErr<bool>( AudioCodecErrorCode::CorruptFrame,
														AudioContainerFormat::OggVorbis, segPayloadCursor_,
														"Ogg packet exceeds pre-allocated scratch capacity" );
						}
						packetScratch_.resize( pktLen + segLen );
					}
					std::memcpy( packetScratch_.data() + pktLen, src_.data() + segPayloadCursor_, segLen );
					pktLen += segLen;
					segPayloadCursor_ += segLen;
				}
				started = true;
				if ( segLen < 255u ) {
					if ( segCursor_ == curPage_.numSegments ) {
						lastPacketGranule_ = curPage_.granulePos;
						outIsEosPage = ( ( curPage_.headerType & 0x04u ) != 0u );
					}
					curPacketLen_ = pktLen;
					return audioCodecOk<bool>( started );
				}
			}
		}
	}

	size_t curPacketLen_ = 0u;

	[[nodiscard]] bool parseCodebook( VorbisBitReader& br, VorbisCodebook& cb ) {
		uint32_t sync = 0u, dims = 0u, ents = 0u, ordered = 0u;
		if ( !br.readBits( 24u, sync ) || sync != 0x564342u || !br.readBits( 16u, dims ) ||
			 !br.readBits( 24u, ents ) || !br.readBits( 1u, ordered ) ) {
			return false;
		}
		if ( dims == 0u || ents == 0u || ents > 65536u ) {
			return false;
		}
		cb.dimensions = dims;
		cb.entries = ents;
		std::vector<uint8_t> lengths( ents, 0u );
		if ( ordered == 0u ) {
			uint32_t sparse = 0u;
			if ( !br.readBits( 1u, sparse ) ) {
				return false;
			}
			for ( uint32_t i = 0u; i < ents; ++i ) {
				if ( sparse != 0u ) {
					uint32_t used = 0u;
					if ( !br.readBits( 1u, used ) ) {
						return false;
					}
					if ( used == 0u ) {
						lengths[i] = 0u;
						continue;
					}
				}
				uint32_t lenM1 = 0u;
				if ( !br.readBits( 5u, lenM1 ) ) {
					return false;
				}
				lengths[i] = static_cast<uint8_t>( lenM1 + 1u );
			}
		} else {
			uint32_t curLenM1 = 0u;
			if ( !br.readBits( 5u, curLenM1 ) ) {
				return false;
			}
			uint32_t curLen = curLenM1 + 1u;
			uint32_t curEntry = 0u;
			while ( curEntry < ents ) {
				if ( curLen > 32u ) {
					return false;
				}
				uint32_t num = 0u;
				const uint32_t bits = vorbisIlog( static_cast<int32_t>( ents - curEntry ) );
				if ( !br.readBits( bits, num ) || num > ents - curEntry ) {
					return false;
				}
				for ( uint32_t k = 0u; k < num; ++k ) {
					lengths[curEntry++] = static_cast<uint8_t>( curLen );
				}
				++curLen;
			}
		}

		cb.trie.clear();
		cb.trie.push_back( VorbisCodebook::TrieNode{} );
		cb.usedCount = 0u;
		cb.singleSymbol = -1;
		for ( uint32_t i = 0u; i < ents; ++i ) {
			if ( lengths[i] > 0u ) {
				++cb.usedCount;
				cb.singleSymbol = static_cast<int32_t>( i );
				if ( !cb.insertCodeword( 0, lengths[i], static_cast<int32_t>( i ) ) ) {
					return false;
				}
			}
		}

		uint32_t lutType = 0u;
		if ( !br.readBits( 4u, lutType ) || lutType > 2u ) {
			return false;
		}
		cb.lookupType = static_cast<uint8_t>( lutType );
		if ( lutType != 0u ) {
			uint32_t rawMin = 0u, rawDelta = 0u, valBitsM1 = 0u, seqP = 0u;
			if ( !br.readBits( 32u, rawMin ) || !br.readBits( 32u, rawDelta ) || !br.readBits( 4u, valBitsM1 ) ||
				 !br.readBits( 1u, seqP ) ) {
				return false;
			}
			const float minVal = vorbisFloat32Unpack( rawMin );
			const float deltaVal = vorbisFloat32Unpack( rawDelta );
			const uint32_t valBits = valBitsM1 + 1u;
			const uint32_t lutValues = ( lutType == 1u ) ? vorbisLookup1Values( ents, dims ) : ( ents * dims );
			if ( lutValues > 1048576u ) {
				return false;
			}
			std::vector<uint32_t> mults( lutValues, 0u );
			for ( uint32_t i = 0u; i < lutValues; ++i ) {
				if ( !br.readBits( valBits, mults[i] ) ) {
					return false;
				}
			}
			cb.vqValues.assign( size_t( ents ) * dims, 0.0f );
			for ( uint32_t e = 0u; e < ents; ++e ) {
				float last = 0.0f;
				if ( lutType == 1u ) {
					uint64_t div = 1ull;
					const uint64_t base = std::max<uint64_t>( 1ull, lutValues );
					for ( uint32_t d = 0u; d < dims; ++d ) {
						const uint32_t off =
							( lutValues > 0u && div > 0ull ) ? static_cast<uint32_t>( ( uint64_t( e ) / div ) % base )
															 : 0u;
						const float v = static_cast<float>( mults[off] ) * deltaVal + minVal + last;
						cb.vqValues[size_t( e ) * dims + d] = v;
						if ( seqP != 0u ) {
							last = v;
						}
						if ( div <= uint64_t( ents ) ) {
							div *= base;
						}
					}
				} else {
					for ( uint32_t d = 0u; d < dims; ++d ) {
						const float v =
							static_cast<float>( mults[size_t( e ) * dims + d] ) * deltaVal + minVal + last;
						cb.vqValues[size_t( e ) * dims + d] = v;
						if ( seqP != 0u ) {
							last = v;
						}
					}
				}
			}
		}
		return true;
	}

	[[nodiscard]] bool parseSetupPacket( std::span<const uint8_t> pkt ) {
		if ( pkt.size() < 7u || pkt[0] != 5u || std::memcmp( pkt.data() + 1u, "vorbis", 6u ) != 0 ) {
			return false;
		}
		VorbisBitReader br( pkt.subspan( 7u ) );

		// 1. Codebooks
		uint32_t cbCountM1 = 0u;
		if ( !br.readBits( 8u, cbCountM1 ) ) {
			return false;
		}
		const uint32_t cbCount = cbCountM1 + 1u;
		codebooks_.assign( cbCount, VorbisCodebook{} );
		for ( uint32_t i = 0u; i < cbCount; ++i ) {
			if ( !parseCodebook( br, codebooks_[i] ) ) {
				return false;
			}
		}

		// 2. Time domain transforms (all 0 in Vorbis I)
		uint32_t timeCountM1 = 0u;
		if ( !br.readBits( 6u, timeCountM1 ) ) {
			return false;
		}
		for ( uint32_t i = 0u; i <= timeCountM1; ++i ) {
			uint32_t zero = 0u;
			if ( !br.readBits( 16u, zero ) || zero != 0u ) {
				return false;
			}
		}

		// 3. Floors (Floor 1)
		uint32_t floorCountM1 = 0u;
		if ( !br.readBits( 6u, floorCountM1 ) ) {
			return false;
		}
		floors_.assign( floorCountM1 + 1u, VorbisFloor1{} );
		for ( uint32_t fi = 0u; fi <= floorCountM1; ++fi ) {
			uint32_t floorType = 0u;
			if ( !br.readBits( 16u, floorType ) || floorType != 1u ) {
				return false;
			}
			VorbisFloor1& fl = floors_[fi];
			uint32_t parts = 0u;
			if ( !br.readBits( 5u, parts ) ) {
				return false;
			}
			fl.partitions = static_cast<uint8_t>( parts );
			int32_t maxClass = -1;
			for ( uint32_t i = 0u; i < parts; ++i ) {
				uint32_t cls = 0u;
				if ( !br.readBits( 4u, cls ) ) {
					return false;
				}
				fl.partitionClassList[i] = static_cast<uint8_t>( cls );
				maxClass = std::max( maxClass, static_cast<int32_t>( cls ) );
			}
			for ( int32_t c = 0; c <= maxClass; ++c ) {
				uint32_t dimM1 = 0u, sub = 0u;
				if ( !br.readBits( 3u, dimM1 ) || !br.readBits( 2u, sub ) ) {
					return false;
				}
				fl.classDimensions[static_cast<size_t>( c )] = static_cast<uint8_t>( dimM1 + 1u );
				fl.classSubclasses[static_cast<size_t>( c )] = static_cast<uint8_t>( sub );
				if ( sub > 0u ) {
					uint32_t mb = 0u;
					if ( !br.readBits( 8u, mb ) || mb >= cbCount ) {
						return false;
					}
					fl.classMasterbooks[static_cast<size_t>( c )] = static_cast<uint8_t>( mb );
				}
				const uint32_t nSub = 1u << sub;
				for ( uint32_t s = 0u; s < nSub; ++s ) {
					uint32_t sbRaw = 0u;
					if ( !br.readBits( 8u, sbRaw ) ) {
						return false;
					}
					const int16_t sb = static_cast<int16_t>( static_cast<int32_t>( sbRaw ) - 1 );
					if ( sb >= static_cast<int32_t>( cbCount ) ) {
						return false;
					}
					fl.subclassBooks[static_cast<size_t>( c )][s] = sb;
				}
			}
			uint32_t multM1 = 0u, rBits = 0u;
			if ( !br.readBits( 2u, multM1 ) || !br.readBits( 4u, rBits ) ) {
				return false;
			}
			fl.multiplier = static_cast<uint8_t>( multM1 + 1u );
			fl.rangeBits = static_cast<uint8_t>( rBits );
			fl.xList[0] = 0u;
			fl.xList[1] = static_cast<uint16_t>( 1u << rBits );
			uint32_t count = 2u;
			for ( uint32_t i = 0u; i < parts; ++i ) {
				const uint8_t cls = fl.partitionClassList[i];
				for ( uint8_t d = 0u; d < fl.classDimensions[cls]; ++d ) {
					if ( count >= 65u ) {
						return false;
					}
					uint32_t xv = 0u;
					if ( !br.readBits( rBits, xv ) ) {
						return false;
					}
					fl.xList[count++] = static_cast<uint16_t>( xv );
				}
			}
			fl.values = count;
			// Precompute sorted order & low/high neighbors once at header parse
			for ( uint32_t i = 0u; i < count; ++i ) {
				fl.sortedOrder[i] = static_cast<uint8_t>( i );
			}
			std::sort( fl.sortedOrder.begin(), fl.sortedOrder.begin() + count,
					   [&]( uint8_t a, uint8_t b ) { return fl.xList[a] < fl.xList[b]; } );
			for ( uint32_t i = 2u; i < count; ++i ) {
				uint8_t lo = 0u, hi = 1u;
				uint16_t bestLoX = 0u;
				uint16_t bestHiX = 0xFFFFu;
				const uint16_t xi = fl.xList[i];
				for ( uint32_t j = 0u; j < i; ++j ) {
					const uint16_t xj = fl.xList[j];
					if ( xj < xi && xj >= bestLoX ) {
						bestLoX = xj;
						lo = static_cast<uint8_t>( j );
					}
					if ( xj > xi && xj <= bestHiX ) {
						bestHiX = xj;
						hi = static_cast<uint8_t>( j );
					}
				}
				fl.lowNeighbor[i] = lo;
				fl.highNeighbor[i] = hi;
			}
		}

		// 4. Residues
		uint32_t resCountM1 = 0u;
		if ( !br.readBits( 6u, resCountM1 ) ) {
			return false;
		}
		residues_.assign( resCountM1 + 1u, VorbisResidue{} );
		for ( uint32_t ri = 0u; ri <= resCountM1; ++ri ) {
			VorbisResidue& res = residues_[ri];
			uint32_t rType = 0u, beg = 0u, end = 0u, pSzM1 = 0u, clsM1 = 0u, cb = 0u;
			if ( !br.readBits( 16u, rType ) || rType > 2u || !br.readBits( 24u, beg ) ||
				 !br.readBits( 24u, end ) || !br.readBits( 24u, pSzM1 ) || !br.readBits( 6u, clsM1 ) ||
				 !br.readBits( 8u, cb ) || cb >= cbCount || end < beg ) {
				return false;
			}
			res.type = static_cast<uint16_t>( rType );
			res.begin = beg;
			res.end = end;
			res.partitionSize = pSzM1 + 1u;
			res.classifications = static_cast<uint8_t>( clsM1 + 1u );
			res.classbook = static_cast<uint8_t>( cb );
			for ( uint32_t c = 0u; c < res.classifications; ++c ) {
				uint32_t low = 0u, hasHigh = 0u, high = 0u;
				if ( !br.readBits( 3u, low ) || !br.readBits( 1u, hasHigh ) ) {
					return false;
				}
				if ( hasHigh != 0u && !br.readBits( 5u, high ) ) {
					return false;
				}
				res.cascade[c] = static_cast<uint8_t>( ( high << 3u ) | low );
			}
			for ( uint32_t c = 0u; c < res.classifications; ++c ) {
				for ( uint32_t b = 0u; b < 8u; ++b ) {
					if ( ( res.cascade[c] & ( 1u << b ) ) != 0u ) {
						uint32_t bk = 0u;
						if ( !br.readBits( 8u, bk ) || bk >= cbCount ) {
							return false;
						}
						res.books[c][b] = static_cast<int16_t>( bk );
					} else {
						res.books[c][b] = -1;
					}
				}
			}
		}

		// 5. Mappings
		uint32_t mapCountM1 = 0u;
		if ( !br.readBits( 6u, mapCountM1 ) ) {
			return false;
		}
		mappings_.assign( mapCountM1 + 1u, VorbisMapping{} );
		const uint32_t chBits = vorbisIlog( static_cast<int32_t>( info_.channels ) - 1 );
		for ( uint32_t mi = 0u; mi <= mapCountM1; ++mi ) {
			uint32_t mapType = 0u;
			if ( !br.readBits( 16u, mapType ) || mapType != 0u ) {
				return false;
			}
			VorbisMapping& mp = mappings_[mi];
			uint32_t hasSubmaps = 0u;
			if ( !br.readBits( 1u, hasSubmaps ) ) {
				return false;
			}
			if ( hasSubmaps != 0u ) {
				uint32_t smM1 = 0u;
				if ( !br.readBits( 4u, smM1 ) ) {
					return false;
				}
				mp.submaps = static_cast<uint8_t>( smM1 + 1u );
			} else {
				mp.submaps = 1u;
			}
			uint32_t hasCoupling = 0u;
			if ( !br.readBits( 1u, hasCoupling ) ) {
				return false;
			}
			if ( hasCoupling != 0u ) {
				uint32_t csM1 = 0u;
				if ( !br.readBits( 8u, csM1 ) ) {
					return false;
				}
				mp.couplingSteps = static_cast<uint8_t>( csM1 + 1u );
				for ( uint32_t j = 0u; j < mp.couplingSteps; ++j ) {
					uint32_t mag = 0u, ang = 0u;
					if ( !br.readBits( chBits, mag ) || !br.readBits( chBits, ang ) || mag == ang ||
						 mag >= info_.channels || ang >= info_.channels ) {
						return false;
					}
					mp.couplingMag[j] = static_cast<uint8_t>( mag );
					mp.couplingAng[j] = static_cast<uint8_t>( ang );
				}
			}
			uint32_t reserved = 0u;
			if ( !br.readBits( 2u, reserved ) || reserved != 0u ) {
				return false;
			}
			mp.channelMux.assign( info_.channels, 0u );
			if ( mp.submaps > 1u ) {
				for ( uint32_t c = 0u; c < info_.channels; ++c ) {
					uint32_t mx = 0u;
					if ( !br.readBits( 4u, mx ) || mx >= mp.submaps ) {
						return false;
					}
					mp.channelMux[c] = static_cast<uint8_t>( mx );
				}
			}
			for ( uint32_t s = 0u; s < mp.submaps; ++s ) {
				uint32_t tIdx = 0u, fIdx = 0u, rIdx = 0u;
				if ( !br.readBits( 8u, tIdx ) || !br.readBits( 8u, fIdx ) || !br.readBits( 8u, rIdx ) ||
					 tIdx > timeCountM1 || fIdx >= floors_.size() || rIdx >= residues_.size() ) {
					return false;
				}
				mp.submapFloor[s] = static_cast<uint8_t>( fIdx );
				mp.submapResidue[s] = static_cast<uint8_t>( rIdx );
			}
		}

		// 6. Modes
		uint32_t modeCountM1 = 0u;
		if ( !br.readBits( 6u, modeCountM1 ) ) {
			return false;
		}
		modes_.assign( modeCountM1 + 1u, VorbisMode{} );
		for ( uint32_t i = 0u; i <= modeCountM1; ++i ) {
			uint32_t bf = 0u, wt = 0u, tt = 0u, mp = 0u;
			if ( !br.readBits( 1u, bf ) || !br.readBits( 16u, wt ) || !br.readBits( 16u, tt ) ||
				 !br.readBits( 8u, mp ) || wt != 0u || tt != 0u || mp >= mappings_.size() ) {
				return false;
			}
			modes_[i].blockFlag = static_cast<uint8_t>( bf );
			modes_[i].mapping = static_cast<uint8_t>( mp );
		}
		uint32_t framing = 0u;
		return br.readBits( 1u, framing ) && framing == 1u;
	}

	static int32_t floor1RenderPoint( int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x ) noexcept {
		const int32_t dy = y1 - y0;
		const int32_t adx = x1 - x0;
		const int32_t ady = ( dy < 0 ) ? -dy : dy;
		const int32_t err = ady * ( x - x0 );
		const int32_t off = ( adx > 0 ) ? ( err / adx ) : 0;
		return ( dy < 0 ) ? ( y0 - off ) : ( y0 + off );
	}

	static void floor1RenderLine( int32_t x0, int32_t y0, int32_t x1, int32_t y1, float* dst,
								  int32_t n ) noexcept {
		const int32_t dy = y1 - y0;
		const int32_t adx = x1 - x0;
		const int32_t ady = ( dy < 0 ) ? -dy : dy;
		const int32_t base = ( adx > 0 ) ? ( dy / adx ) : 0;
		const int32_t sy = ( dy < 0 ) ? ( base - 1 ) : ( base + 1 );
		const int32_t adyRem = ady - ( ( base < 0 ) ? -base : base ) * adx;
		int32_t x = x0;
		int32_t y = y0;
		int32_t err = 0;
		if ( x >= 0 && x < n ) {
			dst[x] = kVorbisFloor1InverseDbTable[static_cast<size_t>( std::clamp( y, 0, 255 ) )];
		}
		for ( ++x; x < x1 && x < n; ++x ) {
			err += adyRem;
			if ( err >= adx ) {
				err -= adx;
				y += sy;
			} else {
				y += base;
			}
			if ( x >= 0 ) {
				dst[x] = kVorbisFloor1InverseDbTable[static_cast<size_t>( std::clamp( y, 0, 255 ) )];
			}
		}
	}

	[[nodiscard]] bool decodeFloor1( VorbisBitReader& br, const VorbisFloor1& fl, uint32_t halfN,
									 float* outFloor, bool& outNonzero ) const noexcept {
		const int32_t nz = br.readBit();
		if ( nz < 0 ) {
			return false;
		}
		if ( nz == 0 ) {
			outNonzero = false;
			return true;
		}
		outNonzero = true;
		static constexpr std::array<uint32_t, 4> kRanges = { 256u, 128u, 86u, 64u };
		const uint32_t range = kRanges[std::min<uint32_t>( fl.multiplier - 1u, 3u )];
		const uint32_t rBits = vorbisIlog( static_cast<int32_t>( range ) - 1 );
		std::array<int32_t, 65> yRaw{};
		std::array<int32_t, 65> yFinal{};
		std::array<uint8_t, 65> step2{};
		uint32_t y0 = 0u, y1 = 0u;
		if ( !br.readBits( rBits, y0 ) || !br.readBits( rBits, y1 ) ) {
			return false;
		}
		yRaw[0] = static_cast<int32_t>( y0 );
		yRaw[1] = static_cast<int32_t>( y1 );
		uint32_t off = 2u;
		for ( uint8_t i = 0u; i < fl.partitions; ++i ) {
			const uint8_t cls = fl.partitionClassList[i];
			const uint8_t cdim = fl.classDimensions[cls];
			const uint8_t cbits = fl.classSubclasses[cls];
			const uint32_t csub = ( 1u << cbits ) - 1u;
			uint32_t cval = 0u;
			if ( cbits > 0u ) {
				const int32_t sym = codebooks_[fl.classMasterbooks[cls]].decodeScalar( br );
				if ( sym < 0 ) {
					return false;
				}
				cval = static_cast<uint32_t>( sym );
			}
			for ( uint8_t j = 0u; j < cdim; ++j ) {
				const int16_t book = fl.subclassBooks[cls][cval & csub];
				cval >>= cbits;
				if ( book >= 0 ) {
					const int32_t sym = codebooks_[static_cast<size_t>( book )].decodeScalar( br );
					if ( sym < 0 ) {
						return false;
					}
					yRaw[off] = sym;
				} else {
					yRaw[off] = 0;
				}
				++off;
			}
		}

		// Step 2: amplitude prediction
		step2[0] = 1u;
		step2[1] = 1u;
		yFinal[0] = yRaw[0];
		yFinal[1] = yRaw[1];
		for ( uint32_t i = 2u; i < fl.values; ++i ) {
			const uint8_t lo = fl.lowNeighbor[i];
			const uint8_t hi = fl.highNeighbor[i];
			const int32_t pred = floor1RenderPoint( fl.xList[lo], yFinal[lo], fl.xList[hi], yFinal[hi], fl.xList[i] );
			const int32_t val = yRaw[i];
			const int32_t highRoom = static_cast<int32_t>( range ) - pred;
			const int32_t lowRoom = pred;
			const int32_t room = std::min( highRoom, lowRoom ) * 2;
			if ( val != 0 ) {
				step2[lo] = 1u;
				step2[hi] = 1u;
				step2[i] = 1u;
				if ( val >= room ) {
					yFinal[i] = ( highRoom > lowRoom ) ? ( val - lowRoom + pred ) : ( pred - val + highRoom - 1 );
				} else {
					yFinal[i] = ( ( val & 1 ) != 0 ) ? ( pred - ( ( val + 1 ) >> 1 ) ) : ( pred + ( val >> 1 ) );
				}
			} else {
				step2[i] = 0u;
				yFinal[i] = pred;
			}
		}

		// Step 3: piecewise-linear synthesis
		int32_t hx = 0;
		int32_t lx = 0;
		int32_t ly = yFinal[0] * static_cast<int32_t>( fl.multiplier );
		for ( uint32_t i = 1u; i < fl.values; ++i ) {
			const uint8_t idx = fl.sortedOrder[i];
			if ( step2[idx] != 0u ) {
				hx = fl.xList[idx];
				const int32_t hy = yFinal[idx] * static_cast<int32_t>( fl.multiplier );
				floor1RenderLine( lx, ly, hx, hy, outFloor, static_cast<int32_t>( halfN ) );
				lx = hx;
				ly = hy;
			}
		}
		if ( hx < static_cast<int32_t>( halfN ) ) {
			const float tailVal = kVorbisFloor1InverseDbTable[static_cast<size_t>( std::clamp( ly, 0, 255 ) )];
			for ( int32_t x = hx; x < static_cast<int32_t>( halfN ); ++x ) {
				outFloor[x] = tailVal;
			}
		}
		return true;
	}

	[[nodiscard]] bool decodeResidue( VorbisBitReader& br, const VorbisResidue& res, uint32_t halfN,
									  const uint32_t* subChannels, uint32_t chCount ) noexcept {
		if ( chCount == 0u ) {
			return true;
		}
		const uint32_t limit = ( res.type == 2u ) ? ( halfN * chCount ) : halfN;
		const uint32_t actualBegin = std::min( res.begin, limit );
		const uint32_t actualEnd = std::min( res.end, limit );
		if ( actualEnd <= actualBegin ) {
			return true;
		}
		const uint32_t classwordsPerCodeword = std::max( 1u, codebooks_[res.classbook].dimensions );
		const uint32_t nToRead = actualEnd - actualBegin;
		const uint32_t partsToRead = nToRead / res.partitionSize;
		if ( partsToRead == 0u ) {
			return true;
		}
		const uint32_t effChannels = ( res.type == 2u ) ? 1u : chCount;
		const size_t classStride = partsToRead + classwordsPerCodeword;
		if ( size_t( effChannels ) * classStride > residueClassBuf_.size() ) {
			return false;
		}

		for ( uint32_t pass = 0u; pass < 8u; ++pass ) {
			uint32_t pCount = 0u;
			while ( pCount < partsToRead ) {
				if ( pass == 0u ) {
					for ( uint32_t j = 0u; j < effChannels; ++j ) {
						if ( res.type != 2u && doNotDecode_[j] != 0u ) {
							continue;
						}
						int32_t temp = codebooks_[res.classbook].decodeScalar( br );
						if ( temp < 0 ) {
							return true; // End-of-packet truncation in Vorbis residue is valid (zero-padded)
						}
						for ( int32_t k = static_cast<int32_t>( classwordsPerCodeword ) - 1; k >= 0; --k ) {
							residueClassBuf_[size_t( j ) * classStride + pCount + static_cast<size_t>( k )] =
								temp % res.classifications;
							temp /= res.classifications;
						}
					}
				}
				for ( uint32_t k = 0u; k < classwordsPerCodeword && pCount < partsToRead; ++k, ++pCount ) {
					for ( uint32_t j = 0u; j < effChannels; ++j ) {
						if ( res.type != 2u && doNotDecode_[j] != 0u ) {
							continue;
						}
						const int32_t vqClass = residueClassBuf_[size_t( j ) * classStride + pCount];
						const int16_t vqBook = res.books[static_cast<size_t>( vqClass )][pass];
						if ( vqBook < 0 ) {
							continue;
						}
						const VorbisCodebook& cb = codebooks_[static_cast<size_t>( vqBook )];
						if ( cb.lookupType == 0u || cb.dimensions == 0u ) {
							return false;
						}
						const uint32_t offset = actualBegin + pCount * res.partitionSize;
						if ( res.type == 0u ) {
							const uint32_t step = res.partitionSize / cb.dimensions;
							float* dst = spectrumScratch_.data() + size_t( subChannels[j] ) * ( blockSize1_ / 2u );
							for ( uint32_t s = 0u; s < step; ++s ) {
								const int32_t sym = cb.decodeScalar( br );
								if ( sym < 0 ) {
									return true;
								}
								const float* vq = cb.vqValues.data() + size_t( sym ) * cb.dimensions;
								for ( uint32_t d = 0u; d < cb.dimensions; ++d ) {
									const uint32_t idx = offset + s + d * step;
									if ( idx < halfN ) {
										dst[idx] += vq[d];
									}
								}
							}
						} else if ( res.type == 1u ) {
							float* dst = spectrumScratch_.data() + size_t( subChannels[j] ) * ( blockSize1_ / 2u );
							uint32_t i = 0u;
							while ( i < res.partitionSize ) {
								const int32_t sym = cb.decodeScalar( br );
								if ( sym < 0 ) {
									return true;
								}
								const float* vq = cb.vqValues.data() + size_t( sym ) * cb.dimensions;
								for ( uint32_t d = 0u; d < cb.dimensions && i < res.partitionSize; ++d, ++i ) {
									if ( offset + i < halfN ) {
										dst[offset + i] += vq[d];
									}
								}
							}
						} else {
							// Residue 2: interleaved across all channels in submap
							uint32_t i = 0u;
							while ( i < res.partitionSize ) {
								const int32_t sym = cb.decodeScalar( br );
								if ( sym < 0 ) {
									return true;
								}
								const float* vq = cb.vqValues.data() + size_t( sym ) * cb.dimensions;
								for ( uint32_t d = 0u; d < cb.dimensions && i < res.partitionSize; ++d, ++i ) {
									const uint32_t interIdx = offset + i;
									const uint32_t chSlot = interIdx % chCount;
									const uint32_t freqIdx = interIdx / chCount;
									if ( freqIdx < halfN ) {
										spectrumScratch_[size_t( subChannels[chSlot] ) * ( blockSize1_ / 2u ) +
														 freqIdx] += vq[d];
									}
								}
							}
						}
					}
				}
			}
		}
		return true;
	}

	void parseCommentTags( std::span<const uint8_t> pkt ) {
		if ( pkt.size() < 11u || pkt[0] != 3u || std::memcmp( pkt.data() + 1u, "vorbis", 6u ) != 0 ) {
			return;
		}
		size_t cur = 7u;
		const uint32_t vendorLen = rdU32LE( pkt.data() + cur );
		cur += 4u;
		if ( vendorLen > pkt.size() - cur || pkt.size() - ( cur + vendorLen ) < 4u ) {
			return;
		}
		cur += vendorLen;
		const uint32_t nComments = rdU32LE( pkt.data() + cur );
		cur += 4u;
		uint64_t loopStart = 0ull;
		uint64_t loopLen = 0ull;
		bool hasLoopStart = false;
		bool hasLoopLen = false;
		for ( uint32_t i = 0u; i < nComments && cur + 4u <= pkt.size(); ++i ) {
			const uint32_t len = rdU32LE( pkt.data() + cur );
			cur += 4u;
			if ( len > pkt.size() - cur ) {
				break;
			}
			const std::string_view tag( reinterpret_cast<const char*>( pkt.data() + cur ), len );
			cur += len;
			const size_t eq = tag.find( '=' );
			if ( eq == std::string_view::npos ) {
				continue;
			}
			const std::string key = lowerAscii( tag.substr( 0u, eq ) );
			const std::string_view val = tag.substr( eq + 1u );
			uint64_t parsed = 0ull;
			bool okNum = !val.empty();
			for ( char c : val ) {
				if ( c < '0' || c > '9' ) {
					okNum = false;
					break;
				}
				parsed = parsed * 10ull + static_cast<uint64_t>( c - '0' );
			}
			if ( !okNum ) {
				continue;
			}
			if ( key == "loopstart" ) {
				loopStart = parsed;
				hasLoopStart = true;
			} else if ( key == "looplength" ) {
				loopLen = parsed;
				hasLoopLen = true;
			}
		}
		if ( hasLoopStart && hasLoopLen && loopLen > 0ull ) {
			AudioLoopPoint lp{};
			lp.startFrame = loopStart;
			lp.endFrame = loopStart + loopLen - 1ull; // inclusive frame index (matches WAV smpl dwEnd)
			info_.loopPoints.push_back( lp );
		}
	}

	void scanTotalGranuleFrames() noexcept {
		size_t cur = audioStartPageOffset_;
		int64_t lastGran = -1;
		while ( cur + 27u <= src_.size() ) {
			const uint8_t* p = src_.data() + cur;
			if ( std::memcmp( p, "OggS", 4u ) != 0 ) {
				break;
			}
			const uint8_t nSeg = p[26];
			if ( cur + 27u + nSeg > src_.size() ) {
				break;
			}
			size_t body = 0u;
			for ( uint32_t i = 0u; i < nSeg; ++i ) {
				body += p[27u + i];
			}
			if ( cur + 27u + nSeg + body > src_.size() ) {
				break;
			}
			if ( rdU32LE( p + 14u ) == serialNo_ ) {
				const int64_t g = static_cast<int64_t>( rdU64LE( p + 6u ) );
				if ( g >= 0 ) {
					lastGran = g;
				}
			}
			cur += 27u + nSeg + body;
		}
		if ( lastGran > 0 ) {
			info_.totalFrames = static_cast<uint64_t>( lastGran );
		}
	}

public:
	[[nodiscard]] AudioCodecResult<DecodedAudioInfo> open( std::span<const uint8_t> bytes,
														   const AudioCodecsConfig& cfg ) {
		constexpr AudioContainerFormat kFmt = AudioContainerFormat::OggVorbis;
		src_ = bytes;
		verifyCrc_ = cfg.verifyFlacCrc;
		info_ = DecodedAudioInfo{};
		info_.format = kFmt;
		serialNo_ = 0u;
		pageCursor_ = 0u;
		segCursor_ = 0u;
		hasCurPage_ = false;
		reachedEos_ = false;
		hasPrevBlock_ = false;
		totalEmittedFrames_ = 0ull;
		packetScratch_.assign( 65536u, 0u );

		// Packet 0: Identification Header
		bool eos0 = false;
		auto p0 = readNextPacket( true, eos0 );
		if ( !p0 ) {
			return audioCodecErr<DecodedAudioInfo>( std::move( p0 ).error() );
		}
		if ( !p0.value() || curPacketLen_ < 30u || packetScratch_[0] != 1u ||
			 std::memcmp( packetScratch_.data() + 1u, "vorbis", 6u ) != 0 ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::CorruptHeader, kFmt, 0u,
													"invalid Vorbis identification header packet" );
		}
		const uint32_t vorbisVersion = rdU32LE( packetScratch_.data() + 7u );
		const uint8_t channels = packetScratch_[11u];
		const uint32_t sampleRate = rdU32LE( packetScratch_.data() + 12u );
		const uint8_t bsByte = packetScratch_[28u];
		const uint8_t framing = packetScratch_[29u];
		const uint32_t bs0Exp = bsByte & 0x0Fu;
		const uint32_t bs1Exp = ( bsByte >> 4u ) & 0x0Fu;
		if ( vorbisVersion != 0u || channels == 0u || channels > cfg.maxChannels || sampleRate == 0u ||
			 bs0Exp < 6u || bs0Exp > 13u || bs1Exp < bs0Exp || bs1Exp > 13u || ( framing & 1u ) == 0u ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::CorruptHeader, kFmt, 7u,
													"invalid Vorbis stream parameters" );
		}
		blockSize0_ = 1u << bs0Exp;
		blockSize1_ = 1u << bs1Exp;
		info_.channels = channels;
		info_.sampleRateHz = sampleRate;
		info_.bitsPerSample = 32u;
		info_.channelLayout = inferDefaultChannelLayout( channels );

		// Packet 1: Comment Header
		bool eos1 = false;
		auto p1 = readNextPacket( true, eos1 );
		if ( !p1 || !p1.value() ) {
			return audioCodecErr<DecodedAudioInfo>(
				!p1 ? std::move( p1 ).error()
					: AudioCodecError{ AudioCodecErrorCode::TruncatedData, kFmt, pageCursor_,
									   "missing Vorbis comment header" } );
		}
		parseCommentTags( std::span<const uint8_t>( packetScratch_.data(), curPacketLen_ ) );

		// Packet 2: Setup Header
		bool eos2 = false;
		auto p2 = readNextPacket( true, eos2 );
		if ( !p2 || !p2.value() ) {
			return audioCodecErr<DecodedAudioInfo>(
				!p2 ? std::move( p2 ).error()
					: AudioCodecError{ AudioCodecErrorCode::TruncatedData, kFmt, pageCursor_,
									   "missing Vorbis setup header" } );
		}
		if ( !parseSetupPacket( std::span<const uint8_t>( packetScratch_.data(), curPacketLen_ ) ) ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::CorruptHeader, kFmt, pageCursor_,
													"failed to parse Vorbis setup header" );
		}

		// Audio packets begin on the next page (or next segment after setup packet).
		audioStartPageOffset_ = pageCursor_;
		if ( hasCurPage_ && segCursor_ < curPage_.numSegments ) {
			// Rare muxers share page between setup and audio; keep current cursor on open & remember pageStart
			audioStartPageOffset_ = curPage_.pageStart;
			audioStartSegIdx_ = segCursor_;
			audioStartSegPayload_ = segPayloadCursor_;
			audioStartsMidPage_ = true;
		} else {
			audioStartsMidPage_ = false;
			audioStartSegIdx_ = 0u;
			audioStartSegPayload_ = 0u;
		}
		scanTotalGranuleFrames();
		if ( cfg.maxDecodedFrames > 0u && info_.totalFrames > cfg.maxDecodedFrames ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::LimitExceeded, kFmt, 0u,
													"Ogg/Vorbis frame count exceeds max_decoded_frames" );
		}

		// Precompute IMDCT plans + slope windows + allocate ALL steady-state scratch buffers ONCE!
		imdct0_.init( blockSize0_ );
		imdct1_.init( blockSize1_ );
		const uint32_t halfMax = blockSize1_ / 2u;
		size_t maxClassDim = 1u;
		for ( const auto& res : residues_ ) {
			if ( res.classbook < codebooks_.size() ) {
				maxClassDim = std::max<size_t>( maxClassDim, codebooks_[res.classbook].dimensions );
			}
		}
		spectrumScratch_.assign( size_t( channels ) * halfMax, 0.0f );
		floorScratch_.assign( size_t( channels ) * halfMax, 0.0f );
		nonzeroFlags_.assign( channels, 0u );
		doNotDecode_.assign( channels, 0u );
		residueClassBuf_.assign( size_t( channels ) * ( size_t( halfMax ) * channels + maxClassDim + 64u ), 0 );
		imdctOutScratch_.assign( blockSize1_, 0.0f );
		imdctWorkRe_.assign( blockSize1_ / 4u, 0.0f );
		imdctWorkIm_.assign( blockSize1_ / 4u, 0.0f );
		imdctCScratch_.assign( halfMax, 0.0f );
		overlapBuffer_.assign( size_t( channels ) * halfMax, 0.0f );
		if ( packetScratch_.size() < 65536u ) {
			packetScratch_.assign( 65536u, 0u );
		}
		return audioCodecOk<DecodedAudioInfo>( info_ );
	}

	uint8_t audioStartSegIdx_ = 0u;
	size_t audioStartSegPayload_ = 0u;
	bool audioStartsMidPage_ = false;

	[[nodiscard]] uint32_t maxBlockSize() const noexcept { return blockSize1_; }
	[[nodiscard]] bool atEnd() const noexcept { return reachedEos_; }

	void reset() noexcept {
		pageCursor_ = audioStartPageOffset_;
		hasCurPage_ = false;
		segCursor_ = 0u;
		segPayloadCursor_ = 0u;
		reachedEos_ = false;
		hasPrevBlock_ = false;
		prevBlockFlag_ = 0u;
		totalEmittedFrames_ = 0ull;
		std::fill( overlapBuffer_.begin(), overlapBuffer_.end(), 0.0f );
		if ( audioStartsMidPage_ ) {
			auto r = loadNextOggPage();
			if ( r && r.value() ) {
				segCursor_ = audioStartSegIdx_;
				segPayloadCursor_ = audioStartSegPayload_;
			}
		}
	}

	// Strictly ZERO heap allocations! Decodes one Vorbis audio packet into interleaved FP32 frames.
	// Note: the very first audio packet primes the overlap buffer and returns 0 frames (not EOF!).
	[[nodiscard]] AudioCodecResult<uint32_t> decodeNextPacketInto( float* outInterleaved,
																   uint32_t outCapFrames ) noexcept {
		constexpr AudioContainerFormat kFmt = AudioContainerFormat::OggVorbis;
		while ( !reachedEos_ ) {
			bool isEosPage = false;
			auto pr = readNextPacket( false, isEosPage );
			if ( !pr ) {
				return audioCodecErr<uint32_t>( std::move( pr ).error() );
			}
			if ( !pr.value() ) {
				reachedEos_ = true;
				return audioCodecOk<uint32_t>( 0u );
			}
			if ( curPacketLen_ == 0u ) {
				continue;
			}
			VorbisBitReader br( std::span<const uint8_t>( packetScratch_.data(), curPacketLen_ ) );
			if ( br.readBit() != 0 ) {
				continue; // Skip any non-audio packet cleanly
			}
			const uint32_t modeBits = vorbisIlog( static_cast<int32_t>( modes_.size() ) - 1 );
			uint32_t modeIdx = 0u;
			if ( !br.readBits( modeBits, modeIdx ) || modeIdx >= modes_.size() ) {
				return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptFrame, kFmt, pageCursor_,
												"invalid Vorbis packet mode index" );
			}
			const VorbisMode& mode = modes_[modeIdx];
			const uint32_t n = ( mode.blockFlag != 0u ) ? blockSize1_ : blockSize0_;
			const uint32_t halfN = n / 2u;
			uint32_t prevWinFlag = 0u;
			uint32_t nextWinFlag = 0u;
			if ( mode.blockFlag != 0u ) {
				if ( !br.readBits( 1u, prevWinFlag ) || !br.readBits( 1u, nextWinFlag ) ) {
					return audioCodecErr<uint32_t>( AudioCodecErrorCode::TruncatedData, kFmt, pageCursor_,
													"truncated Vorbis long-window flags" );
				}
			}

			const VorbisMapping& mp = mappings_[mode.mapping];
			const uint32_t chCount = info_.channels;
			const uint32_t specStride = blockSize1_ / 2u;

			// 1. Decode Floor 1 curves for every channel
			for ( uint32_t ch = 0u; ch < chCount; ++ch ) {
				const uint8_t sm = mp.channelMux[ch];
				const VorbisFloor1& fl = floors_[mp.submapFloor[sm]];
				bool nz = false;
				if ( !decodeFloor1( br, fl, halfN, floorScratch_.data() + size_t( ch ) * specStride, nz ) ) {
					return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptFrame, kFmt, pageCursor_,
													"Vorbis Floor 1 decode failed" );
				}
				nonzeroFlags_[ch] = nz ? 1u : 0u;
				std::memset( spectrumScratch_.data() + size_t( ch ) * specStride, 0,
							 size_t( halfN ) * sizeof( float ) );
			}

			// 2. Propagate nonzero across polar coupled pairs
			for ( uint8_t j = 0u; j < mp.couplingSteps; ++j ) {
				if ( nonzeroFlags_[mp.couplingMag[j]] != 0u || nonzeroFlags_[mp.couplingAng[j]] != 0u ) {
					nonzeroFlags_[mp.couplingMag[j]] = 1u;
					nonzeroFlags_[mp.couplingAng[j]] = 1u;
				}
			}

			// 3. Decode Residue per submap
			std::array<uint32_t, 64> subChList{};
			for ( uint8_t sm = 0u; sm < mp.submaps; ++sm ) {
				uint32_t subN = 0u;
				for ( uint32_t ch = 0u; ch < chCount; ++ch ) {
					if ( mp.channelMux[ch] == sm ) {
						doNotDecode_[subN] = ( nonzeroFlags_[ch] == 0u ) ? 1u : 0u;
						subChList[subN++] = ch;
					}
				}
				if ( subN > 0u ) {
					bool anyActive = false;
					for ( uint32_t k = 0u; k < subN; ++k ) {
						if ( doNotDecode_[k] == 0u ) {
							anyActive = true;
							break;
						}
					}
					if ( anyActive && !decodeResidue( br, residues_[mp.submapResidue[sm]], halfN,
													  subChList.data(), subN ) ) {
						return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptFrame, kFmt, pageCursor_,
														"Vorbis residue decode failed" );
					}
				}
			}

			// 4. Inverse Polar Channel Coupling (reverse order!)
			for ( int32_t j = static_cast<int32_t>( mp.couplingSteps ) - 1; j >= 0; --j ) {
				float* mag = spectrumScratch_.data() + size_t( mp.couplingMag[static_cast<size_t>( j )] ) * specStride;
				float* ang = spectrumScratch_.data() + size_t( mp.couplingAng[static_cast<size_t>( j )] ) * specStride;
				for ( uint32_t i = 0u; i < halfN; ++i ) {
					const float m = mag[i];
					const float a = ang[i];
					if ( m > 0.0f ) {
						if ( a > 0.0f ) {
							mag[i] = m;
							ang[i] = m - a;
						} else {
							ang[i] = m;
							mag[i] = m + a;
						}
					} else {
						if ( a > 0.0f ) {
							mag[i] = m;
							ang[i] = m + a;
						} else {
							ang[i] = m;
							mag[i] = m - a;
						}
					}
				}
			}

			// 5. Floor dot-product + IMDCT + Vorbis slope window + overlap-add across ALL channels!
			const uint32_t leftWinN = ( mode.blockFlag != 0u && prevWinFlag == 0u ) ? blockSize0_ : n;
			const uint32_t rightWinN = ( mode.blockFlag != 0u && nextWinFlag == 0u ) ? blockSize0_ : n;
			const uint32_t leftStart = ( n - leftWinN ) / 4u;
			const uint32_t leftEnd = leftStart + leftWinN / 2u;
			const uint32_t rightStart = ( 3u * n - rightWinN ) / 4u;
			const uint32_t rightEnd = rightStart + rightWinN / 2u;
			const auto& leftSlope = ( leftWinN == blockSize0_ ) ? imdct0_.slopeWindow : imdct1_.slopeWindow;
			const auto& rightSlope = ( rightWinN == blockSize0_ ) ? imdct0_.slopeWindow : imdct1_.slopeWindow;
			const auto& plan = ( mode.blockFlag != 0u ) ? imdct1_ : imdct0_;

			uint32_t outFrames = 0u;
			int32_t curOffset = 0;
			if ( hasPrevBlock_ ) {
				const uint32_t prevN = ( prevBlockFlag_ != 0u ) ? blockSize1_ : blockSize0_;
				if ( prevN == n ) {
					outFrames = n / 2u;
					curOffset = 0;
				} else if ( prevN < n ) {
					// Short -> Long (Vorbis I §4.3.7): emit (prevN + n) / 4 frames; current starts at +(n - prevN)/4
					outFrames = ( prevN + n ) / 4u;
					curOffset = static_cast<int32_t>( ( n - prevN ) / 4u );
				} else {
					// Long -> Short (Vorbis I §4.3.7): emit (prevN + n) / 4 frames; previous flat tail precedes overlap
					outFrames = ( prevN + n ) / 4u;
					curOffset = -static_cast<int32_t>( ( prevN - n ) / 4u );
				}
				if ( outFrames > outCapFrames ) {
					return audioCodecErr<uint32_t>( AudioCodecErrorCode::CorruptFrame, kFmt, pageCursor_,
													"Vorbis decoded block exceeds staging capacity" );
				}
			}

			for ( uint32_t ch = 0u; ch < chCount; ++ch ) {
				float* spec = spectrumScratch_.data() + size_t( ch ) * specStride;
				const float* flr = floorScratch_.data() + size_t( ch ) * specStride;
				if ( nonzeroFlags_[ch] != 0u ) {
					for ( uint32_t i = 0u; i < halfN; ++i ) {
						spec[i] *= flr[i];
					}
					plan.execute( spec, imdctOutScratch_.data(), imdctWorkRe_.data(), imdctWorkIm_.data(),
								  imdctCScratch_.data() );
				} else {
					std::memset( imdctOutScratch_.data(), 0, size_t( n ) * sizeof( float ) );
				}

				// Apply Vorbis window
				for ( uint32_t i = 0u; i < leftStart; ++i ) {
					imdctOutScratch_[i] = 0.0f;
				}
				for ( uint32_t i = leftStart; i < leftEnd; ++i ) {
					imdctOutScratch_[i] *= leftSlope[i - leftStart];
				}
				for ( uint32_t i = rightStart; i < rightEnd; ++i ) {
					imdctOutScratch_[i] *= rightSlope[rightEnd - 1u - i];
				}
				for ( uint32_t i = rightEnd; i < n; ++i ) {
					imdctOutScratch_[i] = 0.0f;
				}

				float* ov = overlapBuffer_.data() + size_t( ch ) * specStride;
				if ( hasPrevBlock_ && outInterleaved ) {
					const uint32_t prevHalf = ( ( prevBlockFlag_ != 0u ) ? blockSize1_ : blockSize0_ ) / 2u;
					for ( uint32_t i = 0u; i < outFrames; ++i ) {
						const float prevS = ( i < prevHalf ) ? ov[i] : 0.0f;
						const int32_t curIdx = static_cast<int32_t>( i ) + curOffset;
						const float curS =
							( curIdx >= 0 && curIdx < static_cast<int32_t>( halfN ) )
								? imdctOutScratch_[static_cast<size_t>( curIdx )]
								: 0.0f;
						outInterleaved[size_t( i ) * chCount + ch] = prevS + curS;
					}
				}
				// Save right half for next block's overlap-add
				std::memcpy( ov, imdctOutScratch_.data() + halfN, size_t( halfN ) * sizeof( float ) );
			}

			hasPrevBlock_ = true;
			prevBlockFlag_ = mode.blockFlag;

			if ( outFrames > 0u ) {
				// Trim final EOS page cleanly to exact `granulePos` if present!
				if ( isEosPage && lastPacketGranule_ >= 0 ) {
					const uint64_t targetTotal = static_cast<uint64_t>( lastPacketGranule_ );
					if ( totalEmittedFrames_ >= targetTotal ) {
						reachedEos_ = true;
						return audioCodecOk<uint32_t>( 0u );
					}
					const uint64_t rem = targetTotal - totalEmittedFrames_;
					if ( outFrames > rem ) {
						outFrames = static_cast<uint32_t>( rem );
					}
					reachedEos_ = true;
				}
				totalEmittedFrames_ += outFrames;
				return audioCodecOk<uint32_t>( outFrames );
			}
		}
		return audioCodecOk<uint32_t>( 0u );
	}

	// Zero-allocation exact sample-accurate seek on Ogg/Vorbis stream.
	[[nodiscard]] bool seekFrame( uint64_t targetFrame, float* frameScratch, uint32_t scratchCapFrames,
								  uint32_t& outSkipInFrame, uint32_t& outFrameLen ) noexcept {
		reset();
		outSkipInFrame = 0u;
		outFrameLen = 0u;
		if ( targetFrame == 0ull ) {
			return true;
		}
		uint64_t pos = 0ull;
		while ( !atEnd() ) {
			auto r = decodeNextPacketInto( frameScratch, scratchCapFrames );
			if ( !r || r.value() == 0u ) {
				return targetFrame == pos;
			}
			const uint32_t n = r.value();
			if ( targetFrame < pos + n ) {
				outSkipInFrame = static_cast<uint32_t>( targetFrame - pos );
				outFrameLen = n;
				return true;
			}
			pos += n;
		}
		return targetFrame == pos;
	}
};

[[nodiscard]] inline AudioCodecResult<DecodedAudioBuffer>
decodeOggVorbisBytes( std::span<const uint8_t> bytes, const AudioCodecsConfig& cfg ) {
	OggVorbisStreamParser parser{};
	auto infoRes = parser.open( bytes, cfg );
	if ( !infoRes ) {
		return audioCodecErr<DecodedAudioBuffer>( std::move( infoRes ).error() );
	}
	DecodedAudioBuffer out{};
	out.info = std::move( infoRes ).value();
	const uint32_t maxBlock = std::max<uint32_t>( 64u, parser.maxBlockSize() );
	const uint32_t ch = out.info.channels;
	std::vector<float> blkF32( size_t( maxBlock ) * ch, 0.0f );
	if ( out.info.totalFrames > 0u ) {
		out.interleavedPcm.reserve( static_cast<size_t>( out.info.totalFrames ) * ch );
	}
	uint64_t decodedFrames = 0ull;
	while ( !parser.atEnd() ) {
		auto r = parser.decodeNextPacketInto( blkF32.data(), maxBlock );
		if ( !r ) {
			return audioCodecErr<DecodedAudioBuffer>( std::move( r ).error() );
		}
		const uint32_t n = r.value();
		if ( n == 0u ) {
			break;
		}
		decodedFrames += n;
		if ( cfg.maxDecodedFrames > 0u && decodedFrames > cfg.maxDecodedFrames ) {
			return audioCodecErr<DecodedAudioBuffer>( AudioCodecErrorCode::LimitExceeded,
													  AudioContainerFormat::OggVorbis, 0u,
													  "Ogg/Vorbis decoded frames exceed max_decoded_frames" );
		}
		const size_t nSamples = size_t( n ) * ch;
		out.interleavedPcm.insert( out.interleavedPcm.end(), blkF32.begin(),
								   blkF32.begin() + static_cast<ptrdiff_t>( nSamples ) );
	}
	out.info.totalFrames = decodedFrames;
	return audioCodecOk<DecodedAudioBuffer>( std::move( out ) );
}

} // namespace codec_detail

// ============================================================================
// Codec 3: Native Apple CoreAudio / AudioToolbox Hardware-Accelerated Decoder
// (AAC/M4A, MP3, ALAC, Opus, CAF, AIFF -> Streaming FP32 PCM)
// ============================================================================

#if defined( __APPLE__ )

namespace codec_detail {

struct AppleAudioToolboxApi {
	using FnExtOpenURL = decltype( &ExtAudioFileOpenURL );
	using FnExtWrapFileID = decltype( &ExtAudioFileWrapAudioFileID );
	using FnExtCreateWithURL = decltype( &ExtAudioFileCreateWithURL );
	using FnExtGetProperty = decltype( &ExtAudioFileGetProperty );
	using FnExtSetProperty = decltype( &ExtAudioFileSetProperty );
	using FnExtRead = decltype( &ExtAudioFileRead );
	using FnExtWrite = decltype( &ExtAudioFileWrite );
	using FnExtSeek = decltype( &ExtAudioFileSeek );
	using FnExtDispose = decltype( &ExtAudioFileDispose );
	using FnAudioFileOpenWithCallbacks = decltype( &AudioFileOpenWithCallbacks );
	using FnAudioFileClose = decltype( &AudioFileClose );
	using FnCFURLCreateFromFs = decltype( &CFURLCreateFromFileSystemRepresentation );
	using FnCFRelease = decltype( &CFRelease );

	FnExtOpenURL extOpenURL = nullptr;
	FnExtWrapFileID extWrapFileID = nullptr;
	FnExtCreateWithURL extCreateWithURL = nullptr;
	FnExtGetProperty extGetProperty = nullptr;
	FnExtSetProperty extSetProperty = nullptr;
	FnExtRead extRead = nullptr;
	FnExtWrite extWrite = nullptr;
	FnExtSeek extSeek = nullptr;
	FnExtDispose extDispose = nullptr;
	FnAudioFileOpenWithCallbacks audioFileOpenWithCallbacks = nullptr;
	FnAudioFileClose audioFileClose = nullptr;
	FnCFURLCreateFromFs cfUrlCreateFromFs = nullptr;
	FnCFRelease cfRelease = nullptr;

	[[nodiscard]] bool validForDecode() const noexcept {
		return extOpenURL && extWrapFileID && extGetProperty && extSetProperty && extRead && extSeek &&
			   extDispose && audioFileOpenWithCallbacks && audioFileClose && cfUrlCreateFromFs && cfRelease;
	}

	[[nodiscard]] bool validForEncode() const noexcept {
		return validForDecode() && extCreateWithURL && extWrite;
	}

	// Lock-free one-time dynamic framework resolution (works with or without -framework AudioToolbox).
	[[nodiscard]] static const AppleAudioToolboxApi* load() noexcept {
		static std::atomic<const AppleAudioToolboxApi*> gApi{ nullptr };
		if ( const AppleAudioToolboxApi* existing = gApi.load( std::memory_order_acquire ) ) {
			return existing;
		}
		auto* candidate = new ( std::nothrow ) AppleAudioToolboxApi{};
		if ( !candidate ) {
			return nullptr;
		}
		void* atHandle =
			::dlopen( "/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox", RTLD_LAZY | RTLD_LOCAL );
		void* cfHandle =
			::dlopen( "/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation",
					  RTLD_LAZY | RTLD_LOCAL );
		auto resolveSym = []( void* h, const char* name ) noexcept -> void* {
			void* sym = h ? ::dlsym( h, name ) : nullptr;
			if ( !sym ) {
				sym = ::dlsym( RTLD_DEFAULT, name );
			}
			return sym;
		};

		candidate->extOpenURL =
			reinterpret_cast<FnExtOpenURL>( resolveSym( atHandle, "ExtAudioFileOpenURL" ) );
		candidate->extWrapFileID =
			reinterpret_cast<FnExtWrapFileID>( resolveSym( atHandle, "ExtAudioFileWrapAudioFileID" ) );
		candidate->extCreateWithURL =
			reinterpret_cast<FnExtCreateWithURL>( resolveSym( atHandle, "ExtAudioFileCreateWithURL" ) );
		candidate->extGetProperty =
			reinterpret_cast<FnExtGetProperty>( resolveSym( atHandle, "ExtAudioFileGetProperty" ) );
		candidate->extSetProperty =
			reinterpret_cast<FnExtSetProperty>( resolveSym( atHandle, "ExtAudioFileSetProperty" ) );
		candidate->extRead = reinterpret_cast<FnExtRead>( resolveSym( atHandle, "ExtAudioFileRead" ) );
		candidate->extWrite = reinterpret_cast<FnExtWrite>( resolveSym( atHandle, "ExtAudioFileWrite" ) );
		candidate->extSeek = reinterpret_cast<FnExtSeek>( resolveSym( atHandle, "ExtAudioFileSeek" ) );
		candidate->extDispose = reinterpret_cast<FnExtDispose>( resolveSym( atHandle, "ExtAudioFileDispose" ) );
		candidate->audioFileOpenWithCallbacks = reinterpret_cast<FnAudioFileOpenWithCallbacks>(
			resolveSym( atHandle, "AudioFileOpenWithCallbacks" ) );
		candidate->audioFileClose =
			reinterpret_cast<FnAudioFileClose>( resolveSym( atHandle, "AudioFileClose" ) );
		candidate->cfUrlCreateFromFs = reinterpret_cast<FnCFURLCreateFromFs>(
			resolveSym( cfHandle, "CFURLCreateFromFileSystemRepresentation" ) );
		candidate->cfRelease = reinterpret_cast<FnCFRelease>( resolveSym( cfHandle, "CFRelease" ) );

		const AppleAudioToolboxApi* expected = nullptr;
		if ( !gApi.compare_exchange_strong( expected, candidate, std::memory_order_acq_rel,
											std::memory_order_acquire ) ) {
			delete candidate;
			return expected;
		}
		return candidate;
	}
};

[[nodiscard]] inline AudioFileTypeID mapFormatToAppleFileTypeHint( AudioContainerFormat fmt ) noexcept {
	switch ( fmt ) {
		case AudioContainerFormat::AacM4a:
		case AudioContainerFormat::Alac:
			return kAudioFileM4AType;
		case AudioContainerFormat::Mp3:
			return kAudioFileMP3Type;
		case AudioContainerFormat::Caf:
			return kAudioFileCAFType;
		case AudioContainerFormat::Aiff:
			return kAudioFileAIFFType;
		case AudioContainerFormat::WavRiff:
			return kAudioFileWAVEType;
		default:
			return 0u;
	}
}

class AppleExtAudioFileStream {
	struct MemoryCallbacksCtx {
		const uint8_t* data = nullptr;
		size_t size = 0u;
	};

	const AppleAudioToolboxApi* api_ = nullptr;
	ExtAudioFileRef extFile_ = nullptr;
	AudioFileID audioFileId_ = nullptr;
	std::unique_ptr<MemoryCallbacksCtx> memCtx_{};
	DecodedAudioInfo info_{};

	static OSStatus memoryReadProc( void* inClientData, SInt64 inPosition, UInt32 requestCount, void* buffer,
									UInt32* actualCount ) noexcept {
		auto* ctx = static_cast<MemoryCallbacksCtx*>( inClientData );
		if ( !ctx || !buffer || !actualCount || inPosition < 0 ) {
			return kAudioFilePositionError;
		}
		const uint64_t pos = static_cast<uint64_t>( inPosition );
		if ( pos >= ctx->size ) {
			*actualCount = 0u;
			return noErr;
		}
		const size_t avail = ctx->size - static_cast<size_t>( pos );
		const size_t take = std::min<size_t>( avail, requestCount );
		std::memcpy( buffer, ctx->data + pos, take );
		*actualCount = static_cast<UInt32>( take );
		return noErr;
	}

	static SInt64 memoryGetSizeProc( void* inClientData ) noexcept {
		auto* ctx = static_cast<MemoryCallbacksCtx*>( inClientData );
		return ctx ? static_cast<SInt64>( ctx->size ) : 0;
	}

	[[nodiscard]] AudioCodecResult<DecodedAudioInfo> configureClientFormat( AudioContainerFormat fmt,
																			const AudioCodecsConfig& cfg ) {
		AudioStreamBasicDescription fileFmt{};
		UInt32 propSize = sizeof( fileFmt );
		OSStatus st = api_->extGetProperty( extFile_, kExtAudioFileProperty_FileDataFormat, &propSize, &fileFmt );
		if ( st != noErr ) {
			close();
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::PlatformCodecError, fmt, 0u,
													"ExtAudioFileGetProperty(FileDataFormat) failed: OSStatus " +
														std::to_string( st ) );
		}
		const uint32_t channels = std::max<uint32_t>( 1u, fileFmt.mChannelsPerFrame );
		const uint32_t sampleRate =
			( fileFmt.mSampleRate > 0.0 )
				? static_cast<uint32_t>( std::llround( fileFmt.mSampleRate ) )
				: cfg.defaultOutputSampleRateHz;
		if ( channels > cfg.maxChannels ) {
			close();
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::LimitExceeded, fmt, 0u,
													"AudioToolbox file channels exceed max_channels" );
		}

		SInt64 fileFrames = 0;
		propSize = sizeof( fileFrames );
		(void)api_->extGetProperty( extFile_, kExtAudioFileProperty_FileLengthFrames, &propSize, &fileFrames );
		if ( fileFrames < 0 ) {
			fileFrames = 0;
		}
		if ( cfg.maxDecodedFrames > 0u && static_cast<uint64_t>( fileFrames ) > cfg.maxDecodedFrames ) {
			close();
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::LimitExceeded, fmt, 0u,
													"AudioToolbox file frames exceed max_decoded_frames" );
		}

		AudioStreamBasicDescription clientFmt{};
		clientFmt.mSampleRate = static_cast<Float64>( sampleRate );
		clientFmt.mFormatID = kAudioFormatLinearPCM;
		clientFmt.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
		clientFmt.mBitsPerChannel = 32u;
		clientFmt.mChannelsPerFrame = channels;
		clientFmt.mFramesPerPacket = 1u;
		clientFmt.mBytesPerFrame = channels * sizeof( float );
		clientFmt.mBytesPerPacket = clientFmt.mBytesPerFrame;

		st = api_->extSetProperty( extFile_, kExtAudioFileProperty_ClientDataFormat, sizeof( clientFmt ),
								   &clientFmt );
		if ( st != noErr ) {
			close();
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::PlatformCodecError, fmt, 0u,
													"ExtAudioFileSetProperty(ClientDataFormat) failed: OSStatus " +
														std::to_string( st ) );
		}

		info_ = DecodedAudioInfo{};
		info_.format = fmt;
		info_.sampleRateHz = sampleRate;
		info_.channels = channels;
		info_.bitsPerSample = ( fileFmt.mBitsPerChannel > 0u ) ? fileFmt.mBitsPerChannel : 32u;
		info_.totalFrames = static_cast<uint64_t>( fileFrames );
		info_.channelLayout = inferDefaultChannelLayout( channels );
		return audioCodecOk<DecodedAudioInfo>( info_ );
	}

public:
	AppleExtAudioFileStream() = default;
	AppleExtAudioFileStream( const AppleExtAudioFileStream& ) = delete;
	AppleExtAudioFileStream& operator=( const AppleExtAudioFileStream& ) = delete;
	AppleExtAudioFileStream( AppleExtAudioFileStream&& other ) noexcept
		: api_( other.api_ ),
		  extFile_( std::exchange( other.extFile_, nullptr ) ),
		  audioFileId_( std::exchange( other.audioFileId_, nullptr ) ),
		  memCtx_( std::move( other.memCtx_ ) ),
		  info_( std::move( other.info_ ) ) {}
	AppleExtAudioFileStream& operator=( AppleExtAudioFileStream&& other ) noexcept {
		if ( this != &other ) {
			close();
			api_ = other.api_;
			extFile_ = std::exchange( other.extFile_, nullptr );
			audioFileId_ = std::exchange( other.audioFileId_, nullptr );
			memCtx_ = std::move( other.memCtx_ );
			info_ = std::move( other.info_ );
		}
		return *this;
	}
	~AppleExtAudioFileStream() noexcept { close(); }

	void close() noexcept {
		if ( extFile_ && api_ && api_->extDispose ) {
			(void)api_->extDispose( extFile_ );
		}
		extFile_ = nullptr;
		if ( audioFileId_ && api_ && api_->audioFileClose ) {
			(void)api_->audioFileClose( audioFileId_ );
		}
		audioFileId_ = nullptr;
		memCtx_.reset();
	}

	[[nodiscard]] bool isOpen() const noexcept { return extFile_ != nullptr; }
	[[nodiscard]] const DecodedAudioInfo& info() const noexcept { return info_; }

	[[nodiscard]] AudioCodecResult<DecodedAudioInfo> openFile( const std::filesystem::path& filePath,
															   AudioContainerFormat fmt,
															   const AudioCodecsConfig& cfg ) {
		close();
		if ( !cfg.enableAppleAudioToolbox ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::UnsupportedFeature, fmt, 0u,
													"Apple AudioToolbox decoder disabled by config" );
		}
		api_ = AppleAudioToolboxApi::load();
		if ( !api_ || !api_->validForDecode() ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::PlatformCodecError, fmt, 0u,
													"failed to resolve Apple AudioToolbox symbols" );
		}
		const std::string utf8 = filePath.string();
		CFURLRef url = api_->cfUrlCreateFromFs(
			nullptr, reinterpret_cast<const UInt8*>( utf8.data() ), static_cast<CFIndex>( utf8.size() ), false );
		if ( !url ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::IoError, fmt, 0u,
													"CFURLCreateFromFileSystemRepresentation failed" );
		}
		const OSStatus st = api_->extOpenURL( url, &extFile_ );
		api_->cfRelease( url );
		if ( st != noErr || !extFile_ ) {
			extFile_ = nullptr;
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::PlatformCodecError, fmt, 0u,
													"ExtAudioFileOpenURL failed: OSStatus " + std::to_string( st ) );
		}
		return configureClientFormat( fmt, cfg );
	}

	[[nodiscard]] AudioCodecResult<DecodedAudioInfo> openBytes( std::span<const uint8_t> bytes,
																AudioContainerFormat fmt,
																const AudioCodecsConfig& cfg ) {
		close();
		if ( !cfg.enableAppleAudioToolbox ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::UnsupportedFeature, fmt, 0u,
													"Apple AudioToolbox decoder disabled by config" );
		}
		api_ = AppleAudioToolboxApi::load();
		if ( !api_ || !api_->validForDecode() ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::PlatformCodecError, fmt, 0u,
													"failed to resolve Apple AudioToolbox symbols" );
		}
		memCtx_ = std::make_unique<MemoryCallbacksCtx>( MemoryCallbacksCtx{ bytes.data(), bytes.size() } );
		const AudioFileTypeID hint = mapFormatToAppleFileTypeHint( fmt );
		OSStatus st = api_->audioFileOpenWithCallbacks( memCtx_.get(), &memoryReadProc, nullptr,
														&memoryGetSizeProc, nullptr, hint, &audioFileId_ );
		if ( st != noErr && hint != 0u ) {
			st = api_->audioFileOpenWithCallbacks( memCtx_.get(), &memoryReadProc, nullptr, &memoryGetSizeProc,
												   nullptr, 0u, &audioFileId_ );
		}
		if ( st != noErr || !audioFileId_ ) {
			close();
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::PlatformCodecError, fmt, 0u,
													"AudioFileOpenWithCallbacks failed: OSStatus " +
														std::to_string( st ) );
		}
		st = api_->extWrapFileID( audioFileId_, false, &extFile_ );
		if ( st != noErr || !extFile_ ) {
			close();
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::PlatformCodecError, fmt, 0u,
													"ExtAudioFileWrapAudioFileID failed: OSStatus " +
														std::to_string( st ) );
		}
		return configureClientFormat( fmt, cfg );
	}

	[[nodiscard]] bool seekFrame( uint64_t targetFrame ) noexcept {
		if ( !extFile_ || !api_ || !api_->extSeek ) {
			return false;
		}
		return api_->extSeek( extFile_, static_cast<SInt64>( targetFrame ) ) == noErr;
	}

	[[nodiscard]] AudioCodecResult<uint32_t> readFramesInto( float* outInterleaved,
															 uint32_t maxFrames ) noexcept {
		if ( !extFile_ || !api_ || !outInterleaved || maxFrames == 0u || info_.channels == 0u ) {
			return audioCodecOk<uint32_t>( 0u );
		}
		AudioBufferList abl{};
		abl.mNumberBuffers = 1u;
		abl.mBuffers[0].mNumberChannels = info_.channels;
		abl.mBuffers[0].mDataByteSize = static_cast<UInt32>( size_t( maxFrames ) * info_.channels * sizeof( float ) );
		abl.mBuffers[0].mData = outInterleaved;

		UInt32 ioFrames = maxFrames;
		const OSStatus st = api_->extRead( extFile_, &ioFrames, &abl );
		if ( st != noErr ) {
			return audioCodecErr<uint32_t>( AudioCodecErrorCode::PlatformCodecError, info_.format, 0u,
											"ExtAudioFileRead failed: OSStatus " + std::to_string( st ) );
		}
		return audioCodecOk<uint32_t>( static_cast<uint32_t>( ioFrames ) );
	}
};

// Native Apple AudioToolbox hardware-accelerated file encoder (CAF/ALAC, M4A/AAC, AIFF/PCM, etc.).
[[nodiscard]] inline AudioCodecResult<engine::fx::Unit>
writeAppleAudioFile( const std::filesystem::path& outPath, AudioFileTypeID fileType, AudioFormatID codecFormat,
					 uint32_t sampleRateHz, uint32_t channels, std::span<const float> interleavedPcm ) {
	const AppleAudioToolboxApi* api = AppleAudioToolboxApi::load();
	if ( !api || !api->validForEncode() ) {
		return audioCodecErr<engine::fx::Unit>( AudioCodecErrorCode::PlatformCodecError,
												AudioContainerFormat::Unknown, 0u,
												"Apple AudioToolbox encode symbols unavailable" );
	}
	if ( sampleRateHz == 0u || channels == 0u || ( interleavedPcm.size() % channels ) != 0u ) {
		return audioCodecErr<engine::fx::Unit>( AudioCodecErrorCode::CorruptHeader, AudioContainerFormat::Unknown,
												0u, "invalid sample rate, channel count, or PCM buffer length" );
	}

	AudioStreamBasicDescription dstFmt{};
	dstFmt.mSampleRate = static_cast<Float64>( sampleRateHz );
	dstFmt.mFormatID = codecFormat;
	dstFmt.mChannelsPerFrame = channels;
	if ( codecFormat == kAudioFormatLinearPCM ) {
		dstFmt.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
		dstFmt.mBitsPerChannel = 16u;
		dstFmt.mFramesPerPacket = 1u;
		dstFmt.mBytesPerFrame = channels * 2u;
		dstFmt.mBytesPerPacket = dstFmt.mBytesPerFrame;
	} else if ( codecFormat == kAudioFormatAppleLossless ) {
		dstFmt.mFormatFlags = kAppleLosslessFormatFlag_16BitSourceData;
	}

	const std::string utf8 = outPath.string();
	CFURLRef url = api->cfUrlCreateFromFs( nullptr, reinterpret_cast<const UInt8*>( utf8.data() ),
										   static_cast<CFIndex>( utf8.size() ), false );
	if ( !url ) {
		return audioCodecErr<engine::fx::Unit>( AudioCodecErrorCode::IoError, AudioContainerFormat::Unknown, 0u,
												"CFURLCreateFromFileSystemRepresentation failed" );
	}
	ExtAudioFileRef outRef = nullptr;
	OSStatus st = api->extCreateWithURL( url, fileType, &dstFmt, nullptr, kAudioFileFlags_EraseFile, &outRef );
	api->cfRelease( url );
	if ( st != noErr || !outRef ) {
		return audioCodecErr<engine::fx::Unit>( AudioCodecErrorCode::PlatformCodecError,
												AudioContainerFormat::Unknown, 0u,
												"ExtAudioFileCreateWithURL failed: OSStatus " +
													std::to_string( st ) );
	}

	AudioStreamBasicDescription clientFmt{};
	clientFmt.mSampleRate = static_cast<Float64>( sampleRateHz );
	clientFmt.mFormatID = kAudioFormatLinearPCM;
	clientFmt.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
	clientFmt.mBitsPerChannel = 32u;
	clientFmt.mChannelsPerFrame = channels;
	clientFmt.mFramesPerPacket = 1u;
	clientFmt.mBytesPerFrame = channels * sizeof( float );
	clientFmt.mBytesPerPacket = clientFmt.mBytesPerFrame;

	st = api->extSetProperty( outRef, kExtAudioFileProperty_ClientDataFormat, sizeof( clientFmt ), &clientFmt );
	if ( st != noErr ) {
		(void)api->extDispose( outRef );
		return audioCodecErr<engine::fx::Unit>( AudioCodecErrorCode::PlatformCodecError,
												AudioContainerFormat::Unknown, 0u,
												"ExtAudioFileSetProperty(ClientDataFormat) failed: OSStatus " +
													std::to_string( st ) );
	}

	const uint32_t totalFrames = static_cast<uint32_t>( interleavedPcm.size() / channels );
	uint32_t cursor = 0u;
	while ( cursor < totalFrames ) {
		const uint32_t chunk = std::min<uint32_t>( 4096u, totalFrames - cursor );
		AudioBufferList abl{};
		abl.mNumberBuffers = 1u;
		abl.mBuffers[0].mNumberChannels = channels;
		abl.mBuffers[0].mDataByteSize = static_cast<UInt32>( size_t( chunk ) * channels * sizeof( float ) );
		abl.mBuffers[0].mData = const_cast<float*>( interleavedPcm.data() + size_t( cursor ) * channels );
		st = api->extWrite( outRef, chunk, &abl );
		if ( st != noErr ) {
			(void)api->extDispose( outRef );
			return audioCodecErr<engine::fx::Unit>( AudioCodecErrorCode::PlatformCodecError,
													AudioContainerFormat::Unknown, 0u,
													"ExtAudioFileWrite failed: OSStatus " + std::to_string( st ) );
		}
		cursor += chunk;
	}
	(void)api->extDispose( outRef );
	return audioCodecOk<engine::fx::Unit>( engine::fx::Unit{} );
}

[[nodiscard]] inline AudioCodecResult<DecodedAudioBuffer>
decodeWithAppleAudioToolbox( AppleExtAudioFileStream& stream, const AudioCodecsConfig& cfg ) {
	DecodedAudioBuffer out{};
	out.info = stream.info();
	const uint32_t ch = out.info.channels;
	const uint32_t chunkFrames = std::max<uint32_t>( 256u, cfg.decodeChunkFrames );
	std::vector<float> scratch( size_t( chunkFrames ) * ch, 0.0f );
	if ( out.info.totalFrames > 0u ) {
		out.interleavedPcm.reserve( static_cast<size_t>( out.info.totalFrames ) * ch );
	}
	uint64_t decodedFrames = 0u;
	while ( true ) {
		auto r = stream.readFramesInto( scratch.data(), chunkFrames );
		if ( !r ) {
			return audioCodecErr<DecodedAudioBuffer>( std::move( r ).error() );
		}
		const uint32_t got = r.value();
		if ( got == 0u ) {
			break;
		}
		decodedFrames += got;
		if ( cfg.maxDecodedFrames > 0u && decodedFrames > cfg.maxDecodedFrames ) {
			return audioCodecErr<DecodedAudioBuffer>( AudioCodecErrorCode::LimitExceeded, out.info.format, 0u,
													  "AudioToolbox decoded frames exceed max_decoded_frames" );
		}
		const size_t nSamples = size_t( got ) * ch;
		out.interleavedPcm.insert( out.interleavedPcm.end(), scratch.begin(),
								   scratch.begin() + static_cast<ptrdiff_t>( nSamples ) );
	}
	out.info.totalFrames = decodedFrames;
	return audioCodecOk<DecodedAudioBuffer>( std::move( out ) );
}

} // namespace codec_detail

#endif // defined( __APPLE__ )

// ============================================================================
// Lockless 128B Cache-Line-Aligned SPSC Interleaved FP32 Frame Ring
// (Pre-allocated once at open; strictly 0 locks & 0 heap allocs on steady state)
// ============================================================================

class alignas( kAudioCodecCacheLine ) WaitFreePcmFrameRing {
	alignas( kAudioCodecCacheLine ) std::atomic<uint64_t> writeFrame_{ 0ull };
	alignas( kAudioCodecCacheLine ) std::atomic<uint64_t> readFrame_{ 0ull };
	std::vector<float> storage_{};
	uint32_t capacityFrames_ = 0u;
	uint32_t mask_ = 0u;
	uint32_t channels_ = 0u;

	[[nodiscard]] static uint32_t nextPow2( uint32_t v ) noexcept {
		uint32_t p = 256u;
		while ( p < v && p < ( 1u << 20u ) ) {
			p <<= 1u;
		}
		return p;
	}

public:
	void init( uint32_t capacityFrames, uint32_t channels ) {
		capacityFrames_ = nextPow2( std::max<uint32_t>( 256u, capacityFrames ) );
		mask_ = capacityFrames_ - 1u;
		channels_ = std::max<uint32_t>( 1u, channels );
		storage_.assign( size_t( capacityFrames_ ) * channels_, 0.0f );
		reset();
	}

	void reset() noexcept {
		writeFrame_.store( 0ull, std::memory_order_release );
		readFrame_.store( 0ull, std::memory_order_release );
	}

	[[nodiscard]] uint32_t capacityFrames() const noexcept { return capacityFrames_; }
	[[nodiscard]] uint32_t channels() const noexcept { return channels_; }

	[[nodiscard]] uint32_t availableFrames() const noexcept {
		const uint64_t r = readFrame_.load( std::memory_order_acquire );
		const uint64_t w = writeFrame_.load( std::memory_order_acquire );
		const uint64_t used = w - r;
		return ( used <= capacityFrames_ ) ? static_cast<uint32_t>( used ) : 0u;
	}

	[[nodiscard]] uint32_t freeFrames() const noexcept {
		const uint64_t w = writeFrame_.load( std::memory_order_relaxed );
		const uint64_t r = readFrame_.load( std::memory_order_acquire );
		const uint64_t used = w - r;
		return ( used < capacityFrames_ ) ? static_cast<uint32_t>( capacityFrames_ - used ) : 0u;
	}

	// Producer-only (I/O / decode thread): 0 locks, 0 heap allocs.
	[[nodiscard]] uint32_t tryPushFrames( const float* srcInterleaved, uint32_t frames ) noexcept {
		if ( !srcInterleaved || frames == 0u || capacityFrames_ == 0u || channels_ == 0u ) {
			return 0u;
		}
		const uint64_t w = writeFrame_.load( std::memory_order_relaxed );
		const uint64_t r = readFrame_.load( std::memory_order_acquire );
		const uint64_t used = w - r;
		if ( used >= capacityFrames_ ) {
			return 0u;
		}
		const uint32_t take = std::min( frames, static_cast<uint32_t>( capacityFrames_ - used ) );
		const uint32_t startSlot = static_cast<uint32_t>( w & mask_ );
		const uint32_t firstPart = std::min( take, capacityFrames_ - startSlot );
		std::memcpy( storage_.data() + size_t( startSlot ) * channels_, srcInterleaved,
					 size_t( firstPart ) * channels_ * sizeof( float ) );
		if ( firstPart < take ) {
			const uint32_t secondPart = take - firstPart;
			std::memcpy( storage_.data(), srcInterleaved + size_t( firstPart ) * channels_,
						 size_t( secondPart ) * channels_ * sizeof( float ) );
		}
		writeFrame_.store( w + take, std::memory_order_release );
		return take;
	}

	// Consumer-only (real-time audio thread): strictly 0 locks, 0 syscalls, 0 heap allocs!
	[[nodiscard]] uint32_t tryPopFrames( float* dstInterleaved, uint32_t frames ) noexcept {
		if ( !dstInterleaved || frames == 0u || capacityFrames_ == 0u || channels_ == 0u ) {
			return 0u;
		}
		const uint64_t r = readFrame_.load( std::memory_order_relaxed );
		const uint64_t w = writeFrame_.load( std::memory_order_acquire );
		const uint64_t avail = w - r;
		if ( avail == 0ull ) {
			return 0u;
		}
		const uint32_t take = std::min( frames, static_cast<uint32_t>( avail ) );
		const uint32_t startSlot = static_cast<uint32_t>( r & mask_ );
		const uint32_t firstPart = std::min( take, capacityFrames_ - startSlot );
		std::memcpy( dstInterleaved, storage_.data() + size_t( startSlot ) * channels_,
					 size_t( firstPart ) * channels_ * sizeof( float ) );
		if ( firstPart < take ) {
			const uint32_t secondPart = take - firstPart;
			std::memcpy( dstInterleaved + size_t( firstPart ) * channels_, storage_.data(),
						 size_t( secondPart ) * channels_ * sizeof( float ) );
		}
		readFrame_.store( r + take, std::memory_order_release );
		return take;
	}
};

// ============================================================================
// Zero-Allocation Streaming Ring Decoder (WAV + FLAC + Apple AudioToolbox)
//
// All decode scratch buffers & the SPSC Float32 ring are allocated ONCE during
// openBytes()/openFile(). Real-time audio-thread reads (`readFramesRt`) execute
// strictly 0 locks, 0 syscalls, and 0 heap allocations!
// ============================================================================

class ZeroAllocAudioStreamDecoder {
	enum class Backend : uint8_t {
		None = 0u,
		Wav = 1u,
		Flac = 2u,
		OggVorbis = 3u,
		AppleAudioToolbox = 4u,
	};

	AudioCodecsConfig cfg_{};
	Backend backend_ = Backend::None;
	DecodedAudioInfo info_{};

	// Owned memory copy if opened from file for WAV/FLAC/OggVorbis, or non-owning view for openBytes.
	std::vector<uint8_t> ownedSourceBytes_{};
	std::span<const uint8_t> sourceView_{};

	codec_detail::WavParsedStream wav_{};
	codec_detail::FlacStreamParser flac_{};
	codec_detail::OggVorbisStreamParser vorbis_{};
	uint32_t flacMaxBlockSize_ = 0u;
	std::vector<int64_t> flacChannelScratch_{};

#if defined( __APPLE__ )
	codec_detail::AppleExtAudioFileStream appleStream_{};
#endif

	// Pre-allocated staging scratch for producer thread (holds decoded frames waiting for ring space).
	std::vector<float> stageScratch_{};
	uint32_t stageCursorFrames_ = 0u;
	uint32_t stageValidFrames_ = 0u;

	uint64_t decodedFrameCursor_ = 0ull;
	bool loopEnabled_ = false;
	uint64_t loopStartFrame_ = 0ull;
	uint64_t loopEndFrame_ = 0ull;
	uint64_t loopWrapCount_ = 0ull;
	bool decodedAnySinceLoop_ = false;

	WaitFreePcmFrameRing ring_{};
	std::atomic<bool> endOfStream_{ false };
	std::atomic<AudioCodecErrorCode> lastDecodeError_{ AudioCodecErrorCode::None };
	std::atomic<uint64_t> framesPushed_{ 0ull };
	std::atomic<uint64_t> framesConsumed_{ 0ull };
	std::atomic<uint64_t> underruns_{ 0ull };

	void allocateStreamingBuffers( uint32_t channels, uint32_t stageFrames, uint32_t flacBlock ) {
		ring_.init( cfg_.ringCapacityFrames, channels );
		const uint32_t effStage = std::max( std::max<uint32_t>( 256u, cfg_.decodeChunkFrames ), stageFrames );
		stageScratch_.assign( size_t( effStage ) * channels, 0.0f );
		stageCursorFrames_ = 0u;
		stageValidFrames_ = 0u;
		decodedFrameCursor_ = 0ull;
		loopEnabled_ = false;
		loopStartFrame_ = 0ull;
		loopEndFrame_ = 0ull;
		loopWrapCount_ = 0ull;
		decodedAnySinceLoop_ = false;
		flacMaxBlockSize_ = flacBlock;
		if ( flacBlock > 0u ) {
			flacChannelScratch_.assign( size_t( flacBlock ) * channels, 0 );
		} else {
			flacChannelScratch_.clear();
		}
		endOfStream_.store( false, std::memory_order_release );
		lastDecodeError_.store( AudioCodecErrorCode::None, std::memory_order_release );
		framesPushed_.store( 0ull, std::memory_order_release );
		framesConsumed_.store( 0ull, std::memory_order_release );
		underruns_.store( 0ull, std::memory_order_release );
	}

	// Producer-only internal backend seek (preserves already-queued frames in ring_ for gapless loop wraps!).
	// Strictly ZERO locks and ZERO heap allocations!
	[[nodiscard]] bool seekBackendOnly( uint64_t targetFrame ) noexcept {
		stageCursorFrames_ = 0u;
		stageValidFrames_ = 0u;
		if ( backend_ == Backend::Wav ) {
			wav_.seekFrame( targetFrame );
			decodedFrameCursor_ = wav_.readFrameCursor;
			return true;
		}
		if ( backend_ == Backend::Flac ) {
			flac_.reset();
			decodedFrameCursor_ = 0ull;
			if ( targetFrame == 0ull ) {
				return true;
			}
			uint64_t pos = 0ull;
			while ( !flac_.atEnd() ) {
				auto fr = flac_.decodeNextFrameInto( flacChannelScratch_.data(), flacMaxBlockSize_,
													 stageScratch_.data() );
				if ( !fr || fr.value() == 0u ) {
					return false;
				}
				const uint32_t n = fr.value();
				if ( targetFrame < pos + n ) {
					stageCursorFrames_ = static_cast<uint32_t>( targetFrame - pos );
					stageValidFrames_ = n;
					decodedFrameCursor_ = targetFrame;
					return true;
				}
				pos += n;
			}
			decodedFrameCursor_ = pos;
			return false;
		}
		if ( backend_ == Backend::OggVorbis ) {
			const uint32_t stageCap =
				( info_.channels > 0u ) ? static_cast<uint32_t>( stageScratch_.size() / info_.channels ) : 0u;
			uint32_t skip = 0u;
			uint32_t len = 0u;
			if ( vorbis_.seekFrame( targetFrame, stageScratch_.data(), stageCap, skip, len ) ) {
				stageCursorFrames_ = skip;
				stageValidFrames_ = len;
				decodedFrameCursor_ = targetFrame;
				return true;
			}
			return false;
		}
		if ( backend_ == Backend::AppleAudioToolbox ) {
#if defined( __APPLE__ )
			if ( appleStream_.seekFrame( targetFrame ) ) {
				decodedFrameCursor_ = targetFrame;
				return true;
			}
#endif
			return false;
		}
		return false;
	}

	[[nodiscard]] AudioCodecResult<DecodedAudioInfo> openBytesInternal( std::span<const uint8_t> bytes,
																		std::string_view hint ) {
		if ( bytes.empty() ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::TruncatedData,
													AudioContainerFormat::Unknown, 0u, "empty audio buffer" );
		}
		if ( cfg_.maxFileBytes > 0u && bytes.size() > cfg_.maxFileBytes ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::LimitExceeded,
													AudioContainerFormat::Unknown, 0u,
													"audio buffer exceeds max_file_bytes" );
		}
		sourceView_ = bytes;
		const AudioContainerFormat fmt = codec_detail::detectAudioFormat( bytes, hint );

		if ( fmt == AudioContainerFormat::WavRiff ) {
			auto r = codec_detail::parseWavHeader( bytes, cfg_ );
			if ( !r ) {
				return audioCodecErr<DecodedAudioInfo>( std::move( r ).error() );
			}
			wav_ = std::move( r ).value();
			info_ = wav_.info;
			backend_ = Backend::Wav;
			allocateStreamingBuffers( info_.channels, cfg_.decodeChunkFrames, 0u );
			return audioCodecOk<DecodedAudioInfo>( info_ );
		}
		if ( fmt == AudioContainerFormat::Flac ) {
			auto r = flac_.open( bytes, cfg_ );
			if ( !r ) {
				return r;
			}
			info_ = std::move( r ).value();
			backend_ = Backend::Flac;
			const uint32_t maxBlk = std::max<uint32_t>( 16u, flac_.streamInfo().maxBlockSize );
			allocateStreamingBuffers( info_.channels, maxBlk, maxBlk );
			return audioCodecOk<DecodedAudioInfo>( info_ );
		}
		if ( fmt == AudioContainerFormat::OggVorbis ) {
			auto r = vorbis_.open( bytes, cfg_ );
			if ( !r ) {
				return r;
			}
			info_ = std::move( r ).value();
			backend_ = Backend::OggVorbis;
			const uint32_t maxBlk = std::max<uint32_t>( 64u, vorbis_.maxBlockSize() );
			allocateStreamingBuffers( info_.channels, maxBlk, 0u );
			return audioCodecOk<DecodedAudioInfo>( info_ );
		}
		if ( fmt == AudioContainerFormat::Opus && bytes.size() >= 4u &&
			 std::memcmp( bytes.data(), "OggS", 4u ) == 0 ) {
			if ( auto v = codec_detail::validateOggContainerFraming( bytes, fmt ); !v ) {
				return audioCodecErr<DecodedAudioInfo>( std::move( v ).error() );
			}
		}
#if defined( __APPLE__ )
		auto r = appleStream_.openBytes( bytes, fmt, cfg_ );
		if ( !r ) {
			return r;
		}
		info_ = std::move( r ).value();
		backend_ = Backend::AppleAudioToolbox;
		allocateStreamingBuffers( info_.channels, cfg_.decodeChunkFrames, 0u );
		return audioCodecOk<DecodedAudioInfo>( info_ );
#else
		return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::UnsupportedFormat, fmt, 0u,
												"unsupported audio container format on this platform" );
#endif
	}

public:
	ZeroAllocAudioStreamDecoder() = default;
	explicit ZeroAllocAudioStreamDecoder( AudioCodecsConfig cfg ) noexcept : cfg_( std::move( cfg ) ) {}

	void setConfig( AudioCodecsConfig cfg ) noexcept {
		close();
		cfg_ = std::move( cfg );
	}

	[[nodiscard]] const DecodedAudioInfo& info() const noexcept { return info_; }
	[[nodiscard]] bool isOpen() const noexcept { return backend_ != Backend::None; }
	[[nodiscard]] bool isEndOfStream() const noexcept { return endOfStream_.load( std::memory_order_acquire ); }
	[[nodiscard]] bool isActive() const noexcept {
		return backend_ != Backend::None && ( !isEndOfStream() || ring_.availableFrames() > 0u );
	}
	[[nodiscard]] uint32_t bufferedFrames() const noexcept { return ring_.availableFrames(); }
	[[nodiscard]] uint64_t currentDecodedFrame() const noexcept { return decodedFrameCursor_; }
	[[nodiscard]] uint64_t loopWrapCount() const noexcept { return loopWrapCount_; }
	[[nodiscard]] AudioCodecErrorCode lastDecodeError() const noexcept {
		return lastDecodeError_.load( std::memory_order_acquire );
	}
	[[nodiscard]] uint64_t totalFramesPushed() const noexcept {
		return framesPushed_.load( std::memory_order_acquire );
	}
	[[nodiscard]] uint64_t totalFramesConsumed() const noexcept {
		return framesConsumed_.load( std::memory_order_acquire );
	}
	[[nodiscard]] uint64_t totalUnderruns() const noexcept { return underruns_.load( std::memory_order_acquire ); }

	void close() noexcept {
		backend_ = Backend::None;
		sourceView_ = {};
		ownedSourceBytes_.clear();
#if defined( __APPLE__ )
		appleStream_.close();
#endif
		ring_.reset();
		stageCursorFrames_ = 0u;
		stageValidFrames_ = 0u;
		decodedFrameCursor_ = 0ull;
		loopEnabled_ = false;
		loopStartFrame_ = 0ull;
		loopEndFrame_ = 0ull;
		loopWrapCount_ = 0ull;
		decodedAnySinceLoop_ = false;
		endOfStream_.store( true, std::memory_order_release );
	}

	// Configures exact sample-frame loop range [loopStartFrame, loopEndFrame).
	// When enabled with loopEndFrame == 0, uses WAV `smpl` loop points if present, else full stream length.
	void setLoopRange( bool enabled, uint64_t loopStartFrame = 0ull, uint64_t loopEndFrame = 0ull ) noexcept {
		loopEnabled_ = enabled;
		if ( !enabled ) {
			loopStartFrame_ = 0ull;
			loopEndFrame_ = 0ull;
			return;
		}
		if ( loopStartFrame == 0ull && loopEndFrame == 0ull && !info_.loopPoints.empty() ) {
			const auto& lp = info_.loopPoints.front();
			const uint64_t smplEndExcl = lp.endFrame + 1ull;
			if ( smplEndExcl > lp.startFrame ) {
				loopStartFrame = lp.startFrame;
				loopEndFrame = ( info_.totalFrames > 0ull ) ? std::min( smplEndExcl, info_.totalFrames )
															: smplEndExcl;
			}
		}
		if ( info_.totalFrames > 0ull ) {
			loopStartFrame = std::min( loopStartFrame, info_.totalFrames );
			if ( loopEndFrame > 0ull ) {
				loopEndFrame = std::min( loopEndFrame, info_.totalFrames );
			}
		}
		loopStartFrame_ = loopStartFrame;
		loopEndFrame_ = ( loopEndFrame > loopStartFrame ) ? loopEndFrame : 0ull;
	}

	// Producer-thread exact seek: clears queued ring frames and repositions decoder to `targetFrame`.
	// Strictly ZERO heap allocations!
	[[nodiscard]] bool seekFrame( uint64_t targetFrame ) noexcept {
		if ( backend_ == Backend::None ) {
			return false;
		}
		ring_.reset();
		decodedAnySinceLoop_ = false;
		const bool ok = seekBackendOnly( targetFrame );
		endOfStream_.store( !ok, std::memory_order_release );
		return ok;
	}

	// Opens a stream from a caller-retained memory buffer (caller keeps `bytes` alive while streaming).
	[[nodiscard]] AudioCodecResult<DecodedAudioInfo> openBytes( std::span<const uint8_t> bytes,
																std::string_view hint = {} ) {
		close();
		return openBytesInternal( bytes, hint );
	}

	// Opens a stream taking ownership of the encoded audio bytes (safe across async worker lifetimes).
	[[nodiscard]] AudioCodecResult<DecodedAudioInfo> openOwnedBytes( std::vector<uint8_t> bytes,
																	 std::string_view hint = {} ) {
		close();
		ownedSourceBytes_ = std::move( bytes );
		return openBytesInternal( ownedSourceBytes_, hint );
	}

	// Opens an audio file on disk for zero-alloc streaming playback.
	[[nodiscard]] AudioCodecResult<DecodedAudioInfo> openFile( const std::filesystem::path& filePath ) {
		close();
		std::error_code ec;
		if ( !std::filesystem::exists( filePath, ec ) || ec ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::FileNotFound,
													AudioContainerFormat::Unknown, 0u,
													"audio file does not exist: " + filePath.string() );
		}
		const uint64_t fsz = std::filesystem::file_size( filePath, ec );
		if ( ec ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::IoError, AudioContainerFormat::Unknown,
													0u, "failed to stat audio file" );
		}
		if ( cfg_.maxFileBytes > 0u && fsz > cfg_.maxFileBytes ) {
			return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::LimitExceeded,
													AudioContainerFormat::Unknown, 0u,
													"audio file exceeds max_file_bytes" );
		}

		// Sniff first 64 bytes for format detection (sufficient for Ogg page 0 codec payload inspection).
		std::array<uint8_t, 64> header{};
		size_t headerRead = 0u;
		{
			std::ifstream ifs( filePath, std::ios::binary );
			if ( !ifs ) {
				return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::IoError,
														AudioContainerFormat::Unknown, 0u,
														"failed to open audio file" );
			}
			ifs.read( reinterpret_cast<char*>( header.data() ), static_cast<std::streamsize>( header.size() ) );
			headerRead = static_cast<size_t>( ifs.gcount() );
		}
		const AudioContainerFormat fmt =
			codec_detail::detectAudioFormat( std::span<const uint8_t>( header.data(), headerRead ),
											 filePath.string() );

		if ( fmt == AudioContainerFormat::WavRiff || fmt == AudioContainerFormat::Flac ||
			 fmt == AudioContainerFormat::OggVorbis ) {
			std::ifstream ifs( filePath, std::ios::binary );
			ownedSourceBytes_.resize( static_cast<size_t>( fsz ) );
			if ( fsz > 0u ) {
				ifs.read( reinterpret_cast<char*>( ownedSourceBytes_.data() ),
						  static_cast<std::streamsize>( fsz ) );
				if ( !ifs ) {
					ownedSourceBytes_.clear();
					return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::IoError, fmt, 0u,
															"failed to read audio file bytes" );
				}
			}
			return openBytesInternal( ownedSourceBytes_, filePath.string() );
		}

#if defined( __APPLE__ )
		auto r = appleStream_.openFile( filePath, fmt, cfg_ );
		if ( !r ) {
			return r;
		}
		info_ = std::move( r ).value();
		backend_ = Backend::AppleAudioToolbox;
		allocateStreamingBuffers( info_.channels, cfg_.decodeChunkFrames, 0u );
		return audioCodecOk<DecodedAudioInfo>( info_ );
#else
		return audioCodecErr<DecodedAudioInfo>( AudioCodecErrorCode::UnsupportedFormat, fmt, 0u,
												"unsupported audio file format on this platform" );
#endif
	}

	// Producer-thread pump: decodes into pre-allocated scratch and pushes wait-free into the SPSC ring
	// with sample-exact loop-range wraparound and clean truncation/EOF handling!
	// Strictly ZERO locks; ZERO heap allocations for WAV/FLAC (and pre-allocated scratch for AudioToolbox).
	[[nodiscard]] uint32_t pumpDecode( uint32_t maxFrames = 0u ) noexcept {
		if ( backend_ == Backend::None || info_.channels == 0u ) {
			return 0u;
		}
		const uint32_t budget = ( maxFrames > 0u ) ? maxFrames : ring_.freeFrames();
		uint32_t totalPushed = 0u;
		const uint64_t effLoopEnd =
			( loopEnabled_ && loopEndFrame_ > loopStartFrame_ ) ? loopEndFrame_ : 0ull;

		auto handleLoopOrEof = [&]() noexcept -> bool {
			if ( loopEnabled_ && decodedAnySinceLoop_ ) {
				decodedAnySinceLoop_ = false;
				if ( seekBackendOnly( loopStartFrame_ ) ) {
					++loopWrapCount_;
					return true;
				}
			}
			endOfStream_.store( true, std::memory_order_release );
			return false;
		};

		while ( totalPushed < budget ) {
			if ( effLoopEnd > 0ull && decodedFrameCursor_ >= effLoopEnd ) {
				if ( !handleLoopOrEof() ) {
					break;
				}
				continue;
			}

			// First drain any leftover frames in stageScratch_.
			if ( stageCursorFrames_ < stageValidFrames_ ) {
				const uint32_t avail = stageValidFrames_ - stageCursorFrames_;
				uint32_t want = std::min( avail, budget - totalPushed );
				if ( effLoopEnd > 0ull ) {
					const uint64_t remLoop = effLoopEnd - decodedFrameCursor_;
					want = static_cast<uint32_t>( std::min<uint64_t>( want, remLoop ) );
				}
				if ( want == 0u ) {
					if ( !handleLoopOrEof() ) {
						break;
					}
					continue;
				}
				const uint32_t pushed = ring_.tryPushFrames(
					stageScratch_.data() + size_t( stageCursorFrames_ ) * info_.channels, want );
				if ( pushed == 0u ) {
					break;
				}
				stageCursorFrames_ += pushed;
				decodedFrameCursor_ += pushed;
				decodedAnySinceLoop_ = true;
				totalPushed += pushed;
				framesPushed_.fetch_add( pushed, std::memory_order_relaxed );
				continue;
			}
			if ( endOfStream_.load( std::memory_order_relaxed ) ) {
				break;
			}
			if ( ring_.freeFrames() == 0u ) {
				break;
			}

			// Refill stageScratch_ from active codec backend.
			stageCursorFrames_ = 0u;
			stageValidFrames_ = 0u;
			const uint32_t stageCap = static_cast<uint32_t>( stageScratch_.size() / info_.channels );
			uint32_t reqChunk = std::min( stageCap, std::max<uint32_t>( 64u, cfg_.decodeChunkFrames ) );
			if ( effLoopEnd > 0ull ) {
				const uint64_t remLoop = effLoopEnd - decodedFrameCursor_;
				reqChunk = static_cast<uint32_t>( std::min<uint64_t>( reqChunk, remLoop ) );
				if ( reqChunk == 0u ) {
					if ( !handleLoopOrEof() ) {
						break;
					}
					continue;
				}
			}

			if ( backend_ == Backend::Wav ) {
				const uint32_t got = wav_.decodeFramesInto( sourceView_, stageScratch_.data(), reqChunk );
				if ( got == 0u ) {
					if ( !handleLoopOrEof() ) {
						break;
					}
					continue;
				}
				stageValidFrames_ = got;
			} else if ( backend_ == Backend::Flac ) {
				if ( flac_.atEnd() ) {
					if ( !handleLoopOrEof() ) {
						break;
					}
					continue;
				}
				auto fr = flac_.decodeNextFrameInto( flacChannelScratch_.data(), flacMaxBlockSize_,
													 stageScratch_.data() );
				if ( !fr ) {
					lastDecodeError_.store( fr.error().code, std::memory_order_release );
					endOfStream_.store( true, std::memory_order_release );
					break;
				}
				if ( fr.value() == 0u ) {
					if ( !handleLoopOrEof() ) {
						break;
					}
					continue;
				}
				stageValidFrames_ = fr.value();
			} else if ( backend_ == Backend::OggVorbis ) {
				if ( vorbis_.atEnd() ) {
					if ( !handleLoopOrEof() ) {
						break;
					}
					continue;
				}
				auto vr = vorbis_.decodeNextPacketInto( stageScratch_.data(), stageCap );
				if ( !vr ) {
					lastDecodeError_.store( vr.error().code, std::memory_order_release );
					endOfStream_.store( true, std::memory_order_release );
					break;
				}
				if ( vr.value() == 0u ) {
					if ( !handleLoopOrEof() ) {
						break;
					}
					continue;
				}
				stageValidFrames_ = vr.value();
			} else if ( backend_ == Backend::AppleAudioToolbox ) {
#if defined( __APPLE__ )
				auto r = appleStream_.readFramesInto( stageScratch_.data(), reqChunk );
				if ( !r ) {
					lastDecodeError_.store( r.error().code, std::memory_order_release );
					endOfStream_.store( true, std::memory_order_release );
					break;
				}
				if ( r.value() == 0u ) {
					if ( !handleLoopOrEof() ) {
						break;
					}
					continue;
				}
				stageValidFrames_ = r.value();
#else
				endOfStream_.store( true, std::memory_order_release );
				break;
#endif
			}
		}
		return totalPushed;
	}

	// Real-time audio-thread callback read: strictly 0 locks, 0 syscalls, 0 heap allocations!
	// Zero-fills any unfilled tail frames.
	[[nodiscard]] uint32_t readFramesRt( float* outInterleaved, uint32_t frames ) noexcept {
		if ( !outInterleaved || frames == 0u || info_.channels == 0u ) {
			return 0u;
		}
		const uint32_t got = ring_.tryPopFrames( outInterleaved, frames );
		if ( got < frames ) {
			std::memset( outInterleaved + size_t( got ) * info_.channels, 0,
						 size_t( frames - got ) * info_.channels * sizeof( float ) );
			if ( !endOfStream_.load( std::memory_order_acquire ) ) {
				underruns_.fetch_add( 1ull, std::memory_order_relaxed );
			}
		}
		framesConsumed_.fetch_add( got, std::memory_order_relaxed );
		return got;
	}
};

// ============================================================================
// Unified Multi-Format AudioCodecDecoder Facade
// ============================================================================

class AudioCodecDecoder {
	AudioCodecsConfig cfg_{};

public:
	AudioCodecDecoder() = default;
	explicit AudioCodecDecoder( AudioCodecsConfig cfg ) noexcept : cfg_( std::move( cfg ) ) {}

	[[nodiscard]] const AudioCodecsConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] static AudioContainerFormat detectFormat( std::span<const uint8_t> bytes,
															std::string_view hint = {} ) noexcept {
		return codec_detail::detectAudioFormat( bytes, hint );
	}

	[[nodiscard]] AudioCodecResult<DecodedAudioBuffer>
	decodeBytes( std::span<const uint8_t> bytes, std::string_view hint = {},
				 std::vector<int32_t>* outFlacBitExactInt32 = nullptr ) const {
		if ( bytes.empty() ) {
			return audioCodecErr<DecodedAudioBuffer>( AudioCodecErrorCode::TruncatedData,
													  AudioContainerFormat::Unknown, 0u,
													  "empty audio byte buffer" );
		}
		if ( cfg_.maxFileBytes > 0u && bytes.size() > cfg_.maxFileBytes ) {
			return audioCodecErr<DecodedAudioBuffer>( AudioCodecErrorCode::LimitExceeded,
													  AudioContainerFormat::Unknown, 0u,
													  "audio buffer exceeds max_file_bytes" );
		}
		const AudioContainerFormat fmt = detectFormat( bytes, hint );
		if ( fmt == AudioContainerFormat::WavRiff ) {
			return codec_detail::decodeWavBytes( bytes, cfg_ );
		}
		if ( fmt == AudioContainerFormat::Flac ) {
			return codec_detail::decodeFlacBytes( bytes, cfg_, outFlacBitExactInt32 );
		}
		if ( fmt == AudioContainerFormat::OggVorbis ) {
			return codec_detail::decodeOggVorbisBytes( bytes, cfg_ );
		}
		if ( fmt == AudioContainerFormat::Opus && bytes.size() >= 4u &&
			 std::memcmp( bytes.data(), "OggS", 4u ) == 0 ) {
			if ( auto v = codec_detail::validateOggContainerFraming( bytes, fmt ); !v ) {
				return audioCodecErr<DecodedAudioBuffer>( std::move( v ).error() );
			}
		}
#if defined( __APPLE__ )
		codec_detail::AppleExtAudioFileStream stream{};
		auto openRes = stream.openBytes( bytes, fmt, cfg_ );
		if ( !openRes ) {
			return audioCodecErr<DecodedAudioBuffer>( std::move( openRes ).error() );
		}
		return codec_detail::decodeWithAppleAudioToolbox( stream, cfg_ );
#else
		return audioCodecErr<DecodedAudioBuffer>( AudioCodecErrorCode::UnsupportedFormat, fmt, 0u,
												  "unsupported audio codec format" );
#endif
	}

	[[nodiscard]] AudioCodecResult<DecodedAudioBuffer>
	decodeFile( const std::filesystem::path& filePath,
				std::vector<int32_t>* outFlacBitExactInt32 = nullptr ) const {
		std::error_code ec;
		if ( !std::filesystem::exists( filePath, ec ) || ec ) {
			return audioCodecErr<DecodedAudioBuffer>( AudioCodecErrorCode::FileNotFound,
													  AudioContainerFormat::Unknown, 0u,
													  "audio file not found: " + filePath.string() );
		}
		const uint64_t fsz = std::filesystem::file_size( filePath, ec );
		if ( ec ) {
			return audioCodecErr<DecodedAudioBuffer>( AudioCodecErrorCode::IoError, AudioContainerFormat::Unknown,
													  0u, "failed to stat audio file" );
		}
		if ( cfg_.maxFileBytes > 0u && fsz > cfg_.maxFileBytes ) {
			return audioCodecErr<DecodedAudioBuffer>( AudioCodecErrorCode::LimitExceeded,
													  AudioContainerFormat::Unknown, 0u,
													  "audio file exceeds max_file_bytes" );
		}

		std::array<uint8_t, 64> header{};
		size_t headerRead = 0u;
		{
			std::ifstream ifs( filePath, std::ios::binary );
			if ( !ifs ) {
				return audioCodecErr<DecodedAudioBuffer>( AudioCodecErrorCode::IoError,
														  AudioContainerFormat::Unknown, 0u,
														  "failed to open audio file" );
			}
			ifs.read( reinterpret_cast<char*>( header.data() ), static_cast<std::streamsize>( header.size() ) );
			headerRead = static_cast<size_t>( ifs.gcount() );
		}
		const AudioContainerFormat fmt =
			detectFormat( std::span<const uint8_t>( header.data(), headerRead ), filePath.string() );

		if ( fmt == AudioContainerFormat::WavRiff || fmt == AudioContainerFormat::Flac ||
			 fmt == AudioContainerFormat::OggVorbis ) {
			std::ifstream ifs( filePath, std::ios::binary );
			std::vector<uint8_t> bytes( static_cast<size_t>( fsz ) );
			if ( fsz > 0u ) {
				ifs.read( reinterpret_cast<char*>( bytes.data() ), static_cast<std::streamsize>( fsz ) );
				if ( !ifs ) {
					return audioCodecErr<DecodedAudioBuffer>( AudioCodecErrorCode::IoError, fmt, 0u,
															  "I/O error reading audio file" );
				}
			}
			return decodeBytes( bytes, filePath.string(), outFlacBitExactInt32 );
		}

#if defined( __APPLE__ )
		codec_detail::AppleExtAudioFileStream stream{};
		auto openRes = stream.openFile( filePath, fmt, cfg_ );
		if ( !openRes ) {
			return audioCodecErr<DecodedAudioBuffer>( std::move( openRes ).error() );
		}
		return codec_detail::decodeWithAppleAudioToolbox( stream, cfg_ );
#else
		return audioCodecErr<DecodedAudioBuffer>( AudioCodecErrorCode::UnsupportedFormat, fmt, 0u,
												  "unsupported audio file format" );
#endif
	}
};

// ============================================================================
// Event- & Effect-Driven Audio Decode & Streaming Control Contracts
// (Coarse ordered EventBus payloads — NEVER 1 event per audio sample — and
//  composable engine::fx effects for fallible decode & stream open!)
// ============================================================================

struct AudioStreamWakeEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint32_t voiceSlot = 0u;
	uint32_t reasonFlags = 0u; // bit 0 = opened, bit 1 = seek, bit 2 = low_watermark, bit 3 = stop
	uint64_t generation = 0ull;
};
static_assert( std::is_trivially_copyable_v<AudioStreamWakeEvent> );

struct AudioStreamReadyEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint32_t voiceSlot = 0u;
	uint32_t sampleRateHz = 0u;
	uint32_t channels = 0u;
	uint32_t bufferedFrames = 0u;
	uint64_t totalFrames = 0ull;
	uint64_t generation = 0ull;
	AudioContainerFormat format = AudioContainerFormat::Unknown;
	AudioChannelLayout channelLayout = AudioChannelLayout::Unknown;
	uint8_t mixBusIndex = 0u;
	uint8_t spatialized = 0u;
	uint8_t looping = 0u;
};
static_assert( std::is_trivially_copyable_v<AudioStreamReadyEvent> );

struct AudioStreamUnderrunEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint32_t voiceSlot = 0u;
	uint32_t newUnderruns = 0u;
	uint64_t totalUnderruns = 0ull;
	uint64_t generation = 0ull;
	uint32_t bufferedFrames = 0u;
	uint32_t reserved = 0u;
};
static_assert( std::is_trivially_copyable_v<AudioStreamUnderrunEvent> );

struct AudioDecodeServices {
	const AudioCodecDecoder* decoder = nullptr;
};

[[nodiscard]] inline auto decodeAudioBytesEffect( std::vector<uint8_t> bytes, std::string hint = {} ) {
	return engine::fx::defer<DecodedAudioBuffer, AudioCodecError, AudioDecodeServices>(
		[bytes = std::move( bytes ),
		 hint = std::move( hint )]( const AudioDecodeServices& svc ) -> AudioCodecResult<DecodedAudioBuffer> {
			if ( !svc.decoder ) {
				return audioCodecErr<DecodedAudioBuffer>( AudioCodecErrorCode::CorruptHeader,
														  AudioContainerFormat::Unknown, 0u,
														  "AudioDecodeServices missing decoder" );
			}
			return svc.decoder->decodeBytes( bytes, hint );
		} );
}

[[nodiscard]] inline auto decodeAudioFileEffect( std::filesystem::path filePath ) {
	return engine::fx::defer<DecodedAudioBuffer, AudioCodecError, AudioDecodeServices>(
		[filePath = std::move( filePath )]( const AudioDecodeServices& svc ) -> AudioCodecResult<DecodedAudioBuffer> {
			if ( !svc.decoder ) {
				return audioCodecErr<DecodedAudioBuffer>( AudioCodecErrorCode::CorruptHeader,
														  AudioContainerFormat::Unknown, 0u,
														  "AudioDecodeServices missing decoder" );
			}
			return svc.decoder->decodeFile( filePath );
		} );
}

[[nodiscard]] inline auto openAudioStreamBytesEffect( std::vector<uint8_t> bytes, std::string hint = {},
													  bool primeRing = true ) {
	return engine::fx::defer<std::shared_ptr<ZeroAllocAudioStreamDecoder>, AudioCodecError,
							 AudioDecodeServices>(
		[bytes = std::move( bytes ), hint = std::move( hint ), primeRing](
			const AudioDecodeServices& svc ) -> AudioCodecResult<std::shared_ptr<ZeroAllocAudioStreamDecoder>> {
			const AudioCodecsConfig cfg = svc.decoder ? svc.decoder->config() : AudioCodecsConfig{};
			auto stream = std::make_shared<ZeroAllocAudioStreamDecoder>( cfg );
			std::vector<uint8_t> ownedCopy = bytes;
			auto openRes = stream->openOwnedBytes( std::move( ownedCopy ), hint );
			if ( !openRes ) {
				return audioCodecErr<std::shared_ptr<ZeroAllocAudioStreamDecoder>>(
					std::move( openRes ).error() );
			}
			if ( primeRing ) {
				(void)stream->pumpDecode();
			}
			return audioCodecOk<std::shared_ptr<ZeroAllocAudioStreamDecoder>>( std::move( stream ) );
		} );
}

[[nodiscard]] inline auto openAudioStreamFileEffect( std::filesystem::path filePath, bool primeRing = true ) {
	return engine::fx::defer<std::shared_ptr<ZeroAllocAudioStreamDecoder>, AudioCodecError,
							 AudioDecodeServices>(
		[filePath = std::move( filePath ), primeRing](
			const AudioDecodeServices& svc ) -> AudioCodecResult<std::shared_ptr<ZeroAllocAudioStreamDecoder>> {
			const AudioCodecsConfig cfg = svc.decoder ? svc.decoder->config() : AudioCodecsConfig{};
			auto stream = std::make_shared<ZeroAllocAudioStreamDecoder>( cfg );
			auto openRes = stream->openFile( filePath );
			if ( !openRes ) {
				return audioCodecErr<std::shared_ptr<ZeroAllocAudioStreamDecoder>>(
					std::move( openRes ).error() );
			}
			if ( primeRing ) {
				(void)stream->pumpDecode();
			}
			return audioCodecOk<std::shared_ptr<ZeroAllocAudioStreamDecoder>>( std::move( stream ) );
		} );
}

using AudioStreamPublishEnv = engine::fx::Env<AudioDecodeServices, engine::events::EventRuntime>;

[[nodiscard]] inline auto openAudioStreamFileAndPublishEffect( uint32_t voiceSlot,
															   std::filesystem::path filePath,
															   uint8_t mixBusIndex = 0u,
															   bool spatialized = false,
															   bool looping = false,
															   uint64_t generation = 1ull ) {
	return openAudioStreamFileEffect( std::move( filePath ), true )
		.template lift<AudioStreamPublishEnv>()
		.flatMap( [voiceSlot, mixBusIndex, spatialized, looping,
				   generation]( const std::shared_ptr<ZeroAllocAudioStreamDecoder>& stream ) {
			return engine::fx::defer<std::shared_ptr<ZeroAllocAudioStreamDecoder>, AudioCodecError,
									 AudioStreamPublishEnv>(
				[stream, voiceSlot, mixBusIndex, spatialized, looping, generation](
					const AudioStreamPublishEnv& env )
					-> AudioCodecResult<std::shared_ptr<ZeroAllocAudioStreamDecoder>> {
					const auto& evRt = env.template get<engine::events::EventRuntime>();
					if ( evRt.bus && stream ) {
						const auto& info = stream->info();
						AudioStreamReadyEvent ev{};
						ev.voiceSlot = voiceSlot;
						ev.sampleRateHz = info.sampleRateHz;
						ev.channels = info.channels;
						ev.bufferedFrames = stream->bufferedFrames();
						ev.totalFrames = info.totalFrames;
						ev.generation = generation;
						ev.format = info.format;
						ev.channelLayout = info.channelLayout;
						ev.mixBusIndex = mixBusIndex;
						ev.spatialized = spatialized ? 1u : 0u;
						ev.looping = looping ? 1u : 0u;
						(void)engine::events::emit<AudioStreamReadyEvent>( ev ).run( evRt );
					}
					return audioCodecOk<std::shared_ptr<ZeroAllocAudioStreamDecoder>>( stream );
				} );
		} );
}

} // namespace engine::audio
