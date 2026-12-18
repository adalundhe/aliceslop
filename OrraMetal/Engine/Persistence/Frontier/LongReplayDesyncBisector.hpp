#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Persistence/Frontier/AtomicSaveJournal.hpp"
#include "Engine/Persistence/Frontier/StreamingWorldDeltaStore.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::persistence::frontier {

// ============================================================================
// OrraMetal Long-Form Compressed Replay Archive ("ORLR" v1) &
// Automated O(log T) Per-Subsystem CRC Desync Bisector
//
// Hour-long 60 fps deterministic replay in < 500 KiB:
//  - Planarized RLE + delta-bitmask quantized input stream split into
//    independently seekable chunks (default 3,600 ticks = 1 minute/chunk),
//    compressed in parallel across all 18 cores with Apple <compression.h>
//    LZFSE/LZ4.
//  - Periodic independently LZFSE/LZ4-compressed deterministic keyframes for
//    instant random-access scrubbing to any minute/second timestamp across
//    216,000+ ticks without decoding earlier chunks!
//
// Automated Binary-Search Per-Subsystem Desync Bisector (`DesyncBisector`):
//  - Records compact per-tick subsystem CRC32 digests (`Physics`, `Ai`,
//    `Combat`, `Weather`, `Economy`) plus a monotonic 64-bit cumulative rolling
//    hash so O(log T) binary search is mathematically exact even for localized
//    or re-converging desyncs!
//  - Pinpoints the EXACT first divergent tick AND exact offending subsystem(s)
//    across 216,000 ticks in <= 18 binary-search probes!
// ============================================================================

inline constexpr uint32_t kLongReplayMagic = 0x524C524Fu; // "ORLR"
inline constexpr uint16_t kLongReplayFormatVersion = 1u;
inline constexpr uint32_t kLongReplayHeaderBytes = 64u;
inline constexpr uint32_t kLongReplayChunkEntryBytes = 40u;
inline constexpr uint32_t kLongReplayKeyframeEntryBytes = 32u;

enum class ReplayArchiveError : uint8_t {
	Ok = 0,
	InvalidArgument,
	Truncated,
	TrailingBytes,
	InvalidMagic,
	UnsupportedFormatVersion,
	HeaderCrcMismatch,
	ChunkCrcMismatch,
	KeyframeCrcMismatch,
	DecompressionFailed,
	CompressionFailed,
	InvalidVarint,
	TickOutOfBounds,
	NoKeyframeAvailable,
	RestoreFailed,
	DigestMismatch,
	KeyframeTooLarge,
	EmptyTrace,
	TraceLengthMismatch,
	ProbeBudgetExceeded,
};

[[nodiscard]] constexpr std::string_view replayErrorName( ReplayArchiveError err ) noexcept {
	switch ( err ) {
		case ReplayArchiveError::Ok:
			return "Ok";
		case ReplayArchiveError::InvalidArgument:
			return "InvalidArgument";
		case ReplayArchiveError::Truncated:
			return "Truncated";
		case ReplayArchiveError::TrailingBytes:
			return "TrailingBytes";
		case ReplayArchiveError::InvalidMagic:
			return "InvalidMagic";
		case ReplayArchiveError::UnsupportedFormatVersion:
			return "UnsupportedFormatVersion";
		case ReplayArchiveError::HeaderCrcMismatch:
			return "HeaderCrcMismatch";
		case ReplayArchiveError::ChunkCrcMismatch:
			return "ChunkCrcMismatch";
		case ReplayArchiveError::KeyframeCrcMismatch:
			return "KeyframeCrcMismatch";
		case ReplayArchiveError::DecompressionFailed:
			return "DecompressionFailed";
		case ReplayArchiveError::CompressionFailed:
			return "CompressionFailed";
		case ReplayArchiveError::InvalidVarint:
			return "InvalidVarint";
		case ReplayArchiveError::TickOutOfBounds:
			return "TickOutOfBounds";
		case ReplayArchiveError::NoKeyframeAvailable:
			return "NoKeyframeAvailable";
		case ReplayArchiveError::RestoreFailed:
			return "RestoreFailed";
		case ReplayArchiveError::DigestMismatch:
			return "DigestMismatch";
		case ReplayArchiveError::KeyframeTooLarge:
			return "KeyframeTooLarge";
		case ReplayArchiveError::EmptyTrace:
			return "EmptyTrace";
		case ReplayArchiveError::TraceLengthMismatch:
			return "TraceLengthMismatch";
		case ReplayArchiveError::ProbeBudgetExceeded:
			return "ProbeBudgetExceeded";
	}
	return "Unknown";
}

struct LongReplayDesyncBisectorConfig {
	uint32_t tickRateHz = 60u;
	uint32_t inputChunkTicks = 3600u;
	uint32_t keyframeIntervalTicks = 3600u;
	DeltaCompressionCodec compressionCodec = DeltaCompressionCodec::Lzfse;
	uint32_t parallelCompressThreads = 0u;
	uint64_t maxArchiveBytesBudget = 512000ull;
	uint32_t maxKeyframeUncompressedBytes = 65536u;
	bool enableSubsystemDigests = true;
	uint32_t bisectorMaxProbes = 32u;

	[[nodiscard]] static engine::core::ConfigResult<LongReplayDesyncBisectorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		LongReplayDesyncBisectorConfig cfg{};
		cfg.tickRateHz = r.requireUint( "tick_rate_hz", 1u, 65535u );
		cfg.inputChunkTicks = r.requireUint( "input_chunk_ticks", 1u, std::numeric_limits<uint32_t>::max() );
		cfg.keyframeIntervalTicks =
			r.requireUint( "keyframe_interval_ticks", 1u, std::numeric_limits<uint32_t>::max() );
		const std::string codecStr = r.requireString( "compression_codec" );
		if ( codecStr == "none" ) {
			cfg.compressionCodec = DeltaCompressionCodec::None;
		} else if ( codecStr == "lz4" ) {
			cfg.compressionCodec = DeltaCompressionCodec::Lz4;
		} else if ( codecStr == "lzfse" ) {
			cfg.compressionCodec = DeltaCompressionCodec::Lzfse;
		} else if ( r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "compression_codec",
					"expected one of: none, lz4, lzfse" );
		}
		cfg.parallelCompressThreads =
			r.requireUint( "parallel_compress_threads", 0u, std::numeric_limits<uint32_t>::max() );
		cfg.maxArchiveBytesBudget = static_cast<uint64_t>(
			r.requireInt64( "max_archive_bytes_budget", 1, std::numeric_limits<int64_t>::max() ) );
		cfg.maxKeyframeUncompressedBytes =
			r.requireUint( "max_keyframe_uncompressed_bytes", 1u, std::numeric_limits<uint32_t>::max() );
		cfg.enableSubsystemDigests = r.requireBool( "enable_subsystem_digests" );
		cfg.bisectorMaxProbes =
			r.requireUint( "bisector_max_probes", 1u, std::numeric_limits<uint32_t>::max() );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<LongReplayDesyncBisectorConfig>( std::move( st ).error() );
		return engine::core::configOk<LongReplayDesyncBisectorConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const LongReplayDesyncBisectorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<LongReplayDesyncBisectorConfig>(
			"Persistence/Frontier/LongReplayDesyncBisector" );
	}
};

// ============================================================================
// Quantized 16-Byte Deterministic Input Frame
// ============================================================================
struct ReplayInputFrame {
	uint32_t actionMask = 0u;
	int16_t moveX = 0;
	int16_t moveY = 0;
	int16_t lookX = 0;
	int16_t lookY = 0;
	uint8_t triggerL = 0u;
	uint8_t triggerR = 0u;
	uint16_t flags = 0u;

	[[nodiscard]] constexpr bool operator==( const ReplayInputFrame& ) const noexcept = default;

	[[nodiscard]] static int16_t quantizeAxis( float v ) noexcept {
		const float c = std::clamp( v, -1.f, 1.f );
		return int16_t( std::clamp( std::lround( c * 32767.f ), -32767L, 32767L ) );
	}

	[[nodiscard]] static float dequantizeAxis( int16_t q ) noexcept { return float( q ) * ( 1.f / 32767.f ); }

	[[nodiscard]] static uint8_t quantizeTrigger( float v ) noexcept {
		const float c = std::clamp( v, 0.f, 1.f );
		return uint8_t( std::clamp( std::lround( c * 255.f ), 0L, 255L ) );
	}

	[[nodiscard]] static ReplayInputFrame make( uint32_t actions, float mx, float my, float lx = 0.f,
												float ly = 0.f, float trigL = 0.f, float trigR = 0.f,
												uint16_t extraFlags = 0u ) noexcept {
		return ReplayInputFrame{
			actions,
			quantizeAxis( mx ),
			quantizeAxis( my ),
			quantizeAxis( lx ),
			quantizeAxis( ly ),
			quantizeTrigger( trigL ),
			quantizeTrigger( trigR ),
			extraFlags,
		};
	}
};
static_assert( sizeof( ReplayInputFrame ) == 16 && std::is_trivially_copyable_v<ReplayInputFrame> );

// ============================================================================
// Planarized RLE + Delta-Bitmask Input Chunk Codec
// ============================================================================
namespace replay_codec {

inline constexpr uint8_t kCtrlRleFlag = 0x80u;
inline constexpr uint8_t kMaskAction = 1u << 0;
inline constexpr uint8_t kMaskMoveX = 1u << 1;
inline constexpr uint8_t kMaskMoveY = 1u << 2;
inline constexpr uint8_t kMaskLookX = 1u << 3;
inline constexpr uint8_t kMaskLookY = 1u << 4;
inline constexpr uint8_t kMaskTriggers = 1u << 5;
inline constexpr uint8_t kMaskFlags = 1u << 6;

inline void encodeInputFrameRaw( std::vector<uint8_t>& dst, const ReplayInputFrame& f ) {
	const size_t off = dst.size();
	dst.resize( off + 16u );
	uint8_t* p = dst.data() + off;
	endian::storeLe32( p + 0u, f.actionMask );
	endian::storeLe16( p + 4u, std::bit_cast<uint16_t>( f.moveX ) );
	endian::storeLe16( p + 6u, std::bit_cast<uint16_t>( f.moveY ) );
	endian::storeLe16( p + 8u, std::bit_cast<uint16_t>( f.lookX ) );
	endian::storeLe16( p + 10u, std::bit_cast<uint16_t>( f.lookY ) );
	p[12u] = f.triggerL;
	p[13u] = f.triggerR;
	endian::storeLe16( p + 14u, f.flags );
}

[[nodiscard]] inline engine::fx::Result<ReplayInputFrame, ReplayArchiveError>
decodeInputFrameRaw( std::span<const uint8_t> src, size_t& cursor ) noexcept {
	if ( cursor > src.size() || src.size() - cursor < 16u )
		return engine::fx::Result<ReplayInputFrame, ReplayArchiveError>::failure(
			ReplayArchiveError::Truncated );
	const uint8_t* p = src.data() + cursor;
	cursor += 16u;
	ReplayInputFrame f{};
	f.actionMask = endian::loadLe32( p + 0u );
	f.moveX = std::bit_cast<int16_t>( endian::loadLe16( p + 4u ) );
	f.moveY = std::bit_cast<int16_t>( endian::loadLe16( p + 6u ) );
	f.lookX = std::bit_cast<int16_t>( endian::loadLe16( p + 8u ) );
	f.lookY = std::bit_cast<int16_t>( endian::loadLe16( p + 10u ) );
	f.triggerL = p[12u];
	f.triggerR = p[13u];
	f.flags = endian::loadLe16( p + 14u );
	return engine::fx::Result<ReplayInputFrame, ReplayArchiveError>::success( f );
}

[[nodiscard]] inline std::vector<uint8_t> encodeInputChunkPlanar( const ReplayInputFrame& anchorPrev,
																  std::span<const ReplayInputFrame> frames ) {
	std::vector<uint8_t> ctrlPlane;
	std::vector<uint8_t> rleExtPlane;
	std::vector<uint8_t> actionPlane;
	std::vector<uint8_t> movePlane;
	std::vector<uint8_t> lookPlane;
	std::vector<uint8_t> auxPlane;

	ctrlPlane.reserve( frames.size() );
	movePlane.reserve( frames.size() );
	lookPlane.reserve( frames.size() );

	ReplayInputFrame prev = anchorPrev;
	size_t i = 0u;
	while ( i < frames.size() ) {
		if ( frames[i] == prev ) {
			size_t run = 1u;
			while ( i + run < frames.size() && frames[i + run] == prev )
				++run;
			if ( run <= 127u ) {
				ctrlPlane.push_back( uint8_t( kCtrlRleFlag | run ) );
			} else {
				ctrlPlane.push_back( kCtrlRleFlag );
				varint::appendU64( rleExtPlane, uint64_t( run ) );
			}
			i += run;
			continue;
		}

		const ReplayInputFrame& cur = frames[i];
		uint8_t mask = 0u;
		if ( cur.actionMask != prev.actionMask ) {
			mask |= kMaskAction;
			varint::appendU64( actionPlane, uint64_t( cur.actionMask ^ prev.actionMask ) );
		}
		if ( cur.moveX != prev.moveX ) {
			mask |= kMaskMoveX;
			varint::appendU64( movePlane,
							   varint::zigzagEncode( int64_t( cur.moveX ) - int64_t( prev.moveX ) ) );
		}
		if ( cur.moveY != prev.moveY ) {
			mask |= kMaskMoveY;
			varint::appendU64( movePlane,
							   varint::zigzagEncode( int64_t( cur.moveY ) - int64_t( prev.moveY ) ) );
		}
		if ( cur.lookX != prev.lookX ) {
			mask |= kMaskLookX;
			varint::appendU64( lookPlane,
							   varint::zigzagEncode( int64_t( cur.lookX ) - int64_t( prev.lookX ) ) );
		}
		if ( cur.lookY != prev.lookY ) {
			mask |= kMaskLookY;
			varint::appendU64( lookPlane,
							   varint::zigzagEncode( int64_t( cur.lookY ) - int64_t( prev.lookY ) ) );
		}
		if ( cur.triggerL != prev.triggerL || cur.triggerR != prev.triggerR ) {
			mask |= kMaskTriggers;
			auxPlane.push_back( uint8_t( cur.triggerL - prev.triggerL ) );
			auxPlane.push_back( uint8_t( cur.triggerR - prev.triggerR ) );
		}
		if ( cur.flags != prev.flags ) {
			mask |= kMaskFlags;
			varint::appendU64( auxPlane, uint64_t( cur.flags ^ prev.flags ) );
		}
		ctrlPlane.push_back( mask );
		prev = cur;
		++i;
	}

	std::vector<uint8_t> packed;
	packed.reserve( 16u + 24u + ctrlPlane.size() + rleExtPlane.size() + actionPlane.size() + movePlane.size() +
					lookPlane.size() + auxPlane.size() );
	encodeInputFrameRaw( packed, anchorPrev );
	varint::appendU64( packed, uint64_t( frames.size() ) );
	varint::appendU64( packed, uint64_t( ctrlPlane.size() ) );
	varint::appendU64( packed, uint64_t( rleExtPlane.size() ) );
	varint::appendU64( packed, uint64_t( actionPlane.size() ) );
	varint::appendU64( packed, uint64_t( movePlane.size() ) );
	varint::appendU64( packed, uint64_t( lookPlane.size() ) );
	varint::appendU64( packed, uint64_t( auxPlane.size() ) );

	auto appendPlane = [&]( const std::vector<uint8_t>& pl ) {
		if ( !pl.empty() ) {
			const size_t off = packed.size();
			packed.resize( off + pl.size() );
			std::memcpy( packed.data() + off, pl.data(), pl.size() );
		}
	};
	appendPlane( ctrlPlane );
	appendPlane( rleExtPlane );
	appendPlane( actionPlane );
	appendPlane( movePlane );
	appendPlane( lookPlane );
	appendPlane( auxPlane );
	return packed;
}

[[nodiscard]] inline engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>
decodeInputChunkPlanar( std::span<const uint8_t> raw, uint32_t expectedTickCount ) {
	size_t cursor = 0u;
	auto anchorRes = decodeInputFrameRaw( raw, cursor );
	if ( !anchorRes )
		return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
			anchorRes.error() );

	auto readV = [&]( std::span<const uint8_t> s,
					  size_t& c ) -> engine::fx::Result<uint64_t, ReplayArchiveError> {
		auto r = varint::readU64( s, c );
		if ( !r ) {
			return engine::fx::Result<uint64_t, ReplayArchiveError>::failure(
				r.error() == DeltaStoreError::Truncated ? ReplayArchiveError::Truncated
														: ReplayArchiveError::InvalidVarint );
		}
		return engine::fx::Result<uint64_t, ReplayArchiveError>::success( r.value() );
	};

	auto tickCountRes = readV( raw, cursor );
	auto ctrlLenRes = readV( raw, cursor );
	auto rleLenRes = readV( raw, cursor );
	auto actLenRes = readV( raw, cursor );
	auto movLenRes = readV( raw, cursor );
	auto lokLenRes = readV( raw, cursor );
	auto auxLenRes = readV( raw, cursor );
	if ( !tickCountRes || !ctrlLenRes || !rleLenRes || !actLenRes || !movLenRes || !lokLenRes || !auxLenRes )
		return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
			ReplayArchiveError::Truncated );

	if ( tickCountRes.value() != expectedTickCount )
		return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
			ReplayArchiveError::Truncated );

	const uint64_t planeLens[6] = { ctrlLenRes.value(), rleLenRes.value(), actLenRes.value(),
									movLenRes.value(),	lokLenRes.value(), auxLenRes.value() };
	const uint64_t avail = uint64_t( raw.size() - cursor );
	uint64_t totalPlaneBytes = 0u;
	for ( const uint64_t pl : planeLens ) {
		if ( pl > avail - totalPlaneBytes )
			return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
				ReplayArchiveError::Truncated );
		totalPlaneBytes += pl;
	}
	if ( totalPlaneBytes < avail )
		return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
			ReplayArchiveError::TrailingBytes );

	auto slicePlane = [&]( uint64_t len ) noexcept {
		const auto sp = raw.subspan( cursor, size_t( len ) );
		cursor += size_t( len );
		return sp;
	};
	const auto ctrlPlane = slicePlane( ctrlLenRes.value() );
	const auto rleExtPlane = slicePlane( rleLenRes.value() );
	const auto actionPlane = slicePlane( actLenRes.value() );
	const auto movePlane = slicePlane( movLenRes.value() );
	const auto lookPlane = slicePlane( lokLenRes.value() );
	const auto auxPlane = slicePlane( auxLenRes.value() );

	size_t cCtrl = 0u, cRle = 0u, cAct = 0u, cMov = 0u, cLok = 0u, cAux = 0u;
	std::vector<ReplayInputFrame> out;
	out.reserve( expectedTickCount );

	ReplayInputFrame prev = anchorRes.value();
	while ( out.size() < expectedTickCount ) {
		if ( cCtrl >= ctrlPlane.size() )
			return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
				ReplayArchiveError::Truncated );
		const uint8_t b = ctrlPlane[cCtrl++];
		if ( ( b & kCtrlRleFlag ) != 0u ) {
			uint64_t run = uint64_t( b & 0x7Fu );
			if ( run == 0u ) {
				auto ext = readV( rleExtPlane, cRle );
				if ( !ext )
					return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
						ext.error() );
				run = ext.value();
			}
			if ( run == 0u || run > uint64_t( expectedTickCount ) - uint64_t( out.size() ) )
				return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
					ReplayArchiveError::Truncated );
			for ( uint64_t r = 0u; r < run; ++r )
				out.push_back( prev );
			continue;
		}

		ReplayInputFrame cur = prev;
		if ( b & kMaskAction ) {
			auto d = readV( actionPlane, cAct );
			if ( !d )
				return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
					d.error() );
			cur.actionMask = prev.actionMask ^ uint32_t( d.value() );
		}
		if ( b & kMaskMoveX ) {
			auto d = readV( movePlane, cMov );
			if ( !d )
				return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
					d.error() );
			cur.moveX = int16_t( int64_t( prev.moveX ) + varint::zigzagDecode( d.value() ) );
		}
		if ( b & kMaskMoveY ) {
			auto d = readV( movePlane, cMov );
			if ( !d )
				return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
					d.error() );
			cur.moveY = int16_t( int64_t( prev.moveY ) + varint::zigzagDecode( d.value() ) );
		}
		if ( b & kMaskLookX ) {
			auto d = readV( lookPlane, cLok );
			if ( !d )
				return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
					d.error() );
			cur.lookX = int16_t( int64_t( prev.lookX ) + varint::zigzagDecode( d.value() ) );
		}
		if ( b & kMaskLookY ) {
			auto d = readV( lookPlane, cLok );
			if ( !d )
				return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
					d.error() );
			cur.lookY = int16_t( int64_t( prev.lookY ) + varint::zigzagDecode( d.value() ) );
		}
		if ( b & kMaskTriggers ) {
			if ( auxPlane.size() - cAux < 2u )
				return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
					ReplayArchiveError::Truncated );
			cur.triggerL = uint8_t( prev.triggerL + auxPlane[cAux++] );
			cur.triggerR = uint8_t( prev.triggerR + auxPlane[cAux++] );
		}
		if ( b & kMaskFlags ) {
			auto d = readV( auxPlane, cAux );
			if ( !d )
				return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
					d.error() );
			cur.flags = uint16_t( prev.flags ^ uint16_t( d.value() ) );
		}
		out.push_back( cur );
		prev = cur;
	}

	if ( cCtrl != ctrlPlane.size() || cRle != rleExtPlane.size() || cAct != actionPlane.size() ||
		 cMov != movePlane.size() || cLok != lookPlane.size() || cAux != auxPlane.size() ) {
		return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
			ReplayArchiveError::TrailingBytes );
	}
	return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::success( std::move( out ) );
}

} // namespace replay_codec

// ============================================================================
// LongReplayRecorder & LongReplayArchive (Hour-Long 60 Hz Replay in < 500 KiB)
// ============================================================================
struct LongReplayBuildStats {
	uint32_t totalTicks = 0u;
	uint32_t inputChunkCount = 0u;
	uint32_t keyframeCount = 0u;
	uint64_t rawInputBytes = 0u;
	uint64_t planarInputBytes = 0u;
	uint64_t compressedInputBytes = 0u;
	uint64_t rawKeyframeBytes = 0u;
	uint64_t compressedKeyframeBytes = 0u;
	uint64_t totalArchiveBytes = 0u;
	double bytesPerTick = 0.0;
	double buildMs = 0.0;
};

struct LongScrubReport {
	uint32_t keyframeTick = 0u;
	uint32_t targetTick = 0u;
	uint32_t ticksReplayed = 0u;
	uint32_t chunksDecoded = 0u;
	uint64_t expectedKeyframeDigest = 0u;
	uint64_t finalDigest = 0u;
	double scrubMs = 0.0;
};

class LongReplayRecorder {
	struct PendingKeyframe {
		uint32_t tick = 0u;
		uint64_t stateDigest = 0u;
		std::vector<uint8_t> rawState{};
	};

	LongReplayDesyncBisectorConfig cfg_{};
	uint64_t worldSeed_ = 0u;
	uint64_t buildHash_ = 0u;
	std::vector<ReplayInputFrame> inputs_{};
	std::vector<PendingKeyframe> keyframes_{};

public:
	explicit LongReplayRecorder( LongReplayDesyncBisectorConfig config = {}, uint64_t worldSeed = 0u,
								 uint64_t buildHash = 0u )
		: cfg_( std::move( config ) ), worldSeed_( worldSeed ), buildHash_( buildHash ) {}

	void reserveTicks( uint32_t tickCount ) {
		inputs_.reserve( tickCount );
		const uint32_t kfEst = ( tickCount / std::max<uint32_t>( 1u, cfg_.keyframeIntervalTicks ) ) + 2u;
		keyframes_.reserve( kfEst );
	}

	void clear() noexcept {
		inputs_.clear();
		keyframes_.clear();
	}

	[[nodiscard]] const LongReplayDesyncBisectorConfig& config() const noexcept { return cfg_; }
	void setConfig( LongReplayDesyncBisectorConfig config ) noexcept { cfg_ = std::move( config ); }
	[[nodiscard]] uint32_t recordedTicks() const noexcept { return uint32_t( inputs_.size() ); }
	[[nodiscard]] size_t recordedKeyframes() const noexcept { return keyframes_.size(); }

	void recordInput( const ReplayInputFrame& frame ) { inputs_.push_back( frame ); }

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, ReplayArchiveError>
	recordKeyframe( uint32_t tick, std::span<const uint8_t> stateBytes, uint64_t stateDigest ) {
		if ( stateBytes.size() > cfg_.maxKeyframeUncompressedBytes )
			return engine::fx::Result<engine::fx::Unit, ReplayArchiveError>::failure(
				ReplayArchiveError::KeyframeTooLarge );
		PendingKeyframe kf{};
		kf.tick = tick;
		kf.stateDigest = stateDigest;
		kf.rawState.assign( stateBytes.begin(), stateBytes.end() );
		keyframes_.push_back( std::move( kf ) );
		return engine::fx::Result<engine::fx::Unit, ReplayArchiveError>::success( engine::fx::Unit{} );
	}

	// Parallel 18-core planar RLE+delta + LZFSE/LZ4 archive builder!
	[[nodiscard]] engine::fx::Result<std::vector<uint8_t>, ReplayArchiveError>
	finalizeArchive( LongReplayBuildStats* statsOut = nullptr ) const {
		const auto t0 = std::chrono::steady_clock::now();
		const uint32_t totalTicks = uint32_t( inputs_.size() );
		const uint32_t chunkTicks = std::max<uint32_t>( 1u, cfg_.inputChunkTicks );
		const uint32_t chunkCount = ( totalTicks == 0u )
										? 0u
										: uint32_t( ( uint64_t( totalTicks ) + uint64_t( chunkTicks ) - 1ull ) /
													uint64_t( chunkTicks ) );

		// Sort keyframes strictly by tick (deterministic).
		std::vector<const PendingKeyframe*> orderedKfs;
		orderedKfs.reserve( keyframes_.size() );
		for ( const auto& kf : keyframes_ )
			orderedKfs.push_back( &kf );
		std::sort( orderedKfs.begin(), orderedKfs.end(),
				   []( const PendingKeyframe* a, const PendingKeyframe* b ) { return a->tick < b->tick; } );
		const uint32_t kfCount = uint32_t( orderedKfs.size() );

		struct EncChunk {
			uint32_t startTick = 0u;
			uint32_t tickCount = 0u;
			uint32_t planarBytes = 0u;
			uint32_t uncompressedCrc32 = 0u;
			uint32_t storedCrc32 = 0u;
			DeltaCompressionCodec codec = DeltaCompressionCodec::None;
			std::vector<uint8_t> stored{};
			bool failed = false;
		};
		struct EncKeyframe {
			uint32_t tick = 0u;
			uint64_t stateDigest = 0u;
			uint32_t uncompressedBytes = 0u;
			uint32_t uncompressedCrc32 = 0u;
			uint32_t storedCrc32 = 0u;
			DeltaCompressionCodec codec = DeltaCompressionCodec::None;
			std::vector<uint8_t> stored{};
			bool failed = false;
		};

		std::vector<EncChunk> encChunks( chunkCount );
		std::vector<EncKeyframe> encKfs( kfCount );

		auto& team = engine::core::allCoreTeam();
		const size_t totalJobs = size_t( chunkCount ) + size_t( kfCount );
		team.parallelForDeterministic(
			totalJobs,
			[&]( size_t jobIdx ) {
				if ( jobIdx < chunkCount ) {
					EncChunk& dst = encChunks[jobIdx];
					dst.startTick = uint32_t( jobIdx ) * chunkTicks;
					dst.tickCount = std::min( chunkTicks, totalTicks - dst.startTick );
					const ReplayInputFrame anchor =
						( dst.startTick == 0u ) ? ReplayInputFrame{} : inputs_[dst.startTick - 1u];
					const std::span<const ReplayInputFrame> slice( inputs_.data() + dst.startTick,
																   dst.tickCount );
					std::vector<uint8_t> planar = replay_codec::encodeInputChunkPlanar( anchor, slice );
					dst.planarBytes = uint32_t( planar.size() );
					dst.uncompressedCrc32 = engine::core::fastCrc32( planar );
					auto comp = compression_detail::compressBuffer( planar, cfg_.compressionCodec, dst.codec );
					if ( !comp ) {
						dst.failed = true;
						return;
					}
					dst.stored = std::move( comp ).value();
					dst.storedCrc32 = engine::core::fastCrc32( dst.stored );
				} else {
					const size_t kIdx = jobIdx - chunkCount;
					const PendingKeyframe& src = *orderedKfs[kIdx];
					EncKeyframe& dst = encKfs[kIdx];
					dst.tick = src.tick;
					dst.stateDigest = src.stateDigest;
					dst.uncompressedBytes = uint32_t( src.rawState.size() );
					dst.uncompressedCrc32 = engine::core::fastCrc32( src.rawState );
					auto comp =
						compression_detail::compressBuffer( src.rawState, cfg_.compressionCodec, dst.codec );
					if ( !comp ) {
						dst.failed = true;
						return;
					}
					dst.stored = std::move( comp ).value();
					dst.storedCrc32 = engine::core::fastCrc32( dst.stored );
				}
			},
			cfg_.parallelCompressThreads );

		uint64_t planarSum = 0u, compInputSum = 0u, rawKfSum = 0u, compKfSum = 0u;
		for ( const auto& c : encChunks ) {
			if ( c.failed )
				return engine::fx::Result<std::vector<uint8_t>, ReplayArchiveError>::failure(
					ReplayArchiveError::CompressionFailed );
			planarSum += c.planarBytes;
			compInputSum += c.stored.size();
		}
		for ( const auto& k : encKfs ) {
			if ( k.failed )
				return engine::fx::Result<std::vector<uint8_t>, ReplayArchiveError>::failure(
					ReplayArchiveError::CompressionFailed );
			rawKfSum += k.uncompressedBytes;
			compKfSum += k.stored.size();
		}

		const uint64_t chunkDirOffset = kLongReplayHeaderBytes;
		const uint64_t kfDirOffset = chunkDirOffset + uint64_t( chunkCount ) * kLongReplayChunkEntryBytes;
		const uint64_t payloadBase = kfDirOffset + uint64_t( kfCount ) * kLongReplayKeyframeEntryBytes;
		const uint64_t totalArchiveBytes = payloadBase + compInputSum + compKfSum;

		std::vector<uint8_t> out( size_t( totalArchiveBytes ), 0u );

		// 64-byte canonical little-endian header.
		uint8_t* h = out.data();
		endian::storeLe32( h + 0u, kLongReplayMagic );
		endian::storeLe16( h + 4u, kLongReplayFormatVersion );
		endian::storeLe16( h + 6u, uint16_t( cfg_.tickRateHz ) );
		endian::storeLe32( h + 8u, totalTicks );
		endian::storeLe32( h + 12u, chunkTicks );
		endian::storeLe32( h + 16u, chunkCount );
		endian::storeLe32( h + 20u, kfCount );
		endian::storeLe64( h + 24u, worldSeed_ );
		endian::storeLe64( h + 32u, buildHash_ );
		endian::storeLe64( h + 40u, chunkDirOffset );
		endian::storeLe64( h + 48u, kfDirOffset );
		endian::storeLe32( h + 56u, uint32_t( cfg_.compressionCodec ) );
		endian::storeLe32( h + 60u, engine::core::fastCrc32Update( 0u, h, 60u ) );

		uint64_t writeCursor = payloadBase;

		// Input chunk directory (40 bytes/entry).
		for ( uint32_t i = 0u; i < chunkCount; ++i ) {
			const EncChunk& c = encChunks[i];
			uint8_t* d = out.data() + chunkDirOffset + size_t( i ) * kLongReplayChunkEntryBytes;
			endian::storeLe32( d + 0u, c.startTick );
			endian::storeLe32( d + 4u, c.tickCount );
			endian::storeLe64( d + 8u, writeCursor );
			endian::storeLe32( d + 16u, uint32_t( c.stored.size() ) | ( uint32_t( c.codec ) << 30u ) );
			endian::storeLe32( d + 20u, c.planarBytes );
			endian::storeLe32( d + 24u, c.storedCrc32 );
			endian::storeLe32( d + 28u, c.uncompressedCrc32 );
			endian::storeLe64( d + 32u, 0u );
			if ( !c.stored.empty() ) {
				std::memcpy( out.data() + writeCursor, c.stored.data(), c.stored.size() );
				writeCursor += c.stored.size();
			}
		}

		// Keyframe directory (32 bytes/entry).
		for ( uint32_t i = 0u; i < kfCount; ++i ) {
			const EncKeyframe& k = encKfs[i];
			uint8_t* d = out.data() + kfDirOffset + size_t( i ) * kLongReplayKeyframeEntryBytes;
			endian::storeLe32( d + 0u, k.tick );
			endian::storeLe32( d + 4u, uint32_t( k.stored.size() ) | ( uint32_t( k.codec ) << 30u ) );
			endian::storeLe64( d + 8u, writeCursor );
			endian::storeLe64( d + 16u, k.stateDigest );
			endian::storeLe32( d + 24u, k.uncompressedBytes );
			endian::storeLe32( d + 28u, k.storedCrc32 );
			if ( !k.stored.empty() ) {
				std::memcpy( out.data() + writeCursor, k.stored.data(), k.stored.size() );
				writeCursor += k.stored.size();
			}
		}

		if ( statsOut ) {
			statsOut->totalTicks = totalTicks;
			statsOut->inputChunkCount = chunkCount;
			statsOut->keyframeCount = kfCount;
			statsOut->rawInputBytes = uint64_t( totalTicks ) * sizeof( ReplayInputFrame );
			statsOut->planarInputBytes = planarSum;
			statsOut->compressedInputBytes = compInputSum;
			statsOut->rawKeyframeBytes = rawKfSum;
			statsOut->compressedKeyframeBytes = compKfSum;
			statsOut->totalArchiveBytes = uint64_t( out.size() );
			statsOut->bytesPerTick = totalTicks ? double( out.size() ) / double( totalTicks ) : 0.0;
			statsOut->buildMs = detail::elapsedUs( t0 ) / 1000.0;
		}
		return engine::fx::Result<std::vector<uint8_t>, ReplayArchiveError>::success( std::move( out ) );
	}
};

// Random-access seekable view over a serialized "ORLR" compressed replay archive!
class LongReplayArchiveReader {
public:
	struct ChunkMeta {
		uint32_t startTick = 0u;
		uint32_t tickCount = 0u;
		uint64_t payloadOffset = 0u;
		uint32_t compressedBytes = 0u;
		uint32_t planarBytes = 0u;
		uint32_t storedCrc32 = 0u;
		uint32_t uncompressedCrc32 = 0u;
		DeltaCompressionCodec codec = DeltaCompressionCodec::None;
	};

	struct KeyframeMeta {
		uint32_t tick = 0u;
		uint64_t payloadOffset = 0u;
		uint32_t compressedBytes = 0u;
		uint32_t uncompressedBytes = 0u;
		uint64_t stateDigest = 0u;
		uint32_t storedCrc32 = 0u;
		DeltaCompressionCodec codec = DeltaCompressionCodec::None;
	};

private:
	std::span<const uint8_t> archive_{};
	uint16_t tickRateHz_ = 60u;
	uint32_t totalTicks_ = 0u;
	uint32_t chunkTicks_ = 3600u;
	uint64_t worldSeed_ = 0u;
	uint64_t buildHash_ = 0u;
	std::vector<ChunkMeta> chunks_{};
	std::vector<KeyframeMeta> keyframes_{};

public:
	[[nodiscard]] static engine::fx::Result<LongReplayArchiveReader, ReplayArchiveError>
	open( std::span<const uint8_t> archiveBytes ) {
		if ( archiveBytes.size() < kLongReplayHeaderBytes )
			return engine::fx::Result<LongReplayArchiveReader, ReplayArchiveError>::failure(
				ReplayArchiveError::Truncated );

		const uint8_t* h = archiveBytes.data();
		if ( endian::loadLe32( h + 0u ) != kLongReplayMagic )
			return engine::fx::Result<LongReplayArchiveReader, ReplayArchiveError>::failure(
				ReplayArchiveError::InvalidMagic );
		if ( endian::loadLe16( h + 4u ) != kLongReplayFormatVersion )
			return engine::fx::Result<LongReplayArchiveReader, ReplayArchiveError>::failure(
				ReplayArchiveError::UnsupportedFormatVersion );
		if ( engine::core::fastCrc32Update( 0u, h, 60u ) != endian::loadLe32( h + 60u ) )
			return engine::fx::Result<LongReplayArchiveReader, ReplayArchiveError>::failure(
				ReplayArchiveError::HeaderCrcMismatch );

		LongReplayArchiveReader rd{};
		rd.archive_ = archiveBytes;
		rd.tickRateHz_ = endian::loadLe16( h + 6u );
		rd.totalTicks_ = endian::loadLe32( h + 8u );
		rd.chunkTicks_ = endian::loadLe32( h + 12u );
		const uint32_t chunkCount = endian::loadLe32( h + 16u );
		const uint32_t kfCount = endian::loadLe32( h + 20u );
		rd.worldSeed_ = endian::loadLe64( h + 24u );
		rd.buildHash_ = endian::loadLe64( h + 32u );
		const uint64_t chunkDirOffset = endian::loadLe64( h + 40u );
		const uint64_t kfDirOffset = endian::loadLe64( h + 48u );

		if ( rd.chunkTicks_ == 0u && ( rd.totalTicks_ > 0u || chunkCount > 0u ) ) {
			return engine::fx::Result<LongReplayArchiveReader, ReplayArchiveError>::failure(
				ReplayArchiveError::InvalidArgument );
		}

		const uint64_t archiveSize = uint64_t( archiveBytes.size() );
		const uint64_t chunkDirBytes = uint64_t( chunkCount ) * uint64_t( kLongReplayChunkEntryBytes );
		if ( chunkDirOffset < kLongReplayHeaderBytes || chunkDirOffset > archiveSize ||
			 chunkDirBytes > archiveSize - chunkDirOffset ) {
			return engine::fx::Result<LongReplayArchiveReader, ReplayArchiveError>::failure(
				ReplayArchiveError::Truncated );
		}
		const uint64_t chunkDirEnd = chunkDirOffset + chunkDirBytes;

		const uint64_t kfDirBytes = uint64_t( kfCount ) * uint64_t( kLongReplayKeyframeEntryBytes );
		if ( kfDirOffset < chunkDirEnd || kfDirOffset > archiveSize ||
			 kfDirBytes > archiveSize - kfDirOffset ) {
			return engine::fx::Result<LongReplayArchiveReader, ReplayArchiveError>::failure(
				ReplayArchiveError::Truncated );
		}
		const uint64_t kfDirEnd = kfDirOffset + kfDirBytes;

		rd.chunks_.resize( chunkCount );
		for ( uint32_t i = 0u; i < chunkCount; ++i ) {
			const uint8_t* d = archiveBytes.data() + chunkDirOffset + size_t( i ) * kLongReplayChunkEntryBytes;
			ChunkMeta& c = rd.chunks_[i];
			c.startTick = endian::loadLe32( d + 0u );
			c.tickCount = endian::loadLe32( d + 4u );
			c.payloadOffset = endian::loadLe64( d + 8u );
			const uint32_t packed = endian::loadLe32( d + 16u );
			const uint32_t codecRaw = ( packed >> 30u ) & 3u;
			if ( codecRaw > uint32_t( DeltaCompressionCodec::Lzfse ) )
				return engine::fx::Result<LongReplayArchiveReader, ReplayArchiveError>::failure(
					ReplayArchiveError::DecompressionFailed );
			c.codec = DeltaCompressionCodec( codecRaw );
			c.compressedBytes = packed & 0x3FFFFFFFu;
			c.planarBytes = endian::loadLe32( d + 20u );
			c.storedCrc32 = endian::loadLe32( d + 24u );
			c.uncompressedCrc32 = endian::loadLe32( d + 28u );
			if ( c.payloadOffset < kfDirEnd || c.payloadOffset > archiveSize ||
				 uint64_t( c.compressedBytes ) > archiveSize - c.payloadOffset )
				return engine::fx::Result<LongReplayArchiveReader, ReplayArchiveError>::failure(
					ReplayArchiveError::Truncated );
		}

		rd.keyframes_.resize( kfCount );
		for ( uint32_t i = 0u; i < kfCount; ++i ) {
			const uint8_t* d = archiveBytes.data() + kfDirOffset + size_t( i ) * kLongReplayKeyframeEntryBytes;
			KeyframeMeta& k = rd.keyframes_[i];
			k.tick = endian::loadLe32( d + 0u );
			const uint32_t packed = endian::loadLe32( d + 4u );
			const uint32_t codecRaw = ( packed >> 30u ) & 3u;
			if ( codecRaw > uint32_t( DeltaCompressionCodec::Lzfse ) )
				return engine::fx::Result<LongReplayArchiveReader, ReplayArchiveError>::failure(
					ReplayArchiveError::DecompressionFailed );
			k.codec = DeltaCompressionCodec( codecRaw );
			k.compressedBytes = packed & 0x3FFFFFFFu;
			k.payloadOffset = endian::loadLe64( d + 8u );
			k.stateDigest = endian::loadLe64( d + 16u );
			k.uncompressedBytes = endian::loadLe32( d + 24u );
			k.storedCrc32 = endian::loadLe32( d + 28u );
			if ( k.payloadOffset < kfDirEnd || k.payloadOffset > archiveSize ||
				 uint64_t( k.compressedBytes ) > archiveSize - k.payloadOffset )
				return engine::fx::Result<LongReplayArchiveReader, ReplayArchiveError>::failure(
					ReplayArchiveError::Truncated );
		}
		return engine::fx::Result<LongReplayArchiveReader, ReplayArchiveError>::success( std::move( rd ) );
	}

	[[nodiscard]] uint16_t tickRateHz() const noexcept { return tickRateHz_; }
	[[nodiscard]] uint32_t totalTicks() const noexcept { return totalTicks_; }
	[[nodiscard]] uint32_t chunkTicks() const noexcept { return chunkTicks_; }
	[[nodiscard]] uint64_t worldSeed() const noexcept { return worldSeed_; }
	[[nodiscard]] uint64_t buildHash() const noexcept { return buildHash_; }
	[[nodiscard]] const std::vector<ChunkMeta>& chunks() const noexcept { return chunks_; }
	[[nodiscard]] const std::vector<KeyframeMeta>& keyframes() const noexcept { return keyframes_; }

	[[nodiscard]] engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>
	decodeChunk( uint32_t chunkIndex ) const {
		if ( chunkIndex >= chunks_.size() )
			return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
				ReplayArchiveError::TickOutOfBounds );
		const ChunkMeta& c = chunks_[chunkIndex];
		const auto compSpan = archive_.subspan( size_t( c.payloadOffset ), size_t( c.compressedBytes ) );
		if ( engine::core::fastCrc32( compSpan ) != c.storedCrc32 )
			return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
				ReplayArchiveError::ChunkCrcMismatch );
		auto decomp = compression_detail::decompressBuffer( compSpan, c.planarBytes, c.codec );
		if ( !decomp )
			return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
				ReplayArchiveError::DecompressionFailed );
		if ( engine::core::fastCrc32( decomp.value() ) != c.uncompressedCrc32 )
			return engine::fx::Result<std::vector<ReplayInputFrame>, ReplayArchiveError>::failure(
				ReplayArchiveError::ChunkCrcMismatch );
		return replay_codec::decodeInputChunkPlanar( decomp.value(), c.tickCount );
	}

	[[nodiscard]] engine::fx::Result<std::vector<uint8_t>, ReplayArchiveError>
	decodeKeyframe( uint32_t keyframeIndex ) const {
		if ( keyframeIndex >= keyframes_.size() )
			return engine::fx::Result<std::vector<uint8_t>, ReplayArchiveError>::failure(
				ReplayArchiveError::NoKeyframeAvailable );
		const KeyframeMeta& k = keyframes_[keyframeIndex];
		const auto compSpan = archive_.subspan( size_t( k.payloadOffset ), size_t( k.compressedBytes ) );
		if ( engine::core::fastCrc32( compSpan ) != k.storedCrc32 )
			return engine::fx::Result<std::vector<uint8_t>, ReplayArchiveError>::failure(
				ReplayArchiveError::KeyframeCrcMismatch );
		auto decomp = compression_detail::decompressBuffer( compSpan, k.uncompressedBytes, k.codec );
		if ( !decomp )
			return engine::fx::Result<std::vector<uint8_t>, ReplayArchiveError>::failure(
				ReplayArchiveError::DecompressionFailed );
		return engine::fx::Result<std::vector<uint8_t>, ReplayArchiveError>::success(
			std::move( decomp ).value() );
	}

	// Instant random-access scrub to any tick across a 1-hour (216,000-tick) replay!
	// Decodes ONLY the nearest prior keyframe + ONLY the chunk(s) covering [kfTick+1 .. targetTick].
	template <class RestoreFn, class StepFn, class DigestFn>
	[[nodiscard]] engine::fx::Result<LongScrubReport, ReplayArchiveError>
	scrubToTick( uint32_t targetTick, RestoreFn&& restoreFn, StepFn&& stepFn, DigestFn&& digestFn ) const {
		const auto t0 = std::chrono::steady_clock::now();
		if ( totalTicks_ == 0u || targetTick >= totalTicks_ )
			return engine::fx::Result<LongScrubReport, ReplayArchiveError>::failure(
				ReplayArchiveError::TickOutOfBounds );
		if ( keyframes_.empty() )
			return engine::fx::Result<LongScrubReport, ReplayArchiveError>::failure(
				ReplayArchiveError::NoKeyframeAvailable );

		// Binary search for greatest keyframe tick <= targetTick.
		auto it = std::upper_bound( keyframes_.begin(), keyframes_.end(), targetTick,
									[]( uint32_t tk, const KeyframeMeta& k ) { return tk < k.tick; } );
		if ( it == keyframes_.begin() )
			return engine::fx::Result<LongScrubReport, ReplayArchiveError>::failure(
				ReplayArchiveError::NoKeyframeAvailable );
		const uint32_t kfIdx = uint32_t( std::distance( keyframes_.begin(), it ) - 1 );
		const KeyframeMeta& kf = keyframes_[kfIdx];

		auto kfBytesRes = decodeKeyframe( kfIdx );
		if ( !kfBytesRes )
			return engine::fx::Result<LongScrubReport, ReplayArchiveError>::failure( kfBytesRes.error() );
		if ( !restoreFn( std::span<const uint8_t>( kfBytesRes.value() ) ) )
			return engine::fx::Result<LongScrubReport, ReplayArchiveError>::failure(
				ReplayArchiveError::RestoreFailed );

		uint32_t chunksDecoded = 0u;
		uint32_t ticksReplayed = 0u;
		if ( targetTick > kf.tick ) {
			if ( chunkTicks_ == 0u )
				return engine::fx::Result<LongScrubReport, ReplayArchiveError>::failure(
					ReplayArchiveError::InvalidArgument );
			const uint32_t firstReplayTick = kf.tick + 1u;
			const uint32_t firstChunk = firstReplayTick / chunkTicks_;
			const uint32_t lastChunk = targetTick / chunkTicks_;
			for ( uint32_t ci = firstChunk; ci <= lastChunk; ++ci ) {
				auto framesRes = decodeChunk( ci );
				if ( !framesRes )
					return engine::fx::Result<LongScrubReport, ReplayArchiveError>::failure(
						framesRes.error() );
				++chunksDecoded;
				const auto& frames = framesRes.value();
				const uint32_t cStart = chunks_[ci].startTick;
				if ( targetTick < cStart )
					return engine::fx::Result<LongScrubReport, ReplayArchiveError>::failure(
						ReplayArchiveError::TickOutOfBounds );
				const uint32_t localStart = ( firstReplayTick > cStart ) ? ( firstReplayTick - cStart ) : 0u;
				const uint32_t localEnd =
					std::min<uint32_t>( uint32_t( frames.size() ), targetTick - cStart + 1u );
				for ( uint32_t local = localStart; local < localEnd; ++local ) {
					stepFn( cStart + local, frames[local] );
					++ticksReplayed;
				}
			}
		}

		const uint64_t finalDigest = digestFn();
		if ( targetTick == kf.tick && kf.stateDigest != 0u && finalDigest != kf.stateDigest )
			return engine::fx::Result<LongScrubReport, ReplayArchiveError>::failure(
				ReplayArchiveError::DigestMismatch );

		LongScrubReport report{};
		report.keyframeTick = kf.tick;
		report.targetTick = targetTick;
		report.ticksReplayed = ticksReplayed;
		report.chunksDecoded = chunksDecoded;
		report.expectedKeyframeDigest = kf.stateDigest;
		report.finalDigest = finalDigest;
		report.scrubMs = detail::elapsedUs( t0 ) / 1000.0;
		return engine::fx::Result<LongScrubReport, ReplayArchiveError>::success( report );
	}
};

// ============================================================================
// Automated O(log T) Binary-Search Per-Subsystem CRC Desync Bisector
// ============================================================================

enum class ReplaySubsystem : uint8_t {
	Physics = 0,
	Ai = 1,
	Combat = 2,
	Weather = 3,
	Economy = 4,
	Count = 5,
};

[[nodiscard]] constexpr std::string_view replaySubsystemName( ReplaySubsystem s ) noexcept {
	switch ( s ) {
		case ReplaySubsystem::Physics:
			return "Physics";
		case ReplaySubsystem::Ai:
			return "Ai";
		case ReplaySubsystem::Combat:
			return "Combat";
		case ReplaySubsystem::Weather:
			return "Weather";
		case ReplaySubsystem::Economy:
			return "Economy";
		case ReplaySubsystem::Count:
			return "Count";
	}
	return "Unknown";
}

struct TickSubsystemDigest {
	uint32_t tick = 0u;
	uint32_t physicsCrc = 0u;
	uint32_t aiCrc = 0u;
	uint32_t combatCrc = 0u;
	uint32_t weatherCrc = 0u;
	uint32_t economyCrc = 0u;
	// Running cumulative 64-bit hash over [0..tick]: guarantees exact O(log T) binary search
	// even if a localized divergence later re-converges!
	uint64_t cumulativeDigest = 0u;

	[[nodiscard]] constexpr uint32_t subsystemCrc( ReplaySubsystem s ) const noexcept {
		switch ( s ) {
			case ReplaySubsystem::Physics:
				return physicsCrc;
			case ReplaySubsystem::Ai:
				return aiCrc;
			case ReplaySubsystem::Combat:
				return combatCrc;
			case ReplaySubsystem::Weather:
				return weatherCrc;
			case ReplaySubsystem::Economy:
				return economyCrc;
			case ReplaySubsystem::Count:
				return 0u;
		}
		return 0u;
	}

	[[nodiscard]] constexpr bool subsystemsEqual( const TickSubsystemDigest& o ) const noexcept {
		return physicsCrc == o.physicsCrc && aiCrc == o.aiCrc && combatCrc == o.combatCrc &&
			   weatherCrc == o.weatherCrc && economyCrc == o.economyCrc;
	}

	[[nodiscard]] constexpr uint8_t diffMask( const TickSubsystemDigest& o ) const noexcept {
		uint8_t m = 0u;
		if ( physicsCrc != o.physicsCrc )
			m |= uint8_t( 1u << uint8_t( ReplaySubsystem::Physics ) );
		if ( aiCrc != o.aiCrc )
			m |= uint8_t( 1u << uint8_t( ReplaySubsystem::Ai ) );
		if ( combatCrc != o.combatCrc )
			m |= uint8_t( 1u << uint8_t( ReplaySubsystem::Combat ) );
		if ( weatherCrc != o.weatherCrc )
			m |= uint8_t( 1u << uint8_t( ReplaySubsystem::Weather ) );
		if ( economyCrc != o.economyCrc )
			m |= uint8_t( 1u << uint8_t( ReplaySubsystem::Economy ) );
		return m;
	}
};
static_assert( sizeof( TickSubsystemDigest ) == 32 && std::is_trivially_copyable_v<TickSubsystemDigest> );

class SubsystemDigestTrace {
	std::vector<TickSubsystemDigest> ticks_{};
	uint64_t runningHash_ = 14695981039346656037ull;

	static uint64_t mixTickHash( uint64_t h, const TickSubsystemDigest& d ) noexcept {
		const uint64_t w0 = ( uint64_t( d.tick ) << 32u ) | uint64_t( d.physicsCrc );
		const uint64_t w1 = ( uint64_t( d.aiCrc ) << 32u ) | uint64_t( d.combatCrc );
		const uint64_t w2 = ( uint64_t( d.weatherCrc ) << 32u ) | uint64_t( d.economyCrc );
		h = ( h ^ w0 ) * 1099511628211ull;
		h = ( h ^ w1 ) * 1099511628211ull;
		h = ( h ^ w2 ) * 1099511628211ull;
		h ^= ( h >> 33u );
		return h;
	}

public:
	void reserve( size_t tickCount ) { ticks_.reserve( tickCount ); }
	void clear() noexcept {
		ticks_.clear();
		runningHash_ = 14695981039346656037ull;
	}

	[[nodiscard]] size_t size() const noexcept { return ticks_.size(); }
	[[nodiscard]] bool empty() const noexcept { return ticks_.empty(); }
	[[nodiscard]] const TickSubsystemDigest& operator[]( size_t idx ) const noexcept { return ticks_[idx]; }
	[[nodiscard]] std::span<const TickSubsystemDigest> entries() const noexcept { return ticks_; }

	void recordTick( uint32_t tick, uint32_t physicsCrc, uint32_t aiCrc, uint32_t combatCrc,
					 uint32_t weatherCrc, uint32_t economyCrc ) {
		TickSubsystemDigest d{ tick, physicsCrc, aiCrc, combatCrc, weatherCrc, economyCrc, 0u };
		runningHash_ = mixTickHash( runningHash_, d );
		d.cumulativeDigest = runningHash_;
		ticks_.push_back( d );
	}
};

struct BisectProbe {
	uint32_t probeIndex = 0u;
	uint32_t tickIndex = 0u;
	uint32_t tickNumber = 0u;
	bool matched = false;
};

struct DesyncBisectReport {
	bool diverged = false;
	uint32_t firstDivergentIndex = 0u;
	uint32_t firstDivergentTick = 0u;
	ReplaySubsystem offendingSubsystem = ReplaySubsystem::Physics;
	uint8_t divergentSubsystemMask = 0u;
	uint32_t expectedSubsystemCrc = 0u;
	uint32_t actualSubsystemCrc = 0u;
	uint32_t probeCount = 0u;
	double bisectUs = 0.0;
	TickSubsystemDigest referenceDigest{};
	TickSubsystemDigest candidateDigest{};
	std::vector<BisectProbe> probes{};
};

class DesyncBisector {
public:
	// O(log T) exact binary search over Reference vs Candidate per-tick subsystem digest traces!
	// Uses cumulativeDigest monotonicity so even a single-tick 1-bit divergence is pinpointed in
	// <= ceil(log2(T)) probes (<= 18 probes for 216,000 ticks!).
	[[nodiscard]] static engine::fx::Result<DesyncBisectReport, ReplayArchiveError>
	bisectTraces( const SubsystemDigestTrace& reference, const SubsystemDigestTrace& candidate,
				  uint32_t maxProbes = 32u ) {
		const auto t0 = std::chrono::steady_clock::now();
		if ( reference.empty() || candidate.empty() )
			return engine::fx::Result<DesyncBisectReport, ReplayArchiveError>::failure(
				ReplayArchiveError::EmptyTrace );
		if ( reference.size() != candidate.size() )
			return engine::fx::Result<DesyncBisectReport, ReplayArchiveError>::failure(
				ReplayArchiveError::TraceLengthMismatch );

		DesyncBisectReport report{};
		const uint32_t n = uint32_t( reference.size() );
		report.probes.reserve( std::min<uint32_t>( maxProbes, 32u ) );

		auto probeIdx = [&]( uint32_t idx ) -> engine::fx::Result<bool, ReplayArchiveError> {
			if ( report.probeCount >= maxProbes )
				return engine::fx::Result<bool, ReplayArchiveError>::failure(
					ReplayArchiveError::ProbeBudgetExceeded );
			const bool eq = ( reference[idx].cumulativeDigest == candidate[idx].cumulativeDigest ) &&
							reference[idx].subsystemsEqual( candidate[idx] );
			++report.probeCount;
			report.probes.push_back( BisectProbe{ report.probeCount, idx, reference[idx].tick, eq } );
			return engine::fx::Result<bool, ReplayArchiveError>::success( eq );
		};

		// Exact information-theoretic binary search on half-open [0, n]:
		// Resolves all (n + 1) outcomes (first divergent tick 0..n-1, or n = no divergence)
		// in <= ceil(log2(n + 1)) probes (<= 18 probes for 216,000 ticks!).
		uint32_t lo = 0u;
		uint32_t hi = n;
		while ( lo < hi ) {
			const uint32_t mid = lo + ( ( hi - lo ) >> 1u );
			auto midEq = probeIdx( mid );
			if ( !midEq )
				return engine::fx::Result<DesyncBisectReport, ReplayArchiveError>::failure( midEq.error() );
			if ( midEq.value() ) {
				lo = mid + 1u;
			} else {
				hi = mid;
			}
		}

		if ( lo == n ) {
			report.diverged = false;
			report.bisectUs = detail::elapsedUs( t0 );
			return engine::fx::Result<DesyncBisectReport, ReplayArchiveError>::success( std::move( report ) );
		}

		report.diverged = true;
		report.firstDivergentIndex = lo;
		report.firstDivergentTick = reference[lo].tick;
		report.referenceDigest = reference[lo];
		report.candidateDigest = candidate[lo];
		report.divergentSubsystemMask = reference[lo].diffMask( candidate[lo] );

		// Identify primary offending subsystem in deterministic simulation pipeline order.
		for ( uint8_t s = 0u; s < uint8_t( ReplaySubsystem::Count ); ++s ) {
			if ( ( report.divergentSubsystemMask & uint8_t( 1u << s ) ) != 0u ) {
				report.offendingSubsystem = ReplaySubsystem( s );
				report.expectedSubsystemCrc = reference[lo].subsystemCrc( report.offendingSubsystem );
				report.actualSubsystemCrc = candidate[lo].subsystemCrc( report.offendingSubsystem );
				break;
			}
		}

		report.bisectUs = detail::elapsedUs( t0 );
		return engine::fx::Result<DesyncBisectReport, ReplayArchiveError>::success( std::move( report ) );
	}
};

} // namespace engine::persistence::frontier
