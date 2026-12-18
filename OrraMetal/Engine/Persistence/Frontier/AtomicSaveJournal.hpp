#pragma once

#include "Engine/Persistence/Frontier/AtomicFile.hpp"
#include "Engine/Persistence/Frontier/Sha256.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <limits>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace engine::persistence::frontier {

// ============================================================================
// OrraMetal Crash-Safe Atomic Save Journal, Rotating Backup Ring &
// Authenticated Endian-Normalized Manifest ("ORSJ" v1)
//
// Power-loss-safe ACID commit protocol:
//   1. Serialize strictly little-endian 128-byte cache-line-aligned manifest
//      + payload with Hybrid ARM64 CRC32 (PMULL+EOR3 + 4-way __crc32d),
//      zero-dep ARMv8 HW SHA-256, and constant-time HMAC-SHA256 tag.
//   2. Write to a fresh `<slot>.tmp` inode in chunked sequential writes.
//   3. Issue true NVMe write barrier (`fcntl(fd, F_FULLFSYNC)` on macOS,
//      `fsync` elsewhere) and check `close(fd)`.
//   4. If previous `<slot>.sav` exists and verifies cleanly, rotate backup ring
//      (`.bak{N-2} -> .bak{N-1}`, ..., `.sav` hard-linked atomically to `.bak0`)
//      and fsync the parent directory so `.sav` and `.bak0` never have a gap.
//   5. Atomically `::rename(<slot>.tmp, <slot>.sav)` and fsync parent dir.
//
// Automatic recovery (`loadWithRecovery`):
//   Validates `.sav`, then `.bak0`, `.bak1`, ... in strict newest-verified
//   order. Never silently returns truncated, bit-rotted, or tampered bytes.
// ============================================================================

inline constexpr uint32_t kJournalMagic = 0x4A53524Fu; // "ORSJ"
inline constexpr uint16_t kJournalFormatVersion = 1u;
inline constexpr uint32_t kJournalHeaderBytes = 128u;
inline constexpr uint16_t kJournalFlagHasHmac = 1u << 0;
inline constexpr uint16_t kJournalFlagCompressed = 1u << 1;

using HmacKey = std::array<uint8_t, 32>;

enum class JournalError : uint8_t {
	Ok = 0,
	InvalidArgument,
	IoOpenFailed,
	IoWriteFailed,
	IoReadFailed,
	IoSyncFailed,
	IoRenameFailed,
	FileNotFound,
	Truncated,
	TrailingBytes,
	InvalidMagic,
	UnsupportedFormatVersion,
	InvalidHeader,
	HeaderCrcMismatch,
	PayloadCrcMismatch,
	Sha256Mismatch,
	HmacMissing,
	HmacMismatch,
	PayloadTooLarge,
	AllSlotsCorrupted,
};

[[nodiscard]] constexpr std::string_view journalErrorName( JournalError err ) noexcept {
	switch ( err ) {
		case JournalError::Ok:
			return "Ok";
		case JournalError::InvalidArgument:
			return "InvalidArgument";
		case JournalError::IoOpenFailed:
			return "IoOpenFailed";
		case JournalError::IoWriteFailed:
			return "IoWriteFailed";
		case JournalError::IoReadFailed:
			return "IoReadFailed";
		case JournalError::IoSyncFailed:
			return "IoSyncFailed";
		case JournalError::IoRenameFailed:
			return "IoRenameFailed";
		case JournalError::FileNotFound:
			return "FileNotFound";
		case JournalError::Truncated:
			return "Truncated";
		case JournalError::TrailingBytes:
			return "TrailingBytes";
		case JournalError::InvalidMagic:
			return "InvalidMagic";
		case JournalError::UnsupportedFormatVersion:
			return "UnsupportedFormatVersion";
		case JournalError::InvalidHeader:
			return "InvalidHeader";
		case JournalError::HeaderCrcMismatch:
			return "HeaderCrcMismatch";
		case JournalError::PayloadCrcMismatch:
			return "PayloadCrcMismatch";
		case JournalError::Sha256Mismatch:
			return "Sha256Mismatch";
		case JournalError::HmacMissing:
			return "HmacMissing";
		case JournalError::HmacMismatch:
			return "HmacMismatch";
		case JournalError::PayloadTooLarge:
			return "PayloadTooLarge";
		case JournalError::AllSlotsCorrupted:
			return "AllSlotsCorrupted";
	}
	return "Unknown";
}

// ============================================================================
// Portable Little-Endian Serialization Helpers (Zero Host Struct Padding)
// ============================================================================
namespace endian {

inline void storeLe16( uint8_t* dst, uint16_t v ) noexcept {
	dst[0] = uint8_t( v & 0xFFu );
	dst[1] = uint8_t( ( v >> 8u ) & 0xFFu );
}

inline void storeLe32( uint8_t* dst, uint32_t v ) noexcept {
	dst[0] = uint8_t( v & 0xFFu );
	dst[1] = uint8_t( ( v >> 8u ) & 0xFFu );
	dst[2] = uint8_t( ( v >> 16u ) & 0xFFu );
	dst[3] = uint8_t( ( v >> 24u ) & 0xFFu );
}

inline void storeLe64( uint8_t* dst, uint64_t v ) noexcept {
	for ( uint32_t i = 0u; i < 8u; ++i )
		dst[i] = uint8_t( ( v >> ( i * 8u ) ) & 0xFFu );
}

[[nodiscard]] inline uint16_t loadLe16( const uint8_t* src ) noexcept {
	return uint16_t( src[0] ) | ( uint16_t( src[1] ) << 8u );
}

[[nodiscard]] inline uint32_t loadLe32( const uint8_t* src ) noexcept {
	return uint32_t( src[0] ) | ( uint32_t( src[1] ) << 8u ) | ( uint32_t( src[2] ) << 16u ) |
		   ( uint32_t( src[3] ) << 24u );
}

[[nodiscard]] inline uint64_t loadLe64( const uint8_t* src ) noexcept {
	uint64_t v = 0u;
	for ( uint32_t i = 0u; i < 8u; ++i )
		v |= uint64_t( src[i] ) << ( i * 8u );
	return v;
}

} // namespace endian

// ============================================================================
// RFC 2104 / RFC 4231 HMAC-SHA256
// ============================================================================
class HmacSha256 {
	Sha256 inner_;
	std::array<uint8_t, 64> opad_{};
	bool useHw_ = true;

public:
	explicit HmacSha256( std::span<const uint8_t> key, bool enableHardware = true ) noexcept
		: inner_( enableHardware ), useHw_( enableHardware ) {
		std::array<uint8_t, 64> keyBlock{};
		if ( key.size() > 64u ) {
			const Sha256Digest hashed = Sha256::hash( key, enableHardware );
			std::memcpy( keyBlock.data(), hashed.data(), 32u );
		} else if ( !key.empty() ) {
			std::memcpy( keyBlock.data(), key.data(), key.size() );
		}

		std::array<uint8_t, 64> ipad{};
		for ( size_t i = 0u; i < 64u; ++i ) {
			ipad[i] = uint8_t( keyBlock[i] ^ 0x36u );
			opad_[i] = uint8_t( keyBlock[i] ^ 0x5cu );
		}
		inner_.update( ipad );
	}

	void update( const void* data, size_t len ) noexcept { inner_.update( data, len ); }
	void update( std::span<const uint8_t> data ) noexcept { inner_.update( data ); }

	[[nodiscard]] Sha256Digest finalize() noexcept {
		const Sha256Digest innerHash = inner_.finalize();
		Sha256 outer( useHw_ );
		outer.update( opad_ );
		outer.update( innerHash );
		return outer.finalize();
	}

	[[nodiscard]] static Sha256Digest compute( std::span<const uint8_t> key, std::span<const uint8_t> msg,
											   bool enableHardware = true ) noexcept {
		HmacSha256 ctx( key, enableHardware );
		ctx.update( msg );
		return ctx.finalize();
	}
};

[[nodiscard]] inline bool constantTimeEqual32( const Sha256Digest& a, const Sha256Digest& b ) noexcept {
	volatile uint8_t diff = 0u;
	for ( size_t i = 0u; i < 32u; ++i )
		diff = uint8_t( diff | uint8_t( a[i] ^ b[i] ) );
	std::atomic_signal_fence( std::memory_order_seq_cst );
	return diff == 0u;
}

// ============================================================================
// Endian-Normalized Authenticated Save Manifest (Exact 128-Byte Wire ABI)
// ============================================================================
struct JournalManifest {
	uint32_t magic = kJournalMagic;
	uint16_t formatVersion = kJournalFormatVersion;
	uint16_t flags = 0u;
	uint32_t schemaVersion = 1u;
	uint32_t headerBytes = kJournalHeaderBytes;
	uint64_t generation = 0u;
	uint64_t timestampNs = 0u;
	uint64_t payloadBytes = 0u;
	uint64_t uncompressedBytes = 0u;
	uint64_t worldSeed = 0u;
	uint32_t payloadCrc32 = 0u;
	uint32_t headerCrc32 = 0u;
	Sha256Digest payloadSha256{};
	Sha256Digest hmacTag{};

	void encodeTo( std::span<uint8_t, kJournalHeaderBytes> dst ) const noexcept {
		uint8_t* p = dst.data();
		endian::storeLe32( p + 0u, magic );
		endian::storeLe16( p + 4u, formatVersion );
		endian::storeLe16( p + 6u, flags );
		endian::storeLe32( p + 8u, schemaVersion );
		endian::storeLe32( p + 12u, headerBytes );
		endian::storeLe64( p + 16u, generation );
		endian::storeLe64( p + 24u, timestampNs );
		endian::storeLe64( p + 32u, payloadBytes );
		endian::storeLe64( p + 40u, uncompressedBytes );
		endian::storeLe64( p + 48u, worldSeed );
		endian::storeLe32( p + 56u, payloadCrc32 );
		endian::storeLe32( p + 60u, headerCrc32 );
		std::memcpy( p + 64u, payloadSha256.data(), 32u );
		std::memcpy( p + 96u, hmacTag.data(), 32u );
	}

	[[nodiscard]] static JournalManifest
	decodeFrom( std::span<const uint8_t, kJournalHeaderBytes> src ) noexcept {
		const uint8_t* p = src.data();
		JournalManifest m{};
		m.magic = endian::loadLe32( p + 0u );
		m.formatVersion = endian::loadLe16( p + 4u );
		m.flags = endian::loadLe16( p + 6u );
		m.schemaVersion = endian::loadLe32( p + 8u );
		m.headerBytes = endian::loadLe32( p + 12u );
		m.generation = endian::loadLe64( p + 16u );
		m.timestampNs = endian::loadLe64( p + 24u );
		m.payloadBytes = endian::loadLe64( p + 32u );
		m.uncompressedBytes = endian::loadLe64( p + 40u );
		m.worldSeed = endian::loadLe64( p + 48u );
		m.payloadCrc32 = endian::loadLe32( p + 56u );
		m.headerCrc32 = endian::loadLe32( p + 60u );
		std::memcpy( m.payloadSha256.data(), p + 64u, 32u );
		std::memcpy( m.hmacTag.data(), p + 96u, 32u );
		return m;
	}
};

struct CommitMetadata {
	uint32_t schemaVersion = 1u;
	uint64_t generation = 0u;
	uint64_t worldSeed = 0u;
	uint64_t uncompressedBytes = 0u;
	uint64_t timestampNs = 0u;
	uint16_t flags = 0u;
};

struct CommitReceipt {
	JournalManifest manifest{};
	std::filesystem::path activePath{};
	uint64_t totalDiskBytes = 0u;
	uint32_t fsyncCount = 0u;
	bool usedFullFsync = false;
	bool rotatedBackup = false;
	double sealUs = 0.0;
	double ioCommitUs = 0.0;
};

enum class SlotOrigin : uint8_t {
	Primary = 0,
	Backup = 1,
};

struct SlotDiagnostic {
	std::filesystem::path path{};
	SlotOrigin origin = SlotOrigin::Primary;
	uint32_t backupIndex = 0u;
	JournalError error = JournalError::Ok;
	uint64_t fileBytes = 0u;
	uint64_t observedGeneration = 0u;
};

struct RecoveryReport {
	SlotOrigin loadedFrom = SlotOrigin::Primary;
	uint32_t backupIndex = 0u;
	bool recoveredFromBackup = false;
	JournalError primaryError = JournalError::Ok;
	double verifyUs = 0.0;
	std::vector<SlotDiagnostic> diagnostics{};
};

struct RecoveredSave {
	JournalManifest manifest{};
	std::vector<uint8_t> payload{};
	RecoveryReport report{};
};

// ============================================================================
// POSIX / Darwin Crash-Safe File Primitives (F_FULLFSYNC + Dir Fsync)
// ============================================================================
namespace detail {

[[nodiscard]] inline uint64_t nowUtcNs() noexcept {
	const auto now = std::chrono::system_clock::now().time_since_epoch();
	return uint64_t( std::chrono::duration_cast<std::chrono::nanoseconds>( now ).count() );
}

[[nodiscard]] inline double elapsedUs( std::chrono::steady_clock::time_point t0 ) noexcept {
	const auto dt = std::chrono::steady_clock::now() - t0;
	return std::chrono::duration<double, std::micro>( dt ).count();
}

[[nodiscard]] inline engine::fx::Result<std::vector<uint8_t>, JournalError>
readWholeFile( const std::filesystem::path& path, size_t maxBytes ) {
	const int fd = ::open( path.c_str(), O_RDONLY | O_CLOEXEC );
	if ( fd < 0 ) {
		if ( errno == ENOENT || errno == ENOTDIR )
			return engine::fx::Result<std::vector<uint8_t>, JournalError>::failure(
				JournalError::FileNotFound );
		return engine::fx::Result<std::vector<uint8_t>, JournalError>::failure( JournalError::IoOpenFailed );
	}
	struct stat st{};
	if ( ::fstat( fd, &st ) != 0 ) {
		(void)::close( fd );
		return engine::fx::Result<std::vector<uint8_t>, JournalError>::failure( JournalError::IoReadFailed );
	}
	if ( st.st_size < 0 ) {
		(void)::close( fd );
		return engine::fx::Result<std::vector<uint8_t>, JournalError>::failure( JournalError::IoReadFailed );
	}
	const size_t sz = size_t( st.st_size );
	if ( sz > maxBytes ) {
		(void)::close( fd );
		return engine::fx::Result<std::vector<uint8_t>, JournalError>::failure( JournalError::PayloadTooLarge );
	}
	std::vector<uint8_t> buf( sz );
	size_t off = 0u;
	while ( off < sz ) {
		const ssize_t n = ::read( fd, buf.data() + off, sz - off );
		if ( n < 0 ) {
			if ( errno == EINTR )
				continue;
			(void)::close( fd );
			return engine::fx::Result<std::vector<uint8_t>, JournalError>::failure(
				JournalError::IoReadFailed );
		}
		if ( n == 0 )
			break;
		off += size_t( n );
	}
	(void)::close( fd );
	buf.resize( off );
	return engine::fx::Result<std::vector<uint8_t>, JournalError>::success( std::move( buf ) );
}

class DirFlockGuard {
	int fd_ = -1;

public:
	DirFlockGuard() noexcept = default;
	DirFlockGuard( const DirFlockGuard& ) = delete;
	DirFlockGuard& operator=( const DirFlockGuard& ) = delete;

	~DirFlockGuard() noexcept { unlock(); }

	[[nodiscard]] bool lock( const std::filesystem::path& dirPath, int flockOp,
							 int* outErrno = nullptr ) noexcept {
		unlock();
		const int fd = ::open( dirPath.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC );
		if ( fd < 0 ) {
			if ( outErrno )
				*outErrno = errno;
			return false;
		}
		for ( ;; ) {
			if ( ::flock( fd, flockOp ) == 0 ) {
				fd_ = fd;
				return true;
			}
			if ( errno == EINTR )
				continue;
			if ( outErrno )
				*outErrno = errno;
			(void)::close( fd );
			return false;
		}
	}

	void unlock() noexcept {
		if ( fd_ >= 0 ) {
			(void)::flock( fd_, LOCK_UN );
			(void)::close( fd_ );
			fd_ = -1;
		}
	}
};

[[nodiscard]] inline bool stageBackupUnique( const std::filesystem::path& src, const std::filesystem::path& dir,
											 std::string_view slotName, size_t chunkBytes,
											 bool requireFullFsync, std::filesystem::path& outStagePath ) {
	std::string reserveTmpl = ( dir / ( std::string( slotName ) + ".bak.stage.XXXXXX" ) ).string();
	const int outFd = ::mkstemp( reserveTmpl.data() );
	if ( outFd < 0 )
		return false;
	(void)::fcntl( outFd, F_SETFD, FD_CLOEXEC );

	// Fast path: hard-link src onto a sibling name derived from our exclusively-owned mkstemp path.
	const std::string linkPath = reserveTmpl + ".lnk";
	if ( ::link( src.c_str(), linkPath.c_str() ) == 0 ) {
		(void)::close( outFd );
		(void)::unlink( reserveTmpl.c_str() );
		outStagePath = std::filesystem::path( linkPath );
		return true;
	}

	// Fallback when filesystem disallows hard links: copy into the open unique fd -> F_FULLFSYNC.
	(void)::fchmod( outFd, 0644 );
	const int inFd = ::open( src.c_str(), O_RDONLY | O_CLOEXEC );
	if ( inFd < 0 ) {
		(void)::close( outFd );
		(void)::unlink( reserveTmpl.c_str() );
		return false;
	}
	std::vector<uint8_t> buf( std::max<size_t>( 4096u, chunkBytes ) );
	bool ok = true;
	for ( ;; ) {
		const ssize_t r = ::read( inFd, buf.data(), buf.size() );
		if ( r < 0 ) {
			if ( errno == EINTR )
				continue;
			ok = false;
			break;
		}
		if ( r == 0 )
			break;
		if ( !writeAllFd( outFd, buf.data(), size_t( r ), chunkBytes ) ) {
			ok = false;
			break;
		}
	}
	bool fullUsed = false;
	if ( ok )
		ok = syncFileFd( outFd, requireFullFsync, fullUsed );
	const int closeOut = ::close( outFd );
	(void)::close( inFd );
	if ( !ok || closeOut != 0 ) {
		(void)::unlink( reserveTmpl.c_str() );
		return false;
	}
	outStagePath = std::filesystem::path( reserveTmpl );
	return true;
}

} // namespace detail

// ============================================================================
// AtomicSaveJournal: Crash-Safe Persistence & Automatic Backup Ring Recovery
// ============================================================================
class AtomicSaveJournal {
	AtomicSaveJournalConfig cfg_{};
	std::filesystem::path rootDir_{};
	HmacKey authKey_{};
	bool hasAuthKey_ = false;
	std::atomic<uint64_t> nextGeneration_{ 1u };
	// Leaf mutex serializing disk commits, backup ring rotations, config access & recovery scans (0 callbacks,
	// 0 ABBA).
	mutable std::mutex ioMutex_{};

	[[nodiscard]] AtomicSaveJournalConfig configSnapshot() const noexcept {
		std::lock_guard lock( ioMutex_ );
		return cfg_;
	}

	[[nodiscard]] std::filesystem::path activePathFor( std::string_view slot ) const {
		return rootDir_ / ( std::string( slot ) + ".sav" );
	}

	[[nodiscard]] std::filesystem::path backupPathFor( std::string_view slot, uint32_t idx ) const {
		return rootDir_ / ( std::string( slot ) + ".bak" + std::to_string( idx ) );
	}

	void advanceNextGenerationAtLeast( uint64_t minNext ) noexcept {
		uint64_t cur = nextGeneration_.load( std::memory_order_relaxed );
		while ( cur < minNext && !nextGeneration_.compare_exchange_weak(
									 cur, minNext, std::memory_order_acq_rel, std::memory_order_relaxed ) ) {
		}
	}

	[[nodiscard]] engine::fx::Result<std::vector<uint8_t>, JournalError>
	sealEnvelopeWithConfig( std::span<const uint8_t> payload, CommitMetadata meta,
							const AtomicSaveJournalConfig& cfg, JournalManifest* outManifest = nullptr ) {
		if ( payload.size() > cfg.maxPayloadBytes )
			return engine::fx::Result<std::vector<uint8_t>, JournalError>::failure(
				JournalError::PayloadTooLarge );
		if ( cfg.requireHmacVerification && !hasAuthKey_ && !cfg.allowLegacyUnauthenticated )
			return engine::fx::Result<std::vector<uint8_t>, JournalError>::failure( JournalError::HmacMissing );

		JournalManifest m{};
		m.magic = kJournalMagic;
		m.formatVersion = kJournalFormatVersion;
		m.flags = uint16_t( meta.flags | ( hasAuthKey_ ? kJournalFlagHasHmac : 0u ) );
		m.schemaVersion = meta.schemaVersion;
		m.headerBytes = kJournalHeaderBytes;
		if ( meta.generation != 0u ) {
			m.generation = meta.generation;
			if ( m.generation < std::numeric_limits<uint64_t>::max() )
				advanceNextGenerationAtLeast( m.generation + 1u );
		} else {
			m.generation = nextGeneration_.fetch_add( 1u, std::memory_order_acq_rel );
		}
		m.timestampNs = ( meta.timestampNs != 0u ) ? meta.timestampNs : detail::nowUtcNs();
		m.payloadBytes = uint64_t( payload.size() );
		m.uncompressedBytes = ( meta.uncompressedBytes != 0u ) ? meta.uncompressedBytes : m.payloadBytes;
		m.worldSeed = meta.worldSeed;
		m.payloadCrc32 = engine::core::fastCrc32( payload );

		std::vector<uint8_t> image( kJournalHeaderBytes + payload.size() );
		if ( !payload.empty() )
			std::memcpy( image.data() + kJournalHeaderBytes, payload.data(), payload.size() );

		// Encode first 60 bytes of header to compute headerCrc32.
		std::array<uint8_t, kJournalHeaderBytes> hdrBytes{};
		m.encodeTo( hdrBytes );
		m.headerCrc32 = engine::core::fastCrc32Update( 0u, hdrBytes.data(), 60u );
		endian::storeLe32( hdrBytes.data() + 60u, m.headerCrc32 );

		// Compute cryptographic SHA-256 over header[0..64) || payload.
		Sha256 sha( cfg.enableHardwareSha256 );
		sha.update( hdrBytes.data(), 64u );
		sha.update( payload );
		m.payloadSha256 = sha.finalize();
		std::memcpy( hdrBytes.data() + 64u, m.payloadSha256.data(), 32u );

		// Compute HMAC-SHA256 authentication tag over header[0..96) || payload.
		if ( hasAuthKey_ ) {
			HmacSha256 hmac( authKey_, cfg.enableHardwareSha256 );
			hmac.update( hdrBytes.data(), 96u );
			hmac.update( payload );
			m.hmacTag = hmac.finalize();
			std::memcpy( hdrBytes.data() + 96u, m.hmacTag.data(), 32u );
		} else {
			m.hmacTag = {};
			std::memset( hdrBytes.data() + 96u, 0, 32u );
		}

		std::memcpy( image.data(), hdrBytes.data(), kJournalHeaderBytes );
		if ( outManifest )
			*outManifest = m;
		return engine::fx::Result<std::vector<uint8_t>, JournalError>::success( std::move( image ) );
	}

	[[nodiscard]] engine::fx::Result<JournalManifest, JournalError>
	verifyEnvelopeWithConfig( std::span<const uint8_t> image,
							  const AtomicSaveJournalConfig& cfg ) const noexcept {
		if ( image.size() < kJournalHeaderBytes )
			return engine::fx::Result<JournalManifest, JournalError>::failure( JournalError::Truncated );

		const JournalManifest m =
			JournalManifest::decodeFrom( std::span<const uint8_t, kJournalHeaderBytes>( image.data(), 128u ) );
		if ( m.magic != kJournalMagic )
			return engine::fx::Result<JournalManifest, JournalError>::failure( JournalError::InvalidMagic );
		if ( m.formatVersion != kJournalFormatVersion )
			return engine::fx::Result<JournalManifest, JournalError>::failure(
				JournalError::UnsupportedFormatVersion );
		if ( m.headerBytes != kJournalHeaderBytes )
			return engine::fx::Result<JournalManifest, JournalError>::failure( JournalError::InvalidHeader );

		const uint32_t expectedHdrCrc = engine::core::fastCrc32Update( 0u, image.data(), 60u );
		if ( expectedHdrCrc != m.headerCrc32 )
			return engine::fx::Result<JournalManifest, JournalError>::failure(
				JournalError::HeaderCrcMismatch );

		if ( m.payloadBytes > cfg.maxPayloadBytes ||
			 m.payloadBytes > std::numeric_limits<uint64_t>::max() - kJournalHeaderBytes )
			return engine::fx::Result<JournalManifest, JournalError>::failure( JournalError::PayloadTooLarge );

		const uint64_t expectedTotal = uint64_t( kJournalHeaderBytes ) + m.payloadBytes;
		if ( uint64_t( image.size() ) < expectedTotal )
			return engine::fx::Result<JournalManifest, JournalError>::failure( JournalError::Truncated );
		if ( uint64_t( image.size() ) > expectedTotal )
			return engine::fx::Result<JournalManifest, JournalError>::failure( JournalError::TrailingBytes );

		const std::span<const uint8_t> payload = image.subspan( kJournalHeaderBytes, size_t( m.payloadBytes ) );
		const uint32_t actualCrc = engine::core::fastCrc32( payload );
		if ( actualCrc != m.payloadCrc32 )
			return engine::fx::Result<JournalManifest, JournalError>::failure(
				JournalError::PayloadCrcMismatch );

		Sha256 sha( cfg.enableHardwareSha256 );
		sha.update( image.data(), 64u );
		sha.update( payload );
		const Sha256Digest actualSha = sha.finalize();
		if ( !constantTimeEqual32( actualSha, m.payloadSha256 ) )
			return engine::fx::Result<JournalManifest, JournalError>::failure( JournalError::Sha256Mismatch );

		const bool tagged = ( m.flags & kJournalFlagHasHmac ) != 0u;
		if ( cfg.requireHmacVerification ) {
			if ( !tagged || !hasAuthKey_ ) {
				if ( !cfg.allowLegacyUnauthenticated )
					return engine::fx::Result<JournalManifest, JournalError>::failure(
						JournalError::HmacMissing );
			}
		}
		if ( tagged && hasAuthKey_ ) {
			HmacSha256 hmac( authKey_, cfg.enableHardwareSha256 );
			hmac.update( image.data(), 96u );
			hmac.update( payload );
			const Sha256Digest actualHmac = hmac.finalize();
			if ( !constantTimeEqual32( actualHmac, m.hmacTag ) )
				return engine::fx::Result<JournalManifest, JournalError>::failure( JournalError::HmacMismatch );
		}

		return engine::fx::Result<JournalManifest, JournalError>::success( m );
	}

	struct DiskGenerationScan {
		uint64_t highestVerifiedGeneration = 0u;
		bool activeVerifiedHealthy = false;
	};

	[[nodiscard]] DiskGenerationScan scanSlotGenerationsLocked( std::string_view slotName,
																const AtomicSaveJournalConfig& cfg ) const {
		DiskGenerationScan scan{};
		const size_t maxFileBytes =
			( cfg.maxPayloadBytes > std::numeric_limits<size_t>::max() - kJournalHeaderBytes )
				? std::numeric_limits<size_t>::max()
				: ( size_t( cfg.maxPayloadBytes ) + kJournalHeaderBytes );

		auto inspectFile = [&]( const std::filesystem::path& path, bool isPrimary ) {
			auto raw = detail::readWholeFile( path, maxFileBytes );
			if ( !raw )
				return;
			auto ver = verifyEnvelopeWithConfig( raw.value(), cfg );
			if ( !ver )
				return;
			if ( isPrimary )
				scan.activeVerifiedHealthy = true;
			scan.highestVerifiedGeneration = std::max( scan.highestVerifiedGeneration, ver.value().generation );
		};

		inspectFile( activePathFor( slotName ), true );
		for ( uint32_t b = 0u; b < cfg.backupRingCount; ++b )
			inspectFile( backupPathFor( slotName, b ), false );
		return scan;
	}

	[[nodiscard]] static bool isValidSlotName( std::string_view slot ) noexcept {
		if ( slot.empty() || slot.size() > 240u )
			return false;
		for ( const char ch : slot ) {
			const bool ok = ( ch >= 'a' && ch <= 'z' ) || ( ch >= 'A' && ch <= 'Z' ) ||
							( ch >= '0' && ch <= '9' ) || ch == '_' || ch == '-';
			if ( !ok )
				return false;
		}
		return true;
	}

public:
	AtomicSaveJournal( std::filesystem::path rootDirectory, AtomicSaveJournalConfig config,
					   std::span<const uint8_t> authenticationKey = {} )
		: cfg_( std::move( config ) ), rootDir_( std::move( rootDirectory ) ) {
		if ( !authenticationKey.empty() ) {
			if ( authenticationKey.size() == 32u ) {
				std::memcpy( authKey_.data(), authenticationKey.data(), 32u );
			} else {
				authKey_ = Sha256::hash( authenticationKey, cfg_.enableHardwareSha256 );
			}
			hasAuthKey_ = true;
		}
	}

	AtomicSaveJournal( const AtomicSaveJournal& ) = delete;
	AtomicSaveJournal& operator=( const AtomicSaveJournal& ) = delete;

	[[nodiscard]] const AtomicSaveJournalConfig& config() const noexcept { return cfg_; }
	void setConfig( AtomicSaveJournalConfig config ) noexcept {
		std::lock_guard lock( ioMutex_ );
		cfg_ = std::move( config );
	}
	[[nodiscard]] const std::filesystem::path& rootDirectory() const noexcept { return rootDir_; }
	[[nodiscard]] std::filesystem::path slotActivePath( std::string_view slot ) const {
		return activePathFor( slot );
	}
	[[nodiscard]] std::filesystem::path slotBackupPath( std::string_view slot, uint32_t backupIndex ) const {
		return backupPathFor( slot, backupIndex );
	}

	// Build an authenticated, endian-normalized binary save image in memory.
	[[nodiscard]] engine::fx::Result<std::vector<uint8_t>, JournalError>
	sealEnvelope( std::span<const uint8_t> payload, CommitMetadata meta,
				  JournalManifest* outManifest = nullptr ) {
		const AtomicSaveJournalConfig cfg = configSnapshot();
		return sealEnvelopeWithConfig( payload, meta, cfg, outManifest );
	}

	// Strictly verifies magic, format version, header CRC32, exact length,
	// Hybrid ARM64 payload CRC32, SHA-256 digest, AND constant-time HMAC-SHA256!
	[[nodiscard]] engine::fx::Result<JournalManifest, JournalError>
	verifyEnvelope( std::span<const uint8_t> image ) const noexcept {
		const AtomicSaveJournalConfig cfg = configSnapshot();
		return verifyEnvelopeWithConfig( image, cfg );
	}

	// O(1) manifest header inspection without reading payload bytes (for UI slot lists).
	[[nodiscard]] engine::fx::Result<JournalManifest, JournalError>
	inspectManifest( const std::filesystem::path& filePath ) const noexcept {
		const int fd = ::open( filePath.c_str(), O_RDONLY | O_CLOEXEC );
		if ( fd < 0 ) {
			return engine::fx::Result<JournalManifest, JournalError>::failure(
				( errno == ENOENT || errno == ENOTDIR ) ? JournalError::FileNotFound
														: JournalError::IoOpenFailed );
		}
		std::array<uint8_t, kJournalHeaderBytes> hdr{};
		size_t got = 0u;
		while ( got < hdr.size() ) {
			const ssize_t n = ::read( fd, hdr.data() + got, hdr.size() - got );
			if ( n < 0 ) {
				if ( errno == EINTR )
					continue;
				(void)::close( fd );
				return engine::fx::Result<JournalManifest, JournalError>::failure( JournalError::IoReadFailed );
			}
			if ( n == 0 )
				break;
			got += size_t( n );
		}
		(void)::close( fd );
		if ( got < hdr.size() )
			return engine::fx::Result<JournalManifest, JournalError>::failure( JournalError::Truncated );

		const JournalManifest m = JournalManifest::decodeFrom( hdr );
		if ( m.magic != kJournalMagic )
			return engine::fx::Result<JournalManifest, JournalError>::failure( JournalError::InvalidMagic );
		if ( m.formatVersion != kJournalFormatVersion )
			return engine::fx::Result<JournalManifest, JournalError>::failure(
				JournalError::UnsupportedFormatVersion );
		if ( m.headerBytes != kJournalHeaderBytes )
			return engine::fx::Result<JournalManifest, JournalError>::failure( JournalError::InvalidHeader );
		if ( engine::core::fastCrc32Update( 0u, hdr.data(), 60u ) != m.headerCrc32 )
			return engine::fx::Result<JournalManifest, JournalError>::failure(
				JournalError::HeaderCrcMismatch );
		return engine::fx::Result<JournalManifest, JournalError>::success( m );
	}

	// Crash-safe commit: write .tmp -> F_FULLFSYNC -> verify & rotate .sav into .bak ring -> atomic rename ->
	// dir fsync.
	[[nodiscard]] engine::fx::Result<CommitReceipt, JournalError>
	commitSlot( std::string_view slotName, std::span<const uint8_t> payload, CommitMetadata meta = {} ) {
		if ( !isValidSlotName( slotName ) )
			return engine::fx::Result<CommitReceipt, JournalError>::failure( JournalError::InvalidArgument );

		std::lock_guard ioLock( ioMutex_ );

		std::error_code dirEc;
		std::filesystem::create_directories( rootDir_, dirEc );
		if ( dirEc )
			return engine::fx::Result<CommitReceipt, JournalError>::failure( JournalError::IoOpenFailed );

		detail::DirFlockGuard dirFlock;
		if ( !dirFlock.lock( rootDir_, LOCK_EX ) )
			return engine::fx::Result<CommitReceipt, JournalError>::failure( JournalError::IoOpenFailed );

		// Seed nextGeneration_ from the highest verified generation on disk across .sav & backups
		// so restarts and concurrent instances always advance monotonically.
		bool activePreVerified = false;
		bool activeVerifiedHealthy = false;
		if ( meta.generation == 0u ) {
			const DiskGenerationScan scan = scanSlotGenerationsLocked( slotName, cfg_ );
			if ( scan.highestVerifiedGeneration < std::numeric_limits<uint64_t>::max() )
				advanceNextGenerationAtLeast( scan.highestVerifiedGeneration + 1u );
			activePreVerified = true;
			activeVerifiedHealthy = scan.activeVerifiedHealthy;
		}

		const auto tSeal0 = std::chrono::steady_clock::now();
		JournalManifest manifest{};
		auto sealed = sealEnvelopeWithConfig( payload, meta, cfg_, &manifest );
		if ( !sealed )
			return engine::fx::Result<CommitReceipt, JournalError>::failure( sealed.error() );
		const double sealUs = detail::elapsedUs( tSeal0 );

		const auto tIo0 = std::chrono::steady_clock::now();
		const std::vector<uint8_t>& image = sealed.value();
		const std::filesystem::path activePath = activePathFor( slotName );

		std::string tmpTemplate = ( rootDir_ / ( std::string( slotName ) + ".tmp.XXXXXX" ) ).string();
		const int fd = ::mkstemp( tmpTemplate.data() );
		if ( fd < 0 )
			return engine::fx::Result<CommitReceipt, JournalError>::failure( JournalError::IoOpenFailed );
		(void)::fcntl( fd, F_SETFD, FD_CLOEXEC );
		(void)::fchmod( fd, 0644 );
		const std::filesystem::path tmpPath( tmpTemplate );

		if ( !detail::writeAllFd( fd, image.data(), image.size(), cfg_.writeChunkBytes ) ) {
			(void)::close( fd );
			(void)::unlink( tmpPath.c_str() );
			return engine::fx::Result<CommitReceipt, JournalError>::failure( JournalError::IoWriteFailed );
		}

		bool fileFullFsync = false;
		if ( !detail::syncFileFd( fd, cfg_.requireFullFsync, fileFullFsync ) ) {
			(void)::close( fd );
			(void)::unlink( tmpPath.c_str() );
			return engine::fx::Result<CommitReceipt, JournalError>::failure( JournalError::IoSyncFailed );
		}
		if ( ::close( fd ) != 0 ) {
			(void)::unlink( tmpPath.c_str() );
			return engine::fx::Result<CommitReceipt, JournalError>::failure( JournalError::IoWriteFailed );
		}

		uint32_t fsyncCount = 1u;
		bool rotatedBackup = false;
		bool dirFullFsync = false;

		// Promote previous active save to rotating backup ring only if verified healthy!
		std::error_code existEc;
		if ( std::filesystem::exists( activePath, existEc ) && !existEc && cfg_.backupRingCount > 0u ) {
			bool shouldPromote = true;
			if ( cfg_.verifyBackupOnRotate ) {
				if ( activePreVerified ) {
					shouldPromote = activeVerifiedHealthy;
				} else {
					const size_t maxFileBytes =
						( cfg_.maxPayloadBytes > std::numeric_limits<size_t>::max() - kJournalHeaderBytes )
							? std::numeric_limits<size_t>::max()
							: ( size_t( cfg_.maxPayloadBytes ) + kJournalHeaderBytes );
					auto prevRaw = detail::readWholeFile( activePath, maxFileBytes );
					if ( !prevRaw || !verifyEnvelopeWithConfig( prevRaw.value(), cfg_ ) )
						shouldPromote = false;
				}
			}
			if ( shouldPromote ) {
				// Stage backup BEFORE shifting older backups so a staging failure never drops backup history.
				std::filesystem::path stagedBackupPath{};
				if ( !detail::stageBackupUnique( activePath, rootDir_, slotName, cfg_.writeChunkBytes,
												 cfg_.requireFullFsync, stagedBackupPath ) ) {
					(void)::unlink( tmpPath.c_str() );
					return engine::fx::Result<CommitReceipt, JournalError>::failure(
						JournalError::IoWriteFailed );
				}
				for ( uint32_t i = cfg_.backupRingCount - 1u; i >= 1u; --i ) {
					const auto srcBak = backupPathFor( slotName, i - 1u );
					const auto dstBak = backupPathFor( slotName, i );
					if ( std::filesystem::exists( srcBak, existEc ) && !existEc )
						(void)::rename( srcBak.c_str(), dstBak.c_str() );
				}
				const auto bak0 = backupPathFor( slotName, 0u );
				if ( ::rename( stagedBackupPath.c_str(), bak0.c_str() ) != 0 ) {
					(void)::unlink( stagedBackupPath.c_str() );
					(void)::unlink( tmpPath.c_str() );
					return engine::fx::Result<CommitReceipt, JournalError>::failure(
						JournalError::IoRenameFailed );
				}
				rotatedBackup = true;
				if ( !detail::syncDirectoryPath( rootDir_, cfg_.requireFullFsync, dirFullFsync ) ) {
					(void)::unlink( tmpPath.c_str() );
					return engine::fx::Result<CommitReceipt, JournalError>::failure(
						JournalError::IoSyncFailed );
				}
				++fsyncCount;
			}
		}

		// Atomic POSIX rename replaces active directory entry with the flushed .tmp inode.
		if ( ::rename( tmpPath.c_str(), activePath.c_str() ) != 0 ) {
			(void)::unlink( tmpPath.c_str() );
			return engine::fx::Result<CommitReceipt, JournalError>::failure( JournalError::IoRenameFailed );
		}

		bool finalDirFullFsync = false;
		if ( !detail::syncDirectoryPath( rootDir_, cfg_.requireFullFsync, finalDirFullFsync ) )
			return engine::fx::Result<CommitReceipt, JournalError>::failure( JournalError::IoSyncFailed );
		++fsyncCount;

		CommitReceipt receipt{};
		receipt.manifest = manifest;
		receipt.activePath = activePath;
		receipt.totalDiskBytes = uint64_t( image.size() );
		receipt.fsyncCount = fsyncCount;
		receipt.usedFullFsync = fileFullFsync || finalDirFullFsync;
		receipt.rotatedBackup = rotatedBackup;
		receipt.sealUs = sealUs;
		receipt.ioCommitUs = detail::elapsedUs( tIo0 );
		return engine::fx::Result<CommitReceipt, JournalError>::success( std::move( receipt ) );
	}

	// Load active slot; on ANY corruption, truncation, CRC/SHA-256/HMAC mismatch,
	// automatically recover from the newest verified backup slot with full RecoveryReport!
	[[nodiscard]] engine::fx::Result<RecoveredSave, JournalError>
	loadWithRecovery( std::string_view slotName ) const {
		if ( !isValidSlotName( slotName ) )
			return engine::fx::Result<RecoveredSave, JournalError>::failure( JournalError::InvalidArgument );

		std::lock_guard ioLock( ioMutex_ );

		detail::DirFlockGuard dirFlock;
		int lockErr = 0;
		if ( !dirFlock.lock( rootDir_, LOCK_SH, &lockErr ) ) {
			if ( lockErr == ENOENT || lockErr == ENOTDIR )
				return engine::fx::Result<RecoveredSave, JournalError>::failure( JournalError::FileNotFound );
			return engine::fx::Result<RecoveredSave, JournalError>::failure( JournalError::IoOpenFailed );
		}

		const auto t0 = std::chrono::steady_clock::now();
		RecoveryReport report{};
		report.diagnostics.reserve( size_t( cfg_.backupRingCount ) + 1u );

		auto tryCandidate = [&]( const std::filesystem::path& path, SlotOrigin origin,
								 uint32_t backupIdx ) -> std::pair<bool, RecoveredSave> {
			SlotDiagnostic diag{};
			diag.path = path;
			diag.origin = origin;
			diag.backupIndex = backupIdx;

			const size_t maxFileBytes =
				( cfg_.maxPayloadBytes > std::numeric_limits<size_t>::max() - kJournalHeaderBytes )
					? std::numeric_limits<size_t>::max()
					: ( size_t( cfg_.maxPayloadBytes ) + kJournalHeaderBytes );
			auto raw = detail::readWholeFile( path, maxFileBytes );
			if ( !raw ) {
				diag.error = raw.error();
				report.diagnostics.push_back( diag );
				return { false, {} };
			}
			diag.fileBytes = uint64_t( raw.value().size() );
			if ( raw.value().size() >= kJournalHeaderBytes ) {
				diag.observedGeneration = endian::loadLe64( raw.value().data() + 16u );
			}

			auto verified = verifyEnvelopeWithConfig( raw.value(), cfg_ );
			if ( !verified ) {
				diag.error = verified.error();
				report.diagnostics.push_back( diag );
				return { false, {} };
			}

			diag.error = JournalError::Ok;
			diag.observedGeneration = verified.value().generation;
			report.diagnostics.push_back( diag );

			RecoveredSave out{};
			out.manifest = verified.value();
			const size_t payloadLen = size_t( out.manifest.payloadBytes );
			out.payload.assign( raw.value().begin() + ptrdiff_t( kJournalHeaderBytes ),
								raw.value().begin() + ptrdiff_t( kJournalHeaderBytes + payloadLen ) );
			return { true, std::move( out ) };
		};

		// 1. Primary slot (.sav)
		auto [primaryOk, primarySave] = tryCandidate( activePathFor( slotName ), SlotOrigin::Primary, 0u );
		if ( primaryOk ) {
			report.loadedFrom = SlotOrigin::Primary;
			report.backupIndex = 0u;
			report.recoveredFromBackup = false;
			report.primaryError = JournalError::Ok;
			report.verifyUs = detail::elapsedUs( t0 );
			primarySave.report = std::move( report );
			return engine::fx::Result<RecoveredSave, JournalError>::success( std::move( primarySave ) );
		}

		report.primaryError = report.diagnostics.front().error;

		// 2. Scan rotating backup ring (.bak0 .. .bak{K-1}) and pick newest verified generation!
		bool foundBackup = false;
		RecoveredSave bestBackup{};
		uint32_t bestBackupIdx = 0u;
		uint64_t bestGen = 0u;

		for ( uint32_t b = 0u; b < cfg_.backupRingCount; ++b ) {
			auto [bakOk, bakSave] = tryCandidate( backupPathFor( slotName, b ), SlotOrigin::Backup, b );
			if ( bakOk && ( !foundBackup || bakSave.manifest.generation > bestGen ) ) {
				foundBackup = true;
				bestGen = bakSave.manifest.generation;
				bestBackupIdx = b;
				bestBackup = std::move( bakSave );
			}
		}

		if ( foundBackup ) {
			report.loadedFrom = SlotOrigin::Backup;
			report.backupIndex = bestBackupIdx;
			report.recoveredFromBackup = true;
			report.verifyUs = detail::elapsedUs( t0 );
			bestBackup.report = std::move( report );
			return engine::fx::Result<RecoveredSave, JournalError>::success( std::move( bestBackup ) );
		}

		// Distinguish "slot does not exist at all" vs "corrupted across all slots".
		bool anyExisted = false;
		for ( const auto& d : report.diagnostics ) {
			if ( d.error != JournalError::FileNotFound )
				anyExisted = true;
		}
		return engine::fx::Result<RecoveredSave, JournalError>::failure(
			anyExisted ? JournalError::AllSlotsCorrupted : JournalError::FileNotFound );
	}
};

} // namespace engine::persistence::frontier
