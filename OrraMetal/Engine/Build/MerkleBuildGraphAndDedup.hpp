#pragma once

#include "Engine/Build/MerkleBuildGraphAndDedup.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <functional>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <queue>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#if defined( __APPLE__ )
#include <AvailabilityMacros.h>
#include <crt_externs.h>
#else
extern char** environ;
#endif

namespace engine::build::merkle {

namespace detail {

[[nodiscard]] inline uint64_t monotonicNowNs() noexcept {
	const auto now = std::chrono::steady_clock::now().time_since_epoch();
	return static_cast<uint64_t>( std::chrono::duration_cast<std::chrono::nanoseconds>( now ).count() );
}

[[nodiscard]] inline uint64_t monotonicNowUs() noexcept {
	return monotonicNowNs() / 1000ull;
}

[[nodiscard]] inline uint64_t nextTempNonce() noexcept {
	static std::atomic<uint64_t> counter{ 1u };
	return counter.fetch_add( 1u, std::memory_order_relaxed );
}

inline void appendUint64Le( engine::persistence::frontier::Sha256& hasher, uint64_t value ) noexcept {
	std::array<uint8_t, 8> buf{};
	for ( size_t i = 0u; i < 8u; ++i ) {
		buf[i] = static_cast<uint8_t>( ( value >> ( i * 8u ) ) & 0xFFu );
	}
	hasher.update( buf.data(), buf.size() );
}

inline void appendLenPrefixed( engine::persistence::frontier::Sha256& hasher, std::string_view text ) noexcept {
	appendUint64Le( hasher, static_cast<uint64_t>( text.size() ) );
	if ( !text.empty() ) {
		hasher.update( text.data(), text.size() );
	}
}

inline void appendJsonEscaped( std::string& out, std::string_view text ) {
	out.push_back( '"' );
	for ( const unsigned char ch : text ) {
		switch ( ch ) {
			case '"':
				out.append( "\\\"" );
				break;
			case '\\':
				out.append( "\\\\" );
				break;
			case '\b':
				out.append( "\\b" );
				break;
			case '\f':
				out.append( "\\f" );
				break;
			case '\n':
				out.append( "\\n" );
				break;
			case '\r':
				out.append( "\\r" );
				break;
			case '\t':
				out.append( "\\t" );
				break;
			default:
				if ( ch < 0x20u ) {
					static constexpr char kHex[] = "0123456789abcdef";
					out.append( "\\u00" );
					out.push_back( kHex[( ch >> 4u ) & 0x0Fu] );
					out.push_back( kHex[ch & 0x0Fu] );
				} else {
					out.push_back( static_cast<char>( ch ) );
				}
				break;
		}
	}
	out.push_back( '"' );
}

[[nodiscard]] inline MerkleBuildResult<std::string> normalizeLogicalRelPath( std::string_view raw ) {
	if ( raw.empty() ) {
		return merkleErr<std::string>( MerkleBuildStatus::InvalidArgument, {}, {},
									   "logical path must not be empty" );
	}
	if ( raw.front() == '/' || raw.front() == '\\' ) {
		return merkleErr<std::string>( MerkleBuildStatus::InvalidArgument, {}, std::string( raw ),
									   "logical path must be relative, not absolute" );
	}
	for ( const unsigned char ch : raw ) {
		if ( ch < 0x20u || ch == '\\' ) {
			return merkleErr<std::string>( MerkleBuildStatus::InvalidArgument, {}, std::string( raw ),
										   "logical path contains disallowed control or backslash character" );
		}
	}
	std::vector<std::string_view> parts;
	size_t pos = 0u;
	while ( pos <= raw.size() ) {
		const size_t slash = raw.find( '/', pos );
		const std::string_view seg =
			( slash == std::string_view::npos ) ? raw.substr( pos ) : raw.substr( pos, slash - pos );
		if ( !seg.empty() ) {
			if ( seg == "." || seg == ".." ) {
				return merkleErr<std::string>( MerkleBuildStatus::InvalidArgument, {}, std::string( raw ),
											   "logical path must not contain '.' or '..' traversal segments" );
			}
			parts.push_back( seg );
		}
		if ( slash == std::string_view::npos ) {
			break;
		}
		pos = slash + 1u;
	}
	if ( parts.empty() ) {
		return merkleErr<std::string>( MerkleBuildStatus::InvalidArgument, {}, std::string( raw ),
									   "logical path contains no path segments" );
	}
	std::string normalized;
	normalized.reserve( raw.size() );
	for ( size_t i = 0u; i < parts.size(); ++i ) {
		if ( i > 0u ) {
			normalized.push_back( '/' );
		}
		normalized.append( parts[i] );
	}
	return merkleOk<std::string>( std::move( normalized ) );
}

[[nodiscard]] inline std::filesystem::path resolvePathAgainstRoot( const std::filesystem::path& root,
																   const std::filesystem::path& p ) {
	if ( p.is_absolute() || root.empty() ) {
		return p;
	}
	return root / p;
}

[[nodiscard]] inline MerkleBuildResult<engine::fx::Unit> ensureDirectoryExists( const std::filesystem::path& dir ) {
	if ( dir.empty() ) {
		return merkleOk<engine::fx::Unit>( engine::fx::Unit{} );
	}
	std::error_code ec;
	std::filesystem::create_directories( dir, ec );
	if ( ec ) {
		std::error_code checkEc;
		if ( !std::filesystem::is_directory( dir, checkEc ) || checkEc ) {
			return merkleErr<engine::fx::Unit>( MerkleBuildStatus::IoError, {}, dir.string(),
												"failed to create directory: " + ec.message() );
		}
	}
	return merkleOk<engine::fx::Unit>( engine::fx::Unit{} );
}

[[nodiscard]] inline bool writeAllFd( int fd, const void* data, size_t len ) noexcept {
	const auto* ptr = static_cast<const uint8_t*>( data );
	size_t written = 0u;
	while ( written < len ) {
		const ssize_t n = ::write( fd, ptr + written, len - written );
		if ( n > 0 ) {
			written += static_cast<size_t>( n );
		} else if ( n < 0 && errno == EINTR ) {
			continue;
		} else {
			return false;
		}
	}
	return true;
}

[[nodiscard]] inline bool fsyncFd( int fd ) noexcept {
	for ( ;; ) {
		if ( ::fsync( fd ) == 0 ) {
			return true;
		}
		if ( errno == EINTR ) {
			continue;
		}
		return false;
	}
}

[[nodiscard]] inline bool fsyncDirectory( const std::filesystem::path& dir ) noexcept {
	if ( dir.empty() ) {
		return true;
	}
	const int fd = ::open( dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC );
	if ( fd < 0 ) {
		return false;
	}
	const bool ok = fsyncFd( fd );
	::close( fd );
	return ok;
}

[[nodiscard]] inline MerkleBuildResult<Sha256Bytes> hashRegularFileStreaming( const std::filesystem::path& path,
																			  uint64_t& outSizeBytes,
																			  bool& outExecutable,
																			  bool rejectSymlinks = true ) {
	struct stat st{};
	if ( ::lstat( path.c_str(), &st ) != 0 ) {
		const int err = errno;
		const MerkleBuildStatus status =
			( err == ENOENT || err == ENOTDIR ) ? MerkleBuildStatus::MissingInput : MerkleBuildStatus::IoError;
		return merkleErr<Sha256Bytes>( status, {}, path.string(),
									   std::string( "lstat() failed: " ) + std::strerror( err ) );
	}
	if ( rejectSymlinks && S_ISLNK( st.st_mode ) ) {
		return merkleErr<Sha256Bytes>( MerkleBuildStatus::VerificationFailed, {}, path.string(),
									   "symlink rejected during verified hashing" );
	}
	if ( !S_ISREG( st.st_mode ) ) {
		return merkleErr<Sha256Bytes>( MerkleBuildStatus::IoError, {}, path.string(),
									   "path is not a regular file" );
	}
	if ( st.st_size < 0 ) {
		return merkleErr<Sha256Bytes>( MerkleBuildStatus::IoError, {}, path.string(),
									   "negative file size reported by lstat()" );
	}

	const int openFlags = O_RDONLY | O_CLOEXEC | ( rejectSymlinks ? O_NOFOLLOW : 0 );
	const int fd = ::open( path.c_str(), openFlags );
	if ( fd < 0 ) {
		const int err = errno;
		return merkleErr<Sha256Bytes>( MerkleBuildStatus::IoError, {}, path.string(),
									   std::string( "open() failed: " ) + std::strerror( err ) );
	}

	engine::persistence::frontier::Sha256 hasher;
	std::array<uint8_t, 65536> buf{};
	uint64_t totalRead = 0u;
	for ( ;; ) {
		const ssize_t n = ::read( fd, buf.data(), buf.size() );
		if ( n > 0 ) {
			hasher.update( buf.data(), static_cast<size_t>( n ) );
			totalRead += static_cast<uint64_t>( n );
		} else if ( n == 0 ) {
			break;
		} else if ( errno == EINTR ) {
			continue;
		} else {
			const int err = errno;
			::close( fd );
			return merkleErr<Sha256Bytes>( MerkleBuildStatus::IoError, {}, path.string(),
										   std::string( "read() failed: " ) + std::strerror( err ) );
		}
	}
	::close( fd );

	outSizeBytes = totalRead;
	outExecutable = ( static_cast<uint32_t>( st.st_mode ) & 0111u ) != 0u;
	return merkleOk<Sha256Bytes>( hasher.finalize() );
}

[[nodiscard]] inline MerkleBuildResult<std::vector<uint8_t>>
readRegularFileBytes( const std::filesystem::path& path, Sha256Bytes* outDigest = nullptr,
					  bool rejectSymlinks = true ) {
	struct stat st{};
	if ( ::lstat( path.c_str(), &st ) != 0 ) {
		const int err = errno;
		const MerkleBuildStatus status =
			( err == ENOENT || err == ENOTDIR ) ? MerkleBuildStatus::MissingInput : MerkleBuildStatus::IoError;
		return merkleErr<std::vector<uint8_t>>( status, {}, path.string(),
												std::string( "lstat() failed: " ) + std::strerror( err ) );
	}
	if ( rejectSymlinks && S_ISLNK( st.st_mode ) ) {
		return merkleErr<std::vector<uint8_t>>( MerkleBuildStatus::VerificationFailed, {}, path.string(),
												"symlink rejected during file read" );
	}
	if ( !S_ISREG( st.st_mode ) || st.st_size < 0 ) {
		return merkleErr<std::vector<uint8_t>>( MerkleBuildStatus::IoError, {}, path.string(),
												"path is not a regular file" );
	}

	const int openFlags = O_RDONLY | O_CLOEXEC | ( rejectSymlinks ? O_NOFOLLOW : 0 );
	const int fd = ::open( path.c_str(), openFlags );
	if ( fd < 0 ) {
		const int err = errno;
		return merkleErr<std::vector<uint8_t>>( MerkleBuildStatus::IoError, {}, path.string(),
												std::string( "open() failed: " ) + std::strerror( err ) );
	}

	std::vector<uint8_t> out;
	out.reserve( static_cast<size_t>( st.st_size ) );
	engine::persistence::frontier::Sha256 hasher;
	std::array<uint8_t, 65536> buf{};
	for ( ;; ) {
		const ssize_t n = ::read( fd, buf.data(), buf.size() );
		if ( n > 0 ) {
			const size_t count = static_cast<size_t>( n );
			out.insert( out.end(), buf.data(), buf.data() + count );
			if ( outDigest != nullptr ) {
				hasher.update( buf.data(), count );
			}
		} else if ( n == 0 ) {
			break;
		} else if ( errno == EINTR ) {
			continue;
		} else {
			const int err = errno;
			::close( fd );
			return merkleErr<std::vector<uint8_t>>( MerkleBuildStatus::IoError, {}, path.string(),
													std::string( "read() failed: " ) + std::strerror( err ) );
		}
	}
	::close( fd );

	if ( outDigest != nullptr ) {
		*outDigest = hasher.finalize();
	}
	return merkleOk<std::vector<uint8_t>>( std::move( out ) );
}

[[nodiscard]] inline Sha256Bytes computeLeafMerkleHash( const MerkleFileLeaf& leaf ) noexcept {
	engine::persistence::frontier::Sha256 h;
	const uint8_t leafTag = 0x00u;
	h.update( &leafTag, 1u );
	appendLenPrefixed( h, leaf.logicalPath );
	appendUint64Le( h, leaf.sizeBytes );
	const uint8_t execByte = leaf.executable ? 1u : 0u;
	h.update( &execByte, 1u );
	h.update( leaf.sha256.data(), leaf.sha256.size() );
	return h.finalize();
}

[[nodiscard]] inline Sha256Bytes computeBinaryMerkleRoot( const std::vector<MerkleFileLeaf>& sortedLeaves,
														  uint32_t& outTreeHeight ) {
	if ( sortedLeaves.empty() ) {
		outTreeHeight = 0u;
		engine::persistence::frontier::Sha256 h;
		static constexpr std::string_view kEmptyTag = "orra.merkle.snapshot.empty.v1";
		h.update( kEmptyTag.data(), kEmptyTag.size() );
		return h.finalize();
	}

	std::vector<Sha256Bytes> level;
	level.reserve( sortedLeaves.size() );
	for ( const auto& leaf : sortedLeaves ) {
		level.push_back( computeLeafMerkleHash( leaf ) );
	}

	uint32_t height = 1u;
	while ( level.size() > 1u ) {
		std::vector<Sha256Bytes> next;
		next.reserve( ( level.size() + 1u ) / 2u );
		for ( size_t i = 0u; i < level.size(); i += 2u ) {
			if ( i + 1u < level.size() ) {
				engine::persistence::frontier::Sha256 h;
				const uint8_t nodeTag = 0x01u;
				h.update( &nodeTag, 1u );
				h.update( level[i].data(), level[i].size() );
				h.update( level[i + 1u].data(), level[i + 1u].size() );
				next.push_back( h.finalize() );
			} else {
				// RFC 6962 style odd-node promotion preserves collision resistance with 0x00/0x01 domain tags.
				next.push_back( level[i] );
			}
		}
		level = std::move( next );
		++height;
	}
	outTreeHeight = height;
	return level[0];
}

[[nodiscard]] inline Sha256Bytes computeOutputsTreeDigest( const std::vector<CasOutputEntry>& sortedOutputs ) {
	engine::persistence::frontier::Sha256 h;
	static constexpr std::string_view kTag = "orra.merkle.cas.outputs.v1";
	appendLenPrefixed( h, kTag );
	appendUint64Le( h, static_cast<uint64_t>( sortedOutputs.size() ) );
	for ( const auto& entry : sortedOutputs ) {
		appendLenPrefixed( h, entry.logicalPath );
		appendUint64Le( h, entry.sizeBytes );
		const uint8_t execByte = entry.executable ? 1u : 0u;
		h.update( &execByte, 1u );
		h.update( entry.sha256.data(), entry.sha256.size() );
	}
	return h.finalize();
}

[[nodiscard]] inline MerkleBuildResult<engine::fx::Unit>
atomicWriteFileFsync( const std::filesystem::path& targetPath, std::span<const uint8_t> data,
					  uint32_t mode = 0644u ) {
	if ( targetPath.empty() ) {
		return merkleErr<engine::fx::Unit>( MerkleBuildStatus::InvalidArgument, {}, {},
											"atomicWriteFileFsync target path must not be empty" );
	}
	const std::filesystem::path parent = targetPath.parent_path();
	if ( auto dirRes = ensureDirectoryExists( parent ); !dirRes ) {
		return dirRes;
	}

	const std::string tmpName = "." + targetPath.filename().string() + ".tmp." +
								std::to_string( static_cast<long long>( ::getpid() ) ) + "." +
								std::to_string( nextTempNonce() );
	const std::filesystem::path tmpPath = parent.empty() ? std::filesystem::path( tmpName ) : ( parent / tmpName );

	const int fd =
		::open( tmpPath.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, static_cast<mode_t>( mode ) );
	if ( fd < 0 ) {
		const int err = errno;
		return merkleErr<engine::fx::Unit>( MerkleBuildStatus::IoError, {}, tmpPath.string(),
											std::string( "open(tmp) failed: " ) + std::strerror( err ) );
	}

	if ( !data.empty() && !writeAllFd( fd, data.data(), data.size() ) ) {
		const int err = errno;
		::close( fd );
		(void)::unlink( tmpPath.c_str() );
		return merkleErr<engine::fx::Unit>( MerkleBuildStatus::IoError, {}, tmpPath.string(),
											std::string( "write(tmp) failed: " ) + std::strerror( err ) );
	}

	(void)::fchmod( fd, static_cast<mode_t>( mode ) );
	if ( !fsyncFd( fd ) ) {
		const int err = errno;
		::close( fd );
		(void)::unlink( tmpPath.c_str() );
		return merkleErr<engine::fx::Unit>( MerkleBuildStatus::IoError, {}, tmpPath.string(),
											std::string( "fsync(tmp) failed: " ) + std::strerror( err ) );
	}
	::close( fd );

	if ( ::rename( tmpPath.c_str(), targetPath.c_str() ) != 0 ) {
		const int err = errno;
		(void)::unlink( tmpPath.c_str() );
		return merkleErr<engine::fx::Unit>( MerkleBuildStatus::IoError, {}, targetPath.string(),
											std::string( "rename() failed: " ) + std::strerror( err ) );
	}

	(void)fsyncDirectory( parent );
	return merkleOk<engine::fx::Unit>( engine::fx::Unit{} );
}

[[nodiscard]] inline MerkleBuildResult<engine::fx::Unit>
atomicCopyFileVerified( const std::filesystem::path& srcPath, const std::filesystem::path& dstPath,
						const Sha256Bytes& expectedSha256, uint64_t expectedSizeBytes, bool executable ) {
	const std::filesystem::path parent = dstPath.parent_path();
	if ( auto dirRes = ensureDirectoryExists( parent ); !dirRes ) {
		return dirRes;
	}

	const int srcFd = ::open( srcPath.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW );
	if ( srcFd < 0 ) {
		const int err = errno;
		return merkleErr<engine::fx::Unit>( MerkleBuildStatus::IoError, {}, srcPath.string(),
											std::string( "open(cas src) failed: " ) + std::strerror( err ) );
	}

	const uint32_t mode = executable ? 0755u : 0644u;
	const std::string tmpName = "." + dstPath.filename().string() + ".mat." +
								std::to_string( static_cast<long long>( ::getpid() ) ) + "." +
								std::to_string( nextTempNonce() );
	const std::filesystem::path tmpPath = parent.empty() ? std::filesystem::path( tmpName ) : ( parent / tmpName );

	const int dstFd =
		::open( tmpPath.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, static_cast<mode_t>( mode ) );
	if ( dstFd < 0 ) {
		const int err = errno;
		::close( srcFd );
		return merkleErr<engine::fx::Unit>( MerkleBuildStatus::IoError, {}, tmpPath.string(),
											std::string( "open(materialize tmp) failed: " ) + std::strerror( err ) );
	}

	engine::persistence::frontier::Sha256 hasher;
	std::array<uint8_t, 65536> buf{};
	uint64_t copiedBytes = 0u;
	bool ioFailed = false;
	int ioErrno = 0;

	for ( ;; ) {
		const ssize_t n = ::read( srcFd, buf.data(), buf.size() );
		if ( n > 0 ) {
			const size_t count = static_cast<size_t>( n );
			if ( !writeAllFd( dstFd, buf.data(), count ) ) {
				ioFailed = true;
				ioErrno = errno;
				break;
			}
			hasher.update( buf.data(), count );
			copiedBytes += static_cast<uint64_t>( count );
		} else if ( n == 0 ) {
			break;
		} else if ( errno == EINTR ) {
			continue;
		} else {
			ioFailed = true;
			ioErrno = errno;
			break;
		}
	}
	::close( srcFd );

	if ( ioFailed ) {
		::close( dstFd );
		(void)::unlink( tmpPath.c_str() );
		return merkleErr<engine::fx::Unit>( MerkleBuildStatus::IoError, {}, dstPath.string(),
											std::string( "materialize copy failed: " ) + std::strerror( ioErrno ) );
	}

	const Sha256Bytes copiedDigest = hasher.finalize();
	if ( copiedBytes != expectedSizeBytes || copiedDigest != expectedSha256 ) {
		::close( dstFd );
		(void)::unlink( tmpPath.c_str() );
		return merkleErr<engine::fx::Unit>(
			MerkleBuildStatus::CasCorrupt, {}, srcPath.string(),
			"CAS payload failed streaming SHA-256 verification during materialization" );
	}

	(void)::fchmod( dstFd, static_cast<mode_t>( mode ) );
	if ( !fsyncFd( dstFd ) ) {
		const int err = errno;
		::close( dstFd );
		(void)::unlink( tmpPath.c_str() );
		return merkleErr<engine::fx::Unit>( MerkleBuildStatus::IoError, {}, tmpPath.string(),
											std::string( "fsync(materialize tmp) failed: " ) + std::strerror( err ) );
	}
	::close( dstFd );

	if ( ::rename( tmpPath.c_str(), dstPath.c_str() ) != 0 ) {
		const int err = errno;
		(void)::unlink( tmpPath.c_str() );
		return merkleErr<engine::fx::Unit>( MerkleBuildStatus::IoError, {}, dstPath.string(),
											std::string( "rename(materialize) failed: " ) + std::strerror( err ) );
	}
	(void)fsyncDirectory( parent );
	return merkleOk<engine::fx::Unit>( engine::fx::Unit{} );
}

[[nodiscard]] inline MerkleBuildResult<bool> filesByteEqual( const std::filesystem::path& pathA,
															 const std::filesystem::path& pathB,
															 uint64_t& outBytesCompared ) {
	outBytesCompared = 0u;
	struct stat stA{};
	struct stat stB{};
	if ( ::lstat( pathA.c_str(), &stA ) != 0 ) {
		const int err = errno;
		return merkleErr<bool>( MerkleBuildStatus::IoError, {}, pathA.string(),
								std::string( "lstat(A) failed: " ) + std::strerror( err ) );
	}
	if ( ::lstat( pathB.c_str(), &stB ) != 0 ) {
		const int err = errno;
		return merkleErr<bool>( MerkleBuildStatus::IoError, {}, pathB.string(),
								std::string( "lstat(B) failed: " ) + std::strerror( err ) );
	}
	if ( !S_ISREG( stA.st_mode ) || !S_ISREG( stB.st_mode ) ) {
		return merkleErr<bool>( MerkleBuildStatus::VerificationFailed, {}, pathA.string(),
								"parity comparison expects regular files" );
	}
	if ( stA.st_size != stB.st_size ) {
		return merkleOk<bool>( false );
	}

	const int fdA = ::open( pathA.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW );
	if ( fdA < 0 ) {
		const int err = errno;
		return merkleErr<bool>( MerkleBuildStatus::IoError, {}, pathA.string(),
								std::string( "open(A) failed: " ) + std::strerror( err ) );
	}
	const int fdB = ::open( pathB.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW );
	if ( fdB < 0 ) {
		const int err = errno;
		::close( fdA );
		return merkleErr<bool>( MerkleBuildStatus::IoError, {}, pathB.string(),
								std::string( "open(B) failed: " ) + std::strerror( err ) );
	}

	std::array<uint8_t, 65536> bufA{};
	std::array<uint8_t, 65536> bufB{};
	bool identical = true;

	auto readExact = []( int fd, uint8_t* dst, size_t maxBytes, ssize_t& outRead ) -> bool {
		size_t got = 0u;
		while ( got < maxBytes ) {
			const ssize_t n = ::read( fd, dst + got, maxBytes - got );
			if ( n > 0 ) {
				got += static_cast<size_t>( n );
			} else if ( n == 0 ) {
				break;
			} else if ( errno == EINTR ) {
				continue;
			} else {
				return false;
			}
		}
		outRead = static_cast<ssize_t>( got );
		return true;
	};

	for ( ;; ) {
		ssize_t nA = 0;
		ssize_t nB = 0;
		if ( !readExact( fdA, bufA.data(), bufA.size(), nA ) ||
			 !readExact( fdB, bufB.data(), bufB.size(), nB ) ) {
			const int err = errno;
			::close( fdA );
			::close( fdB );
			return merkleErr<bool>( MerkleBuildStatus::IoError, {}, pathA.string(),
									std::string( "read() failed during byte parity comparison: " ) +
										std::strerror( err ) );
		}
		if ( nA != nB ) {
			identical = false;
			break;
		}
		if ( nA == 0 ) {
			break;
		}
		if ( std::memcmp( bufA.data(), bufB.data(), static_cast<size_t>( nA ) ) != 0 ) {
			identical = false;
			break;
		}
		outBytesCompared += static_cast<uint64_t>( nA );
	}

	::close( fdA );
	::close( fdB );
	return merkleOk<bool>( identical );
}

[[nodiscard]] inline std::vector<std::string>
buildChildEnvStrings( const std::vector<std::pair<std::string, std::string>>& extraEnv ) {
	std::map<std::string, std::string> envMap;
#if defined( __APPLE__ )
	char** baseEnv = *_NSGetEnviron();
#else
	char** baseEnv = environ;
#endif
	if ( baseEnv != nullptr ) {
		for ( char** it = baseEnv; *it != nullptr; ++it ) {
			const std::string_view entry( *it );
			const size_t eq = entry.find( '=' );
			if ( eq != std::string_view::npos && eq > 0u ) {
				envMap[std::string( entry.substr( 0u, eq ) )] = std::string( entry.substr( eq + 1u ) );
			}
		}
	}
	for ( const auto& [k, v] : extraEnv ) {
		if ( !k.empty() ) {
			envMap[k] = v;
		}
	}
	std::vector<std::string> out;
	out.reserve( envMap.size() );
	for ( const auto& [k, v] : envMap ) {
		std::string line;
		line.reserve( k.size() + 1u + v.size() );
		line.append( k );
		line.push_back( '=' );
		line.append( v );
		out.push_back( std::move( line ) );
	}
	return out;
}

[[nodiscard]] inline std::string expandSingleToken( std::string_view arg, const ActionExecutionContext& ctx ) {
	std::string out;
	out.reserve( arg.size() + 64u );
	size_t pos = 0u;
	while ( pos < arg.size() ) {
		const size_t open = arg.find( "${", pos );
		if ( open == std::string_view::npos ) {
			out.append( arg.substr( pos ) );
			break;
		}
		out.append( arg.substr( pos, open - pos ) );
		const size_t close = arg.find( '}', open + 2u );
		if ( close == std::string_view::npos ) {
			out.append( arg.substr( open ) );
			break;
		}
		const std::string_view expr = arg.substr( open + 2u, close - ( open + 2u ) );
		if ( expr == "OUT_DIR" ) {
			out.append( ctx.sandboxOutputDir.string() );
		} else if ( expr == "WORKSPACE" ) {
			out.append( ctx.workspaceRoot.string() );
		} else if ( expr == "OUTPUT_ROOT" ) {
			out.append( ctx.outputRoot.string() );
		} else if ( expr.size() > 4u && expr.substr( 0u, 4u ) == "OUT:" ) {
			const std::string_view rel = expr.substr( 4u );
			out.append( ( ctx.sandboxOutputDir / std::filesystem::path( rel ) ).string() );
		} else if ( expr.size() > 3u && expr.substr( 0u, 3u ) == "IN:" ) {
			const std::string_view rel = expr.substr( 3u );
			if ( const MerkleFileLeaf* leaf = ctx.findPinnedInput( rel ) ) {
				out.append( leaf->diskPath.string() );
			} else {
				out.append( ( ctx.workspaceRoot / std::filesystem::path( rel ) ).string() );
			}
		} else {
			out.append( arg.substr( open, close - open + 1u ) );
		}
		pos = close + 1u;
	}
	return out;
}

[[nodiscard]] inline MerkleBuildResult<ActionRunnerResult>
runPosixSpawnAction( const ActionExecutionContext& ctx, uint32_t timeoutMs ) {
	if ( ctx.commandLine.empty() || ctx.commandLine[0].empty() ) {
		return merkleErr<ActionRunnerResult>( MerkleBuildStatus::InvalidArgument, ctx.actionId, {},
											  "action has empty commandLine and no customRunner" );
	}

	int outPipe[2] = { -1, -1 };
	int errPipe[2] = { -1, -1 };
	if ( ::pipe( outPipe ) != 0 ) {
		const int err = errno;
		return merkleErr<ActionRunnerResult>( MerkleBuildStatus::IoError, ctx.actionId, {},
											  std::string( "pipe(stdout) failed: " ) + std::strerror( err ) );
	}
	if ( ::pipe( errPipe ) != 0 ) {
		const int err = errno;
		::close( outPipe[0] );
		::close( outPipe[1] );
		return merkleErr<ActionRunnerResult>( MerkleBuildStatus::IoError, ctx.actionId, {},
											  std::string( "pipe(stderr) failed: " ) + std::strerror( err ) );
	}

	auto setNonBlockCloexec = []( int fd ) {
		const int fdFlags = ::fcntl( fd, F_GETFD );
		if ( fdFlags >= 0 ) {
			(void)::fcntl( fd, F_SETFD, fdFlags | FD_CLOEXEC );
		}
		const int flFlags = ::fcntl( fd, F_GETFL );
		if ( flFlags >= 0 ) {
			(void)::fcntl( fd, F_SETFL, flFlags | O_NONBLOCK );
		}
	};
	setNonBlockCloexec( outPipe[0] );
	setNonBlockCloexec( errPipe[0] );
	(void)::fcntl( outPipe[1], F_SETFD, FD_CLOEXEC );
	(void)::fcntl( errPipe[1], F_SETFD, FD_CLOEXEC );

	posix_spawn_file_actions_t actions{};
	posix_spawnattr_t spawnAttr{};
	(void)::posix_spawn_file_actions_init( &actions );
	(void)::posix_spawnattr_init( &spawnAttr );

	struct SpawnGuard {
		posix_spawn_file_actions_t* act;
		posix_spawnattr_t* attr;
		int outR;
		int outW;
		int errR;
		int errW;
		~SpawnGuard() {
			if ( outR >= 0 ) {
				::close( outR );
			}
			if ( outW >= 0 ) {
				::close( outW );
			}
			if ( errR >= 0 ) {
				::close( errR );
			}
			if ( errW >= 0 ) {
				::close( errW );
			}
			(void)::posix_spawn_file_actions_destroy( act );
			(void)::posix_spawnattr_destroy( attr );
		}
	} guard{ &actions, &spawnAttr, outPipe[0], outPipe[1], errPipe[0], errPipe[1] };

#if defined( __APPLE__ )
	(void)::posix_spawnattr_setflags( &spawnAttr, POSIX_SPAWN_CLOEXEC_DEFAULT | POSIX_SPAWN_SETPGROUP );
#else
	(void)::posix_spawnattr_setflags( &spawnAttr, POSIX_SPAWN_SETPGROUP );
#endif
	(void)::posix_spawnattr_setpgroup( &spawnAttr, 0 );

	(void)::posix_spawn_file_actions_addopen( &actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0 );
	(void)::posix_spawn_file_actions_adddup2( &actions, outPipe[1], STDOUT_FILENO );
	(void)::posix_spawn_file_actions_adddup2( &actions, errPipe[1], STDERR_FILENO );

	std::string cwdStr;
	if ( !ctx.workspaceRoot.empty() ) {
		cwdStr = ctx.workspaceRoot.string();
#if defined( __APPLE__ )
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
#else
		(void)::posix_spawn_file_actions_addchdir_np( &actions, cwdStr.c_str() );
#endif
	}

	std::vector<std::string> expandedArgv;
	expandedArgv.reserve( ctx.commandLine.size() );
	for ( const auto& arg : ctx.commandLine ) {
		expandedArgv.push_back( expandSingleToken( arg, ctx ) );
	}
	std::vector<char*> cArgv;
	cArgv.reserve( expandedArgv.size() + 1u );
	for ( auto& arg : expandedArgv ) {
		cArgv.push_back( arg.data() );
	}
	cArgv.push_back( nullptr );

	std::vector<std::string> envStrings = buildChildEnvStrings( ctx.envVars );
	std::vector<char*> cEnvp;
	cEnvp.reserve( envStrings.size() + 1u );
	for ( auto& entry : envStrings ) {
		cEnvp.push_back( entry.data() );
	}
	cEnvp.push_back( nullptr );

	const uint64_t t0Ns = monotonicNowNs();
	pid_t pid = -1;
	const int spawnRc =
		( expandedArgv[0].find( '/' ) != std::string::npos )
			? ::posix_spawn( &pid, expandedArgv[0].c_str(), &actions, &spawnAttr, cArgv.data(), cEnvp.data() )
			: ::posix_spawnp( &pid, expandedArgv[0].c_str(), &actions, &spawnAttr, cArgv.data(), cEnvp.data() );
	if ( spawnRc != 0 ) {
		return merkleErr<ActionRunnerResult>(
			MerkleBuildStatus::ActionExecutionFailed, ctx.actionId, expandedArgv[0],
			std::string( "posix_spawn failed: " ) + std::strerror( spawnRc ) );
	}

	::close( guard.outW );
	guard.outW = -1;
	::close( guard.errW );
	guard.errW = -1;

	ActionRunnerResult res{};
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
				if ( errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ) {
					break;
				}
				isOpen = false;
				break;
			}
		}
	};

	const uint64_t timeoutNs = static_cast<uint64_t>( timeoutMs ) * 1'000'000ull;
	constexpr uint64_t kPostExitPipeGraceNs = 50'000'000ull;

	while ( outOpen || errOpen || !reaped ) {
		const uint64_t nowNs = monotonicNowNs();
		if ( !reaped && timeoutNs > 0u && ( nowNs - t0Ns ) >= timeoutNs ) {
			res.timedOut = true;
			(void)::kill( -pid, SIGTERM );
			(void)::kill( pid, SIGTERM );
			const uint64_t killDeadline = monotonicNowNs() + 100'000'000ull;
			while ( !reaped ) {
				const pid_t w = ::wait4( pid, &waitStatus, WNOHANG, &ru );
				if ( w == pid ) {
					reaped = true;
					reapedAtNs = monotonicNowNs();
					break;
				}
				if ( monotonicNowNs() >= killDeadline ) {
					(void)::kill( -pid, SIGKILL );
					(void)::kill( pid, SIGKILL );
					(void)::wait4( pid, &waitStatus, 0, &ru );
					reaped = true;
					reapedAtNs = monotonicNowNs();
					break;
				}
				struct pollfd noop{};
				(void)::poll( &noop, 0u, 10 );
			}
			break;
		}

		struct pollfd pfds[2]{};
		nfds_t nfds = 0u;
		if ( outOpen ) {
			pfds[nfds++] = pollfd{ guard.outR, POLLIN, 0 };
		}
		if ( errOpen ) {
			pfds[nfds++] = pollfd{ guard.errR, POLLIN, 0 };
		}

		if ( nfds > 0u ) {
			const int prc = ::poll( pfds, nfds, 20 );
			if ( prc > 0 ) {
				if ( outOpen ) {
					drainPipe( guard.outR, res.stdoutText, outOpen );
				}
				if ( errOpen ) {
					drainPipe( guard.errR, res.stderrText, errOpen );
				}
			}
		} else if ( !reaped ) {
			struct pollfd noop{};
			(void)::poll( &noop, 0u, 10 );
		}

		if ( !reaped ) {
			const pid_t w = ::wait4( pid, &waitStatus, WNOHANG, &ru );
			if ( w == pid ) {
				reaped = true;
				reapedAtNs = monotonicNowNs();
				if ( outOpen ) {
					drainPipe( guard.outR, res.stdoutText, outOpen );
				}
				if ( errOpen ) {
					drainPipe( guard.errR, res.stderrText, errOpen );
				}
			}
		} else if ( ( monotonicNowNs() - reapedAtNs ) >= kPostExitPipeGraceNs ) {
			break;
		}
	}

	if ( outOpen ) {
		drainPipe( guard.outR, res.stdoutText, outOpen );
	}
	if ( errOpen ) {
		drainPipe( guard.errR, res.stderrText, errOpen );
	}

	if ( WIFEXITED( waitStatus ) ) {
		res.exitCode = WEXITSTATUS( waitStatus );
	} else if ( WIFSIGNALED( waitStatus ) ) {
		res.termSignal = WTERMSIG( waitStatus );
		res.exitCode = 128 + res.termSignal;
	}

	if ( res.timedOut ) {
		return merkleErr<ActionRunnerResult>(
			MerkleBuildStatus::SubprocessTimedOut, ctx.actionId, expandedArgv[0],
			"subprocess exceeded timeout of " + std::to_string( timeoutMs ) + " ms" );
	}
	return merkleOk<ActionRunnerResult>( std::move( res ) );
}

} // namespace detail

// ============================================================================
// Immutable Merkle Input Snapshot Builder & Verifier
// ============================================================================

class MerkleInputSnapshotBuilder {
public:
	[[nodiscard]] static MerkleBuildResult<MerkleFileLeaf>
	hashSingleInput( std::string logicalPath, const std::filesystem::path& diskPath,
					 bool rejectSymlinks = true ) {
		auto normRes = detail::normalizeLogicalRelPath( logicalPath );
		if ( !normRes ) {
			return merkleErr<MerkleFileLeaf>( std::move( normRes ).error() );
		}
		uint64_t sizeBytes = 0u;
		bool executable = false;
		auto hashRes = detail::hashRegularFileStreaming( diskPath, sizeBytes, executable, rejectSymlinks );
		if ( !hashRes ) {
			return merkleErr<MerkleFileLeaf>( std::move( hashRes ).error() );
		}
		MerkleFileLeaf leaf{};
		leaf.logicalPath = std::move( normRes ).value();
		leaf.diskPath = diskPath;
		leaf.sizeBytes = sizeBytes;
		leaf.sha256 = hashRes.value();
		leaf.sha256Hex = sha256ToHex( leaf.sha256 );
		leaf.executable = executable;
		return merkleOk<MerkleFileLeaf>( std::move( leaf ) );
	}

	[[nodiscard]] static MerkleBuildResult<MerkleInputSnapshot>
	buildFromLogicalPaths( const std::filesystem::path& workspaceRoot,
						   const std::vector<std::string>& logicalPaths, uint32_t hashThreads = 1u ) {
		std::vector<std::string> normalized;
		normalized.reserve( logicalPaths.size() );
		for ( const auto& p : logicalPaths ) {
			auto norm = detail::normalizeLogicalRelPath( p );
			if ( !norm ) {
				return merkleErr<MerkleInputSnapshot>( std::move( norm ).error() );
			}
			normalized.push_back( std::move( norm ).value() );
		}
		std::sort( normalized.begin(), normalized.end() );
		normalized.erase( std::unique( normalized.begin(), normalized.end() ), normalized.end() );

		const size_t count = normalized.size();
		std::vector<MerkleFileLeaf> leaves( count );
		std::vector<std::optional<MerkleBuildError>> errors( count );

		const uint32_t effectiveThreads =
			( count >= 4u && hashThreads > 1u )
				? std::min<uint32_t>( hashThreads, static_cast<uint32_t>( count ) )
				: 1u;

		auto hashIndex = [&]( size_t i ) {
			const std::filesystem::path diskPath = workspaceRoot / std::filesystem::path( normalized[i] );
			auto res = hashSingleInput( normalized[i], diskPath );
			if ( !res ) {
				errors[i] = std::move( res ).error();
			} else {
				leaves[i] = std::move( res ).value();
			}
		};

		if ( effectiveThreads == 1u ) {
			for ( size_t i = 0u; i < count; ++i ) {
				hashIndex( i );
			}
		} else {
			std::atomic<size_t> nextIdx{ 0u };
			std::vector<std::thread> workers;
			workers.reserve( effectiveThreads );
			for ( uint32_t t = 0u; t < effectiveThreads; ++t ) {
				workers.emplace_back( [&]() {
					for ( ;; ) {
						const size_t i = nextIdx.fetch_add( 1u, std::memory_order_relaxed );
						if ( i >= count ) {
							break;
						}
						hashIndex( i );
					}
				} );
			}
			for ( auto& worker : workers ) {
				worker.join();
			}
		}

		for ( size_t i = 0u; i < count; ++i ) {
			if ( errors[i].has_value() ) {
				return merkleErr<MerkleInputSnapshot>( std::move( *errors[i] ) );
			}
		}

		MerkleInputSnapshot snapshot{};
		snapshot.leaves = std::move( leaves );
		snapshot.rootHash = detail::computeBinaryMerkleRoot( snapshot.leaves, snapshot.treeHeight );
		snapshot.rootHex = sha256ToHex( snapshot.rootHash );
		return merkleOk<MerkleInputSnapshot>( std::move( snapshot ) );
	}

	[[nodiscard]] static MerkleBuildResult<MerkleInputSnapshot>
	buildFromDiskPaths( const std::filesystem::path& workspaceRoot,
						const std::vector<std::filesystem::path>& inputPaths, uint32_t hashThreads = 1u ) {
		std::vector<std::string> logicalPaths;
		logicalPaths.reserve( inputPaths.size() );
		for ( const auto& p : inputPaths ) {
			std::string relStr;
			if ( p.is_absolute() && !workspaceRoot.empty() ) {
				std::error_code ec;
				const std::filesystem::path rel = std::filesystem::relative( p, workspaceRoot, ec );
				if ( ec ) {
					return merkleErr<MerkleInputSnapshot>(
						MerkleBuildStatus::InvalidArgument, {}, p.string(),
						"failed to relativize input path against workspaceRoot: " + ec.message() );
				}
				relStr = rel.generic_string();
			} else {
				relStr = p.generic_string();
			}
			logicalPaths.push_back( std::move( relStr ) );
		}
		return buildFromLogicalPaths( workspaceRoot, logicalPaths, hashThreads );
	}

	[[nodiscard]] static bool verifySnapshotRoot( const MerkleInputSnapshot& snapshot ) noexcept {
		for ( size_t i = 1u; i < snapshot.leaves.size(); ++i ) {
			if ( !( snapshot.leaves[i - 1u].logicalPath < snapshot.leaves[i].logicalPath ) ) {
				return false;
			}
		}
		uint32_t recomputedHeight = 0u;
		const Sha256Bytes recomputed = detail::computeBinaryMerkleRoot( snapshot.leaves, recomputedHeight );
		return recomputed == snapshot.rootHash && recomputedHeight == snapshot.treeHeight &&
			   sha256ToHex( recomputed ) == snapshot.rootHex;
	}

	// Reads an input leaf from disk and verifies the bytes match the pinned SHA-256 digest.
	[[nodiscard]] static MerkleBuildResult<std::vector<uint8_t>>
	readVerifiedInputBytes( const MerkleFileLeaf& leaf ) {
		Sha256Bytes actualDigest{};
		auto bytesRes = detail::readRegularFileBytes( leaf.diskPath, &actualDigest, true );
		if ( !bytesRes ) {
			return bytesRes;
		}
		if ( static_cast<uint64_t>( bytesRes.value().size() ) != leaf.sizeBytes || actualDigest != leaf.sha256 ) {
			return merkleErr<std::vector<uint8_t>>(
				MerkleBuildStatus::InputChangedMidBuild, {}, leaf.logicalPath,
				"input file digest changed on disk relative to pinned Merkle snapshot" );
		}
		return bytesRes;
	}
};

// ============================================================================
// Deterministic Action Key Computation
// actionKey = SHA256(toolDigest || commandLine || sorted(inputPath -> sha256)
//                    || sorted(declaredOutputs) || envFingerprint)
// ============================================================================

[[nodiscard]] inline BuildActionKey computeBuildActionKey( const BuildActionSpec& spec,
														   const std::vector<MerkleFileLeaf>& pinnedInputs ) {
	engine::persistence::frontier::Sha256 h;
	static constexpr std::string_view kDomainTag = "orra.merkle.actionkey.v1";
	detail::appendLenPrefixed( h, kDomainTag );

	const uint8_t kindByte = static_cast<uint8_t>( spec.kind );
	h.update( &kindByte, 1u );
	detail::appendLenPrefixed( h, spec.toolDigest );

	detail::appendUint64Le( h, static_cast<uint64_t>( spec.commandLine.size() ) );
	for ( const auto& arg : spec.commandLine ) {
		detail::appendLenPrefixed( h, arg );
	}

	std::vector<const MerkleFileLeaf*> sortedInputs;
	sortedInputs.reserve( pinnedInputs.size() );
	for ( const auto& leaf : pinnedInputs ) {
		sortedInputs.push_back( &leaf );
	}
	std::sort( sortedInputs.begin(), sortedInputs.end(), []( const MerkleFileLeaf* a, const MerkleFileLeaf* b ) {
		return a->logicalPath < b->logicalPath;
	} );
	detail::appendUint64Le( h, static_cast<uint64_t>( sortedInputs.size() ) );
	for ( const MerkleFileLeaf* leaf : sortedInputs ) {
		detail::appendLenPrefixed( h, leaf->logicalPath );
		h.update( leaf->sha256.data(), leaf->sha256.size() );
		const uint8_t execByte = leaf->executable ? 1u : 0u;
		h.update( &execByte, 1u );
	}

	std::vector<std::string> sortedOutputs;
	sortedOutputs.reserve( spec.declaredOutputs.size() );
	for ( const auto& outPath : spec.declaredOutputs ) {
		auto normOut = detail::normalizeLogicalRelPath( outPath );
		sortedOutputs.push_back( normOut ? std::move( normOut ).value() : outPath );
	}
	std::sort( sortedOutputs.begin(), sortedOutputs.end() );
	sortedOutputs.erase( std::unique( sortedOutputs.begin(), sortedOutputs.end() ), sortedOutputs.end() );
	detail::appendUint64Le( h, static_cast<uint64_t>( sortedOutputs.size() ) );
	for ( const auto& outPath : sortedOutputs ) {
		detail::appendLenPrefixed( h, outPath );
	}
	const uint8_t execOutByte = spec.executableOutput ? 1u : 0u;
	h.update( &execOutByte, 1u );

	detail::appendLenPrefixed( h, spec.envFingerprint );

	std::vector<std::pair<std::string, std::string>> sortedEnv = spec.envVars;
	std::sort( sortedEnv.begin(), sortedEnv.end() );
	detail::appendUint64Le( h, static_cast<uint64_t>( sortedEnv.size() ) );
	for ( const auto& [k, v] : sortedEnv ) {
		detail::appendLenPrefixed( h, k );
		detail::appendLenPrefixed( h, v );
	}

	BuildActionKey key{};
	key.digest = h.finalize();
	key.hex = sha256ToHex( key.digest );
	return key;
}

// ============================================================================
// Cross-Build Single-Flight Action Deduplicator (Kernel flock, Zero Polling)
// ============================================================================

class InFlightActionDeduplicator {
	std::filesystem::path dedupDir_{};

public:
	class ScopedLock {
		int fd_ = -1;
		std::filesystem::path lockPath_{};
		bool waitedForPeer_ = false;
		uint64_t waitedUs_ = 0u;

	public:
		ScopedLock() noexcept = default;
		ScopedLock( int fd, std::filesystem::path lockPath, bool waitedForPeer, uint64_t waitedUs ) noexcept
			: fd_( fd ), lockPath_( std::move( lockPath ) ), waitedForPeer_( waitedForPeer ),
			  waitedUs_( waitedUs ) {}

		ScopedLock( const ScopedLock& ) = delete;
		ScopedLock& operator=( const ScopedLock& ) = delete;

		ScopedLock( ScopedLock&& other ) noexcept
			: fd_( std::exchange( other.fd_, -1 ) ), lockPath_( std::move( other.lockPath_ ) ),
			  waitedForPeer_( std::exchange( other.waitedForPeer_, false ) ),
			  waitedUs_( std::exchange( other.waitedUs_, 0u ) ) {}

		ScopedLock& operator=( ScopedLock&& other ) noexcept {
			if ( this != &other ) {
				release();
				fd_ = std::exchange( other.fd_, -1 );
				lockPath_ = std::move( other.lockPath_ );
				waitedForPeer_ = std::exchange( other.waitedForPeer_, false );
				waitedUs_ = std::exchange( other.waitedUs_, 0u );
			}
			return *this;
		}

		~ScopedLock() noexcept { release(); }

		// Releases flock(LOCK_EX) and closes fd without unlinking the lock file,
		// preventing the classic Unix flock+unlink inode race between waiters.
		void release() noexcept {
			if ( fd_ >= 0 ) {
				(void)::flock( fd_, LOCK_UN );
				::close( fd_ );
				fd_ = -1;
			}
		}

		[[nodiscard]] bool isLocked() const noexcept { return fd_ >= 0; }
		[[nodiscard]] bool waitedForPeer() const noexcept { return waitedForPeer_; }
		[[nodiscard]] uint64_t waitedUs() const noexcept { return waitedUs_; }
		[[nodiscard]] const std::filesystem::path& lockPath() const noexcept { return lockPath_; }
	};

	explicit InFlightActionDeduplicator( std::filesystem::path dedupDir ) : dedupDir_( std::move( dedupDir ) ) {}

	[[nodiscard]] const std::filesystem::path& dedupDir() const noexcept { return dedupDir_; }

	[[nodiscard]] std::filesystem::path lockPathFor( const BuildActionKey& actionKey ) const {
		return dedupDir_ / ( actionKey.hex + ".inflight" );
	}

	// Acquires exclusive kernel flock on <dedupDir>/<actionKey>.inflight.
	// If another thread or process holds the lock, parks inside blocking flock(LOCK_EX)
	// with ZERO busy-polling until the leader publishes to CAS and releases the lock.
	[[nodiscard]] MerkleBuildResult<ScopedLock> acquire( const BuildActionKey& actionKey ) const {
		if ( actionKey.hex.size() != 64u ) {
			return merkleErr<ScopedLock>( MerkleBuildStatus::InvalidArgument, {}, {},
										  "invalid actionKey hex passed to InFlightActionDeduplicator" );
		}
		if ( auto dirRes = detail::ensureDirectoryExists( dedupDir_ ); !dirRes ) {
			return merkleErr<ScopedLock>( std::move( dirRes ).error() );
		}

		const std::filesystem::path lockPath = lockPathFor( actionKey );
		const int fd = ::open( lockPath.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, static_cast<mode_t>( 0644 ) );
		if ( fd < 0 ) {
			const int err = errno;
			return merkleErr<ScopedLock>( MerkleBuildStatus::DedupLockFailed, {}, lockPath.string(),
										  std::string( "open(inflight lock) failed: " ) + std::strerror( err ) );
		}

		bool waitedForPeer = false;
		uint64_t waitedUs = 0u;

		for ( ;; ) {
			if ( ::flock( fd, LOCK_EX | LOCK_NB ) == 0 ) {
				break;
			}
			const int nbErr = errno;
			if ( nbErr == EINTR ) {
				continue;
			}
			if ( nbErr == EWOULDBLOCK || nbErr == EAGAIN ) {
				waitedForPeer = true;
				const uint64_t waitStartUs = detail::monotonicNowUs();
				for ( ;; ) {
					if ( ::flock( fd, LOCK_EX ) == 0 ) {
						break;
					}
					const int blkErr = errno;
					if ( blkErr == EINTR ) {
						continue;
					}
					::close( fd );
					return merkleErr<ScopedLock>(
						MerkleBuildStatus::DedupLockFailed, {}, lockPath.string(),
						std::string( "blocking flock(LOCK_EX) failed: " ) + std::strerror( blkErr ) );
				}
				waitedUs = detail::monotonicNowUs() - waitStartUs;
				break;
			}
			::close( fd );
			return merkleErr<ScopedLock>( MerkleBuildStatus::DedupLockFailed, {}, lockPath.string(),
										  std::string( "flock(LOCK_EX|LOCK_NB) failed: " ) +
											  std::strerror( nbErr ) );
		}

		return merkleOk<ScopedLock>( ScopedLock( fd, lockPath, waitedForPeer, waitedUs ) );
	}
};

// ============================================================================
// Content-Addressed Action Store (<casRoot>/<aa>/<bb>/<actionKey>/)
// Atomic Publication (tmp -> fsync -> rename) & Strict Verified Lookup
// ============================================================================

class ContentAddressedActionStore {
	std::filesystem::path casRoot_{};

	[[nodiscard]] static std::string serializeManifestJson( const CasArtifactManifest& manifest ) {
		std::string out;
		out.reserve( 512u + manifest.outputs.size() * 192u );
		out.append( "{\n" );
		out.append( "  \"schema_version\": " );
		out.append( std::to_string( manifest.schemaVersion ) );
		out.append( ",\n  \"action_id\": " );
		detail::appendJsonEscaped( out, manifest.actionId );
		out.append( ",\n  \"action_key\": " );
		detail::appendJsonEscaped( out, manifest.actionKeyHex );
		out.append( ",\n  \"input_snapshot_root\": " );
		detail::appendJsonEscaped( out, manifest.inputSnapshotRootHex );
		out.append( ",\n  \"tool_digest\": " );
		detail::appendJsonEscaped( out, manifest.toolDigest );
		out.append( ",\n  \"outputs_tree_sha256\": " );
		detail::appendJsonEscaped( out, manifest.outputsTreeHex );
		out.append( ",\n  \"outputs\": [" );
		for ( size_t i = 0u; i < manifest.outputs.size(); ++i ) {
			const auto& e = manifest.outputs[i];
			if ( i > 0u ) {
				out.push_back( ',' );
			}
			out.append( "\n    {\n      \"logical_path\": " );
			detail::appendJsonEscaped( out, e.logicalPath );
			out.append( ",\n      \"size_bytes\": " );
			out.append( std::to_string( e.sizeBytes ) );
			out.append( ",\n      \"sha256\": " );
			detail::appendJsonEscaped( out, e.sha256Hex );
			out.append( ",\n      \"executable\": " );
			out.append( e.executable ? "true" : "false" );
			out.append( "\n    }" );
		}
		if ( !manifest.outputs.empty() ) {
			out.append( "\n  " );
		}
		out.append( "]\n}\n" );
		return out;
	}

public:
	explicit ContentAddressedActionStore( std::filesystem::path casRoot ) : casRoot_( std::move( casRoot ) ) {}

	[[nodiscard]] const std::filesystem::path& casRoot() const noexcept { return casRoot_; }

	[[nodiscard]] std::filesystem::path entryDirFor( const BuildActionKey& key ) const {
		return casRoot_ / key.shardPrefixA() / key.shardPrefixB() / key.hex;
	}

	[[nodiscard]] MerkleBuildResult<std::filesystem::path> createStagingDir( const BuildActionKey& key ) const {
		const std::filesystem::path tmpRoot = casRoot_ / "tmp";
		if ( auto dirRes = detail::ensureDirectoryExists( tmpRoot ); !dirRes ) {
			return merkleErr<std::filesystem::path>( std::move( dirRes ).error() );
		}
		const std::string name = "stage." + key.hex.substr( 0u, std::min<size_t>( 16u, key.hex.size() ) ) + "." +
								 std::to_string( static_cast<long long>( ::getpid() ) ) + "." +
								 std::to_string( detail::nextTempNonce() );
		const std::filesystem::path stageDir = tmpRoot / name;
		if ( auto filesDirRes = detail::ensureDirectoryExists( stageDir / "files" ); !filesDirRes ) {
			return merkleErr<std::filesystem::path>( std::move( filesDirRes ).error() );
		}
		return merkleOk<std::filesystem::path>( stageDir );
	}

	[[nodiscard]] MerkleBuildResult<CasArtifactManifest> lookupVerified( const BuildActionKey& key,
																		 bool strictByteVerify = true ) const {
		if ( key.hex.size() != 64u ) {
			return merkleErr<CasArtifactManifest>( MerkleBuildStatus::InvalidArgument, {}, {},
												   "invalid actionKey hex passed to lookupVerified" );
		}
		const std::filesystem::path entryDir = entryDirFor( key );
		const std::filesystem::path manifestPath = entryDir / "manifest.json";

		struct stat st{};
		if ( ::lstat( manifestPath.c_str(), &st ) != 0 ) {
			const int err = errno;
			if ( err == ENOENT || err == ENOTDIR ) {
				return merkleErr<CasArtifactManifest>( MerkleBuildStatus::CasMiss, {}, manifestPath.string(),
													   "CAS entry not present" );
			}
			return merkleErr<CasArtifactManifest>( MerkleBuildStatus::IoError, {}, manifestPath.string(),
												   std::string( "lstat(manifest.json) failed: " ) +
													   std::strerror( err ) );
		}
		if ( S_ISLNK( st.st_mode ) || !S_ISREG( st.st_mode ) ) {
			return merkleErr<CasArtifactManifest>( MerkleBuildStatus::CasCorrupt, {}, manifestPath.string(),
												   "CAS manifest.json is not a regular file" );
		}

		auto manifestBytes = detail::readRegularFileBytes( manifestPath, nullptr, true );
		if ( !manifestBytes ) {
			return merkleErr<CasArtifactManifest>( MerkleBuildStatus::CasCorrupt, {}, manifestPath.string(),
												   manifestBytes.error().format() );
		}
		const std::string_view jsonText( reinterpret_cast<const char*>( manifestBytes.value().data() ),
										 manifestBytes.value().size() );
		auto parsed = engine::core::parseConfigJson( jsonText, manifestPath.string() );
		if ( !parsed || !parsed.value().isObject() ) {
			return merkleErr<CasArtifactManifest>(
				MerkleBuildStatus::CasCorrupt, {}, manifestPath.string(),
				parsed ? "CAS manifest root must be a JSON object" : parsed.error().format() );
		}

		CasArtifactManifest manifest{};
		manifest.casEntryDir = entryDir;

		engine::core::ConfigReader r( parsed.value().asObject(), manifestPath.string() );
		manifest.schemaVersion = r.requireSchemaVersion( 1u );
		manifest.actionId = r.requireString( "action_id", false );
		manifest.actionKeyHex = r.requireString( "action_key", false );
		manifest.inputSnapshotRootHex = r.requireString( "input_snapshot_root", false );
		manifest.toolDigest = r.requireString( "tool_digest", true );
		manifest.outputsTreeHex = r.requireString( "outputs_tree_sha256", false );
		r.requireObjectArray( "outputs", 1u, 65536u, [&]( size_t, engine::core::ConfigReader& er ) {
			CasOutputEntry entry{};
			entry.logicalPath = er.requireString( "logical_path", false );
			entry.sizeBytes = static_cast<uint64_t>( er.requireInt64AtLeast( "size_bytes", int64_t{ 0 } ) );
			entry.sha256Hex = er.requireString( "sha256", false );
			entry.executable = er.requireBool( "executable" );
			manifest.outputs.push_back( std::move( entry ) );
		} );
		if ( auto stStrict = r.finishStrict(); !stStrict ) {
			return merkleErr<CasArtifactManifest>( MerkleBuildStatus::CasCorrupt, manifest.actionId,
												   manifestPath.string(),
												   "CAS manifest schema error: " + stStrict.error().format() );
		}

		if ( manifest.actionKeyHex != key.hex ) {
			return merkleErr<CasArtifactManifest>( MerkleBuildStatus::CasCorrupt, manifest.actionId,
												   manifestPath.string(),
												   "CAS manifest action_key does not match lookup key" );
		}
		const auto expectedTreeDigest = sha256FromHex( manifest.outputsTreeHex );
		if ( !expectedTreeDigest.has_value() ) {
			return merkleErr<CasArtifactManifest>( MerkleBuildStatus::CasCorrupt, manifest.actionId,
												   manifestPath.string(),
												   "CAS manifest has malformed outputs_tree_sha256" );
		}
		manifest.outputsTreeSha256 = *expectedTreeDigest;

		std::unordered_set<std::string> seenOutputs;
		for ( auto& entry : manifest.outputs ) {
			auto norm = detail::normalizeLogicalRelPath( entry.logicalPath );
			if ( !norm || norm.value() != entry.logicalPath ) {
				return merkleErr<CasArtifactManifest>( MerkleBuildStatus::CasCorrupt, manifest.actionId,
													   entry.logicalPath,
													   "CAS manifest contains non-canonical output logical_path" );
			}
			if ( !seenOutputs.insert( entry.logicalPath ).second ) {
				return merkleErr<CasArtifactManifest>( MerkleBuildStatus::CasCorrupt, manifest.actionId,
													   entry.logicalPath,
													   "CAS manifest contains duplicate output logical_path" );
			}
			const auto expectedDigest = sha256FromHex( entry.sha256Hex );
			if ( !expectedDigest.has_value() ) {
				return merkleErr<CasArtifactManifest>( MerkleBuildStatus::CasCorrupt, manifest.actionId,
													   entry.logicalPath,
													   "CAS manifest output has malformed sha256 hex" );
			}
			entry.sha256 = *expectedDigest;

			const std::filesystem::path payloadPath =
				entryDir / "files" / std::filesystem::path( entry.logicalPath );
			struct stat payloadSt{};
			if ( ::lstat( payloadPath.c_str(), &payloadSt ) != 0 || S_ISLNK( payloadSt.st_mode ) ||
				 !S_ISREG( payloadSt.st_mode ) || payloadSt.st_size < 0 ) {
				return merkleErr<CasArtifactManifest>( MerkleBuildStatus::CasCorrupt, manifest.actionId,
													   payloadPath.string(),
													   "CAS output payload missing or not a regular file" );
			}
			if ( static_cast<uint64_t>( payloadSt.st_size ) != entry.sizeBytes ) {
				return merkleErr<CasArtifactManifest>( MerkleBuildStatus::CasCorrupt, manifest.actionId,
													   payloadPath.string(),
													   "CAS output payload size mismatch" );
			}
			if ( entry.executable && ( static_cast<uint32_t>( payloadSt.st_mode ) & 0111u ) == 0u ) {
				return merkleErr<CasArtifactManifest>( MerkleBuildStatus::CasCorrupt, manifest.actionId,
													   payloadPath.string(),
													   "CAS executable output missing executable mode bits" );
			}
			if ( strictByteVerify ) {
				uint64_t actualSize = 0u;
				bool actualExec = false;
				auto actualHash = detail::hashRegularFileStreaming( payloadPath, actualSize, actualExec, true );
				if ( !actualHash ) {
					return merkleErr<CasArtifactManifest>( MerkleBuildStatus::CasCorrupt, manifest.actionId,
														   payloadPath.string(), actualHash.error().format() );
				}
				if ( actualSize != entry.sizeBytes || actualHash.value() != entry.sha256 ) {
					return merkleErr<CasArtifactManifest>(
						MerkleBuildStatus::CasCorrupt, manifest.actionId, payloadPath.string(),
						"CAS output payload failed strict SHA-256 integrity verification" );
				}
			}
		}

		std::sort( manifest.outputs.begin(), manifest.outputs.end(),
				   []( const CasOutputEntry& a, const CasOutputEntry& b ) {
					   return a.logicalPath < b.logicalPath;
				   } );
		const Sha256Bytes recomputedTree = detail::computeOutputsTreeDigest( manifest.outputs );
		if ( recomputedTree != manifest.outputsTreeSha256 ) {
			return merkleErr<CasArtifactManifest>( MerkleBuildStatus::CasCorrupt, manifest.actionId,
												   manifestPath.string(),
												   "CAS outputs_tree_sha256 does not match verified outputs" );
		}

		return merkleOk<CasArtifactManifest>( std::move( manifest ) );
	}

	// Publishes staged outputs atomically (tmp -> fsync -> rename) into <casRoot>/<aa>/<bb>/<actionKey>/.
	[[nodiscard]] MerkleBuildResult<CasArtifactManifest>
	publishStaged( const std::filesystem::path& stageDir, const BuildActionKey& key, std::string_view actionId,
				   std::string_view inputSnapshotRootHex, std::string_view toolDigest,
				   const std::vector<std::string>& declaredOutputs, bool executableOutput,
				   bool strictByteVerify = true ) const {
		if ( declaredOutputs.empty() ) {
			return merkleErr<CasArtifactManifest>( MerkleBuildStatus::InvalidArgument, std::string( actionId ),
												   {}, "action must declare at least one output" );
		}

		std::vector<std::string> sortedRelOutputs;
		sortedRelOutputs.reserve( declaredOutputs.size() );
		for ( const auto& rawOut : declaredOutputs ) {
			auto norm = detail::normalizeLogicalRelPath( rawOut );
			if ( !norm ) {
				return merkleErr<CasArtifactManifest>( std::move( norm ).error() );
			}
			sortedRelOutputs.push_back( std::move( norm ).value() );
		}
		std::sort( sortedRelOutputs.begin(), sortedRelOutputs.end() );
		sortedRelOutputs.erase( std::unique( sortedRelOutputs.begin(), sortedRelOutputs.end() ),
								sortedRelOutputs.end() );

		const std::filesystem::path filesRoot = stageDir / "files";
		std::vector<CasOutputEntry> entries;
		entries.reserve( sortedRelOutputs.size() );
		std::set<std::filesystem::path> dirsToFsync;
		dirsToFsync.insert( filesRoot );

		const uint32_t outMode = executableOutput ? 0755u : 0644u;
		for ( const auto& relOut : sortedRelOutputs ) {
			const std::filesystem::path stagedFile = filesRoot / std::filesystem::path( relOut );
			uint64_t sizeBytes = 0u;
			bool detectedExec = false;
			auto digestRes = detail::hashRegularFileStreaming( stagedFile, sizeBytes, detectedExec, true );
			if ( !digestRes ) {
				return merkleErr<CasArtifactManifest>( MerkleBuildStatus::VerificationFailed,
													   std::string( actionId ), stagedFile.string(),
													   "declared output missing or invalid in staging dir: " +
														   digestRes.error().message );
			}
			const int fd = ::open( stagedFile.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW );
			if ( fd < 0 ) {
				const int err = errno;
				return merkleErr<CasArtifactManifest>( MerkleBuildStatus::IoError, std::string( actionId ),
													   stagedFile.string(),
													   std::string( "open(staged output) failed: " ) +
														   std::strerror( err ) );
			}
			(void)::fchmod( fd, static_cast<mode_t>( outMode ) );
			if ( !detail::fsyncFd( fd ) ) {
				const int err = errno;
				::close( fd );
				return merkleErr<CasArtifactManifest>( MerkleBuildStatus::IoError, std::string( actionId ),
													   stagedFile.string(),
													   std::string( "fsync(staged output) failed: " ) +
														   std::strerror( err ) );
			}
			::close( fd );

			for ( std::filesystem::path p = stagedFile.parent_path(); !p.empty() && p != stageDir;
				  p = p.parent_path() ) {
				dirsToFsync.insert( p );
			}

			CasOutputEntry entry{};
			entry.logicalPath = relOut;
			entry.sizeBytes = sizeBytes;
			entry.sha256 = digestRes.value();
			entry.sha256Hex = sha256ToHex( entry.sha256 );
			entry.executable = executableOutput;
			entries.push_back( std::move( entry ) );
		}

		CasArtifactManifest manifest{};
		manifest.schemaVersion = 1u;
		manifest.actionId = std::string( actionId );
		manifest.actionKeyHex = key.hex;
		manifest.inputSnapshotRootHex = std::string( inputSnapshotRootHex );
		manifest.toolDigest = std::string( toolDigest );
		manifest.outputs = std::move( entries );
		manifest.outputsTreeSha256 = detail::computeOutputsTreeDigest( manifest.outputs );
		manifest.outputsTreeHex = sha256ToHex( manifest.outputsTreeSha256 );
		manifest.casEntryDir = entryDirFor( key );

		const std::string manifestJson = serializeManifestJson( manifest );
		const std::filesystem::path stagedManifestPath = stageDir / "manifest.json";
		{
			const int mfd = ::open( stagedManifestPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC,
									static_cast<mode_t>( 0644 ) );
			if ( mfd < 0 ) {
				const int err = errno;
				return merkleErr<CasArtifactManifest>( MerkleBuildStatus::IoError, std::string( actionId ),
													   stagedManifestPath.string(),
													   std::string( "open(staged manifest) failed: " ) +
														   std::strerror( err ) );
			}
			if ( !detail::writeAllFd( mfd, manifestJson.data(), manifestJson.size() ) ) {
				const int err = errno;
				::close( mfd );
				return merkleErr<CasArtifactManifest>( MerkleBuildStatus::IoError, std::string( actionId ),
													   stagedManifestPath.string(),
													   std::string( "write(staged manifest) failed: " ) +
														   std::strerror( err ) );
			}
			if ( !detail::fsyncFd( mfd ) ) {
				const int err = errno;
				::close( mfd );
				return merkleErr<CasArtifactManifest>( MerkleBuildStatus::IoError, std::string( actionId ),
													   stagedManifestPath.string(),
													   std::string( "fsync(staged manifest) failed: " ) +
														   std::strerror( err ) );
			}
			::close( mfd );
		}

		for ( const auto& dirPath : dirsToFsync ) {
			(void)detail::fsyncDirectory( dirPath );
		}
		(void)detail::fsyncDirectory( stageDir );

		const std::filesystem::path finalDir = manifest.casEntryDir;
		if ( auto shardRes = detail::ensureDirectoryExists( finalDir.parent_path() ); !shardRes ) {
			return merkleErr<CasArtifactManifest>( std::move( shardRes ).error() );
		}

		if ( ::rename( stageDir.c_str(), finalDir.c_str() ) != 0 ) {
			const int renameErr = errno;
			if ( renameErr == EEXIST || renameErr == ENOTEMPTY ) {
				auto existing = lookupVerified( key, strictByteVerify );
				if ( existing ) {
					if ( strictByteVerify &&
						 ( existing.value().outputs != manifest.outputs ||
						   existing.value().outputsTreeSha256 != manifest.outputsTreeSha256 ) ) {
						std::error_code rmEc;
						std::filesystem::remove_all( stageDir, rmEc );
						return merkleErr<CasArtifactManifest>(
							MerkleBuildStatus::OutputMismatch, std::string( actionId ), finalDir.string(),
							"non-deterministic action output: existing verified CAS entry differs from freshly "
							"computed outputs for identical actionKey" );
					}
					std::error_code rmEc;
					std::filesystem::remove_all( stageDir, rmEc );
					return existing;
				}
				if ( existing.error().status == MerkleBuildStatus::CasCorrupt ) {
					const std::filesystem::path quarantine =
						casRoot_ / "tmp" /
						( "corrupt." + std::to_string( static_cast<long long>( ::getpid() ) ) + "." +
						  std::to_string( detail::nextTempNonce() ) );
					(void)::rename( finalDir.c_str(), quarantine.c_str() );
					if ( ::rename( stageDir.c_str(), finalDir.c_str() ) == 0 ) {
						std::error_code rmEc;
						std::filesystem::remove_all( quarantine, rmEc );
						(void)detail::fsyncDirectory( finalDir.parent_path() );
						return merkleOk<CasArtifactManifest>( std::move( manifest ) );
					}
				}
			}
			return merkleErr<CasArtifactManifest>( MerkleBuildStatus::IoError, std::string( actionId ),
												   finalDir.string(),
												   std::string( "atomic CAS rename() failed: " ) +
													   std::strerror( renameErr ) );
		}

		(void)detail::fsyncDirectory( finalDir.parent_path() );
		return merkleOk<CasArtifactManifest>( std::move( manifest ) );
	}

	[[nodiscard]] MerkleBuildResult<std::vector<std::filesystem::path>>
	materializeOutputs( const CasArtifactManifest& manifest, const std::filesystem::path& outputRoot,
						bool strictByteVerify = true ) const {
		std::vector<std::filesystem::path> materialized;
		materialized.reserve( manifest.outputs.size() );

		for ( const auto& entry : manifest.outputs ) {
			const std::filesystem::path srcPath =
				manifest.casEntryDir / "files" / std::filesystem::path( entry.logicalPath );
			const std::filesystem::path dstPath = outputRoot / std::filesystem::path( entry.logicalPath );

			// Fast path: skip copy if destination already holds byte-identical verified content.
			bool alreadyMatches = false;
			struct stat dstSt{};
			if ( ::lstat( dstPath.c_str(), &dstSt ) == 0 && !S_ISLNK( dstSt.st_mode ) &&
				 S_ISREG( dstSt.st_mode ) && dstSt.st_size >= 0 &&
				 static_cast<uint64_t>( dstSt.st_size ) == entry.sizeBytes ) {
				const bool dstExec = ( static_cast<uint32_t>( dstSt.st_mode ) & 0111u ) != 0u;
				if ( dstExec == entry.executable ) {
					if ( !strictByteVerify ) {
						alreadyMatches = true;
					} else {
						uint64_t actualSize = 0u;
						bool actualExec = false;
						auto dstHash = detail::hashRegularFileStreaming( dstPath, actualSize, actualExec, true );
						if ( dstHash && actualSize == entry.sizeBytes && dstHash.value() == entry.sha256 ) {
							alreadyMatches = true;
						}
					}
				}
			}

			if ( !alreadyMatches ) {
				auto copyRes = detail::atomicCopyFileVerified( srcPath, dstPath, entry.sha256, entry.sizeBytes,
															   entry.executable );
				if ( !copyRes ) {
					return merkleErr<std::vector<std::filesystem::path>>( std::move( copyRes ).error() );
				}
			}
			materialized.push_back( dstPath );
		}

		return merkleOk<std::vector<std::filesystem::path>>( std::move( materialized ) );
	}
};

// ============================================================================
// Generic Multi-Target Build Graph Executor
//   - Topological DAG scheduling with bounded parallel CPU worker pool
//   - ZERO global compile lock
//   - Immutable Merkle Input Snapshot pinning at build start
//   - Mid-build edit resilience (re-pins & re-runs ONLY the single affected action)
//   - Cross-build single-flight action deduplication via kernel flock(LOCK_EX)
//   - Serial-vs-Parallel byte-identical parity verifier
// ============================================================================

class MerkleBuildExecutor {
	MerkleBuildGraphAndDedupConfig cfg_{};

	struct ValidatedGraph {
		std::vector<size_t> topoOrder{};
		std::vector<std::string> topoActionIds{};
		std::unordered_map<std::string, size_t> actionIndexById{};
		std::unordered_map<std::string, size_t> producerByOutputPath{};
		std::vector<std::vector<size_t>> dependents{};
		std::vector<uint32_t> initialInDegree{};
		std::vector<std::string> externalSourceInputs{};
	};

	[[nodiscard]] static MerkleBuildResult<ValidatedGraph> validateGraphInternal( const BuildGraphSpec& graph ) {
		ValidatedGraph vg{};
		const size_t n = graph.actions.size();
		vg.dependents.resize( n );
		vg.initialInDegree.assign( n, 0u );

		for ( size_t i = 0u; i < n; ++i ) {
			const auto& act = graph.actions[i];
			if ( act.actionId.empty() ) {
				return merkleErr<ValidatedGraph>( MerkleBuildStatus::InvalidArgument, {}, {},
												  "build action has empty actionId" );
			}
			if ( !vg.actionIndexById.emplace( act.actionId, i ).second ) {
				return merkleErr<ValidatedGraph>( MerkleBuildStatus::InvalidArgument, act.actionId, {},
												  "duplicate actionId in build graph" );
			}
			if ( act.declaredOutputs.empty() ) {
				return merkleErr<ValidatedGraph>( MerkleBuildStatus::InvalidArgument, act.actionId, {},
												  "build action must declare at least one output" );
			}
			for ( const auto& rawOut : act.declaredOutputs ) {
				auto normOut = detail::normalizeLogicalRelPath( rawOut );
				if ( !normOut ) {
					return merkleErr<ValidatedGraph>( std::move( normOut ).error() );
				}
				if ( !vg.producerByOutputPath.emplace( normOut.value(), i ).second ) {
					return merkleErr<ValidatedGraph>(
						MerkleBuildStatus::InvalidArgument, act.actionId, normOut.value(),
						"multiple build actions declare the same output logical path" );
				}
			}
			for ( const auto& rawIn : act.declaredInputs ) {
				auto normIn = detail::normalizeLogicalRelPath( rawIn );
				if ( !normIn ) {
					return merkleErr<ValidatedGraph>( std::move( normIn ).error() );
				}
			}
		}

		// Build adjacency edges (explicit dependencies + implicit edges from declaredInputs matching outputs).
		for ( size_t i = 0u; i < n; ++i ) {
			const auto& act = graph.actions[i];
			std::unordered_set<size_t> uniqueDeps;
			for ( const auto& depId : act.dependencies ) {
				const auto it = vg.actionIndexById.find( depId );
				if ( it == vg.actionIndexById.end() ) {
					return merkleErr<ValidatedGraph>( MerkleBuildStatus::ActionNotFound, act.actionId, depId,
													  "action depends on unknown actionId: " + depId );
				}
				if ( it->second == i ) {
					return merkleErr<ValidatedGraph>( MerkleBuildStatus::CycleDetected, act.actionId, {},
													  "action cannot depend on itself" );
				}
				uniqueDeps.insert( it->second );
			}
			for ( const auto& rawIn : act.declaredInputs ) {
				const std::string normIn = detail::normalizeLogicalRelPath( rawIn ).value();
				const auto prodIt = vg.producerByOutputPath.find( normIn );
				if ( prodIt != vg.producerByOutputPath.end() ) {
					if ( prodIt->second == i ) {
						return merkleErr<ValidatedGraph>( MerkleBuildStatus::CycleDetected, act.actionId, normIn,
														  "action cannot consume its own declared output" );
					}
					uniqueDeps.insert( prodIt->second );
				}
			}

			vg.initialInDegree[i] = static_cast<uint32_t>( uniqueDeps.size() );
			for ( const size_t depIdx : uniqueDeps ) {
				vg.dependents[depIdx].push_back( i );
			}
		}

		// Deterministic Kahn topological sort (min-heap ordered lexicographically by actionId).
		auto cmpId = [&]( size_t lhs, size_t rhs ) {
			return graph.actions[lhs].actionId > graph.actions[rhs].actionId;
		};
		std::priority_queue<size_t, std::vector<size_t>, decltype( cmpId )> ready( cmpId );
		std::vector<uint32_t> inDeg = vg.initialInDegree;
		for ( size_t i = 0u; i < n; ++i ) {
			if ( inDeg[i] == 0u ) {
				ready.push( i );
			}
		}

		vg.topoOrder.reserve( n );
		vg.topoActionIds.reserve( n );
		while ( !ready.empty() ) {
			const size_t u = ready.top();
			ready.pop();
			vg.topoOrder.push_back( u );
			vg.topoActionIds.push_back( graph.actions[u].actionId );
			for ( const size_t v : vg.dependents[u] ) {
				if ( --inDeg[v] == 0u ) {
					ready.push( v );
				}
			}
		}

		if ( vg.topoOrder.size() != n ) {
			return merkleErr<ValidatedGraph>( MerkleBuildStatus::CycleDetected, {}, {},
											  "build graph contains a dependency cycle" );
		}

		// Collect unique external source input paths (inputs not produced by any graph action).
		std::set<std::string> extInputs;
		for ( const auto& act : graph.actions ) {
			for ( const auto& rawIn : act.declaredInputs ) {
				const std::string normIn = detail::normalizeLogicalRelPath( rawIn ).value();
				if ( vg.producerByOutputPath.find( normIn ) == vg.producerByOutputPath.end() ) {
					extInputs.insert( normIn );
				}
			}
		}
		vg.externalSourceInputs.assign( extInputs.begin(), extInputs.end() );
		return merkleOk<ValidatedGraph>( std::move( vg ) );
	}

	struct ResolvedInputSlot {
		MerkleFileLeaf leaf{};
		bool isProducedOutput = false;
	};

	[[nodiscard]] MerkleBuildResult<ActionExecutionOutcome>
	executeSingleAction( const BuildActionSpec& spec, const std::vector<ResolvedInputSlot>& initialInputs,
						 const std::filesystem::path& workspaceRoot, const std::filesystem::path& outputRoot,
						 const std::string& snapshotRootHex, const ContentAddressedActionStore& casStore,
						 const InFlightActionDeduplicator& deduplicator ) const {
		const uint64_t actionStartUs = detail::monotonicNowUs();

		ActionExecutionOutcome outcome{};
		outcome.actionId = spec.actionId;

		std::vector<ResolvedInputSlot> currentInputs = initialInputs;
		auto extractLeaves = []( const std::vector<ResolvedInputSlot>& slots ) {
			std::vector<MerkleFileLeaf> leaves;
			leaves.reserve( slots.size() );
			for ( const auto& s : slots ) {
				leaves.push_back( s.leaf );
			}
			std::sort( leaves.begin(), leaves.end(), []( const MerkleFileLeaf& a, const MerkleFileLeaf& b ) {
				return a.logicalPath < b.logicalPath;
			} );
			return leaves;
		};

		auto recordChangedPath = [&]( const std::string& path ) {
			if ( std::find( outcome.changedInputPaths.begin(), outcome.changedInputPaths.end(), path ) ==
				 outcome.changedInputPaths.end() ) {
				outcome.changedInputPaths.push_back( path );
			}
		};

		outcome.initialActionKey = computeBuildActionKey( spec, extractLeaves( currentInputs ) );

		// Pre-execution freshness check on external workspace inputs: if a file already mutated
		// between initial Merkle snapshot and this action's start, re-pin ONLY that leaf now
		// (0 wasted execution attempts!).
		if ( cfg_.verifyInputDigestsBeforePublish ) {
			for ( auto& slot : currentInputs ) {
				if ( slot.isProducedOutput ) {
					continue;
				}
				auto freshLeaf =
					MerkleInputSnapshotBuilder::hashSingleInput( slot.leaf.logicalPath, slot.leaf.diskPath );
				if ( !freshLeaf ) {
					return merkleErr<ActionExecutionOutcome>( std::move( freshLeaf ).error() );
				}
				if ( freshLeaf.value().sha256 != slot.leaf.sha256 ||
					 freshLeaf.value().sizeBytes != slot.leaf.sizeBytes ) {
					outcome.inputChangedMidBuild = true;
					recordChangedPath( slot.leaf.logicalPath );
					if ( !cfg_.allowMidBuildEditSingleRerun ) {
						return merkleErr<ActionExecutionOutcome>(
							MerkleBuildStatus::InputChangedMidBuild, spec.actionId, slot.leaf.logicalPath,
							"input changed on disk after initial Merkle snapshot and mid-build rerun is disabled" );
					}
					slot.leaf = std::move( freshLeaf ).value();
				}
			}
		}

		BuildActionKey currentKey = computeBuildActionKey( spec, extractLeaves( currentInputs ) );

		for ( uint32_t attempt = 0u;; ++attempt ) {
			// 1. Fast-path CAS lookup BEFORE taking single-flight flock.
			auto fastCas = casStore.lookupVerified( currentKey, cfg_.strictByteIdenticalCasVerify );
			if ( fastCas ) {
				auto matRes = casStore.materializeOutputs( fastCas.value(), outputRoot,
														   cfg_.strictByteIdenticalCasVerify );
				if ( !matRes ) {
					return merkleErr<ActionExecutionOutcome>( std::move( matRes ).error() );
				}
				outcome.finalActionKey = currentKey;
				outcome.disposition = outcome.inputChangedMidBuild
										  ? ActionCacheDisposition::ExecutedAfterMidBuildEditRerun
										  : ActionCacheDisposition::CasHitImmediate;
				outcome.manifest = std::move( fastCas ).value();
				outcome.materializedOutputs = std::move( matRes ).value();
				outcome.durationUs = detail::monotonicNowUs() - actionStartUs;
				return merkleOk<ActionExecutionOutcome>( std::move( outcome ) );
			}
			if ( fastCas.error().status != MerkleBuildStatus::CasMiss ) {
				return merkleErr<ActionExecutionOutcome>( std::move( fastCas ).error() );
			}

			// 2. Acquire cross-build single-flight kernel flock on <dedupDir>/<actionKey>.inflight.
			auto lockRes = deduplicator.acquire( currentKey );
			if ( !lockRes ) {
				return merkleErr<ActionExecutionOutcome>( std::move( lockRes ).error() );
			}
			InFlightActionDeduplicator::ScopedLock flightLock = std::move( lockRes ).value();
			outcome.dedupWaitUs += flightLock.waitedUs();

			// 3. Double-checked CAS lookup under flock(LOCK_EX): if peer published while we waited,
			//    read peer's verified CAS artifact directly (ZERO duplicate execution!).
			auto postLockCas = casStore.lookupVerified( currentKey, cfg_.strictByteIdenticalCasVerify );
			if ( postLockCas ) {
				flightLock.release();
				auto matRes = casStore.materializeOutputs( postLockCas.value(), outputRoot,
														   cfg_.strictByteIdenticalCasVerify );
				if ( !matRes ) {
					return merkleErr<ActionExecutionOutcome>( std::move( matRes ).error() );
				}
				outcome.finalActionKey = currentKey;
				outcome.disposition = ActionCacheDisposition::DedupWaitHit;
				outcome.manifest = std::move( postLockCas ).value();
				outcome.materializedOutputs = std::move( matRes ).value();
				outcome.durationUs = detail::monotonicNowUs() - actionStartUs;
				return merkleOk<ActionExecutionOutcome>( std::move( outcome ) );
			}
			if ( postLockCas.error().status != MerkleBuildStatus::CasMiss ) {
				return merkleErr<ActionExecutionOutcome>( std::move( postLockCas ).error() );
			}
			if ( flightLock.waitedForPeer() && cfg_.dedupWaitTimeoutMs > 0u &&
				 ( flightLock.waitedUs() / 1000ull ) > static_cast<uint64_t>( cfg_.dedupWaitTimeoutMs ) ) {
				return merkleErr<ActionExecutionOutcome>(
					MerkleBuildStatus::DedupWaitTimedOut, spec.actionId, flightLock.lockPath().string(),
					"dedup wait exceeded dedup_wait_timeout_ms and peer did not publish a CAS entry" );
			}

			// 4. Create isolated per-attempt staging directory inside <casRoot>/tmp/.
			auto stageRes = casStore.createStagingDir( currentKey );
			if ( !stageRes ) {
				return merkleErr<ActionExecutionOutcome>( std::move( stageRes ).error() );
			}
			const std::filesystem::path stageDir = std::move( stageRes ).value();
			const std::filesystem::path sandboxFilesDir = stageDir / "files";

			struct StageCleanupGuard {
				std::filesystem::path dir{};
				bool armed = true;
				~StageCleanupGuard() {
					if ( armed && !dir.empty() ) {
						std::error_code ec;
						std::filesystem::remove_all( dir, ec );
					}
				}
			} stageGuard{ stageDir, true };

			for ( const auto& rawOut : spec.declaredOutputs ) {
				auto normOut = detail::normalizeLogicalRelPath( rawOut );
				if ( !normOut ) {
					return merkleErr<ActionExecutionOutcome>( std::move( normOut ).error() );
				}
				const std::filesystem::path outParent =
					( sandboxFilesDir / std::filesystem::path( normOut.value() ) ).parent_path();
				if ( auto mkRes = detail::ensureDirectoryExists( outParent ); !mkRes ) {
					return merkleErr<ActionExecutionOutcome>( std::move( mkRes ).error() );
				}
			}

			// 5. Execute the action into sandboxFilesDir.
			ActionExecutionContext ctx{};
			ctx.actionId = spec.actionId;
			ctx.actionKey = currentKey;
			ctx.workspaceRoot = workspaceRoot;
			ctx.outputRoot = outputRoot;
			ctx.sandboxOutputDir = sandboxFilesDir;
			ctx.pinnedInputs = extractLeaves( currentInputs );
			ctx.commandLine = spec.commandLine;
			ctx.declaredOutputs = spec.declaredOutputs;
			ctx.envVars = spec.envVars;
			ctx.attemptIndex = attempt;

			++outcome.executionAttempts;
			MerkleBuildResult<ActionRunnerResult> runRes =
				spec.customRunner ? spec.customRunner( ctx )
								  : detail::runPosixSpawnAction( ctx, spec.timeoutMs );

			// 6. Post-execution input digest check BEFORE CAS publish (mid-build edit resilience!).
			//    Checks whether ANY external source input of THIS action changed while executing.
			//    Never poisons CAS for the stale key; re-pins ONLY this action's changed leaf
			//    and re-runs cleanly up to max_action_retries_on_input_change.
			if ( cfg_.verifyInputDigestsBeforePublish ) {
				bool changedDuringExec = false;
				std::vector<std::pair<size_t, MerkleFileLeaf>> updatedLeaves;
				for ( size_t i = 0u; i < currentInputs.size(); ++i ) {
					if ( currentInputs[i].isProducedOutput ) {
						continue;
					}
					auto postLeaf = MerkleInputSnapshotBuilder::hashSingleInput( currentInputs[i].leaf.logicalPath,
																				 currentInputs[i].leaf.diskPath );
					if ( !postLeaf ) {
						return merkleErr<ActionExecutionOutcome>( std::move( postLeaf ).error() );
					}
					if ( postLeaf.value().sha256 != currentInputs[i].leaf.sha256 ||
						 postLeaf.value().sizeBytes != currentInputs[i].leaf.sizeBytes ) {
						changedDuringExec = true;
						updatedLeaves.emplace_back( i, std::move( postLeaf ).value() );
					}
				}

				if ( changedDuringExec ) {
					outcome.inputChangedMidBuild = true;
					for ( const auto& [slotIdx, newLeaf] : updatedLeaves ) {
						recordChangedPath( newLeaf.logicalPath );
						currentInputs[slotIdx].leaf = newLeaf;
					}
					// Release old key lock and let stageGuard delete the tainted sandbox.
					flightLock.release();
					if ( !cfg_.allowMidBuildEditSingleRerun ||
						 outcome.midBuildEditReruns >= cfg_.maxActionRetriesOnInputChange ) {
						return merkleErr<ActionExecutionOutcome>(
							MerkleBuildStatus::InputChangedMidBuild, spec.actionId,
							outcome.changedInputPaths.empty() ? std::string{} : outcome.changedInputPaths.front(),
							"input changed mid-build and retry budget exhausted or rerun disabled" );
					}
					++outcome.midBuildEditReruns;
					currentKey = computeBuildActionKey( spec, extractLeaves( currentInputs ) );
					continue;
				}
			}

			// 7. Check action execution status (now that we know inputs were stable during execution).
			if ( !runRes ) {
				return merkleErr<ActionExecutionOutcome>( std::move( runRes ).error() );
			}
			if ( !runRes.value().succeeded() ) {
				std::string msg = "action execution returned non-zero status";
				if ( !runRes.value().stderrText.empty() ) {
					msg.append( ": " );
					msg.append( runRes.value().stderrText.substr( 0u, 512u ) );
				}
				return merkleErr<ActionExecutionOutcome>( MerkleBuildStatus::ActionExecutionFailed, spec.actionId,
														  {}, std::move( msg ), runRes.value().exitCode );
			}

			// 8. Atomically publish verified outputs into CAS (tmp -> fsync -> rename) while holding flock.
			auto pubRes = casStore.publishStaged( stageDir, currentKey, spec.actionId, snapshotRootHex,
												  spec.toolDigest, spec.declaredOutputs, spec.executableOutput,
												  cfg_.strictByteIdenticalCasVerify );
			if ( !pubRes ) {
				return merkleErr<ActionExecutionOutcome>( std::move( pubRes ).error() );
			}
			stageGuard.armed = false; // stageDir was atomically renamed or cleaned up by publishStaged.

			// 9. Release single-flight flock IMMEDIATELY after atomic CAS publish so waiters wake now.
			flightLock.release();

			// 10. Atomically materialize verified CAS outputs into outputRoot.
			auto matRes =
				casStore.materializeOutputs( pubRes.value(), outputRoot, cfg_.strictByteIdenticalCasVerify );
			if ( !matRes ) {
				return merkleErr<ActionExecutionOutcome>( std::move( matRes ).error() );
			}

			outcome.finalActionKey = currentKey;
			outcome.disposition = outcome.inputChangedMidBuild
									  ? ActionCacheDisposition::ExecutedAfterMidBuildEditRerun
									  : ActionCacheDisposition::ExecutedFresh;
			outcome.manifest = std::move( pubRes ).value();
			outcome.materializedOutputs = std::move( matRes ).value();
			outcome.durationUs = detail::monotonicNowUs() - actionStartUs;
			return merkleOk<ActionExecutionOutcome>( std::move( outcome ) );
		}
	}

public:
	explicit MerkleBuildExecutor( MerkleBuildGraphAndDedupConfig cfg = {} ) : cfg_( std::move( cfg ) ) {}

	[[nodiscard]] const MerkleBuildGraphAndDedupConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] MerkleBuildResult<std::vector<std::string>>
	validateAndSortGraph( const BuildGraphSpec& graph ) const {
		auto vgRes = validateGraphInternal( graph );
		if ( !vgRes ) {
			return merkleErr<std::vector<std::string>>( std::move( vgRes ).error() );
		}
		return merkleOk<std::vector<std::string>>( std::move( vgRes ).value().topoActionIds );
	}

	[[nodiscard]] MerkleBuildResult<BuildExecutionReport> execute( const BuildGraphSpec& graph,
																   const BuildExecutionRequest& request ) const {
		const uint64_t buildStartUs = detail::monotonicNowUs();
		if ( request.workspaceRoot.empty() ) {
			return merkleErr<BuildExecutionReport>( MerkleBuildStatus::InvalidArgument, {}, {},
													"BuildExecutionRequest::workspaceRoot must not be empty" );
		}

		auto vgRes = validateGraphInternal( graph );
		if ( !vgRes ) {
			return merkleErr<BuildExecutionReport>( std::move( vgRes ).error() );
		}
		const ValidatedGraph& vg = vgRes.value();

		const std::filesystem::path outputRoot =
			request.outputRoot.empty() ? request.workspaceRoot : request.outputRoot;
		const std::filesystem::path casRoot =
			request.casRootOverride.empty()
				? detail::resolvePathAgainstRoot( request.workspaceRoot, std::filesystem::path( cfg_.casRootDir ) )
				: request.casRootOverride;
		const std::filesystem::path dedupDir =
			request.dedupDirOverride.empty()
				? detail::resolvePathAgainstRoot( request.workspaceRoot,
												  std::filesystem::path( cfg_.inflightDedupDir ) )
				: request.dedupDirOverride;

		const uint32_t requestedParallel =
			( request.maxParallelOverride > 0u ) ? request.maxParallelOverride : cfg_.maxParallelActions;
		const uint32_t effectiveParallel =
			graph.actions.empty()
				? 1u
				: std::max<uint32_t>(
					  1u, std::min<uint32_t>( requestedParallel, static_cast<uint32_t>( graph.actions.size() ) ) );

		// 1. Build immutable Merkle Input Snapshot over all external declared inputs.
		auto snapRes = MerkleInputSnapshotBuilder::buildFromLogicalPaths(
			request.workspaceRoot, vg.externalSourceInputs, effectiveParallel );
		if ( !snapRes ) {
			return merkleErr<BuildExecutionReport>( std::move( snapRes ).error() );
		}
		MerkleInputSnapshot initialSnapshot = std::move( snapRes ).value();

		if ( graph.actions.empty() ) {
			BuildExecutionReport emptyReport{};
			emptyReport.initialSnapshot = std::move( initialSnapshot );
			emptyReport.effectiveParallelism = 1u;
			emptyReport.totalDurationUs = detail::monotonicNowUs() - buildStartUs;
			return merkleOk<BuildExecutionReport>( std::move( emptyReport ) );
		}

		ContentAddressedActionStore casStore( casRoot );
		InFlightActionDeduplicator deduplicator( dedupDir );

		const size_t n = graph.actions.size();
		std::vector<std::optional<ActionExecutionOutcome>> outcomesByIndex( n );
		std::unordered_map<std::string, CasOutputEntry> producedOutputs;
		std::vector<uint32_t> remainingDeps = vg.initialInDegree;

		auto assembleInputsForAction = [&]( size_t actionIdx ) -> MerkleBuildResult<std::vector<ResolvedInputSlot>> {
			const auto& act = graph.actions[actionIdx];
			std::vector<std::string> uniqueNormInputs;
			uniqueNormInputs.reserve( act.declaredInputs.size() );
			for ( const auto& rawIn : act.declaredInputs ) {
				uniqueNormInputs.push_back( detail::normalizeLogicalRelPath( rawIn ).value() );
			}
			std::sort( uniqueNormInputs.begin(), uniqueNormInputs.end() );
			uniqueNormInputs.erase( std::unique( uniqueNormInputs.begin(), uniqueNormInputs.end() ),
									uniqueNormInputs.end() );

			std::vector<ResolvedInputSlot> slots;
			slots.reserve( uniqueNormInputs.size() );
			for ( const auto& normIn : uniqueNormInputs ) {
				const auto prodIt = producedOutputs.find( normIn );
				if ( prodIt != producedOutputs.end() ) {
					ResolvedInputSlot slot{};
					slot.isProducedOutput = true;
					slot.leaf.logicalPath = prodIt->second.logicalPath;
					slot.leaf.diskPath = outputRoot / std::filesystem::path( prodIt->second.logicalPath );
					slot.leaf.sizeBytes = prodIt->second.sizeBytes;
					slot.leaf.sha256 = prodIt->second.sha256;
					slot.leaf.sha256Hex = prodIt->second.sha256Hex;
					slot.leaf.executable = prodIt->second.executable;
					slots.push_back( std::move( slot ) );
				} else {
					const MerkleFileLeaf* leaf = initialSnapshot.findLeaf( normIn );
					if ( leaf == nullptr ) {
						return merkleErr<std::vector<ResolvedInputSlot>>(
							MerkleBuildStatus::MissingInput, act.actionId, normIn,
							"declared input not found in initial Merkle snapshot or upstream outputs" );
					}
					ResolvedInputSlot slot{};
					slot.isProducedOutput = false;
					slot.leaf = *leaf;
					slots.push_back( std::move( slot ) );
				}
			}
			return merkleOk<std::vector<ResolvedInputSlot>>( std::move( slots ) );
		};

		std::optional<MerkleBuildError> firstError;

		if ( effectiveParallel == 1u ) {
			// Deterministic serial execution directly on caller thread (zero thread overhead).
			for ( const size_t idx : vg.topoOrder ) {
				auto inputsRes = assembleInputsForAction( idx );
				if ( !inputsRes ) {
					firstError = std::move( inputsRes ).error();
					break;
				}
				auto outRes = executeSingleAction( graph.actions[idx], inputsRes.value(), request.workspaceRoot,
												   outputRoot, initialSnapshot.rootHex, casStore, deduplicator );
				if ( !outRes ) {
					firstError = std::move( outRes ).error();
					break;
				}
				for ( const auto& outEntry : outRes.value().manifest.outputs ) {
					producedOutputs[outEntry.logicalPath] = outEntry;
				}
				outcomesByIndex[idx] = std::move( outRes ).value();
			}
		} else {
			// Bounded parallel CPU worker pool with ZERO global compile lock!
			// Scheduling mutex is held only for nanoseconds to pop ready indices and record completions.
			auto cmpActionId = [&]( size_t lhs, size_t rhs ) {
				return graph.actions[lhs].actionId > graph.actions[rhs].actionId;
			};
			std::priority_queue<size_t, std::vector<size_t>, decltype( cmpActionId )> readyQueue( cmpActionId );
			for ( size_t i = 0u; i < n; ++i ) {
				if ( remainingDeps[i] == 0u ) {
					readyQueue.push( i );
				}
			}

			std::mutex schedMutex;
			std::condition_variable schedCv;
			size_t completedCount = 0u;
			bool abortScheduling = false;

			auto workerLoop = [&]() {
				for ( ;; ) {
					size_t actionIdx = 0u;
					std::vector<ResolvedInputSlot> actionInputs;
					{
						std::unique_lock<std::mutex> lock( schedMutex );
						schedCv.wait( lock, [&]() {
							return abortScheduling || !readyQueue.empty() || completedCount == n;
						} );
						if ( abortScheduling || ( readyQueue.empty() && completedCount == n ) ) {
							return;
						}
						actionIdx = readyQueue.top();
						readyQueue.pop();
						auto inputsRes = assembleInputsForAction( actionIdx );
						if ( !inputsRes ) {
							if ( !firstError.has_value() ) {
								firstError = std::move( inputsRes ).error();
							}
							abortScheduling = true;
							schedCv.notify_all();
							return;
						}
						actionInputs = std::move( inputsRes ).value();
					}

					// Execute completely outside schedMutex (ZERO global compile lock).
					MerkleBuildResult<ActionExecutionOutcome> outRes =
						merkleErr<ActionExecutionOutcome>( MerkleBuildStatus::ActionExecutionFailed,
														   graph.actions[actionIdx].actionId, {}, "uninitialized" );
					try {
						outRes = executeSingleAction( graph.actions[actionIdx], actionInputs,
													  request.workspaceRoot, outputRoot, initialSnapshot.rootHex,
													  casStore, deduplicator );
					} catch ( const std::exception& ex ) {
						outRes = merkleErr<ActionExecutionOutcome>(
							MerkleBuildStatus::ActionExecutionFailed, graph.actions[actionIdx].actionId, {},
							std::string( "unhandled exception inside action runner: " ) + ex.what() );
					} catch ( ... ) {
						outRes = merkleErr<ActionExecutionOutcome>(
							MerkleBuildStatus::ActionExecutionFailed, graph.actions[actionIdx].actionId, {},
							"unhandled unknown exception inside action runner" );
					}

					{
						std::lock_guard<std::mutex> lock( schedMutex );
						if ( !outRes ) {
							if ( !firstError.has_value() ) {
								firstError = std::move( outRes ).error();
							}
							abortScheduling = true;
							schedCv.notify_all();
							return;
						}
						for ( const auto& outEntry : outRes.value().manifest.outputs ) {
							producedOutputs[outEntry.logicalPath] = outEntry;
						}
						outcomesByIndex[actionIdx] = std::move( outRes ).value();
						++completedCount;
						for ( const size_t depIdx : vg.dependents[actionIdx] ) {
							if ( --remainingDeps[depIdx] == 0u ) {
								readyQueue.push( depIdx );
							}
						}
						schedCv.notify_all();
					}
				}
			};

			std::vector<std::thread> workers;
			workers.reserve( effectiveParallel );
			for ( uint32_t w = 0u; w < effectiveParallel; ++w ) {
				workers.emplace_back( workerLoop );
			}
			for ( auto& worker : workers ) {
				worker.join();
			}
		}

		if ( firstError.has_value() ) {
			return merkleErr<BuildExecutionReport>( std::move( *firstError ) );
		}

		BuildExecutionReport report{};
		report.initialSnapshot = std::move( initialSnapshot );
		report.topologicalOrder = vg.topoActionIds;
		report.effectiveParallelism = effectiveParallel;
		report.totalActions = static_cast<uint32_t>( n );
		report.outcomes.reserve( n );

		for ( const size_t idx : vg.topoOrder ) {
			if ( !outcomesByIndex[idx].has_value() ) {
				return merkleErr<BuildExecutionReport>( MerkleBuildStatus::VerificationFailed,
														graph.actions[idx].actionId, {},
														"missing outcome for action after DAG completion" );
			}
			const auto& outcome = *outcomesByIndex[idx];
			switch ( outcome.disposition ) {
				case ActionCacheDisposition::ExecutedFresh:
					++report.executedFreshCount;
					break;
				case ActionCacheDisposition::CasHitImmediate:
					++report.casHitCount;
					break;
				case ActionCacheDisposition::DedupWaitHit:
					++report.dedupWaitHitCount;
					break;
				case ActionCacheDisposition::ExecutedAfterMidBuildEditRerun:
					++report.executedFreshCount;
					break;
			}
			report.midBuildEditRerunCount += outcome.midBuildEditReruns;
			report.totalExecutionAttempts += outcome.executionAttempts;
			report.outcomes.push_back( std::move( *outcomesByIndex[idx] ) );
		}

		report.totalDurationUs = detail::monotonicNowUs() - buildStartUs;
		return merkleOk<BuildExecutionReport>( std::move( report ) );
	}

	// Executes the exact same DAG serially (maxParallel = 1) and concurrently (maxParallel = parallelWorkers)
	// against separate CAS & output roots, verifying bit-for-bit byte equality & identical SHA-256 digests.
	[[nodiscard]] MerkleBuildResult<SerialParallelParityReport> verifySerialVsParallelParity(
		const BuildGraphSpec& graph, const std::filesystem::path& workspaceRoot,
		const std::filesystem::path& serialOutputRoot, const std::filesystem::path& parallelOutputRoot,
		const std::filesystem::path& serialCasRoot, const std::filesystem::path& parallelCasRoot,
		const std::filesystem::path& serialDedupDir, const std::filesystem::path& parallelDedupDir,
		uint32_t parallelWorkers = 4u ) const {
		if ( parallelWorkers < 2u ) {
			return merkleErr<SerialParallelParityReport>( MerkleBuildStatus::InvalidArgument, {}, {},
														  "parallelWorkers must be >= 2 for parity comparison" );
		}

		BuildExecutionRequest serialReq{};
		serialReq.workspaceRoot = workspaceRoot;
		serialReq.outputRoot = serialOutputRoot;
		serialReq.casRootOverride = serialCasRoot;
		serialReq.dedupDirOverride = serialDedupDir;
		serialReq.maxParallelOverride = 1u;

		auto serialRes = execute( graph, serialReq );
		if ( !serialRes ) {
			return merkleErr<SerialParallelParityReport>( std::move( serialRes ).error() );
		}

		BuildExecutionRequest parallelReq{};
		parallelReq.workspaceRoot = workspaceRoot;
		parallelReq.outputRoot = parallelOutputRoot;
		parallelReq.casRootOverride = parallelCasRoot;
		parallelReq.dedupDirOverride = parallelDedupDir;
		parallelReq.maxParallelOverride = parallelWorkers;

		auto parallelRes = execute( graph, parallelReq );
		if ( !parallelRes ) {
			return merkleErr<SerialParallelParityReport>( std::move( parallelRes ).error() );
		}

		SerialParallelParityReport parity{};
		parity.serialSnapshotRootHex = serialRes.value().initialSnapshot.rootHex;
		parity.parallelSnapshotRootHex = parallelRes.value().initialSnapshot.rootHex;
		parity.serialReport = std::move( serialRes ).value();
		parity.parallelReport = std::move( parallelRes ).value();

		bool allMatch = ( parity.serialSnapshotRootHex == parity.parallelSnapshotRootHex );
		if ( !allMatch ) {
			parity.firstMismatchDetail = "initial Merkle snapshot root differed between serial and parallel runs";
		}

		if ( parity.serialReport.outcomes.size() != parity.parallelReport.outcomes.size() ) {
			allMatch = false;
			if ( parity.firstMismatchDetail.empty() ) {
				parity.firstMismatchDetail = "outcome count mismatch between serial and parallel runs";
			}
		}

		const size_t outcomeCount =
			std::min( parity.serialReport.outcomes.size(), parity.parallelReport.outcomes.size() );
		for ( size_t i = 0u; i < outcomeCount; ++i ) {
			const auto& sOut = parity.serialReport.outcomes[i];
			const auto& pOut = parity.parallelReport.outcomes[i];
			if ( sOut.actionId != pOut.actionId || sOut.finalActionKey != pOut.finalActionKey ||
				 sOut.manifest.outputs.size() != pOut.manifest.outputs.size() ) {
				allMatch = false;
				if ( parity.firstMismatchDetail.empty() ) {
					parity.firstMismatchDetail = "action key or output set mismatch on action " + sOut.actionId;
				}
				continue;
			}

			for ( size_t j = 0u; j < sOut.manifest.outputs.size(); ++j ) {
				const auto& sEntry = sOut.manifest.outputs[j];
				const auto& pEntry = pOut.manifest.outputs[j];
				const std::filesystem::path sFile = serialOutputRoot / std::filesystem::path( sEntry.logicalPath );
				const std::filesystem::path pFile =
					parallelOutputRoot / std::filesystem::path( pEntry.logicalPath );

				uint64_t bytesCompared = 0u;
				auto cmpRes = detail::filesByteEqual( sFile, pFile, bytesCompared );
				if ( !cmpRes ) {
					return merkleErr<SerialParallelParityReport>( std::move( cmpRes ).error() );
				}

				const bool entryIdentical = ( sEntry.logicalPath == pEntry.logicalPath ) &&
											( sEntry.sizeBytes == pEntry.sizeBytes ) &&
											( sEntry.sha256 == pEntry.sha256 ) && cmpRes.value();

				OutputParityEntry item{};
				item.logicalPath = sEntry.logicalPath;
				item.serialSizeBytes = sEntry.sizeBytes;
				item.parallelSizeBytes = pEntry.sizeBytes;
				item.serialSha256 = sEntry.sha256;
				item.parallelSha256 = pEntry.sha256;
				item.byteIdentical = entryIdentical;
				parity.entries.push_back( std::move( item ) );
				++parity.comparedOutputCount;
				parity.comparedTotalBytes += bytesCompared;

				if ( !entryIdentical ) {
					allMatch = false;
					if ( parity.firstMismatchDetail.empty() ) {
						parity.firstMismatchDetail = "byte mismatch on output " + sEntry.logicalPath;
					}
				}
			}
		}

		parity.byteIdentical = allMatch;
		return merkleOk<SerialParallelParityReport>( std::move( parity ) );
	}
};

// ============================================================================
// Generic Multi-Target Application & ShaderLib Recipe Builder
// (100% Engine-Generic — Parameterized for Any C++20/ObjC++ App + Metal ShaderLib)
// ============================================================================

class ApplicationBuildRecipeBuilder {
	[[nodiscard]] static std::string joinPrefixRel( std::string_view prefix, std::string_view suffix ) {
		if ( prefix.empty() ) {
			return std::string( suffix );
		}
		std::string out;
		out.reserve( prefix.size() + 1u + suffix.size() );
		out.append( prefix );
		out.push_back( '/' );
		out.append( suffix );
		return out;
	}

	[[nodiscard]] static ActionRunnerFn
	makeDeterministicShaderConcatRunner( std::vector<std::string> orderedSources, std::string outputRelPath ) {
		return [sources = std::move( orderedSources ),
				outRel = std::move( outputRelPath )]( const ActionExecutionContext& ctx )
				   -> MerkleBuildResult<ActionRunnerResult> {
			std::vector<uint8_t> combined;
			for ( const auto& srcRel : sources ) {
				const MerkleFileLeaf* leaf = ctx.findPinnedInput( srcRel );
				if ( leaf == nullptr ) {
					return merkleErr<ActionRunnerResult>( MerkleBuildStatus::MissingInput, ctx.actionId, srcRel,
														  "shader source missing from pinned inputs" );
				}
				auto bytesRes = MerkleInputSnapshotBuilder::readVerifiedInputBytes( *leaf );
				if ( !bytesRes ) {
					return merkleErr<ActionRunnerResult>( std::move( bytesRes ).error() );
				}
				const std::string banner =
					"// [OrraBuild:ShaderConcat] " + leaf->logicalPath + " sha256=" + leaf->sha256Hex + "\n";
				const auto* bannerPtr = reinterpret_cast<const uint8_t*>( banner.data() );
				combined.insert( combined.end(), bannerPtr, bannerPtr + banner.size() );
				combined.insert( combined.end(), bytesRes.value().begin(), bytesRes.value().end() );
				if ( combined.empty() || combined.back() != static_cast<uint8_t>( '\n' ) ) {
					combined.push_back( static_cast<uint8_t>( '\n' ) );
				}
			}
			const std::filesystem::path dstPath = ctx.sandboxOutputPath( outRel );
			auto writeRes = detail::atomicWriteFileFsync( dstPath, combined, 0644u );
			if ( !writeRes ) {
				return merkleErr<ActionRunnerResult>( std::move( writeRes ).error() );
			}
			ActionRunnerResult res{};
			res.exitCode = 0;
			return merkleOk<ActionRunnerResult>( std::move( res ) );
		};
	}

public:
	[[nodiscard]] static MerkleBuildResult<ApplicationBuildRecipeResult>
	buildGraph( const ApplicationBuildRecipeSpec& spec ) {
		if ( spec.targetName.empty() ) {
			return merkleErr<ApplicationBuildRecipeResult>( MerkleBuildStatus::InvalidArgument, {}, {},
															"ApplicationBuildRecipeSpec::targetName must not be empty" );
		}
		if ( spec.translationUnits.empty() && spec.shaderLibraries.empty() ) {
			return merkleErr<ApplicationBuildRecipeResult>(
				MerkleBuildStatus::InvalidArgument, {}, {},
				"ApplicationBuildRecipeSpec must define at least one translation unit or shader library" );
		}

		std::string normPrefix;
		if ( !spec.buildOutputPrefix.empty() ) {
			auto pRes = detail::normalizeLogicalRelPath( spec.buildOutputPrefix );
			if ( !pRes ) {
				return merkleErr<ApplicationBuildRecipeResult>( std::move( pRes ).error() );
			}
			normPrefix = std::move( pRes ).value();
		}

		ApplicationBuildRecipeResult result{};
		std::unordered_set<std::string> seenUnitNames;
		std::vector<std::string> objectRelPaths;
		objectRelPaths.reserve( spec.translationUnits.size() );

		// 1. Emit C++20 / ObjC++20 translation unit compile nodes.
		for ( const auto& tu : spec.translationUnits ) {
			if ( tu.unitName.empty() || tu.sourceRelPath.empty() ) {
				return merkleErr<ApplicationBuildRecipeResult>(
					MerkleBuildStatus::InvalidArgument, {}, {},
					"TranslationUnitSpec requires non-empty unitName and sourceRelPath" );
			}
			if ( !seenUnitNames.insert( tu.unitName ).second ) {
				return merkleErr<ApplicationBuildRecipeResult>(
					MerkleBuildStatus::InvalidArgument, {}, tu.unitName,
					"duplicate translation unitName in ApplicationBuildRecipeSpec" );
			}
			auto normSrc = detail::normalizeLogicalRelPath( tu.sourceRelPath );
			if ( !normSrc ) {
				return merkleErr<ApplicationBuildRecipeResult>( std::move( normSrc ).error() );
			}
			const std::string rawObj = tu.objectRelPath.empty()
										   ? joinPrefixRel( normPrefix, "obj/" + tu.unitName + ".o" )
										   : tu.objectRelPath;
			auto normObj = detail::normalizeLogicalRelPath( rawObj );
			if ( !normObj ) {
				return merkleErr<ApplicationBuildRecipeResult>( std::move( normObj ).error() );
			}

			BuildActionSpec act{};
			act.actionId = "tu:" + tu.unitName;
			act.kind = ( tu.language == TranslationUnitLanguage::ObjCxx20 ) ? BuildActionKind::ObjCxxCompile
																			: BuildActionKind::CxxCompile;
			act.toolDigest = spec.cxxToolDigest;
			act.envFingerprint = spec.envFingerprint;
			act.executableOutput = false;
			act.declaredInputs.push_back( normSrc.value() );
			for ( const auto& hdr : tu.headerDeps ) {
				auto normHdr = detail::normalizeLogicalRelPath( hdr );
				if ( !normHdr ) {
					return merkleErr<ApplicationBuildRecipeResult>( std::move( normHdr ).error() );
				}
				act.declaredInputs.push_back( std::move( normHdr ).value() );
			}
			act.declaredOutputs.push_back( normObj.value() );

			// Deterministic unexpanded command line (temp-path free for stable action keys).
			act.commandLine.push_back( spec.compilerPath );
			act.commandLine.push_back( "clang++" );
			act.commandLine.push_back( "-std=" + spec.cxxStd );
			if ( !spec.optFlag.empty() ) {
				act.commandLine.push_back( spec.optFlag );
			}
			if ( tu.language == TranslationUnitLanguage::ObjCxx20 ) {
				act.commandLine.push_back( "-x" );
				act.commandLine.push_back( "objective-c++" );
				act.commandLine.push_back( "-fobjc-arc" );
			}
			for ( const auto& incDir : spec.includeDirs ) {
				if ( incDir.empty() || incDir == "." ) {
					act.commandLine.push_back( "-I${WORKSPACE}" );
				} else {
					act.commandLine.push_back( "-I${WORKSPACE}/" + incDir );
				}
			}
			for ( const auto& flag : spec.commonCxxFlags ) {
				act.commandLine.push_back( flag );
			}
			for ( const auto& flag : tu.extraFlags ) {
				act.commandLine.push_back( flag );
			}
			act.commandLine.push_back( "-c" );
			act.commandLine.push_back( "${IN:" + normSrc.value() + "}" );
			act.commandLine.push_back( "-o" );
			act.commandLine.push_back( "${OUT:" + normObj.value() + "}" );
			act.customRunner = spec.cxxCompileRunner;

			result.tuActionIds.push_back( act.actionId );
			objectRelPaths.push_back( normObj.value() );
			result.graph.actions.push_back( std::move( act ) );
		}

		// 2. Emit concatenated .metallib shader library nodes (concat -> air -> metallib).
		std::unordered_set<std::string> seenShaderLibs;
		for ( const auto& lib : spec.shaderLibraries ) {
			if ( lib.libraryName.empty() || lib.metalSourceRelPaths.empty() ) {
				return merkleErr<ApplicationBuildRecipeResult>(
					MerkleBuildStatus::InvalidArgument, {}, {},
					"ShaderLibrarySpec requires non-empty libraryName and at least one .metal source" );
			}
			if ( !seenShaderLibs.insert( lib.libraryName ).second ) {
				return merkleErr<ApplicationBuildRecipeResult>(
					MerkleBuildStatus::InvalidArgument, {}, lib.libraryName,
					"duplicate shader libraryName in ApplicationBuildRecipeSpec" );
			}

			std::vector<std::string> normMetalSources;
			normMetalSources.reserve( lib.metalSourceRelPaths.size() );
			for ( const auto& rawSrc : lib.metalSourceRelPaths ) {
				auto norm = detail::normalizeLogicalRelPath( rawSrc );
				if ( !norm ) {
					return merkleErr<ApplicationBuildRecipeResult>( std::move( norm ).error() );
				}
				normMetalSources.push_back( std::move( norm ).value() );
			}
			std::vector<std::string> normMetalHeaders;
			normMetalHeaders.reserve( lib.metalHeaderDeps.size() );
			for ( const auto& rawHdr : lib.metalHeaderDeps ) {
				auto norm = detail::normalizeLogicalRelPath( rawHdr );
				if ( !norm ) {
					return merkleErr<ApplicationBuildRecipeResult>( std::move( norm ).error() );
				}
				normMetalHeaders.push_back( std::move( norm ).value() );
			}

			const std::string rawConcat =
				lib.concatenatedMetalRelPath.empty()
					? joinPrefixRel( normPrefix, "shaders/" + lib.libraryName + ".concat.metal" )
					: lib.concatenatedMetalRelPath;
			const std::string rawAir = lib.airRelPath.empty()
										   ? joinPrefixRel( normPrefix, "shaders/" + lib.libraryName + ".air" )
										   : lib.airRelPath;
			const std::string rawMetallib =
				lib.metallibRelPath.empty()
					? joinPrefixRel( normPrefix, "shaders/" + lib.libraryName + ".metallib" )
					: lib.metallibRelPath;

			auto normConcat = detail::normalizeLogicalRelPath( rawConcat );
			auto normAir = detail::normalizeLogicalRelPath( rawAir );
			auto normMetallib = detail::normalizeLogicalRelPath( rawMetallib );
			if ( !normConcat ) {
				return merkleErr<ApplicationBuildRecipeResult>( std::move( normConcat ).error() );
			}
			if ( !normAir ) {
				return merkleErr<ApplicationBuildRecipeResult>( std::move( normAir ).error() );
			}
			if ( !normMetallib ) {
				return merkleErr<ApplicationBuildRecipeResult>( std::move( normMetallib ).error() );
			}

			const std::string effectiveShaderToolDigest =
				lib.toolDigest.empty() ? spec.shaderToolDigest : lib.toolDigest;

			// 2a. Concat node (deterministic ordered source concatenation).
			BuildActionSpec concatAct{};
			concatAct.actionId = "shader_concat:" + lib.libraryName;
			concatAct.kind = BuildActionKind::MetalShaderConcat;
			concatAct.toolDigest = "orra.metal.concat.v1";
			concatAct.envFingerprint = spec.envFingerprint;
			concatAct.declaredInputs = normMetalSources;
			concatAct.declaredOutputs.push_back( normConcat.value() );
			concatAct.commandLine.push_back( "builtin:shader_concat" );
			for ( const auto& s : normMetalSources ) {
				concatAct.commandLine.push_back( s );
			}
			concatAct.commandLine.push_back( "->" );
			concatAct.commandLine.push_back( normConcat.value() );
			concatAct.customRunner =
				spec.shaderConcatRunner ? spec.shaderConcatRunner
										: makeDeterministicShaderConcatRunner( normMetalSources, normConcat.value() );

			// 2b. Metal -> AIR compile node.
			BuildActionSpec airAct{};
			airAct.actionId = "shader_air:" + lib.libraryName;
			airAct.kind = BuildActionKind::MetalAirCompile;
			airAct.toolDigest = effectiveShaderToolDigest;
			airAct.envFingerprint = spec.envFingerprint;
			airAct.dependencies.push_back( concatAct.actionId );
			airAct.declaredInputs.push_back( normConcat.value() );
			for ( const auto& h : normMetalHeaders ) {
				airAct.declaredInputs.push_back( h );
			}
			airAct.declaredOutputs.push_back( normAir.value() );
			airAct.commandLine.push_back( lib.metalToolPath );
			airAct.commandLine.push_back( "-sdk" );
			airAct.commandLine.push_back( "macosx" );
			airAct.commandLine.push_back( "metal" );
			for ( const auto& incDir : spec.includeDirs ) {
				if ( incDir.empty() || incDir == "." ) {
					airAct.commandLine.push_back( "-I${WORKSPACE}" );
				} else {
					airAct.commandLine.push_back( "-I${WORKSPACE}/" + incDir );
				}
			}
			for ( const auto& flag : lib.metalFlags ) {
				airAct.commandLine.push_back( flag );
			}
			airAct.commandLine.push_back( "-c" );
			airAct.commandLine.push_back( "${IN:" + normConcat.value() + "}" );
			airAct.commandLine.push_back( "-o" );
			airAct.commandLine.push_back( "${OUT:" + normAir.value() + "}" );
			airAct.customRunner = spec.shaderAirRunner;

			// 2c. AIR -> .metallib link node.
			BuildActionSpec libAct{};
			libAct.actionId = "shader_metallib:" + lib.libraryName;
			libAct.kind = BuildActionKind::MetalLibLink;
			libAct.toolDigest = effectiveShaderToolDigest;
			libAct.envFingerprint = spec.envFingerprint;
			libAct.dependencies.push_back( airAct.actionId );
			libAct.declaredInputs.push_back( normAir.value() );
			libAct.declaredOutputs.push_back( normMetallib.value() );
			libAct.commandLine.push_back( lib.metalToolPath );
			libAct.commandLine.push_back( "-sdk" );
			libAct.commandLine.push_back( "macosx" );
			libAct.commandLine.push_back( "metallib" );
			libAct.commandLine.push_back( "${IN:" + normAir.value() + "}" );
			libAct.commandLine.push_back( "-o" );
			libAct.commandLine.push_back( "${OUT:" + normMetallib.value() + "}" );
			libAct.customRunner = spec.shaderMetallibRunner;

			result.shaderConcatActionIds.push_back( concatAct.actionId );
			result.shaderAirActionIds.push_back( airAct.actionId );
			result.shaderMetallibActionIds.push_back( libAct.actionId );
			result.outputMetallibRelPaths.push_back( normMetallib.value() );

			result.graph.actions.push_back( std::move( concatAct ) );
			result.graph.actions.push_back( std::move( airAct ) );
			result.graph.actions.push_back( std::move( libAct ) );
		}

		// 3. Emit final link / static archive / dynamic library node (if TUs present).
		if ( !spec.translationUnits.empty() ) {
			std::string rawBin = spec.outputBinaryRelPath;
			if ( rawBin.empty() ) {
				switch ( spec.linkKind ) {
					case LinkTargetKind::Executable:
						rawBin = joinPrefixRel( normPrefix, "bin/" + spec.targetName );
						break;
					case LinkTargetKind::StaticArchive:
						rawBin = joinPrefixRel( normPrefix, "lib/lib" + spec.targetName + ".a" );
						break;
					case LinkTargetKind::DynamicLibrary:
						rawBin = joinPrefixRel( normPrefix, "lib/lib" + spec.targetName + ".dylib" );
						break;
				}
			}
			auto normBin = detail::normalizeLogicalRelPath( rawBin );
			if ( !normBin ) {
				return merkleErr<ApplicationBuildRecipeResult>( std::move( normBin ).error() );
			}

			BuildActionSpec linkAct{};
			linkAct.actionId = "link:" + spec.targetName;
			switch ( spec.linkKind ) {
				case LinkTargetKind::Executable:
					linkAct.kind = BuildActionKind::ExecutableLink;
					linkAct.executableOutput = true;
					break;
				case LinkTargetKind::StaticArchive:
					linkAct.kind = BuildActionKind::StaticArchive;
					linkAct.executableOutput = false;
					break;
				case LinkTargetKind::DynamicLibrary:
					linkAct.kind = BuildActionKind::DynamicLibLink;
					linkAct.executableOutput = true;
					break;
			}
			linkAct.toolDigest = spec.linkerToolDigest;
			linkAct.envFingerprint = spec.envFingerprint;
			linkAct.dependencies = result.tuActionIds;
			linkAct.declaredInputs = objectRelPaths;
			linkAct.declaredOutputs.push_back( normBin.value() );

			if ( spec.linkKind == LinkTargetKind::StaticArchive ) {
				linkAct.commandLine.push_back( spec.archiverPath );
				linkAct.commandLine.push_back( "rcs" );
				linkAct.commandLine.push_back( "${OUT:" + normBin.value() + "}" );
				for ( const auto& obj : objectRelPaths ) {
					linkAct.commandLine.push_back( "${IN:" + obj + "}" );
				}
			} else {
				linkAct.commandLine.push_back( spec.compilerPath );
				linkAct.commandLine.push_back( "clang++" );
				if ( spec.linkKind == LinkTargetKind::DynamicLibrary ) {
					linkAct.commandLine.push_back( "-dynamiclib" );
				}
				for ( const auto& flag : spec.commonLinkFlags ) {
					linkAct.commandLine.push_back( flag );
				}
				for ( const auto& obj : objectRelPaths ) {
					linkAct.commandLine.push_back( "${IN:" + obj + "}" );
				}
				for ( const auto& fw : spec.frameworks ) {
					linkAct.commandLine.push_back( "-framework" );
					linkAct.commandLine.push_back( fw );
				}
				for ( const auto& libName : spec.libraries ) {
					linkAct.commandLine.push_back( "-l" + libName );
				}
				linkAct.commandLine.push_back( "-o" );
				linkAct.commandLine.push_back( "${OUT:" + normBin.value() + "}" );
			}
			linkAct.customRunner = spec.linkRunner;

			result.linkActionId = linkAct.actionId;
			result.outputBinaryRelPath = normBin.value();
			result.graph.actions.push_back( std::move( linkAct ) );
		}

		return merkleOk<ApplicationBuildRecipeResult>( std::move( result ) );
	}
};

} // namespace engine::build::merkle
