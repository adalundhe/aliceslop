#pragma once
#include "Engine/Core/Config.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <system_error>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace engine::persistence::frontier {
struct AtomicSaveJournalConfig {
	uint32_t backupRingCount = 2u;
	uint64_t maxPayloadBytes = 67108864ull;
	uint32_t writeChunkBytes = 262144u;
	bool requireFullFsync = true;
	bool requireHmacVerification = true;
	bool verifyBackupOnRotate = true;
	bool enableHardwareSha256 = true;
	bool allowLegacyUnauthenticated = false;

	[[nodiscard]] static engine::core::ConfigResult<AtomicSaveJournalConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AtomicSaveJournalConfig cfg{};
		cfg.backupRingCount = r.requireUint( "backup_ring_count", 0u, std::numeric_limits<uint32_t>::max() );
		cfg.maxPayloadBytes = static_cast<uint64_t>(
			r.requireInt64( "max_payload_bytes", 1, std::numeric_limits<int64_t>::max() ) );
		cfg.writeChunkBytes = r.requireUint( "write_chunk_bytes", 4096u, std::numeric_limits<uint32_t>::max() );
		cfg.requireFullFsync = r.requireBool( "require_full_fsync" );
		cfg.requireHmacVerification = r.requireBool( "require_hmac_verification" );
		cfg.verifyBackupOnRotate = r.requireBool( "verify_backup_on_rotate" );
		cfg.enableHardwareSha256 = r.requireBool( "enable_hardware_sha256" );
		cfg.allowLegacyUnauthenticated = r.requireBool( "allow_legacy_unauthenticated" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<AtomicSaveJournalConfig>( std::move( st ).error() );
		return engine::core::configOk<AtomicSaveJournalConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AtomicSaveJournalConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AtomicSaveJournalConfig>( "Persistence/Frontier/AtomicSaveJournal" );
	}
};

namespace detail {
[[nodiscard]] inline bool writeAllFd( int fd, const uint8_t* data, size_t bytes, size_t chunkBytes ) noexcept {
	size_t off = 0u;
	while ( off < bytes ) {
		const size_t step = std::min( chunkBytes, bytes - off );
		const ssize_t n = ::write( fd, data + off, step );
		if ( n < 0 ) {
			if ( errno == EINTR )
				continue;
			return false;
		}
		if ( n == 0 )
			return false;
		off += size_t( n );
	}
	return true;
}

[[nodiscard]] inline bool syncFileFd( int fd, bool requireFullFsync, bool& usedFullFsyncOut ) noexcept {
	usedFullFsyncOut = false;
#if defined( __APPLE__ ) && defined( F_FULLFSYNC )
	if ( requireFullFsync ) {
		if ( ::fcntl( fd, F_FULLFSYNC ) == 0 ) {
			usedFullFsyncOut = true;
			return true;
		}
		if ( errno != ENOTSUP && errno != EINVAL )
			return false;
	}
#else
	(void)requireFullFsync;
#endif
	return ::fsync( fd ) == 0;
}

[[nodiscard]] inline bool syncDirectoryPath( const std::filesystem::path& dirPath, bool requireFullFsync,
											 bool& usedFullFsyncOut ) noexcept {
	const int dirFd = ::open( dirPath.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC );
	if ( dirFd < 0 )
		return false;
	const bool ok = syncFileFd( dirFd, requireFullFsync, usedFullFsyncOut );
	const int closeRc = ::close( dirFd );
	return ok && ( closeRc == 0 );
}

// Only called after exclusive publication lost a collision. Compare the
// winner through a single descriptor without following a link or waiting
// on a pipe, then confirm that the name still refers to that file.
inline int matchPublishedFile( const std::filesystem::path& path, std::span<const uint8_t> bytes ) noexcept {
	const int fd = ::open( path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK );
	if ( fd < 0 )
		return errno;
	const int error = [&]() -> int {
		struct stat file{}, named{};
		if ( ::fstat( fd, &file ) < 0 )
			return errno;
		if ( !S_ISREG( file.st_mode ) || file.st_nlink != 1 || uint64_t( file.st_size ) != bytes.size() )
			return EEXIST;
		uint8_t buffer[4096];
		while ( !bytes.empty() ) {
			const auto n = ::read( fd, buffer, std::min( bytes.size(), sizeof( buffer ) ) );
			if ( n < 0 ) {
				if ( errno == EINTR )
					continue;
				return errno;
			}
			if ( !n || std::memcmp( buffer, bytes.data(), size_t( n ) ) != 0 )
				return EEXIST;
			bytes = bytes.subspan( size_t( n ) );
		}
		if ( ::lstat( path.c_str(), &named ) < 0 )
			return errno;
		if ( named.st_dev != file.st_dev || named.st_ino != file.st_ino || named.st_size != file.st_size ||
			 named.st_nlink != 1 )
			return EEXIST;
#if defined( __APPLE__ )
		if ( named.st_ctimespec.tv_sec != file.st_ctimespec.tv_sec ||
			 named.st_ctimespec.tv_nsec != file.st_ctimespec.tv_nsec )
			return EEXIST;
#else
		if ( named.st_ctim.tv_sec != file.st_ctim.tv_sec || named.st_ctim.tv_nsec != file.st_ctim.tv_nsec )
			return EEXIST;
#endif
		return 0;
	}();
	if ( ::close( fd ) < 0 && !error )
		return errno;
	return error;
}
} // namespace detail

enum class FileDisposition { Create, Replace, CreateOrMatch };

// Preserve an existing wire format while sharing the journal's write budget,
// chunking and durability primitives. No manifest or slot is created here.
inline void publishAtomicFile( const std::filesystem::path& path, std::span<const uint8_t> data,
							   FileDisposition mode, const AtomicSaveJournalConfig& config ) {
	if ( path.filename().empty() || !config.writeChunkBytes )
		throw std::invalid_argument( "Missing output name or write chunk size" );
	if ( data.size() > config.maxPayloadBytes )
		throw std::length_error( "Output exceeds the configured payload budget for " + path.string() );
	const auto dir = path.has_parent_path() ? path.parent_path() : std::filesystem::path( "." );
	std::filesystem::create_directories( dir );
	if ( mode == FileDisposition::CreateOrMatch && std::filesystem::is_symlink( dir ) )
		throw std::system_error( ELOOP, std::generic_category(),
								 "Redirected output directory " + dir.string() );
	auto temporary = path.string() + ".tmp.XXXXXX";
	const int fd = ::mkstemp( temporary.data() );
	if ( fd < 0 )
		throw std::system_error( errno, std::generic_category(), "Cannot create output for " + path.string() );
	bool full = false;
	int error = 0;
	if ( !detail::writeAllFd( fd, data.data(), data.size(), config.writeChunkBytes ) ||
		 !detail::syncFileFd( fd, config.requireFullFsync, full ) )
		error = errno ? errno : EIO;
	if ( ::close( fd ) < 0 && !error )
		error = errno;
	if ( !error ) {
		if ( mode == FileDisposition::Replace ) {
			if ( ::rename( temporary.c_str(), path.c_str() ) < 0 )
				error = errno;
		} else {
#ifdef __APPLE__
			if ( ::renamex_np( temporary.c_str(), path.c_str(), RENAME_EXCL ) < 0 )
				error = errno;
#else
			if ( ::link( temporary.c_str(), path.c_str() ) < 0 || ::unlink( temporary.c_str() ) < 0 )
				error = errno;
#endif
			if ( error == EEXIST && mode == FileDisposition::CreateOrMatch ) {
				if ( ::unlink( temporary.c_str() ) < 0 )
					throw std::system_error( errno, std::generic_category(), "Cannot remove " + temporary );
				if ( const int mismatch = detail::matchPublishedFile( path, data ) )
					throw std::system_error( mismatch, std::generic_category(),
											 "Cannot reuse existing output " + path.string() );
				return;
			}
		}
	}
	if ( error ) {
		::unlink( temporary.c_str() );
		throw std::system_error( error, std::generic_category(), "Cannot publish " + path.string() );
	}
	if ( !detail::syncDirectoryPath( dir, config.requireFullFsync, full ) )
		throw std::system_error( errno, std::generic_category(), "Published but cannot sync " + dir.string() );
}
} // namespace engine::persistence::frontier
