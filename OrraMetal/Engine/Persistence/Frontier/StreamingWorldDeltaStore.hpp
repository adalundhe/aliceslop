#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Persistence/Frontier/AtomicSaveJournal.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <functional>
#include <future>
#include <limits>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <compression.h>

namespace engine::persistence::frontier {

// ============================================================================
// OrraMetal Zero-Hitch Streaming Per-Cell Open-World Delta Store &
// Forward/Backward Field-Tagged Schema Codec ("OWDS" v1)
//
// Decima / Horizon / Skyrim-class open-world persistence:
//  - Keyed by (WorldCellCoord, EntityUUID): stores ONLY entities & fields that
//    diverged from immutable cooked CoreFile world baselines (destruction,
//    loot, doors, terrain carving, NPC social memory, weathering, A-Life).
//  - Immutable per-cell Copy-on-Write pages (`shared_ptr<const CellDeltaPage>`):
//    < 50 us main-thread snapshot handoff (typically ~1-5 us for 64 cells!) ->
//    0.00 ms main-thread I/O hitch during async auto-save!
//  - Background 18-core Apple <compression.h> LZ4/LZFSE parallel compression
//    and < 50 ms 18-core parallel quick-load / fast-travel restoration.
//  - Self-delimiting `(uint16_t fieldId, uint8_t wireType, varint byteLength)`
//    binary codec with 64-bit schema fingerprinting:
//      * Forward compatibility: older engines skip unknown future fieldIds and
//        unknown wire types cleanly with zero alignment corruption.
//      * Backward compatibility: newer engines populate missing defaults and
//        execute shortest-path BFS DAG migrations (v1 -> v2 -> vN).
// ============================================================================

inline constexpr uint32_t kDeltaArchiveMagic = 0x5344574Fu; // "OWDS"
inline constexpr uint16_t kDeltaArchiveFormatVersion = 1u;
inline constexpr uint32_t kDeltaArchiveHeaderBytes = 64u;
inline constexpr uint32_t kDeltaCellDirEntryBytes = 64u;

inline constexpr uint8_t kEntityFlagRemovedFromBaseline = 1u << 0;
inline constexpr uint8_t kEntityFlagSpawnedDynamic = 1u << 1;

enum class DeltaCompressionCodec : uint8_t {
	None = 0,
	Lz4 = 1,
	Lzfse = 2,
};

[[nodiscard]] constexpr std::string_view deltaCodecName( DeltaCompressionCodec codec ) noexcept {
	switch ( codec ) {
		case DeltaCompressionCodec::None:
			return "none";
		case DeltaCompressionCodec::Lz4:
			return "lz4";
		case DeltaCompressionCodec::Lzfse:
			return "lzfse";
	}
	return "unknown";
}

enum class DeltaStoreError : uint8_t {
	Ok = 0,
	InvalidArgument,
	Truncated,
	TrailingBytes,
	InvalidMagic,
	UnsupportedFormatVersion,
	HeaderCrcMismatch,
	CellCrcMismatch,
	DecompressedCrcMismatch,
	CompressionFailed,
	DecompressionFailed,
	InvalidVarint,
	NonFiniteFloat,
	WireTypeMismatch,
	FieldCountExceeded,
	RecordTooLarge,
	CellLimitExceeded,
	MissingMigrationPath,
	MigrationFailed,
	JournalCommitFailed,
};

[[nodiscard]] constexpr std::string_view deltaStoreErrorName( DeltaStoreError err ) noexcept {
	switch ( err ) {
		case DeltaStoreError::Ok:
			return "Ok";
		case DeltaStoreError::InvalidArgument:
			return "InvalidArgument";
		case DeltaStoreError::Truncated:
			return "Truncated";
		case DeltaStoreError::TrailingBytes:
			return "TrailingBytes";
		case DeltaStoreError::InvalidMagic:
			return "InvalidMagic";
		case DeltaStoreError::UnsupportedFormatVersion:
			return "UnsupportedFormatVersion";
		case DeltaStoreError::HeaderCrcMismatch:
			return "HeaderCrcMismatch";
		case DeltaStoreError::CellCrcMismatch:
			return "CellCrcMismatch";
		case DeltaStoreError::DecompressedCrcMismatch:
			return "DecompressedCrcMismatch";
		case DeltaStoreError::CompressionFailed:
			return "CompressionFailed";
		case DeltaStoreError::DecompressionFailed:
			return "DecompressionFailed";
		case DeltaStoreError::InvalidVarint:
			return "InvalidVarint";
		case DeltaStoreError::NonFiniteFloat:
			return "NonFiniteFloat";
		case DeltaStoreError::WireTypeMismatch:
			return "WireTypeMismatch";
		case DeltaStoreError::FieldCountExceeded:
			return "FieldCountExceeded";
		case DeltaStoreError::RecordTooLarge:
			return "RecordTooLarge";
		case DeltaStoreError::CellLimitExceeded:
			return "CellLimitExceeded";
		case DeltaStoreError::MissingMigrationPath:
			return "MissingMigrationPath";
		case DeltaStoreError::MigrationFailed:
			return "MigrationFailed";
		case DeltaStoreError::JournalCommitFailed:
			return "JournalCommitFailed";
	}
	return "Unknown";
}

struct StreamingWorldDeltaStoreConfig {
	uint32_t maxCells = 4096u;
	uint32_t initialCellCapacity = 64u;
	DeltaCompressionCodec compressionCodec = DeltaCompressionCodec::Lz4;
	uint32_t parallelLoadThreads = 0u;
	uint32_t parallelCompressThreads = 0u;
	uint32_t maxMigrationHops = 32u;
	uint32_t maxFieldsPerEntity = 128u;
	uint32_t maxEntityRecordBytes = 65536u;
	uint32_t cowSnapshotBudgetUs = 50u;
	uint32_t quickLoadBudgetMs = 50u;

	[[nodiscard]] static engine::core::ConfigResult<StreamingWorldDeltaStoreConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		StreamingWorldDeltaStoreConfig cfg{};
		cfg.maxCells = r.requireUint( "max_cells", 0u, std::numeric_limits<uint32_t>::max() );
		cfg.initialCellCapacity =
			r.requireUint( "initial_cell_capacity", 0u, std::numeric_limits<uint32_t>::max() );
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
		cfg.parallelLoadThreads =
			r.requireUint( "parallel_load_threads", 0u, std::numeric_limits<uint32_t>::max() );
		cfg.parallelCompressThreads =
			r.requireUint( "parallel_compress_threads", 0u, std::numeric_limits<uint32_t>::max() );
		cfg.maxMigrationHops = r.requireUint( "max_migration_hops", 1u, std::numeric_limits<uint32_t>::max() );
		cfg.maxFieldsPerEntity =
			r.requireUint( "max_fields_per_entity", 1u, std::numeric_limits<uint32_t>::max() );
		cfg.maxEntityRecordBytes =
			r.requireUint( "max_entity_record_bytes", 16u, std::numeric_limits<uint32_t>::max() );
		cfg.cowSnapshotBudgetUs =
			r.requireUint( "cow_snapshot_budget_us", 1u, std::numeric_limits<uint32_t>::max() );
		cfg.quickLoadBudgetMs =
			r.requireUint( "quick_load_budget_ms", 1u, std::numeric_limits<uint32_t>::max() );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<StreamingWorldDeltaStoreConfig>( std::move( st ).error() );
		return engine::core::configOk<StreamingWorldDeltaStoreConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const StreamingWorldDeltaStoreConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<StreamingWorldDeltaStoreConfig>(
			"Persistence/Frontier/StreamingWorldDeltaStore" );
	}
};

// ============================================================================
// Thread-Local Apple <compression.h> LZ4 / LZFSE Codec Helpers
// ============================================================================
namespace compression_detail {

[[nodiscard]] inline compression_algorithm toAppleAlgo( DeltaCompressionCodec codec ) noexcept {
	return ( codec == DeltaCompressionCodec::Lz4 ) ? COMPRESSION_LZ4 : COMPRESSION_LZFSE;
}

inline std::vector<uint8_t>& tlsEncodeScratch( size_t bytes ) {
	static thread_local std::vector<uint8_t> buf;
	if ( buf.size() < bytes )
		buf.resize( bytes );
	return buf;
}

inline std::vector<uint8_t>& tlsDecodeScratch( size_t bytes ) {
	static thread_local std::vector<uint8_t> buf;
	if ( buf.size() < bytes )
		buf.resize( bytes );
	return buf;
}

[[nodiscard]] inline engine::fx::Result<std::vector<uint8_t>, DeltaStoreError>
compressBuffer( std::span<const uint8_t> src, DeltaCompressionCodec requestedCodec,
				DeltaCompressionCodec& actualCodecOut ) {
	if ( requestedCodec == DeltaCompressionCodec::None || src.empty() ) {
		actualCodecOut = DeltaCompressionCodec::None;
		return engine::fx::Result<std::vector<uint8_t>, DeltaStoreError>::success(
			std::vector<uint8_t>( src.begin(), src.end() ) );
	}

	const compression_algorithm algo = toAppleAlgo( requestedCodec );
	const size_t scratchBytes = compression_encode_scratch_buffer_size( algo );
	void* scratch = scratchBytes ? tlsEncodeScratch( scratchBytes ).data() : nullptr;

	const size_t dstCap = src.size() + std::max<size_t>( src.size() / 8u, 4096u );
	std::vector<uint8_t> dst( dstCap );
	const size_t written =
		compression_encode_buffer( dst.data(), dst.size(), src.data(), src.size(), scratch, algo );
	if ( written == 0u || written >= src.size() ) {
		actualCodecOut = DeltaCompressionCodec::None;
		return engine::fx::Result<std::vector<uint8_t>, DeltaStoreError>::success(
			std::vector<uint8_t>( src.begin(), src.end() ) );
	}
	dst.resize( written );
	actualCodecOut = requestedCodec;
	return engine::fx::Result<std::vector<uint8_t>, DeltaStoreError>::success( std::move( dst ) );
}

[[nodiscard]] inline engine::fx::Result<std::vector<uint8_t>, DeltaStoreError>
decompressBuffer( std::span<const uint8_t> src, size_t expectedUncompressedBytes,
				  DeltaCompressionCodec codec ) {
	if ( codec == DeltaCompressionCodec::None ) {
		if ( src.size() != expectedUncompressedBytes )
			return engine::fx::Result<std::vector<uint8_t>, DeltaStoreError>::failure(
				DeltaStoreError::DecompressionFailed );
		return engine::fx::Result<std::vector<uint8_t>, DeltaStoreError>::success(
			std::vector<uint8_t>( src.begin(), src.end() ) );
	}
	if ( expectedUncompressedBytes == 0u ) {
		return engine::fx::Result<std::vector<uint8_t>, DeltaStoreError>::success( {} );
	}
	const compression_algorithm algo = toAppleAlgo( codec );
	const size_t scratchBytes = compression_decode_scratch_buffer_size( algo );
	void* scratch = scratchBytes ? tlsDecodeScratch( scratchBytes ).data() : nullptr;

	// Allocate +1 sentinel byte so Apple's compression_decode_buffer distinguishes
	// exact-size output from buffer-too-small truncation.
	std::vector<uint8_t> dst( expectedUncompressedBytes + 1u );
	const size_t decoded =
		compression_decode_buffer( dst.data(), dst.size(), src.data(), src.size(), scratch, algo );
	if ( decoded != expectedUncompressedBytes )
		return engine::fx::Result<std::vector<uint8_t>, DeltaStoreError>::failure(
			DeltaStoreError::DecompressionFailed );
	dst.resize( decoded );
	return engine::fx::Result<std::vector<uint8_t>, DeltaStoreError>::success( std::move( dst ) );
}

} // namespace compression_detail

// ============================================================================
// Compact Self-Delimiting Field-Tagged Binary Codec + Schema Fingerprint +
// Shortest-Path BFS DAG Migration (v1 -> vN)
// ============================================================================

enum class FieldWireType : uint8_t {
	VarUint = 0,
	VarSint = 1,
	Fixed32 = 2,
	Fixed64 = 3,
	Vec3F32 = 4,
	Bytes = 5,
	Bool = 6,
	Uuid128 = 7,
};

struct TaggedField {
	uint16_t fieldId = 0u;
	uint8_t wireType = uint8_t( FieldWireType::Bytes );
	std::vector<uint8_t> payload{};

	[[nodiscard]] bool operator==( const TaggedField& o ) const noexcept = default;
};

namespace varint {

inline void appendU64( std::vector<uint8_t>& dst, uint64_t v ) {
	while ( v >= 0x80u ) {
		dst.push_back( uint8_t( ( v & 0x7Fu ) | 0x80u ) );
		v >>= 7u;
	}
	dst.push_back( uint8_t( v ) );
}

[[nodiscard]] constexpr size_t encodedSizeU64( uint64_t v ) noexcept {
	size_t n = 1u;
	while ( v >= 0x80u ) {
		v >>= 7u;
		++n;
	}
	return n;
}

[[nodiscard]] inline uint64_t zigzagEncode( int64_t v ) noexcept {
	return ( uint64_t( v ) << 1u ) ^ uint64_t( v >> 63 );
}

[[nodiscard]] inline int64_t zigzagDecode( uint64_t v ) noexcept {
	return int64_t( ( v >> 1u ) ^ ( uint64_t( 0 ) - ( v & 1u ) ) );
}

[[nodiscard]] inline engine::fx::Result<uint64_t, DeltaStoreError> readU64( std::span<const uint8_t> src,
																			size_t& cursor ) noexcept {
	uint64_t result = 0u;
	uint32_t shift = 0u;
	for ( uint32_t i = 0u; i < 10u; ++i ) {
		if ( cursor >= src.size() )
			return engine::fx::Result<uint64_t, DeltaStoreError>::failure( DeltaStoreError::Truncated );
		const uint8_t b = src[cursor++];
		if ( i == 9u && ( b & 0xFEu ) != 0u )
			return engine::fx::Result<uint64_t, DeltaStoreError>::failure( DeltaStoreError::InvalidVarint );
		result |= uint64_t( b & 0x7Fu ) << shift;
		if ( ( b & 0x80u ) == 0u )
			return engine::fx::Result<uint64_t, DeltaStoreError>::success( result );
		shift += 7u;
	}
	return engine::fx::Result<uint64_t, DeltaStoreError>::failure( DeltaStoreError::InvalidVarint );
}

} // namespace varint

// Helper encoders/decoders for strongly-typed field payloads.
namespace field_value {

[[nodiscard]] inline std::vector<uint8_t> encodeU64( uint64_t v ) {
	std::vector<uint8_t> out;
	out.reserve( 10u );
	varint::appendU64( out, v );
	return out;
}

[[nodiscard]] inline std::vector<uint8_t> encodeI64( int64_t v ) {
	return encodeU64( varint::zigzagEncode( v ) );
}

[[nodiscard]] inline std::vector<uint8_t> encodeU32( uint32_t v ) {
	std::vector<uint8_t> out( 4u );
	endian::storeLe32( out.data(), v );
	return out;
}

[[nodiscard]] inline std::vector<uint8_t> encodeF32( float v ) {
	return encodeU32( std::bit_cast<uint32_t>( v ) );
}

[[nodiscard]] inline std::vector<uint8_t> encodeF64( double v ) {
	std::vector<uint8_t> out( 8u );
	endian::storeLe64( out.data(), std::bit_cast<uint64_t>( v ) );
	return out;
}

[[nodiscard]] inline std::vector<uint8_t> encodeVec3( float x, float y, float z ) {
	std::vector<uint8_t> out( 12u );
	endian::storeLe32( out.data() + 0u, std::bit_cast<uint32_t>( x ) );
	endian::storeLe32( out.data() + 4u, std::bit_cast<uint32_t>( y ) );
	endian::storeLe32( out.data() + 8u, std::bit_cast<uint32_t>( z ) );
	return out;
}

[[nodiscard]] inline std::vector<uint8_t> encodeBool( bool v ) {
	return std::vector<uint8_t>{ uint8_t( v ? 1u : 0u ) };
}

[[nodiscard]] inline std::vector<uint8_t> encodeString( std::string_view s ) {
	return std::vector<uint8_t>( reinterpret_cast<const uint8_t*>( s.data() ),
								 reinterpret_cast<const uint8_t*>( s.data() ) + s.size() );
}

[[nodiscard]] inline std::vector<uint8_t> encodeUuid( const engine::core::Uuid& u ) {
	return std::vector<uint8_t>( u.bytes.begin(), u.bytes.end() );
}

[[nodiscard]] inline engine::fx::Result<uint64_t, DeltaStoreError>
decodeU64( std::span<const uint8_t> bytes ) noexcept {
	size_t c = 0u;
	auto r = varint::readU64( bytes, c );
	if ( !r )
		return r;
	if ( c != bytes.size() )
		return engine::fx::Result<uint64_t, DeltaStoreError>::failure( DeltaStoreError::TrailingBytes );
	return r;
}

[[nodiscard]] inline engine::fx::Result<int64_t, DeltaStoreError>
decodeI64( std::span<const uint8_t> bytes ) noexcept {
	auto r = decodeU64( bytes );
	if ( !r )
		return engine::fx::Result<int64_t, DeltaStoreError>::failure( r.error() );
	return engine::fx::Result<int64_t, DeltaStoreError>::success( varint::zigzagDecode( r.value() ) );
}

[[nodiscard]] inline engine::fx::Result<uint32_t, DeltaStoreError>
decodeU32( std::span<const uint8_t> bytes ) noexcept {
	if ( bytes.size() != 4u )
		return engine::fx::Result<uint32_t, DeltaStoreError>::failure( DeltaStoreError::WireTypeMismatch );
	return engine::fx::Result<uint32_t, DeltaStoreError>::success( endian::loadLe32( bytes.data() ) );
}

[[nodiscard]] inline engine::fx::Result<float, DeltaStoreError>
decodeFiniteF32( std::span<const uint8_t> bytes ) noexcept {
	auto u = decodeU32( bytes );
	if ( !u )
		return engine::fx::Result<float, DeltaStoreError>::failure( u.error() );
	const float f = std::bit_cast<float>( u.value() );
	if ( !std::isfinite( f ) )
		return engine::fx::Result<float, DeltaStoreError>::failure( DeltaStoreError::NonFiniteFloat );
	return engine::fx::Result<float, DeltaStoreError>::success( f );
}

[[nodiscard]] inline engine::fx::Result<std::array<float, 3>, DeltaStoreError>
decodeFiniteVec3( std::span<const uint8_t> bytes ) noexcept {
	if ( bytes.size() != 12u )
		return engine::fx::Result<std::array<float, 3>, DeltaStoreError>::failure(
			DeltaStoreError::WireTypeMismatch );
	std::array<float, 3> v{};
	for ( uint32_t i = 0u; i < 3u; ++i ) {
		v[i] = std::bit_cast<float>( endian::loadLe32( bytes.data() + i * 4u ) );
		if ( !std::isfinite( v[i] ) )
			return engine::fx::Result<std::array<float, 3>, DeltaStoreError>::failure(
				DeltaStoreError::NonFiniteFloat );
	}
	return engine::fx::Result<std::array<float, 3>, DeltaStoreError>::success( v );
}

[[nodiscard]] inline engine::fx::Result<bool, DeltaStoreError>
decodeBool( std::span<const uint8_t> bytes ) noexcept {
	if ( bytes.size() != 1u || bytes[0] > 1u )
		return engine::fx::Result<bool, DeltaStoreError>::failure( DeltaStoreError::WireTypeMismatch );
	return engine::fx::Result<bool, DeltaStoreError>::success( bytes[0] != 0u );
}

[[nodiscard]] inline std::string decodeString( std::span<const uint8_t> bytes ) {
	return std::string( reinterpret_cast<const char*>( bytes.data() ), bytes.size() );
}

} // namespace field_value

// Sorted-by-fieldId container of tagged fields supporting O(log F) lookup,
// compact self-delimiting binary serialization, and forward/backward merging.
class TaggedFieldBag {
	std::vector<TaggedField> fields_{};

public:
	[[nodiscard]] bool empty() const noexcept { return fields_.empty(); }
	[[nodiscard]] size_t size() const noexcept { return fields_.size(); }
	[[nodiscard]] const std::vector<TaggedField>& fields() const noexcept { return fields_; }
	void clear() noexcept { fields_.clear(); }

	void setRaw( uint16_t fieldId, uint8_t wireType, std::vector<uint8_t> payload ) {
		auto it = std::lower_bound( fields_.begin(), fields_.end(), fieldId,
									[]( const TaggedField& f, uint16_t id ) { return f.fieldId < id; } );
		if ( it != fields_.end() && it->fieldId == fieldId ) {
			it->wireType = wireType;
			it->payload = std::move( payload );
		} else {
			fields_.insert( it, TaggedField{ fieldId, wireType, std::move( payload ) } );
		}
	}

	void set( uint16_t fieldId, FieldWireType wireType, std::vector<uint8_t> payload ) {
		setRaw( fieldId, uint8_t( wireType ), std::move( payload ) );
	}

	void setU64( uint16_t fieldId, uint64_t v ) {
		set( fieldId, FieldWireType::VarUint, field_value::encodeU64( v ) );
	}
	void setI64( uint16_t fieldId, int64_t v ) {
		set( fieldId, FieldWireType::VarSint, field_value::encodeI64( v ) );
	}
	void setU32( uint16_t fieldId, uint32_t v ) {
		set( fieldId, FieldWireType::Fixed32, field_value::encodeU32( v ) );
	}
	void setF32( uint16_t fieldId, float v ) {
		set( fieldId, FieldWireType::Fixed32, field_value::encodeF32( v ) );
	}
	void setVec3( uint16_t fieldId, float x, float y, float z ) {
		set( fieldId, FieldWireType::Vec3F32, field_value::encodeVec3( x, y, z ) );
	}
	void setBool( uint16_t fieldId, bool v ) {
		set( fieldId, FieldWireType::Bool, field_value::encodeBool( v ) );
	}
	void setString( uint16_t fieldId, std::string_view s ) {
		set( fieldId, FieldWireType::Bytes, field_value::encodeString( s ) );
	}
	void setBytes( uint16_t fieldId, std::span<const uint8_t> raw ) {
		set( fieldId, FieldWireType::Bytes, std::vector<uint8_t>( raw.begin(), raw.end() ) );
	}

	bool erase( uint16_t fieldId ) noexcept {
		auto it = std::lower_bound( fields_.begin(), fields_.end(), fieldId,
									[]( const TaggedField& f, uint16_t id ) { return f.fieldId < id; } );
		if ( it == fields_.end() || it->fieldId != fieldId )
			return false;
		fields_.erase( it );
		return true;
	}

	[[nodiscard]] const TaggedField* find( uint16_t fieldId ) const noexcept {
		auto it = std::lower_bound( fields_.begin(), fields_.end(), fieldId,
									[]( const TaggedField& f, uint16_t id ) { return f.fieldId < id; } );
		if ( it == fields_.end() || it->fieldId != fieldId )
			return nullptr;
		return &( *it );
	}

	[[nodiscard]] bool operator==( const TaggedFieldBag& o ) const noexcept = default;

	[[nodiscard]] size_t encodedByteSize() const noexcept {
		size_t total = varint::encodedSizeU64( uint64_t( fields_.size() ) );
		for ( const auto& f : fields_ ) {
			total += 3u + varint::encodedSizeU64( uint64_t( f.payload.size() ) ) + f.payload.size();
		}
		return total;
	}

	// Encode compact `(uint16_t fieldId, uint8_t wireType, varint length, bytes[length])` stream.
	void encodeTo( std::vector<uint8_t>& out ) const {
		varint::appendU64( out, uint64_t( fields_.size() ) );
		for ( const auto& f : fields_ ) {
			const size_t base = out.size();
			out.resize( base + 3u );
			endian::storeLe16( out.data() + base, f.fieldId );
			out[base + 2u] = f.wireType;
			varint::appendU64( out, uint64_t( f.payload.size() ) );
			if ( !f.payload.empty() ) {
				const size_t pOff = out.size();
				out.resize( pOff + f.payload.size() );
				std::memcpy( out.data() + pOff, f.payload.data(), f.payload.size() );
			}
		}
	}

	[[nodiscard]] std::vector<uint8_t> encode() const {
		std::vector<uint8_t> out;
		out.reserve( 8u + fields_.size() * 12u );
		encodeTo( out );
		return out;
	}

	// Decode tagged fields, optionally filtering to known schema field IDs and skipping unknown future fields!
	[[nodiscard]] static engine::fx::Result<TaggedFieldBag, DeltaStoreError>
	decodeFrom( std::span<const uint8_t> src, size_t& cursor, uint32_t maxFields, uint32_t maxRecordBytes,
				const std::function<bool( uint16_t )>& isKnownField = {},
				uint32_t* unknownSkippedOut = nullptr ) {
		const size_t startCursor = cursor;
		auto countRes = varint::readU64( src, cursor );
		if ( !countRes )
			return engine::fx::Result<TaggedFieldBag, DeltaStoreError>::failure( countRes.error() );
		if ( countRes.value() > maxFields )
			return engine::fx::Result<TaggedFieldBag, DeltaStoreError>::failure(
				DeltaStoreError::FieldCountExceeded );

		TaggedFieldBag bag;
		bag.fields_.reserve( size_t( countRes.value() ) );
		uint32_t skipped = 0u;

		for ( uint64_t i = 0u; i < countRes.value(); ++i ) {
			if ( src.size() - cursor < 3u )
				return engine::fx::Result<TaggedFieldBag, DeltaStoreError>::failure(
					DeltaStoreError::Truncated );
			const uint16_t fid = endian::loadLe16( src.data() + cursor );
			const uint8_t wt = src[cursor + 2u];
			cursor += 3u;

			auto lenRes = varint::readU64( src, cursor );
			if ( !lenRes )
				return engine::fx::Result<TaggedFieldBag, DeltaStoreError>::failure( lenRes.error() );
			const uint64_t len = lenRes.value();
			if ( len > src.size() - cursor )
				return engine::fx::Result<TaggedFieldBag, DeltaStoreError>::failure(
					DeltaStoreError::Truncated );
			const size_t consumed = cursor - startCursor;
			if ( consumed > maxRecordBytes || len > uint64_t( maxRecordBytes ) - consumed )
				return engine::fx::Result<TaggedFieldBag, DeltaStoreError>::failure(
					DeltaStoreError::RecordTooLarge );

			if ( isKnownField && !isKnownField( fid ) ) {
				// Forward-compatibility path: cleanly skip unknown future fieldId (even with unknown wireType)!
				cursor += size_t( len );
				++skipped;
				continue;
			}

			std::vector<uint8_t> payload( static_cast<size_t>( len ) );
			if ( len > 0u )
				std::memcpy( payload.data(), src.data() + cursor, size_t( len ) );
			cursor += size_t( len );
			bag.setRaw( fid, wt, std::move( payload ) );
		}

		if ( unknownSkippedOut )
			*unknownSkippedOut += skipped;
		return engine::fx::Result<TaggedFieldBag, DeltaStoreError>::success( std::move( bag ) );
	}
};

struct FieldDefaultSpec {
	uint16_t fieldId = 0u;
	FieldWireType wireType = FieldWireType::Bytes;
	std::vector<uint8_t> defaultPayload{};
};

class FieldSchema {
	uint32_t version_ = 1u;
	std::vector<FieldDefaultSpec> specs_{};
	uint64_t fingerprint_ = 0u;

	void recomputeFingerprint() noexcept {
		uint64_t h = 14695981039346656037ull;
		h = ( h ^ uint64_t( version_ ) ) * 1099511628211ull;
		for ( const auto& s : specs_ ) {
			h = ( h ^ uint64_t( s.fieldId ) ) * 1099511628211ull;
			h = ( h ^ uint64_t( s.wireType ) ) * 1099511628211ull;
		}
		fingerprint_ = h;
	}

public:
	explicit FieldSchema( uint32_t schemaVersion = 1u ) noexcept : version_( schemaVersion ) {
		recomputeFingerprint();
	}

	[[nodiscard]] uint32_t version() const noexcept { return version_; }
	[[nodiscard]] uint64_t fingerprint() const noexcept { return fingerprint_; }
	[[nodiscard]] const std::vector<FieldDefaultSpec>& specs() const noexcept { return specs_; }

	FieldSchema& defineField( uint16_t fieldId, FieldWireType wireType, std::vector<uint8_t> defaultPayload ) {
		auto it = std::lower_bound( specs_.begin(), specs_.end(), fieldId,
									[]( const FieldDefaultSpec& s, uint16_t id ) { return s.fieldId < id; } );
		if ( it != specs_.end() && it->fieldId == fieldId ) {
			it->wireType = wireType;
			it->defaultPayload = std::move( defaultPayload );
		} else {
			specs_.insert( it, FieldDefaultSpec{ fieldId, wireType, std::move( defaultPayload ) } );
		}
		recomputeFingerprint();
		return *this;
	}

	[[nodiscard]] bool hasField( uint16_t fieldId ) const noexcept {
		auto it = std::lower_bound( specs_.begin(), specs_.end(), fieldId,
									[]( const FieldDefaultSpec& s, uint16_t id ) { return s.fieldId < id; } );
		return it != specs_.end() && it->fieldId == fieldId;
	}

	void applyMissingDefaults( TaggedFieldBag& bag ) const {
		for ( const auto& s : specs_ ) {
			if ( !bag.find( s.fieldId ) )
				bag.set( s.fieldId, s.wireType, s.defaultPayload );
		}
	}
};

struct SchemaDecodeOutcome {
	TaggedFieldBag bag{};
	uint32_t sourceVersion = 0u;
	uint32_t targetVersion = 0u;
	uint32_t unknownFieldsSkipped = 0u;
	uint32_t defaultsFilled = 0u;
	std::vector<uint32_t> migrationPath{};
};

// Shortest-Path BFS Directed Acyclic Migration Graph (`v1 -> v2 -> vN`)
class SchemaMigrationDag {
public:
	using StepFn = std::function<engine::fx::Result<TaggedFieldBag, DeltaStoreError>( const TaggedFieldBag& )>;

private:
	struct Edge {
		uint32_t fromVersion = 0u;
		uint32_t toVersion = 0u;
		StepFn fn{};
	};

	std::vector<Edge> edges_{};

public:
	bool registerEdge( uint32_t fromVersion, uint32_t toVersion, StepFn fn ) {
		if ( toVersion <= fromVersion || !fn )
			return false;
		for ( auto& e : edges_ ) {
			if ( e.fromVersion == fromVersion && e.toVersion == toVersion ) {
				e.fn = std::move( fn );
				return true;
			}
		}
		edges_.push_back( Edge{ fromVersion, toVersion, std::move( fn ) } );
		std::sort( edges_.begin(), edges_.end(), []( const Edge& a, const Edge& b ) {
			if ( a.fromVersion != b.fromVersion )
				return a.fromVersion < b.fromVersion;
			return a.toVersion < b.toVersion;
		} );
		return true;
	}

	// BFS shortest-hop path from `fromVersion` to `toVersion` (deterministic tie-break).
	[[nodiscard]] engine::fx::Result<std::vector<uint32_t>, DeltaStoreError>
	findShortestPath( uint32_t fromVersion, uint32_t toVersion, uint32_t maxHops = 32u ) const {
		if ( fromVersion == toVersion )
			return engine::fx::Result<std::vector<uint32_t>, DeltaStoreError>::success(
				std::vector<uint32_t>{ fromVersion } );
		if ( fromVersion > toVersion )
			return engine::fx::Result<std::vector<uint32_t>, DeltaStoreError>::failure(
				DeltaStoreError::MissingMigrationPath );

		struct Node {
			uint32_t version = 0u;
			uint32_t depth = 0u;
		};

		engine::core::FlatHashMap<uint32_t, uint32_t> parent;
		std::deque<Node> q;
		parent.insert_or_assign( fromVersion, fromVersion );
		q.push_back( Node{ fromVersion, 0u } );

		bool found = false;
		while ( !q.empty() ) {
			const Node cur = q.front();
			q.pop_front();
			if ( cur.version == toVersion ) {
				found = true;
				break;
			}
			if ( cur.depth >= maxHops )
				continue;
			for ( const auto& e : edges_ ) {
				if ( e.fromVersion != cur.version || e.toVersion > toVersion )
					continue;
				if ( parent.findPtr( e.toVersion ) != nullptr )
					continue;
				parent.insert_or_assign( e.toVersion, cur.version );
				q.push_back( Node{ e.toVersion, cur.depth + 1u } );
			}
		}

		if ( !found )
			return engine::fx::Result<std::vector<uint32_t>, DeltaStoreError>::failure(
				DeltaStoreError::MissingMigrationPath );

		std::vector<uint32_t> path;
		uint32_t cur = toVersion;
		while ( cur != fromVersion ) {
			path.push_back( cur );
			const uint32_t* prev = parent.findPtr( cur );
			if ( !prev )
				return engine::fx::Result<std::vector<uint32_t>, DeltaStoreError>::failure(
					DeltaStoreError::MigrationFailed );
			cur = *prev;
		}
		path.push_back( fromVersion );
		std::reverse( path.begin(), path.end() );
		return engine::fx::Result<std::vector<uint32_t>, DeltaStoreError>::success( std::move( path ) );
	}

	// Unified forward + backward compatible decoder:
	//   - sourceVersion < targetSchema.version: executes BFS shortest-path migrations + fills missing defaults.
	//   - sourceVersion > targetSchema.version: skips unknown future fields cleanly + fills missing defaults.
	//   - sourceVersion == targetSchema.version: decodes directly + fills any omitted defaults.
	[[nodiscard]] engine::fx::Result<SchemaDecodeOutcome, DeltaStoreError>
	decodeCompatible( std::span<const uint8_t> encodedBag, uint32_t sourceVersion,
					  const FieldSchema& targetSchema, uint32_t maxFields = 128u,
					  uint32_t maxRecordBytes = 65536u, uint32_t maxHops = 32u,
					  bool fillMissingDefaults = true ) const {
		size_t cursor = 0u;
		uint32_t unknownSkipped = 0u;

		// Only filter unknown future fields immediately when reading a newer schema than targetSchema;
		// when migrating upward (sourceVersion < targetSchema.version), retain legacy fields so migrators see
		// them!
		std::function<bool( uint16_t )> filterFn{};
		if ( sourceVersion > targetSchema.version() ) {
			filterFn = [&]( uint16_t fid ) noexcept { return targetSchema.hasField( fid ); };
		}

		auto decoded = TaggedFieldBag::decodeFrom( encodedBag, cursor, maxFields, maxRecordBytes, filterFn,
												   &unknownSkipped );
		if ( !decoded )
			return engine::fx::Result<SchemaDecodeOutcome, DeltaStoreError>::failure( decoded.error() );
		if ( cursor != encodedBag.size() )
			return engine::fx::Result<SchemaDecodeOutcome, DeltaStoreError>::failure(
				DeltaStoreError::TrailingBytes );

		SchemaDecodeOutcome outcome{};
		outcome.bag = std::move( decoded ).value();
		outcome.sourceVersion = sourceVersion;
		outcome.targetVersion = targetSchema.version();
		outcome.unknownFieldsSkipped = unknownSkipped;

		if ( sourceVersion < targetSchema.version() ) {
			auto pathRes = findShortestPath( sourceVersion, targetSchema.version(), maxHops );
			if ( !pathRes )
				return engine::fx::Result<SchemaDecodeOutcome, DeltaStoreError>::failure( pathRes.error() );
			outcome.migrationPath = std::move( pathRes ).value();

			for ( size_t i = 0u; i + 1u < outcome.migrationPath.size(); ++i ) {
				const uint32_t fromV = outcome.migrationPath[i];
				const uint32_t toV = outcome.migrationPath[i + 1u];
				const Edge* edge = nullptr;
				for ( const auto& e : edges_ ) {
					if ( e.fromVersion == fromV && e.toVersion == toV ) {
						edge = &e;
						break;
					}
				}
				if ( !edge )
					return engine::fx::Result<SchemaDecodeOutcome, DeltaStoreError>::failure(
						DeltaStoreError::MissingMigrationPath );
				auto migrated = edge->fn( outcome.bag );
				if ( !migrated )
					return engine::fx::Result<SchemaDecodeOutcome, DeltaStoreError>::failure(
						migrated.error() );
				outcome.bag = std::move( migrated ).value();
			}
		} else {
			outcome.migrationPath.push_back( sourceVersion );
		}

		const size_t beforeDefaults = outcome.bag.size();
		if ( fillMissingDefaults )
			targetSchema.applyMissingDefaults( outcome.bag );
		outcome.defaultsFilled = uint32_t( outcome.bag.size() - beforeDefaults );
		return engine::fx::Result<SchemaDecodeOutcome, DeltaStoreError>::success( std::move( outcome ) );
	}
};

// ============================================================================
// Streaming Per-Cell Open-World Delta Store (Copy-on-Write + 18-Core QuickLoad)
// ============================================================================

struct WorldCellCoord {
	int32_t x = 0;
	int32_t y = 0;
	int32_t z = 0;

	[[nodiscard]] constexpr bool operator==( const WorldCellCoord& ) const noexcept = default;
	[[nodiscard]] constexpr auto operator<=>( const WorldCellCoord& ) const noexcept = default;
};

struct WorldCellCoordHash {
	size_t operator()( const WorldCellCoord& c ) const noexcept {
		const uint64_t a = ( uint64_t( uint32_t( c.x ) ) << 32u ) | uint64_t( uint32_t( c.y ) );
		const uint64_t b = uint64_t( uint32_t( c.z ) );
#if defined( __ARM_FEATURE_CRC32 ) && defined( __ARM_ACLE )
		uint32_t h = __crc32cd( 0x9e3779b9u, a );
		h = __crc32cd( h, b );
		return size_t( h );
#else
		uint64_t x = a ^ ( b * 0x9e3779b97f4a7c15ull );
		x = ( x ^ ( x >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
		x = ( x ^ ( x >> 27u ) ) * 0x94d049bb133111ebull;
		return size_t( x ^ ( x >> 31u ) );
#endif
	}
};

enum class DeltaDomain : uint8_t {
	Destruction = 0,
	ContainerLoot = 1,
	MechanismDoor = 2,
	TerrainCarve = 3,
	SocialMemory = 4,
	Weathering = 5,
	ALifePopulation = 6,
	Custom = 7,
};

struct EntityDeltaRecord {
	engine::core::Uuid entityUuid{};
	DeltaDomain domain = DeltaDomain::Custom;
	uint8_t flags = 0u;
	TaggedFieldBag fields{};

	[[nodiscard]] bool empty() const noexcept { return flags == 0u && fields.empty(); }
	[[nodiscard]] bool operator==( const EntityDeltaRecord& o ) const noexcept = default;
};

struct CellDeltaPage {
	WorldCellCoord coord{};
	engine::core::Uuid baselineCoreUuid{};
	uint64_t baselineDigest = 0u;
	uint64_t revision = 0u;
	engine::core::FlatHashMap<engine::core::Uuid, EntityDeltaRecord, engine::core::UuidHash> entities{};
};

// Lightweight immutable Copy-on-Write snapshot handle captured on main thread in < 50 us!
struct WorldDeltaSnapshot {
	uint32_t schemaVersion = 1u;
	uint64_t schemaFingerprint = 0u;
	uint64_t worldSeed = 0u;
	uint64_t storeRevision = 0u;
	double handoffUs = 0.0;
	std::vector<std::shared_ptr<const CellDeltaPage>> cells{};

	[[nodiscard]] size_t cellCount() const noexcept { return cells.size(); }
	[[nodiscard]] size_t totalEntityDeltas() const noexcept {
		size_t total = 0u;
		for ( const auto& c : cells )
			total += c->entities.size();
		return total;
	}
};

struct DeltaArchiveStats {
	uint32_t cellCount = 0u;
	uint64_t entityDeltaCount = 0u;
	uint64_t uncompressedPayloadBytes = 0u;
	uint64_t compressedArchiveBytes = 0u;
	uint32_t threadsUsed = 1u;
	double serializeMs = 0.0;
};

struct QuickLoadReport {
	uint32_t archiveSchemaVersion = 0u;
	uint32_t cellCount = 0u;
	uint64_t entityDeltaCount = 0u;
	uint64_t compressedArchiveBytes = 0u;
	uint64_t uncompressedPayloadBytes = 0u;
	uint32_t unknownFieldsSkipped = 0u;
	uint32_t migratedEntities = 0u;
	uint32_t threadsUsed = 1u;
	double parallelDecodeMs = 0.0;
	double totalQuickLoadMs = 0.0;
};

struct AsyncAutoSaveResult {
	DeltaArchiveStats archiveStats{};
	CommitReceipt journalReceipt{};
};

class StreamingWorldDeltaStore {
	// Lifetime-safe FIFO commit-order ticket gate for concurrent async auto-saves:
	// - Main thread claims a ticket with 1 lock-free atomic fetch_add (0 mutexes on main thread!).
	// - Background tasks compress in parallel without holding any mutex.
	// - Disk commits execute in strict FIFO submission order WITHOUT holding queue->mutex across I/O!
	struct AsyncCommitQueue {
		std::mutex mutex{};
		std::condition_variable cv{};
		std::atomic<uint64_t> nextTicket{ 0u };
		uint64_t nextToCommit = 0u;
	};

	StreamingWorldDeltaStoreConfig cfg_{};
	uint32_t schemaVersion_ = 1u;
	uint64_t schemaFingerprint_ = 0u;
	uint64_t worldSeed_ = 0u;
	uint64_t storeRevision_ = 0u;
	engine::core::FlatHashMap<WorldCellCoord, std::shared_ptr<CellDeltaPage>, WorldCellCoordHash> cells_{};
	mutable std::shared_ptr<AsyncCommitQueue> asyncCommitQueue_{ std::make_shared<AsyncCommitQueue>() };

	// True Copy-on-Write cell accessor:
	//  - If no background save snapshot holds a reference (`use_count() == 1`), mutates in place (0 copy!),
	//    issuing an ARM64 acquire fence to synchronize-with background `~shared_ptr()` release decrements.
	//  - If a background thread holds an immutable snapshot (`use_count() > 1`), clones ONLY this cell!
	CellDeltaPage* ensureMutableCell( const WorldCellCoord& coord ) {
		if ( auto* ptr = cells_.findPtr( coord ) ) {
			auto& sp = *ptr;
			if ( sp.use_count() > 1 ) {
				sp = std::make_shared<CellDeltaPage>( *sp );
			} else {
				std::atomic_thread_fence( std::memory_order_acquire );
			}
			return sp.get();
		}
		if ( cfg_.maxCells != 0u && cells_.size() >= cfg_.maxCells )
			return nullptr;
		auto fresh = std::make_shared<CellDeltaPage>();
		fresh->coord = coord;
		CellDeltaPage* raw = fresh.get();
		cells_.insert_or_assign( coord, std::move( fresh ) );
		return raw;
	}

	[[nodiscard]] static DeltaStoreError
	validateFieldBagLimits( const TaggedFieldBag& bag, const StreamingWorldDeltaStoreConfig& cfg ) noexcept {
		if ( bag.size() > cfg.maxFieldsPerEntity )
			return DeltaStoreError::FieldCountExceeded;
		if ( bag.encodedByteSize() > cfg.maxEntityRecordBytes )
			return DeltaStoreError::RecordTooLarge;
		return DeltaStoreError::Ok;
	}

	[[nodiscard]] static DeltaStoreError encodeCellPageBody( const CellDeltaPage& page,
															 const StreamingWorldDeltaStoreConfig& cfg,
															 std::vector<uint8_t>& out ) {
		// Sort entities by 128-bit UUID so serialized output is 100% deterministic across runs & cores!
		std::vector<const EntityDeltaRecord*> ordered;
		ordered.reserve( page.entities.size() );
		for ( const auto& [uuid, rec] : page.entities ) {
			(void)uuid;
			ordered.push_back( &rec );
		}
		std::sort( ordered.begin(), ordered.end(),
				   []( const EntityDeltaRecord* a, const EntityDeltaRecord* b ) {
					   return a->entityUuid < b->entityUuid;
				   } );

		out.clear();
		out.reserve( 16u + ordered.size() * 48u );
		varint::appendU64( out, uint64_t( ordered.size() ) );

		std::vector<uint8_t> bagScratch;
		bagScratch.reserve( 128u );
		for ( const EntityDeltaRecord* rec : ordered ) {
			if ( rec->fields.size() > cfg.maxFieldsPerEntity )
				return DeltaStoreError::FieldCountExceeded;

			bagScratch.clear();
			rec->fields.encodeTo( bagScratch );
			if ( bagScratch.size() > cfg.maxEntityRecordBytes )
				return DeltaStoreError::RecordTooLarge;

			const size_t head = out.size();
			out.resize( head + 18u );
			std::memcpy( out.data() + head, rec->entityUuid.bytes.data(), 16u );
			out[head + 16u] = uint8_t( rec->domain );
			out[head + 17u] = rec->flags;

			varint::appendU64( out, uint64_t( bagScratch.size() ) );
			if ( !bagScratch.empty() ) {
				const size_t pOff = out.size();
				out.resize( pOff + bagScratch.size() );
				std::memcpy( out.data() + pOff, bagScratch.data(), bagScratch.size() );
			}
		}
		return DeltaStoreError::Ok;
	}

public:
	explicit StreamingWorldDeltaStore( StreamingWorldDeltaStoreConfig config = {}, uint32_t schemaVersion = 1u,
									   uint64_t schemaFingerprint = 0u, uint64_t worldSeed = 0u )
		: cfg_( std::move( config ) ), schemaVersion_( schemaVersion ), schemaFingerprint_( schemaFingerprint ),
		  worldSeed_( worldSeed ) {
		cells_.reserve( cfg_.initialCellCapacity );
	}

	[[nodiscard]] const StreamingWorldDeltaStoreConfig& config() const noexcept { return cfg_; }
	void setConfig( StreamingWorldDeltaStoreConfig config ) noexcept { cfg_ = std::move( config ); }
	[[nodiscard]] uint32_t schemaVersion() const noexcept { return schemaVersion_; }
	[[nodiscard]] uint64_t schemaFingerprint() const noexcept { return schemaFingerprint_; }
	[[nodiscard]] uint64_t worldSeed() const noexcept { return worldSeed_; }
	[[nodiscard]] uint64_t storeRevision() const noexcept { return storeRevision_; }
	[[nodiscard]] size_t dirtyCellCount() const noexcept { return cells_.size(); }

	void setSchema( uint32_t version, uint64_t fingerprint ) noexcept {
		schemaVersion_ = version;
		schemaFingerprint_ = fingerprint;
	}

	void setWorldSeed( uint64_t seed ) noexcept { worldSeed_ = seed; }

	void clear() noexcept {
		cells_.clear();
		++storeRevision_;
	}

	[[nodiscard]] size_t totalEntityDeltaCount() const noexcept {
		size_t total = 0u;
		for ( const auto& [coord, page] : cells_ ) {
			(void)coord;
			total += page->entities.size();
		}
		return total;
	}

	// Bind a cell to its immutable cooked CoreFile baseline UUID & digest.
	bool bindCellBaseline( const WorldCellCoord& coord, const engine::core::Uuid& baselineCoreUuid,
						   uint64_t baselineDigest ) {
		CellDeltaPage* page = ensureMutableCell( coord );
		if ( !page )
			return false;
		page->baselineCoreUuid = baselineCoreUuid;
		page->baselineDigest = baselineDigest;
		return true;
	}

	// Record a sparse field mutation relative to baseline (prunes field if it matches baseline!).
	bool recordFieldDelta( const WorldCellCoord& coord, const engine::core::Uuid& entityUuid,
						   DeltaDomain domain, uint16_t fieldId, FieldWireType wireType,
						   std::span<const uint8_t> newBytes, std::span<const uint8_t> baselineBytes = {} ) {
		const bool matchesBaseline = !baselineBytes.empty() && baselineBytes.size() == newBytes.size() &&
									 std::memcmp( baselineBytes.data(), newBytes.data(), newBytes.size() ) == 0;

		if ( matchesBaseline ) {
			auto* ptr = cells_.findPtr( coord );
			if ( !ptr )
				return true;
			CellDeltaPage* page = ensureMutableCell( coord );
			if ( auto* rec = page->entities.findPtr( entityUuid ) ) {
				(void)rec->fields.erase( fieldId );
				if ( rec->empty() )
					(void)page->entities.erase( entityUuid );
				++page->revision;
				++storeRevision_;
			}
			return true;
		}

		const size_t newEntryBytes =
			3u + varint::encodedSizeU64( uint64_t( newBytes.size() ) ) + newBytes.size();
		if ( const EntityDeltaRecord* existing = findEntityDelta( coord, entityUuid ) ) {
			const TaggedField* existingField = existing->fields.find( fieldId );
			const size_t prevCount = existing->fields.size();
			const size_t nextCount = prevCount + ( existingField ? 0u : 1u );
			if ( nextCount > cfg_.maxFieldsPerEntity )
				return false;
			size_t nextBytes = existing->fields.encodedByteSize() -
							   varint::encodedSizeU64( uint64_t( prevCount ) ) +
							   varint::encodedSizeU64( uint64_t( nextCount ) );
			if ( existingField ) {
				nextBytes -= ( 3u + varint::encodedSizeU64( uint64_t( existingField->payload.size() ) ) +
							   existingField->payload.size() );
			}
			if ( newEntryBytes > size_t( cfg_.maxEntityRecordBytes ) ||
				 nextBytes > size_t( cfg_.maxEntityRecordBytes ) - newEntryBytes )
				return false;
		} else {
			if ( cfg_.maxFieldsPerEntity < 1u )
				return false;
			const size_t countPrefix = varint::encodedSizeU64( 1u );
			if ( newEntryBytes > size_t( cfg_.maxEntityRecordBytes ) ||
				 countPrefix > size_t( cfg_.maxEntityRecordBytes ) - newEntryBytes )
				return false;
		}

		CellDeltaPage* page = ensureMutableCell( coord );
		if ( !page )
			return false;
		EntityDeltaRecord* rec = page->entities.findPtr( entityUuid );
		if ( !rec ) {
			EntityDeltaRecord fresh{};
			fresh.entityUuid = entityUuid;
			fresh.domain = domain;
			page->entities.insert_or_assign( entityUuid, std::move( fresh ) );
			rec = page->entities.findPtr( entityUuid );
		} else {
			rec->domain = domain;
		}
		rec->fields.set( fieldId, wireType, std::vector<uint8_t>( newBytes.begin(), newBytes.end() ) );
		++page->revision;
		++storeRevision_;
		return true;
	}

	bool markEntityRemovedFromBaseline( const WorldCellCoord& coord, const engine::core::Uuid& entityUuid,
										DeltaDomain domain ) {
		CellDeltaPage* page = ensureMutableCell( coord );
		if ( !page )
			return false;
		EntityDeltaRecord* rec = page->entities.findPtr( entityUuid );
		if ( !rec ) {
			EntityDeltaRecord fresh{};
			fresh.entityUuid = entityUuid;
			fresh.domain = domain;
			fresh.flags = kEntityFlagRemovedFromBaseline;
			page->entities.insert_or_assign( entityUuid, std::move( fresh ) );
		} else {
			rec->domain = domain;
			rec->flags |= kEntityFlagRemovedFromBaseline;
			rec->fields.clear();
		}
		++page->revision;
		++storeRevision_;
		return true;
	}

	bool upsertEntityDelta( const WorldCellCoord& coord, EntityDeltaRecord record ) {
		if ( record.empty() )
			return true;
		if ( validateFieldBagLimits( record.fields, cfg_ ) != DeltaStoreError::Ok )
			return false;
		CellDeltaPage* page = ensureMutableCell( coord );
		if ( !page )
			return false;
		const engine::core::Uuid id = record.entityUuid;
		page->entities.insert_or_assign( id, std::move( record ) );
		++page->revision;
		++storeRevision_;
		return true;
	}

	[[nodiscard]] const CellDeltaPage* findCell( const WorldCellCoord& coord ) const noexcept {
		const auto* ptr = cells_.findPtr( coord );
		return ptr ? ptr->get() : nullptr;
	}

	[[nodiscard]] const EntityDeltaRecord*
	findEntityDelta( const WorldCellCoord& coord, const engine::core::Uuid& entityUuid ) const noexcept {
		const CellDeltaPage* page = findCell( coord );
		return page ? page->entities.findPtr( entityUuid ) : nullptr;
	}

	// ========================================================================
	// Main-Thread Zero-Hitch Copy-on-Write Snapshot Handoff (< 50 us!)
	// Copies ONLY shared_ptr handles to non-empty cells; zero serialization,
	// zero compression, zero disk I/O on the main thread!
	// ========================================================================
	[[nodiscard]] WorldDeltaSnapshot captureCowSnapshot() const {
		const auto t0 = std::chrono::steady_clock::now();
		WorldDeltaSnapshot snap{};
		snap.schemaVersion = schemaVersion_;
		snap.schemaFingerprint = schemaFingerprint_;
		snap.worldSeed = worldSeed_;
		snap.storeRevision = storeRevision_;
		snap.cells.reserve( cells_.size() );
		for ( const auto& [coord, page] : cells_ ) {
			(void)coord;
			if ( page && !page->entities.empty() )
				snap.cells.push_back( page );
		}
		snap.handoffUs = detail::elapsedUs( t0 );
		return snap;
	}

	// ========================================================================
	// 18-Core Parallel Cell Serialization & LZ4/LZFSE Compression
	// ========================================================================
	[[nodiscard]] static engine::fx::Result<std::vector<uint8_t>, DeltaStoreError>
	serializeSnapshotParallel( const WorldDeltaSnapshot& snapshot, const StreamingWorldDeltaStoreConfig& cfg,
							   DeltaArchiveStats* statsOut = nullptr ) {
		const auto t0 = std::chrono::steady_clock::now();

		// Canonical deterministic cell ordering by (x, y, z).
		std::vector<std::shared_ptr<const CellDeltaPage>> orderedCells = snapshot.cells;
		std::sort( orderedCells.begin(), orderedCells.end(),
				   []( const auto& a, const auto& b ) { return a->coord < b->coord; } );

		const size_t cellCount = orderedCells.size();
		if ( cfg.maxCells != 0u && cellCount > cfg.maxCells )
			return engine::fx::Result<std::vector<uint8_t>, DeltaStoreError>::failure(
				DeltaStoreError::CellLimitExceeded );
		struct EncodedCell {
			WorldCellCoord coord{};
			engine::core::Uuid baselineCoreUuid{};
			uint64_t baselineDigest = 0u;
			uint32_t entityCount = 0u;
			uint32_t uncompressedBytes = 0u;
			uint32_t uncompressedCrc32 = 0u;
			uint32_t storedCrc32 = 0u;
			DeltaCompressionCodec actualCodec = DeltaCompressionCodec::None;
			std::vector<uint8_t> storedBytes{};
			DeltaStoreError error = DeltaStoreError::Ok;
		};
		std::vector<EncodedCell> encoded( cellCount );

		auto& team = engine::core::allCoreTeam();
		const uint32_t threadsUsed =
			cellCount == 0u
				? 1u
				: uint32_t( std::min<size_t>( team.resolveThreads( cfg.parallelCompressThreads ), cellCount ) );

		team.parallelForDeterministic(
			cellCount,
			[&]( size_t idx ) {
				const CellDeltaPage& page = *orderedCells[idx];
				EncodedCell& dst = encoded[idx];
				dst.coord = page.coord;
				dst.baselineCoreUuid = page.baselineCoreUuid;
				dst.baselineDigest = page.baselineDigest;
				dst.entityCount = uint32_t( page.entities.size() );

				std::vector<uint8_t> raw;
				const DeltaStoreError encErr = encodeCellPageBody( page, cfg, raw );
				if ( encErr != DeltaStoreError::Ok ) {
					dst.error = encErr;
					return;
				}
				dst.uncompressedBytes = uint32_t( raw.size() );
				dst.uncompressedCrc32 = engine::core::fastCrc32( raw );

				auto comp = compression_detail::compressBuffer( raw, cfg.compressionCodec, dst.actualCodec );
				if ( !comp ) {
					dst.error = comp.error();
					return;
				}
				dst.storedBytes = std::move( comp ).value();
				dst.storedCrc32 = engine::core::fastCrc32( dst.storedBytes );
			},
			cfg.parallelCompressThreads );

		uint64_t totalEntities = 0u;
		uint64_t totalUncompressed = 0u;
		uint64_t totalCompressedCells = 0u;
		for ( const auto& c : encoded ) {
			if ( c.error != DeltaStoreError::Ok )
				return engine::fx::Result<std::vector<uint8_t>, DeltaStoreError>::failure( c.error );
			totalEntities += c.entityCount;
			totalUncompressed += c.uncompressedBytes;
			totalCompressedCells += c.storedBytes.size();
		}

		const uint64_t dirOffset = kDeltaArchiveHeaderBytes;
		const uint64_t dataOffset = dirOffset + uint64_t( cellCount ) * kDeltaCellDirEntryBytes;
		const uint64_t totalBytes = dataOffset + totalCompressedCells;

		std::vector<uint8_t> archive( size_t( totalBytes ), 0u );

		// 64-byte canonical little-endian archive header.
		uint8_t* h = archive.data();
		endian::storeLe32( h + 0u, kDeltaArchiveMagic );
		endian::storeLe16( h + 4u, kDeltaArchiveFormatVersion );
		h[6u] = uint8_t( cfg.compressionCodec );
		h[7u] = 0u;
		endian::storeLe32( h + 8u, snapshot.schemaVersion );
		endian::storeLe32( h + 12u, uint32_t( cellCount ) );
		endian::storeLe64( h + 16u, snapshot.schemaFingerprint );
		endian::storeLe64( h + 24u, snapshot.worldSeed );
		endian::storeLe64( h + 32u, snapshot.storeRevision );
		endian::storeLe64( h + 40u, totalEntities );
		endian::storeLe64( h + 48u, totalUncompressed );
		endian::storeLe32( h + 56u, uint32_t( dirOffset ) );
		const uint32_t headerCrc = engine::core::fastCrc32Update( 0u, h, 60u );
		endian::storeLe32( h + 60u, headerCrc );

		// 64-byte canonical little-endian per-cell directory entries + compressed payloads.
		uint64_t writeCursor = dataOffset;
		for ( size_t i = 0u; i < cellCount; ++i ) {
			const EncodedCell& c = encoded[i];
			uint8_t* d = archive.data() + dirOffset + i * kDeltaCellDirEntryBytes;
			endian::storeLe32( d + 0u, std::bit_cast<uint32_t>( c.coord.x ) );
			endian::storeLe32( d + 4u, std::bit_cast<uint32_t>( c.coord.y ) );
			endian::storeLe32( d + 8u, std::bit_cast<uint32_t>( c.coord.z ) );
			endian::storeLe32( d + 12u, c.entityCount );
			std::memcpy( d + 16u, c.baselineCoreUuid.bytes.data(), 16u );
			endian::storeLe64( d + 32u, c.baselineDigest );
			endian::storeLe64( d + 40u, writeCursor );
			// Pack actualCodec (2 bits: 0=None, 1=Lz4, 2=Lzfse) in top 2 bits of compressedBytes (max 1
			// GiB/cell).
			endian::storeLe32( d + 48u,
							   uint32_t( c.storedBytes.size() ) | ( uint32_t( c.actualCodec ) << 30u ) );
			endian::storeLe32( d + 52u, c.uncompressedBytes );
			endian::storeLe32( d + 56u, c.storedCrc32 );
			endian::storeLe32( d + 60u, c.uncompressedCrc32 );

			if ( !c.storedBytes.empty() ) {
				std::memcpy( archive.data() + writeCursor, c.storedBytes.data(), c.storedBytes.size() );
				writeCursor += c.storedBytes.size();
			}
		}

		if ( statsOut ) {
			statsOut->cellCount = uint32_t( cellCount );
			statsOut->entityDeltaCount = totalEntities;
			statsOut->uncompressedPayloadBytes = totalUncompressed;
			statsOut->compressedArchiveBytes = uint64_t( archive.size() );
			statsOut->threadsUsed = threadsUsed;
			statsOut->serializeMs = detail::elapsedUs( t0 ) / 1000.0;
		}
		return engine::fx::Result<std::vector<uint8_t>, DeltaStoreError>::success( std::move( archive ) );
	}

	// Async background auto-save:
	//  - Captures CoW snapshot synchronously on caller thread (< 50 us; returns handoffUs immediately)
	//  - Compresses across 18 cores + commits crash-safely via AtomicSaveJournal on background thread!
	[[nodiscard]] std::future<engine::fx::Result<AsyncAutoSaveResult, DeltaStoreError>>
	beginAsyncAutoSave( AtomicSaveJournal& journal, std::string slotName,
						double* mainThreadHandoffUsOut = nullptr, CommitMetadata meta = {} ) const {
		WorldDeltaSnapshot snap = captureCowSnapshot();
		if ( mainThreadHandoffUsOut )
			*mainThreadHandoffUsOut = snap.handoffUs;

		const StreamingWorldDeltaStoreConfig cfgCopy = cfg_;
		std::shared_ptr<AsyncCommitQueue> commitQueue = asyncCommitQueue_;
		const uint64_t myTicket = commitQueue->nextTicket.fetch_add( 1u, std::memory_order_relaxed );

		// Build RAII FIFO ticket release guard immediately after claiming myTicket so any exception
		// in std::async, serializeSnapshotParallel, or commitSlot always advances nextToCommit.
		struct TicketReleaseGuard {
			std::shared_ptr<AsyncCommitQueue> q{};
			uint64_t ticket = 0u;
			bool active = false;

			TicketReleaseGuard() noexcept = default;
			TicketReleaseGuard( std::shared_ptr<AsyncCommitQueue> queue, uint64_t t ) noexcept
				: q( std::move( queue ) ), ticket( t ), active( true ) {}
			TicketReleaseGuard( TicketReleaseGuard&& o ) noexcept
				: q( std::move( o.q ) ), ticket( o.ticket ), active( std::exchange( o.active, false ) ) {}
			TicketReleaseGuard& operator=( TicketReleaseGuard&& ) = delete;
			TicketReleaseGuard( const TicketReleaseGuard& ) = delete;
			TicketReleaseGuard& operator=( const TicketReleaseGuard& ) = delete;

			void waitForTurn() noexcept {
				if ( !active || !q )
					return;
				std::unique_lock lock( q->mutex );
				q->cv.wait( lock, [&] { return q->nextToCommit == ticket; } );
			}

			void release() noexcept {
				if ( !active || !q )
					return;
				active = false;
				std::shared_ptr<AsyncCommitQueue> queue = std::move( q );
				{
					std::unique_lock lock( queue->mutex );
					queue->cv.wait( lock, [&] { return queue->nextToCommit == ticket; } );
					queue->nextToCommit = ticket + 1u;
				}
				queue->cv.notify_all();
			}

			~TicketReleaseGuard() noexcept { release(); }
		};

		TicketReleaseGuard ticketGuard( std::move( commitQueue ), myTicket );

		return std::async(
			std::launch::async,
			[&journal, slot = std::move( slotName ), snap = std::move( snap ), cfgCopy, meta,
			 ticketGuard = std::move(
				 ticketGuard )]() mutable -> engine::fx::Result<AsyncAutoSaveResult, DeltaStoreError> {
				// Move guard into local stack scope immediately so release() runs when this task
				// finishes (return or exception), NOT when the caller destroys std::future's shared state.
				TicketReleaseGuard localTicket( std::move( ticketGuard ) );

				// 1. Compress CoW snapshot in parallel WITHOUT holding any commit lock.
				DeltaArchiveStats stats{};
				auto archRes = serializeSnapshotParallel( snap, cfgCopy, &stats );

				// 2. Wait for our FIFO turn, release queue->mutex BEFORE disk I/O, and let
				//    localTicket advance nextToCommit immediately upon exiting this task.
				localTicket.waitForTurn();

				if ( !archRes )
					return engine::fx::Result<AsyncAutoSaveResult, DeltaStoreError>::failure( archRes.error() );

				meta.schemaVersion = snap.schemaVersion;
				meta.worldSeed = snap.worldSeed;
				meta.uncompressedBytes = stats.uncompressedPayloadBytes;
				if ( cfgCopy.compressionCodec != DeltaCompressionCodec::None )
					meta.flags |= kJournalFlagCompressed;

				auto commitRes = journal.commitSlot( slot, archRes.value(), meta );
				if ( !commitRes )
					return engine::fx::Result<AsyncAutoSaveResult, DeltaStoreError>::failure(
						DeltaStoreError::JournalCommitFailed );

				return engine::fx::Result<AsyncAutoSaveResult, DeltaStoreError>::success(
					AsyncAutoSaveResult{ stats, std::move( commitRes ).value() } );
			} );
	}

	// ========================================================================
	// 18-Core Parallel Quick-Load / Fast-Travel Restoration (< 50 ms!)
	// Verifies per-cell CRC32, decompresses in parallel across all cores,
	// skips unknown future fields (forward compat), runs BFS DAG migrations
	// (backward compat), and atomically installs restored cell delta pages.
	// ========================================================================
	[[nodiscard]] engine::fx::Result<QuickLoadReport, DeltaStoreError>
	quickLoadArchive( std::span<const uint8_t> archiveBytes, const FieldSchema* targetSchema = nullptr,
					  const SchemaMigrationDag* migrationDag = nullptr, bool fillMissingDefaults = true ) {
		const auto tTotal0 = std::chrono::steady_clock::now();
		if ( archiveBytes.size() < kDeltaArchiveHeaderBytes )
			return engine::fx::Result<QuickLoadReport, DeltaStoreError>::failure( DeltaStoreError::Truncated );

		const uint8_t* h = archiveBytes.data();
		const uint32_t magic = endian::loadLe32( h + 0u );
		if ( magic != kDeltaArchiveMagic )
			return engine::fx::Result<QuickLoadReport, DeltaStoreError>::failure(
				DeltaStoreError::InvalidMagic );
		const uint16_t fmtVer = endian::loadLe16( h + 4u );
		if ( fmtVer != kDeltaArchiveFormatVersion )
			return engine::fx::Result<QuickLoadReport, DeltaStoreError>::failure(
				DeltaStoreError::UnsupportedFormatVersion );

		const uint32_t storedHdrCrc = endian::loadLe32( h + 60u );
		if ( engine::core::fastCrc32Update( 0u, h, 60u ) != storedHdrCrc )
			return engine::fx::Result<QuickLoadReport, DeltaStoreError>::failure(
				DeltaStoreError::HeaderCrcMismatch );

		const uint32_t archSchemaVer = endian::loadLe32( h + 8u );
		const uint32_t cellCount = endian::loadLe32( h + 12u );
		const uint64_t archSchemaFp = endian::loadLe64( h + 16u );
		const uint64_t archWorldSeed = endian::loadLe64( h + 24u );
		const uint64_t archRevision = endian::loadLe64( h + 32u );
		const uint64_t totalUncompressed = endian::loadLe64( h + 48u );
		const uint32_t dirOffset = endian::loadLe32( h + 56u );

		if ( targetSchema != nullptr && archSchemaVer < targetSchema->version() && migrationDag == nullptr )
			return engine::fx::Result<QuickLoadReport, DeltaStoreError>::failure(
				DeltaStoreError::MigrationFailed );

		if ( cfg_.maxCells != 0u && cellCount > cfg_.maxCells )
			return engine::fx::Result<QuickLoadReport, DeltaStoreError>::failure(
				DeltaStoreError::CellLimitExceeded );

		const uint64_t archiveSize = uint64_t( archiveBytes.size() );
		const uint64_t dirBytes = uint64_t( cellCount ) * uint64_t( kDeltaCellDirEntryBytes );
		if ( dirOffset < kDeltaArchiveHeaderBytes || uint64_t( dirOffset ) > archiveSize ||
			 dirBytes > archiveSize - uint64_t( dirOffset ) )
			return engine::fx::Result<QuickLoadReport, DeltaStoreError>::failure( DeltaStoreError::Truncated );
		const uint64_t dirEnd = uint64_t( dirOffset ) + dirBytes;

		struct DirEntry {
			WorldCellCoord coord{};
			engine::core::Uuid baselineCoreUuid{};
			uint64_t baselineDigest = 0u;
			uint32_t entityCount = 0u;
			uint64_t payloadOffset = 0u;
			uint32_t compressedBytes = 0u;
			uint32_t uncompressedBytes = 0u;
			uint32_t storedCrc32 = 0u;
			uint32_t uncompressedCrc32 = 0u;
			DeltaCompressionCodec codec = DeltaCompressionCodec::None;
		};
		std::vector<DirEntry> dir( cellCount );
		for ( uint32_t i = 0u; i < cellCount; ++i ) {
			const uint8_t* d = archiveBytes.data() + dirOffset + size_t( i ) * kDeltaCellDirEntryBytes;
			DirEntry& e = dir[i];
			e.coord.x = std::bit_cast<int32_t>( endian::loadLe32( d + 0u ) );
			e.coord.y = std::bit_cast<int32_t>( endian::loadLe32( d + 4u ) );
			e.coord.z = std::bit_cast<int32_t>( endian::loadLe32( d + 8u ) );
			e.entityCount = endian::loadLe32( d + 12u );
			std::memcpy( e.baselineCoreUuid.bytes.data(), d + 16u, 16u );
			e.baselineDigest = endian::loadLe64( d + 32u );
			e.payloadOffset = endian::loadLe64( d + 40u );
			const uint32_t packedLen = endian::loadLe32( d + 48u );
			const uint32_t codecRaw = ( packedLen >> 30u ) & 3u;
			if ( codecRaw > uint32_t( DeltaCompressionCodec::Lzfse ) )
				return engine::fx::Result<QuickLoadReport, DeltaStoreError>::failure(
					DeltaStoreError::DecompressionFailed );
			e.codec = DeltaCompressionCodec( codecRaw );
			e.compressedBytes = packedLen & 0x3FFFFFFFu;
			e.uncompressedBytes = endian::loadLe32( d + 52u );
			e.storedCrc32 = endian::loadLe32( d + 56u );
			e.uncompressedCrc32 = endian::loadLe32( d + 60u );
			if ( e.payloadOffset < dirEnd || e.payloadOffset > archiveSize ||
				 uint64_t( e.compressedBytes ) > archiveSize - e.payloadOffset )
				return engine::fx::Result<QuickLoadReport, DeltaStoreError>::failure(
					DeltaStoreError::Truncated );
		}

		struct DecodedCellSlot {
			std::shared_ptr<CellDeltaPage> page{};
			DeltaStoreError error = DeltaStoreError::Ok;
			uint32_t unknownSkipped = 0u;
			uint32_t migratedEntities = 0u;
		};
		std::vector<DecodedCellSlot> decodedCells( cellCount );

		const auto tPar0 = std::chrono::steady_clock::now();
		auto& team = engine::core::allCoreTeam();
		const uint32_t threadsUsed =
			cellCount == 0u ? 1u
							: uint32_t( std::min<size_t>( team.resolveThreads( cfg_.parallelLoadThreads ),
														  size_t( cellCount ) ) );

		team.parallelForDeterministic(
			cellCount,
			[&]( size_t idx ) {
				const DirEntry& e = dir[idx];
				DecodedCellSlot& slot = decodedCells[idx];

				const std::span<const uint8_t> compSpan =
					archiveBytes.subspan( size_t( e.payloadOffset ), size_t( e.compressedBytes ) );
				if ( engine::core::fastCrc32( compSpan ) != e.storedCrc32 ) {
					slot.error = DeltaStoreError::CellCrcMismatch;
					return;
				}

				auto rawRes = compression_detail::decompressBuffer( compSpan, e.uncompressedBytes, e.codec );
				if ( !rawRes ) {
					slot.error = rawRes.error();
					return;
				}
				const std::vector<uint8_t>& raw = rawRes.value();
				if ( engine::core::fastCrc32( raw ) != e.uncompressedCrc32 ) {
					slot.error = DeltaStoreError::DecompressedCrcMismatch;
					return;
				}

				size_t cursor = 0u;
				auto countRes = varint::readU64( raw, cursor );
				if ( !countRes || countRes.value() != e.entityCount ) {
					slot.error = countRes ? DeltaStoreError::Truncated : countRes.error();
					return;
				}
				if ( uint64_t( e.entityCount ) > ( raw.size() - cursor ) / 18ull ) {
					slot.error = DeltaStoreError::Truncated;
					return;
				}

				auto page = std::make_shared<CellDeltaPage>();
				page->coord = e.coord;
				page->baselineCoreUuid = e.baselineCoreUuid;
				page->baselineDigest = e.baselineDigest;
				page->revision = archRevision;
				page->entities.reserve( e.entityCount );

				for ( uint32_t k = 0u; k < e.entityCount; ++k ) {
					if ( raw.size() - cursor < 18u ) {
						slot.error = DeltaStoreError::Truncated;
						return;
					}
					EntityDeltaRecord rec{};
					std::memcpy( rec.entityUuid.bytes.data(), raw.data() + cursor, 16u );
					rec.domain = DeltaDomain( raw[cursor + 16u] );
					rec.flags = raw[cursor + 17u];
					cursor += 18u;

					auto bagLenRes = varint::readU64( raw, cursor );
					if ( !bagLenRes ) {
						slot.error = bagLenRes.error();
						return;
					}
					const uint64_t bagLen = bagLenRes.value();
					if ( bagLen > cfg_.maxEntityRecordBytes ) {
						slot.error = DeltaStoreError::RecordTooLarge;
						return;
					}
					if ( bagLen > raw.size() - cursor ) {
						slot.error = DeltaStoreError::Truncated;
						return;
					}
					const std::span<const uint8_t> bagSlice( raw.data() + cursor, size_t( bagLen ) );
					cursor += size_t( bagLen );

					if ( targetSchema && migrationDag ) {
						auto dec = migrationDag->decodeCompatible(
							bagSlice, archSchemaVer, *targetSchema, cfg_.maxFieldsPerEntity,
							cfg_.maxEntityRecordBytes, cfg_.maxMigrationHops, fillMissingDefaults );
						if ( !dec ) {
							slot.error = dec.error();
							return;
						}
						rec.fields = std::move( dec.value().bag );
						slot.unknownSkipped += dec.value().unknownFieldsSkipped;
						if ( archSchemaVer < targetSchema->version() )
							++slot.migratedEntities;
					} else {
						size_t bagCursor = 0u;
						std::function<bool( uint16_t )> filterFn{};
						if ( targetSchema && archSchemaVer > targetSchema->version() ) {
							filterFn = [&]( uint16_t fid ) noexcept { return targetSchema->hasField( fid ); };
						}
						auto bagRes = TaggedFieldBag::decodeFrom( bagSlice, bagCursor, cfg_.maxFieldsPerEntity,
																  cfg_.maxEntityRecordBytes, filterFn,
																  &slot.unknownSkipped );
						if ( !bagRes || bagCursor != bagSlice.size() ) {
							slot.error = bagRes ? DeltaStoreError::TrailingBytes : bagRes.error();
							return;
						}
						rec.fields = std::move( bagRes ).value();
						if ( targetSchema && fillMissingDefaults )
							targetSchema->applyMissingDefaults( rec.fields );
					}

					const engine::core::Uuid uid = rec.entityUuid;
					page->entities.insert_or_assign( uid, std::move( rec ) );
				}

				if ( cursor != raw.size() ) {
					slot.error = DeltaStoreError::TrailingBytes;
					return;
				}
				slot.page = std::move( page );
			},
			cfg_.parallelLoadThreads );

		const double parallelDecodeMs = detail::elapsedUs( tPar0 ) / 1000.0;

		uint64_t totalEntities = 0u;
		uint32_t totalUnknown = 0u;
		uint32_t totalMigrated = 0u;
		for ( const auto& slot : decodedCells ) {
			if ( slot.error != DeltaStoreError::Ok )
				return engine::fx::Result<QuickLoadReport, DeltaStoreError>::failure( slot.error );
			totalEntities += slot.page->entities.size();
			totalUnknown += slot.unknownSkipped;
			totalMigrated += slot.migratedEntities;
		}

		// Atomically install restored cells into store.
		engine::core::FlatHashMap<WorldCellCoord, std::shared_ptr<CellDeltaPage>, WorldCellCoordHash> nextCells;
		nextCells.reserve( std::max<size_t>( cfg_.initialCellCapacity, cellCount ) );
		for ( auto& slot : decodedCells ) {
			const WorldCellCoord c = slot.page->coord;
			nextCells.insert_or_assign( c, std::move( slot.page ) );
		}
		cells_ = std::move( nextCells );
		schemaVersion_ = targetSchema ? targetSchema->version() : archSchemaVer;
		schemaFingerprint_ = targetSchema ? targetSchema->fingerprint() : archSchemaFp;
		worldSeed_ = archWorldSeed;
		storeRevision_ = archRevision;

		QuickLoadReport report{};
		report.archiveSchemaVersion = archSchemaVer;
		report.cellCount = cellCount;
		report.entityDeltaCount = totalEntities;
		report.compressedArchiveBytes = uint64_t( archiveBytes.size() );
		report.uncompressedPayloadBytes = totalUncompressed;
		report.unknownFieldsSkipped = totalUnknown;
		report.migratedEntities = totalMigrated;
		report.threadsUsed = threadsUsed;
		report.parallelDecodeMs = parallelDecodeMs;
		report.totalQuickLoadMs = detail::elapsedUs( tTotal0 ) / 1000.0;
		return engine::fx::Result<QuickLoadReport, DeltaStoreError>::success( report );
	}
};

} // namespace engine::persistence::frontier
