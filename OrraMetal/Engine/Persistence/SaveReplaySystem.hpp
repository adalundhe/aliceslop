#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::persistence {

using engine::core::Uuid;
namespace resources = engine::core::resources;

// ============================================================================
// OrraMetal Versioned Binary Save Archives & Deterministic Time-Scrub Replay
//
// - Portable little-endian binary SaveArchive with 64-byte header, schema
//   version, world seed, build hash, per-chunk & full-archive hardware
//   IEEE-802.3 CRC32 checksums (`engine::core::resources::checksumUpdate`).
// - Loud typed `fx::Result<..., SaveError>` on corruption, truncation, bad
//   magic, unsupported versions, or missing migrators (NEVER silently fails!).
// - Deterministic chained schema migrations (`SchemaMigrationRegistry`: v1 ->
//   v2 -> v3 ...) validating source CRC32 BEFORE upgrading and re-sealing output.
// - Compact delta-only entity blocks and 1-bit-per-cell/bond DestructionSystem
//   bitmask blocks.
// - Zero-alloc fixed-capacity ring-buffered deterministic Input/Keyframe
//   Record/Replay & Time-Scrubbing (`TimeScrubRing`) with bitwise digest proof!
// ============================================================================

inline constexpr uint32_t kSaveArchiveMagic = 0x5653524Fu; // "ORSV"
inline constexpr uint32_t kSaveFlagDeltaEntities = 1u << 0;
inline constexpr uint32_t kSaveFlagDestructionMask = 1u << 1;
inline constexpr uint32_t kSaveFlagReplayStream = 1u << 2;

constexpr uint32_t makeChunkTag( char a, char b, char c, char d ) noexcept {
	return uint32_t( uint8_t( a ) ) | ( uint32_t( uint8_t( b ) ) << 8 ) | ( uint32_t( uint8_t( c ) ) << 16 ) |
		   ( uint32_t( uint8_t( d ) ) << 24 );
}

inline constexpr uint32_t kTagWorldState = makeChunkTag( 'W', 'R', 'L', 'D' );
inline constexpr uint32_t kTagEntityDelta = makeChunkTag( 'E', 'N', 'T', 'D' );
inline constexpr uint32_t kTagDestructionMask = makeChunkTag( 'D', 'E', 'S', 'T' );
inline constexpr uint32_t kTagReplayData = makeChunkTag( 'R', 'P', 'L', 'Y' );

enum class SaveError : uint8_t {
	None = 0,
	Truncated = 1,
	InvalidMagic = 2,
	InvalidHeader = 3,
	ChecksumMismatch = 4,
	ChunkChecksumMismatch = 5,
	UnsupportedVersion = 6,
	MissingMigrator = 7,
	MigrationFailed = 8,
	CorruptChunk = 9,
	NonFiniteFloat = 10,
	BufferOverflow = 11,
	ReplayTickOutOfBounds = 12,
	NoKeyframeAvailable = 13,
	DigestMismatch = 14,
	RestoreFailed = 15,
};

struct SaveReplaySystemConfig {
	uint32_t archiveSchemaVersion = 1u;
	uint32_t maxMigrationHops = 64u;
	uint32_t inputRingCapacityPow2 = 4096u;
	uint32_t keyframeCapacity = 64u;
	uint32_t maxKeyframeBytes = 4096u;
	bool verifyChecksumOnLoad = true;

	[[nodiscard]] static engine::core::ConfigResult<SaveReplaySystemConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SaveReplaySystemConfig cfg{};
		cfg.archiveSchemaVersion = r.requireUint( "archive_schema_version", 1u, 1024u );
		cfg.maxMigrationHops = r.requireUint( "max_migration_hops", 1u, 1024u );
		cfg.inputRingCapacityPow2 = r.requireUint( "input_ring_capacity_pow2", 16u, 1048576u );
		cfg.keyframeCapacity = r.requireUint( "keyframe_capacity", 2u, 4096u );
		cfg.maxKeyframeBytes = r.requireUint( "max_keyframe_bytes", 64u, 16777216u );
		cfg.verifyChecksumOnLoad = r.requireBool( "verify_checksum_on_load" );
		if ( r.ok() && ( cfg.inputRingCapacityPow2 & ( cfg.inputRingCapacityPow2 - 1u ) ) != 0u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "input_ring_capacity_pow2",
					"input_ring_capacity_pow2 must be a power of two" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SaveReplaySystemConfig>( std::move( st ).error() );
		return engine::core::configOk<SaveReplaySystemConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SaveReplaySystemConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SaveReplaySystemConfig>( "Persistence/SaveReplaySystem" );
	}
};

// Deterministic 64-bit FNV-1a mix helper for world/replay state digests.
inline uint64_t digestMix64( uint64_t h, uint64_t v ) noexcept {
	return ( h ^ v ) * 1099511628211ull;
}

inline uint64_t digestMixBytes( uint64_t h, std::span<const uint8_t> bytes ) noexcept {
	for ( uint8_t b : bytes )
		h = ( h ^ uint64_t( b ) ) * 1099511628211ull;
	return h;
}

inline uint64_t digestMixFloat( uint64_t h, float v ) noexcept {
	// Canonicalize -0.0f -> +0.0f so bitwise digests remain platform-invariant.
	const float canon = ( v == 0.f ) ? 0.f : v;
	return digestMix64( h, uint64_t( std::bit_cast<uint32_t>( canon ) ) );
}

// ============================================================================
// Portable Little-Endian Binary Writer & Bounds-Checked Binary Reader
// ============================================================================

class BinaryWriter {
	std::vector<uint8_t> buf;

public:
	void reserve( size_t bytes ) { buf.reserve( bytes ); }
	void clear() noexcept { buf.clear(); }
	size_t size() const noexcept { return buf.size(); }
	std::span<const uint8_t> view() const noexcept { return buf; }
	const std::vector<uint8_t>& bytes() const noexcept { return buf; }
	std::vector<uint8_t> takeBytes() noexcept { return std::move( buf ); }

	void writeU8( uint8_t v ) { buf.push_back( v ); }
	void writeU16( uint16_t v ) {
		buf.push_back( uint8_t( v & 0xFFu ) );
		buf.push_back( uint8_t( ( v >> 8 ) & 0xFFu ) );
	}
	void writeU32( uint32_t v ) {
		for ( int s = 0; s < 32; s += 8 )
			buf.push_back( uint8_t( ( v >> s ) & 0xFFu ) );
	}
	void writeU64( uint64_t v ) {
		for ( int s = 0; s < 64; s += 8 )
			buf.push_back( uint8_t( ( v >> s ) & 0xFFu ) );
	}
	void writeI16( int16_t v ) { writeU16( std::bit_cast<uint16_t>( v ) ); }
	void writeI32( int32_t v ) { writeU32( std::bit_cast<uint32_t>( v ) ); }
	void writeI64( int64_t v ) { writeU64( std::bit_cast<uint64_t>( v ) ); }
	void writeF32( float v ) { writeU32( std::bit_cast<uint32_t>( v ) ); }
	void writeF64( double v ) { writeU64( std::bit_cast<uint64_t>( v ) ); }
	void writeUuid( const Uuid& u ) { writeRaw( u.bytes ); }

	void writeRaw( std::span<const uint8_t> raw ) {
		if ( !raw.empty() ) {
			const size_t off = buf.size();
			buf.resize( off + raw.size() );
			std::memcpy( buf.data() + off, raw.data(), raw.size() );
		}
	}

	void writeString( std::string_view s ) {
		writeU32( uint32_t( s.size() ) );
		if ( !s.empty() ) {
			const size_t off = buf.size();
			buf.resize( off + s.size() );
			std::memcpy( buf.data() + off, s.data(), s.size() );
		}
	}
};

// Zero-allocation fixed-span binary writer (for real-time keyframe snapshots).
class FixedBinaryWriter {
	std::span<uint8_t> dst;
	size_t cursor = 0;
	bool overflowed = false;

public:
	explicit FixedBinaryWriter( std::span<uint8_t> target ) noexcept : dst( target ) {}

	size_t writtenBytes() const noexcept { return cursor; }
	bool ok() const noexcept { return !overflowed; }
	std::span<const uint8_t> writtenSpan() const noexcept { return dst.first( cursor ); }

	bool writeRaw( const void* src, size_t n ) noexcept {
		if ( overflowed || n > dst.size() - cursor ) {
			overflowed = true;
			return false;
		}
		if ( n > 0 && src )
			std::memcpy( dst.data() + cursor, src, n );
		cursor += n;
		return true;
	}

	bool writeU8( uint8_t v ) noexcept { return writeRaw( &v, 1 ); }
	bool writeU16( uint16_t v ) noexcept {
		uint8_t b[2] = { uint8_t( v & 0xFFu ), uint8_t( ( v >> 8 ) & 0xFFu ) };
		return writeRaw( b, 2 );
	}
	bool writeU32( uint32_t v ) noexcept {
		uint8_t b[4] = { uint8_t( v & 0xFFu ), uint8_t( ( v >> 8 ) & 0xFFu ), uint8_t( ( v >> 16 ) & 0xFFu ),
						 uint8_t( ( v >> 24 ) & 0xFFu ) };
		return writeRaw( b, 4 );
	}
	bool writeU64( uint64_t v ) noexcept {
		uint8_t b[8]{};
		for ( int i = 0; i < 8; ++i )
			b[i] = uint8_t( ( v >> ( i * 8 ) ) & 0xFFu );
		return writeRaw( b, 8 );
	}
	bool writeI32( int32_t v ) noexcept { return writeU32( std::bit_cast<uint32_t>( v ) ); }
	bool writeF32( float v ) noexcept { return writeU32( std::bit_cast<uint32_t>( v ) ); }
};

class BinaryReader {
	std::span<const uint8_t> src;
	size_t cursor = 0;

public:
	explicit BinaryReader( std::span<const uint8_t> bytes ) noexcept : src( bytes ) {}

	size_t offset() const noexcept { return cursor; }
	size_t remaining() const noexcept { return src.size() - cursor; }
	bool done() const noexcept { return cursor == src.size(); }

	fx::Result<uint8_t, SaveError> readU8() noexcept {
		if ( cursor + 1 > src.size() )
			return fx::Result<uint8_t, SaveError>::failure( SaveError::Truncated );
		return fx::Result<uint8_t, SaveError>::success( src[cursor++] );
	}

	fx::Result<uint16_t, SaveError> readU16() noexcept {
		if ( cursor + 2 > src.size() )
			return fx::Result<uint16_t, SaveError>::failure( SaveError::Truncated );
		const uint16_t v = uint16_t( src[cursor] ) | ( uint16_t( src[cursor + 1] ) << 8 );
		cursor += 2;
		return fx::Result<uint16_t, SaveError>::success( v );
	}

	fx::Result<uint32_t, SaveError> readU32() noexcept {
		if ( cursor + 4 > src.size() )
			return fx::Result<uint32_t, SaveError>::failure( SaveError::Truncated );
		uint32_t v = 0;
		for ( int i = 0; i < 4; ++i )
			v |= uint32_t( src[cursor + size_t( i )] ) << ( i * 8 );
		cursor += 4;
		return fx::Result<uint32_t, SaveError>::success( v );
	}

	fx::Result<uint64_t, SaveError> readU64() noexcept {
		if ( cursor + 8 > src.size() )
			return fx::Result<uint64_t, SaveError>::failure( SaveError::Truncated );
		uint64_t v = 0;
		for ( int i = 0; i < 8; ++i )
			v |= uint64_t( src[cursor + size_t( i )] ) << ( i * 8 );
		cursor += 8;
		return fx::Result<uint64_t, SaveError>::success( v );
	}

	fx::Result<int16_t, SaveError> readI16() noexcept {
		auto r = readU16();
		if ( !r )
			return fx::Result<int16_t, SaveError>::failure( r.error() );
		return fx::Result<int16_t, SaveError>::success( std::bit_cast<int16_t>( r.value() ) );
	}

	fx::Result<int32_t, SaveError> readI32() noexcept {
		auto r = readU32();
		if ( !r )
			return fx::Result<int32_t, SaveError>::failure( r.error() );
		return fx::Result<int32_t, SaveError>::success( std::bit_cast<int32_t>( r.value() ) );
	}

	fx::Result<int64_t, SaveError> readI64() noexcept {
		auto r = readU64();
		if ( !r )
			return fx::Result<int64_t, SaveError>::failure( r.error() );
		return fx::Result<int64_t, SaveError>::success( std::bit_cast<int64_t>( r.value() ) );
	}

	fx::Result<float, SaveError> readF32() noexcept {
		auto r = readU32();
		if ( !r )
			return fx::Result<float, SaveError>::failure( r.error() );
		return fx::Result<float, SaveError>::success( std::bit_cast<float>( r.value() ) );
	}

	fx::Result<float, SaveError> readFiniteF32() noexcept {
		auto r = readF32();
		if ( !r )
			return r;
		if ( !std::isfinite( r.value() ) )
			return fx::Result<float, SaveError>::failure( SaveError::NonFiniteFloat );
		return r;
	}

	fx::Result<double, SaveError> readF64() noexcept {
		auto r = readU64();
		if ( !r )
			return fx::Result<double, SaveError>::failure( r.error() );
		return fx::Result<double, SaveError>::success( std::bit_cast<double>( r.value() ) );
	}

	fx::Result<Uuid, SaveError> readUuid() noexcept {
		if ( cursor + 16 > src.size() )
			return fx::Result<Uuid, SaveError>::failure( SaveError::Truncated );
		Uuid u{};
		std::memcpy( u.bytes.data(), src.data() + cursor, 16 );
		cursor += 16;
		return fx::Result<Uuid, SaveError>::success( u );
	}

	fx::Result<std::span<const uint8_t>, SaveError> readSlice( size_t n ) noexcept {
		if ( n > src.size() - cursor )
			return fx::Result<std::span<const uint8_t>, SaveError>::failure( SaveError::Truncated );
		auto out = src.subspan( cursor, n );
		cursor += n;
		return fx::Result<std::span<const uint8_t>, SaveError>::success( out );
	}

	fx::Result<std::string, SaveError> readString() {
		auto len = readU32();
		if ( !len )
			return fx::Result<std::string, SaveError>::failure( len.error() );
		auto slice = readSlice( size_t( len.value() ) );
		if ( !slice )
			return fx::Result<std::string, SaveError>::failure( slice.error() );
		const auto s = slice.value();
		return fx::Result<std::string, SaveError>::success(
			std::string( reinterpret_cast<const char*>( s.data() ), s.size() ) );
	}
};

// ============================================================================
// Versioned Binary Save Archive (64-Byte Header + CRC32-Verified Chunks)
// ============================================================================

struct SaveArchiveHeader {
	uint32_t magic = kSaveArchiveMagic;
	uint32_t schemaVersion = 1u;
	uint32_t headerBytes = 64u;
	uint32_t chunkCount = 0u;
	uint64_t worldSeed = 0u;
	uint64_t buildHash = 0u;
	uint64_t simTick = 0u;
	uint64_t payloadBytes = 0u;
	uint64_t stateDigest = 0u;
	uint32_t flags = 0u;
	uint32_t crc32 = 0u; // Hardware IEEE-802.3 CRC32 over entire archive with crc32==0
};
static_assert( sizeof( SaveArchiveHeader ) == 64 );

struct SaveChunkHeader {
	uint32_t tag = 0u;
	uint32_t chunkVersion = 1u;
	uint32_t byteSize = 0u;
	uint32_t crc32 = 0u; // Per-chunk hardware IEEE-802.3 CRC32
};
static_assert( sizeof( SaveChunkHeader ) == 16 );

struct SaveChunkView {
	uint32_t tag = 0u;
	uint32_t chunkVersion = 1u;
	uint32_t crc32 = 0u;
	std::span<const uint8_t> payload{};
};

struct SaveArchiveView {
	SaveArchiveHeader header{};
	std::vector<SaveChunkView> chunks;

	const SaveChunkView* findChunk( uint32_t tag ) const noexcept {
		for ( const auto& c : chunks )
			if ( c.tag == tag )
				return &c;
		return nullptr;
	}
};

class SaveArchiveWriter {
	struct PendingChunk {
		uint32_t tag = 0u;
		uint32_t version = 1u;
		std::vector<uint8_t> payload;
	};

	SaveArchiveHeader header{};
	std::vector<PendingChunk> chunks;

public:
	SaveArchiveWriter() = default;

	explicit SaveArchiveWriter( uint32_t schemaVersion, uint64_t worldSeed = 0u, uint64_t buildHash = 0u,
								uint64_t simTick = 0u, uint64_t stateDigest = 0u,
								uint32_t flags = 0u ) noexcept {
		reset( schemaVersion, worldSeed, buildHash, simTick, stateDigest, flags );
	}

	void reset( uint32_t schemaVersion, uint64_t worldSeed = 0u, uint64_t buildHash = 0u, uint64_t simTick = 0u,
				uint64_t stateDigest = 0u, uint32_t flags = 0u ) noexcept {
		header = SaveArchiveHeader{};
		header.schemaVersion = schemaVersion;
		header.worldSeed = worldSeed;
		header.buildHash = buildHash;
		header.simTick = simTick;
		header.stateDigest = stateDigest;
		header.flags = flags;
		chunks.clear();
	}

	void addChunk( uint32_t tag, uint32_t chunkVersion, std::span<const uint8_t> payload ) {
		PendingChunk pc{};
		pc.tag = tag;
		pc.version = chunkVersion;
		pc.payload.assign( payload.begin(), payload.end() );
		chunks.push_back( std::move( pc ) );
	}

	std::vector<uint8_t> finalize() const {
		uint64_t payloadBytes = 0;
		for ( const auto& c : chunks )
			payloadBytes += sizeof( SaveChunkHeader ) + c.payload.size();

		SaveArchiveHeader hdr = header;
		hdr.magic = kSaveArchiveMagic;
		hdr.headerBytes = uint32_t( sizeof( SaveArchiveHeader ) );
		hdr.chunkCount = uint32_t( chunks.size() );
		hdr.payloadBytes = payloadBytes;
		hdr.crc32 = 0u;

		BinaryWriter out;
		out.reserve( sizeof( SaveArchiveHeader ) + size_t( payloadBytes ) );

		// Write explicit little-endian header fields (zero host-padding dependence).
		out.writeU32( hdr.magic );
		out.writeU32( hdr.schemaVersion );
		out.writeU32( hdr.headerBytes );
		out.writeU32( hdr.chunkCount );
		out.writeU64( hdr.worldSeed );
		out.writeU64( hdr.buildHash );
		out.writeU64( hdr.simTick );
		out.writeU64( hdr.payloadBytes );
		out.writeU64( hdr.stateDigest );
		out.writeU32( hdr.flags );
		out.writeU32( 0u ); // CRC placeholder at byte offset 60..63

		for ( const auto& c : chunks ) {
			const uint32_t chunkCrc = resources::checksum( c.payload );
			out.writeU32( c.tag );
			out.writeU32( c.version );
			out.writeU32( uint32_t( c.payload.size() ) );
			out.writeU32( chunkCrc );
			out.writeRaw( c.payload );
		}

		std::vector<uint8_t> bytes = out.takeBytes();
		// Compute hardware IEEE-802.3 CRC32 over full archive (bytes[60..63] are 0).
		const uint32_t fullCrc = resources::checksum( bytes );
		for ( int i = 0; i < 4; ++i )
			bytes[60u + size_t( i )] = uint8_t( ( fullCrc >> ( i * 8 ) ) & 0xFFu );
		return bytes;
	}
};

class SaveArchiveReader {
public:
	// Strictly validates header, exact length, full-file hardware CRC32, AND every per-chunk CRC32!
	static fx::Result<SaveArchiveView, SaveError> parseAndVerify( std::span<const uint8_t> bytes ) {
		if ( bytes.size() < sizeof( SaveArchiveHeader ) )
			return fx::Result<SaveArchiveView, SaveError>::failure( SaveError::Truncated );

		BinaryReader rd( bytes );
		SaveArchiveHeader hdr{};
		hdr.magic = rd.readU32().value();
		if ( hdr.magic != kSaveArchiveMagic )
			return fx::Result<SaveArchiveView, SaveError>::failure( SaveError::InvalidMagic );

		hdr.schemaVersion = rd.readU32().value();
		hdr.headerBytes = rd.readU32().value();
		hdr.chunkCount = rd.readU32().value();
		hdr.worldSeed = rd.readU64().value();
		hdr.buildHash = rd.readU64().value();
		hdr.simTick = rd.readU64().value();
		hdr.payloadBytes = rd.readU64().value();
		hdr.stateDigest = rd.readU64().value();
		hdr.flags = rd.readU32().value();
		hdr.crc32 = rd.readU32().value();

		if ( hdr.headerBytes != sizeof( SaveArchiveHeader ) )
			return fx::Result<SaveArchiveView, SaveError>::failure( SaveError::InvalidHeader );
		if ( hdr.payloadBytes != uint64_t( bytes.size() - sizeof( SaveArchiveHeader ) ) )
			return fx::Result<SaveArchiveView, SaveError>::failure( SaveError::Truncated );
		if ( uint64_t( hdr.chunkCount ) * sizeof( SaveChunkHeader ) > hdr.payloadBytes )
			return fx::Result<SaveArchiveView, SaveError>::failure( SaveError::CorruptChunk );

		// Zero-copy 3-span hardware CRC32 verification (crc32 field at bytes[60..63] treated as 0).
		static constexpr uint32_t kZeroCrc = 0u;
		uint32_t computedCrc = 0u;
		computedCrc = resources::checksumUpdate( computedCrc, bytes.data(), 60u );
		computedCrc = resources::checksumUpdate( computedCrc, &kZeroCrc, sizeof( kZeroCrc ) );
		if ( bytes.size() > 64u )
			computedCrc = resources::checksumUpdate( computedCrc, bytes.data() + 64u, bytes.size() - 64u );
		if ( computedCrc != hdr.crc32 )
			return fx::Result<SaveArchiveView, SaveError>::failure( SaveError::ChecksumMismatch );

		SaveArchiveView view{};
		view.header = hdr;
		view.chunks.reserve( hdr.chunkCount );

		for ( uint32_t i = 0; i < hdr.chunkCount; ++i ) {
			auto tag = rd.readU32();
			auto ver = rd.readU32();
			auto sz = rd.readU32();
			auto ccrc = rd.readU32();
			if ( !tag || !ver || !sz || !ccrc )
				return fx::Result<SaveArchiveView, SaveError>::failure( SaveError::Truncated );
			auto payload = rd.readSlice( size_t( sz.value() ) );
			if ( !payload )
				return fx::Result<SaveArchiveView, SaveError>::failure( SaveError::Truncated );
			if ( resources::checksum( payload.value() ) != ccrc.value() )
				return fx::Result<SaveArchiveView, SaveError>::failure( SaveError::ChunkChecksumMismatch );
			view.chunks.push_back( SaveChunkView{ tag.value(), ver.value(), ccrc.value(), payload.value() } );
		}

		if ( !rd.done() )
			return fx::Result<SaveArchiveView, SaveError>::failure( SaveError::CorruptChunk );

		return fx::Result<SaveArchiveView, SaveError>::success( std::move( view ) );
	}
};

// ============================================================================
// Delta-Only Entity Block & DestructionSystem Bitmask Serialization
// ============================================================================

struct SavedEntityRecord {
	uint32_t persistentId = 0;
	uint32_t flags = 0;
	float posCm[3]{};
	float velMps[3]{};
	float health = 100.f;
	uint32_t stateTag = 0;

	bool operator==( const SavedEntityRecord& o ) const noexcept {
		return persistentId == o.persistentId && flags == o.flags && posCm[0] == o.posCm[0] &&
			   posCm[1] == o.posCm[1] && posCm[2] == o.posCm[2] && velMps[0] == o.velMps[0] &&
			   velMps[1] == o.velMps[1] && velMps[2] == o.velMps[2] && health == o.health &&
			   stateTag == o.stateTag;
	}
};

inline constexpr uint8_t kDeltaOpModify = 1u;
inline constexpr uint8_t kDeltaOpRemove = 2u;
inline constexpr uint8_t kDeltaFieldFlags = 1u << 0;
inline constexpr uint8_t kDeltaFieldPos = 1u << 1;
inline constexpr uint8_t kDeltaFieldVel = 1u << 2;
inline constexpr uint8_t kDeltaFieldHealth = 1u << 3;
inline constexpr uint8_t kDeltaFieldState = 1u << 4;

// Encodes ONLY entities added, removed, or modified relative to baseline!
inline std::vector<uint8_t> encodeEntityDelta( std::span<const SavedEntityRecord> baseline,
											   std::span<const SavedEntityRecord> current ) {
	BinaryWriter w;
	auto findById = []( std::span<const SavedEntityRecord> list, uint32_t id ) -> const SavedEntityRecord* {
		for ( const auto& r : list )
			if ( r.persistentId == id )
				return &r;
		return nullptr;
	};

	uint32_t opCount = 0;
	BinaryWriter ops;

	// 1. Added / Modified records
	for ( const auto& cur : current ) {
		const auto* base = findById( baseline, cur.persistentId );
		uint8_t mask = 0;
		if ( !base ) {
			mask = kDeltaFieldFlags | kDeltaFieldPos | kDeltaFieldVel | kDeltaFieldHealth | kDeltaFieldState;
		} else {
			if ( cur.flags != base->flags )
				mask |= kDeltaFieldFlags;
			if ( cur.posCm[0] != base->posCm[0] || cur.posCm[1] != base->posCm[1] ||
				 cur.posCm[2] != base->posCm[2] )
				mask |= kDeltaFieldPos;
			if ( cur.velMps[0] != base->velMps[0] || cur.velMps[1] != base->velMps[1] ||
				 cur.velMps[2] != base->velMps[2] )
				mask |= kDeltaFieldVel;
			if ( cur.health != base->health )
				mask |= kDeltaFieldHealth;
			if ( cur.stateTag != base->stateTag )
				mask |= kDeltaFieldState;
		}
		if ( mask == 0 )
			continue;
		++opCount;
		ops.writeU8( kDeltaOpModify );
		ops.writeU8( mask );
		ops.writeU32( cur.persistentId );
		if ( mask & kDeltaFieldFlags )
			ops.writeU32( cur.flags );
		if ( mask & kDeltaFieldPos ) {
			ops.writeF32( cur.posCm[0] );
			ops.writeF32( cur.posCm[1] );
			ops.writeF32( cur.posCm[2] );
		}
		if ( mask & kDeltaFieldVel ) {
			ops.writeF32( cur.velMps[0] );
			ops.writeF32( cur.velMps[1] );
			ops.writeF32( cur.velMps[2] );
		}
		if ( mask & kDeltaFieldHealth )
			ops.writeF32( cur.health );
		if ( mask & kDeltaFieldState )
			ops.writeU32( cur.stateTag );
	}

	// 2. Removed records
	for ( const auto& base : baseline ) {
		if ( !findById( current, base.persistentId ) ) {
			++opCount;
			ops.writeU8( kDeltaOpRemove );
			ops.writeU8( 0u );
			ops.writeU32( base.persistentId );
		}
	}

	w.writeU32( opCount );
	w.writeRaw( ops.view() );
	return w.takeBytes();
}

inline fx::Result<fx::Unit, SaveError> applyEntityDelta( std::vector<SavedEntityRecord>& stateInOut,
														 std::span<const uint8_t> deltaBytes ) {
	BinaryReader rd( deltaBytes );
	auto opCountRes = rd.readU32();
	if ( !opCountRes )
		return fx::Result<fx::Unit, SaveError>::failure( opCountRes.error() );

	std::vector<SavedEntityRecord> staged = stateInOut;
	for ( uint32_t i = 0; i < opCountRes.value(); ++i ) {
		auto op = rd.readU8();
		auto mask = rd.readU8();
		auto pid = rd.readU32();
		if ( !op || !mask || !pid )
			return fx::Result<fx::Unit, SaveError>::failure( SaveError::Truncated );

		auto it = std::find_if( staged.begin(), staged.end(),
								[&]( const SavedEntityRecord& r ) { return r.persistentId == pid.value(); } );
		if ( op.value() == kDeltaOpRemove ) {
			if ( it != staged.end() )
				staged.erase( it );
			continue;
		}
		if ( op.value() != kDeltaOpModify )
			return fx::Result<fx::Unit, SaveError>::failure( SaveError::CorruptChunk );

		SavedEntityRecord* target = nullptr;
		if ( it == staged.end() ) {
			SavedEntityRecord rec{};
			rec.persistentId = pid.value();
			staged.push_back( rec );
			target = &staged.back();
		} else {
			target = &( *it );
		}

		const uint8_t m = mask.value();
		if ( m & kDeltaFieldFlags ) {
			auto f = rd.readU32();
			if ( !f )
				return fx::Result<fx::Unit, SaveError>::failure( f.error() );
			target->flags = f.value();
		}
		if ( m & kDeltaFieldPos ) {
			for ( int k = 0; k < 3; ++k ) {
				auto v = rd.readFiniteF32();
				if ( !v )
					return fx::Result<fx::Unit, SaveError>::failure( v.error() );
				target->posCm[k] = v.value();
			}
		}
		if ( m & kDeltaFieldVel ) {
			for ( int k = 0; k < 3; ++k ) {
				auto v = rd.readFiniteF32();
				if ( !v )
					return fx::Result<fx::Unit, SaveError>::failure( v.error() );
				target->velMps[k] = v.value();
			}
		}
		if ( m & kDeltaFieldHealth ) {
			auto h = rd.readFiniteF32();
			if ( !h )
				return fx::Result<fx::Unit, SaveError>::failure( h.error() );
			target->health = h.value();
		}
		if ( m & kDeltaFieldState ) {
			auto st = rd.readU32();
			if ( !st )
				return fx::Result<fx::Unit, SaveError>::failure( st.error() );
			target->stateTag = st.value();
		}
	}

	if ( !rd.done() )
		return fx::Result<fx::Unit, SaveError>::failure( SaveError::CorruptChunk );
	stateInOut = std::move( staged );
	return fx::Result<fx::Unit, SaveError>::success( fx::Unit{} );
}

// Compact 1-bit-per-cell / 1-bit-per-bond DestructionSystem state block (~76 B per structure!).
inline std::vector<uint8_t>
encodeDestructionBitmask( const engine::world::destruction::DestructibleStructure& s ) {
	BinaryWriter w;
	w.writeU32( s.id );
	w.writeU32( s.cellCount );
	w.writeU32( s.bondCount );
	w.writeF32( s.currentBreachAreaM2 );

	// 128-bit intact cell mask (2 x uint64_t)
	uint64_t cellWords[2]{ 0u, 0u };
	for ( uint32_t i = 0; i < s.cellCount && i < engine::world::destruction::kMaxStructuralCells; ++i ) {
		if ( s.cells[i].intact() )
			cellWords[i >> 6] |= ( uint64_t( 1 ) << ( i & 63u ) );
	}
	w.writeU64( cellWords[0] );
	w.writeU64( cellWords[1] );

	// 384-bit intact bond mask (6 x uint64_t)
	uint64_t bondWords[6]{};
	for ( uint32_t i = 0; i < s.bondCount && i < engine::world::destruction::kMaxStructuralBonds; ++i ) {
		if ( s.bonds[i].intact() )
			bondWords[i >> 6] |= ( uint64_t( 1 ) << ( i & 63u ) );
	}
	for ( int k = 0; k < 6; ++k )
		w.writeU64( bondWords[k] );

	return w.takeBytes();
}

inline fx::Result<fx::Unit, SaveError>
applyDestructionBitmask( engine::world::destruction::DestructibleStructure& s,
						 std::span<const uint8_t> bytes ) {
	BinaryReader rd( bytes );
	auto sid = rd.readU32();
	auto cCount = rd.readU32();
	auto bCount = rd.readU32();
	auto breach = rd.readFiniteF32();
	if ( !sid || !cCount || !bCount || !breach )
		return fx::Result<fx::Unit, SaveError>::failure( SaveError::Truncated );
	if ( sid.value() != s.id || cCount.value() != s.cellCount || bCount.value() != s.bondCount )
		return fx::Result<fx::Unit, SaveError>::failure( SaveError::CorruptChunk );

	uint64_t cellWords[2]{};
	for ( int k = 0; k < 2; ++k ) {
		auto w = rd.readU64();
		if ( !w )
			return fx::Result<fx::Unit, SaveError>::failure( w.error() );
		cellWords[k] = w.value();
	}
	uint64_t bondWords[6]{};
	for ( int k = 0; k < 6; ++k ) {
		auto w = rd.readU64();
		if ( !w )
			return fx::Result<fx::Unit, SaveError>::failure( w.error() );
		bondWords[k] = w.value();
	}
	if ( !rd.done() )
		return fx::Result<fx::Unit, SaveError>::failure( SaveError::CorruptChunk );

	s.currentBreachAreaM2 = breach.value();
	s.intactCellMask.reset();
	for ( uint32_t i = 0; i < s.cellCount && i < engine::world::destruction::kMaxStructuralCells; ++i ) {
		s.liveAdjMask[i].reset();
		const bool intact = ( ( cellWords[i >> 6] >> ( i & 63u ) ) & 1u ) != 0u;
		if ( intact ) {
			s.cells[i].flags |= engine::world::destruction::cell_flags::kIntact;
			s.intactCellMask.set( i );
		} else {
			s.cells[i].flags &= uint8_t( ~engine::world::destruction::cell_flags::kIntact );
		}
	}
	s.intactBondMask.reset();
	for ( uint32_t i = 0; i < s.bondCount && i < engine::world::destruction::kMaxStructuralBonds; ++i ) {
		const bool intact = ( ( bondWords[i >> 6] >> ( i & 63u ) ) & 1u ) != 0u;
		if ( intact ) {
			s.bonds[i].flags |= engine::world::destruction::bond_flags::kIntact;
			s.intactBondMask.set( i );
			const uint16_t a = s.bonds[i].cellA;
			const uint16_t b = s.bonds[i].cellB;
			if ( a < s.cellCount && b < s.cellCount ) {
				s.liveAdjMask[a].set( b );
				s.liveAdjMask[b].set( a );
			}
		} else {
			s.bonds[i].flags &= uint8_t( ~engine::world::destruction::bond_flags::kIntact );
		}
	}
	return fx::Result<fx::Unit, SaveError>::success( fx::Unit{} );
}

// ============================================================================
// Schema Migration Registry (Deterministic Chained Upgrade v1 -> v2 -> vN)
// ============================================================================

class SchemaMigrationRegistry {
public:
	using MigratorFn = std::function<fx::Result<std::vector<uint8_t>, SaveError>( const SaveArchiveView& )>;

private:
	struct Entry {
		uint32_t fromVer = 0;
		uint32_t toVer = 0;
		MigratorFn fn;
	};
	std::vector<Entry> migrators;
	uint32_t maxMigrationHops_ = SaveReplaySystemConfig{}.maxMigrationHops;

public:
	explicit SchemaMigrationRegistry(
		uint32_t maxMigrationHops = SaveReplaySystemConfig{}.maxMigrationHops ) noexcept
		: maxMigrationHops_( std::max<uint32_t>( 1u, maxMigrationHops ) ) {}

	explicit SchemaMigrationRegistry( const SaveReplaySystemConfig& cfg ) noexcept
		: SchemaMigrationRegistry( cfg.maxMigrationHops ) {}

	[[nodiscard]] uint32_t maxMigrationHops() const noexcept { return maxMigrationHops_; }
	void setMaxMigrationHops( uint32_t hops ) noexcept { maxMigrationHops_ = std::max<uint32_t>( 1u, hops ); }

	bool registerMigrator( uint32_t fromVer, uint32_t toVer, MigratorFn fn ) {
		if ( toVer <= fromVer || !fn )
			return false;
		for ( auto& e : migrators ) {
			if ( e.fromVer == fromVer && e.toVer == toVer ) {
				e.fn = std::move( fn );
				return true;
			}
		}
		migrators.push_back( Entry{ fromVer, toVer, std::move( fn ) } );
		std::sort( migrators.begin(), migrators.end(), []( const Entry& a, const Entry& b ) {
			if ( a.fromVer != b.fromVer )
				return a.fromVer < b.fromVer;
			return a.toVer < b.toVer;
		} );
		return true;
	}

	// Validates source archive CRC32 first, then finds shortest-hop migration path via BFS bounded by
	// `maxMigrationHops` and verifies every intermediate archive step.
	fx::Result<std::vector<uint8_t>, SaveError> migrateToVersion( std::span<const uint8_t> rawArchive,
																  uint32_t targetVersion ) const {
		return migrateToVersion( rawArchive, targetVersion, maxMigrationHops_ );
	}

	fx::Result<std::vector<uint8_t>, SaveError> migrateToVersion( std::span<const uint8_t> rawArchive,
																  uint32_t targetVersion,
																  uint32_t maxMigrationHops ) const {
		auto initial = SaveArchiveReader::parseAndVerify( rawArchive );
		if ( !initial )
			return fx::Result<std::vector<uint8_t>, SaveError>::failure( initial.error() );

		const uint32_t startVer = initial.value().header.schemaVersion;
		if ( startVer > targetVersion )
			return fx::Result<std::vector<uint8_t>, SaveError>::failure( SaveError::UnsupportedVersion );

		std::vector<uint8_t> currentBytes( rawArchive.begin(), rawArchive.end() );
		if ( startVer == targetVersion )
			return fx::Result<std::vector<uint8_t>, SaveError>::success( std::move( currentBytes ) );

		struct BfsNode {
			uint32_t version = 0u;
			uint32_t depth = 0u;
		};
		engine::core::FlatHashMap<uint32_t, const Entry*> parentEdge;
		std::deque<BfsNode> queue;
		parentEdge.insert_or_assign( startVer, nullptr );
		queue.push_back( BfsNode{ startVer, 0u } );

		bool found = false;
		bool hitHopLimit = false;
		while ( !queue.empty() ) {
			const BfsNode cur = queue.front();
			queue.pop_front();
			if ( cur.version == targetVersion ) {
				found = true;
				break;
			}
			for ( const auto& e : migrators ) {
				if ( e.fromVer != cur.version || e.toVer > targetVersion )
					continue;
				if ( cur.depth >= maxMigrationHops ) {
					hitHopLimit = true;
					break;
				}
				if ( parentEdge.findPtr( e.toVer ) != nullptr )
					continue;
				parentEdge.insert_or_assign( e.toVer, &e );
				queue.push_back( BfsNode{ e.toVer, cur.depth + 1u } );
			}
		}

		if ( !found ) {
			return fx::Result<std::vector<uint8_t>, SaveError>::failure(
				hitHopLimit ? SaveError::MigrationFailed : SaveError::MissingMigrator );
		}

		std::vector<const Entry*> steps;
		uint32_t walkVer = targetVersion;
		while ( walkVer != startVer ) {
			const Entry** edgePtr = parentEdge.findPtr( walkVer );
			if ( !edgePtr || *edgePtr == nullptr )
				return fx::Result<std::vector<uint8_t>, SaveError>::failure( SaveError::MigrationFailed );
			steps.push_back( *edgePtr );
			walkVer = ( *edgePtr )->fromVer;
		}
		std::reverse( steps.begin(), steps.end() );

		for ( const Entry* step : steps ) {
			auto parsed = SaveArchiveReader::parseAndVerify( currentBytes );
			if ( !parsed )
				return fx::Result<std::vector<uint8_t>, SaveError>::failure( parsed.error() );

			auto upgraded = step->fn( parsed.value() );
			if ( !upgraded )
				return fx::Result<std::vector<uint8_t>, SaveError>::failure( upgraded.error() );

			auto verified = SaveArchiveReader::parseAndVerify( upgraded.value() );
			if ( !verified )
				return fx::Result<std::vector<uint8_t>, SaveError>::failure( verified.error() );
			if ( verified.value().header.schemaVersion != step->toVer )
				return fx::Result<std::vector<uint8_t>, SaveError>::failure( SaveError::MigrationFailed );

			currentBytes = std::move( upgraded ).value();
		}
		return fx::Result<std::vector<uint8_t>, SaveError>::success( std::move( currentBytes ) );
	}
};

// ============================================================================
// Deterministic Ring-Buffered Input/Keyframe Record/Replay & Time-Scrubbing
// ZERO per-tick heap allocations during live recording AND deterministic scrub!
// ============================================================================

struct QuantizedInputFrame {
	uint32_t tick = 0;
	uint32_t actionMask = 0;
	int16_t moveX = 0;
	int16_t moveY = 0;
	int16_t lookX = 0;
	int16_t lookY = 0;

	static int16_t quantizeAxis( float v ) noexcept {
		const float c = std::clamp( v, -1.f, 1.f );
		return int16_t( std::clamp( std::lround( c * 32767.f ), -32767L, 32767L ) );
	}

	static float dequantizeAxis( int16_t q ) noexcept { return float( q ) * ( 1.f / 32767.f ); }

	static QuantizedInputFrame make( uint32_t tickNum, uint32_t actions, float mx, float my, float lx = 0.f,
									 float ly = 0.f ) noexcept {
		return QuantizedInputFrame{
			tickNum, actions, quantizeAxis( mx ), quantizeAxis( my ), quantizeAxis( lx ), quantizeAxis( ly ),
		};
	}
};
static_assert( sizeof( QuantizedInputFrame ) == 16 && std::is_trivially_copyable_v<QuantizedInputFrame> );

struct ScrubReport {
	uint32_t keyframeTick = 0;
	uint32_t targetTick = 0;
	uint32_t ticksReplayed = 0;
	uint64_t expectedDigest = 0;
	uint64_t actualDigest = 0;
};

class TimeScrubRing {
	struct InputSlot {
		QuantizedInputFrame frame{};
		uint64_t stateDigest = 0;
		bool valid = false;
	};

	struct KeyframeMeta {
		uint32_t tick = 0;
		uint32_t byteSize = 0;
		uint64_t stateDigest = 0;
		uint32_t crc32 = 0;
		bool valid = false;
	};

	uint32_t maxInputTicks = 0;
	uint32_t inputMask = 0;
	uint32_t maxKeyframes = 0;
	uint32_t maxKeyframeBytes = 0;

	std::vector<InputSlot> inputRing;
	std::vector<KeyframeMeta> keyframeMeta;
	std::vector<uint8_t> keyframeArena; // Contiguous flat arena: [slot * maxKeyframeBytes]

	uint32_t nextKeyframeSlot = 0;
	uint32_t latestTickRecorded = 0;
	uint64_t totalTicksRecorded = 0;
	bool hasAnyTick = false;

public:
	explicit TimeScrubRing( const SaveReplaySystemConfig& cfg )
		: TimeScrubRing( cfg.inputRingCapacityPow2, cfg.keyframeCapacity, cfg.maxKeyframeBytes ) {}

	// Pre-allocates all ring buffers once at initialization -> 0 heap allocs per tick!
	explicit TimeScrubRing( uint32_t inputCapacityPow2 = 4096u, uint32_t keyframeCapacity = 64u,
							uint32_t keyframeMaxBytes = 4096u ) {
		const uint32_t cap = std::bit_ceil( std::max<uint32_t>( 16u, inputCapacityPow2 ) );
		maxInputTicks = cap;
		inputMask = cap - 1u;
		maxKeyframes = std::max<uint32_t>( 2u, keyframeCapacity );
		maxKeyframeBytes = std::max<uint32_t>( 64u, keyframeMaxBytes );

		inputRing.resize( maxInputTicks );
		keyframeMeta.resize( maxKeyframes );
		keyframeArena.resize( size_t( maxKeyframes ) * size_t( maxKeyframeBytes ) );
	}

	void clear() noexcept {
		for ( auto& s : inputRing )
			s.valid = false;
		for ( auto& k : keyframeMeta )
			k.valid = false;
		nextKeyframeSlot = 0;
		latestTickRecorded = 0;
		totalTicksRecorded = 0;
		hasAnyTick = false;
	}

	uint32_t latestTick() const noexcept { return latestTickRecorded; }
	uint32_t oldestAvailableTick() const noexcept {
		if ( !hasAnyTick )
			return 0u;
		return ( totalTicksRecorded > maxInputTicks ) ? ( latestTickRecorded - ( maxInputTicks - 1u ) ) : 0u;
	}

	// Zero-allocation per-tick input & state digest capture.
	void recordTick( const QuantizedInputFrame& frame, uint64_t stateDigest ) noexcept {
		auto& slot = inputRing[frame.tick & inputMask];
		slot.frame = frame;
		slot.stateDigest = stateDigest;
		slot.valid = true;
		latestTickRecorded = frame.tick;
		++totalTicksRecorded;
		hasAnyTick = true;
	}

	// Zero-allocation periodic binary keyframe snapshot capture.
	fx::Result<fx::Unit, SaveError> recordKeyframe( uint32_t tick, std::span<const uint8_t> stateBytes,
													uint64_t stateDigest ) noexcept {
		if ( stateBytes.size() > maxKeyframeBytes )
			return fx::Result<fx::Unit, SaveError>::failure( SaveError::BufferOverflow );

		const uint32_t slot = nextKeyframeSlot;
		nextKeyframeSlot = ( nextKeyframeSlot + 1u ) % maxKeyframes;

		uint8_t* dst = keyframeArena.data() + size_t( slot ) * size_t( maxKeyframeBytes );
		if ( !stateBytes.empty() )
			std::memcpy( dst, stateBytes.data(), stateBytes.size() );

		auto& meta = keyframeMeta[slot];
		meta.tick = tick;
		meta.byteSize = uint32_t( stateBytes.size() );
		meta.stateDigest = stateDigest;
		meta.crc32 = resources::checksum( stateBytes );
		meta.valid = true;
		return fx::Result<fx::Unit, SaveError>::success( fx::Unit{} );
	}

	// Direct read/mutate helper (for negative-control tamper testing or inspection).
	QuantizedInputFrame* findInputMutable( uint32_t tick ) noexcept {
		auto& slot = inputRing[tick & inputMask];
		if ( !slot.valid || slot.frame.tick != tick )
			return nullptr;
		return &slot.frame;
	}

	const InputSlot* findSlot( uint32_t tick ) const noexcept {
		const auto& slot = inputRing[tick & inputMask];
		if ( !slot.valid || slot.frame.tick != tick )
			return nullptr;
		return &slot;
	}

	// Instant deterministic time-scrub to any past tick `targetTick` (ZERO heap allocations!):
	//   1. Locates nearest valid keyframe with `kf.tick <= targetTick`
	//   2. Verifies keyframe hardware CRC32 and calls `restoreFn(keyframeSpan)`
	//   3. Replays exact recorded input ticks `kf.tick + 1 .. targetTick` via `stepFn(frame)`
	//   4. Verifies `digestFn() == recordedDigest[targetTick]` bitwise!
	template <class RestoreFn, class StepFn, class DigestFn>
	fx::Result<ScrubReport, SaveError> scrubToTick( uint32_t targetTick, RestoreFn&& restoreFn, StepFn&& stepFn,
													DigestFn&& digestFn ) const noexcept {
		if ( !hasAnyTick )
			return fx::Result<ScrubReport, SaveError>::failure( SaveError::ReplayTickOutOfBounds );
		const auto* targetSlot = findSlot( targetTick );
		if ( !targetSlot )
			return fx::Result<ScrubReport, SaveError>::failure( SaveError::ReplayTickOutOfBounds );

		// Find nearest valid keyframe with kf.tick <= targetTick.
		uint32_t bestKfSlot = UINT32_MAX;
		uint32_t bestKfTick = 0;
		for ( uint32_t i = 0; i < maxKeyframes; ++i ) {
			const auto& km = keyframeMeta[i];
			if ( !km.valid || km.tick > targetTick )
				continue;
			if ( bestKfSlot == UINT32_MAX || km.tick > bestKfTick ) {
				bestKfSlot = i;
				bestKfTick = km.tick;
			}
		}
		if ( bestKfSlot == UINT32_MAX )
			return fx::Result<ScrubReport, SaveError>::failure( SaveError::NoKeyframeAvailable );

		// Ensure every intermediate input tick (bestKfTick + 1 .. targetTick) is live in the ring.
		for ( uint32_t t = bestKfTick + 1u; t <= targetTick; ++t ) {
			if ( !findSlot( t ) )
				return fx::Result<ScrubReport, SaveError>::failure( SaveError::ReplayTickOutOfBounds );
		}

		const auto& km = keyframeMeta[bestKfSlot];
		const uint8_t* kfPtr = keyframeArena.data() + size_t( bestKfSlot ) * size_t( maxKeyframeBytes );
		const std::span<const uint8_t> kfSpan( kfPtr, km.byteSize );
		if ( resources::checksum( kfSpan ) != km.crc32 )
			return fx::Result<ScrubReport, SaveError>::failure( SaveError::ChecksumMismatch );

		if ( !restoreFn( kfSpan ) )
			return fx::Result<ScrubReport, SaveError>::failure( SaveError::RestoreFailed );

		uint32_t replayed = 0;
		for ( uint32_t t = bestKfTick + 1u; t <= targetTick; ++t ) {
			const auto* s = findSlot( t );
			if ( !s )
				return fx::Result<ScrubReport, SaveError>::failure( SaveError::ReplayTickOutOfBounds );
			stepFn( s->frame );
			++replayed;
		}

		const uint64_t actual = digestFn();
		if ( actual != targetSlot->stateDigest )
			return fx::Result<ScrubReport, SaveError>::failure( SaveError::DigestMismatch );

		return fx::Result<ScrubReport, SaveError>::success(
			ScrubReport{ bestKfTick, targetTick, replayed, targetSlot->stateDigest, actual } );
	}

	// Export live ring window into a CRC32-sealed binary SaveArchive!
	std::vector<uint8_t> exportReplayArchive( uint64_t worldSeed, uint64_t buildHash ) const {
		BinaryWriter w;
		uint32_t validInputs = 0;
		for ( const auto& s : inputRing )
			if ( s.valid )
				++validInputs;
		uint32_t validKfs = 0;
		for ( const auto& k : keyframeMeta )
			if ( k.valid )
				++validKfs;

		w.writeU32( validInputs );
		for ( const auto& s : inputRing ) {
			if ( !s.valid )
				continue;
			w.writeU32( s.frame.tick );
			w.writeU32( s.frame.actionMask );
			w.writeI16( s.frame.moveX );
			w.writeI16( s.frame.moveY );
			w.writeI16( s.frame.lookX );
			w.writeI16( s.frame.lookY );
			w.writeU64( s.stateDigest );
		}

		w.writeU32( validKfs );
		for ( uint32_t i = 0; i < maxKeyframes; ++i ) {
			const auto& k = keyframeMeta[i];
			if ( !k.valid )
				continue;
			w.writeU32( k.tick );
			w.writeU32( k.byteSize );
			w.writeU64( k.stateDigest );
			const uint8_t* ptr = keyframeArena.data() + size_t( i ) * size_t( maxKeyframeBytes );
			w.writeRaw( std::span<const uint8_t>( ptr, k.byteSize ) );
		}

		SaveArchiveWriter arch( 1u, worldSeed, buildHash, latestTickRecorded, 0u, kSaveFlagReplayStream );
		arch.addChunk( kTagReplayData, 1u, w.view() );
		return arch.finalize();
	}

	fx::Result<fx::Unit, SaveError> importReplayArchive( std::span<const uint8_t> archiveBytes ) {
		auto parsed = SaveArchiveReader::parseAndVerify( archiveBytes );
		if ( !parsed )
			return fx::Result<fx::Unit, SaveError>::failure( parsed.error() );
		const auto* chunk = parsed.value().findChunk( kTagReplayData );
		if ( !chunk )
			return fx::Result<fx::Unit, SaveError>::failure( SaveError::CorruptChunk );

		// Fully parse and validate all inputs and keyframes BEFORE mutating live ring state.
		BinaryReader rd( chunk->payload );
		auto inCount = rd.readU32();
		if ( !inCount )
			return fx::Result<fx::Unit, SaveError>::failure( inCount.error() );
		if ( uint64_t( inCount.value() ) * 24ull > rd.remaining() )
			return fx::Result<fx::Unit, SaveError>::failure( SaveError::Truncated );

		struct StagedInput {
			QuantizedInputFrame frame{};
			uint64_t digest = 0u;
		};
		struct StagedKeyframe {
			uint32_t tick = 0u;
			uint64_t digest = 0u;
			std::span<const uint8_t> bytes{};
		};

		std::vector<StagedInput> stagedInputs;
		stagedInputs.reserve( inCount.value() );
		uint32_t maxTickSeen = 0u;
		for ( uint32_t i = 0; i < inCount.value(); ++i ) {
			auto tk = rd.readU32();
			auto am = rd.readU32();
			auto mx = rd.readI16();
			auto my = rd.readI16();
			auto lx = rd.readI16();
			auto ly = rd.readI16();
			auto dg = rd.readU64();
			if ( !tk || !am || !mx || !my || !lx || !ly || !dg )
				return fx::Result<fx::Unit, SaveError>::failure( SaveError::Truncated );
			stagedInputs.push_back( StagedInput{
				QuantizedInputFrame{ tk.value(), am.value(), mx.value(), my.value(), lx.value(), ly.value() },
				dg.value(),
			} );
			if ( tk.value() > maxTickSeen )
				maxTickSeen = tk.value();
		}

		auto kfCount = rd.readU32();
		if ( !kfCount )
			return fx::Result<fx::Unit, SaveError>::failure( kfCount.error() );
		if ( uint64_t( kfCount.value() ) * 16ull > rd.remaining() )
			return fx::Result<fx::Unit, SaveError>::failure( SaveError::Truncated );

		std::vector<StagedKeyframe> stagedKeyframes;
		stagedKeyframes.reserve( kfCount.value() );
		for ( uint32_t i = 0; i < kfCount.value(); ++i ) {
			auto tk = rd.readU32();
			auto sz = rd.readU32();
			auto dg = rd.readU64();
			if ( !tk || !sz || !dg )
				return fx::Result<fx::Unit, SaveError>::failure( SaveError::Truncated );
			if ( sz.value() > maxKeyframeBytes )
				return fx::Result<fx::Unit, SaveError>::failure( SaveError::BufferOverflow );
			auto slice = rd.readSlice( size_t( sz.value() ) );
			if ( !slice )
				return fx::Result<fx::Unit, SaveError>::failure( slice.error() );
			stagedKeyframes.push_back( StagedKeyframe{ tk.value(), dg.value(), slice.value() } );
		}
		if ( !rd.done() )
			return fx::Result<fx::Unit, SaveError>::failure( SaveError::CorruptChunk );

		// Commit validated replay data atomically.
		clear();
		for ( const auto& in : stagedInputs )
			recordTick( in.frame, in.digest );
		if ( hasAnyTick )
			latestTickRecorded = maxTickSeen;
		for ( const auto& kf : stagedKeyframes ) {
			auto kr = recordKeyframe( kf.tick, kf.bytes, kf.digest );
			if ( !kr )
				return kr;
		}
		return fx::Result<fx::Unit, SaveError>::success( fx::Unit{} );
	}
};

} // namespace engine::persistence
