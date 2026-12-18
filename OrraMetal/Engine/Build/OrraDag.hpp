#pragma once

#include "Engine/Build/OrraDag.h"
#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Cooker/AssetValidator.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/PresetLibrary.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include "Engine/Streaming/AssetBundlePack.hpp"
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <queue>
#include <random>
#include <set>
#include <shared_mutex>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <Availability.h>
#include <CommonCrypto/CommonDigest.h>
#include <crt_externs.h>
#include <fcntl.h>
#include <mach/mach.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/attr.h>
#include <sys/clonefile.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/vnode.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::build {

namespace detail {

inline uint64_t nowUtcSeconds() noexcept {
	return static_cast<uint64_t>( std::time( nullptr ) );
}

inline uint64_t monotonicNowNs() noexcept {
	return static_cast<uint64_t>( std::chrono::duration_cast<std::chrono::nanoseconds>(
									  std::chrono::steady_clock::now().time_since_epoch() )
									  .count() );
}

inline struct timespec realtimeNowTimespec() noexcept {
	struct timespec ts{};
	(void)::clock_gettime( CLOCK_REALTIME, &ts );
	return ts;
}

inline bool isTimestampAtOrAfter( int64_t sec, int64_t nsec, const struct timespec& ref ) noexcept {
	const int64_t refSec = static_cast<int64_t>( ref.tv_sec );
	const int64_t refNsec = static_cast<int64_t>( ref.tv_nsec );
	return ( sec > refSec ) || ( sec == refSec && nsec >= refNsec );
}

inline bool isTimespecAtOrAfter( const struct timespec& a, const struct timespec& ref ) noexcept {
	return isTimestampAtOrAfter( static_cast<int64_t>( a.tv_sec ), static_cast<int64_t>( a.tv_nsec ), ref );
}

inline uint64_t currentProcessPhysFootprintBytes() noexcept {
	task_vm_info_data_t info{};
	mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
	if ( ::task_info( mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>( &info ), &count ) ==
		 KERN_SUCCESS ) {
		return static_cast<uint64_t>( info.phys_footprint );
	}
	return 0u;
}

inline bool isSafeRelativeArtifactPath( std::string_view rel ) noexcept {
	if ( rel.empty() || rel.front() == '/' || rel.front() == '\\' ||
		 rel.find( '\0' ) != std::string_view::npos )
		return false;
	size_t pos = 0u;
	while ( pos <= rel.size() ) {
		const size_t sep = rel.find( '/', pos );
		const std::string_view comp =
			( sep == std::string_view::npos ) ? rel.substr( pos ) : rel.substr( pos, sep - pos );
		if ( comp.empty() || comp == "." || comp == ".." || comp.find( '\\' ) != std::string_view::npos )
			return false;
		if ( sep == std::string_view::npos )
			break;
		pos = sep + 1u;
	}
	return true;
}

inline uint64_t nextTempSeq() noexcept {
	static std::atomic<uint64_t> seq{ 1u };
	return seq.fetch_add( 1u, std::memory_order_relaxed );
}

inline bool writeAllFd( int fd, const void* data, size_t bytes ) noexcept {
	const auto* p = static_cast<const uint8_t*>( data );
	size_t written = 0u;
	while ( written < bytes ) {
		const ssize_t n = ::write( fd, p + written, bytes - written );
		if ( n < 0 ) {
			if ( errno == EINTR )
				continue;
			return false;
		}
		if ( n == 0 )
			return false;
		written += static_cast<size_t>( n );
	}
	return true;
}

inline bool barrierSyncFd( int fd ) noexcept {
#if defined( __APPLE__ ) && defined( F_BARRIERFSYNC )
	if ( ::fcntl( fd, F_BARRIERFSYNC ) == 0 )
		return true;
#endif
	return ::fsync( fd ) == 0;
}

inline bool fullSyncFd( int fd ) noexcept {
#if defined( __APPLE__ ) && defined( F_FULLFSYNC )
	if ( ::fcntl( fd, F_FULLFSYNC ) == 0 )
		return true;
#endif
	return ::fsync( fd ) == 0;
}

inline void fsyncParentDir( const std::filesystem::path& path, bool fullSync = false ) noexcept {
	const std::filesystem::path parent =
		path.has_parent_path() ? path.parent_path() : std::filesystem::path( "." );
	const int dfd = ::open( parent.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC );
	if ( dfd >= 0 ) {
		if ( fullSync )
			(void)fullSyncFd( dfd );
		else
			(void)barrierSyncFd( dfd );
		::close( dfd );
	}
}

inline DagResult<engine::fx::Unit> atomicWriteBytes( const std::filesystem::path& dstPath,
													 std::span<const uint8_t> bytes, uint32_t modeBits = 0644u,
													 bool fullSync = false ) {
	std::error_code ec;
	if ( dstPath.has_parent_path() ) {
		std::filesystem::create_directories( dstPath.parent_path(), ec );
		if ( ec ) {
			return dagErr<engine::fx::Unit>( DagStatus::IoError, dstPath.string(),
											 "failed to create parent directories: " + ec.message() );
		}
	}

	const std::filesystem::path tmpPath =
		dstPath.string() + ".tmp." + std::to_string( ::getpid() ) + "." + std::to_string( nextTempSeq() );
	const int fd = ::open( tmpPath.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC,
						   static_cast<mode_t>( modeBits & 0777u ) );
	if ( fd < 0 ) {
		return dagErr<engine::fx::Unit>( DagStatus::IoError, tmpPath.string(),
										 std::string( "open failed: " ) + std::strerror( errno ) );
	}

	const bool wrote = bytes.empty() || writeAllFd( fd, bytes.data(), bytes.size() );
	const bool synced = wrote && ( fullSync ? fullSyncFd( fd ) : barrierSyncFd( fd ) );
	const int closeRc = ::close( fd );
	if ( !wrote || !synced || closeRc != 0 ) {
		const int savedErr = errno;
		::unlink( tmpPath.c_str() );
		return dagErr<engine::fx::Unit>( DagStatus::IoError, tmpPath.string(),
										 std::string( "write/sync failed: " ) + std::strerror( savedErr ) );
	}

	if ( ::chmod( tmpPath.c_str(), static_cast<mode_t>( modeBits & 0777u ) ) != 0 ) {
		const int savedErr = errno;
		::unlink( tmpPath.c_str() );
		return dagErr<engine::fx::Unit>( DagStatus::IoError, tmpPath.string(),
										 std::string( "chmod failed: " ) + std::strerror( savedErr ) );
	}

	if ( ::rename( tmpPath.c_str(), dstPath.c_str() ) != 0 ) {
		const int savedErr = errno;
		::unlink( tmpPath.c_str() );
		return dagErr<engine::fx::Unit>( DagStatus::IoError, dstPath.string(),
										 std::string( "rename failed: " ) + std::strerror( savedErr ) );
	}

	fsyncParentDir( dstPath, fullSync );
	return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
}

inline DagResult<engine::fx::Unit> atomicCreateBytesExclusive( const std::filesystem::path& dstPath,
															   std::span<const uint8_t> bytes,
															   uint32_t modeBits = 0444u,
															   bool fullSync = true ) {
	std::error_code ec;
	if ( dstPath.has_parent_path() ) {
		std::filesystem::create_directories( dstPath.parent_path(), ec );
		if ( ec ) {
			return dagErr<engine::fx::Unit>( DagStatus::IoError, dstPath.string(),
											 "failed to create parent directories: " + ec.message() );
		}
	}

	const std::filesystem::path tmpPath =
		dstPath.string() + ".tmp." + std::to_string( ::getpid() ) + "." + std::to_string( nextTempSeq() );
	const int fd = ::open( tmpPath.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC,
						   static_cast<mode_t>( modeBits & 0777u ) );
	if ( fd < 0 ) {
		return dagErr<engine::fx::Unit>( DagStatus::IoError, tmpPath.string(),
										 std::string( "open failed: " ) + std::strerror( errno ) );
	}

	const bool wrote = bytes.empty() || writeAllFd( fd, bytes.data(), bytes.size() );
	const bool synced = wrote && ( fullSync ? fullSyncFd( fd ) : barrierSyncFd( fd ) );
	const int closeRc = ::close( fd );
	if ( !wrote || !synced || closeRc != 0 ) {
		const int savedErr = errno;
		::unlink( tmpPath.c_str() );
		return dagErr<engine::fx::Unit>( DagStatus::IoError, tmpPath.string(),
										 std::string( "write/sync failed: " ) + std::strerror( savedErr ) );
	}

	if ( ::chmod( tmpPath.c_str(), static_cast<mode_t>( modeBits & 0777u ) ) != 0 ) {
		const int savedErr = errno;
		::unlink( tmpPath.c_str() );
		return dagErr<engine::fx::Unit>( DagStatus::IoError, tmpPath.string(),
										 std::string( "chmod failed: " ) + std::strerror( savedErr ) );
	}

	int rc = ::renamex_np( tmpPath.c_str(), dstPath.c_str(), RENAME_EXCL );
	if ( rc != 0 && errno == ENOTSUP ) {
		// Fallback for non-APFS volumes lacking RENAME_EXCL: link(2) is atomic and fails with EEXIST.
		if ( ::link( tmpPath.c_str(), dstPath.c_str() ) == 0 ) {
			::unlink( tmpPath.c_str() );
			rc = 0;
		}
	}
	if ( rc != 0 ) {
		const int savedErr = errno;
		::unlink( tmpPath.c_str() );
		if ( savedErr == EEXIST ) {
			return dagErr<engine::fx::Unit>( DagStatus::VersionAlreadyExists, dstPath.string(),
											 "immutable target already exists" );
		}
		return dagErr<engine::fx::Unit>( DagStatus::IoError, dstPath.string(),
										 std::string( "exclusive rename failed: " ) +
											 std::strerror( savedErr ) );
	}

	fsyncParentDir( dstPath, fullSync );
	return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
}

inline DagResult<engine::fx::Unit> atomicWriteText( const std::filesystem::path& dstPath, std::string_view text,
													uint32_t modeBits = 0644u, bool fullSync = false ) {
	const std::span<const uint8_t> bytes( reinterpret_cast<const uint8_t*>( text.data() ), text.size() );
	return atomicWriteBytes( dstPath, bytes, modeBits, fullSync );
}

inline DagResult<std::vector<uint8_t>> readFileBytes( const std::filesystem::path& path ) {
	const int fd = ::open( path.c_str(), O_RDONLY | O_CLOEXEC );
	if ( fd < 0 ) {
		return dagErr<std::vector<uint8_t>>( DagStatus::IoError, path.string(),
											 std::string( "open failed: " ) + std::strerror( errno ) );
	}
	struct stat st{};
	if ( ::fstat( fd, &st ) != 0 || st.st_size < 0 ) {
		const int savedErr = errno;
		::close( fd );
		return dagErr<std::vector<uint8_t>>( DagStatus::IoError, path.string(),
											 std::string( "fstat failed: " ) + std::strerror( savedErr ) );
	}
	const size_t total = static_cast<size_t>( st.st_size );
	std::vector<uint8_t> out( total );
	size_t done = 0u;
	while ( done < total ) {
		const ssize_t n = ::read( fd, out.data() + done, total - done );
		if ( n < 0 ) {
			if ( errno == EINTR )
				continue;
			const int savedErr = errno;
			::close( fd );
			return dagErr<std::vector<uint8_t>>( DagStatus::IoError, path.string(),
												 std::string( "read failed: " ) + std::strerror( savedErr ) );
		}
		if ( n == 0 )
			break;
		done += static_cast<size_t>( n );
	}
	::close( fd );
	out.resize( done );
	return dagOk<std::vector<uint8_t>>( std::move( out ) );
}

// Lightweight, thread-locally re-entrant, O_CLOEXEC, EINTR-safe flock(2) guard for CAS/index/version
// synchronization (strictly inner to TwoPhaseJobLock to guarantee deadlock-free lock ordering).
class ScopedFileLock {
	struct HeldEntry {
		int fd = -1;
		bool exclusive = false;
		uint32_t depth = 0u;
	};

	static std::unordered_map<std::string, HeldEntry>& threadLocks() {
		thread_local std::unordered_map<std::string, HeldEntry> map;
		return map;
	}

	std::string key_{};
	bool held_ = false;

	explicit ScopedFileLock( std::string key ) noexcept : key_( std::move( key ) ), held_( true ) {}

	static DagResult<ScopedFileLock> acquireImpl( const std::filesystem::path& lockPath, bool exclusive ) {
		if ( lockPath.empty() )
			return dagOk<ScopedFileLock>( ScopedFileLock{} );
		const std::filesystem::path normPath = lockPath.lexically_normal();
		const std::string key = normPath.generic_string();
		auto& map = threadLocks();
		if ( auto it = map.find( key ); it != map.end() ) {
			if ( exclusive && !it->second.exclusive ) {
				int rc = 0;
				do {
					rc = ::flock( it->second.fd, LOCK_EX );
				} while ( rc != 0 && errno == EINTR );
				if ( rc != 0 ) {
					return dagErr<ScopedFileLock>( DagStatus::LockFailed, normPath.string(),
												   std::string( "flock upgrade failed: " ) +
													   std::strerror( errno ) );
				}
				it->second.exclusive = true;
			}
			++it->second.depth;
			return dagOk<ScopedFileLock>( ScopedFileLock( key ) );
		}

		int fd = ::open( normPath.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0644 );
		if ( fd < 0 && errno == ENOENT && normPath.has_parent_path() ) {
			std::error_code ec;
			std::filesystem::create_directories( normPath.parent_path(), ec );
			if ( ec ) {
				return dagErr<ScopedFileLock>( DagStatus::LockFailed, normPath.string(),
											   "failed to create lock directory: " + ec.message() );
			}
			fd = ::open( normPath.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0644 );
		}
		if ( fd < 0 ) {
			return dagErr<ScopedFileLock>( DagStatus::LockFailed, normPath.string(),
										   std::string( "open store lock failed: " ) + std::strerror( errno ) );
		}
		const int op = exclusive ? LOCK_EX : LOCK_SH;
		int rc = 0;
		do {
			rc = ::flock( fd, op );
		} while ( rc != 0 && errno == EINTR );
		if ( rc != 0 ) {
			const int savedErr = errno;
			::close( fd );
			return dagErr<ScopedFileLock>( DagStatus::LockFailed, normPath.string(),
										   std::string( "flock store lock failed: " ) +
											   std::strerror( savedErr ) );
		}
		map.emplace( key, HeldEntry{ fd, exclusive, 1u } );
		return dagOk<ScopedFileLock>( ScopedFileLock( key ) );
	}

public:
	ScopedFileLock() = default;
	~ScopedFileLock() { release(); }

	ScopedFileLock( const ScopedFileLock& ) = delete;
	ScopedFileLock& operator=( const ScopedFileLock& ) = delete;

	ScopedFileLock( ScopedFileLock&& other ) noexcept : key_( std::move( other.key_ ) ), held_( other.held_ ) {
		other.held_ = false;
		other.key_.clear();
	}

	ScopedFileLock& operator=( ScopedFileLock&& other ) noexcept {
		if ( this != &other ) {
			release();
			key_ = std::move( other.key_ );
			held_ = other.held_;
			other.held_ = false;
			other.key_.clear();
		}
		return *this;
	}

	[[nodiscard]] static DagResult<ScopedFileLock> acquireExclusive( const std::filesystem::path& p ) {
		return acquireImpl( p, true );
	}

	[[nodiscard]] static DagResult<ScopedFileLock> acquireShared( const std::filesystem::path& p ) {
		return acquireImpl( p, false );
	}

	void release() noexcept {
		if ( !held_ )
			return;
		held_ = false;
		auto& map = threadLocks();
		if ( auto it = map.find( key_ ); it != map.end() ) {
			if ( it->second.depth > 1u ) {
				--it->second.depth;
			} else {
				if ( it->second.fd >= 0 )
					::close( it->second.fd );
				map.erase( it );
			}
		}
		key_.clear();
	}
};

inline void appendJsonEscaped( std::ostream& os, std::string_view s ) {
	static constexpr char kHex[] = "0123456789abcdef";
	os << '"';
	for ( const unsigned char ch : s ) {
		switch ( ch ) {
			case '"':
				os << "\\\"";
				break;
			case '\\':
				os << "\\\\";
				break;
			case '\b':
				os << "\\b";
				break;
			case '\f':
				os << "\\f";
				break;
			case '\n':
				os << "\\n";
				break;
			case '\r':
				os << "\\r";
				break;
			case '\t':
				os << "\\t";
				break;
			default:
				if ( ch < 0x20u ) {
					os << "\\u00" << kHex[( ch >> 4u ) & 0x0Fu] << kHex[ch & 0x0Fu];
				} else {
					os << static_cast<char>( ch );
				}
				break;
		}
	}
	os << '"';
}

// Bounds-checked binary writer & reader for CRC32-protected persistent indexes and manifests.
class BinaryWriter {
	std::vector<uint8_t> buf_{};

public:
	void reserve( size_t n ) { buf_.reserve( n ); }
	[[nodiscard]] const std::vector<uint8_t>& bytes() const noexcept { return buf_; }
	[[nodiscard]] std::vector<uint8_t> take() noexcept { return std::move( buf_ ); }

	template <class T> void writePod( const T& v ) {
		const size_t off = buf_.size();
		buf_.resize( off + sizeof( T ) );
		std::memcpy( buf_.data() + off, &v, sizeof( T ) );
	}

	void writeU32( uint32_t v ) { writePod( v ); }
	void writeI32( int32_t v ) { writePod( v ); }
	void writeU64( uint64_t v ) { writePod( v ); }
	void writeI64( int64_t v ) { writePod( v ); }

	void writeDigest( const Digest256& d ) {
		const size_t off = buf_.size();
		buf_.resize( off + d.bytes.size() );
		std::memcpy( buf_.data() + off, d.bytes.data(), d.bytes.size() );
	}

	void writeString( std::string_view s ) {
		writeU32( static_cast<uint32_t>( s.size() ) );
		if ( !s.empty() ) {
			const size_t off = buf_.size();
			buf_.resize( off + s.size() );
			std::memcpy( buf_.data() + off, s.data(), s.size() );
		}
	}
};

class BinaryReader {
	const uint8_t* data_ = nullptr;
	size_t size_ = 0u;
	size_t pos_ = 0u;

public:
	BinaryReader( const uint8_t* data, size_t size ) noexcept : data_( data ), size_( size ) {}

	[[nodiscard]] size_t remaining() const noexcept { return size_ - pos_; }

	template <class T> [[nodiscard]] bool readPod( T& out ) noexcept {
		if ( sizeof( T ) > remaining() )
			return false;
		std::memcpy( &out, data_ + pos_, sizeof( T ) );
		pos_ += sizeof( T );
		return true;
	}

	[[nodiscard]] bool readU32( uint32_t& out ) noexcept { return readPod( out ); }
	[[nodiscard]] bool readI32( int32_t& out ) noexcept { return readPod( out ); }
	[[nodiscard]] bool readU64( uint64_t& out ) noexcept { return readPod( out ); }
	[[nodiscard]] bool readI64( int64_t& out ) noexcept { return readPod( out ); }

	[[nodiscard]] bool readDigest( Digest256& out ) noexcept {
		if ( out.bytes.size() > remaining() )
			return false;
		std::memcpy( out.bytes.data(), data_ + pos_, out.bytes.size() );
		pos_ += out.bytes.size();
		return true;
	}

	[[nodiscard]] bool readString( std::string& out, uint32_t maxLen = 1u << 24 ) {
		uint32_t len = 0u;
		if ( !readU32( len ) || len > maxLen || static_cast<size_t>( len ) > remaining() )
			return false;
		out.assign( reinterpret_cast<const char*>( data_ + pos_ ), len );
		pos_ += len;
		return true;
	}
};

struct EnvelopeHeader {
	uint32_t magic = 0u;
	uint32_t version = 1u;
	uint32_t payloadCrc32 = 0u;
	uint32_t reserved = 0u;
	uint64_t payloadBytes = 0u;
};
static_assert( sizeof( EnvelopeHeader ) == 24u );

inline std::vector<uint8_t> wrapEnvelope( uint32_t magic, uint32_t version, std::span<const uint8_t> payload ) {
	EnvelopeHeader hdr{};
	hdr.magic = magic;
	hdr.version = version;
	hdr.payloadCrc32 = engine::core::fastCrc32( payload );
	hdr.payloadBytes = payload.size();
	std::vector<uint8_t> out( sizeof( EnvelopeHeader ) + payload.size() );
	std::memcpy( out.data(), &hdr, sizeof( EnvelopeHeader ) );
	if ( !payload.empty() )
		std::memcpy( out.data() + sizeof( EnvelopeHeader ), payload.data(), payload.size() );
	return out;
}

inline DagResult<std::span<const uint8_t>> unwrapEnvelope( std::span<const uint8_t> fileBytes,
														   uint32_t expectedMagic, uint32_t expectedVersion,
														   std::string_view label ) {
	if ( fileBytes.size() < sizeof( EnvelopeHeader ) ) {
		return dagErr<std::span<const uint8_t>>( DagStatus::CasCorrupt, std::string( label ),
												 "truncated binary envelope header" );
	}
	EnvelopeHeader hdr{};
	std::memcpy( &hdr, fileBytes.data(), sizeof( EnvelopeHeader ) );
	if ( hdr.magic != expectedMagic || hdr.version != expectedVersion ) {
		return dagErr<std::span<const uint8_t>>( DagStatus::CasCorrupt, std::string( label ),
												 "envelope magic or version mismatch" );
	}
	if ( sizeof( EnvelopeHeader ) + hdr.payloadBytes != fileBytes.size() ) {
		return dagErr<std::span<const uint8_t>>( DagStatus::CasCorrupt, std::string( label ),
												 "envelope payload size mismatch" );
	}
	const std::span<const uint8_t> payload =
		fileBytes.subspan( sizeof( EnvelopeHeader ), static_cast<size_t>( hdr.payloadBytes ) );
	const uint32_t actualCrc = engine::core::fastCrc32( payload );
	if ( actualCrc != hdr.payloadCrc32 ) {
		return dagErr<std::span<const uint8_t>>( DagStatus::CasCorrupt, std::string( label ),
												 "envelope CRC32 verification failed" );
	}
	return dagOk<std::span<const uint8_t>>( payload );
}

inline std::string readSysctlString( const char* key ) {
	size_t len = 0u;
	if ( ::sysctlbyname( key, nullptr, &len, nullptr, 0u ) != 0 || len == 0u )
		return {};
	std::string out( len, '\0' );
	if ( ::sysctlbyname( key, out.data(), &len, nullptr, 0u ) != 0 )
		return {};
	while ( !out.empty() && out.back() == '\0' )
		out.pop_back();
	return out;
}

inline std::string hostPlatformFingerprint() {
	static const std::string cached = []() {
		std::string cpu = readSysctlString( "machdep.cpu.brand_string" );
		std::string osVer = readSysctlString( "kern.osversion" );
		std::string arch = readSysctlString( "hw.machine" );
		if ( cpu.empty() )
			cpu = "apple-silicon";
		if ( osVer.empty() )
			osVer = "darwin";
		if ( arch.empty() )
			arch = "arm64";
		return arch + "|" + osVer + "|" + cpu;
	}();
	return cached;
}

// ============================================================================
// Exact Student-t & Mann-Whitney U Statistical Math (Regularized Incomplete Beta)
// ============================================================================

inline double betacf( double a, double b, double x ) noexcept {
	constexpr int kMaxIter = 200;
	constexpr double kEps = 1e-13;
	constexpr double kTiny = 1e-30;
	const double qab = a + b;
	const double qap = a + 1.0;
	const double qam = a - 1.0;
	double c = 1.0;
	double d = 1.0 - qab * x / qap;
	if ( std::abs( d ) < kTiny )
		d = kTiny;
	d = 1.0 / d;
	double h = d;
	for ( int m = 1; m <= kMaxIter; ++m ) {
		const double dm = static_cast<double>( m );
		const double m2 = 2.0 * dm;
		double aa = dm * ( b - dm ) * x / ( ( qam + m2 ) * ( a + m2 ) );
		d = 1.0 + aa * d;
		if ( std::abs( d ) < kTiny )
			d = kTiny;
		c = 1.0 + aa / c;
		if ( std::abs( c ) < kTiny )
			c = kTiny;
		d = 1.0 / d;
		h *= d * c;
		aa = -( a + dm ) * ( qab + dm ) * x / ( ( a + m2 ) * ( qap + m2 ) );
		d = 1.0 + aa * d;
		if ( std::abs( d ) < kTiny )
			d = kTiny;
		c = 1.0 + aa / c;
		if ( std::abs( c ) < kTiny )
			c = kTiny;
		d = 1.0 / d;
		const double del = d * c;
		h *= del;
		if ( std::abs( del - 1.0 ) < kEps )
			break;
	}
	return h;
}

inline double regularizedIncompleteBeta( double a, double b, double x ) noexcept {
	if ( x <= 0.0 )
		return 0.0;
	if ( x >= 1.0 )
		return 1.0;
	const double lnBt = std::lgamma( a + b ) - std::lgamma( a ) - std::lgamma( b ) + a * std::log( x ) +
						b * std::log( 1.0 - x );
	const double bt = std::exp( lnBt );
	if ( x < ( a + 1.0 ) / ( a + b + 2.0 ) )
		return bt * betacf( a, b, x ) / a;
	return 1.0 - bt * betacf( b, a, 1.0 - x ) / b;
}

inline double studentTTwoTailedPValue( double absT, double df ) noexcept {
	if ( !std::isfinite( absT ) || !std::isfinite( df ) || df <= 0.0 )
		return 1.0;
	if ( absT <= 0.0 )
		return 1.0;
	const double x = df / ( df + absT * absT );
	return std::clamp( regularizedIncompleteBeta( 0.5 * df, 0.5, x ), 0.0, 1.0 );
}

inline double studentTCriticalTwoTailed( double df, double alpha = 0.05 ) noexcept {
	if ( df <= 0.0 || alpha <= 0.0 || alpha >= 1.0 )
		return 1.95996398454;
	double lo = 0.0;
	double hi = 16.0;
	while ( studentTTwoTailedPValue( hi, df ) > alpha && hi < 1e6 )
		hi *= 2.0;
	for ( int i = 0; i < 64; ++i ) {
		const double mid = 0.5 * ( lo + hi );
		if ( studentTTwoTailedPValue( mid, df ) > alpha )
			lo = mid;
		else
			hi = mid;
	}
	return 0.5 * ( lo + hi );
}

struct MannWhitneyResult {
	double uMin = 0.0;
	double uB = 0.0;
	double mu = 0.0;
	double pValue = 1.0;
	bool slowerDirection = false;
};

inline MannWhitneyResult mannWhitneyFull( std::span<const double> a, std::span<const double> b ) {
	const size_t nA = a.size();
	const size_t nB = b.size();
	if ( nA == 0u || nB == 0u )
		return {};

	struct RankedItem {
		double val = 0.0;
		bool isB = false;
	};
	std::vector<RankedItem> all;
	all.reserve( nA + nB );
	for ( const double v : a )
		all.push_back( { v, false } );
	for ( const double v : b )
		all.push_back( { v, true } );
	std::sort( all.begin(), all.end(),
			   []( const RankedItem& x, const RankedItem& y ) { return x.val < y.val; } );

	double rankSumA = 0.0;
	double tieSum = 0.0;
	size_t i = 0u;
	while ( i < all.size() ) {
		size_t j = i + 1u;
		while ( j < all.size() && all[j].val == all[i].val )
			++j;
		const double avgRank = 0.5 * static_cast<double>( ( i + 1u ) + j );
		const double count = static_cast<double>( j - i );
		if ( count > 1.0 )
			tieSum += ( count * count * count - count );
		for ( size_t k = i; k < j; ++k ) {
			if ( !all[k].isB )
				rankSumA += avgRank;
		}
		i = j;
	}

	const double dA = static_cast<double>( nA );
	const double dB = static_cast<double>( nB );
	const double dN = dA + dB;
	const double uA = rankSumA - 0.5 * dA * ( dA + 1.0 );
	const double uB = dA * dB - uA;
	const double uMin = std::min( uA, uB );
	const double mu = 0.5 * dA * dB;
	const double denom = dN * ( dN - 1.0 );
	const double var = ( denom > 0.0 ) ? ( dA * dB / 12.0 ) * ( ( dN + 1.0 ) - tieSum / denom ) : 0.0;
	MannWhitneyResult out{};
	out.uMin = uMin;
	out.uB = uB;
	out.mu = mu;
	out.slowerDirection = ( uB > mu );
	if ( var <= 0.0 ) {
		out.pValue = 1.0;
		return out;
	}
	const double z = std::max( 0.0, std::abs( uB - mu ) - 0.5 ) / std::sqrt( var );
	out.pValue = std::clamp( std::erfc( z / std::sqrt( 2.0 ) ), 0.0, 1.0 );
	return out;
}

inline double quantileSorted( const std::vector<double>& sorted, double q ) noexcept {
	if ( sorted.empty() )
		return 0.0;
	if ( sorted.size() == 1u )
		return sorted.front();
	const double pos = std::clamp( q, 0.0, 1.0 ) * static_cast<double>( sorted.size() - 1u );
	const size_t lo = static_cast<size_t>( std::floor( pos ) );
	const size_t hi = std::min( sorted.size() - 1u, lo + 1u );
	const double frac = pos - static_cast<double>( lo );
	return sorted[lo] * ( 1.0 - frac ) + sorted[hi] * frac;
}

inline AbSummaryStats summarizeSamples( const std::vector<double>& values, uint64_t maxRss,
										uint64_t artifactBytes ) {
	AbSummaryStats s{};
	s.maxPeakRssBytes = maxRss;
	s.artifactBytes = artifactBytes;
	if ( values.empty() )
		return s;
	std::vector<double> sorted = values;
	std::sort( sorted.begin(), sorted.end() );
	const double sum = std::accumulate( sorted.begin(), sorted.end(), 0.0 );
	s.meanMs = sum / static_cast<double>( sorted.size() );
	if ( sorted.size() > 1u ) {
		double sq = 0.0;
		for ( const double v : sorted ) {
			const double diff = v - s.meanMs;
			sq += diff * diff;
		}
		s.stddevMs = std::sqrt( sq / static_cast<double>( sorted.size() - 1u ) );
	}
	s.minMs = sorted.front();
	s.maxMs = sorted.back();
	s.p50Ms = quantileSorted( sorted, 0.50 );
	s.p95Ms = quantileSorted( sorted, 0.95 );
	s.p99Ms = quantileSorted( sorted, 0.99 );
	return s;
}

} // namespace detail

// ============================================================================
// AbComparisonResult Serialization (RFC 8259 JSON + Markdown Scorecard)
// ============================================================================

inline std::string AbComparisonResult::toJson() const {
	std::ostringstream oss;
	oss << std::fixed << std::setprecision( 6 );
	oss << "{\n";
	oss << "  \"label_a\": ";
	detail::appendJsonEscaped( oss, labelA );
	oss << ",\n  \"label_b\": ";
	detail::appendJsonEscaped( oss, labelB );
	oss << ",\n  \"warmup_trials\": " << warmupTrials << ",\n  \"measured_trials\": " << measuredTrials
		<< ",\n  \"stats_a\": {\"mean_ms\": " << statsA.meanMs << ", \"stddev_ms\": " << statsA.stddevMs
		<< ", \"p50_ms\": " << statsA.p50Ms << ", \"p95_ms\": " << statsA.p95Ms
		<< ", \"p99_ms\": " << statsA.p99Ms << ", \"peak_rss_bytes\": " << statsA.maxPeakRssBytes
		<< ", \"artifact_bytes\": " << statsA.artifactBytes << "},\n"
		<< "  \"stats_b\": {\"mean_ms\": " << statsB.meanMs << ", \"stddev_ms\": " << statsB.stddevMs
		<< ", \"p50_ms\": " << statsB.p50Ms << ", \"p95_ms\": " << statsB.p95Ms
		<< ", \"p99_ms\": " << statsB.p99Ms << ", \"peak_rss_bytes\": " << statsB.maxPeakRssBytes
		<< ", \"artifact_bytes\": " << statsB.artifactBytes << "},\n"
		<< "  \"delta_mean_ms\": " << deltaMeanMs << ",\n  \"delta_pct\": " << deltaPct
		<< ",\n  \"median_delta_pct\": " << medianDeltaPct << ",\n  \"speedup_a_over_b\": " << speedupAOverB
		<< ",\n  \"welch_t\": " << welchT << ",\n  \"welch_df\": " << welchDf
		<< ",\n  \"welch_p_value\": " << welchPValue << ",\n  \"mann_whitney_u\": " << mannWhitneyU
		<< ",\n  \"mann_whitney_u_b\": " << mannWhitneyUB
		<< ",\n  \"mann_whitney_p_value\": " << mannWhitneyPValue
		<< ",\n  \"mann_whitney_slower_direction\": " << ( mannWhitneySlowerDirection ? "true" : "false" )
		<< ",\n  \"ci95_low_ms\": " << ci95LowMs << ",\n  \"ci95_high_ms\": " << ci95HighMs
		<< ",\n  \"artifact_delta_bytes\": " << artifactDeltaBytes
		<< ",\n  \"exact_output_match\": " << ( exactOutputMatch ? "true" : "false" )
		<< ",\n  \"output_equivalence_violation\": " << ( outputEquivalenceViolation ? "true" : "false" )
		<< ",\n  \"statistically_significant\": " << ( statisticallySignificant ? "true" : "false" )
		<< ",\n  \"regression_detected\": " << ( regressionDetected ? "true" : "false" ) << "\n}\n";
	return oss.str();
}

inline std::string AbComparisonResult::toMarkdownScorecard() const {
	std::ostringstream oss;
	oss << std::fixed << std::setprecision( 3 );
	oss << "### A/B Scorecard: `" << labelA << "` vs `" << labelB << "` (" << measuredTrials
		<< " interleaved pairs, " << warmupTrials << " warmup)\n\n"
		<< "| Metric | Variant A (`" << labelA << "`) | Variant B (`" << labelB << "`) | Delta |\n"
		<< "|---|---:|---:|---:|\n"
		<< "| Mean (ms) | " << statsA.meanMs << " | " << statsB.meanMs << " | " << std::showpos << deltaMeanMs
		<< " ms (" << deltaPct << "%) " << std::noshowpos << "|\n"
		<< "| Stddev (ms) | " << statsA.stddevMs << " | " << statsB.stddevMs << " | - |\n"
		<< "| p50 / p95 / p99 (ms) | " << statsA.p50Ms << " / " << statsA.p95Ms << " / " << statsA.p99Ms
		<< " | " << statsB.p50Ms << " / " << statsB.p95Ms << " / " << statsB.p99Ms << " | - |\n"
		<< "| Peak RSS (MiB) | " << ( static_cast<double>( statsA.maxPeakRssBytes ) / ( 1024.0 * 1024.0 ) )
		<< " | " << ( static_cast<double>( statsB.maxPeakRssBytes ) / ( 1024.0 * 1024.0 ) ) << " | - |\n"
		<< "| Artifact Size (B) | " << statsA.artifactBytes << " | " << statsB.artifactBytes << " | "
		<< std::showpos << artifactDeltaBytes << std::noshowpos << " |\n\n"
		<< "- **Speedup (A / B):** " << speedupAOverB << "x\n"
		<< "- **95% CI (B - A):** [" << ci95LowMs << ", " << ci95HighMs << "] ms\n"
		<< "- **Welch t / df / p:** t=" << welchT << ", df=" << welchDf << ", p=" << std::setprecision( 6 )
		<< welchPValue << "\n"
		<< "- **Mann-Whitney U / U_B / p:** U=" << std::setprecision( 2 ) << mannWhitneyU
		<< ", U_B=" << mannWhitneyUB << " (" << ( mannWhitneySlowerDirection ? "B slower" : "B faster/equal" )
		<< "), p=" << std::setprecision( 6 ) << mannWhitneyPValue << "\n"
		<< "- **Exact Output Digest Match:** " << ( exactOutputMatch ? "YES" : "NO" ) << "\n"
		<< "- **Statistically Significant:** " << ( statisticallySignificant ? "YES" : "NO" ) << "\n"
		<< "- **Regression Gate:** "
		<< ( outputEquivalenceViolation ? "FAIL (OUTPUT MISMATCH)"
										: ( regressionDetected ? "FAIL (REGRESSION)" : "PASS" ) )
		<< "\n";
	return oss.str();
}

// ============================================================================
// Hardware-Accelerated SHA-256 (CommonCrypto on Apple Silicon)
// ============================================================================

class Sha256 {
	CC_SHA256_CTX ctx_{};

public:
	Sha256() noexcept { ::CC_SHA256_Init( &ctx_ ); }

	void updateRaw( const void* data, size_t len ) noexcept {
		const auto* ptr = static_cast<const uint8_t*>( data );
		constexpr size_t kChunkMax = 1u << 30;
		while ( len > 0u ) {
			const size_t step = std::min( len, kChunkMax );
			::CC_SHA256_Update( &ctx_, ptr, static_cast<CC_LONG>( step ) );
			ptr += step;
			len -= step;
		}
	}

	void updateU32( uint32_t v ) noexcept { updateRaw( &v, sizeof( v ) ); }
	void updateI32( int32_t v ) noexcept { updateRaw( &v, sizeof( v ) ); }
	void updateU64( uint64_t v ) noexcept { updateRaw( &v, sizeof( v ) ); }
	void updateBool( bool v ) noexcept {
		const uint8_t b = v ? 1u : 0u;
		updateRaw( &b, sizeof( b ) );
	}

	void updateString( std::string_view s ) noexcept {
		updateU64( static_cast<uint64_t>( s.size() ) );
		if ( !s.empty() )
			updateRaw( s.data(), s.size() );
	}

	void updateDigest( const Digest256& d ) noexcept { updateRaw( d.bytes.data(), d.bytes.size() ); }

	[[nodiscard]] Digest256 finish() noexcept {
		Digest256 out{};
		::CC_SHA256_Final( out.bytes.data(), &ctx_ );
		return out;
	}

	[[nodiscard]] static Digest256 hashBytes( std::span<const uint8_t> bytes ) noexcept {
		Sha256 h;
		if ( !bytes.empty() )
			h.updateRaw( bytes.data(), bytes.size() );
		return h.finish();
	}

	[[nodiscard]] static Digest256 hashString( std::string_view text ) noexcept {
		Sha256 h;
		if ( !text.empty() )
			h.updateRaw( text.data(), text.size() );
		return h.finish();
	}

	struct FileStatSnapshot {
		uint64_t dev = 0u;
		uint64_t inode = 0u;
		int64_t mtimeSec = 0;
		int64_t mtimeNsec = 0;
		int64_t ctimeSec = 0;
		int64_t ctimeNsec = 0;
		int64_t birthtimeSec = 0;
		int64_t birthtimeNsec = 0;
		uint64_t sizeBytes = 0u;
		uint32_t modeBits = 0u;

		[[nodiscard]] bool operator==( const FileStatSnapshot& ) const noexcept = default;
	};

	[[nodiscard]] static FileStatSnapshot snapshotFromStat( const struct stat& st ) noexcept {
		FileStatSnapshot snap{};
		snap.dev = static_cast<uint64_t>( st.st_dev );
		snap.inode = static_cast<uint64_t>( st.st_ino );
		snap.mtimeSec = static_cast<int64_t>( st.st_mtimespec.tv_sec );
		snap.mtimeNsec = static_cast<int64_t>( st.st_mtimespec.tv_nsec );
		snap.ctimeSec = static_cast<int64_t>( st.st_ctimespec.tv_sec );
		snap.ctimeNsec = static_cast<int64_t>( st.st_ctimespec.tv_nsec );
		snap.birthtimeSec = static_cast<int64_t>( st.st_birthtimespec.tv_sec );
		snap.birthtimeNsec = static_cast<int64_t>( st.st_birthtimespec.tv_nsec );
		snap.sizeBytes = st.st_size > 0 ? static_cast<uint64_t>( st.st_size ) : 0u;
		snap.modeBits = static_cast<uint32_t>( st.st_mode & 0777u );
		return snap;
	}

	[[nodiscard]] static DagResult<Digest256> hashFd( int fd, std::string_view label,
													  uint64_t* outSizeBytes = nullptr ) {
		if ( ::lseek( fd, 0, SEEK_SET ) < 0 ) {
			return dagErr<Digest256>( DagStatus::IoError, std::string( label ),
									  std::string( "lseek failed: " ) + std::strerror( errno ) );
		}
		Sha256 hasher;
		uint64_t totalRead = 0u;
		std::array<uint8_t, 65536> buf;
		for ( ;; ) {
			const ssize_t n = ::read( fd, buf.data(), buf.size() );
			if ( n < 0 ) {
				if ( errno == EINTR )
					continue;
				return dagErr<Digest256>( DagStatus::IoError, std::string( label ),
										  std::string( "read failed: " ) + std::strerror( errno ) );
			}
			if ( n == 0 )
				break;
			hasher.updateRaw( buf.data(), static_cast<size_t>( n ) );
			totalRead += static_cast<uint64_t>( n );
		}
		if ( outSizeBytes != nullptr )
			*outSizeBytes = totalRead;
		return dagOk<Digest256>( hasher.finish() );
	}

	[[nodiscard]] static DagResult<Digest256> hashFileWithStat( const std::filesystem::path& path,
																FileStatSnapshot* outStat = nullptr ) {
		for ( int attempt = 0; attempt < 3; ++attempt ) {
			const int fd = ::open( path.c_str(), O_RDONLY | O_CLOEXEC );
			if ( fd < 0 ) {
				return dagErr<Digest256>( DagStatus::IoError, path.string(),
										  std::string( "open failed: " ) + std::strerror( errno ) );
			}
			struct stat stBefore{};
			const int fstatRc = ::fstat( fd, &stBefore );
			if ( fstatRc != 0 || !S_ISREG( stBefore.st_mode ) || stBefore.st_size < 0 ) {
				const int savedErr = errno;
				::close( fd );
				return dagErr<Digest256>( DagStatus::IoError, path.string(),
										  fstatRc != 0
											  ? ( std::string( "fstat failed: " ) + std::strerror( savedErr ) )
											  : "path is not a regular file" );
			}
			const FileStatSnapshot snapBefore = snapshotFromStat( stBefore );
			uint64_t bytesRead = 0u;
			auto digestRes = hashFd( fd, path.string(), &bytesRead );
			struct stat stAfter{};
			const bool afterOk = ( ::fstat( fd, &stAfter ) == 0 );
			::close( fd );
			if ( !digestRes )
				return digestRes;
			if ( !afterOk ) {
				return dagErr<Digest256>( DagStatus::IoError, path.string(), "post-read fstat failed" );
			}
			const FileStatSnapshot snapAfter = snapshotFromStat( stAfter );
			if ( snapBefore == snapAfter && bytesRead == snapAfter.sizeBytes ) {
				if ( outStat != nullptr )
					*outStat = snapAfter;
				return digestRes;
			}
		}
		return dagErr<Digest256>( DagStatus::IoError, path.string(),
								  "file changed concurrently during SHA-256 read" );
	}

	[[nodiscard]] static DagResult<Digest256> hashFile( const std::filesystem::path& path,
														uint64_t* outSizeBytes = nullptr ) {
		FileStatSnapshot snap{};
		auto res = hashFileWithStat( path, &snap );
		if ( res && outSizeBytes != nullptr )
			*outSizeBytes = snap.sizeBytes;
		return res;
	}
};

// ============================================================================
// Native Clang / Metal `-MMD -MF` Depfile Parser
// ============================================================================

class DepfileParser {
public:
	[[nodiscard]] static DagResult<DepfileData> parseText( std::string_view text ) {
		// Unfold backslash-newline continuations cleanly before tokenizing.
		std::string unfolded;
		unfolded.reserve( text.size() );
		for ( size_t i = 0u; i < text.size(); ++i ) {
			if ( text[i] == '\\' && i + 1u < text.size() ) {
				if ( text[i + 1u] == '\n' ) {
					unfolded.push_back( ' ' );
					++i;
					continue;
				}
				if ( text[i + 1u] == '\r' && i + 2u < text.size() && text[i + 2u] == '\n' ) {
					unfolded.push_back( ' ' );
					i += 2u;
					continue;
				}
			}
			unfolded.push_back( text[i] );
		}

		auto tokenize = []( std::string_view slice ) {
			std::vector<std::string> tokens;
			std::string cur;
			for ( size_t i = 0u; i < slice.size(); ++i ) {
				const char ch = slice[i];
				if ( ch == '\\' && i + 1u < slice.size() ) {
					const char next = slice[i + 1u];
					if ( next == ' ' || next == '\t' || next == '#' || next == ':' || next == '\\' ) {
						cur.push_back( next );
						++i;
						continue;
					}
				}
				if ( ch == '$' && i + 1u < slice.size() && slice[i + 1u] == '$' ) {
					cur.push_back( '$' );
					++i;
					continue;
				}
				if ( ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' ) {
					if ( !cur.empty() ) {
						tokens.push_back( std::move( cur ) );
						cur.clear();
					}
					continue;
				}
				cur.push_back( ch );
			}
			if ( !cur.empty() )
				tokens.push_back( std::move( cur ) );
			return tokens;
		};

		DepfileData out{};
		std::unordered_set<std::string> seen;
		// Parse one logical rule at a time. Clang -MP emits an empty rule
		// per header. These are targets, never paths ending in ':'. Include
		// the prerequisites of subsequent real rules conservatively.
		std::string_view remaining( unfolded );
		while ( !remaining.empty() ) {
			const auto newline = remaining.find_first_of( "\r\n" );
			auto line = remaining.substr( 0, newline );
			remaining.remove_prefix( newline == std::string_view::npos ? remaining.size() : newline + 1u );
			auto colon = std::string_view::npos;
			for ( size_t i = 0u; i < line.size(); ++i ) {
				if ( line[i] == '\\' && i + 1u < line.size() ) {
					++i;
				} else if ( line[i] == '#' ) {
					line = line.substr( 0, i );
					break;
				} else if ( line[i] == ':' && colon == std::string_view::npos ) {
					colon = i;
				}
			}
			if ( line.find_first_not_of( " \t" ) == std::string_view::npos )
				continue;
			if ( colon == std::string_view::npos )
				return dagErr<DepfileData>( DagStatus::InvalidArgument, "depfile",
											"missing ':' separator in depfile rule" );
			const auto targets = tokenize( line.substr( 0, colon ) );
			if ( targets.empty() )
				return dagErr<DepfileData>( DagStatus::InvalidArgument, "depfile", "missing depfile target" );
			if ( out.primaryTarget.empty() )
				out.primaryTarget = targets.front();
			for ( const auto& dep : tokenize( line.substr( colon + 1u ) ) ) {
				std::filesystem::path p( dep );
				std::string norm = p.lexically_normal().generic_string();
				if ( !norm.empty() && seen.insert( norm ).second )
					out.dependencies.push_back( std::move( norm ) );
			}
		}
		if ( out.primaryTarget.empty() )
			return dagErr<DepfileData>( DagStatus::InvalidArgument, "depfile", "no rules in depfile" );
		return dagOk<DepfileData>( std::move( out ) );
	}

	[[nodiscard]] static DagResult<DepfileData> parseFile( const std::filesystem::path& path ) {
		auto bytes = detail::readFileBytes( path );
		if ( !bytes )
			return dagErr<DepfileData>( std::move( bytes ).error() );
		const std::string_view text( reinterpret_cast<const char*>( bytes.value().data() ),
									 bytes.value().size() );
		return parseText( text );
	}
};

// ============================================================================
// Crash-Safe Binary Stat-Cache + 18-Core APFS getattrlistbulk(2) Tree Scanner
// ============================================================================

class StatCacheIndex {
	static constexpr uint32_t kMagic = 0x5354434Fu; // "OCTS"
	static constexpr uint32_t kVersion = 3u;
	static constexpr size_t kMaxTreeSnapshots = 8u;
	static constexpr uint32_t kHardMaxEntries = 16777216u;

	struct CachedDirEntry {
		std::string relPath{}; // "" for rootDir itself
		uint64_t dev = 0u;
		uint64_t inode = 0u;
		int64_t mtimeSec = 0;
		int64_t mtimeNsec = 0;
		int64_t ctimeSec = 0;
		int64_t ctimeNsec = 0;
	};

	struct CachedTreeSnapshot {
		std::string rootCanonical{};
		Digest256 skipListDigest{};
		Digest256 treeMerkleDigest{};
		std::vector<CachedDirEntry> dirs{};
		std::vector<FileStatEntry> files{}; // Sorted lexicographically by relPath
	};

	struct StoredStatEntry {
		FileStatEntry entry{};
		uint64_t seq = 0u;
	};

	std::filesystem::path indexPath_{};
	std::filesystem::path indexLockPath_{};
	uint32_t maxEntries_ = 262144u;
	uint64_t seqClock_ = 0u;
	engine::core::FlatHashMap<std::string, StoredStatEntry> entries_{};
	std::vector<CachedTreeSnapshot> treeSnapshots_{};
	bool dirty_ = false;
	mutable std::shared_mutex mutex_{};

	// Bounded oldest-12.5% eviction (replaces catastrophic all-or-nothing entries_.clear()).
	void evictOldestFractionLocked( size_t targetSize ) {
		if ( entries_.size() <= targetSize )
			return;
		const size_t removeCount = entries_.size() - targetSize;
		struct EvictCand {
			uint64_t seq = 0u;
			int64_t mtimeSec = 0;
			int64_t mtimeNsec = 0;
			const std::string* key = nullptr;
		};
		std::vector<EvictCand> cands;
		cands.reserve( entries_.size() );
		for ( const auto& kv : entries_ ) {
			cands.push_back( { kv.second.seq, kv.second.entry.mtimeSec, kv.second.entry.mtimeNsec,
							   &kv.first } );
		}
		auto older = []( const EvictCand& a, const EvictCand& b ) noexcept {
			if ( a.seq != b.seq )
				return a.seq < b.seq;
			if ( a.mtimeSec != b.mtimeSec )
				return a.mtimeSec < b.mtimeSec;
			return a.mtimeNsec < b.mtimeNsec;
		};
		if ( removeCount < cands.size() ) {
			std::nth_element( cands.begin(), cands.begin() + ptrdiff_t( removeCount ), cands.end(), older );
		}
		std::vector<std::string> victims;
		victims.reserve( removeCount );
		for ( size_t i = 0u; i < removeCount && i < cands.size(); ++i )
			victims.push_back( *cands[i].key );
		for ( const auto& k : victims )
			entries_.erase( k );
	}

	void upsertLocked( FileStatEntry entry ) {
		if ( entries_.size() >= maxEntries_ && !entries_.contains( entry.relPath ) ) {
			const size_t evictCount = std::max<size_t>( 1u, size_t( maxEntries_ ) / 8u );
			const size_t target = ( size_t( maxEntries_ ) > evictCount ) ? ( size_t( maxEntries_ ) - evictCount )
																		 : 0u;
			evictOldestFractionLocked( target );
		}
		std::string k = entry.relPath;
		const uint64_t nextSeq = ++seqClock_;
		entries_.insert_or_assign( std::move( k ), StoredStatEntry{ std::move( entry ), nextSeq } );
		dirty_ = true;
	}

	static bool statMatches( const FileStatEntry& a, const Sha256::FileStatSnapshot& b ) noexcept {
		return a.dev == b.dev && a.inode == b.inode && a.mtimeSec == b.mtimeSec && a.mtimeNsec == b.mtimeNsec &&
			   a.ctimeSec == b.ctimeSec && a.ctimeNsec == b.ctimeNsec && a.birthtimeSec == b.birthtimeSec &&
			   a.birthtimeNsec == b.birthtimeNsec && a.sizeBytes == b.sizeBytes && a.modeBits == b.modeBits &&
			   !a.contentDigest.isZero();
	}

	static bool isSnapshotAmbiguous( const Sha256::FileStatSnapshot& snap,
									 const struct timespec& refTs ) noexcept {
		return detail::isTimestampAtOrAfter( snap.mtimeSec, snap.mtimeNsec, refTs ) ||
			   detail::isTimestampAtOrAfter( snap.ctimeSec, snap.ctimeNsec, refTs );
	}

	static CachedDirEntry makeDirEntry( std::string relPath, const struct stat& st ) {
		CachedDirEntry d{};
		d.relPath = std::move( relPath );
		d.dev = static_cast<uint64_t>( st.st_dev );
		d.inode = static_cast<uint64_t>( st.st_ino );
		d.mtimeSec = static_cast<int64_t>( st.st_mtimespec.tv_sec );
		d.mtimeNsec = static_cast<int64_t>( st.st_mtimespec.tv_nsec );
		d.ctimeSec = static_cast<int64_t>( st.st_ctimespec.tv_sec );
		d.ctimeNsec = static_cast<int64_t>( st.st_ctimespec.tv_nsec );
		return d;
	}

	static bool dirStatMatches( const CachedDirEntry& cached, const struct stat& st ) noexcept {
		return S_ISDIR( st.st_mode ) && static_cast<uint64_t>( st.st_dev ) == cached.dev &&
			   static_cast<uint64_t>( st.st_ino ) == cached.inode &&
			   static_cast<int64_t>( st.st_mtimespec.tv_sec ) == cached.mtimeSec &&
			   static_cast<int64_t>( st.st_mtimespec.tv_nsec ) == cached.mtimeNsec &&
			   static_cast<int64_t>( st.st_ctimespec.tv_sec ) == cached.ctimeSec &&
			   static_cast<int64_t>( st.st_ctimespec.tv_nsec ) == cached.ctimeNsec;
	}

	static bool isDirStatAmbiguous( const struct stat& st, const struct timespec& refTs ) noexcept {
		return detail::isTimestampAtOrAfter( static_cast<int64_t>( st.st_mtimespec.tv_sec ),
											 static_cast<int64_t>( st.st_mtimespec.tv_nsec ), refTs ) ||
			   detail::isTimestampAtOrAfter( static_cast<int64_t>( st.st_ctimespec.tv_sec ),
											 static_cast<int64_t>( st.st_ctimespec.tv_nsec ), refTs );
	}

	static bool isCachedDirAmbiguous( const CachedDirEntry& d, const struct timespec& refTs ) noexcept {
		return detail::isTimestampAtOrAfter( d.mtimeSec, d.mtimeNsec, refTs ) ||
			   detail::isTimestampAtOrAfter( d.ctimeSec, d.ctimeNsec, refTs );
	}

	static bool isFileEntryAmbiguous( const FileStatEntry& f, const struct timespec& refTs ) noexcept {
		return detail::isTimestampAtOrAfter( f.mtimeSec, f.mtimeNsec, refTs ) ||
			   detail::isTimestampAtOrAfter( f.ctimeSec, f.ctimeNsec, refTs );
	}

	static Digest256 computeSkipListDigest( std::span<const std::string_view> skipDirNames ) {
		Sha256 h;
		h.updateString( "ORRA_SKIP_LIST_V1" );
		h.updateU64( skipDirNames.size() );
		if ( !skipDirNames.empty() ) {
			std::vector<std::string_view> sorted( skipDirNames.begin(), skipDirNames.end() );
			std::sort( sorted.begin(), sorted.end() );
			for ( const std::string_view s : sorted )
				h.updateString( s );
		}
		return h.finish();
	}

	static Digest256 computeTreeMerkleDigest( std::span<const FileStatEntry> sortedEntries ) noexcept {
		Sha256 merkle;
		merkle.updateString( "ORRA_TREE_MERKLE_V2" );
		merkle.updateU64( sortedEntries.size() );
		for ( const auto& e : sortedEntries ) {
			merkle.updateString( e.relPath );
			merkle.updateU64( e.sizeBytes );
			merkle.updateU32( e.modeBits );
			merkle.updateDigest( e.contentDigest );
		}
		return merkle.finish();
	}

	static std::string canonicalRootKey( const std::filesystem::path& rootDir ) {
		std::error_code ec;
		const std::filesystem::path canon = std::filesystem::canonical( rootDir, ec );
		return ( ec ? rootDir.lexically_normal() : canon ).generic_string();
	}

	static void writeFileEntry( detail::BinaryWriter& w, const FileStatEntry& e ) {
		w.writeString( e.relPath );
		w.writeU64( e.dev );
		w.writeU64( e.inode );
		w.writeI64( e.mtimeSec );
		w.writeI64( e.mtimeNsec );
		w.writeI64( e.ctimeSec );
		w.writeI64( e.ctimeNsec );
		w.writeI64( e.birthtimeSec );
		w.writeI64( e.birthtimeNsec );
		w.writeU64( e.sizeBytes );
		w.writeU32( e.modeBits );
		w.writeDigest( e.contentDigest );
	}

	[[nodiscard]] static bool readFileEntry( detail::BinaryReader& r, FileStatEntry& e ) {
		return r.readString( e.relPath ) && r.readU64( e.dev ) && r.readU64( e.inode ) &&
			   r.readI64( e.mtimeSec ) && r.readI64( e.mtimeNsec ) && r.readI64( e.ctimeSec ) &&
			   r.readI64( e.ctimeNsec ) && r.readI64( e.birthtimeSec ) && r.readI64( e.birthtimeNsec ) &&
			   r.readU64( e.sizeBytes ) && r.readU32( e.modeBits ) && r.readDigest( e.contentDigest );
	}

	void storeTreeSnapshotLocked( CachedTreeSnapshot snap ) {
		for ( auto& existing : treeSnapshots_ ) {
			if ( existing.rootCanonical == snap.rootCanonical &&
				 existing.skipListDigest == snap.skipListDigest ) {
				existing = std::move( snap );
				dirty_ = true;
				return;
			}
		}
		if ( treeSnapshots_.size() >= kMaxTreeSnapshots )
			treeSnapshots_.erase( treeSnapshots_.begin() );
		treeSnapshots_.push_back( std::move( snap ) );
		dirty_ = true;
	}

	static FileStatEntry makeEntry( std::string relPath, const Sha256::FileStatSnapshot& snap,
									const Digest256& digest ) {
		FileStatEntry e{};
		e.relPath = std::move( relPath );
		e.dev = snap.dev;
		e.inode = snap.inode;
		e.mtimeSec = snap.mtimeSec;
		e.mtimeNsec = snap.mtimeNsec;
		e.ctimeSec = snap.ctimeSec;
		e.ctimeNsec = snap.ctimeNsec;
		e.birthtimeSec = snap.birthtimeSec;
		e.birthtimeNsec = snap.birthtimeNsec;
		e.sizeBytes = snap.sizeBytes;
		e.modeBits = snap.modeBits;
		e.contentDigest = digest;
		return e;
	}

public:
	StatCacheIndex() = default;

	void configure( std::filesystem::path indexPath, uint32_t maxEntries,
					std::filesystem::path lockPath = {} ) {
		std::lock_guard lock( mutex_ );
		indexPath_ = std::move( indexPath );
		if ( !lockPath.empty() ) {
			indexLockPath_ = std::move( lockPath );
		} else if ( !indexPath_.empty() && indexPath_.has_parent_path() ) {
			indexLockPath_ = indexPath_.parent_path() / ".orra_index.lock";
		} else {
			indexLockPath_.clear();
		}
		maxEntries_ = std::max<uint32_t>( maxEntries, 1024u );
	}

	[[nodiscard]] DagResult<size_t> load() {
		std::lock_guard lock( mutex_ );
		entries_.clear();
		treeSnapshots_.clear();
		seqClock_ = 0u;
		dirty_ = false;
		if ( indexPath_.empty() )
			return dagOk<size_t>( 0u );
		std::error_code ec;
		if ( !std::filesystem::exists( indexPath_, ec ) )
			return dagOk<size_t>( 0u );
		auto fileLock = detail::ScopedFileLock::acquireShared( indexLockPath_ );
		if ( !fileLock )
			return dagErr<size_t>( std::move( fileLock ).error() );
		auto raw = detail::readFileBytes( indexPath_ );
		if ( !raw )
			return dagErr<size_t>( std::move( raw ).error() );
		auto payloadRes = detail::unwrapEnvelope( raw.value(), kMagic, kVersion, indexPath_.string() );
		if ( !payloadRes )
			return dagErr<size_t>( std::move( payloadRes ).error() );

		const auto payload = payloadRes.value();
		detail::BinaryReader r( payload.data(), payload.size() );
		uint32_t count = 0u;
		if ( !r.readU32( count ) || count > kHardMaxEntries ) {
			return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
								   "invalid stat-cache entry count" );
		}
		entries_.reserve( count * 2u + 16u );
		for ( uint32_t i = 0u; i < count; ++i ) {
			FileStatEntry e{};
			if ( !readFileEntry( r, e ) ) {
				entries_.clear();
				treeSnapshots_.clear();
				return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
									   "corrupt stat-cache entry record" );
			}
			std::string relKey = e.relPath;
			const uint64_t seq = ++seqClock_;
			entries_.insert_or_assign( std::move( relKey ), StoredStatEntry{ std::move( e ), seq } );
		}

		uint32_t snapCount = 0u;
		if ( !r.readU32( snapCount ) || snapCount > 64u ) {
			entries_.clear();
			treeSnapshots_.clear();
			return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
								   "invalid stat-cache tree snapshot count" );
		}
		treeSnapshots_.reserve( snapCount );
		for ( uint32_t si = 0u; si < snapCount; ++si ) {
			CachedTreeSnapshot snap{};
			uint32_t dirCount = 0u;
			uint32_t fileCount = 0u;
			if ( !r.readString( snap.rootCanonical ) || !r.readDigest( snap.skipListDigest ) ||
				 !r.readDigest( snap.treeMerkleDigest ) || !r.readU32( dirCount ) ||
				 dirCount > kHardMaxEntries ) {
				entries_.clear();
				treeSnapshots_.clear();
				return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
									   "corrupt stat-cache tree snapshot header" );
			}
			snap.dirs.resize( dirCount );
			for ( uint32_t di = 0u; di < dirCount; ++di ) {
				auto& d = snap.dirs[di];
				if ( !r.readString( d.relPath ) || !r.readU64( d.dev ) || !r.readU64( d.inode ) ||
					 !r.readI64( d.mtimeSec ) || !r.readI64( d.mtimeNsec ) || !r.readI64( d.ctimeSec ) ||
					 !r.readI64( d.ctimeNsec ) ) {
					entries_.clear();
					treeSnapshots_.clear();
					return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
										   "corrupt stat-cache tree directory record" );
				}
			}
			if ( !r.readU32( fileCount ) || fileCount > kHardMaxEntries ) {
				entries_.clear();
				treeSnapshots_.clear();
				return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
									   "invalid stat-cache tree file count" );
			}
			snap.files.resize( fileCount );
			for ( uint32_t fi = 0u; fi < fileCount; ++fi ) {
				if ( !readFileEntry( r, snap.files[fi] ) ) {
					entries_.clear();
					treeSnapshots_.clear();
					return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
										   "corrupt stat-cache tree file record" );
				}
			}
			treeSnapshots_.push_back( std::move( snap ) );
		}
		if ( r.remaining() != 0u ) {
			entries_.clear();
			treeSnapshots_.clear();
			return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
								   "trailing unconsumed bytes in stat-cache payload" );
		}
		if ( entries_.size() > maxEntries_ ) {
			evictOldestFractionLocked( maxEntries_ );
			dirty_ = true;
		}
		return dagOk<size_t>( entries_.size() );
	}

	[[nodiscard]] DagResult<engine::fx::Unit> saveIfDirty() {
		std::lock_guard lock( mutex_ );
		if ( !dirty_ || indexPath_.empty() )
			return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
		auto fileLock = detail::ScopedFileLock::acquireExclusive( indexLockPath_ );
		if ( !fileLock )
			return dagErr<engine::fx::Unit>( std::move( fileLock ).error() );
		detail::BinaryWriter w;
		size_t estBytes = entries_.size() * 144u + 64u;
		for ( const auto& snap : treeSnapshots_ )
			estBytes += snap.dirs.size() * 88u + snap.files.size() * 144u + 128u;
		w.reserve( estBytes );
		w.writeU32( static_cast<uint32_t>( entries_.size() ) );
		for ( const auto& kv : entries_ )
			writeFileEntry( w, kv.second.entry );
		w.writeU32( static_cast<uint32_t>( treeSnapshots_.size() ) );
		for ( const auto& snap : treeSnapshots_ ) {
			w.writeString( snap.rootCanonical );
			w.writeDigest( snap.skipListDigest );
			w.writeDigest( snap.treeMerkleDigest );
			w.writeU32( static_cast<uint32_t>( snap.dirs.size() ) );
			for ( const auto& d : snap.dirs ) {
				w.writeString( d.relPath );
				w.writeU64( d.dev );
				w.writeU64( d.inode );
				w.writeI64( d.mtimeSec );
				w.writeI64( d.mtimeNsec );
				w.writeI64( d.ctimeSec );
				w.writeI64( d.ctimeNsec );
			}
			w.writeU32( static_cast<uint32_t>( snap.files.size() ) );
			for ( const auto& f : snap.files )
				writeFileEntry( w, f );
		}
		const auto wrapped = detail::wrapEnvelope( kMagic, kVersion, w.bytes() );
		auto res = detail::atomicWriteBytes( indexPath_, wrapped );
		if ( !res )
			return res;
		dirty_ = false;
		return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] size_t size() const {
		std::shared_lock lock( mutex_ );
		return entries_.size();
	}

	[[nodiscard]] std::optional<Digest256> lookupIfUnchanged( const std::string& key,
															  const Sha256::FileStatSnapshot& snap ) const {
		std::shared_lock lock( mutex_ );
		if ( const StoredStatEntry* e = entries_.findPtr( key ) ) {
			if ( statMatches( e->entry, snap ) )
				return e->entry.contentDigest;
		}
		return std::nullopt;
	}

	void upsert( FileStatEntry entry ) {
		std::lock_guard lock( mutex_ );
		upsertLocked( std::move( entry ) );
	}

	void upsertBatch( std::vector<FileStatEntry> batch ) {
		if ( batch.empty() )
			return;
		std::lock_guard lock( mutex_ );
		for ( auto& e : batch )
			upsertLocked( std::move( e ) );
	}

	[[nodiscard]] DagResult<FileStatEntry> hashFileCachedWithStat( const std::filesystem::path& absPath,
																   const std::string& cacheKey,
																   bool* outCacheHit = nullptr ) {
		const struct timespec scanStart = detail::realtimeNowTimespec();
		struct stat st{};
		if ( ::stat( absPath.c_str(), &st ) != 0 ) {
			return dagErr<FileStatEntry>( DagStatus::IoError, absPath.string(),
										  std::string( "stat failed: " ) + std::strerror( errno ) );
		}
		if ( !S_ISREG( st.st_mode ) ) {
			return dagErr<FileStatEntry>( DagStatus::IoError, absPath.string(),
										  "input path is not a regular file" );
		}
		const Sha256::FileStatSnapshot preSnap = Sha256::snapshotFromStat( st );
		if ( !isSnapshotAmbiguous( preSnap, scanStart ) ) {
			if ( auto hit = lookupIfUnchanged( cacheKey, preSnap ); hit.has_value() ) {
				if ( outCacheHit != nullptr )
					*outCacheHit = true;
				return dagOk<FileStatEntry>( makeEntry( cacheKey, preSnap, *hit ) );
			}
		}

		Sha256::FileStatSnapshot readSnap{};
		auto hashed = Sha256::hashFileWithStat( absPath, &readSnap );
		if ( !hashed )
			return dagErr<FileStatEntry>( std::move( hashed ).error() );
		if ( outCacheHit != nullptr )
			*outCacheHit = false;

		FileStatEntry entry = makeEntry( cacheKey, readSnap, hashed.value() );
		const struct timespec postTs = detail::realtimeNowTimespec();
		if ( !isSnapshotAmbiguous( readSnap, postTs ) )
			upsert( entry );
		return dagOk<FileStatEntry>( std::move( entry ) );
	}

	[[nodiscard]] DagResult<Digest256> hashFileCached( const std::filesystem::path& absPath,
													   const std::string& cacheKey,
													   bool* outCacheHit = nullptr ) {
		auto entryRes = hashFileCachedWithStat( absPath, cacheKey, outCacheHit );
		if ( !entryRes )
			return dagErr<Digest256>( std::move( entryRes ).error() );
		return dagOk<Digest256>( entryRes.value().contentDigest );
	}

	// Single-lock parallel batch stat-cache verification: acquires shared_lock ONCE across all items
	// to avoid per-file reader-count cache-line contention on 18 cores, hashing only misses in parallel.
	[[nodiscard]] DagResult<std::vector<FileStatEntry>>
	hashFilesCachedBatch( std::span<const std::pair<std::string, std::filesystem::path>> items,
						  uint32_t maxHashThreads ) {
		const size_t n = items.size();
		std::vector<FileStatEntry> out( n );
		if ( n == 0u )
			return dagOk<std::vector<FileStatEntry>>( std::move( out ) );

		const struct timespec scanStart = detail::realtimeNowTimespec();
		std::vector<uint8_t> needsHash( n, 0u );
		std::vector<std::string> statErrors( n );
		std::atomic<uint8_t> anyStatErr{ 0u };
		std::atomic<uint8_t> anyMiss{ 0u };

		{
			std::shared_lock readLock( mutex_ );
			const uint32_t statThreads = std::min<uint32_t>( std::max<uint32_t>( 1u, maxHashThreads ), 12u );
			engine::core::allCoreTeam().parallelForRangesDynamic(
				n, 32u,
				[&]( size_t start, size_t end, uint32_t ) {
					for ( size_t i = start; i < end; ++i ) {
						if ( anyStatErr.load( std::memory_order_relaxed ) != 0u )
							return;
						struct stat st{};
						if ( ::stat( items[i].second.c_str(), &st ) != 0 ) {
							statErrors[i] = std::string( "stat failed: " ) + std::strerror( errno );
							anyStatErr.store( 1u, std::memory_order_relaxed );
							return;
						}
						if ( !S_ISREG( st.st_mode ) ) {
							statErrors[i] = "input path is not a regular file";
							anyStatErr.store( 1u, std::memory_order_relaxed );
							return;
						}
						const Sha256::FileStatSnapshot snap = Sha256::snapshotFromStat( st );
						if ( !isSnapshotAmbiguous( snap, scanStart ) ) {
							if ( const StoredStatEntry* e = entries_.findPtr( items[i].first ) ) {
								if ( statMatches( e->entry, snap ) ) {
									out[i] = e->entry;
									continue;
								}
							}
						}
						needsHash[i] = 1u;
						anyMiss.store( 1u, std::memory_order_relaxed );
					}
				},
				statThreads );
		}

		if ( anyStatErr.load( std::memory_order_acquire ) != 0u ) {
			for ( size_t i = 0u; i < n; ++i ) {
				if ( !statErrors[i].empty() ) {
					return dagErr<std::vector<FileStatEntry>>( DagStatus::IoError, items[i].second.string(),
															   statErrors[i] );
				}
			}
		}

		if ( anyMiss.load( std::memory_order_acquire ) != 0u ) {
			std::vector<size_t> missIdx;
			for ( size_t i = 0u; i < n; ++i ) {
				if ( needsHash[i] != 0u )
					missIdx.push_back( i );
			}
			std::vector<Digest256> missDigests( missIdx.size() );
			std::vector<Sha256::FileStatSnapshot> missSnaps( missIdx.size() );
			std::vector<std::string> missErrors( missIdx.size() );
			std::atomic<uint8_t> anyMissErr{ 0u };

			engine::core::allCoreTeam().parallelForDeterministic(
				missIdx.size(),
				[&]( size_t k ) {
					const size_t i = missIdx[k];
					Sha256::FileStatSnapshot fsnap{};
					auto res = Sha256::hashFileWithStat( items[i].second, &fsnap );
					if ( res ) {
						missDigests[k] = res.value();
						missSnaps[k] = fsnap;
					} else {
						missErrors[k] = res.error().format();
						anyMissErr.store( 1u, std::memory_order_relaxed );
					}
				},
				maxHashThreads );

			if ( anyMissErr.load( std::memory_order_acquire ) != 0u ) {
				for ( size_t k = 0u; k < missIdx.size(); ++k ) {
					if ( !missErrors[k].empty() ) {
						return dagErr<std::vector<FileStatEntry>>(
							DagStatus::IoError, items[missIdx[k]].second.string(), missErrors[k] );
					}
				}
			}

			const struct timespec postTs = detail::realtimeNowTimespec();
			std::lock_guard writeLock( mutex_ );
			for ( size_t k = 0u; k < missIdx.size(); ++k ) {
				const size_t i = missIdx[k];
				out[i] = makeEntry( items[i].first, missSnaps[k], missDigests[k] );
				if ( !isSnapshotAmbiguous( missSnaps[k], postTs ) )
					upsertLocked( out[i] );
			}
		}

		return dagOk<std::vector<FileStatEntry>>( std::move( out ) );
	}

	// Parallel APFS tree scan:
	//  - Warm path: single-rootFd parallel fstatat(2) verification of every cached directory (detecting
	//    add/remove/rename/swap) and every cached file (detecting all in-place edits, mtime spoofs,
	//    and permission changes) without per-dir open/close or APFS directory stream contention.
	//  - Cold / structural-change path: balanced work-stealing getattrlistbulk(2) discovery across
	//    Super cores + 18-core hardware SHA-256 on stat misses.
	[[nodiscard]] DagResult<std::pair<std::vector<FileStatEntry>, ScanStats>>
	scanTreeFast( const std::filesystem::path& rootDir, uint32_t maxHashThreads,
				  std::span<const std::string_view> skipDirNames = {}, std::string_view keyPrefix = {} ) {
		const uint64_t t0 = detail::monotonicNowNs();
		const struct timespec scanStartTs = detail::realtimeNowTimespec();

		const int rootFd = ::open( rootDir.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC );
		if ( rootFd < 0 ) {
			return dagErr<std::pair<std::vector<FileStatEntry>, ScanStats>>(
				DagStatus::IoError, rootDir.string(), "scan root is not a real directory" );
		}
		struct FdGuard {
			int fd = -1;
			~FdGuard() {
				if ( fd >= 0 )
					::close( fd );
			}
		} rootFdGuard{ rootFd };

		std::string normPrefix( keyPrefix );
		while ( normPrefix.size() > 1u && normPrefix.back() == '/' )
			normPrefix.pop_back();
		std::string prefixWithSlash;
		if ( !normPrefix.empty() ) {
			prefixWithSlash = normPrefix;
			if ( prefixWithSlash.back() != '/' )
				prefixWithSlash.push_back( '/' );
		}
		const size_t prefixOffset = prefixWithSlash.size();

		const std::string rootKey = canonicalRootKey( rootDir );
		const std::string snapKey = normPrefix.empty() ? rootKey : ( rootKey + "|prefix=" + normPrefix );
		const Digest256 skipDigest = computeSkipListDigest( skipDirNames );

		// --------------------------------------------------------------------
		// Fast Warm Verification Path via Persisted Tree Snapshot + fstatat(2)
		// --------------------------------------------------------------------
		{
			std::shared_lock readLock( mutex_ );
			const CachedTreeSnapshot* snap = nullptr;
			for ( const auto& s : treeSnapshots_ ) {
				if ( s.rootCanonical == snapKey && s.skipListDigest == skipDigest && !s.dirs.empty() ) {
					snap = &s;
					break;
				}
			}

			if ( snap != nullptr ) {
				const size_t dirCount = snap->dirs.size();
				const size_t fileCount = snap->files.size();
				const size_t totalItems = dirCount + fileCount;

				std::vector<uint8_t> fileChanged( fileCount, 0u );
				std::atomic<uint8_t> anyDirChanged{ 0u };
				std::atomic<uint8_t> anyFileChanged{ 0u };
				const uint32_t verifyThreads =
					std::min<uint32_t>( std::max<uint32_t>( 1u, maxHashThreads ), 12u );

				engine::core::allCoreTeam().parallelForRangesDynamic(
					totalItems, 64u,
					[&]( size_t start, size_t end, uint32_t ) {
						for ( size_t idx = start; idx < end; ++idx ) {
							if ( anyDirChanged.load( std::memory_order_relaxed ) != 0u )
								return;
							if ( idx < dirCount ) {
								const auto& d = snap->dirs[idx];
								struct stat st{};
								const int rc = d.relPath.empty() ? ::fstat( rootFd, &st )
																 : ::fstatat( rootFd, d.relPath.c_str(), &st,
																			  AT_SYMLINK_NOFOLLOW );
								if ( rc != 0 || !dirStatMatches( d, st ) ||
									 isDirStatAmbiguous( st, scanStartTs ) ) {
									anyDirChanged.store( 1u, std::memory_order_relaxed );
									return;
								}
							} else {
								const size_t fi = idx - dirCount;
								const auto& f = snap->files[fi];
								if ( f.relPath.size() <= prefixOffset ||
									 ( prefixOffset > 0u && !f.relPath.starts_with( prefixWithSlash ) ) ) {
									anyDirChanged.store( 1u, std::memory_order_relaxed );
									return;
								}
								struct stat st{};
								if ( ::fstatat( rootFd, f.relPath.c_str() + prefixOffset, &st,
												AT_SYMLINK_NOFOLLOW ) != 0 ||
									 !S_ISREG( st.st_mode ) ) {
									anyDirChanged.store( 1u, std::memory_order_relaxed );
									return;
								}
								const Sha256::FileStatSnapshot curSnap = Sha256::snapshotFromStat( st );
								if ( isSnapshotAmbiguous( curSnap, scanStartTs ) ||
									 !statMatches( f, curSnap ) ) {
									fileChanged[fi] = 1u;
									anyFileChanged.store( 1u, std::memory_order_relaxed );
								}
							}
						}
					},
					verifyThreads );

				if ( anyDirChanged.load( std::memory_order_acquire ) == 0u ) {
					if ( anyFileChanged.load( std::memory_order_acquire ) == 0u ) {
						std::vector<FileStatEntry> outFiles = snap->files;
						ScanStats stats{};
						stats.dirsScanned = dirCount;
						stats.filesScanned = fileCount;
						stats.statCacheHits = fileCount;
						stats.sha256HashedFiles = 0u;
						stats.totalBytesHashed = 0u;
						stats.treeMerkleDigest = snap->treeMerkleDigest;
						stats.elapsedMs = static_cast<double>( detail::monotonicNowNs() - t0 ) * 1e-6;
						return dagOk<std::pair<std::vector<FileStatEntry>, ScanStats>>(
							{ std::move( outFiles ), stats } );
					}

					// In-place file modification(s) with unchanged directory structure.
					std::vector<FileStatEntry> outFiles = snap->files;
					std::vector<size_t> missIndices;
					uint64_t cacheHits = 0u;
					bool fallbackToFull = false;
					for ( size_t fi = 0u; fi < fileCount; ++fi ) {
						if ( fileChanged[fi] == 0u ) {
							++cacheHits;
							continue;
						}
						if ( outFiles[fi].relPath.size() <= prefixOffset ||
							 ( prefixOffset > 0u && !outFiles[fi].relPath.starts_with( prefixWithSlash ) ) ) {
							fallbackToFull = true;
							break;
						}
						struct stat st{};
						if ( ::fstatat( rootFd, outFiles[fi].relPath.c_str() + prefixOffset, &st,
										AT_SYMLINK_NOFOLLOW ) != 0 ||
							 !S_ISREG( st.st_mode ) ) {
							fallbackToFull = true;
							break;
						}
						const Sha256::FileStatSnapshot curSnap = Sha256::snapshotFromStat( st );
						if ( !isSnapshotAmbiguous( curSnap, scanStartTs ) ) {
							if ( const StoredStatEntry* cachedEntry = entries_.findPtr( outFiles[fi].relPath );
								 cachedEntry != nullptr && statMatches( cachedEntry->entry, curSnap ) ) {
								outFiles[fi] = cachedEntry->entry;
								++cacheHits;
								continue;
							}
						}
						missIndices.push_back( fi );
					}
					readLock.unlock();

					if ( !fallbackToFull ) {
						ScanStats stats{};
						stats.dirsScanned = dirCount;
						stats.statCacheHits = cacheHits;
						bool allMissesSettled = true;

						if ( !missIndices.empty() ) {
							std::vector<Digest256> missDigests( missIndices.size() );
							std::vector<Sha256::FileStatSnapshot> missSnaps( missIndices.size() );
							std::vector<std::string> missErrors( missIndices.size() );
							std::atomic<uint8_t> anyMissErr{ 0u };

							engine::core::allCoreTeam().parallelForDeterministic(
								missIndices.size(),
								[&]( size_t k ) {
									const size_t fi = missIndices[k];
									Sha256::FileStatSnapshot fsnap{};
									auto res = Sha256::hashFileWithStat(
										rootDir / ( outFiles[fi].relPath.c_str() + prefixOffset ), &fsnap );
									if ( res ) {
										missDigests[k] = res.value();
										missSnaps[k] = fsnap;
									} else {
										missErrors[k] = res.error().format();
										anyMissErr.store( 1u, std::memory_order_relaxed );
									}
								},
								maxHashThreads );

							if ( anyMissErr.load( std::memory_order_acquire ) != 0u ) {
								for ( size_t k = 0u; k < missIndices.size(); ++k ) {
									if ( !missErrors[k].empty() ) {
										return dagErr<std::pair<std::vector<FileStatEntry>, ScanStats>>(
											DagStatus::IoError,
											( rootDir /
											  ( outFiles[missIndices[k]].relPath.c_str() + prefixOffset ) )
												.string(),
											missErrors[k] );
									}
								}
							}

							const struct timespec postHashTs = detail::realtimeNowTimespec();
							std::lock_guard writeLock( mutex_ );
							for ( size_t k = 0u; k < missIndices.size(); ++k ) {
								const size_t fi = missIndices[k];
								outFiles[fi] = makeEntry( outFiles[fi].relPath, missSnaps[k], missDigests[k] );
								stats.sha256HashedFiles += 1u;
								stats.totalBytesHashed += missSnaps[k].sizeBytes;
								if ( !isSnapshotAmbiguous( missSnaps[k], postHashTs ) ) {
									upsertLocked( outFiles[fi] );
								} else {
									allMissesSettled = false;
								}
							}
						}

						const Digest256 newMerkle = computeTreeMerkleDigest( outFiles );
						if ( allMissesSettled ) {
							std::lock_guard writeLock( mutex_ );
							for ( auto& s : treeSnapshots_ ) {
								if ( s.rootCanonical == snapKey && s.skipListDigest == skipDigest ) {
									s.files = outFiles;
									s.treeMerkleDigest = newMerkle;
									dirty_ = true;
									break;
								}
							}
						}

						stats.filesScanned = outFiles.size();
						stats.treeMerkleDigest = newMerkle;
						stats.elapsedMs = static_cast<double>( detail::monotonicNowNs() - t0 ) * 1e-6;
						return dagOk<std::pair<std::vector<FileStatEntry>, ScanStats>>(
							{ std::move( outFiles ), stats } );
					}
				}
			}
		}

		// --------------------------------------------------------------------
		// Full Discovery Path via Balanced Work-Stealing getattrlistbulk(2)
		// --------------------------------------------------------------------
		static constexpr std::array<std::string_view, 10> kDefaultSkips = {
			".git",		   ".build",	  ".swiftpm", "Saved",	 "build",
			"__pycache__", "DerivedData", ".Trash",	  ".vscode", ".idea",
		};
		auto shouldSkipDir = [&]( std::string_view name ) noexcept -> bool {
			if ( name.empty() || name == "." || name == ".." )
				return true;
			for ( const auto s : kDefaultSkips ) {
				if ( name == s )
					return true;
			}
			for ( const auto s : skipDirNames ) {
				if ( name == s )
					return true;
			}
			return false;
		};

		struct ScannedRaw {
			std::filesystem::path absPath;
			FileStatEntry entry;
			bool needsHash = false;
		};

		struct attrlist al{};
		al.bitmapcount = ATTR_BIT_MAP_COUNT;
		al.commonattr = ATTR_CMN_RETURNED_ATTRS | ATTR_CMN_ERROR | ATTR_CMN_NAME | ATTR_CMN_DEVID |
						ATTR_CMN_OBJTYPE | ATTR_CMN_CRTIME | ATTR_CMN_MODTIME | ATTR_CMN_CHGTIME |
						ATTR_CMN_ACCESSMASK | ATTR_CMN_FILEID;
		al.fileattr = ATTR_FILE_DATALENGTH;

		ScanStats stats{};
		std::vector<ScannedRaw> found;
		std::vector<CachedDirEntry> discoveredDirs;
		found.reserve( 4096u );
		discoveredDirs.reserve( 1024u );

		{
			std::shared_lock readLock( mutex_ );
			// Cap concurrent APFS directory-stream opens to the Super-core tier to avoid kernel VFS lock
			// thrashing while dynamically load-balancing deep subtrees without single-worker stragglers.
			const uint32_t numWorkers = std::min<uint32_t>( std::max<uint32_t>( 1u, maxHashThreads ), 6u );

			struct WorkerState {
				std::vector<uint8_t> bulkBuf;
				std::string relScratch;
				std::string keyScratch;
				std::vector<std::string> childRelDirs;
				std::vector<ScannedRaw> files;
				std::vector<CachedDirEntry> dirsList;
				uint64_t dirs = 0u;
				uint64_t hits = 0u;
				std::optional<DagError> err;
			};

			auto scanFdOneDir = [&]( int dfd, const std::string& relPrefix, std::vector<uint8_t>& bulkBuf,
									 std::string& relScratch, std::string& keyScratch,
									 std::vector<std::string>& outChildRelDirs,
									 std::vector<ScannedRaw>& outFiles,
									 uint64_t& outHits ) -> DagResult<engine::fx::Unit> {
				auto errCtx = [&]() {
					return relPrefix.empty() ? rootDir.string() : ( rootDir / relPrefix ).string();
				};
				outChildRelDirs.clear();
				relScratch = relPrefix;
				if ( !relScratch.empty() )
					relScratch.push_back( '/' );
				const size_t baseLen = relScratch.size();

				for ( ;; ) {
					const int count = ::getattrlistbulk( dfd, &al, bulkBuf.data(), bulkBuf.size(), 0ull );
					if ( count < 0 ) {
						return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
														 std::string( "getattrlistbulk failed: " ) +
															 std::strerror( errno ) );
					}
					if ( count == 0 )
						break;

					const uint8_t* const bufEnd = bulkBuf.data() + bulkBuf.size();
					const uint8_t* entryPtr = bulkBuf.data();
					for ( int idx = 0; idx < count; ++idx ) {
						if ( entryPtr + sizeof( uint32_t ) > bufEnd ) {
							return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
															 "getattrlistbulk entry header exceeds buffer" );
						}
						uint32_t entryLen = 0u;
						std::memcpy( &entryLen, entryPtr, sizeof( entryLen ) );
						if ( entryLen < sizeof( uint32_t ) + sizeof( attribute_set_t ) ||
							 entryPtr + entryLen > bufEnd ) {
							return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
															 "getattrlistbulk entry length out of bounds" );
						}
						const uint8_t* const entryEnd = entryPtr + entryLen;
						const uint8_t* field = entryPtr + sizeof( uint32_t );
						auto readField = [&]( auto& dst ) -> bool {
							if ( field + sizeof( dst ) > entryEnd )
								return false;
							std::memcpy( &dst, field, sizeof( dst ) );
							field += sizeof( dst );
							return true;
						};

						attribute_set_t ret{};
						if ( !readField( ret ) ) {
							return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
															 "getattrlistbulk truncated returned_attrs" );
						}

						uint32_t attrErr = 0u;
						if ( ( ret.commonattr & ATTR_CMN_ERROR ) != 0u && !readField( attrErr ) ) {
							return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
															 "getattrlistbulk truncated error field" );
						}

						std::string_view nameView{};
						if ( ( ret.commonattr & ATTR_CMN_NAME ) != 0u ) {
							const uint8_t* const nameFieldStart = field;
							attrreference_t nameRef{};
							if ( !readField( nameRef ) ) {
								return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
																 "getattrlistbulk truncated name ref" );
							}
							const size_t avail = static_cast<size_t>( entryEnd - nameFieldStart );
							if ( nameRef.attr_dataoffset < 0 ||
								 static_cast<size_t>( nameRef.attr_dataoffset ) > avail ||
								 static_cast<size_t>( nameRef.attr_length ) >
									 avail - static_cast<size_t>( nameRef.attr_dataoffset ) ) {
								return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
																 "getattrlistbulk name payload out of bounds" );
							}
							const char* namePtr =
								reinterpret_cast<const char*>( nameFieldStart + nameRef.attr_dataoffset );
							size_t nameLen = nameRef.attr_length;
							while ( nameLen > 0u && namePtr[nameLen - 1u] == '\0' )
								--nameLen;
							nameView = std::string_view( namePtr, nameLen );
						}

						dev_t devId = 0;
						if ( ( ret.commonattr & ATTR_CMN_DEVID ) != 0u && !readField( devId ) ) {
							return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
															 "getattrlistbulk truncated devid" );
						}

						fsobj_type_t objType = static_cast<fsobj_type_t>( VNON );
						if ( ( ret.commonattr & ATTR_CMN_OBJTYPE ) != 0u && !readField( objType ) ) {
							return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
															 "getattrlistbulk truncated objtype" );
						}

						struct timespec crTime{};
						if ( ( ret.commonattr & ATTR_CMN_CRTIME ) != 0u && !readField( crTime ) ) {
							return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
															 "getattrlistbulk truncated crtime" );
						}

						struct timespec modTime{};
						if ( ( ret.commonattr & ATTR_CMN_MODTIME ) != 0u && !readField( modTime ) ) {
							return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
															 "getattrlistbulk truncated modtime" );
						}

						struct timespec chgTime{};
						if ( ( ret.commonattr & ATTR_CMN_CHGTIME ) != 0u && !readField( chgTime ) ) {
							return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
															 "getattrlistbulk truncated chgtime" );
						}

						uint32_t accessMask = 0u;
						if ( ( ret.commonattr & ATTR_CMN_ACCESSMASK ) != 0u && !readField( accessMask ) ) {
							return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
															 "getattrlistbulk truncated accessmask" );
						}

						uint64_t fileId = 0u;
						if ( ( ret.commonattr & ATTR_CMN_FILEID ) != 0u && !readField( fileId ) ) {
							return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
															 "getattrlistbulk truncated fileid" );
						}

						off_t dataLen = 0;
						if ( ( ret.fileattr & ATTR_FILE_DATALENGTH ) != 0u && !readField( dataLen ) ) {
							return dagErr<engine::fx::Unit>( DagStatus::IoError, errCtx(),
															 "getattrlistbulk truncated datalength" );
						}

						entryPtr += entryLen;

						if ( attrErr != 0u ) {
							return dagErr<engine::fx::Unit>( DagStatus::IoError,
															 errCtx() + "/" + std::string( nameView ),
															 std::string( "getattrlistbulk entry error: " ) +
																 std::strerror( static_cast<int>( attrErr ) ) );
						}

						if ( nameView.empty() || nameView == ".DS_Store" )
							continue;

						if ( objType == static_cast<fsobj_type_t>( VDIR ) ) {
							if ( !shouldSkipDir( nameView ) ) {
								relScratch.resize( baseLen );
								relScratch.append( nameView );
								outChildRelDirs.push_back( relScratch );
							}
						} else if ( objType == static_cast<fsobj_type_t>( VREG ) ) {
							relScratch.resize( baseLen );
							relScratch.append( nameView );
							Sha256::FileStatSnapshot snap{};
							snap.dev = static_cast<uint64_t>( devId );
							snap.inode = fileId;
							snap.mtimeSec = static_cast<int64_t>( modTime.tv_sec );
							snap.mtimeNsec = static_cast<int64_t>( modTime.tv_nsec );
							snap.ctimeSec = static_cast<int64_t>( chgTime.tv_sec );
							snap.ctimeNsec = static_cast<int64_t>( chgTime.tv_nsec );
							snap.birthtimeSec = static_cast<int64_t>( crTime.tv_sec );
							snap.birthtimeNsec = static_cast<int64_t>( crTime.tv_nsec );
							snap.sizeBytes = dataLen > 0 ? static_cast<uint64_t>( dataLen ) : 0u;
							snap.modeBits = accessMask & 0777u;

							bool hit = false;
							Digest256 cachedDigest{};
							keyScratch.resize( prefixOffset );
							keyScratch.append( relScratch );
							if ( !isSnapshotAmbiguous( snap, scanStartTs ) ) {
								if ( const StoredStatEntry* cached = entries_.findPtr( keyScratch ) ) {
									if ( statMatches( cached->entry, snap ) ) {
										cachedDigest = cached->entry.contentDigest;
										hit = true;
									}
								}
							}
							FileStatEntry e = makeEntry( keyScratch, snap, cachedDigest );
							if ( hit ) {
								++outHits;
								outFiles.push_back( { std::filesystem::path{}, std::move( e ), false } );
							} else {
								outFiles.push_back( { rootDir / relScratch, std::move( e ), true } );
							}
						}
					}
				}
				return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
			};

			std::vector<WorkerState> workers( numWorkers );
			for ( auto& ws : workers ) {
				ws.bulkBuf.resize( 32768u );
				ws.keyScratch = prefixWithSlash;
				ws.files.reserve( 1024u );
				ws.dirsList.reserve( 384u );
			}

			std::mutex qMutex;
			std::condition_variable qCv;
			std::vector<std::string> pendingDirs;
			pendingDirs.reserve( 2048u );
			pendingDirs.emplace_back(); // "" = rootDir
			size_t activeWorkers = 0u;
			std::atomic<uint8_t> anyErr{ 0u };

			engine::core::allCoreTeam().run( numWorkers, [&]( uint32_t wIdx, uint32_t ) {
				auto& ws = workers[wIdx];
				for ( ;; ) {
					std::string relDir;
					{
						std::unique_lock lk( qMutex );
						qCv.wait( lk, [&]() {
							return anyErr.load( std::memory_order_acquire ) != 0u || !pendingDirs.empty() ||
								   activeWorkers == 0u;
						} );
						if ( anyErr.load( std::memory_order_acquire ) != 0u || pendingDirs.empty() )
							break;
						relDir = std::move( pendingDirs.back() );
						pendingDirs.pop_back();
						++activeWorkers;
					}

					const int dfd =
						relDir.empty()
							? ::openat( rootFd, ".", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC )
							: ::openat( rootFd, relDir.c_str(),
										O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC );
					bool scanOk = false;
					if ( dfd < 0 ) {
						ws.err = DagError{ DagStatus::IoError,
										   relDir.empty() ? rootDir.string() : ( rootDir / relDir ).string(),
										   std::string( "openat directory failed during scan: " ) +
											   std::strerror( errno ),
										   0 };
					} else {
						struct stat dirSt{};
						if ( ::fstat( dfd, &dirSt ) != 0 ) {
							ws.err = DagError{
								DagStatus::IoError,
								relDir.empty() ? rootDir.string() : ( rootDir / relDir ).string(),
								std::string( "fstat directory failed during scan: " ) + std::strerror( errno ),
								0 };
						} else {
							ws.dirsList.push_back( makeDirEntry( relDir, dirSt ) );
							++ws.dirs;
							auto r = scanFdOneDir( dfd, relDir, ws.bulkBuf, ws.relScratch, ws.keyScratch,
												   ws.childRelDirs, ws.files, ws.hits );
							if ( r ) {
								scanOk = true;
							} else {
								ws.err = std::move( r ).error();
							}
						}
						::close( dfd );
					}

					bool shouldNotify = false;
					{
						std::lock_guard lk( qMutex );
						if ( !scanOk ) {
							anyErr.store( 1u, std::memory_order_release );
							shouldNotify = true;
						} else if ( !ws.childRelDirs.empty() ) {
							for ( auto& childRel : ws.childRelDirs )
								pendingDirs.push_back( std::move( childRel ) );
							shouldNotify = true;
						}
						--activeWorkers;
						if ( activeWorkers == 0u )
							shouldNotify = true;
					}
					if ( shouldNotify )
						qCv.notify_all();
				}
			} );

			size_t totalFiles = 0u;
			size_t totalDirs = 0u;
			for ( auto& ws : workers ) {
				if ( ws.err.has_value() ) {
					return dagErr<std::pair<std::vector<FileStatEntry>, ScanStats>>( std::move( *ws.err ) );
				}
				stats.dirsScanned += ws.dirs;
				stats.statCacheHits += ws.hits;
				totalFiles += ws.files.size();
				totalDirs += ws.dirsList.size();
			}
			found.reserve( totalFiles );
			discoveredDirs.reserve( totalDirs );
			for ( auto& ws : workers ) {
				for ( auto& f : ws.files )
					found.push_back( std::move( f ) );
				for ( auto& d : ws.dirsList )
					discoveredDirs.push_back( std::move( d ) );
			}
		}

		std::vector<size_t> missIndices;
		missIndices.reserve( found.size() );
		for ( size_t i = 0u; i < found.size(); ++i ) {
			if ( found[i].needsHash )
				missIndices.push_back( i );
		}

		if ( !missIndices.empty() ) {
			std::vector<Digest256> missDigests( missIndices.size() );
			std::vector<Sha256::FileStatSnapshot> missSnaps( missIndices.size() );
			std::vector<std::string> missErrors( missIndices.size() );
			std::atomic<uint8_t> anyMissErr{ 0u };

			engine::core::allCoreTeam().parallelForDeterministic(
				missIndices.size(),
				[&]( size_t k ) {
					const size_t fi = missIndices[k];
					Sha256::FileStatSnapshot snap{};
					auto res = Sha256::hashFileWithStat( found[fi].absPath, &snap );
					if ( res ) {
						missDigests[k] = res.value();
						missSnaps[k] = snap;
					} else {
						missErrors[k] = res.error().format();
						anyMissErr.store( 1u, std::memory_order_relaxed );
					}
				},
				maxHashThreads );

			if ( anyMissErr.load( std::memory_order_acquire ) != 0u ) {
				for ( size_t k = 0u; k < missIndices.size(); ++k ) {
					if ( !missErrors[k].empty() ) {
						return dagErr<std::pair<std::vector<FileStatEntry>, ScanStats>>(
							DagStatus::IoError, found[missIndices[k]].absPath.string(), missErrors[k] );
					}
				}
			}

			const struct timespec postHashTs = detail::realtimeNowTimespec();
			std::lock_guard lock( mutex_ );
			for ( size_t k = 0u; k < missIndices.size(); ++k ) {
				auto& item = found[missIndices[k]];
				item.entry = makeEntry( item.entry.relPath, missSnaps[k], missDigests[k] );
				stats.sha256HashedFiles += 1u;
				stats.totalBytesHashed += missSnaps[k].sizeBytes;
				if ( !isSnapshotAmbiguous( missSnaps[k], postHashTs ) )
					upsertLocked( item.entry );
			}
		}

		std::vector<FileStatEntry> sortedEntries;
		sortedEntries.reserve( found.size() );
		for ( auto& item : found )
			sortedEntries.push_back( std::move( item.entry ) );
		std::sort( sortedEntries.begin(), sortedEntries.end(),
				   []( const FileStatEntry& a, const FileStatEntry& b ) { return a.relPath < b.relPath; } );

		const Digest256 treeMerkle = computeTreeMerkleDigest( sortedEntries );

		const struct timespec postScanTs = detail::realtimeNowTimespec();
		bool allSettled = !discoveredDirs.empty() && discoveredDirs.size() <= maxEntries_ &&
						  sortedEntries.size() <= maxEntries_;
		if ( allSettled ) {
			for ( const auto& d : discoveredDirs ) {
				if ( isCachedDirAmbiguous( d, postScanTs ) ) {
					allSettled = false;
					break;
				}
			}
		}
		if ( allSettled ) {
			for ( const auto& f : sortedEntries ) {
				if ( f.contentDigest.isZero() || isFileEntryAmbiguous( f, postScanTs ) ) {
					allSettled = false;
					break;
				}
			}
		}
		if ( allSettled ) {
			std::sort(
				discoveredDirs.begin(), discoveredDirs.end(),
				[]( const CachedDirEntry& a, const CachedDirEntry& b ) { return a.relPath < b.relPath; } );
			std::lock_guard lock( mutex_ );
			CachedTreeSnapshot snap{};
			snap.rootCanonical = snapKey;
			snap.skipListDigest = skipDigest;
			snap.treeMerkleDigest = treeMerkle;
			snap.dirs = std::move( discoveredDirs );
			snap.files = sortedEntries;
			storeTreeSnapshotLocked( std::move( snap ) );
		}

		stats.filesScanned = sortedEntries.size();
		stats.treeMerkleDigest = treeMerkle;
		stats.elapsedMs = static_cast<double>( detail::monotonicNowNs() - t0 ) * 1e-6;
		return dagOk<std::pair<std::vector<FileStatEntry>, ScanStats>>( { std::move( sortedEntries ), stats } );
	}
};

// ============================================================================
// APFS Zero-Copy Content-Addressed Store (clonefile(2) + Crash-Safe Commit + LRU GC)
// ============================================================================

class ContentAddressedStore {
	std::filesystem::path casRoot_{};
	bool enableClonefile_ = true;
	bool verifyOnRestore_ = false;

	[[nodiscard]] std::filesystem::path blobPathFor( const Digest256& digest ) const {
		const std::string hex = digest.toHex();
		return casRoot_ / "blobs" / hex.substr( 0u, 2u ) / hex.substr( 2u, 2u ) / hex;
	}

	static DagResult<engine::fx::Unit> copyFdToFd( int srcFd, int dstFd, std::string_view label ) {
		if ( ::lseek( srcFd, 0, SEEK_SET ) < 0 ) {
			return dagErr<engine::fx::Unit>( DagStatus::IoError, std::string( label ),
											 std::string( "lseek failed: " ) + std::strerror( errno ) );
		}
		std::array<uint8_t, 65536> buf{};
		for ( ;; ) {
			const ssize_t n = ::read( srcFd, buf.data(), buf.size() );
			if ( n < 0 ) {
				if ( errno == EINTR )
					continue;
				return dagErr<engine::fx::Unit>( DagStatus::IoError, std::string( label ),
												 std::string( "read failed: " ) + std::strerror( errno ) );
			}
			if ( n == 0 )
				break;
			if ( !detail::writeAllFd( dstFd, buf.data(), static_cast<size_t>( n ) ) ) {
				return dagErr<engine::fx::Unit>( DagStatus::IoError, std::string( label ),
												 std::string( "write failed: " ) + std::strerror( errno ) );
			}
		}
		return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

public:
	static constexpr uint64_t kUnknownBlobSize = UINT64_MAX;

	struct StagedBlob {
		std::filesystem::path stagePath{};
		OutputArtifactRef ref{};

		StagedBlob() = default;
		StagedBlob( std::filesystem::path p, OutputArtifactRef r )
			: stagePath( std::move( p ) ), ref( std::move( r ) ) {}
		StagedBlob( const StagedBlob& ) = delete;
		StagedBlob& operator=( const StagedBlob& ) = delete;
		StagedBlob( StagedBlob&& other ) noexcept
			: stagePath( std::move( other.stagePath ) ), ref( std::move( other.ref ) ) {
			other.stagePath.clear();
		}
		StagedBlob& operator=( StagedBlob&& other ) noexcept {
			if ( this != &other ) {
				cleanup();
				stagePath = std::move( other.stagePath );
				ref = std::move( other.ref );
				other.stagePath.clear();
			}
			return *this;
		}
		~StagedBlob() noexcept { cleanup(); }
		void cleanup() noexcept {
			if ( !stagePath.empty() ) {
				std::error_code remEc;
				std::filesystem::remove_all( stagePath, remEc );
				stagePath.clear();
			}
		}
	};

	ContentAddressedStore() = default;

	void configure( std::filesystem::path casRoot, bool enableClonefile, bool verifyOnRestore = false ) {
		casRoot_ = std::move( casRoot );
		enableClonefile_ = enableClonefile;
		verifyOnRestore_ = verifyOnRestore;
	}

	void setVerifyOnRestore( bool enable ) noexcept { verifyOnRestore_ = enable; }
	[[nodiscard]] bool verifyOnRestore() const noexcept { return verifyOnRestore_; }

	[[nodiscard]] const std::filesystem::path& root() const noexcept { return casRoot_; }

	[[nodiscard]] std::filesystem::path storeLockPath() const {
		return casRoot_.empty() ? std::filesystem::path{} : ( casRoot_ / ".orra_cas.lock" ).lexically_normal();
	}

	[[nodiscard]] DagResult<detail::ScopedFileLock> acquireExclusiveLock() const {
		return detail::ScopedFileLock::acquireExclusive( storeLockPath() );
	}

	[[nodiscard]] DagResult<detail::ScopedFileLock> acquireSharedLock() const {
		return detail::ScopedFileLock::acquireShared( storeLockPath() );
	}

	[[nodiscard]] bool hasBlob( const Digest256& digest ) const noexcept {
		if ( digest.isZero() )
			return false;
		struct stat st{};
		return ::stat( blobPathFor( digest ).c_str(), &st ) == 0 && S_ISREG( st.st_mode );
	}

	[[nodiscard]] std::filesystem::path pathForBlob( const Digest256& digest ) const {
		return blobPathFor( digest );
	}

	[[nodiscard]] DagResult<Digest256> putBytes( std::span<const uint8_t> bytes ) const {
		auto casLock = acquireExclusiveLock();
		if ( !casLock )
			return dagErr<Digest256>( std::move( casLock ).error() );

		const Digest256 digest = Sha256::hashBytes( bytes );
		const std::filesystem::path dst = blobPathFor( digest );
		struct stat st{};
		if ( ::stat( dst.c_str(), &st ) == 0 && S_ISREG( st.st_mode ) &&
			 static_cast<uint64_t>( st.st_size ) == bytes.size() && bool( verifyBlob( digest ) ) ) {
			(void)::utimensat( AT_FDCWD, dst.c_str(), nullptr, 0 );
			return dagOk<Digest256>( digest );
		}

		// Stage strictly inside cas/tmp/ (never cas/blobs/) so GC never collides with active writes.
		const std::filesystem::path tmpDir = casRoot_ / "tmp";
		std::error_code ec;
		std::filesystem::create_directories( tmpDir, ec );
		if ( ec ) {
			return dagErr<Digest256>( DagStatus::IoError, tmpDir.string(),
									  "failed to create CAS staging dir: " + ec.message() );
		}
		const std::filesystem::path stagePath = tmpDir / ( "bytes." + std::to_string( ::getpid() ) + "." +
														   std::to_string( detail::nextTempSeq() ) );
		auto cleanupStage = [&]() noexcept {
			std::error_code remEc;
			std::filesystem::remove_all( stagePath, remEc );
		};

		const int fd = ::open( stagePath.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0600 );
		if ( fd < 0 ) {
			return dagErr<Digest256>( DagStatus::IoError, stagePath.string(),
									  std::string( "open CAS byte stage failed: " ) + std::strerror( errno ) );
		}
		const bool wrote = bytes.empty() || detail::writeAllFd( fd, bytes.data(), bytes.size() );
		const bool synced = wrote && detail::barrierSyncFd( fd );
		const int closeRc = ::close( fd );
		if ( !wrote || !synced || closeRc != 0 ) {
			const int savedErr = errno;
			cleanupStage();
			return dagErr<Digest256>( DagStatus::IoError, stagePath.string(),
									  std::string( "write/sync CAS byte stage failed: " ) +
										  std::strerror( savedErr ) );
		}

		std::filesystem::create_directories( dst.parent_path(), ec );
		if ( ec ) {
			cleanupStage();
			return dagErr<Digest256>( DagStatus::IoError, dst.parent_path().string(),
									  "failed to create CAS shard dir: " + ec.message() );
		}

		(void)::chmod( stagePath.c_str(), 0444 );
		int renRc = ::renamex_np( stagePath.c_str(), dst.c_str(), RENAME_EXCL );
		if ( renRc != 0 && errno == ENOTSUP ) {
			if ( ::link( stagePath.c_str(), dst.c_str() ) == 0 ) {
				cleanupStage();
				renRc = 0;
			}
		}
		if ( renRc == 0 ) {
			detail::fsyncParentDir( dst, false );
		} else if ( errno == EEXIST ) {
			struct stat existingSt{};
			const bool existingOk =
				( ::stat( dst.c_str(), &existingSt ) == 0 && S_ISREG( existingSt.st_mode ) &&
				  static_cast<uint64_t>( existingSt.st_size ) == bytes.size() && bool( verifyBlob( digest ) ) );
			if ( existingOk ) {
				cleanupStage();
				(void)::utimensat( AT_FDCWD, dst.c_str(), nullptr, 0 );
			} else {
				if ( ::rename( stagePath.c_str(), dst.c_str() ) != 0 ) {
					cleanupStage();
					return dagErr<Digest256>(
						DagStatus::CasCorrupt, dst.string(),
						"existing CAS blob failed SHA-256 verification and could not be repaired" );
				}
				detail::fsyncParentDir( dst, false );
			}
		} else {
			const int savedErr = errno;
			cleanupStage();
			return dagErr<Digest256>( DagStatus::IoError, dst.string(),
									  std::string( "CAS byte publish rename failed: " ) +
										  std::strerror( savedErr ) );
		}
		return dagOk<Digest256>( digest );
	}

	// Lock-free parallel CAS staging: clones/copies srcPath into cas/tmp/, hashes & barrier-syncs
	// off-lock across all cores so the exclusive CAS lock is held ONLY for atomic RENAME_EXCL publish!
	[[nodiscard]] DagResult<StagedBlob> stageFile( const std::filesystem::path& srcPath,
												   const std::string& relPath ) const {
		const std::filesystem::path tmpDir = casRoot_ / "tmp";
		std::error_code ec;
		std::filesystem::create_directories( tmpDir, ec );
		if ( ec ) {
			return dagErr<StagedBlob>( DagStatus::IoError, tmpDir.string(),
									   "failed to create CAS staging dir: " + ec.message() );
		}

		const std::filesystem::path stagePath = tmpDir / ( "stage." + std::to_string( ::getpid() ) + "." +
														   std::to_string( detail::nextTempSeq() ) );
		auto cleanupStage = [&]() noexcept {
			std::error_code remEc;
			std::filesystem::remove_all( stagePath, remEc );
		};

		uint32_t capturedMode = 0644u;
		bool cloned = false;

		struct stat srcLst{};
		const bool canClone =
			enableClonefile_ && ( ::lstat( srcPath.c_str(), &srcLst ) == 0 && S_ISREG( srcLst.st_mode ) );

		if ( canClone && ::clonefile( srcPath.c_str(), stagePath.c_str(), 0u ) == 0 ) {
			cloned = true;
		} else {
			const int srcFd = ::open( srcPath.c_str(), O_RDONLY | O_CLOEXEC );
			if ( srcFd < 0 ) {
				return dagErr<StagedBlob>( DagStatus::IoError, srcPath.string(),
										   std::string( "open artifact failed: " ) + std::strerror( errno ) );
			}
			struct stat srcSt{};
			if ( ::fstat( srcFd, &srcSt ) != 0 || !S_ISREG( srcSt.st_mode ) ) {
				::close( srcFd );
				return dagErr<StagedBlob>( DagStatus::IoError, srcPath.string(),
										   "artifact file missing or not regular file" );
			}
			capturedMode = static_cast<uint32_t>( srcSt.st_mode & 0777u );
			const int dstFd = ::open( stagePath.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0600 );
			if ( dstFd < 0 ) {
				const int savedErr = errno;
				::close( srcFd );
				return dagErr<StagedBlob>( DagStatus::IoError, stagePath.string(),
										   std::string( "open CAS stage failed: " ) +
											   std::strerror( savedErr ) );
			}
			auto copied = copyFdToFd( srcFd, dstFd, srcPath.string() );
			const bool synced = copied && detail::barrierSyncFd( dstFd );
			const int closeRc = ::close( dstFd );
			::close( srcFd );
			if ( !copied || !synced || closeRc != 0 ) {
				cleanupStage();
				if ( !copied )
					return dagErr<StagedBlob>( std::move( copied ).error() );
				return dagErr<StagedBlob>( DagStatus::IoError, stagePath.string(),
										   "failed to sync staged CAS file" );
			}
		}

		// Hash the immutable staged snapshot directly (zero TOCTOU between hash and publish!).
		const int stageFd = ::open( stagePath.c_str(), O_RDONLY | O_CLOEXEC );
		if ( stageFd < 0 ) {
			cleanupStage();
			return dagErr<StagedBlob>( DagStatus::IoError, stagePath.string(),
									   "failed to open staged CAS snapshot" );
		}
		struct stat stageSt{};
		if ( ::fstat( stageFd, &stageSt ) != 0 || !S_ISREG( stageSt.st_mode ) || stageSt.st_size < 0 ) {
			::close( stageFd );
			cleanupStage();
			return dagErr<StagedBlob>( DagStatus::IoError, srcPath.string(),
									   "staged CAS artifact is not a regular file" );
		}
		if ( cloned )
			capturedMode = static_cast<uint32_t>( stageSt.st_mode & 0777u );

		uint64_t fileBytes = 0u;
		auto digestRes = Sha256::hashFd( stageFd, stagePath.string(), &fileBytes );
		if ( digestRes && cloned )
			(void)detail::barrierSyncFd( stageFd );
		::close( stageFd );
		if ( !digestRes || fileBytes != static_cast<uint64_t>( stageSt.st_size ) ) {
			cleanupStage();
			if ( !digestRes )
				return dagErr<StagedBlob>( std::move( digestRes ).error() );
			return dagErr<StagedBlob>( DagStatus::IoError, stagePath.string(),
									   "staged CAS snapshot size mismatch" );
		}

		(void)::chmod( stagePath.c_str(), 0444 );

		OutputArtifactRef ref{};
		ref.relPath = relPath;
		ref.blobDigest = digestRes.value();
		ref.sizeBytes = fileBytes;
		ref.modeBits = capturedMode;
		return dagOk<StagedBlob>( StagedBlob{ stagePath, std::move( ref ) } );
	}

	// Brief atomic publish of a pre-staged CAS blob (acquires exclusive lock unless callerHoldsCasLock).
	[[nodiscard]] DagResult<OutputArtifactRef> publishStagedBlob( StagedBlob& staged,
																  bool callerHoldsCasLock = false ) const {
		std::optional<detail::ScopedFileLock> localLock;
		if ( !callerHoldsCasLock ) {
			auto casLock = acquireExclusiveLock();
			if ( !casLock )
				return dagErr<OutputArtifactRef>( std::move( casLock ).error() );
			localLock.emplace( std::move( casLock ).value() );
		}

		const Digest256 digest = staged.ref.blobDigest;
		const uint64_t fileBytes = staged.ref.sizeBytes;
		const std::filesystem::path dst = blobPathFor( digest );
		std::error_code ec;
		std::filesystem::create_directories( dst.parent_path(), ec );
		if ( ec ) {
			staged.cleanup();
			return dagErr<OutputArtifactRef>( DagStatus::IoError, dst.parent_path().string(),
											  "failed to create CAS shard dir: " + ec.message() );
		}

		int renRc = ::renamex_np( staged.stagePath.c_str(), dst.c_str(), RENAME_EXCL );
		if ( renRc != 0 && errno == ENOTSUP ) {
			if ( ::link( staged.stagePath.c_str(), dst.c_str() ) == 0 ) {
				staged.cleanup();
				renRc = 0;
			}
		}
		if ( renRc == 0 ) {
			staged.stagePath.clear();
			detail::fsyncParentDir( dst, false );
		} else if ( errno == EEXIST ) {
			struct stat existingSt{};
			const bool statOk =
				( ::stat( dst.c_str(), &existingSt ) == 0 && S_ISREG( existingSt.st_mode ) &&
				  existingSt.st_size >= 0 && static_cast<uint64_t>( existingSt.st_size ) == fileBytes );
			const bool existingReadOnly = statOk && ( ( existingSt.st_mode & 0222u ) == 0u );
			const bool existingOk =
				statOk && ( ( existingReadOnly && !verifyOnRestore_ ) || bool( verifyBlob( digest ) ) );
			if ( existingOk ) {
				staged.cleanup();
				(void)::utimensat( AT_FDCWD, dst.c_str(), nullptr, 0 );
			} else {
				// Existing CAS blob is writable/corrupt: atomically replace with verified staged blob!
				if ( ::rename( staged.stagePath.c_str(), dst.c_str() ) != 0 ) {
					staged.cleanup();
					return dagErr<OutputArtifactRef>(
						DagStatus::CasCorrupt, dst.string(),
						"existing CAS blob failed SHA-256 verification and could not be repaired" );
				}
				staged.stagePath.clear();
				detail::fsyncParentDir( dst, false );
			}
		} else {
			const int savedErr = errno;
			staged.cleanup();
			return dagErr<OutputArtifactRef>( DagStatus::IoError, dst.string(),
											  std::string( "CAS publish rename failed: " ) +
												  std::strerror( savedErr ) );
		}
		return dagOk<OutputArtifactRef>( staged.ref );
	}

	// Stage snapshot inside CAS off-lock, then atomically publish with RENAME_EXCL under brief lock.
	[[nodiscard]] DagResult<OutputArtifactRef> putFile( const std::filesystem::path& srcPath,
														const std::string& relPath ) const {
		auto stagedRes = stageFile( srcPath, relPath );
		if ( !stagedRes )
			return dagErr<OutputArtifactRef>( std::move( stagedRes ).error() );
		auto staged = std::move( stagedRes ).value();
		return publishStagedBlob( staged, false );
	}

	// Symlink-safe zero-copy APFS clonefile(2) restore directly beneath an opened destination dirfd.
	// Trusts 0444 immutable CAS blobs via O(1) fstat(size + regular + read-only) to preserve true
	// zero-copy clonefile speedup; automatically runs full SHA-256 if forceVerifyContentHash,
	// verifyOnRestore_, or any write permission bit (tampered blob) is set!
	[[nodiscard]] DagResult<engine::fx::Unit> restoreToDirFd( const Digest256& digest, int dstDirFd,
															  std::string_view leafName, uint32_t modeBits,
															  bool* outUsedClonefile = nullptr,
															  bool freshExclusiveStage = false,
															  uint64_t expectedSize = kUnknownBlobSize,
															  bool forceVerifyContentHash = false,
															  bool callerHoldsCasLock = false ) const {
		std::optional<detail::ScopedFileLock> casLock;
		if ( !callerHoldsCasLock ) {
			auto lk = acquireSharedLock();
			if ( !lk )
				return dagErr<engine::fx::Unit>( std::move( lk ).error() );
			casLock.emplace( std::move( lk ).value() );
		}
		if ( outUsedClonefile != nullptr )
			*outUsedClonefile = false;
		if ( leafName.empty() || leafName == "." || leafName == ".." ||
			 leafName.find( '/' ) != std::string_view::npos ||
			 leafName.find( '\0' ) != std::string_view::npos ) {
			return dagErr<engine::fx::Unit>( DagStatus::InvalidArgument, std::string( leafName ),
											 "invalid destination filename for CAS restore" );
		}

		const std::filesystem::path src = blobPathFor( digest );
		const int srcFd = ::open( src.c_str(), O_RDONLY | O_CLOEXEC );
		if ( srcFd < 0 ) {
			return dagErr<engine::fx::Unit>( DagStatus::CasCorrupt, src.string(),
											 "CAS blob missing for digest " + digest.toHex() );
		}
		struct stat srcSt{};
		if ( ::fstat( srcFd, &srcSt ) != 0 || !S_ISREG( srcSt.st_mode ) || srcSt.st_size < 0 ) {
			::close( srcFd );
			return dagErr<engine::fx::Unit>( DagStatus::CasCorrupt, src.string(),
											 "CAS blob is not a regular file for digest " + digest.toHex() );
		}
		if ( expectedSize != kUnknownBlobSize && static_cast<uint64_t>( srcSt.st_size ) != expectedSize ) {
			::close( srcFd );
			return dagErr<engine::fx::Unit>( DagStatus::CasCorrupt, src.string(),
											 "CAS blob size mismatch before restore for digest " + digest.toHex() );
		}

		const bool blobWritable = ( srcSt.st_mode & 0222u ) != 0u;
		if ( forceVerifyContentHash || verifyOnRestore_ || blobWritable ) {
			auto actualDigest = Sha256::hashFd( srcFd, src.string() );
			if ( !actualDigest || actualDigest.value() != digest ) {
				::close( srcFd );
				return dagErr<engine::fx::Unit>( DagStatus::CasCorrupt, src.string(),
												 "CAS blob SHA-256 verification failed before restore" );
			}
		}

		const std::string leafStr( leafName );
		const uint32_t writableMode = ( modeBits & 0777u ) | 0200u;

		// Exclusive fresh staging directory (e.g. materializeVersion's private mkdtemp dir):
		// fclonefileat fails atomically with EEXIST if any target existed, saving fstatat + renameat.
		if ( freshExclusiveStage && enableClonefile_ &&
			 ::fclonefileat( srcFd, dstDirFd, leafStr.c_str(), 0u ) == 0 ) {
			(void)::fchmodat( dstDirFd, leafStr.c_str(), static_cast<mode_t>( writableMode ),
							  AT_SYMLINK_NOFOLLOW );
			(void)::futimens( srcFd, nullptr );
			::close( srcFd );
			if ( outUsedClonefile != nullptr )
				*outUsedClonefile = true;
			return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
		}

		struct stat existingLeaf{};
		if ( ::fstatat( dstDirFd, leafStr.c_str(), &existingLeaf, AT_SYMLINK_NOFOLLOW ) == 0 ) {
			if ( S_ISLNK( existingLeaf.st_mode ) || S_ISDIR( existingLeaf.st_mode ) ) {
				::close( srcFd );
				return dagErr<engine::fx::Unit>(
					DagStatus::InvalidArgument, leafStr,
					"refusing to overwrite symlink or directory during CAS restore" );
			}
		}

		const std::string tmpName = ".orra_clone." + leafStr + "." + std::to_string( ::getpid() ) + "." +
									std::to_string( detail::nextTempSeq() );

		if ( enableClonefile_ && !freshExclusiveStage &&
			 ::fclonefileat( srcFd, dstDirFd, tmpName.c_str(), 0u ) == 0 ) {
			(void)::fchmodat( dstDirFd, tmpName.c_str(), static_cast<mode_t>( writableMode ),
							  AT_SYMLINK_NOFOLLOW );
			if ( ::renameat( dstDirFd, tmpName.c_str(), dstDirFd, leafStr.c_str() ) == 0 ) {
				(void)::futimens( srcFd, nullptr );
				::close( srcFd );
				if ( outUsedClonefile != nullptr )
					*outUsedClonefile = true;
				return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
			}
			::unlinkat( dstDirFd, tmpName.c_str(), 0 );
		}

		const int dstFd =
			::openat( dstDirFd, tmpName.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_NOFOLLOW | O_CLOEXEC,
					  static_cast<mode_t>( writableMode ) );
		if ( dstFd < 0 ) {
			const int savedErr = errno;
			::close( srcFd );
			return dagErr<engine::fx::Unit>( DagStatus::IoError, leafStr,
											 std::string( "openat temp restore file failed: " ) +
												 std::strerror( savedErr ) );
		}
		auto copied = copyFdToFd( srcFd, dstFd, src.string() );
		const bool synced = copied && detail::barrierSyncFd( dstFd );
		const bool chmodOk = synced && ( ::fchmod( dstFd, static_cast<mode_t>( writableMode ) ) == 0 );
		const int closeRc = ::close( dstFd );
		if ( !copied || !synced || !chmodOk || closeRc != 0 ) {
			::unlinkat( dstDirFd, tmpName.c_str(), 0 );
			::close( srcFd );
			if ( !copied )
				return copied;
			return dagErr<engine::fx::Unit>( DagStatus::IoError, leafStr,
											 "failed to write/sync restored blob" );
		}
		if ( ::renameat( dstDirFd, tmpName.c_str(), dstDirFd, leafStr.c_str() ) != 0 ) {
			const int savedErr = errno;
			::unlinkat( dstDirFd, tmpName.c_str(), 0 );
			::close( srcFd );
			return dagErr<engine::fx::Unit>( DagStatus::IoError, leafStr,
											 std::string( "renameat restored blob failed: " ) +
												 std::strerror( savedErr ) );
		}
		(void)::futimens( srcFd, nullptr );
		::close( srcFd );
		return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	// Zero-copy APFS clonefile(2) restore into target path with fast 0444 verification + atomic rename.
	[[nodiscard]] DagResult<engine::fx::Unit> restoreToPath( const Digest256& digest,
															 const std::filesystem::path& dstPath,
															 uint32_t modeBits,
															 bool* outUsedClonefile = nullptr,
															 uint64_t expectedSize = kUnknownBlobSize,
															 bool forceVerifyContentHash = false,
															 bool callerHoldsCasLock = false ) const {
		std::error_code ec;
		const std::filesystem::path parentDir =
			dstPath.has_parent_path() ? dstPath.parent_path() : std::filesystem::path( "." );
		std::filesystem::create_directories( parentDir, ec );
		if ( ec ) {
			return dagErr<engine::fx::Unit>( DagStatus::IoError, parentDir.string(),
											 "failed to create restore dir: " + ec.message() );
		}
		const int dirFd = ::open( parentDir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC );
		if ( dirFd < 0 ) {
			return dagErr<engine::fx::Unit>( DagStatus::IoError, parentDir.string(),
											 std::string( "open restore dir failed: " ) +
												 std::strerror( errno ) );
		}
		auto res = restoreToDirFd( digest, dirFd, dstPath.filename().string(), modeBits, outUsedClonefile,
								   false, expectedSize, forceVerifyContentHash, callerHoldsCasLock );
		::close( dirFd );
		return res;
	}

	[[nodiscard]] DagResult<engine::fx::Unit> verifyBlob( const Digest256& digest ) const {
		const std::filesystem::path p = blobPathFor( digest );
		auto actual = Sha256::hashFile( p );
		if ( !actual )
			return dagErr<engine::fx::Unit>( DagStatus::CasCorrupt, p.string(), actual.error().message );
		if ( actual.value() != digest ) {
			return dagErr<engine::fx::Unit>( DagStatus::CasCorrupt, p.string(),
											 "CAS blob SHA-256 mismatch (expected " + digest.toHex() +
												 ", got " + actual.value().toHex() + ")" );
		}
		return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	// LRU garbage collector honoring byte budget while protecting pinned manifest blobs.
	[[nodiscard]] DagResult<CasGcStats> garbageCollect( uint64_t maxBytes,
														std::span<const Digest256> pinnedDigests = {} ) const {
		auto casLock = acquireExclusiveLock();
		if ( !casLock )
			return dagErr<CasGcStats>( std::move( casLock ).error() );

		CasGcStats stats{};
		std::error_code ec;
		struct timespec nowRt{};
		(void)::clock_gettime( CLOCK_REALTIME, &nowRt );
		constexpr time_t kActiveStageGraceSec = 60;

		const std::filesystem::path tmpDir = casRoot_ / "tmp";
		if ( std::filesystem::is_directory( tmpDir, ec ) ) {
			for ( const auto& entry : std::filesystem::directory_iterator( tmpDir, ec ) ) {
				if ( ec )
					break;
				struct stat tst{};
				if ( ::lstat( entry.path().c_str(), &tst ) == 0 &&
					 ( nowRt.tv_sec - tst.st_mtimespec.tv_sec ) >= kActiveStageGraceSec ) {
					std::error_code remEc;
					std::filesystem::remove_all( entry.path(), remEc );
				}
			}
		}
		ec.clear();

		const std::filesystem::path blobsDir = casRoot_ / "blobs";
		if ( !std::filesystem::is_directory( blobsDir, ec ) )
			return dagOk<CasGcStats>( stats );

		engine::core::FlatHashSet<Digest256, Digest256Hash> pinned;
		pinned.reserve( pinnedDigests.size() * 2u + 16u );
		for ( const auto& d : pinnedDigests )
			pinned.insert( d );

		struct BlobMeta {
			std::filesystem::path path;
			Digest256 digest;
			uint64_t sizeBytes = 0u;
			int64_t mtimeSec = 0;
			int64_t mtimeNsec = 0;
			bool isPinned = false;
		};
		std::vector<BlobMeta> blobs;
		uint64_t totalBytes = 0u;

		for ( std::filesystem::recursive_directory_iterator it( blobsDir, ec );
			  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
			std::error_code entryEc;
			if ( !it->is_regular_file( entryEc ) || entryEc )
				continue;
			const std::string fname = it->path().filename().string();
			if ( fname.find( ".tmp." ) != std::string::npos ) {
				struct stat tst{};
				if ( ::lstat( it->path().c_str(), &tst ) == 0 && S_ISREG( tst.st_mode ) &&
					 ( nowRt.tv_sec - tst.st_mtimespec.tv_sec ) >= kActiveStageGraceSec ) {
					std::error_code remEc;
					std::filesystem::remove( it->path(), remEc );
				}
				continue;
			}
			auto parsedDigest = Digest256::fromHex( fname );
			if ( !parsedDigest.has_value() )
				continue;
			struct stat st{};
			if ( ::stat( it->path().c_str(), &st ) != 0 )
				continue;
			const uint64_t sz = st.st_size > 0 ? static_cast<uint64_t>( st.st_size ) : 0u;
			const bool isPin = pinned.contains( *parsedDigest );
			if ( isPin )
				++stats.pinnedProtected;
			blobs.push_back( { it->path(), *parsedDigest, sz, static_cast<int64_t>( st.st_mtimespec.tv_sec ),
							   static_cast<int64_t>( st.st_mtimespec.tv_nsec ), isPin } );
			totalBytes += sz;
			++stats.blobsScanned;
		}
		if ( ec ) {
			return dagErr<CasGcStats>( DagStatus::IoError, blobsDir.string(),
									   "CAS blob scan failed during GC: " + ec.message() );
		}

		std::sort( blobs.begin(), blobs.end(), []( const BlobMeta& a, const BlobMeta& b ) {
			if ( a.mtimeSec != b.mtimeSec )
				return a.mtimeSec < b.mtimeSec;
			return a.mtimeNsec < b.mtimeNsec;
		} );

		for ( const auto& b : blobs ) {
			if ( totalBytes <= maxBytes )
				break;
			if ( b.isPinned )
				continue;
			if ( ::unlink( b.path.c_str() ) == 0 ) {
				totalBytes -= b.sizeBytes;
				stats.bytesFreed += b.sizeBytes;
				++stats.blobsEvicted;
			}
		}
		stats.bytesRemaining = totalBytes;
		return dagOk<CasGcStats>( stats );
	}
};

// ============================================================================
// Persistent Action Cache Index (Two-Level Dynamic Depfile Key + Early Cutoff)
// ============================================================================

class ActionCacheIndex {
	static constexpr uint32_t kMagic = 0x4143434Fu; // "OCCA"
	static constexpr uint32_t kVersion = 3u;
	static constexpr uint32_t kHardMaxRecords = 16777216u;

	struct StoredActionRecord {
		ActionCacheRecord rec{};
		uint64_t seq = 0u;
	};

	std::filesystem::path indexPath_{};
	std::filesystem::path indexLockPath_{};
	uint32_t maxEntries_ = 131072u;
	uint64_t seqClock_ = 0u;
	engine::core::FlatHashMap<Digest256, StoredActionRecord, Digest256Hash> byBaseKey_{};
	engine::core::FlatHashMap<std::string, Digest256> lastOutputByNode_{};
	engine::core::FlatHashMap<std::string, std::vector<std::string>> lastDepsByNode_{};
	engine::core::FlatHashMap<std::string, std::vector<std::string>> lastNegativeDepsByNode_{};
	engine::core::FlatHashMap<std::string, uint64_t> nodeSeq_{};
	bool dirty_ = false;
	mutable std::mutex mutex_{};

	void clearAllLocked() {
		byBaseKey_.clear();
		lastOutputByNode_.clear();
		lastDepsByNode_.clear();
		lastNegativeDepsByNode_.clear();
		nodeSeq_.clear();
		seqClock_ = 0u;
	}

	// Bounded oldest-12.5% eviction for action records (ordered by timestampUtc then sequence).
	void trimBaseKeysLocked( size_t targetSize ) {
		if ( byBaseKey_.size() <= targetSize )
			return;
		const size_t removeCount = byBaseKey_.size() - targetSize;
		struct EvictCand {
			uint64_t timestampUtc = 0u;
			uint64_t seq = 0u;
			Digest256 key{};
		};
		std::vector<EvictCand> cands;
		cands.reserve( byBaseKey_.size() );
		for ( const auto& kv : byBaseKey_ )
			cands.push_back( { kv.second.rec.timestampUtc, kv.second.seq, kv.first } );
		auto older = []( const EvictCand& a, const EvictCand& b ) noexcept {
			if ( a.timestampUtc != b.timestampUtc )
				return a.timestampUtc < b.timestampUtc;
			return a.seq < b.seq;
		};
		if ( removeCount < cands.size() )
			std::nth_element( cands.begin(), cands.begin() + ptrdiff_t( removeCount ), cands.end(), older );
		for ( size_t i = 0u; i < removeCount && i < cands.size(); ++i )
			byBaseKey_.erase( cands[i].key );
	}

	// Bounded oldest-12.5% eviction for per-node auxiliary maps so they stay coherent and <= maxEntries_.
	template <class MapT> void trimNodeMapLocked( MapT& m, size_t targetSize ) {
		if ( m.size() <= targetSize )
			return;
		const size_t removeCount = m.size() - targetSize;
		struct NodeCand {
			uint64_t seq = 0u;
			const std::string* key = nullptr;
		};
		std::vector<NodeCand> cands;
		cands.reserve( m.size() );
		for ( const auto& kv : m ) {
			const uint64_t* sp = nodeSeq_.findPtr( kv.first );
			cands.push_back( { sp ? *sp : 0u, &kv.first } );
		}
		auto older = []( const NodeCand& a, const NodeCand& b ) noexcept { return a.seq < b.seq; };
		if ( removeCount < cands.size() )
			std::nth_element( cands.begin(), cands.begin() + ptrdiff_t( removeCount ), cands.end(), older );
		std::vector<std::string> victims;
		victims.reserve( removeCount );
		for ( size_t i = 0u; i < removeCount && i < cands.size(); ++i )
			victims.push_back( *cands[i].key );
		for ( const auto& k : victims ) {
			m.erase( k );
			if ( !lastOutputByNode_.contains( k ) && !lastDepsByNode_.contains( k ) &&
				 !lastNegativeDepsByNode_.contains( k ) ) {
				nodeSeq_.erase( k );
			}
		}
	}

	void ensureBaseKeyCapacityLocked( const Digest256& incomingKey ) {
		if ( byBaseKey_.size() >= maxEntries_ && !byBaseKey_.contains( incomingKey ) ) {
			const size_t evictCount = std::max<size_t>( 1u, size_t( maxEntries_ ) / 8u );
			const size_t target = ( size_t( maxEntries_ ) > evictCount ) ? ( size_t( maxEntries_ ) - evictCount )
																		 : 0u;
			trimBaseKeysLocked( target );
		}
	}

	template <class MapT> void ensureNodeMapCapacityLocked( MapT& m, const std::string& nodeId ) {
		if ( m.size() >= maxEntries_ && !m.contains( nodeId ) ) {
			const size_t evictCount = std::max<size_t>( 1u, size_t( maxEntries_ ) / 8u );
			const size_t target = ( size_t( maxEntries_ ) > evictCount ) ? ( size_t( maxEntries_ ) - evictCount )
																		 : 0u;
			trimNodeMapLocked( m, target );
		}
	}

public:
	ActionCacheIndex() = default;

	void configure( std::filesystem::path indexPath, uint32_t maxEntries,
					std::filesystem::path lockPath = {} ) {
		std::lock_guard lock( mutex_ );
		indexPath_ = std::move( indexPath );
		if ( !lockPath.empty() ) {
			indexLockPath_ = std::move( lockPath );
		} else if ( !indexPath_.empty() && indexPath_.has_parent_path() ) {
			indexLockPath_ = indexPath_.parent_path() / ".orra_index.lock";
		} else {
			indexLockPath_.clear();
		}
		maxEntries_ = std::max<uint32_t>( maxEntries, 256u );
	}

	[[nodiscard]] DagResult<size_t> load() {
		std::lock_guard lock( mutex_ );
		clearAllLocked();
		dirty_ = false;
		if ( indexPath_.empty() )
			return dagOk<size_t>( 0u );
		std::error_code ec;
		if ( !std::filesystem::exists( indexPath_, ec ) )
			return dagOk<size_t>( 0u );
		auto fileLock = detail::ScopedFileLock::acquireShared( indexLockPath_ );
		if ( !fileLock )
			return dagErr<size_t>( std::move( fileLock ).error() );
		auto raw = detail::readFileBytes( indexPath_ );
		if ( !raw )
			return dagErr<size_t>( std::move( raw ).error() );
		auto payloadRes = detail::unwrapEnvelope( raw.value(), kMagic, kVersion, indexPath_.string() );
		if ( !payloadRes )
			return dagErr<size_t>( std::move( payloadRes ).error() );

		const auto payload = payloadRes.value();
		detail::BinaryReader r( payload.data(), payload.size() );
		uint32_t recCount = 0u;
		if ( !r.readU32( recCount ) || recCount > kHardMaxRecords ) {
			return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
								   "invalid action-cache record count" );
		}
		byBaseKey_.reserve( recCount * 2u + 16u );
		for ( uint32_t i = 0u; i < recCount; ++i ) {
			ActionCacheRecord rec{};
			uint32_t outCount = 0u;
			uint32_t depCount = 0u;
			uint32_t negCount = 0u;
			uint32_t hasDepfileArt = 0u;
			if ( !r.readDigest( rec.baseKey ) || !r.readDigest( rec.actionKey ) ||
				 !r.readDigest( rec.outputContentDigest ) || !r.readI32( rec.exitCode ) ||
				 !r.readU64( rec.durationUs ) || !r.readU64( rec.timestampUtc ) ||
				 !r.readDigest( rec.stdoutDigest ) || !r.readU32( outCount ) || outCount > 65536u ) {
				clearAllLocked();
				return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
									   "corrupt action-cache record header" );
			}
			rec.outputs.resize( outCount );
			for ( uint32_t oi = 0u; oi < outCount; ++oi ) {
				auto& o = rec.outputs[oi];
				if ( !r.readString( o.relPath ) || !r.readDigest( o.blobDigest ) || !r.readU64( o.sizeBytes ) ||
					 !r.readU32( o.modeBits ) ) {
					clearAllLocked();
					return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
										   "corrupt action-cache output entry" );
				}
			}
			if ( !r.readU32( depCount ) || depCount > 262144u ) {
				clearAllLocked();
				return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
									   "corrupt action-cache dep count" );
			}
			rec.discoveredDeps.resize( depCount );
			for ( uint32_t di = 0u; di < depCount; ++di ) {
				if ( !r.readString( rec.discoveredDeps[di] ) ) {
					clearAllLocked();
					return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
										   "corrupt action-cache dep string" );
				}
			}
			if ( !r.readU32( negCount ) || negCount > 262144u ) {
				clearAllLocked();
				return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
									   "corrupt action-cache negative dep count" );
			}
			rec.negativeDeps.resize( negCount );
			for ( uint32_t ni = 0u; ni < negCount; ++ni ) {
				if ( !r.readString( rec.negativeDeps[ni] ) ) {
					clearAllLocked();
					return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
										   "corrupt action-cache negative dep string" );
				}
			}
			if ( !r.readU32( hasDepfileArt ) ) {
				clearAllLocked();
				return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
									   "corrupt action-cache depfile flag" );
			}
			if ( hasDepfileArt != 0u ) {
				OutputArtifactRef df{};
				if ( !r.readString( df.relPath ) || !r.readDigest( df.blobDigest ) ||
					 !r.readU64( df.sizeBytes ) || !r.readU32( df.modeBits ) ) {
					clearAllLocked();
					return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
										   "corrupt action-cache depfile artifact" );
				}
				rec.depfileArtifact = std::move( df );
			}
			const Digest256 bKey = rec.baseKey;
			const uint64_t seq = ++seqClock_;
			byBaseKey_.insert_or_assign( bKey, StoredActionRecord{ std::move( rec ), seq } );
		}

		uint32_t nodeCount = 0u;
		if ( !r.readU32( nodeCount ) || nodeCount > kHardMaxRecords ) {
			clearAllLocked();
			return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
								   "corrupt action-cache last-output count" );
		}
		lastOutputByNode_.reserve( nodeCount * 2u + 16u );
		for ( uint32_t i = 0u; i < nodeCount; ++i ) {
			std::string nodeId;
			Digest256 d{};
			if ( !r.readString( nodeId ) || !r.readDigest( d ) ) {
				clearAllLocked();
				return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
									   "corrupt action-cache last-output record" );
			}
			const uint64_t seq = ++seqClock_;
			nodeSeq_.insert_or_assign( nodeId, seq );
			lastOutputByNode_.insert_or_assign( std::move( nodeId ), d );
		}

		uint32_t depNodeCount = 0u;
		if ( !r.readU32( depNodeCount ) || depNodeCount > kHardMaxRecords ) {
			clearAllLocked();
			return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
								   "corrupt action-cache last-deps count" );
		}
		lastDepsByNode_.reserve( depNodeCount * 2u + 16u );
		for ( uint32_t i = 0u; i < depNodeCount; ++i ) {
			std::string nodeId;
			uint32_t nDeps = 0u;
			if ( !r.readString( nodeId ) || !r.readU32( nDeps ) || nDeps > 262144u ) {
				clearAllLocked();
				return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
									   "corrupt action-cache last-deps header" );
			}
			std::vector<std::string> deps( nDeps );
			for ( uint32_t k = 0u; k < nDeps; ++k ) {
				if ( !r.readString( deps[k] ) ) {
					clearAllLocked();
					return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
										   "corrupt action-cache last-deps string" );
				}
			}
			const uint64_t seq = ++seqClock_;
			nodeSeq_.insert_or_assign( nodeId, seq );
			lastDepsByNode_.insert_or_assign( std::move( nodeId ), std::move( deps ) );
		}

		uint32_t negDepNodeCount = 0u;
		if ( !r.readU32( negDepNodeCount ) || negDepNodeCount > kHardMaxRecords ) {
			clearAllLocked();
			return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
								   "corrupt action-cache last-negative-deps count" );
		}
		lastNegativeDepsByNode_.reserve( negDepNodeCount * 2u + 16u );
		for ( uint32_t i = 0u; i < negDepNodeCount; ++i ) {
			std::string nodeId;
			uint32_t nNegs = 0u;
			if ( !r.readString( nodeId ) || !r.readU32( nNegs ) || nNegs > 262144u ) {
				clearAllLocked();
				return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
									   "corrupt action-cache last-negative-deps header" );
			}
			std::vector<std::string> negs( nNegs );
			for ( uint32_t k = 0u; k < nNegs; ++k ) {
				if ( !r.readString( negs[k] ) ) {
					clearAllLocked();
					return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
										   "corrupt action-cache last-negative-deps string" );
				}
			}
			const uint64_t seq = ++seqClock_;
			nodeSeq_.insert_or_assign( nodeId, seq );
			lastNegativeDepsByNode_.insert_or_assign( std::move( nodeId ), std::move( negs ) );
		}

		if ( r.remaining() != 0u ) {
			clearAllLocked();
			return dagErr<size_t>( DagStatus::CasCorrupt, indexPath_.string(),
								   "trailing unconsumed bytes in action-cache payload" );
		}

		// If the persisted cache was created under a higher maxEntries_, trim cleanly to configured cap.
		if ( byBaseKey_.size() > maxEntries_ ) {
			trimBaseKeysLocked( maxEntries_ );
			dirty_ = true;
		}
		if ( lastOutputByNode_.size() > maxEntries_ ) {
			trimNodeMapLocked( lastOutputByNode_, maxEntries_ );
			dirty_ = true;
		}
		if ( lastDepsByNode_.size() > maxEntries_ ) {
			trimNodeMapLocked( lastDepsByNode_, maxEntries_ );
			dirty_ = true;
		}
		if ( lastNegativeDepsByNode_.size() > maxEntries_ ) {
			trimNodeMapLocked( lastNegativeDepsByNode_, maxEntries_ );
			dirty_ = true;
		}
		return dagOk<size_t>( byBaseKey_.size() );
	}

	[[nodiscard]] DagResult<engine::fx::Unit> saveIfDirty() {
		std::lock_guard lock( mutex_ );
		if ( !dirty_ || indexPath_.empty() )
			return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
		auto fileLock = detail::ScopedFileLock::acquireExclusive( indexLockPath_ );
		if ( !fileLock )
			return dagErr<engine::fx::Unit>( std::move( fileLock ).error() );
		detail::BinaryWriter w;
		w.reserve( byBaseKey_.size() * 320u + 64u );
		w.writeU32( static_cast<uint32_t>( byBaseKey_.size() ) );
		for ( const auto& kv : byBaseKey_ ) {
			const auto& rec = kv.second.rec;
			w.writeDigest( rec.baseKey );
			w.writeDigest( rec.actionKey );
			w.writeDigest( rec.outputContentDigest );
			w.writeI32( rec.exitCode );
			w.writeU64( rec.durationUs );
			w.writeU64( rec.timestampUtc );
			w.writeDigest( rec.stdoutDigest );
			w.writeU32( static_cast<uint32_t>( rec.outputs.size() ) );
			for ( const auto& o : rec.outputs ) {
				w.writeString( o.relPath );
				w.writeDigest( o.blobDigest );
				w.writeU64( o.sizeBytes );
				w.writeU32( o.modeBits );
			}
			w.writeU32( static_cast<uint32_t>( rec.discoveredDeps.size() ) );
			for ( const auto& dep : rec.discoveredDeps )
				w.writeString( dep );
			w.writeU32( static_cast<uint32_t>( rec.negativeDeps.size() ) );
			for ( const auto& nd : rec.negativeDeps )
				w.writeString( nd );
			if ( rec.depfileArtifact.has_value() ) {
				w.writeU32( 1u );
				w.writeString( rec.depfileArtifact->relPath );
				w.writeDigest( rec.depfileArtifact->blobDigest );
				w.writeU64( rec.depfileArtifact->sizeBytes );
				w.writeU32( rec.depfileArtifact->modeBits );
			} else {
				w.writeU32( 0u );
			}
		}
		w.writeU32( static_cast<uint32_t>( lastOutputByNode_.size() ) );
		for ( const auto& [nodeId, digest] : lastOutputByNode_ ) {
			w.writeString( nodeId );
			w.writeDigest( digest );
		}
		w.writeU32( static_cast<uint32_t>( lastDepsByNode_.size() ) );
		for ( const auto& [nodeId, deps] : lastDepsByNode_ ) {
			w.writeString( nodeId );
			w.writeU32( static_cast<uint32_t>( deps.size() ) );
			for ( const auto& d : deps )
				w.writeString( d );
		}
		w.writeU32( static_cast<uint32_t>( lastNegativeDepsByNode_.size() ) );
		for ( const auto& [nodeId, negs] : lastNegativeDepsByNode_ ) {
			w.writeString( nodeId );
			w.writeU32( static_cast<uint32_t>( negs.size() ) );
			for ( const auto& nd : negs )
				w.writeString( nd );
		}

		const auto wrapped = detail::wrapEnvelope( kMagic, kVersion, w.bytes() );
		auto res = detail::atomicWriteBytes( indexPath_, wrapped );
		if ( !res )
			return res;
		dirty_ = false;
		return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] std::optional<ActionCacheRecord> findByBaseKey( const Digest256& baseKey ) const {
		std::lock_guard lock( mutex_ );
		if ( const StoredActionRecord* sr = byBaseKey_.findPtr( baseKey ) )
			return sr->rec;
		return std::nullopt;
	}

	[[nodiscard]] std::optional<Digest256> previousNodeOutputDigest( const std::string& nodeId ) const {
		std::lock_guard lock( mutex_ );
		if ( const Digest256* d = lastOutputByNode_.findPtr( nodeId ) )
			return *d;
		return std::nullopt;
	}

	[[nodiscard]] std::optional<std::vector<std::string>>
	lastDiscoveredDeps( const std::string& nodeId ) const {
		std::lock_guard lock( mutex_ );
		if ( const auto* deps = lastDepsByNode_.findPtr( nodeId ) )
			return *deps;
		return std::nullopt;
	}

	[[nodiscard]] std::optional<std::vector<std::string>> lastNegativeDeps( const std::string& nodeId ) const {
		std::lock_guard lock( mutex_ );
		if ( const auto* negs = lastNegativeDepsByNode_.findPtr( nodeId ) )
			return *negs;
		return std::nullopt;
	}

	void recordNodeDeps( const std::string& nodeId, std::vector<std::string> deps ) {
		std::lock_guard lock( mutex_ );
		if ( const auto* existing = lastDepsByNode_.findPtr( nodeId );
			 existing != nullptr && *existing == deps )
			return;
		ensureNodeMapCapacityLocked( lastDepsByNode_, nodeId );
		nodeSeq_.insert_or_assign( nodeId, ++seqClock_ );
		lastDepsByNode_.insert_or_assign( nodeId, std::move( deps ) );
		dirty_ = true;
	}

	void recordNodeNegativeDeps( const std::string& nodeId, std::vector<std::string> negDeps ) {
		std::lock_guard lock( mutex_ );
		if ( negDeps.empty() ) {
			if ( lastNegativeDepsByNode_.contains( nodeId ) ) {
				lastNegativeDepsByNode_.erase( nodeId );
				dirty_ = true;
			}
			return;
		}
		if ( const auto* existing = lastNegativeDepsByNode_.findPtr( nodeId );
			 existing != nullptr && *existing == negDeps )
			return;
		ensureNodeMapCapacityLocked( lastNegativeDepsByNode_, nodeId );
		nodeSeq_.insert_or_assign( nodeId, ++seqClock_ );
		lastNegativeDepsByNode_.insert_or_assign( nodeId, std::move( negDeps ) );
		dirty_ = true;
	}

	void clearNodeLastOutput( const std::string& nodeId ) {
		std::lock_guard lock( mutex_ );
		if ( lastOutputByNode_.contains( nodeId ) ) {
			lastOutputByNode_.erase( nodeId );
			dirty_ = true;
		}
	}

	void put( const std::string& nodeId, ActionCacheRecord rec ) {
		std::lock_guard lock( mutex_ );
		const Digest256 bKey = rec.baseKey;
		const Digest256 outDigest = rec.outputContentDigest;
		ensureBaseKeyCapacityLocked( bKey );
		ensureNodeMapCapacityLocked( lastOutputByNode_, nodeId );
		if ( !rec.discoveredDeps.empty() ) {
			ensureNodeMapCapacityLocked( lastDepsByNode_, nodeId );
			lastDepsByNode_.insert_or_assign( nodeId, rec.discoveredDeps );
		}
		if ( !rec.negativeDeps.empty() ) {
			ensureNodeMapCapacityLocked( lastNegativeDepsByNode_, nodeId );
			lastNegativeDepsByNode_.insert_or_assign( nodeId, rec.negativeDeps );
		} else {
			lastNegativeDepsByNode_.erase( nodeId );
		}
		const uint64_t seq = ++seqClock_;
		nodeSeq_.insert_or_assign( nodeId, seq );
		byBaseKey_.insert_or_assign( bKey, StoredActionRecord{ std::move( rec ), seq } );
		lastOutputByNode_.insert_or_assign( nodeId, outDigest );
		dirty_ = true;
	}
};

// ============================================================================
// Dagger-Style Persistent Mutable Cache Volumes
// ============================================================================

class CacheVolumeManager {
	std::filesystem::path volumesRoot_{};

public:
	CacheVolumeManager() = default;

	void configure( std::filesystem::path volumesRoot ) { volumesRoot_ = std::move( volumesRoot ); }

	[[nodiscard]] std::filesystem::path volumePath( CacheVolumeKind kind ) const {
		return volumesRoot_ / std::string( cacheVolumeName( kind ) );
	}

	[[nodiscard]] DagResult<std::filesystem::path> ensureVolume( CacheVolumeKind kind ) const {
		const std::filesystem::path dir = volumePath( kind );
		std::error_code ec;
		std::filesystem::create_directories( dir, ec );
		if ( ec ) {
			return dagErr<std::filesystem::path>( DagStatus::IoError, dir.string(),
												  "failed to create CacheVolume directory: " + ec.message() );
		}
		const std::filesystem::path meta = dir / ".volume_meta.json";
		if ( !std::filesystem::exists( meta, ec ) ) {
			std::ostringstream oss;
			oss << "{\"schema_version\":1,\"volume\":\"" << cacheVolumeName( kind )
				<< "\",\"created_utc\":" << detail::nowUtcSeconds() << "}\n";
			(void)detail::atomicWriteText( meta, oss.str() );
		}
		return dagOk<std::filesystem::path>( dir );
	}

	[[nodiscard]] DagResult<uint64_t> pruneVolume( CacheVolumeKind kind ) const {
		const std::filesystem::path dir = volumePath( kind );
		std::error_code ec;
		if ( !std::filesystem::exists( dir, ec ) )
			return dagOk<uint64_t>( 0u );
		uint64_t freed = 0u;
		for ( std::filesystem::recursive_directory_iterator it( dir, ec );
			  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
			if ( it->is_regular_file( ec ) && !ec )
				freed += static_cast<uint64_t>( it->file_size( ec ) );
		}
		std::filesystem::remove_all( dir, ec );
		if ( ec ) {
			return dagErr<uint64_t>( DagStatus::IoError, dir.string(),
									 "failed to prune CacheVolume: " + ec.message() );
		}
		return dagOk<uint64_t>( freed );
	}
};

// ============================================================================
// Two-Phase Native flock(2) Project Lock (Compatible with ORRA_JOB_FD)
// ============================================================================

class TwoPhaseJobLock {
	int fd_ = -1;
	bool inherited_ = false;

public:
	TwoPhaseJobLock() = default;
	~TwoPhaseJobLock() { release(); }

	TwoPhaseJobLock( const TwoPhaseJobLock& ) = delete;
	TwoPhaseJobLock& operator=( const TwoPhaseJobLock& ) = delete;

	[[nodiscard]] bool isHeld() const noexcept { return fd_ >= 0; }
	[[nodiscard]] int rawFd() const noexcept { return fd_; }

	[[nodiscard]] DagResult<engine::fx::Unit> acquire( const std::filesystem::path& lockPath ) {
		return acquireImpl( lockPath, true );
	}

	// A workspace slot is always independent of the project lock. Do not
	// block an existing owner that may be waiting for the project queue.
	[[nodiscard]] DagResult<engine::fx::Unit> tryAcquire( const std::filesystem::path& lockPath ) {
		return acquireImpl( lockPath, false );
	}

private:
	[[nodiscard]] DagResult<engine::fx::Unit> acquireImpl( const std::filesystem::path& lockPath, bool wait ) {
		if ( fd_ >= 0 )
			return dagOk<engine::fx::Unit>( engine::fx::Unit{} );

		std::error_code ec;
		if ( lockPath.has_parent_path() ) {
			std::filesystem::create_directories( lockPath.parent_path(), ec );
			if ( ec ) {
				return dagErr<engine::fx::Unit>( DagStatus::LockFailed, lockPath.string(),
												 "failed to create lock directory: " + ec.message() );
			}
		}

		// Ensure lock file exists before checking inherited ORRA_JOB_FD samestat.
		const int openFd = ::open(
			lockPath.c_str(), O_CREAT | O_APPEND | O_WRONLY | ( wait ? 0 : O_NOFOLLOW | O_CLOEXEC ), 0644 );
		if ( openFd < 0 ) {
			return dagErr<engine::fx::Unit>( DagStatus::LockFailed, lockPath.string(),
											 std::string( "open lock failed: " ) + std::strerror( errno ) );
		}

		if ( const char* envFdStr = std::getenv( "ORRA_JOB_FD" );
			 wait && envFdStr != nullptr && *envFdStr != '\0' ) {
			char* endPtr = nullptr;
			const long parsed = std::strtol( envFdStr, &endPtr, 10 );
			if ( endPtr != envFdStr && *endPtr == '\0' && parsed >= 0 && parsed <= 65535 ) {
				// A closed descriptor may have just been reused by open(). It
				// cannot be proof that this process inherited the caller's lock.
				if ( parsed == openFd ) {
					::close( openFd );
					return dagErr<engine::fx::Unit>( DagStatus::LockFailed, lockPath.string(),
													 "ORRA_JOB_FD was closed before launching the build" );
				}
				struct stat stInherited{};
				struct stat stLock{};
				if ( ::fstat( static_cast<int>( parsed ), &stInherited ) == 0 &&
					 ::fstat( openFd, &stLock ) == 0 && stInherited.st_dev == stLock.st_dev &&
					 stInherited.st_ino == stLock.st_ino ) {
					::close( openFd );
					fd_ = static_cast<int>( parsed );
					inherited_ = true;
					return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
				}
			}
		}

		int flockRc = 0;
		do {
			flockRc = ::flock( openFd, LOCK_EX | LOCK_NB );
		} while ( flockRc != 0 && errno == EINTR );
		if ( flockRc != 0 ) {
			if ( wait && ( errno == EWOULDBLOCK || errno == EAGAIN ) ) {
				do {
					flockRc = ::flock( openFd, LOCK_EX );
				} while ( flockRc != 0 && errno == EINTR );
				if ( flockRc != 0 ) {
					const int savedErr = errno;
					::close( openFd );
					return dagErr<engine::fx::Unit>( DagStatus::LockFailed, lockPath.string(),
													 std::string( "flock failed: " ) +
														 std::strerror( savedErr ) );
				}
			} else {
				const int savedErr = errno;
				::close( openFd );
				return dagErr<engine::fx::Unit>( DagStatus::LockFailed, lockPath.string(),
												 std::string( "flock failed: " ) + std::strerror( savedErr ) );
			}
		}

		if ( !wait ) {
			fd_ = openFd;
			return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
		}

		// Clear FD_CLOEXEC so child builds spawned with ORRA_JOB_FD inherit the held lock cleanly.
		const int fdFlags = ::fcntl( openFd, F_GETFD );
		if ( fdFlags >= 0 )
			(void)::fcntl( openFd, F_SETFD, fdFlags & ~FD_CLOEXEC );

		fd_ = openFd;
		inherited_ = false;
		return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

public:
	void release() noexcept {
		if ( fd_ >= 0 && !inherited_ )
			::close( fd_ );
		fd_ = -1;
		inherited_ = false;
	}
};

// ============================================================================
// Thread-Safe Native posix_spawn(2) + poll(2) + wait4(2) Process Runner
// ============================================================================

class ProcessRunner {
	static std::vector<std::string>
	buildEnvStrings( std::span<const std::pair<std::string, std::string>> overrides, int inheritedLockFd ) {
		std::unordered_map<std::string, std::string> envMap;
		if ( char*** envPtr = _NSGetEnviron(); envPtr != nullptr && *envPtr != nullptr ) {
			for ( char** p = *envPtr; *p != nullptr; ++p ) {
				const std::string_view entry( *p );
				const size_t eq = entry.find( '=' );
				if ( eq != std::string_view::npos ) {
					envMap.emplace( std::string( entry.substr( 0u, eq ) ),
									std::string( entry.substr( eq + 1u ) ) );
				}
			}
		}
		for ( const auto& [k, v] : overrides )
			envMap[k] = v;
		if ( inheritedLockFd >= 0 )
			envMap["ORRA_JOB_FD"] = std::to_string( inheritedLockFd );
		else
			envMap.erase( "ORRA_JOB_FD" );

		std::vector<std::string> out;
		out.reserve( envMap.size() );
		for ( const auto& [k, v] : envMap )
			out.push_back( k + "=" + v );
		return out;
	}

public:
	[[nodiscard]] static DagResult<ProcessResult>
	run( const std::vector<std::string>& argv, const std::filesystem::path& workingDir = {},
		 std::span<const std::pair<std::string, std::string>> extraEnv = {}, uint32_t timeoutMs = 120000u,
		 int inheritedLockFd = -1 ) {
		if ( argv.empty() || argv[0].empty() ) {
			return dagErr<ProcessResult>( DagStatus::InvalidArgument, "posix_spawn", "empty command argv" );
		}

		int outPipe[2] = { -1, -1 };
		int errPipe[2] = { -1, -1 };
		if ( ::pipe( outPipe ) != 0 ) {
			return dagErr<ProcessResult>( DagStatus::IoError, argv[0],
										  std::string( "pipe(stdout) failed: " ) + std::strerror( errno ) );
		}
		if ( ::pipe( errPipe ) != 0 ) {
			::close( outPipe[0] );
			::close( outPipe[1] );
			return dagErr<ProcessResult>( DagStatus::IoError, argv[0],
										  std::string( "pipe(stderr) failed: " ) + std::strerror( errno ) );
		}

		auto setNonBlockCloexec = []( int fd ) noexcept {
			const int fl = ::fcntl( fd, F_GETFL );
			if ( fl >= 0 )
				(void)::fcntl( fd, F_SETFL, fl | O_NONBLOCK );
			(void)::fcntl( fd, F_SETFD, FD_CLOEXEC );
		};
		setNonBlockCloexec( outPipe[0] );
		setNonBlockCloexec( errPipe[0] );
		(void)::fcntl( outPipe[1], F_SETFD, FD_CLOEXEC );
		(void)::fcntl( errPipe[1], F_SETFD, FD_CLOEXEC );

		posix_spawn_file_actions_t actions{};
		if ( ::posix_spawn_file_actions_init( &actions ) != 0 ) {
			::close( outPipe[0] );
			::close( outPipe[1] );
			::close( errPipe[0] );
			::close( errPipe[1] );
			return dagErr<ProcessResult>( DagStatus::ExecutionFailed, argv[0],
										  "posix_spawn_file_actions_init failed" );
		}

		posix_spawnattr_t spawnAttr{};
		if ( ::posix_spawnattr_init( &spawnAttr ) != 0 ) {
			(void)::posix_spawn_file_actions_destroy( &actions );
			::close( outPipe[0] );
			::close( outPipe[1] );
			::close( errPipe[0] );
			::close( errPipe[1] );
			return dagErr<ProcessResult>( DagStatus::ExecutionFailed, argv[0], "posix_spawnattr_init failed" );
		}

		struct SpawnCleanup {
			posix_spawn_file_actions_t* act;
			posix_spawnattr_t* attr;
			int outR;
			int outW;
			int errR;
			int errW;
			~SpawnCleanup() noexcept {
				if ( attr != nullptr )
					(void)::posix_spawnattr_destroy( attr );
				if ( act != nullptr )
					(void)::posix_spawn_file_actions_destroy( act );
				if ( outR >= 0 )
					::close( outR );
				if ( outW >= 0 )
					::close( outW );
				if ( errR >= 0 )
					::close( errR );
				if ( errW >= 0 )
					::close( errW );
			}
		} guard{ &actions, &spawnAttr, outPipe[0], outPipe[1], errPipe[0], errPipe[1] };

		(void)::posix_spawnattr_setflags( &spawnAttr, POSIX_SPAWN_CLOEXEC_DEFAULT | POSIX_SPAWN_SETPGROUP );
		(void)::posix_spawnattr_setpgroup( &spawnAttr, 0 );

		(void)::posix_spawn_file_actions_addopen( &actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0 );
		(void)::posix_spawn_file_actions_adddup2( &actions, outPipe[1], STDOUT_FILENO );
		(void)::posix_spawn_file_actions_adddup2( &actions, errPipe[1], STDERR_FILENO );
		if ( inheritedLockFd >= 0 )
			(void)::posix_spawn_file_actions_addinherit_np( &actions, inheritedLockFd );

		std::string cwdStr;
		if ( !workingDir.empty() ) {
			cwdStr = workingDir.string();
#if defined( __MAC_OS_X_VERSION_MIN_REQUIRED ) && __MAC_OS_X_VERSION_MIN_REQUIRED >= 260000
			(void)::posix_spawn_file_actions_addchdir( &actions, cwdStr.c_str() );
#elif defined( __MAC_OS_X_VERSION_MAX_ALLOWED ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
			if ( __builtin_available( macOS 26.0, * ) ) {
				(void)::posix_spawn_file_actions_addchdir( &actions, cwdStr.c_str() );
			} else {
				(void)::posix_spawn_file_actions_addchdir_np( &actions, cwdStr.c_str() );
			}
#else
			(void)::posix_spawn_file_actions_addchdir_np( &actions, cwdStr.c_str() );
#endif
		}

		std::vector<std::string> argvCopy = argv;
		std::vector<char*> cArgv;
		cArgv.reserve( argvCopy.size() + 1u );
		for ( auto& s : argvCopy )
			cArgv.push_back( s.data() );
		cArgv.push_back( nullptr );

		std::vector<std::string> envStrings = buildEnvStrings( extraEnv, inheritedLockFd );
		std::vector<char*> cEnvp;
		cEnvp.reserve( envStrings.size() + 1u );
		for ( auto& s : envStrings )
			cEnvp.push_back( s.data() );
		cEnvp.push_back( nullptr );

		const uint64_t t0 = detail::monotonicNowNs();
		pid_t pid = -1;
		const int spawnRc =
			( argvCopy[0].find( '/' ) != std::string::npos )
				? ::posix_spawn( &pid, argvCopy[0].c_str(), &actions, &spawnAttr, cArgv.data(), cEnvp.data() )
				: ::posix_spawnp( &pid, argvCopy[0].c_str(), &actions, &spawnAttr, cArgv.data(), cEnvp.data() );
		if ( spawnRc != 0 ) {
			return dagErr<ProcessResult>( DagStatus::ExecutionFailed, argvCopy[0],
										  std::string( "posix_spawn failed: " ) + std::strerror( spawnRc ) );
		}

		::close( guard.outW );
		guard.outW = -1;
		::close( guard.errW );
		guard.errW = -1;

		ProcessResult res{};
		bool outOpen = true;
		bool errOpen = true;
		bool reaped = false;
		uint64_t reapedAtNs = 0u;
		int waitStatus = 0;
		struct rusage ru{};
		std::array<char, 8192> chunk{};

		auto drainPipe = [&]( int fd, std::string& dst, bool& isOpen ) {
			for ( ;; ) {
				const ssize_t n = ::read( fd, chunk.data(), chunk.size() );
				if ( n > 0 ) {
					dst.append( chunk.data(), static_cast<size_t>( n ) );
				} else if ( n == 0 ) {
					isOpen = false;
					break;
				} else {
					if ( errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR )
						break;
					isOpen = false;
					break;
				}
			}
		};

		const uint64_t timeoutNs = static_cast<uint64_t>( timeoutMs ) * 1'000'000ull;
		constexpr uint64_t kPostExitPipeGraceNs = 50'000'000ull;

		while ( outOpen || errOpen || !reaped ) {
			const uint64_t nowNs = detail::monotonicNowNs();
			const uint64_t elapsedNs = nowNs - t0;

			if ( timeoutMs > 0u && elapsedNs >= timeoutNs ) {
				res.timedOut = true;
				if ( !reaped ) {
					(void)::kill( -pid, SIGTERM );
					const uint64_t killGraceEnd = detail::monotonicNowNs() + 50'000'000ull;
					while ( detail::monotonicNowNs() < killGraceEnd ) {
						if ( ::wait4( pid, &waitStatus, WNOHANG, &ru ) == pid ) {
							reaped = true;
							break;
						}
						(void)::poll( nullptr, 0u, 5 );
					}
					if ( !reaped ) {
						(void)::kill( -pid, SIGKILL );
						(void)::wait4( pid, &waitStatus, 0, &ru );
						reaped = true;
					} else {
						// Leader exited on SIGTERM; still SIGKILL process group so TERM-ignoring descendants
						// die.
						(void)::kill( -pid, SIGKILL );
					}
				} else {
					(void)::kill( -pid, SIGKILL );
				}
				break;
			}

			if ( reaped && ( nowNs - reapedAtNs ) >= kPostExitPipeGraceNs ) {
				// Direct child exited; stop draining if an orphaned descendant kept a pipe write end open.
				(void)::kill( -pid, SIGKILL );
				break;
			}

			struct pollfd pfds[2]{};
			nfds_t nfds = 0u;
			int outSlot = -1;
			int errSlot = -1;
			if ( outOpen ) {
				outSlot = static_cast<int>( nfds );
				pfds[nfds].fd = guard.outR;
				pfds[nfds].events = POLLIN | POLLHUP;
				++nfds;
			}
			if ( errOpen ) {
				errSlot = static_cast<int>( nfds );
				pfds[nfds].fd = guard.errR;
				pfds[nfds].events = POLLIN | POLLHUP;
				++nfds;
			}

			int sliceMs = reaped ? 5 : 10;
			if ( timeoutMs > 0u ) {
				const uint64_t remMs =
					( timeoutNs > elapsedNs ) ? ( ( timeoutNs - elapsedNs ) / 1'000'000ull ) : 0ull;
				sliceMs = static_cast<int>(
					std::min<uint64_t>( static_cast<uint64_t>( sliceMs ), std::max<uint64_t>( 1ull, remMs ) ) );
			}

			if ( nfds > 0u ) {
				const int prc = ::poll( pfds, nfds, sliceMs );
				if ( prc > 0 ) {
					if ( outSlot >= 0 && ( pfds[outSlot].revents & ( POLLIN | POLLHUP | POLLERR ) ) != 0 )
						drainPipe( guard.outR, res.stdoutText, outOpen );
					if ( errSlot >= 0 && ( pfds[errSlot].revents & ( POLLIN | POLLHUP | POLLERR ) ) != 0 )
						drainPipe( guard.errR, res.stderrText, errOpen );
				}
			} else if ( !reaped ) {
				if ( timeoutMs == 0u ) {
					pid_t w = -1;
					do {
						w = ::wait4( pid, &waitStatus, 0, &ru );
					} while ( w < 0 && errno == EINTR );
					reaped = true;
					reapedAtNs = detail::monotonicNowNs();
					continue;
				}
				// Pipes already reached EOF; yield briefly to catch immediate zombie transition without
				// sleeping a full poll slice, then fall back to 1 ms timeout-responsive sleep.
				bool reapedQuick = false;
				for ( int spin = 0; spin < 16; ++spin ) {
					const pid_t w = ::wait4( pid, &waitStatus, WNOHANG, &ru );
					if ( w == pid || ( w < 0 && errno != EINTR ) ) {
						reaped = true;
						reapedAtNs = detail::monotonicNowNs();
						reapedQuick = true;
						break;
					}
					std::this_thread::yield();
				}
				if ( !reapedQuick )
					(void)::poll( nullptr, 0u, 1 );
			}

			if ( !reaped ) {
				const pid_t w = ::wait4( pid, &waitStatus, WNOHANG, &ru );
				if ( w == pid ) {
					reaped = true;
					reapedAtNs = detail::monotonicNowNs();
					if ( outOpen )
						drainPipe( guard.outR, res.stdoutText, outOpen );
					if ( errOpen )
						drainPipe( guard.errR, res.stderrText, errOpen );
				} else if ( w < 0 && errno != EINTR ) {
					reaped = true;
					reapedAtNs = detail::monotonicNowNs();
				}
			}
		}

		res.durationUs = ( detail::monotonicNowNs() - t0 ) / 1000ull;
		// On Darwin/macOS, rusage.ru_maxrss is reported directly in bytes.
		res.peakRssBytes = ru.ru_maxrss > 0 ? static_cast<uint64_t>( ru.ru_maxrss ) : 0u;
		if ( res.timedOut ) {
			res.exitCode = -1;
			return dagErr<ProcessResult>( DagStatus::ProcessTimeout, argvCopy[0],
										  "process timed out after " + std::to_string( timeoutMs ) + " ms",
										  -1 );
		}
		if ( WIFEXITED( waitStatus ) ) {
			res.exitCode = WEXITSTATUS( waitStatus );
		} else if ( WIFSIGNALED( waitStatus ) ) {
			res.exitCode = 128 + WTERMSIG( waitStatus );
		} else {
			res.exitCode = -1;
		}
		return dagOk<ProcessResult>( std::move( res ) );
	}
};

// ============================================================================
// Cryptographic Build Versioning & Immutable Named CAS Snapshots
// ============================================================================

class BuildVersionManager {
	static constexpr uint32_t kManifestMagic = 0x4D46524Fu; // "ORFM"
	static constexpr uint32_t kManifestVersion = 1u;

	std::filesystem::path repoRoot_{};
	std::filesystem::path versionsRoot_{};
	std::filesystem::path lockPath_{};
	const ContentAddressedStore* cas_ = nullptr;

	[[nodiscard]] static bool isValidTag( std::string_view tag ) noexcept {
		if ( tag.empty() || tag.size() > 128u )
			return false;
		if ( tag.find( ".." ) != std::string_view::npos )
			return false;
		for ( const unsigned char ch : tag ) {
			const bool ok = ( ch >= 'a' && ch <= 'z' ) || ( ch >= 'A' && ch <= 'Z' ) ||
							( ch >= '0' && ch <= '9' ) || ch == '.' || ch == '_' || ch == '-' || ch == '+';
			if ( !ok )
				return false;
		}
		return true;
	}

	[[nodiscard]] std::filesystem::path binPathForTag( std::string_view tag ) const {
		return versionsRoot_ / ( std::string( tag ) + ".manifest.bin" );
	}

	[[nodiscard]] std::filesystem::path jsonPathForTag( std::string_view tag ) const {
		return versionsRoot_ / ( std::string( tag ) + ".manifest.json" );
	}

	[[nodiscard]] static Digest256 computeManifestDigest( const BuildManifest& m ) {
		Sha256 h;
		h.updateString( "ORRA_BUILD_MANIFEST_V1" );
		h.updateString( m.tag );
		h.updateU32( m.version.major );
		h.updateU32( m.version.minor );
		h.updateU32( m.version.patch );
		h.updateString( m.version.prerelease );
		h.updateString( m.version.gitCommit );
		h.updateDigest( m.version.dirtyTreeMerkle );
		h.updateDigest( m.version.casRootDigest );
		h.updateU32( m.version.shaderAbiVersion );
		h.updateDigest( m.version.configSchemaDigest );
		h.updateString( m.version.hostPlatformId );
		h.updateU64( m.artifacts.size() );
		for ( const auto& a : m.artifacts ) {
			h.updateString( a.relPath );
			h.updateDigest( a.blobDigest );
			h.updateU64( a.sizeBytes );
			h.updateU32( a.modeBits );
			h.updateString( a.producingNodeId );
		}
		return h.finish();
	}

	[[nodiscard]] static std::string serializeManifestJson( const BuildManifest& m ) {
		std::ostringstream oss;
		oss << "{\n"
			<< "  \"schema_version\": 1,\n"
			<< "  \"tag\": ";
		detail::appendJsonEscaped( oss, m.tag );
		oss << ",\n  \"manifest_digest\": \"" << m.manifestDigest.toHex() << "\",\n"
			<< "  \"semver\": ";
		detail::appendJsonEscaped( oss, m.version.semverString() );
		oss << ",\n  \"git_commit\": ";
		detail::appendJsonEscaped( oss, m.version.gitCommit );
		oss << ",\n  \"dirty_tree_merkle\": \"" << m.version.dirtyTreeMerkle.toHex() << "\",\n"
			<< "  \"cas_root_digest\": \"" << m.version.casRootDigest.toHex() << "\",\n"
			<< "  \"shader_abi_version\": " << m.version.shaderAbiVersion << ",\n"
			<< "  \"config_schema_digest\": \"" << m.version.configSchemaDigest.toHex() << "\",\n"
			<< "  \"host_platform\": ";
		detail::appendJsonEscaped( oss, m.version.hostPlatformId );
		oss << ",\n  \"timestamp_utc\": " << m.version.timestampUtc << ",\n"
			<< "  \"total_bytes\": " << m.totalBytes << ",\n"
			<< "  \"artifacts\": [\n";
		for ( size_t i = 0u; i < m.artifacts.size(); ++i ) {
			const auto& a = m.artifacts[i];
			if ( i > 0u )
				oss << ",\n";
			oss << "    {\"rel_path\": ";
			detail::appendJsonEscaped( oss, a.relPath );
			oss << ", \"digest\": \"" << a.blobDigest.toHex() << "\", \"size_bytes\": " << a.sizeBytes
				<< ", \"mode\": " << a.modeBits << ", \"node\": ";
			detail::appendJsonEscaped( oss, a.producingNodeId );
			oss << "}";
		}
		oss << "\n  ]\n}\n";
		return oss.str();
	}

public:
	BuildVersionManager() = default;

	void configure( std::filesystem::path repoRoot, std::filesystem::path versionsRoot,
					const ContentAddressedStore* cas, std::filesystem::path lockPath = {} ) {
		repoRoot_ = std::move( repoRoot );
		versionsRoot_ = std::move( versionsRoot );
		cas_ = cas;
		lockPath_ = std::move( lockPath );
	}

	// Reads git HEAD SHA directly from .git (directory OR linked worktree .git file) with zero subprocess cost.
	[[nodiscard]] std::string readGitCommitShort() const {
		auto trimStr = []( std::string s ) {
			while ( !s.empty() &&
					( s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t' ) )
				s.pop_back();
			return s;
		};

		std::filesystem::path gitDir = repoRoot_ / ".git";
		std::filesystem::path commonDir = gitDir;
		std::error_code ec;
		if ( std::filesystem::is_regular_file( gitDir, ec ) ) {
			auto dotGitBytes = detail::readFileBytes( gitDir );
			if ( !dotGitBytes )
				return "nogit";
			std::string ptrLine = trimStr( std::string(
				reinterpret_cast<const char*>( dotGitBytes.value().data() ), dotGitBytes.value().size() ) );
			constexpr std::string_view kGitDirPrefix = "gitdir:";
			if ( !ptrLine.starts_with( kGitDirPrefix ) )
				return "nogit";
			std::string target = ptrLine.substr( kGitDirPrefix.size() );
			while ( !target.empty() && ( target.front() == ' ' || target.front() == '\t' ) )
				target.erase( target.begin() );
			std::filesystem::path resolved( target );
			gitDir = resolved.is_absolute() ? resolved : ( repoRoot_ / resolved ).lexically_normal();
			commonDir = gitDir;
			if ( auto cdBytes = detail::readFileBytes( gitDir / "commondir" ); cdBytes ) {
				std::string cdRel = trimStr( std::string(
					reinterpret_cast<const char*>( cdBytes.value().data() ), cdBytes.value().size() ) );
				if ( !cdRel.empty() ) {
					std::filesystem::path cdPath( cdRel );
					commonDir = cdPath.is_absolute() ? cdPath : ( gitDir / cdPath ).lexically_normal();
				}
			}
		}

		const std::filesystem::path headPath = gitDir / "HEAD";
		auto headBytes = detail::readFileBytes( headPath );
		if ( !headBytes )
			return "nogit";
		std::string line = trimStr( std::string( reinterpret_cast<const char*>( headBytes.value().data() ),
												 headBytes.value().size() ) );
		constexpr std::string_view kRefPrefix = "ref: ";
		if ( line.starts_with( kRefPrefix ) ) {
			const std::string refRel = line.substr( kRefPrefix.size() );
			auto readRef = [&]( const std::filesystem::path& base ) -> std::optional<std::string> {
				if ( auto refBytes = detail::readFileBytes( base / refRel ); refBytes ) {
					std::string sha = trimStr( std::string(
						reinterpret_cast<const char*>( refBytes.value().data() ), refBytes.value().size() ) );
					if ( !sha.empty() )
						return sha.substr( 0u, std::min<size_t>( 12u, sha.size() ) );
				}
				return std::nullopt;
			};
			if ( auto s = readRef( gitDir ); s.has_value() )
				return *s;
			if ( commonDir != gitDir ) {
				if ( auto s = readRef( commonDir ); s.has_value() )
					return *s;
			}
			const std::array<std::filesystem::path, 2> packedBases = { gitDir, commonDir };
			for ( const auto& base : packedBases ) {
				if ( auto packed = detail::readFileBytes( base / "packed-refs" ); packed ) {
					std::istringstream iss( std::string( reinterpret_cast<const char*>( packed.value().data() ),
														 packed.value().size() ) );
					std::string pline;
					while ( std::getline( iss, pline ) ) {
						pline = trimStr( pline );
						if ( pline.empty() || pline[0] == '#' || pline[0] == '^' )
							continue;
						const size_t sp = pline.find( ' ' );
						if ( sp != std::string::npos && pline.substr( sp + 1u ) == refRel )
							return pline.substr( 0u, std::min<size_t>( 12u, sp ) );
					}
				}
			}
			return "unknown";
		}
		return line.substr( 0u, std::min<size_t>( 12u, line.size() ) );
	}

	[[nodiscard]] BuildVersionSpec makeVersionSpec( uint32_t major, uint32_t minor, uint32_t patch,
													std::string prerelease, Digest256 dirtyTreeMerkle,
													Digest256 casRootDigest, uint32_t shaderAbiVersion,
													Digest256 configSchemaDigest ) const {
		BuildVersionSpec v{};
		v.major = major;
		v.minor = minor;
		v.patch = patch;
		v.prerelease = std::move( prerelease );
		v.gitCommit = readGitCommitShort();
		v.dirtyTreeMerkle = dirtyTreeMerkle;
		v.casRootDigest = casRootDigest;
		v.shaderAbiVersion = shaderAbiVersion;
		v.configSchemaDigest = configSchemaDigest;
		v.timestampUtc = detail::nowUtcSeconds();
		v.hostPlatformId = detail::hostPlatformFingerprint();
		return v;
	}

	[[nodiscard]] DagResult<BuildManifest> tagVersion( std::string_view tag, BuildVersionSpec versionSpec,
													   std::vector<ManifestArtifactEntry> artifacts,
													   bool allowOverwrite = false ) const {
		if ( !isValidTag( tag ) ) {
			return dagErr<BuildManifest>( DagStatus::InvalidArgument, std::string( tag ),
										  "invalid build version tag" );
		}

		for ( auto& a : artifacts ) {
			a.relPath = std::filesystem::path( a.relPath ).lexically_normal().generic_string();
			if ( !detail::isSafeRelativeArtifactPath( a.relPath ) ) {
				return dagErr<BuildManifest>( DagStatus::InvalidArgument, a.relPath,
											  "unsafe or non-relative artifact path in tag manifest" );
			}
		}

		auto toLowerAscii = []( std::string_view s ) {
			std::string out( s );
			for ( char& c : out ) {
				if ( c >= 'A' && c <= 'Z' )
					c = static_cast<char>( c - 'A' + 'a' );
			}
			return out;
		};
		std::sort( artifacts.begin(), artifacts.end(),
				   [&]( const ManifestArtifactEntry& a, const ManifestArtifactEntry& b ) {
					   const std::string la = toLowerAscii( a.relPath );
					   const std::string lb = toLowerAscii( b.relPath );
					   return la != lb ? ( la < lb ) : ( a.relPath < b.relPath );
				   } );
		std::unordered_set<std::string> lowerFiles;
		std::unordered_set<std::string> lowerDirs;
		lowerFiles.reserve( artifacts.size() * 2u + 8u );
		for ( const auto& a : artifacts ) {
			const std::string low = toLowerAscii( a.relPath );
			if ( !lowerFiles.insert( low ).second ) {
				return dagErr<BuildManifest>(
					DagStatus::InvalidArgument, a.relPath,
					"duplicate or case-colliding artifact relative path in build version tag" );
			}
			size_t slash = low.find( '/' );
			while ( slash != std::string::npos ) {
				lowerDirs.insert( low.substr( 0u, slash ) );
				slash = low.find( '/', slash + 1u );
			}
		}
		for ( const auto& f : lowerFiles ) {
			if ( lowerDirs.contains( f ) ) {
				return dagErr<BuildManifest>(
					DagStatus::InvalidArgument, f,
					"artifact path-prefix collision between file and directory in build version tag" );
			}
		}

		// Coordinate tag publication with CAS publishes & GC under the lightweight CAS store lock
		// (inner to TwoPhaseJobLock so gc holding jobLock cannot race or deadlock with tag --artifact).
		const std::filesystem::path effectiveLockPath =
			!lockPath_.empty() ? lockPath_
							   : ( cas_ != nullptr ? cas_->storeLockPath() : std::filesystem::path{} );

		// Phase 1: Pre-verify ALL unique artifact blobs in parallel across allCoreTeam() under a SHARED
		// lock BEFORE acquiring the exclusive lock so concurrent builds/restores are never stalled!
		if ( cas_ != nullptr && !artifacts.empty() ) {
			auto sharedLock = detail::ScopedFileLock::acquireShared( effectiveLockPath );
			if ( !sharedLock )
				return dagErr<BuildManifest>( std::move( sharedLock ).error() );

			struct UniqueVerifyItem {
				Digest256 digest{};
				size_t firstArtIdx = 0u;
			};
			std::vector<UniqueVerifyItem> toVerify;
			toVerify.reserve( artifacts.size() );
			engine::core::FlatHashSet<Digest256, Digest256Hash> seenDigests;
			seenDigests.reserve( artifacts.size() * 2u + 8u );
			for ( size_t i = 0u; i < artifacts.size(); ++i ) {
				if ( seenDigests.insert( artifacts[i].blobDigest ) )
					toVerify.push_back( { artifacts[i].blobDigest, i } );
			}

			std::vector<std::string> verifyErrs( toVerify.size() );
			std::atomic<uint8_t> anyVerifyErr{ 0u };
			if ( toVerify.size() == 1u ) {
				if ( auto vSt = cas_->verifyBlob( toVerify[0].digest ); !vSt ) {
					verifyErrs[0] = vSt.error().message;
					anyVerifyErr.store( 1u, std::memory_order_relaxed );
				}
			} else {
				engine::core::allCoreTeam().parallelForDeterministic( toVerify.size(), [&]( size_t k ) {
					if ( anyVerifyErr.load( std::memory_order_relaxed ) != 0u )
						return;
					if ( auto vSt = cas_->verifyBlob( toVerify[k].digest ); !vSt ) {
						verifyErrs[k] = vSt.error().message;
						anyVerifyErr.store( 1u, std::memory_order_relaxed );
					}
				} );
			}
			if ( anyVerifyErr.load( std::memory_order_acquire ) != 0u ) {
				for ( size_t k = 0u; k < toVerify.size(); ++k ) {
					if ( !verifyErrs[k].empty() ) {
						return dagErr<BuildManifest>(
							DagStatus::CasCorrupt, artifacts[toVerify[k].firstArtIdx].relPath,
							"artifact blob missing or corrupt in CAS during version tag: " + verifyErrs[k] );
					}
				}
			}
		}

		// Phase 2: Acquire exclusive lock ONLY for brief O(1) stat re-check + atomic manifest publish.
		auto tagLock = detail::ScopedFileLock::acquireExclusive( effectiveLockPath );
		if ( !tagLock )
			return dagErr<BuildManifest>( std::move( tagLock ).error() );

		const std::filesystem::path binPath = binPathForTag( tag );

		uint64_t totalBytes = 0u;
		Sha256 casRootHasher;
		casRootHasher.updateString( "ORRA_CAS_ROOT_V1" );
		for ( const auto& a : artifacts ) {
			totalBytes += a.sizeBytes;
			casRootHasher.updateString( a.relPath );
			casRootHasher.updateDigest( a.blobDigest );
			casRootHasher.updateU32( a.modeBits );
			if ( cas_ != nullptr ) {
				const std::filesystem::path bp = cas_->pathForBlob( a.blobDigest );
				struct stat bst{};
				const bool fastOk = ( ::stat( bp.c_str(), &bst ) == 0 && S_ISREG( bst.st_mode ) &&
									  bst.st_size >= 0 &&
									  static_cast<uint64_t>( bst.st_size ) == a.sizeBytes &&
									  ( bst.st_mode & 0222u ) == 0u );
				if ( !fastOk ) {
					if ( auto vSt = cas_->verifyBlob( a.blobDigest ); !vSt ) {
						return dagErr<BuildManifest>(
							DagStatus::CasCorrupt, a.relPath,
							"artifact blob missing or corrupt in CAS during version tag: " +
								vSt.error().message );
					}
				}
			}
		}
		if ( versionSpec.casRootDigest.isZero() )
			versionSpec.casRootDigest = casRootHasher.finish();

		BuildManifest m{};
		m.tag = std::string( tag );
		m.version = std::move( versionSpec );
		m.artifacts = std::move( artifacts );
		m.totalBytes = totalBytes;
		m.manifestDigest = computeManifestDigest( m );

		detail::BinaryWriter w;
		w.writeString( m.tag );
		w.writeU32( m.version.major );
		w.writeU32( m.version.minor );
		w.writeU32( m.version.patch );
		w.writeString( m.version.prerelease );
		w.writeString( m.version.gitCommit );
		w.writeDigest( m.version.dirtyTreeMerkle );
		w.writeDigest( m.version.casRootDigest );
		w.writeU32( m.version.shaderAbiVersion );
		w.writeDigest( m.version.configSchemaDigest );
		w.writeU64( m.version.timestampUtc );
		w.writeString( m.version.hostPlatformId );
		w.writeDigest( m.manifestDigest );
		w.writeU64( m.totalBytes );
		w.writeU32( static_cast<uint32_t>( m.artifacts.size() ) );
		for ( const auto& a : m.artifacts ) {
			w.writeString( a.relPath );
			w.writeDigest( a.blobDigest );
			w.writeU64( a.sizeBytes );
			w.writeU32( a.modeBits );
			w.writeString( a.producingNodeId );
		}

		const auto wrapped = detail::wrapEnvelope( kManifestMagic, kManifestVersion, w.bytes() );
		if ( allowOverwrite ) {
			if ( auto st = detail::atomicWriteBytes( binPath, wrapped, 0644u, true ); !st )
				return dagErr<BuildManifest>( std::move( st ).error() );
		} else {
			if ( auto st = detail::atomicCreateBytesExclusive( binPath, wrapped, 0444u, true ); !st ) {
				if ( st.error().status == DagStatus::VersionAlreadyExists ) {
					return dagErr<BuildManifest>( DagStatus::VersionAlreadyExists, std::string( tag ),
												  "immutable build version tag already exists" );
				}
				return dagErr<BuildManifest>( std::move( st ).error() );
			}
		}
		if ( auto st =
				 detail::atomicWriteText( jsonPathForTag( tag ), serializeManifestJson( m ), 0644u, true );
			 !st ) {
			if ( !allowOverwrite ) {
				(void)::chmod( binPath.c_str(), 0644 );
				(void)::unlink( binPath.c_str() );
				detail::fsyncParentDir( binPath, true );
			}
			return dagErr<BuildManifest>( std::move( st ).error() );
		}

		return dagOk<BuildManifest>( std::move( m ) );
	}

	[[nodiscard]] DagResult<BuildManifest> resolveVersion( std::string_view tag ) const {
		if ( !isValidTag( tag ) ) {
			return dagErr<BuildManifest>( DagStatus::InvalidArgument, std::string( tag ),
										  "invalid version tag" );
		}
		const std::filesystem::path binPath = binPathForTag( tag );
		std::error_code ec;
		if ( !std::filesystem::exists( binPath, ec ) ) {
			return dagErr<BuildManifest>( DagStatus::VersionNotFound, std::string( tag ),
										  "version manifest not found" );
		}
		auto raw = detail::readFileBytes( binPath );
		if ( !raw )
			return dagErr<BuildManifest>( std::move( raw ).error() );
		auto payloadRes =
			detail::unwrapEnvelope( raw.value(), kManifestMagic, kManifestVersion, binPath.string() );
		if ( !payloadRes )
			return dagErr<BuildManifest>( std::move( payloadRes ).error() );

		const auto payload = payloadRes.value();
		detail::BinaryReader r( payload.data(), payload.size() );
		BuildManifest m{};
		uint32_t artCount = 0u;
		if ( !r.readString( m.tag ) || !r.readU32( m.version.major ) || !r.readU32( m.version.minor ) ||
			 !r.readU32( m.version.patch ) || !r.readString( m.version.prerelease ) ||
			 !r.readString( m.version.gitCommit ) || !r.readDigest( m.version.dirtyTreeMerkle ) ||
			 !r.readDigest( m.version.casRootDigest ) || !r.readU32( m.version.shaderAbiVersion ) ||
			 !r.readDigest( m.version.configSchemaDigest ) || !r.readU64( m.version.timestampUtc ) ||
			 !r.readString( m.version.hostPlatformId ) || !r.readDigest( m.manifestDigest ) ||
			 !r.readU64( m.totalBytes ) || !r.readU32( artCount ) || artCount > 1048576u ) {
			return dagErr<BuildManifest>( DagStatus::CasCorrupt, binPath.string(),
										  "corrupt build manifest payload" );
		}
		m.artifacts.resize( artCount );
		for ( uint32_t i = 0u; i < artCount; ++i ) {
			auto& a = m.artifacts[i];
			if ( !r.readString( a.relPath ) || !r.readDigest( a.blobDigest ) || !r.readU64( a.sizeBytes ) ||
				 !r.readU32( a.modeBits ) || !r.readString( a.producingNodeId ) ) {
				return dagErr<BuildManifest>( DagStatus::CasCorrupt, binPath.string(),
											  "corrupt manifest artifact entry" );
			}
		}
		if ( m.tag != tag ) {
			return dagErr<BuildManifest>( DagStatus::CasCorrupt, binPath.string(),
										  "manifest tag '" + m.tag + "' does not match requested tag '" +
											  std::string( tag ) + "'" );
		}
		const Digest256 recomputed = computeManifestDigest( m );
		if ( recomputed != m.manifestDigest ) {
			return dagErr<BuildManifest>( DagStatus::CasCorrupt, binPath.string(),
										  "manifest cryptographic digest mismatch" );
		}
		return dagOk<BuildManifest>( std::move( m ) );
	}

	[[nodiscard]] std::vector<std::string> listVersions() const {
		std::vector<std::string> tags;
		std::error_code ec;
		if ( !std::filesystem::is_directory( versionsRoot_, ec ) )
			return tags;
		constexpr std::string_view kSuffix = ".manifest.bin";
		for ( const auto& entry : std::filesystem::directory_iterator( versionsRoot_, ec ) ) {
			if ( !entry.is_regular_file( ec ) || ec )
				continue;
			const std::string name = entry.path().filename().string();
			if ( name.size() > kSuffix.size() && name.ends_with( kSuffix ) )
				tags.push_back( name.substr( 0u, name.size() - kSuffix.size() ) );
		}
		std::sort( tags.begin(), tags.end() );
		return tags;
	}

	// Fail-closed pin collection: abort immediately if ANY pinned manifest is unreadable or corrupt.
	[[nodiscard]] DagResult<std::vector<Digest256>> collectPinnedDigests() const {
		std::vector<Digest256> pinned;
		std::error_code ec;
		const bool rootExists = std::filesystem::exists( versionsRoot_, ec );
		if ( ec ) {
			return dagErr<std::vector<Digest256>>( DagStatus::IoError, versionsRoot_.string(),
												   "failed to stat versions root: " + ec.message() );
		}
		if ( !rootExists )
			return dagOk<std::vector<Digest256>>( std::move( pinned ) );
		if ( !std::filesystem::is_directory( versionsRoot_, ec ) || ec ) {
			return dagErr<std::vector<Digest256>>( DagStatus::IoError, versionsRoot_.string(),
												   "versions root is unreadable or not a directory" );
		}
		constexpr std::string_view kSuffix = ".manifest.bin";
		std::vector<std::string> tags;
		for ( std::filesystem::directory_iterator it( versionsRoot_, ec );
			  !ec && it != std::filesystem::directory_iterator(); it.increment( ec ) ) {
			if ( !it->is_regular_file( ec ) || ec )
				continue;
			const std::string name = it->path().filename().string();
			if ( name.size() > kSuffix.size() && name.ends_with( kSuffix ) )
				tags.push_back( name.substr( 0u, name.size() - kSuffix.size() ) );
		}
		if ( ec ) {
			return dagErr<std::vector<Digest256>>( DagStatus::IoError, versionsRoot_.string(),
												   "failed to enumerate pinned version manifests: " +
													   ec.message() );
		}
		std::sort( tags.begin(), tags.end() );
		for ( const auto& tag : tags ) {
			auto m = resolveVersion( tag );
			if ( !m )
				return dagErr<std::vector<Digest256>>( std::move( m ).error() );
			for ( const auto& a : m.value().artifacts )
				pinned.push_back( a.blobDigest );
		}
		return dagOk<std::vector<Digest256>>( std::move( pinned ) );
	}

	[[nodiscard]] DagResult<ManifestDiff> diffManifests( std::string_view tagA, std::string_view tagB ) const {
		auto mA = resolveVersion( tagA );
		if ( !mA )
			return dagErr<ManifestDiff>( std::move( mA ).error() );
		auto mB = resolveVersion( tagB );
		if ( !mB )
			return dagErr<ManifestDiff>( std::move( mB ).error() );

		ManifestDiff diff{};
		diff.tagA = std::string( tagA );
		diff.tagB = std::string( tagB );

		std::unordered_map<std::string, const ManifestArtifactEntry*> mapA;
		for ( const auto& a : mA.value().artifacts )
			mapA.emplace( a.relPath, &a );
		std::unordered_map<std::string, const ManifestArtifactEntry*> mapB;
		for ( const auto& b : mB.value().artifacts )
			mapB.emplace( b.relPath, &b );

		for ( const auto& a : mA.value().artifacts ) {
			auto it = mapB.find( a.relPath );
			if ( it == mapB.end() ) {
				diff.removed.push_back( a.relPath );
				diff.deltaBytes -= static_cast<int64_t>( a.sizeBytes );
			} else if ( it->second->blobDigest != a.blobDigest || it->second->modeBits != a.modeBits ) {
				diff.changed.push_back( a.relPath );
				diff.deltaBytes +=
					static_cast<int64_t>( it->second->sizeBytes ) - static_cast<int64_t>( a.sizeBytes );
			} else {
				diff.unchanged.push_back( a.relPath );
			}
		}
		for ( const auto& b : mB.value().artifacts ) {
			if ( !mapA.contains( b.relPath ) ) {
				diff.added.push_back( b.relPath );
				diff.deltaBytes += static_cast<int64_t>( b.sizeBytes );
			}
		}
		std::sort( diff.added.begin(), diff.added.end() );
		std::sort( diff.removed.begin(), diff.removed.end() );
		std::sort( diff.changed.begin(), diff.changed.end() );
		std::sort( diff.unchanged.begin(), diff.unchanged.end() );
		return dagOk<ManifestDiff>( std::move( diff ) );
	}

	// Restores an entire immutable historical build tag atomically via sibling staging + rollback so
	// failures never leave partial half-written output, while blocking symlink traversal & prefix collisions.
	[[nodiscard]] DagResult<uint32_t> materializeVersion( std::string_view tag,
														  const std::filesystem::path& dstDir,
														  uint32_t* outCloneCount = nullptr ) const {
		if ( cas_ == nullptr ) {
			return dagErr<uint32_t>( DagStatus::InvalidArgument, "materializeVersion", "CAS handle is null" );
		}
		if ( dstDir.empty() ) {
			return dagErr<uint32_t>( DagStatus::InvalidArgument, "materializeVersion",
									 "destination directory must not be empty" );
		}
		auto casLock = cas_->acquireSharedLock();
		if ( !casLock )
			return dagErr<uint32_t>( std::move( casLock ).error() );

		auto mRes = resolveVersion( tag );
		if ( !mRes )
			return dagErr<uint32_t>( std::move( mRes ).error() );
		const auto& manifest = mRes.value();

		// Pre-validate all manifest artifact paths (safety, duplicates, case collisions, prefix collisions).
		auto toLowerAscii = []( std::string_view s ) {
			std::string out( s );
			for ( char& c : out ) {
				if ( c >= 'A' && c <= 'Z' )
					c = static_cast<char>( c - 'A' + 'a' );
			}
			return out;
		};
		auto splitRelParts = []( const std::string& rel ) {
			std::vector<std::string> parts;
			size_t pos = 0u;
			while ( pos <= rel.size() ) {
				const size_t sep = rel.find( '/', pos );
				parts.push_back( sep == std::string::npos ? rel.substr( pos ) : rel.substr( pos, sep - pos ) );
				if ( sep == std::string::npos )
					break;
				pos = sep + 1u;
			}
			return parts;
		};

		std::unordered_set<std::string> lowerFiles;
		std::unordered_set<std::string> lowerDirs;
		lowerFiles.reserve( manifest.artifacts.size() * 2u + 8u );
		std::vector<std::vector<std::string>> allParts;
		allParts.reserve( manifest.artifacts.size() );
		for ( const auto& a : manifest.artifacts ) {
			if ( !detail::isSafeRelativeArtifactPath( a.relPath ) ) {
				return dagErr<uint32_t>( DagStatus::CasCorrupt, a.relPath,
										 "unsafe artifact relative path in manifest" );
			}
			const std::string low = toLowerAscii( a.relPath );
			if ( !lowerFiles.insert( low ).second ) {
				return dagErr<uint32_t>( DagStatus::CasCorrupt, a.relPath,
										 "duplicate or case-colliding artifact relative path in manifest" );
			}
			size_t slash = low.find( '/' );
			while ( slash != std::string::npos ) {
				lowerDirs.insert( low.substr( 0u, slash ) );
				slash = low.find( '/', slash + 1u );
			}
			allParts.push_back( splitRelParts( a.relPath ) );
		}
		for ( const auto& f : lowerFiles ) {
			if ( lowerDirs.contains( f ) ) {
				return dagErr<uint32_t>(
					DagStatus::CasCorrupt, f,
					"artifact path-prefix collision between file and directory in manifest" );
			}
		}

		std::error_code cwdEc;
		std::filesystem::path absDst =
			dstDir.is_absolute() ? dstDir.lexically_normal()
								 : ( std::filesystem::current_path( cwdEc ) / dstDir ).lexically_normal();
		if ( cwdEc ) {
			return dagErr<uint32_t>( DagStatus::IoError, dstDir.string(),
									 "failed to resolve current directory: " + cwdEc.message() );
		}
		while ( absDst.has_relative_path() && absDst.filename().empty() )
			absDst = absDst.parent_path();

		struct FdCloser {
			int fd = -1;
			~FdCloser() noexcept { closeNow(); }
			void closeNow() noexcept {
				if ( fd >= 0 ) {
					::close( fd );
					fd = -1;
				}
			}
		};

		struct DirCleanup {
			std::filesystem::path dir{};
			bool active = true;
			~DirCleanup() noexcept {
				if ( active && !dir.empty() ) {
					std::error_code remEc;
					std::filesystem::remove_all( dir, remEc );
				}
			}
		};

		struct stat dstLst{};
		const bool dstExisted = ( ::lstat( absDst.c_str(), &dstLst ) == 0 );
		if ( !dstExisted && errno != ENOENT ) {
			return dagErr<uint32_t>( DagStatus::IoError, absDst.string(),
									 std::string( "lstat destination failed: " ) + std::strerror( errno ) );
		}

		FdCloser dstRootGuard{};
		if ( dstExisted ) {
			if ( S_ISLNK( dstLst.st_mode ) || !S_ISDIR( dstLst.st_mode ) ) {
				return dagErr<uint32_t>( DagStatus::InvalidArgument, dstDir.string(),
										 "checkout destination must be a real directory (not a symlink)" );
			}
			dstRootGuard.fd = ::open( absDst.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC );
			if ( dstRootGuard.fd < 0 ) {
				return dagErr<uint32_t>( DagStatus::InvalidArgument, dstDir.string(),
										 std::string( "failed to anchor checkout root safely: " ) +
											 std::strerror( errno ) );
			}

			// Pre-flight symlink & leaf-collision audit before touching disk.
			for ( size_t ai = 0u; ai < manifest.artifacts.size(); ++ai ) {
				const auto& parts = allParts[ai];
				int curFd = dstRootGuard.fd;
				bool allParentsExist = true;
				for ( size_t ci = 0u; ci + 1u < parts.size(); ++ci ) {
					const int nextFd =
						::openat( curFd, parts[ci].c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC );
					if ( curFd != dstRootGuard.fd )
						::close( curFd );
					if ( nextFd < 0 ) {
						if ( errno == ENOENT ) {
							allParentsExist = false;
							curFd = -1;
							break;
						}
						return dagErr<uint32_t>(
							DagStatus::InvalidArgument, manifest.artifacts[ai].relPath,
							std::string( "unsafe/symlink intermediate directory during checkout: " ) +
								std::strerror( errno ) );
					}
					curFd = nextFd;
				}
				if ( allParentsExist && curFd >= 0 ) {
					struct stat leafSt{};
					if ( ::fstatat( curFd, parts.back().c_str(), &leafSt, AT_SYMLINK_NOFOLLOW ) == 0 ) {
						if ( S_ISLNK( leafSt.st_mode ) || S_ISDIR( leafSt.st_mode ) ) {
							if ( curFd != dstRootGuard.fd )
								::close( curFd );
							return dagErr<uint32_t>(
								DagStatus::InvalidArgument, manifest.artifacts[ai].relPath,
								"refusing to overwrite symlink or directory during checkout" );
						}
					}
					if ( curFd != dstRootGuard.fd )
						::close( curFd );
				}
			}
		}

		// Stage ALL verified artifacts into a sibling temporary directory on the same APFS volume first.
		const std::filesystem::path stageParent =
			absDst.has_parent_path() ? absDst.parent_path() : std::filesystem::path( "." );
		const std::string stageTmpl = ( stageParent / ".orra_checkout_stage_XXXXXX" ).string();
		std::vector<char> stageBuf( stageTmpl.begin(), stageTmpl.end() );
		stageBuf.push_back( '\0' );
		if ( ::mkdtemp( stageBuf.data() ) == nullptr ) {
			const int firstErr = errno;
			if ( !dstExisted && firstErr == ENOENT && absDst.has_parent_path() ) {
				std::error_code ec;
				std::filesystem::create_directories( stageParent, ec );
				if ( ec ) {
					return dagErr<uint32_t>( DagStatus::IoError, stageParent.string(),
											 "failed to create checkout parent directory: " + ec.message() );
				}
				stageBuf.assign( stageTmpl.begin(), stageTmpl.end() );
				stageBuf.push_back( '\0' );
				if ( ::mkdtemp( stageBuf.data() ) == nullptr ) {
					return dagErr<uint32_t>( DagStatus::IoError, stageParent.string(),
											 std::string( "mkdtemp checkout staging dir failed: " ) +
												 std::strerror( errno ) );
				}
			} else {
				return dagErr<uint32_t>( DagStatus::IoError, stageParent.string(),
										 std::string( "mkdtemp checkout staging dir failed: " ) +
											 std::strerror( firstErr ) );
			}
		}
		const std::filesystem::path stageDir( stageBuf.data() );
		DirCleanup stageGuard{ stageDir, true };

		FdCloser stageRootGuard{ ::open( stageDir.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC ) };
		if ( stageRootGuard.fd < 0 ) {
			return dagErr<uint32_t>( DagStatus::IoError, stageDir.string(),
									 std::string( "failed to open staging dir: " ) + std::strerror( errno ) );
		}

		// Pre-create all unique intermediate directories inside stageDir once (zero mkdirat contention).
		{
			std::vector<std::vector<std::string>> uniqueParentPaths;
			std::unordered_set<std::string> seenParents;
			for ( size_t ai = 0u; ai < allParts.size(); ++ai ) {
				const auto& parts = allParts[ai];
				if ( parts.size() <= 1u )
					continue;
				std::string joined;
				for ( size_t ci = 0u; ci + 1u < parts.size(); ++ci ) {
					if ( ci > 0u )
						joined.push_back( '/' );
					joined.append( parts[ci] );
				}
				if ( seenParents.insert( joined ).second ) {
					uniqueParentPaths.emplace_back( parts.begin(), parts.end() - 1 );
				}
			}
			for ( const auto& parentParts : uniqueParentPaths ) {
				int curFd = stageRootGuard.fd;
				for ( const std::string& comp : parentParts ) {
					int nextFd = ::openat( curFd, comp.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC );
					if ( nextFd < 0 && errno == ENOENT ) {
						if ( ::mkdirat( curFd, comp.c_str(), 0755 ) != 0 && errno != EEXIST ) {
							const int savedErr = errno;
							if ( curFd != stageRootGuard.fd )
								::close( curFd );
							return dagErr<uint32_t>( DagStatus::IoError, comp,
													 std::string( "mkdirat failed in staging: " ) +
														 std::strerror( savedErr ) );
						}
						nextFd = ::openat( curFd, comp.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC );
					}
					if ( curFd != stageRootGuard.fd )
						::close( curFd );
					if ( nextFd < 0 ) {
						return dagErr<uint32_t>( DagStatus::IoError, comp,
												 std::string( "openat failed in staging: " ) +
													 std::strerror( errno ) );
					}
					curFd = nextFd;
				}
				if ( curFd != stageRootGuard.fd )
					::close( curFd );
			}
		}

		// Restore all artifacts into stageDir in parallel across allCoreTeam() using O(1) clonefile(2)
		// under the outer shared CAS lock (callerHoldsCasLock = true).
		const size_t nArts = manifest.artifacts.size();
		std::vector<uint8_t> workerCloned( nArts, 0u );
		std::vector<std::optional<DagError>> workerErrs( nArts );
		std::atomic<uint8_t> anyRestoreErr{ 0u };

		auto restoreOneArtifact = [&]( size_t ai ) {
			if ( anyRestoreErr.load( std::memory_order_relaxed ) != 0u )
				return;
			const auto& a = manifest.artifacts[ai];
			const auto& parts = allParts[ai];
			int curFd = stageRootGuard.fd;
			for ( size_t ci = 0u; ci + 1u < parts.size(); ++ci ) {
				const int nextFd =
					::openat( curFd, parts[ci].c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC );
				if ( curFd != stageRootGuard.fd )
					::close( curFd );
				if ( nextFd < 0 ) {
					workerErrs[ai] =
						DagError{ DagStatus::IoError, a.relPath,
								  std::string( "openat failed in staging: " ) + std::strerror( errno ), 0 };
					anyRestoreErr.store( 1u, std::memory_order_relaxed );
					return;
				}
				curFd = nextFd;
			}
			bool usedClone = false;
			auto st = cas_->restoreToDirFd( a.blobDigest, curFd, parts.back(), a.modeBits, &usedClone, true,
											a.sizeBytes, false, true );
			if ( curFd != stageRootGuard.fd )
				::close( curFd );
			if ( !st ) {
				workerErrs[ai] = std::move( st ).error();
				anyRestoreErr.store( 1u, std::memory_order_relaxed );
				return;
			}
			workerCloned[ai] = usedClone ? 1u : 0u;
		};

		if ( nArts <= 2u ) {
			for ( size_t ai = 0u; ai < nArts; ++ai )
				restoreOneArtifact( ai );
		} else {
			engine::core::allCoreTeam().parallelForDeterministic( nArts, restoreOneArtifact );
		}

		if ( anyRestoreErr.load( std::memory_order_acquire ) != 0u ) {
			for ( size_t ai = 0u; ai < nArts; ++ai ) {
				if ( workerErrs[ai].has_value() )
					return dagErr<uint32_t>( std::move( *workerErrs[ai] ) );
			}
		}

		uint32_t clones = 0u;
		for ( const uint8_t c : workerCloned )
			clones += c;

		if ( !dstExisted ) {
			stageRootGuard.closeNow();
			if ( ::rename( stageDir.c_str(), absDst.c_str() ) != 0 ) {
				return dagErr<uint32_t>( DagStatus::IoError, absDst.string(),
										 std::string( "atomic checkout rename failed: " ) +
											 std::strerror( errno ) );
			}
			stageGuard.active = false;
			if ( outCloneCount != nullptr )
				*outCloneCount = clones;
			return dagOk<uint32_t>( static_cast<uint32_t>( manifest.artifacts.size() ) );
		}

		// Commit staged artifacts into pre-existing dstDir with full backup & rollback on any error.
		DirCleanup backupGuard{};
		FdCloser backupRootGuard{};
		auto ensureBackupDir = [&]() -> DagResult<engine::fx::Unit> {
			if ( backupRootGuard.fd >= 0 )
				return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
			std::string bakTmpl = ( stageParent / ".orra_checkout_backup_XXXXXX" ).string();
			std::vector<char> bakBuf( bakTmpl.begin(), bakTmpl.end() );
			bakBuf.push_back( '\0' );
			if ( ::mkdtemp( bakBuf.data() ) == nullptr ) {
				return dagErr<engine::fx::Unit>( DagStatus::IoError, stageParent.string(),
												 std::string( "mkdtemp checkout backup dir failed: " ) +
													 std::strerror( errno ) );
			}
			backupGuard.dir = std::filesystem::path( bakBuf.data() );
			backupGuard.active = true;
			backupRootGuard.fd =
				::open( backupGuard.dir.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC );
			if ( backupRootGuard.fd < 0 ) {
				return dagErr<engine::fx::Unit>( DagStatus::IoError, backupGuard.dir.string(),
												 std::string( "open checkout backup dir failed: " ) +
													 std::strerror( errno ) );
			}
			return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
		};

		struct CommittedArtifact {
			std::string relPath{};
			std::string backupName{};
			bool hadPrev = false;
		};
		std::vector<CommittedArtifact> committed;
		committed.reserve( manifest.artifacts.size() );
		std::vector<std::string> createdRelDirs;
		std::unordered_set<std::string> createdRelDirSet;

		auto rollbackCommitted = [&]() noexcept {
			for ( size_t k = committed.size(); k > 0u; --k ) {
				const auto& item = committed[k - 1u];
				const std::filesystem::path targetPath = absDst / item.relPath;
				if ( item.hadPrev && !backupGuard.dir.empty() ) {
					(void)::rename( ( backupGuard.dir / item.backupName ).c_str(), targetPath.c_str() );
				} else {
					(void)::unlink( targetPath.c_str() );
				}
			}
			for ( size_t k = createdRelDirs.size(); k > 0u; --k ) {
				(void)::rmdir( ( absDst / createdRelDirs[k - 1u] ).c_str() );
			}
		};

		for ( size_t ai = 0u; ai < manifest.artifacts.size(); ++ai ) {
			const auto& a = manifest.artifacts[ai];
			const auto& parts = allParts[ai];

			int curDstFd = dstRootGuard.fd;
			std::string relDirAccum;
			for ( size_t ci = 0u; ci + 1u < parts.size(); ++ci ) {
				const std::string& comp = parts[ci];
				if ( !relDirAccum.empty() )
					relDirAccum.push_back( '/' );
				relDirAccum.append( comp );
				int nextFd =
					::openat( curDstFd, comp.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC );
				if ( nextFd < 0 && errno == ENOENT ) {
					if ( ::mkdirat( curDstFd, comp.c_str(), 0755 ) == 0 ) {
						if ( createdRelDirSet.insert( relDirAccum ).second )
							createdRelDirs.push_back( relDirAccum );
					} else if ( errno != EEXIST ) {
						const int savedErr = errno;
						if ( curDstFd != dstRootGuard.fd )
							::close( curDstFd );
						rollbackCommitted();
						return dagErr<uint32_t>( DagStatus::IoError, a.relPath,
												 std::string( "mkdirat failed during commit: " ) +
													 std::strerror( savedErr ) );
					}
					nextFd =
						::openat( curDstFd, comp.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC );
				}
				if ( curDstFd != dstRootGuard.fd )
					::close( curDstFd );
				if ( nextFd < 0 ) {
					const int savedErr = errno;
					rollbackCommitted();
					return dagErr<uint32_t>(
						DagStatus::InvalidArgument, a.relPath,
						std::string( "unsafe/symlink intermediate directory during checkout: " ) +
							std::strerror( savedErr ) );
				}
				curDstFd = nextFd;
			}

			int curStageFd = stageRootGuard.fd;
			for ( size_t ci = 0u; ci + 1u < parts.size(); ++ci ) {
				const int nextFd =
					::openat( curStageFd, parts[ci].c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC );
				if ( curStageFd != stageRootGuard.fd )
					::close( curStageFd );
				if ( nextFd < 0 ) {
					const int savedErr = errno;
					if ( curDstFd != dstRootGuard.fd )
						::close( curDstFd );
					rollbackCommitted();
					return dagErr<uint32_t>( DagStatus::IoError, a.relPath,
											 std::string( "openat staging parent failed: " ) +
												 std::strerror( savedErr ) );
				}
				curStageFd = nextFd;
			}

			const std::string& leaf = parts.back();
			bool hadPrev = false;
			std::string bakName;
			struct stat existLeaf{};
			if ( ::fstatat( curDstFd, leaf.c_str(), &existLeaf, AT_SYMLINK_NOFOLLOW ) == 0 ) {
				if ( S_ISLNK( existLeaf.st_mode ) || S_ISDIR( existLeaf.st_mode ) ) {
					if ( curStageFd != stageRootGuard.fd )
						::close( curStageFd );
					if ( curDstFd != dstRootGuard.fd )
						::close( curDstFd );
					rollbackCommitted();
					return dagErr<uint32_t>( DagStatus::InvalidArgument, a.relPath,
											 "refusing to overwrite symlink or directory during checkout" );
				}
				if ( auto bakRes = ensureBackupDir(); !bakRes ) {
					if ( curStageFd != stageRootGuard.fd )
						::close( curStageFd );
					if ( curDstFd != dstRootGuard.fd )
						::close( curDstFd );
					rollbackCommitted();
					return dagErr<uint32_t>( std::move( bakRes ).error() );
				}
				bakName = "bak_" + std::to_string( ai );
				if ( ::renameat( curDstFd, leaf.c_str(), backupRootGuard.fd, bakName.c_str() ) != 0 ) {
					const int savedErr = errno;
					if ( curStageFd != stageRootGuard.fd )
						::close( curStageFd );
					if ( curDstFd != dstRootGuard.fd )
						::close( curDstFd );
					rollbackCommitted();
					return dagErr<uint32_t>( DagStatus::IoError, a.relPath,
											 std::string( "backup renameat failed: " ) +
												 std::strerror( savedErr ) );
				}
				hadPrev = true;
			}

			if ( ::renameat( curStageFd, leaf.c_str(), curDstFd, leaf.c_str() ) != 0 ) {
				const int savedErr = errno;
				if ( hadPrev )
					(void)::renameat( backupRootGuard.fd, bakName.c_str(), curDstFd, leaf.c_str() );
				if ( curStageFd != stageRootGuard.fd )
					::close( curStageFd );
				if ( curDstFd != dstRootGuard.fd )
					::close( curDstFd );
				rollbackCommitted();
				return dagErr<uint32_t>( DagStatus::IoError, a.relPath,
										 std::string( "commit renameat failed: " ) +
											 std::strerror( savedErr ) );
			}

			if ( curStageFd != stageRootGuard.fd )
				::close( curStageFd );
			if ( curDstFd != dstRootGuard.fd )
				::close( curDstFd );
			committed.push_back( CommittedArtifact{ a.relPath, std::move( bakName ), hadPrev } );
		}

		if ( outCloneCount != nullptr )
			*outCloneCount = clones;
		return dagOk<uint32_t>( static_cast<uint32_t>( manifest.artifacts.size() ) );
	}

	// Emits deterministic OrraBuildInfo.h with early-cutoff guard (skips write if content identical).
	[[nodiscard]] static DagResult<bool> emitBuildInfoHeader( const BuildManifest& m,
															  const std::filesystem::path& headerPath ) {
		std::ostringstream oss;
		oss << "#pragma once\n"
			<< "#include <cstdint>\n"
			<< "#include <string_view>\n\n"
			<< "namespace engine::build::info {\n\n"
			<< "inline constexpr std::string_view kBuildTag = \"" << m.tag << "\";\n"
			<< "inline constexpr std::string_view kBuildSemver = \"" << m.version.semverString() << "\";\n"
			<< "inline constexpr std::string_view kGitCommit = \"" << m.version.gitCommit << "\";\n"
			<< "inline constexpr std::string_view kTreeMerkle = \"" << m.version.dirtyTreeMerkle.toHex()
			<< "\";\n"
			<< "inline constexpr std::string_view kCasRootDigest = \"" << m.version.casRootDigest.toHex()
			<< "\";\n"
			<< "inline constexpr std::string_view kConfigSchemaDigest = \""
			<< m.version.configSchemaDigest.toHex() << "\";\n"
			<< "inline constexpr std::string_view kManifestDigest = \"" << m.manifestDigest.toHex() << "\";\n"
			<< "inline constexpr uint32_t kShaderAbiVersion = " << m.version.shaderAbiVersion << "u;\n"
			<< "inline constexpr uint64_t kArtifactTotalBytes = " << m.totalBytes << "ull;\n\n"
			<< "} // namespace engine::build::info\n";

		const std::string content = oss.str();
		const Digest256 newHash = Sha256::hashString( content );
		std::error_code ec;
		if ( std::filesystem::exists( headerPath, ec ) ) {
			auto existingHash = Sha256::hashFile( headerPath );
			if ( existingHash && existingHash.value() == newHash )
				return dagOk<bool>( false );
		}
		if ( auto st = detail::atomicWriteText( headerPath, content ); !st )
			return dagErr<bool>( std::move( st ).error() );
		return dagOk<bool>( true );
	}
};

// ============================================================================
// First-Class Interleaved Statistical A/B Build, Test & Benchmark Engine
// ============================================================================

class OrraAbComparator {
	const BuildVersionManager* versions_ = nullptr;
	uint32_t processTimeoutMs_ = 120000u;

	struct SingleTrialOut {
		double elapsedMs = 0.0;
		uint64_t peakRssBytes = 0u;
		Digest256 outputDigest{};
		uint64_t artifactBytes = 0u;
		int32_t exitCode = 0;
	};

	[[nodiscard]] DagResult<SingleTrialOut>
	runSingleTrial( const AbVariantSpec& spec, const std::filesystem::path& trialDir, int lockFd ) const {
		std::error_code ec;
		std::filesystem::create_directories( trialDir, ec );
		if ( ec ) {
			return dagErr<SingleTrialOut>( DagStatus::IoError, trialDir.string(),
										   "failed to create isolated trial dir: " + ec.message() );
		}
		if ( !spec.versionTag.empty() ) {
			if ( versions_ == nullptr ) {
				return dagErr<SingleTrialOut>( DagStatus::InvalidArgument, spec.label,
											   "versionTag specified without BuildVersionManager" );
			}
			auto mat = versions_->materializeVersion( spec.versionTag, trialDir );
			if ( !mat )
				return dagErr<SingleTrialOut>( std::move( mat ).error() );
		}

		SingleTrialOut out{};
		if ( spec.inProcessRunner ) {
			const uint64_t t0 = detail::monotonicNowNs();
			auto r = spec.inProcessRunner( trialDir );
			const uint64_t t1 = detail::monotonicNowNs();
			const uint64_t footAfter = detail::currentProcessPhysFootprintBytes();
			if ( !r )
				return dagErr<SingleTrialOut>( std::move( r ).error() );
			if ( r.value().exitCode != 0 ) {
				return dagErr<SingleTrialOut>( DagStatus::ExecutionFailed, spec.label,
											   "A/B in-process variant returned non-zero exit code",
											   r.value().exitCode );
			}
			out.elapsedMs = static_cast<double>( t1 - t0 ) * 1e-6;
			out.peakRssBytes = footAfter;
			out.outputDigest = r.value().outputDigest;
			out.artifactBytes = r.value().artifactBytes;
			out.exitCode = r.value().exitCode;
			return dagOk<SingleTrialOut>( out );
		}

		if ( spec.commandArgv.empty() ) {
			return dagErr<SingleTrialOut>( DagStatus::InvalidArgument, spec.label,
										   "AbVariantSpec must supply commandArgv or inProcessRunner" );
		}
		const std::filesystem::path cwd = spec.workingDir.empty() ? trialDir : spec.workingDir;
		auto procRes = ProcessRunner::run( spec.commandArgv, cwd, spec.env, processTimeoutMs_, lockFd );
		if ( !procRes )
			return dagErr<SingleTrialOut>( std::move( procRes ).error() );
		const auto& pr = procRes.value();
		if ( pr.exitCode != 0 ) {
			return dagErr<SingleTrialOut>( DagStatus::ExecutionFailed, spec.label,
										   "A/B variant command failed: " + pr.stderrText, pr.exitCode );
		}
		out.elapsedMs = static_cast<double>( pr.durationUs ) * 1e-3;
		out.peakRssBytes = pr.peakRssBytes;
		out.exitCode = pr.exitCode;
		if ( !spec.outputArtifactPath.empty() ) {
			const std::filesystem::path artPath = spec.outputArtifactPath.is_absolute()
													  ? spec.outputArtifactPath
													  : ( cwd / spec.outputArtifactPath );
			auto h = Sha256::hashFile( artPath, &out.artifactBytes );
			if ( !h )
				return dagErr<SingleTrialOut>( std::move( h ).error() );
			out.outputDigest = h.value();
		} else {
			out.outputDigest = Sha256::hashString( pr.stdoutText );
			out.artifactBytes = pr.stdoutText.size();
		}
		return dagOk<SingleTrialOut>( out );
	}

public:
	OrraAbComparator() = default;

	void configure( const BuildVersionManager* versions, uint32_t processTimeoutMs ) noexcept {
		versions_ = versions;
		processTimeoutMs_ = processTimeoutMs;
	}

	// Pure deterministic statistical evaluator for both live trials and unit-test regression gate oracles.
	static void evaluateTimings( const std::vector<double>& timesA, const std::vector<double>& timesB,
								 uint64_t maxRssA, uint64_t maxRssB, uint64_t artBytesA, uint64_t artBytesB,
								 double maxRegressionPct, double significanceAlpha, bool exactOutputMatch,
								 bool verifyOutputEquivalence, AbComparisonResult& result ) {
		result.statsA = detail::summarizeSamples( timesA, maxRssA, artBytesA );
		result.statsB = detail::summarizeSamples( timesB, maxRssB, artBytesB );
		result.deltaMeanMs = result.statsB.meanMs - result.statsA.meanMs;
		result.deltaPct =
			( result.statsA.meanMs > 1e-12 ) ? ( result.deltaMeanMs / result.statsA.meanMs ) * 100.0 : 0.0;
		result.medianDeltaPct =
			( result.statsA.p50Ms > 1e-12 )
				? ( ( result.statsB.p50Ms - result.statsA.p50Ms ) / result.statsA.p50Ms ) * 100.0
				: 0.0;
		result.speedupAOverB =
			( result.statsB.meanMs > 1e-12 ) ? ( result.statsA.meanMs / result.statsB.meanMs ) : 1.0;
		result.artifactDeltaBytes = static_cast<int64_t>( artBytesB ) - static_cast<int64_t>( artBytesA );
		result.exactOutputMatch = exactOutputMatch;
		result.outputEquivalenceViolation = verifyOutputEquivalence && !exactOutputMatch;

		if ( timesA.size() < 2u || timesB.size() < 2u ) {
			result.welchT = 0.0;
			result.welchDf = 0.0;
			result.welchPValue = 1.0;
			result.ci95LowMs = result.deltaMeanMs;
			result.ci95HighMs = result.deltaMeanMs;
			const detail::MannWhitneyResult mw = detail::mannWhitneyFull( timesA, timesB );
			result.mannWhitneyU = mw.uMin;
			result.mannWhitneyUB = mw.uB;
			result.mannWhitneyPValue = mw.pValue;
			result.mannWhitneySlowerDirection = mw.slowerDirection;
			result.statisticallySignificant = false;
			result.regressionDetected = result.outputEquivalenceViolation;
			return;
		}

		const double nA = static_cast<double>( timesA.size() );
		const double nB = static_cast<double>( timesB.size() );
		const double vA = ( result.statsA.stddevMs * result.statsA.stddevMs ) / nA;
		const double vB = ( result.statsB.stddevMs * result.statsB.stddevMs ) / nB;
		const double se = std::sqrt( vA + vB );
		if ( se > 1e-15 ) {
			result.welchT = result.deltaMeanMs / se;
			const double num = ( vA + vB ) * ( vA + vB );
			const double den = ( vA * vA ) / ( nA - 1.0 ) + ( vB * vB ) / ( nB - 1.0 );
			result.welchDf = ( den > 1e-30 ) ? ( num / den ) : ( nA + nB - 2.0 );
			result.welchPValue = detail::studentTTwoTailedPValue( std::abs( result.welchT ), result.welchDf );
			const double tCrit = detail::studentTCriticalTwoTailed( result.welchDf, 0.05 );
			result.ci95LowMs = result.deltaMeanMs - tCrit * se;
			result.ci95HighMs = result.deltaMeanMs + tCrit * se;
		} else {
			result.welchT =
				( std::abs( result.deltaMeanMs ) > 1e-12 ) ? ( result.deltaMeanMs > 0.0 ? 1e6 : -1e6 ) : 0.0;
			result.welchDf = nA + nB - 2.0;
			result.welchPValue = ( std::abs( result.deltaMeanMs ) > 1e-12 ) ? 0.0 : 1.0;
			result.ci95LowMs = result.deltaMeanMs;
			result.ci95HighMs = result.deltaMeanMs;
		}

		const detail::MannWhitneyResult mw = detail::mannWhitneyFull( timesA, timesB );
		result.mannWhitneyU = mw.uMin;
		result.mannWhitneyUB = mw.uB;
		result.mannWhitneyPValue = mw.pValue;
		result.mannWhitneySlowerDirection = mw.slowerDirection;

		// Directional consistency: both Welch (mean B > mean A) and Mann-Whitney (B ranks > A ranks) must test
		// in the same slowdown direction; never allow a faster-rank Mann-Whitney result to flag a slowdown!
		const bool welchSig = result.welchPValue < significanceAlpha;
		const bool mwSameDirAsMean = ( result.deltaMeanMs > 0.0 && mw.slowerDirection ) ||
									 ( result.deltaMeanMs < 0.0 && !mw.slowerDirection && mw.uB < mw.mu );
		const bool mwDirSig = mwSameDirAsMean && ( mw.pValue < ( significanceAlpha * 0.5 ) );
		result.statisticallySignificant = welchSig || mwDirSig;

		const bool welchSlowdown = ( result.deltaPct > maxRegressionPct ) && ( result.welchT > 0.0 ) &&
								   ( result.welchPValue < significanceAlpha );
		const bool mwSlowdown = ( result.medianDeltaPct > maxRegressionPct ) && mw.slowerDirection &&
								( mw.pValue < ( significanceAlpha * 0.5 ) );
		result.regressionDetected = welchSlowdown || mwSlowdown || result.outputEquivalenceViolation;
	}

	[[nodiscard]] DagResult<AbComparisonResult> compare( const AbVariantSpec& variantA,
														 const AbVariantSpec& variantB,
														 const AbBenchConfig& cfg, int lockFd = -1 ) const {
		if ( cfg.measuredTrials < 2u ) {
			return dagErr<AbComparisonResult>( DagStatus::InvalidArgument, "OrraAbComparator",
											   "measuredTrials must be >= 2 for Welch t-test" );
		}

		const std::filesystem::path parentRoot =
			cfg.workRoot.empty() ? std::filesystem::temp_directory_path() : cfg.workRoot;
		std::error_code ec;
		std::filesystem::create_directories( parentRoot, ec );
		if ( ec ) {
			return dagErr<AbComparisonResult>( DagStatus::IoError, parentRoot.string(),
											   "failed to create A/B parent directory: " + ec.message() );
		}
		std::string tmpl = ( parentRoot / "orra_ab_run_XXXXXX" ).string();
		std::vector<char> tmplBuf( tmpl.begin(), tmpl.end() );
		tmplBuf.push_back( '\0' );
		if ( ::mkdtemp( tmplBuf.data() ) == nullptr ) {
			return dagErr<AbComparisonResult>( DagStatus::IoError, parentRoot.string(),
											   std::string( "mkdtemp failed for isolated A/B run: " ) +
												   std::strerror( errno ) );
		}
		const std::filesystem::path runRoot( tmplBuf.data() );
		struct RunCleanup {
			std::filesystem::path dir;
			~RunCleanup() noexcept {
				std::error_code remEc;
				std::filesystem::remove_all( dir, remEc );
			}
		} cleanupGuard{ runRoot };

		// Warmup pairs (AB interleaved), each in its own fresh clean trial directory.
		for ( uint32_t w = 0u; w < cfg.warmupTrials; ++w ) {
			auto rA = runSingleTrial( variantA, runRoot / ( "warmup_" + std::to_string( w ) + "_A" ), lockFd );
			if ( !rA )
				return dagErr<AbComparisonResult>( std::move( rA ).error() );
			auto rB = runSingleTrial( variantB, runRoot / ( "warmup_" + std::to_string( w ) + "_B" ), lockFd );
			if ( !rB )
				return dagErr<AbComparisonResult>( std::move( rB ).error() );
		}

		std::vector<double> timesA;
		std::vector<double> timesB;
		timesA.reserve( cfg.measuredTrials );
		timesB.reserve( cfg.measuredTrials );

		AbComparisonResult result{};
		result.labelA = variantA.label.empty() ? "A" : variantA.label;
		result.labelB = variantB.label.empty() ? "B" : variantB.label;
		result.warmupTrials = cfg.warmupTrials;
		result.measuredTrials = cfg.measuredTrials;
		result.samples.reserve( static_cast<size_t>( cfg.measuredTrials ) * 2u );

		uint64_t maxRssA = 0u;
		uint64_t maxRssB = 0u;
		uint64_t artBytesA = 0u;
		uint64_t artBytesB = 0u;
		Digest256 refDigestA{};
		Digest256 refDigestB{};
		bool digestMatchAll = true;

		std::mt19937_64 rng( cfg.randomSeed );
		for ( uint32_t p = 0u; p < cfg.measuredTrials; ++p ) {
			const bool bFirst = cfg.randomizeOrderPerPair && ( ( rng() & 1ull ) != 0ull );
			const std::filesystem::path dirA = runRoot / ( "pair_" + std::to_string( p ) + "_A" );
			const std::filesystem::path dirB = runRoot / ( "pair_" + std::to_string( p ) + "_B" );
			SingleTrialOut outA{};
			SingleTrialOut outB{};
			if ( !bFirst ) {
				auto rA = runSingleTrial( variantA, dirA, lockFd );
				if ( !rA )
					return dagErr<AbComparisonResult>( std::move( rA ).error() );
				outA = rA.value();
				auto rB = runSingleTrial( variantB, dirB, lockFd );
				if ( !rB )
					return dagErr<AbComparisonResult>( std::move( rB ).error() );
				outB = rB.value();
			} else {
				auto rB = runSingleTrial( variantB, dirB, lockFd );
				if ( !rB )
					return dagErr<AbComparisonResult>( std::move( rB ).error() );
				outB = rB.value();
				auto rA = runSingleTrial( variantA, dirA, lockFd );
				if ( !rA )
					return dagErr<AbComparisonResult>( std::move( rA ).error() );
				outA = rA.value();
			}

			timesA.push_back( outA.elapsedMs );
			timesB.push_back( outB.elapsedMs );
			maxRssA = std::max( maxRssA, outA.peakRssBytes );
			maxRssB = std::max( maxRssB, outB.peakRssBytes );
			artBytesA = outA.artifactBytes;
			artBytesB = outB.artifactBytes;
			if ( p == 0u ) {
				refDigestA = outA.outputDigest;
				refDigestB = outB.outputDigest;
			}
			if ( outA.outputDigest != outB.outputDigest || outA.outputDigest != refDigestA ||
				 outB.outputDigest != refDigestB ) {
				digestMatchAll = false;
			}

			result.samples.push_back( { p, false, outA.elapsedMs, outA.peakRssBytes, outA.outputDigest,
										outA.artifactBytes, outA.exitCode } );
			result.samples.push_back( { p, true, outB.elapsedMs, outB.peakRssBytes, outB.outputDigest,
										outB.artifactBytes, outB.exitCode } );
		}

		evaluateTimings( timesA, timesB, maxRssA, maxRssB, artBytesA, artBytesB, cfg.maxRegressionPct,
						 cfg.significanceAlpha, digestMatchAll, cfg.verifyOutputEquivalence, result );
		return dagOk<AbComparisonResult>( std::move( result ) );
	}
};

// ============================================================================
// OrraMetal Incremental Merkle DAG Engine (Build + Shader + Cook + Bake + Test)
// ============================================================================

class OrraDagEngine {
	std::filesystem::path repoRoot_{};
	std::filesystem::path repoRootNorm_{};
	std::string repoRootNormPrefix_{};
	OrraDagConfig cfg_{};
	StatCacheIndex statCache_{};
	ContentAddressedStore cas_{};
	ActionCacheIndex actionCache_{};
	CacheVolumeManager volumes_{};
	BuildVersionManager versions_{};
	OrraAbComparator abComparator_{};

	std::vector<DagNodeSpec> nodes_{};
	engine::core::FlatHashMap<std::string, uint32_t> nodeIndexById_{};

	static constexpr std::array<std::string_view, 10> kToolchainEnvVars = {
		"PATH",
		"DEVELOPER_DIR",
		"SDKROOT",
		"MACOSX_DEPLOYMENT_TARGET",
		"TOOLCHAINS",
		"CPATH",
		"CPLUS_INCLUDE_PATH",
		"OBJC_INCLUDE_PATH",
		"LIBRARY_PATH",
		"METAL_DEVICE_WRAPPER_TYPE",
	};

	struct ToolchainSnapshot {
		std::string resolvedClangxx{};
		std::string resolvedMetal{};
		std::string resolvedMetallib{};
		std::string resolvedSdkPath{};
		std::string sdkSettingsPath{};
		Sha256::FileStatSnapshot clangStat{};
		Sha256::FileStatSnapshot metalStat{};
		Sha256::FileStatSnapshot metallibStat{};
		Sha256::FileStatSnapshot sdkSettingsStat{};
		Digest256 digest{};
	};

	static std::vector<std::pair<std::string, std::string>>
	captureRelevantToolchainEnv( std::span<const std::pair<std::string, std::string>> overrides ) {
		std::vector<std::pair<std::string, std::string>> out;
		out.reserve( kToolchainEnvVars.size() );
		for ( const auto keyView : kToolchainEnvVars ) {
			const std::string key( keyView );
			std::string val;
			bool overridden = false;
			for ( const auto& [ok, ov] : overrides ) {
				if ( ok == key ) {
					val = ov;
					overridden = true;
				}
			}
			if ( !overridden ) {
				if ( const char* ev = std::getenv( key.c_str() ); ev != nullptr )
					val = ev;
			}
			out.emplace_back( key, std::move( val ) );
		}
		return out;
	}

	static bool statUnchangedOrEmpty( const std::string& path,
									  const Sha256::FileStatSnapshot& expected ) noexcept {
		if ( path.empty() )
			return true;
		struct stat st{};
		if ( ::stat( path.c_str(), &st ) != 0 )
			return false;
		return Sha256::snapshotFromStat( st ) == expected;
	}

	[[nodiscard]] ToolchainSnapshot
	resolveToolchainSnapshot( std::span<const std::pair<std::string, std::string>> extraEnv = {} ) const {
		const auto relEnv = captureRelevantToolchainEnv( extraEnv );
		Sha256 keyHash;
		keyHash.updateString( "ORRA_TC_CACHE_KEY_V1" );
		keyHash.updateString( cfg_.compilerPath );
		for ( const auto& [k, v] : relEnv ) {
			keyHash.updateString( k );
			keyHash.updateString( v );
		}
		const Digest256 cacheKey = keyHash.finish();

		static std::mutex gTcMutex;
		static engine::core::FlatHashMap<Digest256, ToolchainSnapshot, Digest256Hash> gTcCache;
		{
			std::lock_guard lock( gTcMutex );
			if ( const ToolchainSnapshot* cached = gTcCache.findPtr( cacheKey ) ) {
				if ( statUnchangedOrEmpty( cached->resolvedClangxx, cached->clangStat ) &&
					 statUnchangedOrEmpty( cached->resolvedMetal, cached->metalStat ) &&
					 statUnchangedOrEmpty( cached->resolvedMetallib, cached->metallibStat ) &&
					 statUnchangedOrEmpty( cached->sdkSettingsPath, cached->sdkSettingsStat ) ) {
					return *cached;
				}
			}
		}

		auto trim = []( std::string s ) {
			while ( !s.empty() &&
					( s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t' ) )
				s.pop_back();
			return s;
		};

		std::array<std::string, 4> foundPaths{};
		const std::array<std::vector<std::string>, 4> findCmds = { {
			{ cfg_.compilerPath, "--find", "clang++" },
			{ cfg_.compilerPath, "--show-sdk-path" },
			{ cfg_.compilerPath, "-sdk", "macosx", "--find", "metal" },
			{ cfg_.compilerPath, "-sdk", "macosx", "--find", "metallib" },
		} };

		// Run the 4 xcrun resolution probes in parallel to keep cold startup latency minimal.
		engine::core::allCoreTeam().parallelForDeterministic(
			4u,
			[&]( size_t k ) {
				auto r = ProcessRunner::run( findCmds[k], repoRoot_, extraEnv, 10000u );
				if ( r && r.value().exitCode == 0 )
					foundPaths[k] = trim( r.value().stdoutText );
			},
			4u );

		ToolchainSnapshot snap{};
		snap.resolvedClangxx = foundPaths[0];
		snap.resolvedSdkPath = foundPaths[1];
		snap.resolvedMetal = foundPaths[2];
		snap.resolvedMetallib = foundPaths[3];

		std::array<std::string, 2> verOutputs{};
		std::vector<std::pair<std::string, std::string>> metalProbeEnv( extraEnv.begin(), extraEnv.end() );
		if ( !snap.resolvedSdkPath.empty() )
			metalProbeEnv.emplace_back( "SDKROOT", snap.resolvedSdkPath );

		engine::core::allCoreTeam().parallelForDeterministic(
			2u,
			[&]( size_t k ) {
				if ( k == 0u ) {
					const std::vector<std::string> cmd =
						snap.resolvedClangxx.empty()
							? std::vector<std::string>{ cfg_.compilerPath, "clang++", "--version" }
							: std::vector<std::string>{ snap.resolvedClangxx, "--version" };
					auto r = ProcessRunner::run( cmd, repoRoot_, extraEnv, 10000u );
					if ( r && r.value().exitCode == 0 )
						verOutputs[0] = r.value().stdoutText;
				} else {
					const std::vector<std::string> cmd =
						snap.resolvedMetal.empty()
							? std::vector<std::string>{ cfg_.compilerPath, "-sdk", "macosx", "metal",
														"--version" }
							: std::vector<std::string>{ snap.resolvedMetal, "--version" };
					auto r = ProcessRunner::run( cmd, repoRoot_, metalProbeEnv, 10000u );
					if ( r && r.value().exitCode == 0 )
						verOutputs[1] = r.value().stdoutText;
				}
			},
			2u );

		auto statPath = []( const std::string& p, Sha256::FileStatSnapshot& outSnap ) {
			if ( p.empty() )
				return;
			struct stat st{};
			if ( ::stat( p.c_str(), &st ) == 0 )
				outSnap = Sha256::snapshotFromStat( st );
		};
		statPath( snap.resolvedClangxx, snap.clangStat );
		statPath( snap.resolvedMetal, snap.metalStat );
		statPath( snap.resolvedMetallib, snap.metallibStat );

		Digest256 sdkSettingsDigest{};
		if ( !snap.resolvedSdkPath.empty() ) {
			const std::filesystem::path sdkJson =
				std::filesystem::path( snap.resolvedSdkPath ) / "SDKSettings.json";
			const std::filesystem::path sdkPlist =
				std::filesystem::path( snap.resolvedSdkPath ) / "SDKSettings.plist";
			std::error_code ec;
			const std::filesystem::path chosen =
				std::filesystem::is_regular_file( sdkJson, ec ) ? sdkJson : sdkPlist;
			if ( std::filesystem::is_regular_file( chosen, ec ) ) {
				snap.sdkSettingsPath = chosen.string();
				if ( auto h = Sha256::hashFileWithStat( chosen, &snap.sdkSettingsStat ); h )
					sdkSettingsDigest = h.value();
			}
		}

		Sha256 dh;
		dh.updateString( "ORRA_TOOLCHAIN_DIGEST_V2" );
		dh.updateString( cfg_.compilerPath );
		for ( const auto& [k, v] : relEnv ) {
			dh.updateString( k );
			dh.updateString( v );
		}
		auto hashToolMeta = [&]( const std::string& path, const Sha256::FileStatSnapshot& st ) {
			dh.updateString( path );
			dh.updateU64( st.dev );
			dh.updateU64( st.inode );
			dh.updateU64( st.sizeBytes );
			dh.updateU64( static_cast<uint64_t>( st.mtimeSec ) );
			dh.updateU64( static_cast<uint64_t>( st.mtimeNsec ) );
			dh.updateU64( static_cast<uint64_t>( st.ctimeSec ) );
			dh.updateU64( static_cast<uint64_t>( st.ctimeNsec ) );
		};
		hashToolMeta( snap.resolvedClangxx, snap.clangStat );
		hashToolMeta( snap.resolvedMetal, snap.metalStat );
		hashToolMeta( snap.resolvedMetallib, snap.metallibStat );
		dh.updateString( snap.resolvedSdkPath );
		dh.updateString( snap.sdkSettingsPath );
		dh.updateDigest( sdkSettingsDigest );
		dh.updateString( verOutputs[0] );
		dh.updateString( verOutputs[1] );
		snap.digest = dh.finish();

		{
			std::lock_guard lock( gTcMutex );
			gTcCache.insert_or_assign( cacheKey, snap );
		}
		return snap;
	}

	[[nodiscard]] bool isVolumeEnabled( CacheVolumeKind kind ) const noexcept {
		switch ( kind ) {
			case CacheVolumeKind::EnginePch:
				return cfg_.enablePchVolume;
			case CacheVolumeKind::ClangModules:
				return cfg_.enableClangModulesVolume;
			case CacheVolumeKind::ThinLto:
				return cfg_.enableThinLtoVolume;
			case CacheVolumeKind::MetalAir:
				return cfg_.enableMetalAirVolume;
			case CacheVolumeKind::MetalBinaryArchive:
				return cfg_.enableMetalBinaryArchive;
		}
		return false;
	}

	[[nodiscard]] std::filesystem::path resolveRepoPath( const std::filesystem::path& p ) const {
		return p.is_absolute() ? p : ( repoRoot_ / p );
	}

	[[nodiscard]] std::filesystem::path resolveNodeCwd( const DagNodeSpec& node ) const {
		return node.workingDir.empty() ? repoRoot_ : resolveRepoPath( node.workingDir );
	}

	[[nodiscard]] std::filesystem::path resolveNodeDepfilePath( const DagNodeSpec& node ) const {
		if ( node.depfilePath.is_absolute() )
			return node.depfilePath.lexically_normal();
		return ( resolveNodeCwd( node ) / node.depfilePath ).lexically_normal();
	}

	[[nodiscard]] static std::filesystem::path resolveDepEntryPath( std::string_view depEntry,
																	const std::filesystem::path& actionCwd ) {
		const std::filesystem::path p( depEntry );
		if ( p.is_absolute() )
			return p.lexically_normal();
		return ( actionCwd / p ).lexically_normal();
	}

	[[nodiscard]] static bool isPathAlreadyNormal( std::string_view s ) noexcept {
		if ( s.empty() || s.front() != '/' )
			return false;
		for ( size_t i = 0u; i < s.size(); ++i ) {
			if ( s[i] == '\\' )
				return false;
			if ( s[i] == '/' ) {
				if ( i + 1u < s.size() && s[i + 1u] == '/' )
					return false;
				if ( i + 1u < s.size() && s[i + 1u] == '.' ) {
					if ( i + 2u == s.size() || s[i + 2u] == '/' ||
						 ( s[i + 2u] == '.' && ( i + 3u == s.size() || s[i + 3u] == '/' ) ) ) {
						return false;
					}
				}
			}
		}
		return !( s.size() >= 2u && s.back() == '/' );
	}

	// Preserves logical symlink paths (no canonical()) while remaining zero-syscall fast.
	[[nodiscard]] std::string makeCacheKey( const std::filesystem::path& absPath ) const {
		const std::string& rawNative = absPath.native();
		if ( !repoRootNormPrefix_.empty() && isPathAlreadyNormal( rawNative ) ) {
			if ( rawNative.size() > repoRootNormPrefix_.size() &&
				 rawNative.compare( 0u, repoRootNormPrefix_.size(), repoRootNormPrefix_ ) == 0 ) {
				return rawNative.substr( repoRootNormPrefix_.size() );
			}
		}
		const std::filesystem::path normAbs = absPath.lexically_normal();
		const std::string normStr = normAbs.generic_string();
		if ( !repoRootNormPrefix_.empty() && normStr.size() > repoRootNormPrefix_.size() &&
			 normStr.compare( 0u, repoRootNormPrefix_.size(), repoRootNormPrefix_ ) == 0 ) {
			return normStr.substr( repoRootNormPrefix_.size() );
		}
		const std::filesystem::path rel = normAbs.lexically_relative( repoRootNorm_ );
		if ( !rel.empty() ) {
			const std::string gs = rel.generic_string();
			if ( gs != "." && !gs.starts_with( ".." ) )
				return gs;
		}
		return normStr;
	}

	[[nodiscard]] std::vector<std::filesystem::path>
	extractIncludeSearchDirs( const DagNodeSpec& node, const std::filesystem::path& actionCwd ) const {
		std::vector<std::filesystem::path> dirs;
		if ( !node.inputFiles.empty() ) {
			const std::filesystem::path firstSrc =
				resolveRepoPath( node.inputFiles.front() ).lexically_normal();
			if ( firstSrc.has_parent_path() )
				dirs.push_back( firstSrc.parent_path().lexically_normal() );
		}
		auto addDir = [&]( std::string_view raw ) {
			if ( raw.empty() )
				return;
			const std::filesystem::path p( raw );
			const std::filesystem::path absD =
				p.is_absolute() ? p.lexically_normal() : ( actionCwd / p ).lexically_normal();
			if ( std::find( dirs.begin(), dirs.end(), absD ) == dirs.end() )
				dirs.push_back( absD );
		};
		for ( size_t i = 0u; i < node.argv.size(); ++i ) {
			const std::string& a = node.argv[i];
			if ( a == "-I" || a == "-isystem" || a == "-iquote" ) {
				if ( i + 1u < node.argv.size() )
					addDir( node.argv[++i] );
			} else if ( a.size() > 2u && a.starts_with( "-I" ) ) {
				addDir( std::string_view( a ).substr( 2u ) );
			} else if ( a.size() > 8u && a.starts_with( "-isystem" ) ) {
				addDir( std::string_view( a ).substr( 8u ) );
			} else if ( a.size() > 7u && a.starts_with( "-iquote" ) ) {
				addDir( std::string_view( a ).substr( 7u ) );
			}
		}
		return dirs;
	}

	struct IncludeDirPrefix {
		std::filesystem::path dir{};
		std::string prefixWithSlash{};
	};

	[[nodiscard]] std::vector<IncludeDirPrefix>
	extractIncludeDirPrefixes( const DagNodeSpec& node, const std::filesystem::path& actionCwd ) const {
		const auto rawDirs = extractIncludeSearchDirs( node, actionCwd );
		std::vector<IncludeDirPrefix> out;
		out.reserve( rawDirs.size() );
		for ( const auto& d : rawDirs ) {
			std::string p = d.generic_string();
			while ( p.size() > 1u && p.back() == '/' )
				p.pop_back();
			if ( !p.empty() && p.back() != '/' )
				p.push_back( '/' );
			out.push_back( { d, std::move( p ) } );
		}
		return out;
	}

	// Thread-safe run/wave-scoped lstat(2) deduplication cache for (incDir, relHeader) probes.
	// Invalidated whenever a node writes/restores outputs so generated headers are never masked.
	struct NegativeLstatCache {
		mutable std::shared_mutex mu{};
		uint64_t generation = 0u;
		engine::core::FlatHashMap<std::string, uint8_t> map{}; // 0 = ENOENT, 1 = exists, 2 = other error

		[[nodiscard]] uint8_t probe( const std::string& absPathStr ) {
			uint64_t observedGen = 0u;
			{
				std::shared_lock rl( mu );
				if ( const uint8_t* v = map.findPtr( absPathStr ) )
					return *v;
				observedGen = generation;
			}
			struct stat st{};
			uint8_t state = 0u;
			if ( ::lstat( absPathStr.c_str(), &st ) == 0 )
				state = 1u;
			else if ( errno == ENOENT )
				state = 0u;
			else
				state = 2u;
			{
				std::unique_lock wl( mu );
				if ( generation == observedGen )
					map.insert_or_assign( absPathStr, state );
			}
			return state;
		}

		void invalidate( const std::string& absPathStr ) {
			std::unique_lock wl( mu );
			++generation;
			map.erase( absPathStr );
		}
	};

	[[nodiscard]] std::string makeCacheKeyFromNormAbs( const std::string& normAbsStr ) const {
		if ( !repoRootNormPrefix_.empty() && normAbsStr.size() > repoRootNormPrefix_.size() &&
			 normAbsStr.compare( 0u, repoRootNormPrefix_.size(), repoRootNormPrefix_ ) == 0 ) {
			return normAbsStr.substr( repoRootNormPrefix_.size() );
		}
		return makeCacheKey( std::filesystem::path( normAbsStr ) );
	}

	[[nodiscard]] std::vector<std::string>
	computeNegativeShadowDeps( const DagNodeSpec& node, const std::filesystem::path& actionCwd,
							   std::span<const std::string> discoveredDeps,
							   NegativeLstatCache* lstatCache = nullptr ) const {
		const auto incDirs = extractIncludeDirPrefixes( node, actionCwd );
		if ( incDirs.size() < 2u || discoveredDeps.empty() )
			return {};

		std::vector<std::string> negs;
		engine::core::FlatHashSet<std::string> seenCands;
		seenCands.reserve( discoveredDeps.size() * 2u + 16u );
		std::string candStr;

		for ( const auto& depKey : discoveredDeps ) {
			const std::string absDepStr = resolveRepoPath( depKey ).lexically_normal().generic_string();
			for ( size_t k = 1u; k < incDirs.size(); ++k ) {
				const std::string& kPref = incDirs[k].prefixWithSlash;
				if ( absDepStr.size() <= kPref.size() ||
					 absDepStr.compare( 0u, kPref.size(), kPref ) != 0 ) {
					continue;
				}
				const std::string_view relSv( absDepStr.data() + kPref.size(),
											  absDepStr.size() - kPref.size() );
				for ( size_t j = 0u; j < k; ++j ) {
					candStr.assign( incDirs[j].prefixWithSlash );
					candStr.append( relSv );
					if ( candStr == absDepStr )
						continue;
					if ( !seenCands.insert( candStr ) )
						continue;
					bool isMissing = false;
					if ( lstatCache != nullptr ) {
						isMissing = ( lstatCache->probe( candStr ) == 0u );
					} else {
						struct stat st{};
						isMissing = ( ::lstat( candStr.c_str(), &st ) != 0 && errno == ENOENT );
					}
					if ( isMissing )
						negs.push_back( makeCacheKeyFromNormAbs( candStr ) );
				}
			}
		}
		std::sort( negs.begin(), negs.end() );
		negs.erase( std::unique( negs.begin(), negs.end() ), negs.end() );
		return negs;
	}

	[[nodiscard]] static bool isToolchainNode( const DagNodeSpec& node ) noexcept {
		return !node.argv.empty() || node.kind == NodeKind::Pch || node.kind == NodeKind::CxxCompile ||
			   node.kind == NodeKind::Link || node.kind == NodeKind::ShaderAir ||
			   node.kind == NodeKind::ShaderMetallib || node.kind == NodeKind::ShaderBinaryArchive;
	}

	[[nodiscard]] Digest256 computeNodeBaseKey( const DagNodeSpec& node,
												const std::vector<FileStatEntry>& inputEntries,
												const std::vector<Digest256>& upstreamDepDigests,
												const std::vector<uint8_t>& upstreamUsedCutoff,
												const Digest256& effectiveToolchainDigest ) const {
		Sha256 h;
		h.updateString( "ORRA_DAG_ACTION_V2" );
		h.updateString( node.id );
		h.updateU32( static_cast<uint32_t>( node.kind ) );
		h.updateU32( cfg_.shaderAbiVersion );
		h.updateBool( cfg_.enableEarlyCutoff && node.allowEarlyCutoff );
		h.updateString( node.toolFingerprint );
		if ( isToolchainNode( node ) )
			h.updateDigest( effectiveToolchainDigest );
		h.updateString( node.workingDir.generic_string() );
		h.updateString( node.depfilePath.generic_string() );
		h.updateU64( node.argv.size() );
		for ( const auto& arg : node.argv )
			h.updateString( arg );
		h.updateU64( node.env.size() );
		for ( const auto& [k, v] : node.env ) {
			h.updateString( k );
			h.updateString( v );
		}
		h.updateU64( inputEntries.size() );
		for ( size_t i = 0u; i < inputEntries.size(); ++i ) {
			h.updateString( node.inputFiles[i].generic_string() );
			h.updateDigest( inputEntries[i].contentDigest );
			h.updateU32( inputEntries[i].modeBits );
		}
		h.updateU64( upstreamDepDigests.size() );
		for ( size_t i = 0u; i < upstreamDepDigests.size(); ++i ) {
			h.updateString( node.deps[i] );
			h.updateBool( upstreamUsedCutoff[i] != 0u );
			h.updateDigest( upstreamDepDigests[i] );
		}
		h.updateU64( node.outputFiles.size() );
		for ( const auto& out : node.outputFiles )
			h.updateString( out.generic_string() );
		if ( node.kind == NodeKind::Test )
			h.updateString( detail::hostPlatformFingerprint() );
		return h.finish();
	}

	[[nodiscard]] DagResult<Digest256>
	computeFullActionKeyWithDeps( const Digest256& baseKey, std::span<const std::string> discoveredDeps,
								  std::span<const std::string> negativeDeps = {},
								  NegativeLstatCache* lstatCache = nullptr ) {
		Sha256 h;
		h.updateString( "ORRA_DAG_FULLKEY_V2" );
		h.updateDigest( baseKey );
		h.updateU64( discoveredDeps.size() );
		if ( discoveredDeps.size() >= 16u ) {
			std::vector<std::pair<std::string, std::filesystem::path>> depItems;
			depItems.reserve( discoveredDeps.size() );
			for ( const auto& dep : discoveredDeps ) {
				const std::filesystem::path absDep = resolveRepoPath( dep );
				depItems.emplace_back( makeCacheKey( absDep ), absDep );
			}
			auto batchRes = statCache_.hashFilesCachedBatch( depItems, cfg_.maxHashThreads );
			if ( !batchRes )
				return dagErr<Digest256>( std::move( batchRes ).error() );
			const auto& entries = batchRes.value();
			for ( size_t i = 0u; i < discoveredDeps.size(); ++i ) {
				h.updateString( discoveredDeps[i] );
				h.updateDigest( entries[i].contentDigest );
				h.updateU32( entries[i].modeBits );
			}
		} else {
			for ( const auto& dep : discoveredDeps ) {
				const std::filesystem::path absDep = resolveRepoPath( dep );
				auto dRes = statCache_.hashFileCachedWithStat( absDep, makeCacheKey( absDep ) );
				if ( !dRes )
					return dagErr<Digest256>( std::move( dRes ).error() );
				h.updateString( dep );
				h.updateDigest( dRes.value().contentDigest );
				h.updateU32( dRes.value().modeBits );
			}
		}
		h.updateU64( negativeDeps.size() );
		for ( const auto& neg : negativeDeps ) {
			const std::filesystem::path absNeg = resolveRepoPath( neg ).lexically_normal();
			bool shadowed = false;
			if ( lstatCache != nullptr ) {
				shadowed = ( lstatCache->probe( absNeg.generic_string() ) == 1u );
			} else {
				struct stat st{};
				shadowed = ( ::lstat( absNeg.c_str(), &st ) == 0 );
			}
			if ( shadowed ) {
				return dagErr<Digest256>( DagStatus::ValidationFailed, absNeg.string(),
										  "newly created shadowing header invalidates cached action" );
			}
			h.updateString( neg );
		}
		return dagOk<Digest256>( h.finish() );
	}

	[[nodiscard]] static Digest256 computeOutputContentDigest( const std::string& nodeId, int32_t exitCode,
															   const Digest256& stdoutDigest,
															   std::span<const OutputArtifactRef> outputs ) {
		Sha256 h;
		h.updateString( "ORRA_DAG_OUTPUT_V2" );
		h.updateI32( exitCode );
		if ( outputs.empty() ) {
			h.updateString( nodeId );
			h.updateDigest( stdoutDigest );
		} else {
			h.updateU64( outputs.size() );
			for ( const auto& o : outputs ) {
				h.updateString( o.relPath );
				h.updateDigest( o.blobDigest );
				h.updateU64( o.sizeBytes );
				h.updateU32( o.modeBits );
			}
		}
		return h.finish();
	}

	[[nodiscard]] DagResult<std::pair<std::vector<uint32_t>, std::vector<std::vector<uint32_t>>>>
	computeTopoAndWaves() const {
		const size_t n = nodes_.size();
		std::vector<uint32_t> indeg( n, 0u );
		std::vector<std::vector<uint32_t>> revAdj( n );

		for ( uint32_t i = 0u; i < static_cast<uint32_t>( n ); ++i ) {
			for ( const auto& depId : nodes_[i].deps ) {
				const uint32_t* depIdx = nodeIndexById_.findPtr( depId );
				if ( depIdx == nullptr ) {
					return dagErr<std::pair<std::vector<uint32_t>, std::vector<std::vector<uint32_t>>>>(
						DagStatus::NodeNotFound, nodes_[i].id, "dependency node not found: " + depId );
				}
				revAdj[*depIdx].push_back( i );
				++indeg[i];
			}
		}

		std::vector<uint32_t> currentWave;
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( n ); ++i ) {
			if ( indeg[i] == 0u )
				currentWave.push_back( i );
		}

		std::vector<uint32_t> topo;
		topo.reserve( n );
		std::vector<std::vector<uint32_t>> waves;

		while ( !currentWave.empty() ) {
			std::sort( currentWave.begin(), currentWave.end(),
					   [&]( uint32_t a, uint32_t b ) { return nodes_[a].id < nodes_[b].id; } );
			waves.push_back( currentWave );
			std::vector<uint32_t> nextWave;
			for ( const uint32_t u : currentWave ) {
				topo.push_back( u );
				for ( const uint32_t v : revAdj[u] ) {
					if ( --indeg[v] == 0u )
						nextWave.push_back( v );
				}
			}
			currentWave = std::move( nextWave );
		}

		if ( topo.size() != n ) {
			return dagErr<std::pair<std::vector<uint32_t>, std::vector<std::vector<uint32_t>>>>(
				DagStatus::CycleDetected, "OrraDag", "cycle detected in build DAG" );
		}
		return dagOk<std::pair<std::vector<uint32_t>, std::vector<std::vector<uint32_t>>>>(
			{ std::move( topo ), std::move( waves ) } );
	}

public:
	OrraDagEngine() = default;

	[[nodiscard]] DagResult<engine::fx::Unit> initialize( std::filesystem::path repoRoot,
														  const OrraDagConfig& cfg ) {
		repoRoot_ = std::move( repoRoot );
		repoRootNorm_ = repoRoot_.lexically_normal();
		repoRootNormPrefix_ = repoRootNorm_.generic_string();
		while ( repoRootNormPrefix_.size() > 1u && repoRootNormPrefix_.back() == '/' )
			repoRootNormPrefix_.pop_back();
		if ( !repoRootNormPrefix_.empty() && repoRootNormPrefix_.back() != '/' )
			repoRootNormPrefix_.push_back( '/' );
		cfg_ = cfg;

		const std::filesystem::path casDir = resolveRepoPath( cfg_.casRootRelPath );
		const std::filesystem::path idxDir = resolveRepoPath( cfg_.indexRootRelPath );
		const std::filesystem::path volDir = resolveRepoPath( cfg_.volumesRootRelPath );
		const std::filesystem::path verDir = resolveRepoPath( cfg_.versionsRootRelPath );

		std::error_code ec;
		std::filesystem::create_directories( casDir / "blobs", ec );
		std::filesystem::create_directories( idxDir, ec );
		std::filesystem::create_directories( volDir, ec );
		std::filesystem::create_directories( verDir, ec );
		if ( ec ) {
			return dagErr<engine::fx::Unit>( DagStatus::IoError, repoRoot_.string(),
											 "failed to create OrraDag state dirs: " + ec.message() );
		}

		const std::filesystem::path indexLockPath = ( idxDir / ".orra_index.lock" ).lexically_normal();
		cas_.configure( casDir, cfg_.enableApfsClonefile, cfg_.verifyCasOnRestore );
		statCache_.configure( idxDir / "stat_cache.bin", cfg_.statCacheMaxEntries, indexLockPath );
		actionCache_.configure( idxDir / "action_cache.bin", cfg_.actionCacheMaxEntries, indexLockPath );
		volumes_.configure( volDir );
		versions_.configure( repoRoot_, verDir, &cas_, cas_.storeLockPath() );
		abComparator_.configure( &versions_, cfg_.processTimeoutMs );

		// Tolerate missing or corrupt index on cold boot by resetting cleanly.
		if ( auto st = statCache_.load(); !st && st.error().status != DagStatus::CasCorrupt )
			return dagErr<engine::fx::Unit>( std::move( st ).error() );
		if ( auto st = actionCache_.load(); !st && st.error().status != DagStatus::CasCorrupt )
			return dagErr<engine::fx::Unit>( std::move( st ).error() );

		return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	void resolveToolchainOnce() const { (void)resolveToolchainSnapshot(); }

	[[nodiscard]] Digest256
	toolchainDigest( std::span<const std::pair<std::string, std::string>> extraEnv = {} ) const {
		return resolveToolchainSnapshot( extraEnv ).digest;
	}

	[[nodiscard]] std::vector<std::string> clangxxBaseArgv() const {
		const auto snap = resolveToolchainSnapshot();
		if ( !snap.resolvedClangxx.empty() && !snap.resolvedSdkPath.empty() )
			return { snap.resolvedClangxx, "-isysroot", snap.resolvedSdkPath };
		return { cfg_.compilerPath, "clang++" };
	}

	[[nodiscard]] std::vector<std::string> metalBaseArgv() const {
		const auto snap = resolveToolchainSnapshot();
		if ( !snap.resolvedMetal.empty() )
			return { snap.resolvedMetal };
		return { cfg_.compilerPath, "-sdk", "macosx", "metal" };
	}

	[[nodiscard]] std::vector<std::string> metallibBaseArgv() const {
		const auto snap = resolveToolchainSnapshot();
		if ( !snap.resolvedMetallib.empty() )
			return { snap.resolvedMetallib };
		return { cfg_.compilerPath, "-sdk", "macosx", "metallib" };
	}

	[[nodiscard]] std::vector<std::pair<std::string, std::string>> metalEnvOverrides() const {
		const auto snap = resolveToolchainSnapshot();
		if ( !snap.resolvedSdkPath.empty() )
			return { { "SDKROOT", snap.resolvedSdkPath } };
		return {};
	}

	[[nodiscard]] std::vector<std::string> thinLtoLinkFlags() const {
		if ( !cfg_.enableThinLtoVolume )
			return {};
		if ( auto vol = volumes_.ensureVolume( CacheVolumeKind::ThinLto ); vol )
			return { "-flto=thin", "-Wl,-cache_path_lto," + vol.value().string() };
		return {};
	}

	// Coordinated CAS GC holding project lock (outer) + CAS store lock (inner), aborting on ANY corrupt pin.
	[[nodiscard]] DagResult<CasGcStats> garbageCollect( uint64_t maxBytes ) const {
		TwoPhaseJobLock gcLock;
		if ( cfg_.enableTwoPhaseFlock ) {
			if ( auto lk = gcLock.acquire( resolveRepoPath( cfg_.jobLockRelPath ) ); !lk )
				return dagErr<CasGcStats>( std::move( lk ).error() );
		}
		auto casLock = cas_.acquireExclusiveLock();
		if ( !casLock )
			return dagErr<CasGcStats>( std::move( casLock ).error() );
		auto pinnedRes = versions_.collectPinnedDigests();
		if ( !pinnedRes )
			return dagErr<CasGcStats>( std::move( pinnedRes ).error() );
		return cas_.garbageCollect( maxBytes, pinnedRes.value() );
	}

	[[nodiscard]] DagResult<engine::fx::Unit> initializeFromConfig( std::filesystem::path repoRoot,
																	engine::core::ConfigRegistry& registry ) {
		auto cfgRes = OrraDagConfig::loadDefaultConfig( registry );
		if ( !cfgRes ) {
			return dagErr<engine::fx::Unit>( DagStatus::ConfigError, "Build/OrraDag", cfgRes.error().format() );
		}
		return initialize( std::move( repoRoot ), *cfgRes.value() );
	}

	[[nodiscard]] const std::filesystem::path& repoRoot() const noexcept { return repoRoot_; }
	[[nodiscard]] const OrraDagConfig& config() const noexcept { return cfg_; }
	void setVerifyCasOnRestore( bool enable ) noexcept {
		cfg_.verifyCasOnRestore = enable;
		cas_.setVerifyOnRestore( enable );
	}
	[[nodiscard]] bool verifyCasOnRestore() const noexcept { return cas_.verifyOnRestore(); }
	[[nodiscard]] StatCacheIndex& statCache() noexcept { return statCache_; }
	[[nodiscard]] ContentAddressedStore& cas() noexcept { return cas_; }
	[[nodiscard]] ActionCacheIndex& actionCache() noexcept { return actionCache_; }
	[[nodiscard]] CacheVolumeManager& volumes() noexcept { return volumes_; }
	[[nodiscard]] BuildVersionManager& versions() noexcept { return versions_; }
	[[nodiscard]] OrraAbComparator& abComparator() noexcept { return abComparator_; }

	void clearGraph() {
		nodes_.clear();
		nodeIndexById_.clear();
	}

	[[nodiscard]] DagResult<uint32_t> addNode( DagNodeSpec spec ) {
		if ( spec.id.empty() ) {
			return dagErr<uint32_t>( DagStatus::InvalidArgument, "addNode", "node id must not be empty" );
		}
		if ( nodeIndexById_.contains( spec.id ) ) {
			return dagErr<uint32_t>( DagStatus::InvalidArgument, spec.id, "duplicate DAG node id" );
		}
		const uint32_t idx = static_cast<uint32_t>( nodes_.size() );
		std::string keyId = spec.id;
		nodeIndexById_.insert_or_assign( std::move( keyId ), idx );
		nodes_.push_back( std::move( spec ) );
		return dagOk<uint32_t>( idx );
	}

	[[nodiscard]] size_t nodeCount() const noexcept { return nodes_.size(); }

	[[nodiscard]] DagResult<std::pair<std::vector<FileStatEntry>, ScanStats>>
	scanRepository( const std::filesystem::path& subPath = {} ) {
		const std::filesystem::path target = subPath.empty() ? repoRoot_ : resolveRepoPath( subPath );
		std::string keyPrefix;
		if ( !subPath.empty() ) {
			const std::filesystem::path normTarget = target.lexically_normal();
			const std::filesystem::path normRoot = repoRoot_.lexically_normal();
			const std::filesystem::path rel = normTarget.lexically_relative( normRoot );
			const std::string relStr = rel.generic_string();
			if ( !relStr.empty() && relStr != "." && !relStr.starts_with( ".." ) ) {
				keyPrefix = relStr;
			} else if ( normTarget != normRoot ) {
				keyPrefix = normTarget.generic_string();
			}
			while ( keyPrefix.size() > 1u && keyPrefix.back() == '/' )
				keyPrefix.pop_back();
		}
		auto res = statCache_.scanTreeFast( target, cfg_.maxHashThreads, {}, keyPrefix );
		if ( res )
			(void)statCache_.saveIfDirty();
		return res;
	}

	// Plans topological execution waves and affected-node closure for a set of changed files.
	// When filterByChanged == true and changedRelFiles is empty, 0 nodes are selected (clean repo).
	[[nodiscard]] DagResult<DagPlan> plan( std::span<const std::string> changedRelFiles = {},
										   bool filterByChanged = false ) const {
		auto topoRes = computeTopoAndWaves();
		if ( !topoRes )
			return dagErr<DagPlan>( std::move( topoRes ).error() );
		const auto& [topoIdx, waveIdxs] = topoRes.value();

		DagPlan out{};
		out.topoOrder.reserve( topoIdx.size() );
		for ( const uint32_t idx : topoIdx )
			out.topoOrder.push_back( nodes_[idx].id );
		out.executionWaves.reserve( waveIdxs.size() );
		for ( const auto& w : waveIdxs ) {
			std::vector<std::string> ids;
			ids.reserve( w.size() );
			for ( const uint32_t idx : w )
				ids.push_back( nodes_[idx].id );
			out.executionWaves.push_back( std::move( ids ) );
		}

		out.changedFiles.assign( changedRelFiles.begin(), changedRelFiles.end() );

		if ( changedRelFiles.empty() ) {
			if ( !filterByChanged )
				out.affectedNodes = out.topoOrder;
		} else {
			std::unordered_set<std::string> changedSet;
			std::vector<std::string> changedAbsList;
			changedAbsList.reserve( changedRelFiles.size() );
			for ( const auto& f : changedRelFiles ) {
				changedSet.insert( std::filesystem::path( f ).lexically_normal().generic_string() );
				std::string absNorm = resolveRepoPath( f ).lexically_normal().generic_string();
				changedSet.insert( absNorm );
				changedAbsList.push_back( std::move( absNorm ) );
			}
			std::vector<uint8_t> affected( nodes_.size(), 0u );
			for ( const uint32_t idx : topoIdx ) {
				bool hit = false;
				for ( const auto& depId : nodes_[idx].deps ) {
					if ( const uint32_t* d = nodeIndexById_.findPtr( depId ); d != nullptr && affected[*d] ) {
						hit = true;
						break;
					}
				}
				if ( !hit ) {
					for ( const auto& inp : nodes_[idx].inputFiles ) {
						const std::string norm = inp.lexically_normal().generic_string();
						const std::string absNorm = resolveRepoPath( inp ).lexically_normal().generic_string();
						if ( changedSet.contains( norm ) || changedSet.contains( absNorm ) ) {
							hit = true;
							break;
						}
					}
				}
				if ( !hit ) {
					if ( auto cachedNegs = actionCache_.lastNegativeDeps( nodes_[idx].id );
						 cachedNegs.has_value() && !cachedNegs->empty() ) {
						for ( const auto& nd : *cachedNegs ) {
							const std::string absN = resolveRepoPath( nd ).lexically_normal().generic_string();
							if ( changedSet.contains( nd ) || changedSet.contains( absN ) ) {
								hit = true;
								break;
							}
						}
					}
				}
				if ( !hit && !nodes_[idx].depfilePath.empty() ) {
					const std::filesystem::path actionCwd = resolveNodeCwd( nodes_[idx] );
					const std::filesystem::path dfAbs = resolveNodeDepfilePath( nodes_[idx] );
					if ( auto df = DepfileParser::parseFile( dfAbs ); df ) {
						std::vector<IncludeDirPrefix> incDirs;
						std::vector<uint8_t> incDirHasChanged;
						bool incDirsLoaded = false;
						bool anyEarlierDirChanged = false;
						engine::core::FlatHashSet<std::string> checkedShadowCands;
						std::string candStr;

						for ( const auto& d : df.value().dependencies ) {
							const std::filesystem::path absP = resolveDepEntryPath( d, actionCwd );
							const std::string absNorm = absP.generic_string();
							const std::string keyD = makeCacheKeyFromNormAbs( absNorm );
							if ( changedSet.contains( d ) || changedSet.contains( keyD ) ||
								 changedSet.contains( absNorm ) ) {
								hit = true;
								break;
							}
							if ( !incDirsLoaded ) {
								incDirs = extractIncludeDirPrefixes( nodes_[idx], actionCwd );
								incDirsLoaded = true;
								if ( incDirs.size() >= 2u ) {
									incDirHasChanged.assign( incDirs.size(), 0u );
									for ( size_t j = 0u; j + 1u < incDirs.size(); ++j ) {
										const std::string& pref = incDirs[j].prefixWithSlash;
										for ( const auto& chAbs : changedAbsList ) {
											if ( chAbs.size() > pref.size() &&
												 chAbs.compare( 0u, pref.size(), pref ) == 0 ) {
												incDirHasChanged[j] = 1u;
												anyEarlierDirChanged = true;
												break;
											}
										}
									}
								}
							}
							if ( anyEarlierDirChanged ) {
								for ( size_t k = 1u; k < incDirs.size() && !hit; ++k ) {
									const std::string& kPref = incDirs[k].prefixWithSlash;
									if ( absNorm.size() <= kPref.size() ||
										 absNorm.compare( 0u, kPref.size(), kPref ) != 0 ) {
										continue;
									}
									const std::string_view relSv( absNorm.data() + kPref.size(),
																  absNorm.size() - kPref.size() );
									for ( size_t j = 0u; j < k; ++j ) {
										if ( incDirHasChanged[j] == 0u )
											continue;
										candStr.assign( incDirs[j].prefixWithSlash );
										candStr.append( relSv );
										if ( candStr == absNorm )
											continue;
										if ( !checkedShadowCands.insert( candStr ) )
											continue;
										const std::string candKey = makeCacheKeyFromNormAbs( candStr );
										if ( changedSet.contains( candKey ) || changedSet.contains( candStr ) ) {
											hit = true;
											break;
										}
									}
								}
								if ( hit )
									break;
							}
						}
					} else if ( auto cachedDeps = actionCache_.lastDiscoveredDeps( nodes_[idx].id );
								cachedDeps.has_value() && !cachedDeps->empty() ) {
						for ( const auto& d : *cachedDeps ) {
							const std::string absD = resolveRepoPath( d ).lexically_normal().generic_string();
							if ( changedSet.contains( d ) || changedSet.contains( absD ) ) {
								hit = true;
								break;
							}
						}
					} else {
						// Conservative selection: declared depfile has not been discovered yet.
						hit = true;
					}
				}
				if ( hit ) {
					affected[idx] = 1u;
					out.affectedNodes.push_back( nodes_[idx].id );
				}
			}
		}

		Sha256 mh;
		mh.updateString( "ORRA_DAG_PLAN_V2" );
		mh.updateU64( topoIdx.size() );
		for ( const uint32_t idx : topoIdx ) {
			const auto& n = nodes_[idx];
			mh.updateString( n.id );
			mh.updateU32( static_cast<uint32_t>( n.kind ) );
			mh.updateString( n.toolFingerprint );
			std::vector<std::string> sortedDeps = n.deps;
			std::sort( sortedDeps.begin(), sortedDeps.end() );
			mh.updateU64( sortedDeps.size() );
			for ( const auto& d : sortedDeps )
				mh.updateString( d );
			mh.updateU64( n.inputFiles.size() );
			for ( const auto& inp : n.inputFiles )
				mh.updateString( inp.lexically_normal().generic_string() );
			mh.updateU64( n.outputFiles.size() );
			for ( const auto& of : n.outputFiles )
				mh.updateString( of.lexically_normal().generic_string() );
		}
		out.graphMerkleDigest = mh.finish();
		return dagOk<DagPlan>( std::move( out ) );
	}

	// Emits Graphviz DOT representation of the DAG for visualization (`orra-dag graph`).
	[[nodiscard]] std::string exportGraphDot() const {
		std::ostringstream oss;
		oss << "digraph OrraDag {\n"
			<< "  rankdir=LR;\n"
			<< "  node [shape=box, fontname=\"Helvetica\"];\n";
		for ( const auto& n : nodes_ ) {
			oss << "  \"" << n.id << "\" [label=\"" << n.id << "\\n(" << nodeKindName( n.kind ) << ")\"];\n";
			for ( const auto& d : n.deps )
				oss << "  \"" << d << "\" -> \"" << n.id << "\";\n";
		}
		oss << "}\n";
		return oss.str();
	}

	// Executes the entire DAG (or a subset of target node IDs + transitive dependencies) with:
	//   - Dynamic indeg[v] == 0 ready-queue DAG execution across allCoreTeam() (zero straggler wave bubbles,
	//     exact topological priority & deterministic output ordering, serial articulation yield for nested
	//     18-core inProcessFn nodes!)
	//   - Parallel lock-free ActionCache lookup & O(1) APFS clonefile CAS materialization
	//   - Parallel post-compile depfile parse, single-pass header stat/hash, deduplicated negative-shadow
	//     lstat checks, and off-lock CAS blob staging (brief exclusive lock ONLY for atomic RENAME_EXCL publish!)
	//   - Genuine Buck2 early-cutoff gating & ccache-style mid-compile mutation guard
	//   - Phase 2 lazy flock(2) acquisition ONLY when compile/GPU cache misses occur
	[[nodiscard]] DagResult<BuildStats> execute( std::span<const std::string> targetNodeIds = {} ) {
		const uint64_t tStartAll = detail::monotonicNowNs();
		BuildStats stats{};

		const uint64_t tPlan0 = detail::monotonicNowNs();
		auto topoRes = computeTopoAndWaves();
		if ( !topoRes )
			return dagErr<BuildStats>( std::move( topoRes ).error() );
		const auto& topoIdx = topoRes.value().first;

		const size_t nNodes = nodes_.size();
		std::vector<uint8_t> active( nNodes, targetNodeIds.empty() ? 1u : 0u );
		if ( !targetNodeIds.empty() ) {
			std::vector<uint32_t> stack;
			for ( const auto& tid : targetNodeIds ) {
				const uint32_t* idx = nodeIndexById_.findPtr( tid );
				if ( idx == nullptr ) {
					return dagErr<BuildStats>( DagStatus::NodeNotFound, tid,
											   "requested target node not found" );
				}
				if ( !active[*idx] ) {
					active[*idx] = 1u;
					stack.push_back( *idx );
				}
			}
			while ( !stack.empty() ) {
				const uint32_t cur = stack.back();
				stack.pop_back();
				for ( const auto& depId : nodes_[cur].deps ) {
					const uint32_t depIdx = *nodeIndexById_.findPtr( depId );
					if ( !active[depIdx] ) {
						active[depIdx] = 1u;
						stack.push_back( depIdx );
					}
				}
			}
		}

		// Build dynamic DAG readiness tables (indeg, revAdj, topoRank) and generated-output registry.
		std::vector<uint32_t> topoRank( nNodes, 0u );
		for ( uint32_t r = 0u; r < static_cast<uint32_t>( topoIdx.size() ); ++r )
			topoRank[topoIdx[r]] = r;

		std::vector<uint32_t> indeg( nNodes, 0u );
		std::vector<std::vector<uint32_t>> revAdj( nNodes );
		engine::core::FlatHashSet<std::string> producedOutputKeys;
		bool anyToolchainNode = false;
		for ( const uint32_t idx : topoIdx ) {
			if ( !active[idx] )
				continue;
			++stats.totalNodes;
			if ( isToolchainNode( nodes_[idx] ) )
				anyToolchainNode = true;
			for ( const auto& depId : nodes_[idx].deps ) {
				const uint32_t depIdx = *nodeIndexById_.findPtr( depId );
				if ( active[depIdx] ) {
					revAdj[depIdx].push_back( idx );
					++indeg[idx];
				}
			}
			for ( const auto& of : nodes_[idx].outputFiles )
				producedOutputKeys.insert( makeCacheKey( resolveRepoPath( of ) ) );
			if ( !nodes_[idx].depfilePath.empty() )
				producedOutputKeys.insert( makeCacheKey( resolveNodeDepfilePath( nodes_[idx] ) ) );
		}
		stats.planPhaseMs = static_cast<double>( detail::monotonicNowNs() - tPlan0 ) * 1e-6;

		if ( stats.totalNodes == 0u ) {
			stats.totalMs = static_cast<double>( detail::monotonicNowNs() - tStartAll ) * 1e-6;
			return dagOk<BuildStats>( std::move( stats ) );
		}

		// Resolve default session toolchain digest once (revalidated via fast stat() in process cache).
		const Digest256 defaultToolchainDigest =
			anyToolchainNode ? resolveToolchainSnapshot().digest : Digest256{};

		// Pre-hash all initial-ready (indeg == 0) static source inputs in ONE parallel batch upfront.
		const uint64_t tExec0 = detail::monotonicNowNs();
		std::atomic<uint64_t> totalHashNs{ 0u };
		std::shared_mutex runInputsMu;
		engine::core::FlatHashMap<std::string, FileStatEntry> runInputEntries;
		{
			const uint64_t th0 = detail::monotonicNowNs();
			std::vector<std::pair<std::string, std::filesystem::path>> initInputs;
			engine::core::FlatHashSet<std::string> initQueued;
			for ( const uint32_t idx : topoIdx ) {
				if ( !active[idx] || indeg[idx] != 0u )
					continue;
				for ( const auto& inp : nodes_[idx].inputFiles ) {
					const std::filesystem::path absP = resolveRepoPath( inp );
					std::string key = makeCacheKey( absP );
					if ( !producedOutputKeys.contains( key ) && initQueued.insert( key ) )
						initInputs.emplace_back( std::move( key ), absP );
				}
			}
			if ( !initInputs.empty() ) {
				auto batchRes = statCache_.hashFilesCachedBatch( initInputs, cfg_.maxHashThreads );
				if ( !batchRes ) {
					totalHashNs.fetch_add( detail::monotonicNowNs() - th0, std::memory_order_relaxed );
					return dagErr<BuildStats>( std::move( batchRes ).error() );
				}
				auto& hashed = batchRes.value();
				runInputEntries.reserve( initInputs.size() * 2u + 16u );
				for ( size_t k = 0u; k < initInputs.size(); ++k )
					runInputEntries.insert_or_assign( initInputs[k].first, std::move( hashed[k] ) );
			}
			totalHashNs.fetch_add( detail::monotonicNowNs() - th0, std::memory_order_relaxed );
		}

		std::vector<Digest256> outputDigests( nNodes );
		std::vector<Digest256> actionKeys( nNodes );
		std::vector<uint8_t> nodeExecutedThisRun( nNodes, 0u );
		std::vector<uint8_t> nodeOutputUnchanged( nNodes, 0u );
		std::vector<uint8_t> nodeEarlyCutoffPropagated( nNodes, 0u );
		std::vector<uint32_t> nodeCloneCounts( nNodes, 0u );
		std::vector<DagNodeResult> resultsByIndex( nNodes );
		std::vector<std::optional<DagError>> nodeErrors( nNodes );

		TwoPhaseJobLock jobLock;
		std::mutex jobLockMu;
		std::atomic<bool> lockAcquiredFlag{ false };
		std::mutex volMu;
		std::shared_mutex casInProcMu;
		NegativeLstatCache lstatCache;

		auto workspaceMatchesArtifact = [&]( const std::filesystem::path& absPath,
											 const OutputArtifactRef& expected ) -> bool {
			auto stRes = statCache_.hashFileCachedWithStat( absPath, makeCacheKey( absPath ) );
			if ( !stRes )
				return false;
			const uint32_t expectedWritable = ( expected.modeBits & 0777u ) | 0200u;
			const uint32_t actualMode = stRes.value().modeBits & 0777u;
			const bool modeOk =
				( actualMode == ( expected.modeBits & 0777u ) ) || ( actualMode == expectedWritable );
			return modeOk && stRes.value().sizeBytes == expected.sizeBytes &&
				   stRes.value().contentDigest == expected.blobDigest;
		};

		auto invalidateNodeOutputsInLstat = [&]( const DagNodeSpec& node,
												 const std::filesystem::path& absDepfile ) {
			for ( const auto& of : node.outputFiles )
				lstatCache.invalidate( resolveRepoPath( of ).lexically_normal().generic_string() );
			if ( !absDepfile.empty() )
				lstatCache.invalidate( absDepfile.lexically_normal().generic_string() );
		};

		auto resolveNodeInputs = [&]( uint32_t idx,
									  std::vector<FileStatEntry>& outEntries ) -> DagResult<engine::fx::Unit> {
			const DagNodeSpec& node = nodes_[idx];
			const size_t nIn = node.inputFiles.size();
			outEntries.resize( nIn );
			if ( nIn == 0u )
				return dagOk<engine::fx::Unit>( engine::fx::Unit{} );

			const uint64_t th0 = detail::monotonicNowNs();
			std::vector<std::string> keys( nIn );
			std::vector<std::filesystem::path> absPaths( nIn );
			std::vector<uint8_t> isGenerated( nIn, 0u );
			std::vector<size_t> missingIdxs;
			missingIdxs.reserve( nIn );

			for ( size_t i = 0u; i < nIn; ++i ) {
				absPaths[i] = resolveRepoPath( node.inputFiles[i] );
				keys[i] = makeCacheKey( absPaths[i] );
				if ( producedOutputKeys.contains( keys[i] ) )
					isGenerated[i] = 1u;
			}
			{
				std::shared_lock rl( runInputsMu );
				for ( size_t i = 0u; i < nIn; ++i ) {
					if ( isGenerated[i] == 0u ) {
						if ( const FileStatEntry* e = runInputEntries.findPtr( keys[i] ) ) {
							outEntries[i] = *e;
							continue;
						}
					}
					missingIdxs.push_back( i );
				}
			}

			if ( !missingIdxs.empty() ) {
				if ( missingIdxs.size() >= 16u ) {
					std::vector<std::pair<std::string, std::filesystem::path>> batchItems;
					batchItems.reserve( missingIdxs.size() );
					for ( const size_t i : missingIdxs )
						batchItems.emplace_back( keys[i], absPaths[i] );
					auto batchRes = statCache_.hashFilesCachedBatch( batchItems, cfg_.maxHashThreads );
					if ( !batchRes ) {
						totalHashNs.fetch_add( detail::monotonicNowNs() - th0, std::memory_order_relaxed );
						return dagErr<engine::fx::Unit>( std::move( batchRes ).error() );
					}
					auto& vals = batchRes.value();
					for ( size_t k = 0u; k < missingIdxs.size(); ++k )
						outEntries[missingIdxs[k]] = std::move( vals[k] );
				} else {
					for ( const size_t i : missingIdxs ) {
						auto r = statCache_.hashFileCachedWithStat( absPaths[i], keys[i] );
						if ( !r ) {
							totalHashNs.fetch_add( detail::monotonicNowNs() - th0, std::memory_order_relaxed );
							return dagErr<engine::fx::Unit>( std::move( r ).error() );
						}
						outEntries[i] = std::move( r ).value();
					}
				}
				std::unique_lock wl( runInputsMu );
				for ( const size_t i : missingIdxs ) {
					if ( isGenerated[i] == 0u )
						runInputEntries.insert_or_assign( keys[i], outEntries[i] );
				}
			}

			totalHashNs.fetch_add( detail::monotonicNowNs() - th0, std::memory_order_relaxed );
			return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
		};

		auto executeOneNode = [&]( uint32_t idx ) noexcept -> bool {
			try {
				const DagNodeSpec& node = nodes_[idx];

				// 1. Resolve & hash declared inputs (post-producer for generated files).
				std::vector<FileStatEntry> nodeInputEntries;
				if ( auto inRes = resolveNodeInputs( idx, nodeInputEntries ); !inRes ) {
					DagNodeResult nr{};
					nr.id = node.id;
					nr.kind = node.kind;
					resultsByIndex[idx] = std::move( nr );
					nodeErrors[idx] = std::move( inRes ).error();
					return false;
				}

				// 2. Collect completed upstream dependency digests & early-cutoff flags.
				std::vector<Digest256> upstreamDepDigests;
				std::vector<uint8_t> upstreamUsedCutoff;
				upstreamDepDigests.reserve( node.deps.size() );
				upstreamUsedCutoff.reserve( node.deps.size() );
				bool upstreamExecutedWithSameOutput = false;
				for ( const auto& depId : node.deps ) {
					const uint32_t depIdx = *nodeIndexById_.findPtr( depId );
					const bool useCutoff =
						cfg_.enableEarlyCutoff && nodes_[depIdx].allowEarlyCutoff && node.allowEarlyCutoff;
					upstreamUsedCutoff.push_back( useCutoff ? 1u : 0u );
					upstreamDepDigests.push_back( useCutoff ? outputDigests[depIdx] : actionKeys[depIdx] );
					if ( useCutoff &&
						 ( ( nodeExecutedThisRun[depIdx] != 0u && nodeOutputUnchanged[depIdx] != 0u ) ||
						   nodeEarlyCutoffPropagated[depIdx] != 0u ) ) {
						upstreamExecutedWithSameOutput = true;
					}
				}

				const Digest256 nodeTcDigest =
					( !isToolchainNode( node ) )
						? Digest256{}
						: ( node.env.empty() ? defaultToolchainDigest
											 : resolveToolchainSnapshot( node.env ).digest );

				const Digest256 baseKey = computeNodeBaseKey( node, nodeInputEntries, upstreamDepDigests,
															  upstreamUsedCutoff, nodeTcDigest );

				// 3. Parallel lock-free ActionCache lookup & O(1) APFS clonefile CAS materialization.
				bool isHit = false;
				ActionCacheRecord hitRec{};
				if ( auto cachedOpt = actionCache_.findByBaseKey( baseKey ); cachedOpt.has_value() ) {
					const auto& rec = *cachedOpt;
					const bool depfileRequirementSatisfied =
						node.depfilePath.empty() ||
						( !rec.discoveredDeps.empty() && rec.depfileArtifact.has_value() );
					if ( depfileRequirementSatisfied ) {
						auto fullKeyRes = computeFullActionKeyWithDeps( baseKey, rec.discoveredDeps,
																		rec.negativeDeps, &lstatCache );
						if ( fullKeyRes && fullKeyRes.value() == rec.actionKey ) {
							bool allBlobsPresent = true;
							for ( const auto& o : rec.outputs ) {
								if ( !cas_.hasBlob( o.blobDigest ) ) {
									allBlobsPresent = false;
									break;
								}
							}
							if ( allBlobsPresent && rec.depfileArtifact.has_value() &&
								 !cas_.hasBlob( rec.depfileArtifact->blobDigest ) ) {
								allBlobsPresent = false;
							}
							if ( allBlobsPresent ) {
								isHit = true;
								hitRec = rec;
							}
						}
					}
				}

				if ( isHit ) {
					bool anyCloned = false;
					uint32_t localClones = 0u;
					uint64_t restoredBytes = 0u;
					bool restoreOk = true;
					const std::filesystem::path absDepPath =
						node.depfilePath.empty() ? std::filesystem::path{} : resolveNodeDepfilePath( node );

					{
						// Phase 1 CAS materialization stays free of TwoPhaseJobLock; acquire shared
						// CAS lock ONCE across this node's restores so workers scale linearly!
						std::shared_lock inProcCas( casInProcMu );
						auto sharedCasLk = cas_.acquireSharedLock();
						if ( !sharedCasLk ) {
							restoreOk = false;
						} else {
							for ( const auto& o : hitRec.outputs ) {
								const std::filesystem::path absOut = resolveRepoPath( o.relPath );
								if ( workspaceMatchesArtifact( absOut, o ) )
									continue;
								bool cloned = false;
								auto st = cas_.restoreToPath( o.blobDigest, absOut, o.modeBits, &cloned,
															  o.sizeBytes, false, true );
								if ( !st ) {
									restoreOk = false;
									break;
								}
								if ( cloned ) {
									anyCloned = true;
									++localClones;
								}
								restoredBytes += o.sizeBytes;
							}
							if ( restoreOk && !absDepPath.empty() && hitRec.depfileArtifact.has_value() ) {
								if ( !workspaceMatchesArtifact( absDepPath, *hitRec.depfileArtifact ) ) {
									auto dfSt = cas_.restoreToPath( hitRec.depfileArtifact->blobDigest,
																	absDepPath, hitRec.depfileArtifact->modeBits,
																	nullptr, hitRec.depfileArtifact->sizeBytes,
																	false, true );
									if ( !dfSt )
										restoreOk = false;
								}
							}
						}
					}

					if ( restoreOk ) {
						invalidateNodeOutputsInLstat( node, absDepPath );
						outputDigests[idx] = hitRec.outputContentDigest;
						actionKeys[idx] = hitRec.actionKey;
						if ( !hitRec.discoveredDeps.empty() )
							actionCache_.recordNodeDeps( node.id, hitRec.discoveredDeps );
						actionCache_.recordNodeNegativeDeps( node.id, hitRec.negativeDeps );
						nodeCloneCounts[idx] = localClones;

						const bool earlyCutoff =
							cfg_.enableEarlyCutoff && node.allowEarlyCutoff && upstreamExecutedWithSameOutput;
						if ( earlyCutoff )
							nodeEarlyCutoffPropagated[idx] = 1u;

						DagNodeResult nr{};
						nr.id = node.id;
						nr.kind = node.kind;
						nr.actionKey = hitRec.actionKey;
						nr.outputContentDigest = hitRec.outputContentDigest;
						nr.cacheHit = true;
						nr.earlyCutoffSkip = earlyCutoff;
						nr.executed = false;
						nr.cachePublished = false;
						nr.clonefileRestored = anyCloned;
						nr.bytesRestored = restoredBytes;
						nr.exitCode = hitRec.exitCode;
						resultsByIndex[idx] = std::move( nr );
						return true;
					}
				}

				// 4. Phase 2 lazy TwoPhaseJobLock acquisition ONLY on cache miss needing compile/GPU lock.
				if ( node.requiresGpuOrCompileLock && cfg_.enableTwoPhaseFlock &&
					 !lockAcquiredFlag.load( std::memory_order_acquire ) ) {
					std::lock_guard lk( jobLockMu );
					if ( !jobLock.isHeld() ) {
						const std::filesystem::path lockPath = resolveRepoPath( cfg_.jobLockRelPath );
						auto lRes = jobLock.acquire( lockPath );
						if ( !lRes ) {
							DagNodeResult nr{};
							nr.id = node.id;
							nr.kind = node.kind;
							resultsByIndex[idx] = std::move( nr );
							nodeErrors[idx] = std::move( lRes ).error();
							return false;
						}
						lockAcquiredFlag.store( true, std::memory_order_release );
					}
				}

				if ( node.cacheVolume.has_value() && isVolumeEnabled( *node.cacheVolume ) ) {
					std::lock_guard lk( volMu );
					(void)volumes_.ensureVolume( *node.cacheVolume );
				}

				// 5. Execute build action (in-process or external process).
				std::error_code ec;
				for ( const auto& of : node.outputFiles ) {
					const auto absOut = resolveRepoPath( of );
					if ( absOut.has_parent_path() )
						std::filesystem::create_directories( absOut.parent_path(), ec );
				}
				const std::filesystem::path absDepfilePath =
					node.depfilePath.empty() ? std::filesystem::path{} : resolveNodeDepfilePath( node );
				if ( !absDepfilePath.empty() ) {
					if ( absDepfilePath.has_parent_path() )
						std::filesystem::create_directories( absDepfilePath.parent_path(), ec );
					// Remove any stale pre-existing depfile so missing compiler depfile is never masked!
					std::filesystem::remove( absDepfilePath, ec );
				}

				const struct timespec startRealtime = detail::realtimeNowTimespec();
				const uint64_t nt0 = detail::monotonicNowNs();
				ProcessResult proc{};
				uint64_t durationUs = 0u;
				bool execOk = false;
				DagError execErr{};

				if ( node.inProcessFn ) {
					DagExecutionContext ctx{};
					ctx.repoRoot = repoRoot_;
					ctx.nodeId = node.id;
					ctx.config = &cfg_;
					if ( !node.outputFiles.empty() )
						ctx.nodeOutputDir = resolveRepoPath( node.outputFiles.front() ).parent_path();
					auto fnRes = node.inProcessFn( ctx );
					durationUs = ( detail::monotonicNowNs() - nt0 ) / 1000ull;
					if ( fnRes ) {
						execOk = true;
					} else {
						execErr = std::move( fnRes ).error();
					}
				} else {
					const std::filesystem::path cwd = resolveNodeCwd( node );
					const int lockFd =
						lockAcquiredFlag.load( std::memory_order_acquire ) ? jobLock.rawFd() : -1;
					auto procRes = ProcessRunner::run( node.argv, cwd, node.env, cfg_.processTimeoutMs, lockFd );
					durationUs = ( detail::monotonicNowNs() - nt0 ) / 1000ull;
					if ( !procRes ) {
						execErr = std::move( procRes ).error();
					} else {
						proc = std::move( procRes ).value();
						if ( proc.exitCode != 0 ) {
							execErr = DagError{ DagStatus::ExecutionFailed, node.id,
												proc.stderrText.empty() ? proc.stdoutText : proc.stderrText,
												proc.exitCode };
						} else {
							execOk = true;
						}
					}
				}

				DagNodeResult nr{};
				nr.id = node.id;
				nr.kind = node.kind;
				nr.executed = true;
				nr.durationUs = durationUs;
				nr.peakRssBytes = proc.peakRssBytes;
				nr.exitCode = proc.exitCode;
				nr.stdoutLog = proc.stdoutText;
				nr.stderrLog = proc.stderrText;

				if ( !execOk ) {
					resultsByIndex[idx] = std::move( nr );
					nodeErrors[idx] = std::move( execErr );
					return false;
				}

				nodeExecutedThisRun[idx] = 1u;
				invalidateNodeOutputsInLstat( node, absDepfilePath );

				// 6. Parallel post-compile depfile parsing, single-pass header stat/hash (0 duplicate stat!),
				//    deduplicated negative-shadow lstat, mid-compile mutation guard, and off-lock CAS staging!
				const std::filesystem::path actionCwd = resolveNodeCwd( node );
				std::vector<std::string> discoveredDeps;
				std::vector<std::filesystem::path> discoveredAbsPaths;
				std::vector<std::string> negativeDeps;

				if ( !absDepfilePath.empty() ) {
					auto parsed = DepfileParser::parseFile( absDepfilePath );
					if ( !parsed ) {
						nodeErrors[idx] =
							DagError{ DagStatus::ValidationFailed, node.id,
									  "declared depfile missing or malformed (" + absDepfilePath.string() +
										  "): " + parsed.error().message,
									  0 };
						resultsByIndex[idx] = std::move( nr );
						return false;
					}
					if ( parsed.value().dependencies.empty() ) {
						nodeErrors[idx] =
							DagError{ DagStatus::ValidationFailed, node.id,
									  "declared depfile produced zero prerequisites: " + absDepfilePath.string(),
									  0 };
						resultsByIndex[idx] = std::move( nr );
						return false;
					}
					std::vector<std::pair<std::string, std::filesystem::path>> depPairs;
					depPairs.reserve( parsed.value().dependencies.size() );
					for ( const auto& d : parsed.value().dependencies ) {
						const std::filesystem::path absD = resolveDepEntryPath( d, actionCwd );
						depPairs.emplace_back( makeCacheKey( absD ), absD );
					}
					std::sort( depPairs.begin(), depPairs.end(),
							   []( const auto& a, const auto& b ) { return a.first < b.first; } );
					depPairs.erase(
						std::unique( depPairs.begin(), depPairs.end(),
									 []( const auto& a, const auto& b ) { return a.first == b.first; } ),
						depPairs.end() );
					discoveredDeps.reserve( depPairs.size() );
					discoveredAbsPaths.reserve( depPairs.size() );
					for ( auto& dp : depPairs ) {
						discoveredDeps.push_back( std::move( dp.first ) );
						discoveredAbsPaths.push_back( std::move( dp.second ) );
					}
				}

				auto statMatchesEntry = []( const FileStatEntry& pre,
											const Sha256::FileStatSnapshot& cur ) noexcept -> bool {
					return pre.dev == cur.dev && pre.inode == cur.inode && pre.mtimeSec == cur.mtimeSec &&
						   pre.mtimeNsec == cur.mtimeNsec && pre.ctimeSec == cur.ctimeSec &&
						   pre.ctimeNsec == cur.ctimeNsec && pre.birthtimeSec == cur.birthtimeSec &&
						   pre.birthtimeNsec == cur.birthtimeNsec && pre.sizeBytes == cur.sizeBytes &&
						   pre.modeBits == cur.modeBits;
				};
				auto checkDeclaredInputUnchanged = [&]( size_t ii ) -> bool {
					const std::filesystem::path absIn = resolveRepoPath( node.inputFiles[ii] );
					struct stat stNow{};
					if ( ::stat( absIn.c_str(), &stNow ) != 0 || !S_ISREG( stNow.st_mode ) ||
						 detail::isTimespecAtOrAfter( stNow.st_mtimespec, startRealtime ) ||
						 detail::isTimespecAtOrAfter( stNow.st_ctimespec, startRealtime ) ) {
						return false;
					}
					const Sha256::FileStatSnapshot curSnap = Sha256::snapshotFromStat( stNow );
					if ( statMatchesEntry( nodeInputEntries[ii], curSnap ) )
						return true;
					Sha256::FileStatSnapshot postSnap{};
					auto postHash = Sha256::hashFileWithStat( absIn, &postSnap );
					return bool( postHash ) && postHash.value() == nodeInputEntries[ii].contentDigest &&
						   postSnap.modeBits == nodeInputEntries[ii].modeBits;
				};

				bool mutatedDuringExec = false;
				for ( size_t ii = 0u; ii < node.inputFiles.size(); ++ii ) {
					if ( !checkDeclaredInputUnchanged( ii ) ) {
						mutatedDuringExec = true;
						break;
					}
				}

				// Single-pass discovered dependency existence check + mutation guard + stat-cache lookup/hash!
				// Eliminates the duplicate per-header stat(2) syscall completely.
				Sha256 fullKeyHasher;
				fullKeyHasher.updateString( "ORRA_DAG_FULLKEY_V2" );
				fullKeyHasher.updateDigest( baseKey );
				fullKeyHasher.updateU64( discoveredDeps.size() );
				std::vector<FileStatEntry> newStatEntries;

				for ( size_t di = 0u; di < discoveredDeps.size(); ++di ) {
					const std::string& depKey = discoveredDeps[di];
					const std::filesystem::path& absD = discoveredAbsPaths[di];
					struct stat stNow{};
					if ( ::stat( absD.c_str(), &stNow ) != 0 || !S_ISREG( stNow.st_mode ) ) {
						nodeErrors[idx] =
							DagError{ DagStatus::ValidationFailed, node.id,
									  "depfile prerequisite missing or unreadable: " + absD.string(), 0 };
						resultsByIndex[idx] = std::move( nr );
						return false;
					}
					if ( mutatedDuringExec )
						continue;
					if ( detail::isTimespecAtOrAfter( stNow.st_mtimespec, startRealtime ) ||
						 detail::isTimespecAtOrAfter( stNow.st_ctimespec, startRealtime ) ) {
						mutatedDuringExec = true;
						continue;
					}
					const Sha256::FileStatSnapshot curSnap = Sha256::snapshotFromStat( stNow );
					if ( auto cachedDigest = statCache_.lookupIfUnchanged( depKey, curSnap );
						 cachedDigest.has_value() ) {
						fullKeyHasher.updateString( depKey );
						fullKeyHasher.updateDigest( *cachedDigest );
						fullKeyHasher.updateU32( curSnap.modeBits );
						continue;
					}
					Sha256::FileStatSnapshot depSnap{};
					auto depHash = Sha256::hashFileWithStat( absD, &depSnap );
					const struct timespec depMt{ static_cast<time_t>( depSnap.mtimeSec ),
												 static_cast<long>( depSnap.mtimeNsec ) };
					const struct timespec depCt{ static_cast<time_t>( depSnap.ctimeSec ),
												 static_cast<long>( depSnap.ctimeNsec ) };
					if ( !depHash || detail::isTimespecAtOrAfter( depMt, startRealtime ) ||
						 detail::isTimespecAtOrAfter( depCt, startRealtime ) ) {
						mutatedDuringExec = true;
						continue;
					}
					const struct timespec postDepTs = detail::realtimeNowTimespec();
					if ( !detail::isTimestampAtOrAfter( depSnap.mtimeSec, depSnap.mtimeNsec, postDepTs ) &&
						 !detail::isTimestampAtOrAfter( depSnap.ctimeSec, depSnap.ctimeNsec, postDepTs ) ) {
						FileStatEntry entry{};
						entry.relPath = depKey;
						entry.dev = depSnap.dev;
						entry.inode = depSnap.inode;
						entry.mtimeSec = depSnap.mtimeSec;
						entry.mtimeNsec = depSnap.mtimeNsec;
						entry.ctimeSec = depSnap.ctimeSec;
						entry.ctimeNsec = depSnap.ctimeNsec;
						entry.birthtimeSec = depSnap.birthtimeSec;
						entry.birthtimeNsec = depSnap.birthtimeNsec;
						entry.sizeBytes = depSnap.sizeBytes;
						entry.modeBits = depSnap.modeBits;
						entry.contentDigest = depHash.value();
						newStatEntries.push_back( std::move( entry ) );
					}
					fullKeyHasher.updateString( depKey );
					fullKeyHasher.updateDigest( depHash.value() );
					fullKeyHasher.updateU32( depSnap.modeBits );
				}

				if ( !newStatEntries.empty() )
					statCache_.upsertBatch( std::move( newStatEntries ) );

				if ( !mutatedDuringExec && !discoveredDeps.empty() ) {
					negativeDeps = computeNegativeShadowDeps( node, actionCwd, discoveredDeps, &lstatCache );
				}
				fullKeyHasher.updateU64( negativeDeps.size() );
				if ( !mutatedDuringExec ) {
					for ( const auto& negKey : negativeDeps )
						fullKeyHasher.updateString( negKey );
				}

				const Digest256 stdoutDigest = Sha256::hashString( proc.stdoutText );

				if ( mutatedDuringExec ) {
					// Inputs changed mid-execution: DO NOT publish blobs to CAS or record into ActionCache!
					std::vector<OutputArtifactRef> uncachedOutputs;
					uncachedOutputs.reserve( node.outputFiles.size() );
					for ( const auto& of : node.outputFiles ) {
						const std::filesystem::path absOut = resolveRepoPath( of );
						Sha256::FileStatSnapshot outSnap{};
						auto h = Sha256::hashFileWithStat( absOut, &outSnap );
						if ( !h ) {
							nodeErrors[idx] = std::move( h ).error();
							resultsByIndex[idx] = std::move( nr );
							return false;
						}
						uncachedOutputs.push_back( OutputArtifactRef{ makeCacheKey( absOut ), h.value(),
																	  outSnap.sizeBytes, outSnap.modeBits } );
					}
					const Digest256 outDigest =
						computeOutputContentDigest( node.id, proc.exitCode, stdoutDigest, uncachedOutputs );
					const Digest256 ephemeralKey = Sha256::hashString(
						"UNCACHED|" + node.id + "|" + std::to_string( detail::monotonicNowNs() ) + "|" +
						std::to_string( detail::nextTempSeq() ) );
					actionCache_.clearNodeLastOutput( node.id );
					outputDigests[idx] = outDigest;
					actionKeys[idx] = ephemeralKey;
					nr.actionKey = ephemeralKey;
					nr.outputContentDigest = outDigest;
					nr.cachePublished = false;
					resultsByIndex[idx] = std::move( nr );
					return true;
				}

				const Digest256 fullKey = fullKeyHasher.finish();

				// Stage all outputs & depfile into cas/tmp/ OFF-LOCK in parallel (clone + SHA-256 + sync).
				std::vector<ContentAddressedStore::StagedBlob> stagedOutputs;
				stagedOutputs.reserve( node.outputFiles.size() );
				for ( const auto& of : node.outputFiles ) {
					const std::filesystem::path absOut = resolveRepoPath( of );
					auto stRes = cas_.stageFile( absOut, makeCacheKey( absOut ) );
					if ( !stRes ) {
						nodeErrors[idx] = std::move( stRes ).error();
						resultsByIndex[idx] = std::move( nr );
						return false;
					}
					stagedOutputs.push_back( std::move( stRes ).value() );
				}
				std::optional<ContentAddressedStore::StagedBlob> stagedDepfile;
				if ( !absDepfilePath.empty() ) {
					auto dfSt = cas_.stageFile( absDepfilePath, makeCacheKey( absDepfilePath ) );
					if ( !dfSt ) {
						nodeErrors[idx] = std::move( dfSt ).error();
						resultsByIndex[idx] = std::move( nr );
						return false;
					}
					stagedDepfile.emplace( std::move( dfSt ).value() );
				}

				// Brief exclusive CAS lock ONLY for atomic RENAME_EXCL publish!
				std::vector<OutputArtifactRef> committedOutputs;
				committedOutputs.reserve( stagedOutputs.size() );
				std::optional<OutputArtifactRef> depfileRef;
				{
					std::unique_lock inProcCas( casInProcMu );
					auto casExcl = cas_.acquireExclusiveLock();
					if ( !casExcl ) {
						nodeErrors[idx] = std::move( casExcl ).error();
						resultsByIndex[idx] = std::move( nr );
						return false;
					}
					for ( auto& sb : stagedOutputs ) {
						auto pubRes = cas_.publishStagedBlob( sb, true );
						if ( !pubRes ) {
							nodeErrors[idx] = std::move( pubRes ).error();
							resultsByIndex[idx] = std::move( nr );
							return false;
						}
						committedOutputs.push_back( std::move( pubRes ).value() );
					}
					if ( stagedDepfile.has_value() ) {
						auto pubDf = cas_.publishStagedBlob( *stagedDepfile, true );
						if ( !pubDf ) {
							nodeErrors[idx] = std::move( pubDf ).error();
							resultsByIndex[idx] = std::move( nr );
							return false;
						}
						depfileRef = std::move( pubDf ).value();
					}
				}

				const Digest256 outDigest =
					computeOutputContentDigest( node.id, proc.exitCode, stdoutDigest, committedOutputs );
				outputDigests[idx] = outDigest;
				actionKeys[idx] = fullKey;

				if ( node.allowEarlyCutoff && cfg_.enableEarlyCutoff ) {
					if ( auto prev = actionCache_.previousNodeOutputDigest( node.id );
						 prev.has_value() && *prev == outDigest ) {
						nodeOutputUnchanged[idx] = 1u;
					}
				}

				ActionCacheRecord rec{};
				rec.baseKey = baseKey;
				rec.actionKey = fullKey;
				rec.outputContentDigest = outDigest;
				rec.outputs = std::move( committedOutputs );
				rec.discoveredDeps = std::move( discoveredDeps );
				rec.negativeDeps = std::move( negativeDeps );
				rec.depfileArtifact = std::move( depfileRef );
				rec.exitCode = proc.exitCode;
				rec.durationUs = durationUs;
				rec.timestampUtc = detail::nowUtcSeconds();
				rec.stdoutDigest = stdoutDigest;
				actionCache_.put( node.id, std::move( rec ) );

				nr.actionKey = fullKey;
				nr.outputContentDigest = outDigest;
				nr.cachePublished = true;
				resultsByIndex[idx] = std::move( nr );
				return true;
			} catch ( const std::exception& ex ) {
				nodeErrors[idx] = DagError{ DagStatus::ExecutionFailed, nodes_[idx].id, ex.what(), 0 };
				return false;
			} catch ( ... ) {
				nodeErrors[idx] =
					DagError{ DagStatus::ExecutionFailed, nodes_[idx].id, "unknown exception in DAG node", 0 };
				return false;
			}
		};

		// Dynamic indeg[v] == 0 ready-queue DAG executor (deterministic topoRank min-heap priority!).
		auto readyCmp = [&]( uint32_t a, uint32_t b ) noexcept { return topoRank[a] > topoRank[b]; };
		std::priority_queue<uint32_t, std::vector<uint32_t>, decltype( readyCmp )> readyQ( readyCmp );
		for ( const uint32_t idx : topoIdx ) {
			if ( active[idx] && indeg[idx] == 0u )
				readyQ.push( idx );
		}

		std::mutex qMutex;
		std::condition_variable qCv;
		uint32_t activeRunning = 0u;
		uint32_t remainingNodes = stats.totalNodes;
		bool failed = false;
		bool yieldForSerialInProcess = false;

		while ( !failed && remainingNodes > 0u ) {
			if ( readyQ.empty() )
				break;
			// Serial articulation / maxParallelJobs == 1 fast path: run directly on caller thread with
			// ZERO leased AllCoreTeam workers so nested 18-core fan-outs (e.g. prewarmBatchCompute) run
			// at full roofline parallelism!
			if ( cfg_.maxParallelJobs <= 1u || readyQ.size() == 1u ) {
				const uint32_t idx = readyQ.top();
				readyQ.pop();
				const bool ok = executeOneNode( idx );
				--remainingNodes;
				if ( !ok ) {
					failed = true;
					break;
				}
				for ( const uint32_t v : revAdj[idx] ) {
					if ( active[v] && --indeg[v] == 0u )
						readyQ.push( v );
				}
				continue;
			}

			yieldForSerialInProcess = false;
			const uint32_t workersToLease =
				std::min<uint32_t>( cfg_.maxParallelJobs, remainingNodes );
			engine::core::allCoreTeam().run( workersToLease, [&]( uint32_t, uint32_t ) {
				for ( ;; ) {
					uint32_t idx = UINT32_MAX;
					{
						std::unique_lock lock( qMutex );
						qCv.wait( lock, [&] {
							if ( failed || remainingNodes == 0u || yieldForSerialInProcess )
								return true;
							if ( !readyQ.empty() ) {
								if ( activeRunning == 0u && readyQ.size() == 1u &&
									 nodes_[readyQ.top()].inProcessFn != nullptr ) {
									yieldForSerialInProcess = true;
								}
								return true;
							}
							return activeRunning == 0u;
						} );
						if ( failed || remainingNodes == 0u || yieldForSerialInProcess || readyQ.empty() ) {
							lock.unlock();
							qCv.notify_all();
							return;
						}
						idx = readyQ.top();
						readyQ.pop();
						++activeRunning;
					}

					const bool ok = executeOneNode( idx );

					{
						std::lock_guard lock( qMutex );
						--activeRunning;
						--remainingNodes;
						if ( !ok ) {
							failed = true;
						} else {
							for ( const uint32_t v : revAdj[idx] ) {
								if ( active[v] && --indeg[v] == 0u )
									readyQ.push( v );
							}
							if ( activeRunning == 0u && readyQ.size() == 1u &&
								 nodes_[readyQ.top()].inProcessFn != nullptr ) {
								yieldForSerialInProcess = true;
							}
						}
					}
					qCv.notify_all();
				}
			} );
		}

		// Deterministic topo-order reduction of stats, nodeResults, and firstFailure.
		DagError firstFailure{};
		bool anyFailed = false;
		stats.lockAcquired = lockAcquiredFlag.load( std::memory_order_acquire );
		for ( const uint32_t idx : topoIdx ) {
			if ( !active[idx] )
				continue;
			if ( nodeErrors[idx].has_value() ) {
				++stats.failedNodes;
				if ( !anyFailed ) {
					anyFailed = true;
					firstFailure = std::move( *nodeErrors[idx] );
				}
			}
			if ( !resultsByIndex[idx].id.empty() ) {
				const auto& nr = resultsByIndex[idx];
				if ( nr.cacheHit ) {
					++stats.casHits;
					if ( nr.earlyCutoffSkip )
						++stats.earlyCutoffSkips;
					stats.bytesRestored += nr.bytesRestored;
					stats.clonefileRestores += nodeCloneCounts[idx];
				} else if ( nr.executed && !nodeErrors[idx].has_value() ) {
					++stats.executedNodes;
				}
				stats.nodeResults.push_back( std::move( resultsByIndex[idx] ) );
			}
		}

		// Persist dirty indexes BEFORE stopping totalMs so wall-clock timings reflect full invocation cost.
		auto statSaveRes = statCache_.saveIfDirty();
		auto actionSaveRes = actionCache_.saveIfDirty();
		if ( !statSaveRes ) {
			if ( !anyFailed ) {
				anyFailed = true;
				firstFailure = std::move( statSaveRes ).error();
			} else {
				firstFailure.message += "; stat cache persistence failed: " + statSaveRes.error().format();
			}
		}
		if ( !actionSaveRes ) {
			if ( !anyFailed ) {
				anyFailed = true;
				firstFailure = std::move( actionSaveRes ).error();
			} else {
				firstFailure.message += "; action cache persistence failed: " + actionSaveRes.error().format();
			}
		}

		stats.hashPhaseMs = static_cast<double>( totalHashNs.load( std::memory_order_relaxed ) ) * 1e-6;
		stats.execPhaseMs = static_cast<double>( detail::monotonicNowNs() - tExec0 ) * 1e-6;
		stats.totalMs = static_cast<double>( detail::monotonicNowNs() - tStartAll ) * 1e-6;

		if ( anyFailed )
			return dagErr<BuildStats>( std::move( firstFailure ) );
		return dagOk<BuildStats>( std::move( stats ) );
	}

	// ========================================================================
	// Incremental Engine PCH Builder (Dagger engine_pch CacheVolume)
	// ========================================================================
	[[nodiscard]] DagResult<std::filesystem::path>
	buildOrReuseEnginePch( const std::filesystem::path& umbrellaHeader,
						   const std::vector<std::filesystem::path>& includeDirs,
						   const std::vector<std::string>& extraFlags = {} ) {
		std::filesystem::path pchDir;
		if ( cfg_.enablePchVolume ) {
			auto pchVol = volumes_.ensureVolume( CacheVolumeKind::EnginePch );
			if ( !pchVol )
				return dagErr<std::filesystem::path>( std::move( pchVol ).error() );
			pchDir = pchVol.value();
		} else {
			pchDir = resolveRepoPath( cfg_.volumesRootRelPath ) / "_ephemeral_pch";
			std::error_code ec;
			std::filesystem::create_directories( pchDir, ec );
		}

		std::filesystem::path modDir;
		if ( cfg_.enableClangModulesVolume ) {
			auto modVol = volumes_.ensureVolume( CacheVolumeKind::ClangModules );
			if ( !modVol )
				return dagErr<std::filesystem::path>( std::move( modVol ).error() );
			modDir = modVol.value();
		}

		Sha256 kh;
		kh.updateString( "ORRA_PCH_V2" );
		kh.updateString( umbrellaHeader.generic_string() );
		kh.updateString( cfg_.defaultCxxStd );
		kh.updateString( cfg_.defaultOptFlag );
		kh.updateDigest( toolchainDigest() );
		for ( const auto& inc : includeDirs )
			kh.updateString( inc.generic_string() );
		for ( const auto& fl : extraFlags )
			kh.updateString( fl );
		const std::string pchTag = kh.finish().shortHex( 16u );

		const std::filesystem::path pchOut = pchDir / ( "OrraEngine_" + pchTag + ".pch" );
		const std::filesystem::path depOut = pchDir / ( "OrraEngine_" + pchTag + ".d" );

		DagNodeSpec pchNode{};
		pchNode.id = "pch:" + pchTag;
		pchNode.kind = NodeKind::Pch;
		pchNode.inputFiles = { umbrellaHeader };
		pchNode.outputFiles = { pchOut };
		pchNode.depfilePath = depOut;
		pchNode.requiresGpuOrCompileLock = true;
		if ( cfg_.enablePchVolume )
			pchNode.cacheVolume = CacheVolumeKind::EnginePch;
		pchNode.toolFingerprint = cfg_.compilerPath + "|pch|" + cfg_.defaultCxxStd + "|" + cfg_.defaultOptFlag;

		pchNode.argv = clangxxBaseArgv();
		pchNode.argv.insert( pchNode.argv.end(),
							 { "-std=" + cfg_.defaultCxxStd, cfg_.defaultOptFlag, "-Wall", "-Wextra", "-Werror",
							   "-x", "c++-header", "-MMD", "-MF", depOut.string() } );
		if ( !modDir.empty() )
			pchNode.argv.push_back( "-fmodules-cache-path=" + modDir.string() );
		for ( const auto& inc : includeDirs )
			pchNode.argv.push_back( "-I" + inc.string() );
		for ( const auto& fl : extraFlags )
			pchNode.argv.push_back( fl );
		pchNode.argv.push_back( umbrellaHeader.string() );
		pchNode.argv.push_back( "-o" );
		pchNode.argv.push_back( pchOut.string() );

		if ( !nodeIndexById_.contains( pchNode.id ) ) {
			auto added = addNode( std::move( pchNode ) );
			if ( !added )
				return dagErr<std::filesystem::path>( std::move( added ).error() );
		}
		const std::array<std::string, 1> targets = { "pch:" + pchTag };
		auto execRes = execute( targets );
		if ( !execRes )
			return dagErr<std::filesystem::path>( std::move( execRes ).error() );
		return dagOk<std::filesystem::path>( pchOut );
	}

	// ========================================================================
	// Incremental Per-Shader .metal -> .air -> Engine.metallib + Locked MTLBinaryArchive
	// ========================================================================
	[[nodiscard]] DagResult<ShaderPrewarmStats> buildIncrementalShaderPipeline(
		const std::vector<std::filesystem::path>& metalSources,
		const std::vector<std::filesystem::path>& includeDirs, const std::filesystem::path& outMetallibPath,
		const std::filesystem::path& outBinaryArchivePath = {}, bool prewarmBinaryArchive = true ) {
		if ( metalSources.empty() ) {
			return dagErr<ShaderPrewarmStats>( DagStatus::InvalidArgument, "shaders",
											   "no .metal source files supplied" );
		}

		const std::filesystem::path absMetallib = resolveRepoPath( outMetallibPath );
		std::filesystem::path airDir;
		if ( cfg_.enableMetalAirVolume ) {
			auto airVol = volumes_.ensureVolume( CacheVolumeKind::MetalAir );
			if ( !airVol )
				return dagErr<ShaderPrewarmStats>( std::move( airVol ).error() );
			airDir = airVol.value();
		} else {
			airDir = absMetallib.parent_path() / "_air_ephemeral";
			std::error_code ec;
			std::filesystem::create_directories( airDir, ec );
		}

		std::filesystem::path modDir;
		if ( cfg_.enableClangModulesVolume ) {
			auto modVol = volumes_.ensureVolume( CacheVolumeKind::ClangModules );
			if ( !modVol )
				return dagErr<ShaderPrewarmStats>( std::move( modVol ).error() );
			modDir = modVol.value();
		}

		const auto metalArgv = metalBaseArgv();
		const auto metallibArgv = metallibBaseArgv();
		const auto metalEnv = metalEnvOverrides();

		clearGraph();
		std::vector<std::string> airNodeIds;
		std::vector<std::filesystem::path> airPaths;
		airNodeIds.reserve( metalSources.size() );
		airPaths.reserve( metalSources.size() );

		for ( size_t i = 0u; i < metalSources.size(); ++i ) {
			const std::filesystem::path srcAbs = resolveRepoPath( metalSources[i] );
			const std::string keyHash = Sha256::hashString( srcAbs.generic_string() ).shortHex( 12u );
			const std::string stem = srcAbs.stem().string() + "_" + keyHash;
			const std::filesystem::path airPath = airDir / ( stem + ".air" );
			const std::filesystem::path depPath = airDir / ( stem + ".d" );

			DagNodeSpec airNode{};
			airNode.id = "air:" + stem;
			airNode.kind = NodeKind::ShaderAir;
			airNode.inputFiles = { srcAbs };
			airNode.outputFiles = { airPath };
			airNode.depfilePath = depPath;
			airNode.requiresGpuOrCompileLock = true;
			if ( cfg_.enableMetalAirVolume )
				airNode.cacheVolume = CacheVolumeKind::MetalAir;
			airNode.toolFingerprint = "metal-air|abi=" + std::to_string( cfg_.shaderAbiVersion ) + "|" +
									  cfg_.defaultMetalMathMode + "|" + cfg_.defaultMetalFp32Mode;
			airNode.env = metalEnv;
			airNode.argv = metalArgv;
			airNode.argv.push_back( "-c" );
			if ( !modDir.empty() )
				airNode.argv.push_back( "-fmodules-cache-path=" + modDir.string() );
			airNode.argv.push_back( "-fmetal-math-mode=" + cfg_.defaultMetalMathMode );
			airNode.argv.push_back( "-fmetal-math-fp32-functions=" + cfg_.defaultMetalFp32Mode );
			airNode.argv.push_back( "-Werror" );
			airNode.argv.push_back( "-MMD" );
			airNode.argv.push_back( "-MF" );
			airNode.argv.push_back( depPath.string() );
			for ( const auto& inc : includeDirs )
				airNode.argv.push_back( "-I" + resolveRepoPath( inc ).string() );
			airNode.argv.push_back( srcAbs.string() );
			airNode.argv.push_back( "-o" );
			airNode.argv.push_back( airPath.string() );

			airNodeIds.push_back( airNode.id );
			airPaths.push_back( airPath );
			if ( auto st = addNode( std::move( airNode ) ); !st )
				return dagErr<ShaderPrewarmStats>( std::move( st ).error() );
		}

		DagNodeSpec linkNode{};
		linkNode.id = "metallib:Engine";
		linkNode.kind = NodeKind::ShaderMetallib;
		linkNode.deps = airNodeIds;
		linkNode.outputFiles = { absMetallib };
		linkNode.requiresGpuOrCompileLock = true;
		linkNode.toolFingerprint = "metallib|abi=" + std::to_string( cfg_.shaderAbiVersion );
		linkNode.env = metalEnv;
		linkNode.argv = metallibArgv;
		for ( const auto& ap : airPaths )
			linkNode.argv.push_back( ap.string() );
		linkNode.argv.push_back( "-o" );
		linkNode.argv.push_back( absMetallib.string() );
		if ( auto st = addNode( std::move( linkNode ) ); !st )
			return dagErr<ShaderPrewarmStats>( std::move( st ).error() );

		struct ArchiveMetrics {
			uint32_t kernelsPrewarmed = 0u;
			double archivePrewarmMs = 0.0;
			double verifyArchiveHitUs = 0.0;
		};
		auto archMetrics = std::make_shared<ArchiveMetrics>();
		std::filesystem::path resolvedArchPath;

#ifdef __OBJC__
		const bool runArchiveNode = prewarmBinaryArchive && cfg_.enableMetalBinaryArchive;
		if ( runArchiveNode ) {
			auto binVol = volumes_.ensureVolume( CacheVolumeKind::MetalBinaryArchive );
			if ( !binVol )
				return dagErr<ShaderPrewarmStats>( std::move( binVol ).error() );
			resolvedArchPath =
				outBinaryArchivePath.empty()
					? ( binVol.value() /
						( "Engine_" + Sha256::hashString( absMetallib.generic_string() ).shortHex( 12u ) +
						  ".metalarchive" ) )
					: resolveRepoPath( outBinaryArchivePath );

			DagNodeSpec archNode{};
			archNode.id = "shader:binary_archive";
			archNode.kind = NodeKind::ShaderBinaryArchive;
			archNode.deps = { "metallib:Engine" };
			archNode.inputFiles = { absMetallib };
			archNode.outputFiles = { resolvedArchPath };
			archNode.requiresGpuOrCompileLock = true;
			archNode.cacheVolume = CacheVolumeKind::MetalBinaryArchive;
			archNode.toolFingerprint = "mtl-bin-archive-v2|abi=" + std::to_string( cfg_.shaderAbiVersion ) +
									   "|" + detail::hostPlatformFingerprint();
			archNode.inProcessFn = [absMetallib, resolvedArchPath,
									archMetrics]( const DagExecutionContext& ) -> DagResult<engine::fx::Unit> {
				@autoreleasepool {
					const uint64_t tArch0 = detail::monotonicNowNs();
					id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
					if ( gpu == nil ) {
						return dagErr<engine::fx::Unit>(
							DagStatus::Unsupported, "MTLBinaryArchive",
							"no Metal GPU device available for binary archive prewarm" );
					}
					if ( resolvedArchPath.has_parent_path() ) {
						std::error_code ec;
						std::filesystem::create_directories( resolvedArchPath.parent_path(), ec );
						if ( ec ) {
							return dagErr<engine::fx::Unit>( DagStatus::IoError, resolvedArchPath.string(),
															 "failed to create archive parent dir: " +
																 ec.message() );
						}
					}
					NSURL* libUrl = [NSURL fileURLWithPath:[NSString stringWithUTF8String:absMetallib.c_str()]];
					NSError* libErr = nil;
					id<MTLLibrary> lib = [gpu newLibraryWithURL:libUrl error:&libErr];
					if ( lib == nil ) {
						const std::string errMsg = libErr != nil
													   ? std::string( [libErr.localizedDescription UTF8String] )
													   : "newLibraryWithURL returned nil";
						return dagErr<engine::fx::Unit>( DagStatus::ExecutionFailed, absMetallib.string(),
														 "failed to load metallib: " + errMsg );
					}
					engine::streaming::ShaderPipelineStreamer streamer;
					if ( auto initRes = streamer.initialize( gpu ); !initRes ) {
						return dagErr<engine::fx::Unit>( DagStatus::ExecutionFailed, "ShaderPipelineStreamer",
														 "streamer.initialize failed" );
					}
					if ( auto regRes = streamer.registerLibrary( "Engine", lib ); !regRes ) {
						return dagErr<engine::fx::Unit>( DagStatus::ExecutionFailed, "ShaderPipelineStreamer",
														 "streamer.registerLibrary failed" );
					}

					std::vector<engine::streaming::ComputePsoDesc> prewarmedDescs;
					NSArray<NSString*>* fnNames = [lib functionNames];
					prewarmedDescs.reserve( fnNames.count );
					for ( NSString* nsName in fnNames ) {
						id<MTLFunction> fn = [lib newFunctionWithName:nsName];
						if ( fn == nil || fn.functionType != MTLFunctionTypeKernel )
							continue;
						if ( fn.functionConstantsDictionary != nil &&
							 fn.functionConstantsDictionary.count > 0u )
							continue;
						engine::streaming::ComputePsoDesc desc{};
						desc.libraryName = "Engine";
						desc.functionName = std::string( [nsName UTF8String] );
						prewarmedDescs.push_back( std::move( desc ) );
					}
					std::sort( prewarmedDescs.begin(), prewarmedDescs.end(),
							   []( const auto& a, const auto& b ) { return a.functionName < b.functionName; } );

					if ( !prewarmedDescs.empty() ) {
						// Parallel multi-core PSO prewarm across all M5 Max cores (replaces 1-core serial loop!).
						auto batchRes = streamer.prewarmBatchCompute( prewarmedDescs, false, false );
						if ( !batchRes ) {
							return dagErr<engine::fx::Unit>(
								DagStatus::ExecutionFailed, "ShaderPipelineStreamer",
								"Parallel compute PSO prewarm failed: " + streamer.lastError() );
						}
					}

					auto saved = streamer.saveBinaryArchive( resolvedArchPath.string() );
					if ( !saved ) {
						return dagErr<engine::fx::Unit>(
							DagStatus::IoError, resolvedArchPath.string(),
							"MTLBinaryArchive serializeToURL/saveBinaryArchive failed" );
					}

					archMetrics->kernelsPrewarmed = static_cast<uint32_t>( prewarmedDescs.size() );
					if ( !prewarmedDescs.empty() ) {
						engine::streaming::ShaderPipelineStreamer verifier;
						if ( !verifier.initialize( gpu ) || !verifier.registerLibrary( "Engine", lib ) ||
							 !verifier.openBinaryArchive( resolvedArchPath.string() ) ) {
							return dagErr<engine::fx::Unit>( DagStatus::ValidationFailed,
															 resolvedArchPath.string(),
															 "failed to reopen serialized MTLBinaryArchive" );
						}
						const uint64_t tHit0 = detail::monotonicNowNs();
						auto hitRes = verifier.compileTier0Compute( prewarmedDescs.front(), true );
						if ( !hitRes ) {
							return dagErr<engine::fx::Unit>(
								DagStatus::ValidationFailed, prewarmedDescs.front().functionName,
								"MTLPipelineOptionFailOnBinaryArchiveMiss verification failed" );
						}
						archMetrics->verifyArchiveHitUs =
							std::max( 0.001, static_cast<double>( detail::monotonicNowNs() - tHit0 ) * 1e-3 );
					}
					archMetrics->archivePrewarmMs =
						static_cast<double>( detail::monotonicNowNs() - tArch0 ) * 1e-6;
				}
				return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
			};
			if ( auto st = addNode( std::move( archNode ) ); !st )
				return dagErr<ShaderPrewarmStats>( std::move( st ).error() );
		}
#else
		(void)outBinaryArchivePath;
		(void)prewarmBinaryArchive;
#endif

		auto execRes = execute();
		if ( !execRes )
			return dagErr<ShaderPrewarmStats>( std::move( execRes ).error() );

		ShaderPrewarmStats stats{};
		for ( const auto& nr : execRes.value().nodeResults ) {
			if ( nr.kind == NodeKind::ShaderAir ) {
				if ( auto deps = actionCache_.lastDiscoveredDeps( nr.id ) )
					stats.compilerInputs.insert( stats.compilerInputs.end(), deps->begin(), deps->end() );
				if ( nr.executed ) {
					++stats.shadersCompiled;
					stats.compileAirMs += static_cast<double>( nr.durationUs ) * 1e-3;
				} else if ( nr.cacheHit ) {
					++stats.shadersCached;
				}
			} else if ( nr.kind == NodeKind::ShaderMetallib ) {
				stats.linkMetallibMs = static_cast<double>( nr.durationUs ) * 1e-3;
				stats.metallibDigest = nr.outputContentDigest;
			}
		}

		auto libHash = Sha256::hashFile( absMetallib, &stats.metallibBytes );
		if ( !libHash )
			return dagErr<ShaderPrewarmStats>( std::move( libHash ).error() );
		stats.metallibDigest = libHash.value();

		if ( !resolvedArchPath.empty() ) {
			auto archHash = Sha256::hashFile( resolvedArchPath, &stats.archiveBytes );
			if ( !archHash )
				return dagErr<ShaderPrewarmStats>( std::move( archHash ).error() );
			stats.archiveDigest = archHash.value();
			stats.kernelsPrewarmed = archMetrics->kernelsPrewarmed;
			stats.archivePrewarmMs = archMetrics->archivePrewarmMs;
			stats.verifyArchiveHitUs = archMetrics->verifyArchiveHitUs;
		}
		return dagOk<ShaderPrewarmStats>( stats );
	}

	// ========================================================================
	// In-Process Native Engine Integration (Zero Subprocess Tax!)
	// ========================================================================

	// Validates ALL Engine/Config JSONs (strict RFC 8259 + typed OrraDagConfig) AND ALL
	// Engine/Presets manifests, catalogs & overlays via single-pass parallel deep schema audit
	// against the already-parsed in-memory base configs (zero redundant disk reads/JSON parses).
	[[nodiscard]] DagResult<Digest256> validateConfigsAndPresetsInProcess( bool includePresets = true ) {
		const std::filesystem::path configRoot = repoRoot_ / "OrraMetal" / "Engine" / "Config";
		std::error_code ec;
		if ( !std::filesystem::is_directory( configRoot, ec ) ) {
			return dagErr<Digest256>( DagStatus::ConfigError, configRoot.string(),
									  "Engine/Config directory does not exist" );
		}

		std::vector<std::filesystem::path> jsonFiles;
		for ( std::filesystem::recursive_directory_iterator it( configRoot, ec );
			  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
			if ( it->is_regular_file( ec ) && !ec && it->path().extension() == ".json" )
				jsonFiles.push_back( it->path() );
		}
		if ( ec ) {
			return dagErr<Digest256>( DagStatus::IoError, configRoot.string(),
									  "failed scanning Engine/Config: " + ec.message() );
		}
		std::sort( jsonFiles.begin(), jsonFiles.end() );

		std::vector<std::pair<std::string, std::filesystem::path>> baseHashItems;
		baseHashItems.reserve( jsonFiles.size() );
		for ( const auto& jf : jsonFiles )
			baseHashItems.emplace_back( makeCacheKey( jf ), jf );

		auto baseHashRes = statCache_.hashFilesCachedBatch( baseHashItems, cfg_.maxHashThreads );
		if ( !baseHashRes )
			return dagErr<Digest256>( std::move( baseHashRes ).error() );
		const auto& baseEntries = baseHashRes.value();

		std::vector<engine::core::ConfigValue> baseDocs( jsonFiles.size() );
		std::vector<std::string> fileErrors( jsonFiles.size() );
		std::atomic<uint8_t> anyErr{ 0u };
		if ( !jsonFiles.empty() ) {
			engine::core::allCoreTeam().parallelForRangesDynamic(
				jsonFiles.size(), 8u,
				[&]( size_t start, size_t end, uint32_t ) {
					for ( size_t i = start; i < end; ++i ) {
						auto parsed = engine::core::parseConfigFile( jsonFiles[i] );
						if ( !parsed ) {
							fileErrors[i] = parsed.error().format();
							anyErr.store( 1u, std::memory_order_relaxed );
							continue;
						}
						if ( !parsed.value().isObject() ) {
							fileErrors[i] = "config JSON root must be an object";
							anyErr.store( 1u, std::memory_order_relaxed );
							continue;
						}
						if ( jsonFiles[i].filename() == "orra_dag_config.json" ) {
							auto typed =
								OrraDagConfig::fromConfig( parsed.value().asObject(), jsonFiles[i].string() );
							if ( !typed ) {
								fileErrors[i] = typed.error().format();
								anyErr.store( 1u, std::memory_order_relaxed );
								continue;
							}
						}
						baseDocs[i] = std::move( parsed ).value();
					}
				},
				cfg_.maxHashThreads );
		}
		if ( anyErr.load( std::memory_order_acquire ) != 0u ) {
			for ( size_t i = 0u; i < jsonFiles.size(); ++i ) {
				if ( !fileErrors[i].empty() )
					return dagErr<Digest256>( DagStatus::ValidationFailed, jsonFiles[i].string(),
											  fileErrors[i] );
			}
		}

		Sha256 schemaHasher;
		schemaHasher.updateString( "ORRA_CONFIG_SCHEMA_V2" );
		schemaHasher.updateU64( jsonFiles.size() );
		for ( size_t i = 0u; i < jsonFiles.size(); ++i ) {
			schemaHasher.updateString( baseHashItems[i].first );
			schemaHasher.updateDigest( baseEntries[i].contentDigest );
		}

		if ( includePresets ) {
			const std::filesystem::path presetsDir = repoRoot_ / "OrraMetal" / "Engine" / "Presets";
			if ( std::filesystem::is_directory( presetsDir, ec ) ) {
				// Build read-only lookup map from module relative path -> parsed base ConfigObject*.
				engine::core::FlatHashMap<std::string, const engine::core::ConfigObject*> baseConfigMap;
				for ( size_t i = 0u; i < jsonFiles.size(); ++i ) {
					const std::string modKey = jsonFiles[i].lexically_relative( configRoot ).generic_string();
					baseConfigMap.insert_or_assign( modKey, &baseDocs[i].asObject() );
				}
				const auto& baseConfigView = baseConfigMap;

				// Enumerate and batch-hash EVERY preset JSON (manifests, catalogs, overlays) so any edit
				// updates digest.
				std::vector<std::filesystem::path> presetJsons;
				for ( std::filesystem::recursive_directory_iterator it( presetsDir, ec );
					  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
					if ( it->is_regular_file( ec ) && !ec && it->path().extension() == ".json" )
						presetJsons.push_back( it->path() );
				}
				if ( ec ) {
					return dagErr<Digest256>( DagStatus::IoError, presetsDir.string(),
											  "failed scanning Engine/Presets: " + ec.message() );
				}
				std::sort( presetJsons.begin(), presetJsons.end() );

				std::vector<std::pair<std::string, std::filesystem::path>> presetHashItems;
				presetHashItems.reserve( presetJsons.size() );
				for ( const auto& pj : presetJsons )
					presetHashItems.emplace_back( makeCacheKey( pj ), pj );

				auto presetHashRes = statCache_.hashFilesCachedBatch( presetHashItems, cfg_.maxHashThreads );
				if ( !presetHashRes )
					return dagErr<Digest256>( std::move( presetHashRes ).error() );
				const auto& presetEntries = presetHashRes.value();

				const engine::core::PresetLibraryConfig pCfg = engine::core::PresetLibrary::config();
				const bool strictDuringDiscovery = pCfg.strictManifestFields && !pCfg.allowExtendedManifestKeys;

				std::vector<std::filesystem::path> manifestPaths;
				std::vector<std::filesystem::path> catalogPaths;
				engine::core::FlatHashMap<std::string, size_t> manifestDirMap;
				for ( const auto& pj : presetJsons ) {
					const std::filesystem::path rel = pj.lexically_relative( presetsDir );
					bool hasHidden = false;
					uint32_t compCount = 0u;
					for ( const auto& comp : rel ) {
						const std::string cs = comp.generic_string();
						if ( cs.empty() || cs[0] == '.' ) {
							hasHidden = true;
							break;
						}
						++compCount;
					}
					const uint32_t parentDepth = ( compCount > 0u ) ? ( compCount - 1u ) : 0u;
					if ( hasHidden || parentDepth > pCfg.maxDiscoveryDepth )
						continue;
					const std::string fname = pj.filename().generic_string();
					if ( fname == pCfg.manifestFilename ) {
						const size_t dirIdx = manifestPaths.size();
						manifestPaths.push_back( pj );
						if ( manifestPaths.size() > pCfg.maxPresetsDiscovered ) {
							return dagErr<Digest256>(
								DagStatus::ValidationFailed, pj.string(),
								"discovered preset count exceeds max_presets_discovered (" +
									std::to_string( pCfg.maxPresetsDiscovered ) + ")" );
						}
						manifestDirMap.insert_or_assign( pj.parent_path().generic_string(), dirIdx );
					} else if ( engine::core::detail::hasSuffix( fname,
																 engine::core::detail::kCatalogFileSuffix ) ) {
						catalogPaths.push_back( pj );
					}
				}

				struct OverlayAuditTask {
					std::filesystem::path ovPath{};
					std::string moduleRel{};
				};
				std::vector<OverlayAuditTask> overlayTasks;
				overlayTasks.reserve( presetJsons.size() );
				std::vector<size_t> dirOverlayCounts( manifestPaths.size(), 0u );

				for ( const auto& pj : presetJsons ) {
					const std::string fname = pj.filename().generic_string();
					if ( fname.empty() || fname[0] == '.' )
						continue;
					std::filesystem::path cur = pj.parent_path();
					bool sawHiddenSubdir = false;
					while ( !cur.empty() ) {
						const std::string curKey = cur.generic_string();
						if ( const size_t* dirIdxPtr = manifestDirMap.findPtr( curKey ) ) {
							if ( !sawHiddenSubdir &&
								 !( cur == pj.parent_path() && fname == pCfg.manifestFilename ) ) {
								if ( !engine::core::detail::hasSuffix( fname, "_config.json" ) ) {
									return dagErr<Digest256>(
										DagStatus::ValidationFailed, pj.string(),
										"unexpected non-config JSON file inside preset directory (expected "
										"'*_config.json')" );
								}
								const std::filesystem::path rawRel = pj.lexically_relative( cur );
								const std::string modRel =
									engine::core::detail::normalizeOverlayRelativeModulePath( rawRel )
										.generic_string();
								overlayTasks.push_back( OverlayAuditTask{ pj, modRel } );
								++dirOverlayCounts[*dirIdxPtr];
							}
						}
						if ( cur == presetsDir )
							break;
						const std::string dirName = cur.filename().generic_string();
						if ( dirName.empty() || dirName[0] == '.' )
							sawHiddenSubdir = true;
						const std::filesystem::path parent = cur.parent_path();
						if ( parent == cur )
							break;
						cur = parent;
					}
				}

				for ( size_t di = 0u; di < manifestPaths.size(); ++di ) {
					if ( dirOverlayCounts[di] == 0u ) {
						return dagErr<Digest256>(
							DagStatus::ValidationFailed, manifestPaths[di].parent_path().string(),
							"preset directory contains zero '*_config.json' overlay files" );
					}
				}

				// Schedule largest catalog files FIRST on Super cores, interleaved with small manifest
				// and overlay batches, so all cores saturate with zero straggler tail and zero shared writes.
				std::vector<size_t> catalogOrder( catalogPaths.size() );
				std::iota( catalogOrder.begin(), catalogOrder.end(), 0u );
				if ( catalogOrder.size() > 1u ) {
					std::vector<uint64_t> catalogSizes( catalogPaths.size(), 0u );
					for ( size_t ci = 0u; ci < catalogPaths.size(); ++ci ) {
						std::error_code szEc;
						const auto sz = std::filesystem::file_size( catalogPaths[ci], szEc );
						catalogSizes[ci] = szEc ? 0u : static_cast<uint64_t>( sz );
					}
					std::sort( catalogOrder.begin(), catalogOrder.end(),
							   [&]( size_t a, size_t b ) { return catalogSizes[a] > catalogSizes[b]; } );
				}

				constexpr size_t kManifestBatch = 8u;
				constexpr size_t kOverlayBatch = 16u;
				const size_t catalogCount = catalogOrder.size();
				const size_t manifestBatchCount =
					( manifestPaths.size() + kManifestBatch - 1u ) / kManifestBatch;
				const size_t overlayBatchCount = ( overlayTasks.size() + kOverlayBatch - 1u ) / kOverlayBatch;
				const size_t totalTasks = catalogCount + manifestBatchCount + overlayBatchCount;

				std::vector<std::vector<std::string>> catalogPresetIds( catalogPaths.size() );
				std::vector<std::string> catalogErrors( catalogPaths.size() );
				std::vector<std::string> manifestIds( manifestPaths.size() );
				std::vector<std::string> manifestErrors( manifestPaths.size() );
				std::vector<std::string> overlayErrors( overlayTasks.size() );
				std::atomic<uint8_t> anyPresetErr{ 0u };

				if ( totalTasks > 0u ) {
					engine::core::allCoreTeam().parallelForDeterministic(
						totalTasks,
						[&]( size_t taskIdx ) {
							if ( taskIdx < catalogCount ) {
								const size_t ci = catalogOrder[taskIdx];
								auto parsed =
									engine::core::PresetLibrary::parseCatalogFile( catalogPaths[ci], pCfg );
								if ( !parsed ) {
									catalogErrors[ci] = parsed.error().format();
									anyPresetErr.store( 1u, std::memory_order_relaxed );
									return;
								}
								auto& idsOut = catalogPresetIds[ci];
								idsOut.reserve( parsed.value().size() );
								for ( const auto& manifest : parsed.value() ) {
									if ( !manifest.isCatalogPreset || manifest.catalogOverrides == nullptr ||
										 manifest.catalogOverrides->empty() ) {
										catalogErrors[ci] = "catalog preset '" + manifest.id +
															"' contains zero module overrides";
										anyPresetErr.store( 1u, std::memory_order_relaxed );
										return;
									}
									const std::string sourceLabel =
										manifest.manifestPath.string() + "#" + manifest.id;
									for ( const auto& entry : *manifest.catalogOverrides ) {
										const engine::core::ConfigObject* const* basePtr =
											baseConfigView.findPtr( entry.moduleRelPath );
										if ( basePtr == nullptr || *basePtr == nullptr ) {
											catalogErrors[ci] =
												"overlay does not map to any base config under " +
												configRoot.string() + " (" + entry.moduleRelPath + ")";
											anyPresetErr.store( 1u, std::memory_order_relaxed );
											return;
										}
										auto leafCount = engine::core::detail::auditOverlayObjectSubset(
											**basePtr, entry.patch, sourceLabel, {}, 0u,
											pCfg.allowNumericIntToDoubleWidening );
										if ( !leafCount ) {
											catalogErrors[ci] = leafCount.error().format();
											anyPresetErr.store( 1u, std::memory_order_relaxed );
											return;
										}
									}
									idsOut.push_back( manifest.id );
								}
							} else if ( taskIdx < catalogCount + manifestBatchCount ) {
								const size_t b = taskIdx - catalogCount;
								const size_t start = b * kManifestBatch;
								const size_t end = std::min( start + kManifestBatch, manifestPaths.size() );
								for ( size_t mi = start; mi < end; ++mi ) {
									auto parsed = engine::core::PresetLibrary::parseManifestFile(
										manifestPaths[mi], strictDuringDiscovery, pCfg );
									if ( !parsed ) {
										manifestErrors[mi] = parsed.error().format();
										anyPresetErr.store( 1u, std::memory_order_relaxed );
										continue;
									}
									manifestIds[mi] = std::move( parsed ).value().id;
								}
							} else {
								const size_t b = taskIdx - catalogCount - manifestBatchCount;
								const size_t start = b * kOverlayBatch;
								const size_t end = std::min( start + kOverlayBatch, overlayTasks.size() );
								for ( size_t oi = start; oi < end; ++oi ) {
									const auto& task = overlayTasks[oi];
									const engine::core::ConfigObject* const* basePtr =
										baseConfigView.findPtr( task.moduleRel );
									if ( basePtr == nullptr || *basePtr == nullptr ) {
										overlayErrors[oi] = "overlay does not map to any base config under " +
															configRoot.string() + " (" + task.moduleRel + ")";
										anyPresetErr.store( 1u, std::memory_order_relaxed );
										continue;
									}
									auto ovDoc = engine::core::parseConfigFile( task.ovPath );
									if ( !ovDoc ) {
										overlayErrors[oi] = ovDoc.error().format();
										anyPresetErr.store( 1u, std::memory_order_relaxed );
										continue;
									}
									if ( !ovDoc.value().isObject() ) {
										overlayErrors[oi] = "overlay config root JSON value must be an object";
										anyPresetErr.store( 1u, std::memory_order_relaxed );
										continue;
									}
									auto leafCount = engine::core::detail::auditOverlayObjectSubset(
										**basePtr, ovDoc.value().asObject(), task.ovPath.string(), {}, 0u,
										pCfg.allowNumericIntToDoubleWidening );
									if ( !leafCount ) {
										overlayErrors[oi] = leafCount.error().format();
										anyPresetErr.store( 1u, std::memory_order_relaxed );
									}
								}
							}
						},
						cfg_.maxHashThreads );
				}

				if ( anyPresetErr.load( std::memory_order_acquire ) != 0u ) {
					for ( size_t mi = 0u; mi < manifestPaths.size(); ++mi ) {
						if ( !manifestErrors[mi].empty() )
							return dagErr<Digest256>( DagStatus::ValidationFailed, manifestPaths[mi].string(),
													  manifestErrors[mi] );
					}
					for ( size_t ci = 0u; ci < catalogPaths.size(); ++ci ) {
						if ( !catalogErrors[ci].empty() )
							return dagErr<Digest256>( DagStatus::ValidationFailed, catalogPaths[ci].string(),
													  catalogErrors[ci] );
					}
					for ( size_t oi = 0u; oi < overlayTasks.size(); ++oi ) {
						if ( !overlayErrors[oi].empty() )
							return dagErr<Digest256>( DagStatus::ValidationFailed,
													  overlayTasks[oi].ovPath.string(), overlayErrors[oi] );
					}
				}

				// Enforce global preset ID uniqueness & maxPresetsDiscovered in deterministic order.
				engine::core::FlatHashSet<std::string> seenPresetIds;
				size_t totalPresets = 0u;
				for ( size_t mi = 0u; mi < manifestIds.size(); ++mi ) {
					if ( totalPresets >= pCfg.maxPresetsDiscovered ) {
						return dagErr<Digest256>( DagStatus::ValidationFailed, manifestPaths[mi].string(),
												  "discovered preset count exceeds max_presets_discovered (" +
													  std::to_string( pCfg.maxPresetsDiscovered ) + ")" );
					}
					if ( !seenPresetIds.insert( manifestIds[mi] ) ) {
						return dagErr<Digest256>( DagStatus::ValidationFailed, manifestPaths[mi].string(),
												  "duplicate preset id '" + manifestIds[mi] + "'" );
					}
					++totalPresets;
				}
				for ( size_t ci = 0u; ci < catalogPresetIds.size(); ++ci ) {
					for ( const auto& id : catalogPresetIds[ci] ) {
						if ( totalPresets >= pCfg.maxPresetsDiscovered ) {
							return dagErr<Digest256>(
								DagStatus::ValidationFailed, catalogPaths[ci].string(),
								"discovered preset count exceeds max_presets_discovered (" +
									std::to_string( pCfg.maxPresetsDiscovered ) + ")" );
						}
						if ( !seenPresetIds.insert( id ) ) {
							return dagErr<Digest256>( DagStatus::ValidationFailed, catalogPaths[ci].string(),
													  "duplicate preset id '" + id + "'" );
						}
						++totalPresets;
					}
				}

				schemaHasher.updateU64( presetJsons.size() );
				for ( size_t i = 0u; i < presetJsons.size(); ++i ) {
					schemaHasher.updateString( presetHashItems[i].first );
					schemaHasher.updateDigest( presetEntries[i].contentDigest );
				}
				schemaHasher.updateU64( totalPresets );
			}
		}
		return dagOk<Digest256>( schemaHasher.finish() );
	}

	// Cooks an ORCK binary asset bundle in-process, validates via CookBundleView + AssetValidator,
	// optionally committing directly to CAS (pass commitToCas=false when execute() will commit outputs).
	[[nodiscard]] DagResult<OutputArtifactRef>
	cookAndValidateBundleInProcess( const std::filesystem::path& outBundlePath, uint32_t meshCount = 4u,
									uint32_t materialCount = 2u, bool commitToCas = true ) const {
		auto makeId = []( uint32_t tag, uint32_t idx ) noexcept -> engine::core::Uuid {
			engine::core::Uuid u{};
			std::memcpy( u.bytes.data(), &tag, 4u );
			std::memcpy( u.bytes.data() + 4u, &idx, 4u );
			const uint64_t hi = 0x4F52524144414731ULL ^ ( uint64_t( tag ) << 32u ) ^ uint64_t( idx );
			std::memcpy( u.bytes.data() + 8u, &hi, 8u );
			return u;
		};

		engine::cooker::CookBundleBuilder builder( makeId( 1u, 0u ) );
		std::vector<engine::core::Uuid> roots;

		const engine::core::Uuid texUuid = makeId( 2u, 0u );
		std::array<uint8_t, 64> mip0{};
		mip0.fill( 200u );
		const std::pair<std::pair<uint32_t, uint32_t>, std::span<const uint8_t>> mip0Entry{
			{ 4u, 4u }, std::span<const uint8_t>( mip0.data(), mip0.size() ) };
		(void)builder.addTexture(
			"dag_albedo_tex", texUuid, 4u, 4u, engine::cooker::CookTextureFormat::Rgba8Srgb,
			engine::cooker::CookMipFilter::Box,
			std::span<const std::pair<std::pair<uint32_t, uint32_t>, std::span<const uint8_t>>>( &mip0Entry,
																								 1u ) );

		std::vector<engine::core::Uuid> matIds;
		for ( uint32_t m = 0u; m < std::max<uint32_t>( 1u, materialCount ); ++m ) {
			const engine::core::Uuid mid = makeId( 3u, m );
			(void)builder.addMaterial( "dag_mat_" + std::to_string( m ), mid, texUuid, texUuid,
									   { 0.8f, 0.8f, 0.8f, 1.0f }, 0.45f, 0.0f, 0u );
			builder.addDependency( mid, texUuid, engine::cooker::CookDependencyKind::Texture );
			matIds.push_back( mid );
		}

		for ( uint32_t mi = 0u; mi < std::max<uint32_t>( 1u, meshCount ); ++mi ) {
			const float offset = static_cast<float>( mi ) * 100.0f;
			std::array<engine::cooker::CookVertex, 3> verts{};
			verts[0] = { offset + 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f };
			verts[1] = { offset + 10.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 0.f, 0.f, 1.f, 1.f, 0.f };
			verts[2] = { offset + 0.f, 10.f, 0.f, 0.f, 0.f, 1.f, 1.f, 0.f, 0.f, 1.f, 0.f, 1.f };
			std::array<uint32_t, 3> vIdx = { 0u, 1u, 2u };
			std::array<uint8_t, 3> pIdx = { 0u, 1u, 2u };
			engine::cooker::CookMeshletDesc ml{};
			ml.vertexOffset = 0u;
			ml.vertexCount = 3u;
			ml.primitiveOffset = 0u;
			ml.triangleCount = 1u;
			ml.boundCenter[0] = offset + 5.f;
			ml.boundCenter[1] = 5.f;
			ml.boundCenter[2] = 0.f;
			ml.boundRadius = 10.f;
			ml.coneApex[0] = offset;
			ml.coneApex[1] = 0.f;
			ml.coneApex[2] = 0.f;
			ml.coneCutoff = 1.f;
			ml.coneAxis[2] = 1.f;
			ml.materialIndex = mi % static_cast<uint32_t>( matIds.size() );

			const engine::core::Uuid meshId = makeId( 4u, mi );
			(void)builder.addMesh( "dag_mesh_" + std::to_string( mi ), meshId, verts,
								   std::span<const engine::cooker::CookMeshletDesc>( &ml, 1u ), vIdx, pIdx,
								   ml.materialIndex );
			builder.addDependency( meshId, matIds[ml.materialIndex],
								   engine::cooker::CookDependencyKind::Material );
			roots.push_back( meshId );
		}

		// Connect every material so zero orphans exist even if materialCount > meshCount.
		for ( size_t m = 0u; m < matIds.size(); ++m ) {
			if ( m >= meshCount )
				roots.push_back( matIds[m] );
		}

		const std::vector<uint8_t> bundleBytes = builder.build();
		engine::cooker::AssetValidator validator{};
		engine::cooker::ValidationReport report{};
		validator.validateCookedBundle( bundleBytes, roots, "dag_bundle", report );
		if ( !report.passed ) {
			return dagErr<OutputArtifactRef>( DagStatus::ValidationFailed, outBundlePath.string(),
											  report.toJson() );
		}

		const std::filesystem::path absOut = resolveRepoPath( outBundlePath );
		if ( auto st = detail::atomicWriteBytes( absOut, bundleBytes ); !st )
			return dagErr<OutputArtifactRef>( std::move( st ).error() );
		if ( !commitToCas ) {
			return dagOk<OutputArtifactRef>( OutputArtifactRef{
				makeCacheKey( absOut ), Digest256{}, static_cast<uint64_t>( bundleBytes.size() ), 0644u } );
		}
		return cas_.putFile( absOut, makeCacheKey( absOut ) );
	}

	// Bakes a StaticTileBlob (.orst) with QBVH4 in-process, validates CRC32 & OffsetPtr bounds,
	// optionally committing directly to CAS (pass commitToCas=false when execute() will commit outputs).
	[[nodiscard]] DagResult<OutputArtifactRef>
	bakeStaticTileInProcess( int32_t tileX, int32_t tileY, uint32_t lod,
							 const std::filesystem::path& outTilePath, bool commitToCas = true ) const {
		std::vector<engine::core::PackedStaticVertex> verts( 24u );
		for ( size_t i = 0u; i < verts.size(); ++i ) {
			verts[i].px = static_cast<int16_t>( ( i % 6u ) * 100 );
			verts[i].py = static_cast<int16_t>( ( i / 6u ) * 100 );
			verts[i].pz = 0;
			verts[i].materialId = 0u;
			verts[i].nx = 0;
			verts[i].ny = 0;
			verts[i].nz = 32767;
			verts[i].flags = 1u;
			verts[i].u = static_cast<uint16_t>( i * 1000u );
			verts[i].v = static_cast<uint16_t>( i * 1000u );
			verts[i].colorRgba8 = 0xFFFFFFFFu;
		}
		std::vector<uint32_t> indices = { 0, 1, 6, 1, 7, 6, 1, 2, 7, 2, 8, 7 };
		std::vector<engine::core::TileClusterBatch> clusters( 6u );
		for ( size_t c = 0u; c < clusters.size(); ++c ) {
			clusters[c].boundsMin = simd_make_float3( float( c ) * 100.f, 0.f, 0.f );
			clusters[c].boundsMax = simd_make_float3( float( c + 1u ) * 100.f, 100.f, 50.f );
			clusters[c].lodMinDistCm = 0.f;
			clusters[c].lodMaxDistCm = 10000.f;
			clusters[c].firstIndex = 0u;
			clusters[c].indexCount = static_cast<uint32_t>( indices.size() );
			clusters[c].baseVertex = 0u;
			clusters[c].surfaceDomain = 0u;
			clusters[c].filterBits = 1u;
		}

		std::vector<uint8_t> blob = engine::core::StaticTileCooker::cook(
			tileX, tileY, lod, simd_make_float3( float( tileX ) * 5000.f, float( tileY ) * 5000.f, 0.f ), verts,
			indices, std::move( clusters ) );
		if ( !engine::core::SpatialRingStreamer::validateStaticTileBlob( blob ) ) {
			return dagErr<OutputArtifactRef>( DagStatus::ValidationFailed, outTilePath.string(),
											  "baked StaticTileBlob failed CRC32/section validation" );
		}

		const std::filesystem::path absOut = resolveRepoPath( outTilePath );
		if ( auto st = detail::atomicWriteBytes( absOut, blob ); !st )
			return dagErr<OutputArtifactRef>( std::move( st ).error() );
		if ( !commitToCas ) {
			return dagOk<OutputArtifactRef>( OutputArtifactRef{ makeCacheKey( absOut ), Digest256{},
																static_cast<uint64_t>( blob.size() ), 0644u } );
		}
		return cas_.putFile( absOut, makeCacheKey( absOut ) );
	}

	// Packs artifacts into a page-aligned zero-copy .orrapak archive in-process with LZFSE + CRC32
	// verification.
	[[nodiscard]] DagResult<OutputArtifactRef>
	packOrraPakInProcess( const std::filesystem::path& outPakPath,
						  const std::vector<std::filesystem::path>& inputFiles,
						  bool commitToCas = true ) const {
		if ( inputFiles.empty() ) {
			return dagErr<OutputArtifactRef>( DagStatus::InvalidArgument, outPakPath.string(),
											  "packOrraPakInProcess requires at least one input file" );
		}
		engine::streaming::AssetBundleWriter writer{};
		for ( size_t i = 0u; i < inputFiles.size(); ++i ) {
			const std::filesystem::path absIn = resolveRepoPath( inputFiles[i] );
			auto bytesRes = detail::readFileBytes( absIn );
			if ( !bytesRes )
				return dagErr<OutputArtifactRef>( std::move( bytesRes ).error() );
			const Digest256 d = Sha256::hashBytes( bytesRes.value() );
			engine::core::Uuid id{};
			std::memcpy( id.bytes.data(), d.bytes.data(), 16u );
			auto addRes = writer.addAsset( id, engine::streaming::AssetKind::RawBlob, bytesRes.value(),
										   engine::streaming::AssetCompression::Lzfse );
			if ( !addRes ) {
				return dagErr<OutputArtifactRef>( DagStatus::ExecutionFailed, absIn.string(),
												  std::string( "AssetBundleWriter::addAsset failed: " ) +
													  engine::streaming::streamErrorName( addRes.error() ) );
			}
		}
		const std::filesystem::path absOut = resolveRepoPath( outPakPath );
		if ( absOut.has_parent_path() ) {
			std::error_code ec;
			std::filesystem::create_directories( absOut.parent_path(), ec );
		}
		const std::filesystem::path tmpPak = absOut.string() + ".tmp." + std::to_string( ::getpid() ) + "." +
											 std::to_string( detail::nextTempSeq() );
		auto wr = writer.writeToFile( tmpPak.string() );
		if ( !wr ) {
			::unlink( tmpPak.c_str() );
			return dagErr<OutputArtifactRef>( DagStatus::IoError, absOut.string(),
											  std::string( "AssetBundleWriter::writeToFile failed: " ) +
												  engine::streaming::streamErrorName( wr.error() ) );
		}
		engine::streaming::AssetBundleReader verifier;
		auto opened = verifier.open( tmpPak.string(), true );
		if ( !opened ) {
			::unlink( tmpPak.c_str() );
			return dagErr<OutputArtifactRef>( DagStatus::ValidationFailed, absOut.string(),
											  std::string( "AssetBundleReader verification failed: " ) +
												  engine::streaming::streamErrorName( opened.error() ) );
		}
		if ( ::rename( tmpPak.c_str(), absOut.c_str() ) != 0 ) {
			const int savedErr = errno;
			::unlink( tmpPak.c_str() );
			return dagErr<OutputArtifactRef>( DagStatus::IoError, absOut.string(),
											  std::string( "rename .orrapak failed: " ) +
												  std::strerror( savedErr ) );
		}
		detail::fsyncParentDir( absOut, false );
		if ( !commitToCas ) {
			std::error_code szEc;
			const uint64_t sz = std::filesystem::is_regular_file( absOut, szEc )
									? static_cast<uint64_t>( std::filesystem::file_size( absOut, szEc ) )
									: 0u;
			return dagOk<OutputArtifactRef>(
				OutputArtifactRef{ makeCacheKey( absOut ), Digest256{}, sz, 0644u } );
		}
		return cas_.putFile( absOut, makeCacheKey( absOut ) );
	}
};

} // namespace engine::build
