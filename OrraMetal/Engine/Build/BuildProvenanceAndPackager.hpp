#pragma once

#include "Engine/Build/BuildProvenanceAndPackager.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#if defined( __APPLE__ )
#include <AvailabilityMacros.h>
#include <CommonCrypto/CommonDigest.h>
#include <crt_externs.h>
#else
extern char** environ;
#endif

namespace engine::build {

// ============================================================================
// Streaming SHA-256 Digest Helper (CommonCrypto on macOS + Pure C++20 Fallback)
// ============================================================================

class BuildSha256 {
#if defined( __APPLE__ )
	CC_SHA256_CTX ctx_{};
#else
	uint32_t state_[8]{ 0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
						0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u };
	uint64_t totalBits_ = 0u;
	std::array<uint8_t, 64> block_{};
	size_t blockLen_ = 0u;

	static constexpr uint32_t rotr32( uint32_t x, uint32_t n ) noexcept {
		return ( x >> n ) | ( x << ( 32u - n ) );
	}

	void transformBlock( const uint8_t* data ) noexcept {
		static constexpr uint32_t kK[64] = {
			0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u,
			0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu,
			0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu,
			0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau, 0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
			0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu,
			0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
			0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u, 0x19a4c116u,
			0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
			0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u,
			0xc67178f2u,
		};
		uint32_t w[64]{};
		for ( size_t i = 0; i < 16u; ++i ) {
			w[i] = ( static_cast<uint32_t>( data[i * 4u] ) << 24u ) |
				   ( static_cast<uint32_t>( data[i * 4u + 1u] ) << 16u ) |
				   ( static_cast<uint32_t>( data[i * 4u + 2u] ) << 8u ) |
				   static_cast<uint32_t>( data[i * 4u + 3u] );
		}
		for ( size_t i = 16u; i < 64u; ++i ) {
			const uint32_t s0 = rotr32( w[i - 15u], 7u ) ^ rotr32( w[i - 15u], 18u ) ^ ( w[i - 15u] >> 3u );
			const uint32_t s1 = rotr32( w[i - 2u], 17u ) ^ rotr32( w[i - 2u], 19u ) ^ ( w[i - 2u] >> 10u );
			w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
		}
		uint32_t a = state_[0];
		uint32_t b = state_[1];
		uint32_t c = state_[2];
		uint32_t d = state_[3];
		uint32_t e = state_[4];
		uint32_t f = state_[5];
		uint32_t g = state_[6];
		uint32_t h = state_[7];
		for ( size_t i = 0; i < 64u; ++i ) {
			const uint32_t s1 = rotr32( e, 6u ) ^ rotr32( e, 11u ) ^ rotr32( e, 25u );
			const uint32_t ch = ( e & f ) ^ ( ( ~e ) & g );
			const uint32_t t1 = h + s1 + ch + kK[i] + w[i];
			const uint32_t s0 = rotr32( a, 2u ) ^ rotr32( a, 13u ) ^ rotr32( a, 22u );
			const uint32_t maj = ( a & b ) ^ ( a & c ) ^ ( b & c );
			const uint32_t t2 = s0 + maj;
			h = g;
			g = f;
			f = e;
			e = d + t1;
			d = c;
			c = b;
			b = a;
			a = t1 + t2;
		}
		state_[0] += a;
		state_[1] += b;
		state_[2] += c;
		state_[3] += d;
		state_[4] += e;
		state_[5] += f;
		state_[6] += g;
		state_[7] += h;
	}
#endif

public:
	BuildSha256() noexcept {
#if defined( __APPLE__ )
		CC_SHA256_Init( &ctx_ );
#endif
	}

	void update( const void* data, size_t size ) noexcept {
		if ( size == 0u || data == nullptr ) {
			return;
		}
#if defined( __APPLE__ )
		const auto* p = static_cast<const uint8_t*>( data );
		size_t remaining = size;
		while ( remaining > 0u ) {
			const CC_LONG chunk = static_cast<CC_LONG>( std::min<size_t>( remaining, 0x40000000u ) );
			CC_SHA256_Update( &ctx_, p, chunk );
			p += chunk;
			remaining -= static_cast<size_t>( chunk );
		}
#else
		const auto* p = static_cast<const uint8_t*>( data );
		totalBits_ += static_cast<uint64_t>( size ) * 8ull;
		size_t off = 0u;
		if ( blockLen_ > 0u ) {
			const size_t take = std::min( size, 64u - blockLen_ );
			std::memcpy( block_.data() + blockLen_, p, take );
			blockLen_ += take;
			off += take;
			if ( blockLen_ == 64u ) {
				transformBlock( block_.data() );
				blockLen_ = 0u;
			}
		}
		while ( off + 64u <= size ) {
			transformBlock( p + off );
			off += 64u;
		}
		if ( off < size ) {
			blockLen_ = size - off;
			std::memcpy( block_.data(), p + off, blockLen_ );
		}
#endif
	}

	void update( std::string_view text ) noexcept { update( text.data(), text.size() ); }

	[[nodiscard]] BuildDigest256 finalize() noexcept {
		BuildDigest256 out{};
#if defined( __APPLE__ )
		CC_SHA256_Final( out.bytes.data(), &ctx_ );
#else
		block_[blockLen_++] = 0x80u;
		if ( blockLen_ > 56u ) {
			std::memset( block_.data() + blockLen_, 0, 64u - blockLen_ );
			transformBlock( block_.data() );
			blockLen_ = 0u;
		}
		std::memset( block_.data() + blockLen_, 0, 56u - blockLen_ );
		for ( size_t i = 0; i < 8u; ++i ) {
			block_[56u + i] = static_cast<uint8_t>( ( totalBits_ >> ( 56u - i * 8u ) ) & 0xFFu );
		}
		transformBlock( block_.data() );
		for ( size_t i = 0; i < 8u; ++i ) {
			out.bytes[i * 4u] = static_cast<uint8_t>( ( state_[i] >> 24u ) & 0xFFu );
			out.bytes[i * 4u + 1u] = static_cast<uint8_t>( ( state_[i] >> 16u ) & 0xFFu );
			out.bytes[i * 4u + 2u] = static_cast<uint8_t>( ( state_[i] >> 8u ) & 0xFFu );
			out.bytes[i * 4u + 3u] = static_cast<uint8_t>( state_[i] & 0xFFu );
		}
#endif
		return out;
	}

	[[nodiscard]] static BuildDigest256 hashBytes( const void* data, size_t size ) noexcept {
		BuildSha256 h;
		h.update( data, size );
		return h.finalize();
	}

	[[nodiscard]] static BuildDigest256 hashString( std::string_view text ) noexcept {
		return hashBytes( text.data(), text.size() );
	}
};

// ============================================================================
// Internal Helpers (JSON, Paths, Monotonic Clock, Atomic Temp IDs)
// ============================================================================

namespace guard_detail {

[[nodiscard]] inline uint64_t monotonicNowNs() noexcept {
	const auto now = std::chrono::steady_clock::now().time_since_epoch();
	return static_cast<uint64_t>( std::chrono::duration_cast<std::chrono::nanoseconds>( now ).count() );
}

[[nodiscard]] inline uint64_t nextTempNonce() noexcept {
	static std::atomic<uint64_t> counter{ 1u };
	return counter.fetch_add( 1u, std::memory_order_relaxed );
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

[[nodiscard]] inline std::string trimAscii( std::string_view s ) {
	size_t b = 0u;
	size_t e = s.size();
	while ( b < e && std::isspace( static_cast<unsigned char>( s[b] ) ) != 0 ) {
		++b;
	}
	while ( e > b && std::isspace( static_cast<unsigned char>( s[e - 1u] ) ) != 0 ) {
		--e;
	}
	return std::string( s.substr( b, e - b ) );
}

[[nodiscard]] inline BuildGuardResult<std::string> normalizePackageRelPath( std::string_view raw ) {
	if ( raw.empty() ) {
		return buildGuardErr<std::string>( BuildGuardStatus::PathTraversalRejected, {},
										   "package artifact relative path must not be empty" );
	}
	if ( raw.front() == '/' || raw.front() == '\\' ) {
		return buildGuardErr<std::string>( BuildGuardStatus::PathTraversalRejected, std::string( raw ),
										   "package artifact path must be relative, not absolute" );
	}
	for ( const unsigned char ch : raw ) {
		if ( ch < 0x20u || ch == '\\' || ch == '\t' || ch == '\n' || ch == '\r' ) {
			return buildGuardErr<std::string>(
				BuildGuardStatus::PathTraversalRejected, std::string( raw ),
				"package artifact path contains disallowed control or backslash character" );
		}
	}
	std::vector<std::string_view> parts;
	size_t pos = 0u;
	while ( pos <= raw.size() ) {
		const size_t slash = raw.find( '/', pos );
		const std::string_view seg =
			( slash == std::string_view::npos ) ? raw.substr( pos ) : raw.substr( pos, slash - pos );
		if ( seg.empty() || seg == "." || seg == ".." ) {
			return buildGuardErr<std::string>(
				BuildGuardStatus::PathTraversalRejected, std::string( raw ),
				"package artifact path contains empty, '.', or '..' segment" );
		}
		parts.push_back( seg );
		if ( slash == std::string_view::npos ) {
			break;
		}
		pos = slash + 1u;
	}
	std::string out;
	out.reserve( raw.size() );
	for ( size_t i = 0; i < parts.size(); ++i ) {
		if ( i > 0u ) {
			out.push_back( '/' );
		}
		out.append( parts[i] );
	}
	return buildGuardOk<std::string>( std::move( out ) );
}

[[nodiscard]] inline ProvenanceFileStamp stampFromStat( const struct stat& st ) noexcept {
	ProvenanceFileStamp stamp{};
	stamp.dev = static_cast<uint64_t>( st.st_dev );
	stamp.inode = static_cast<uint64_t>( st.st_ino );
	stamp.sizeBytes = static_cast<uint64_t>( st.st_size );
#if defined( __APPLE__ )
	stamp.mtimeNs = static_cast<int64_t>( st.st_mtimespec.tv_sec ) * 1'000'000'000ll +
					static_cast<int64_t>( st.st_mtimespec.tv_nsec );
	stamp.ctimeNs = static_cast<int64_t>( st.st_ctimespec.tv_sec ) * 1'000'000'000ll +
					static_cast<int64_t>( st.st_ctimespec.tv_nsec );
#else
	stamp.mtimeNs = static_cast<int64_t>( st.st_mtim.tv_sec ) * 1'000'000'000ll +
					static_cast<int64_t>( st.st_mtim.tv_nsec );
	stamp.ctimeNs = static_cast<int64_t>( st.st_ctim.tv_sec ) * 1'000'000'000ll +
					static_cast<int64_t>( st.st_ctim.tv_nsec );
#endif
	stamp.modeBits = static_cast<uint32_t>( st.st_mode & 07777u );
	return stamp;
}

[[nodiscard]] inline bool fsyncFdBestEffort( int fd, bool fullFsync ) noexcept {
#if defined( __APPLE__ )
	if ( fullFsync ) {
		if ( ::fcntl( fd, F_FULLFSYNC ) == 0 ) {
			return true;
		}
		if ( errno != ENOTSUP && errno != EINVAL && errno != ENOTTY ) {
			return false;
		}
	}
#else
	(void)fullFsync;
#endif
	while ( ::fsync( fd ) != 0 ) {
		if ( errno == EINTR ) {
			continue;
		}
		return false;
	}
	return true;
}

[[nodiscard]] inline bool fsyncDirectoryBestEffort( const std::filesystem::path& dirPath,
													bool fullFsync ) noexcept {
	if ( dirPath.empty() ) {
		return true;
	}
	const int fd = ::open( dirPath.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC );
	if ( fd < 0 ) {
		return false;
	}
	const bool ok = fsyncFdBestEffort( fd, fullFsync );
	::close( fd );
	return ok;
}

[[nodiscard]] inline bool writeAllFd( int fd, const uint8_t* data, size_t size ) noexcept {
	size_t written = 0u;
	while ( written < size ) {
		const ssize_t n = ::write( fd, data + written, size - written );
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

[[nodiscard]] inline std::vector<std::string>
buildChildEnvStrings( const std::vector<std::pair<std::string, std::string>>& overrides,
					  int inheritedLockFd ) {
	std::map<std::string, std::string> envMap;
#if defined( __APPLE__ )
	char*** envPtr = ::_NSGetEnviron();
	char** envp = ( envPtr != nullptr ) ? *envPtr : nullptr;
#else
	char** envp = environ;
#endif
	if ( envp != nullptr ) {
		for ( char** p = envp; *p != nullptr; ++p ) {
			const std::string_view entry( *p );
			const size_t eq = entry.find( '=' );
			if ( eq != std::string_view::npos ) {
				envMap[std::string( entry.substr( 0u, eq ) )] = std::string( entry.substr( eq + 1u ) );
			}
		}
	}
	for ( const auto& [k, v] : overrides ) {
		envMap[k] = v;
	}
	if ( inheritedLockFd >= 0 ) {
		envMap[std::string( kDefaultJobFdEnvVar )] = std::to_string( inheritedLockFd );
	}
	std::vector<std::string> out;
	out.reserve( envMap.size() );
	for ( const auto& [k, v] : envMap ) {
		out.push_back( k + "=" + v );
	}
	return out;
}

[[nodiscard]] inline std::string serializeFileRecordJson( const ProvenanceFileRecord& rec ) {
	std::string out;
	out.reserve( 256u );
	out.append( "{\"path\":" );
	appendJsonEscaped( out, rec.path );
	out.append( ",\"dev\":" );
	out.append( std::to_string( rec.stamp.dev ) );
	out.append( ",\"inode\":" );
	out.append( std::to_string( rec.stamp.inode ) );
	out.append( ",\"size_bytes\":" );
	out.append( std::to_string( rec.stamp.sizeBytes ) );
	out.append( ",\"mtime_ns\":" );
	out.append( std::to_string( rec.stamp.mtimeNs ) );
	out.append( ",\"ctime_ns\":" );
	out.append( std::to_string( rec.stamp.ctimeNs ) );
	out.append( ",\"mode_bits\":" );
	out.append( std::to_string( rec.stamp.modeBits ) );
	out.append( ",\"sha256\":" );
	appendJsonEscaped( out, rec.sha256.toHex() );
	out.push_back( '}' );
	return out;
}

[[nodiscard]] inline BuildGuardResult<ProvenanceFileRecord>
parseFileRecordJson( const engine::core::ConfigObject& obj, std::string_view filePath,
					 std::string_view prefix ) {
	engine::core::ConfigReader r( obj, filePath, prefix );
	ProvenanceFileRecord rec{};
	rec.path = r.requireString( "path", false );
	rec.stamp.dev = static_cast<uint64_t>( r.requireInt64AtLeast( "dev", 0ll ) );
	rec.stamp.inode = static_cast<uint64_t>( r.requireInt64AtLeast( "inode", 0ll ) );
	rec.stamp.sizeBytes = static_cast<uint64_t>( r.requireInt64AtLeast( "size_bytes", 0ll ) );
	rec.stamp.mtimeNs = r.requireInt64( "mtime_ns", std::numeric_limits<int64_t>::min(),
										std::numeric_limits<int64_t>::max() );
	rec.stamp.ctimeNs = r.requireInt64( "ctime_ns", std::numeric_limits<int64_t>::min(),
										std::numeric_limits<int64_t>::max() );
	rec.stamp.modeBits = r.requireUint( "mode_bits", 0u, 07777u );
	const std::string hex = r.requireString( "sha256", false );
	if ( auto st = r.finishStrict(); !st ) {
		return buildGuardErr<ProvenanceFileRecord>( BuildGuardStatus::ParseError, std::string( filePath ),
													st.error().format() );
	}
	const auto parsedDigest = BuildDigest256::fromHex( hex );
	if ( !parsedDigest.has_value() ) {
		return buildGuardErr<ProvenanceFileRecord>( BuildGuardStatus::ParseError, std::string( filePath ),
													"invalid sha256 hex string in provenance record" );
	}
	rec.sha256 = *parsedDigest;
	return buildGuardOk<ProvenanceFileRecord>( std::move( rec ) );
}

[[nodiscard]] inline std::filesystem::path normalizePathLexically( const std::filesystem::path& p ) {
	return p.lexically_normal();
}

} // namespace guard_detail

// ============================================================================
// Native posix_spawn(2) + poll(2) + wait4(2) Subprocess Runner
// ============================================================================

[[nodiscard]] inline BuildGuardResult<SubprocessResult> runSubprocess( const SubprocessSpec& spec ) {
	if ( spec.argv.empty() || spec.argv[0].empty() ) {
		return buildGuardErr<SubprocessResult>( BuildGuardStatus::InvalidArgument, "posix_spawn",
												"command argv must not be empty" );
	}

	int outPipe[2] = { -1, -1 };
	int errPipe[2] = { -1, -1 };
	if ( ::pipe( outPipe ) != 0 ) {
		return buildGuardErr<SubprocessResult>(
			BuildGuardStatus::IoError, spec.argv[0],
			std::string( "pipe(stdout) failed: " ) + std::strerror( errno ) );
	}
	if ( ::pipe( errPipe ) != 0 ) {
		::close( outPipe[0] );
		::close( outPipe[1] );
		return buildGuardErr<SubprocessResult>(
			BuildGuardStatus::IoError, spec.argv[0],
			std::string( "pipe(stderr) failed: " ) + std::strerror( errno ) );
	}

	auto setNonBlockCloexec = []( int fd ) noexcept {
		const int fl = ::fcntl( fd, F_GETFL );
		if ( fl >= 0 ) {
			(void)::fcntl( fd, F_SETFL, fl | O_NONBLOCK );
		}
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
		return buildGuardErr<SubprocessResult>( BuildGuardStatus::SubprocessFailed, spec.argv[0],
												"posix_spawn_file_actions_init failed" );
	}

	posix_spawnattr_t spawnAttr{};
	if ( ::posix_spawnattr_init( &spawnAttr ) != 0 ) {
		(void)::posix_spawn_file_actions_destroy( &actions );
		::close( outPipe[0] );
		::close( outPipe[1] );
		::close( errPipe[0] );
		::close( errPipe[1] );
		return buildGuardErr<SubprocessResult>( BuildGuardStatus::SubprocessFailed, spec.argv[0],
												"posix_spawnattr_init failed" );
	}

	struct SpawnCleanup {
		posix_spawn_file_actions_t* act = nullptr;
		posix_spawnattr_t* attr = nullptr;
		int outR = -1;
		int outW = -1;
		int errR = -1;
		int errW = -1;

		~SpawnCleanup() noexcept {
			if ( attr != nullptr ) {
				(void)::posix_spawnattr_destroy( attr );
			}
			if ( act != nullptr ) {
				(void)::posix_spawn_file_actions_destroy( act );
			}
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
#if defined( __APPLE__ )
	if ( spec.inheritedLockFd >= 0 ) {
		(void)::posix_spawn_file_actions_addinherit_np( &actions, spec.inheritedLockFd );
	}
#endif

	std::string cwdStr;
	if ( !spec.workingDir.empty() ) {
		cwdStr = spec.workingDir.string();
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

	std::vector<std::string> argvCopy = spec.argv;
	std::vector<char*> cArgv;
	cArgv.reserve( argvCopy.size() + 1u );
	for ( auto& arg : argvCopy ) {
		cArgv.push_back( arg.data() );
	}
	cArgv.push_back( nullptr );

	std::vector<std::string> envStrings =
		guard_detail::buildChildEnvStrings( spec.extraEnv, spec.inheritedLockFd );
	std::vector<char*> cEnvp;
	cEnvp.reserve( envStrings.size() + 1u );
	for ( auto& entry : envStrings ) {
		cEnvp.push_back( entry.data() );
	}
	cEnvp.push_back( nullptr );

	const uint64_t t0Ns = guard_detail::monotonicNowNs();
	pid_t pid = -1;
	const int spawnRc =
		( argvCopy[0].find( '/' ) != std::string::npos )
			? ::posix_spawn( &pid, argvCopy[0].c_str(), &actions, &spawnAttr, cArgv.data(), cEnvp.data() )
			: ::posix_spawnp( &pid, argvCopy[0].c_str(), &actions, &spawnAttr, cArgv.data(), cEnvp.data() );
	if ( spawnRc != 0 ) {
		return buildGuardErr<SubprocessResult>(
			BuildGuardStatus::SubprocessFailed, argvCopy[0],
			std::string( "posix_spawn failed: " ) + std::strerror( spawnRc ) );
	}

	::close( guard.outW );
	guard.outW = -1;
	::close( guard.errW );
	guard.errW = -1;

	SubprocessResult res{};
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

	const uint64_t timeoutNs = static_cast<uint64_t>( spec.timeoutMs ) * 1'000'000ull;
	constexpr uint64_t kPostExitPipeGraceNs = 50'000'000ull;

	while ( outOpen || errOpen || !reaped ) {
		const uint64_t nowNs = guard_detail::monotonicNowNs();
		if ( !reaped && timeoutNs > 0u && ( nowNs - t0Ns ) >= timeoutNs ) {
			res.timedOut = true;
			(void)::kill( -pid, SIGTERM );
			(void)::kill( pid, SIGTERM );
			const uint64_t killDeadline = guard_detail::monotonicNowNs() + 100'000'000ull;
			while ( !reaped ) {
				const pid_t w = ::wait4( pid, &waitStatus, WNOHANG, &ru );
				if ( w == pid ) {
					reaped = true;
					reapedAtNs = guard_detail::monotonicNowNs();
					break;
				}
				if ( guard_detail::monotonicNowNs() >= killDeadline ) {
					(void)::kill( -pid, SIGKILL );
					(void)::kill( pid, SIGKILL );
					(void)::wait4( pid, &waitStatus, 0, &ru );
					reaped = true;
					reapedAtNs = guard_detail::monotonicNowNs();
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
				reapedAtNs = guard_detail::monotonicNowNs();
				if ( outOpen ) {
					drainPipe( guard.outR, res.stdoutText, outOpen );
				}
				if ( errOpen ) {
					drainPipe( guard.errR, res.stderrText, errOpen );
				}
			}
		} else if ( ( guard_detail::monotonicNowNs() - reapedAtNs ) >= kPostExitPipeGraceNs ) {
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
	res.durationMs = ( guard_detail::monotonicNowNs() - t0Ns ) / 1'000'000ull;

	if ( res.timedOut ) {
		return buildGuardErr<SubprocessResult>(
			BuildGuardStatus::SubprocessTimedOut, argvCopy[0],
			"subprocess exceeded timeout of " + std::to_string( spec.timeoutMs ) + " ms" );
	}
	return buildGuardOk<SubprocessResult>( std::move( res ) );
}

// ============================================================================
// AtomicPackager (Staged Write + F_FULLFSYNC/fsync + rename/RENAME_SWAP +
//                 Deterministic Content.tsv & Signed Release.json Receipt)
// ============================================================================

class AtomicPackager {
	BuildProvenanceAndPackagerConfig cfg_{};

	static std::string buildReceiptSigningPayload( uint32_t schemaVersion, std::string_view packageId,
												   std::string_view versionLabel,
												   std::string_view inventoryFilename,
												   const BuildDigest256& inventorySha256,
												   const BuildDigest256& treeDigestSha256,
												   uint32_t artifactCount, uint64_t totalArtifactBytes,
												   const std::vector<std::pair<std::string, std::string>>& sortedMeta ) {
		std::string payload;
		payload.reserve( 512u );
		payload.append( "ORRA-PACKAGE-RECEIPT-V1\n" );
		payload.append( "schema_version=" );
		payload.append( std::to_string( schemaVersion ) );
		payload.push_back( '\n' );
		payload.append( "package_id=" );
		payload.append( packageId );
		payload.push_back( '\n' );
		payload.append( "version_label=" );
		payload.append( versionLabel );
		payload.push_back( '\n' );
		payload.append( "inventory_filename=" );
		payload.append( inventoryFilename );
		payload.push_back( '\n' );
		payload.append( "inventory_sha256=" );
		payload.append( inventorySha256.toHex() );
		payload.push_back( '\n' );
		payload.append( "tree_digest_sha256=" );
		payload.append( treeDigestSha256.toHex() );
		payload.push_back( '\n' );
		payload.append( "artifact_count=" );
		payload.append( std::to_string( artifactCount ) );
		payload.push_back( '\n' );
		payload.append( "total_artifact_bytes=" );
		payload.append( std::to_string( totalArtifactBytes ) );
		payload.push_back( '\n' );
		for ( const auto& [k, v] : sortedMeta ) {
			payload.append( "meta." );
			payload.append( k );
			payload.push_back( '=' );
			payload.append( v );
			payload.push_back( '\n' );
		}
		return payload;
	}

	static BuildDigest256 computeInventoryTreeDigest( const std::vector<PackageInventoryEntry>& sortedEntries ) {
		BuildSha256 h;
		for ( const auto& e : sortedEntries ) {
			h.update( e.relPath );
			h.update( "\0", 1u );
			h.update( e.sha256.toHex() );
			h.update( "\t", 1u );
			h.update( std::to_string( e.sizeBytes ) );
			h.update( e.executable ? "\t0755\n" : "\t0644\n" );
		}
		return h.finalize();
	}

	static std::string serializeContentTsv( const std::vector<PackageInventoryEntry>& sortedEntries ) {
		std::string out;
		out.reserve( sortedEntries.size() * 128u );
		for ( const auto& e : sortedEntries ) {
			out.append( e.sha256.toHex() );
			out.push_back( '\t' );
			out.append( std::to_string( e.sizeBytes ) );
			out.push_back( '\t' );
			out.append( e.executable ? "0755" : "0644" );
			out.push_back( '\t' );
			out.append( e.relPath );
			out.push_back( '\n' );
		}
		return out;
	}

	static std::string serializeReceiptJson( const PackageReceipt& receipt,
											 const std::vector<std::pair<std::string, std::string>>& sortedMeta ) {
		std::string out;
		out.reserve( 1024u );
		out.append( "{\n" );
		out.append( "  \"schema_version\": " );
		out.append( std::to_string( receipt.schemaVersion ) );
		out.append( ",\n  \"package_id\": " );
		guard_detail::appendJsonEscaped( out, receipt.packageId );
		out.append( ",\n  \"version_label\": " );
		guard_detail::appendJsonEscaped( out, receipt.versionLabel );
		out.append( ",\n  \"inventory_filename\": " );
		guard_detail::appendJsonEscaped( out, receipt.inventoryFilename );
		out.append( ",\n  \"inventory_sha256\": " );
		guard_detail::appendJsonEscaped( out, receipt.inventorySha256.toHex() );
		out.append( ",\n  \"tree_digest_sha256\": " );
		guard_detail::appendJsonEscaped( out, receipt.treeDigestSha256.toHex() );
		out.append( ",\n  \"artifact_count\": " );
		out.append( std::to_string( receipt.artifactCount ) );
		out.append( ",\n  \"total_artifact_bytes\": " );
		out.append( std::to_string( receipt.totalArtifactBytes ) );
		out.append( ",\n  \"metadata\": {" );
		for ( size_t i = 0; i < sortedMeta.size(); ++i ) {
			if ( i > 0u ) {
				out.push_back( ',' );
			}
			out.append( "\n    " );
			guard_detail::appendJsonEscaped( out, sortedMeta[i].first );
			out.append( ": " );
			guard_detail::appendJsonEscaped( out, sortedMeta[i].second );
		}
		if ( !sortedMeta.empty() ) {
			out.append( "\n  " );
		}
		out.append( "},\n  \"signature_sha256\": " );
		guard_detail::appendJsonEscaped( out, receipt.signatureSha256.toHex() );
		out.append( "\n}\n" );
		return out;
	}

	static BuildGuardResult<BuildDigest256> hashRegularFileStream( const std::filesystem::path& path,
																   bool rejectSymlinks,
																   uint64_t& outSizeBytes,
																   uint32_t& outModeBits ) {
		struct stat st{};
		if ( ::lstat( path.c_str(), &st ) != 0 ) {
			return buildGuardErr<BuildDigest256>(
				BuildGuardStatus::IoError, path.string(),
				std::string( "lstat() failed: " ) + std::strerror( errno ) );
		}
		if ( rejectSymlinks && S_ISLNK( st.st_mode ) ) {
			return buildGuardErr<BuildDigest256>( BuildGuardStatus::SymlinkRejected, path.string(),
												  "symlink rejected during package verification" );
		}
		if ( !S_ISREG( st.st_mode ) ) {
			return buildGuardErr<BuildDigest256>( BuildGuardStatus::IoError, path.string(),
												  "path is not a regular file" );
		}
		const int flags = O_RDONLY | O_CLOEXEC | ( rejectSymlinks ? O_NOFOLLOW : 0 );
		const int fd = ::open( path.c_str(), flags );
		if ( fd < 0 ) {
			const auto status = ( errno == ELOOP ) ? BuildGuardStatus::SymlinkRejected : BuildGuardStatus::IoError;
			return buildGuardErr<BuildDigest256>( status, path.string(),
												  std::string( "open() failed: " ) + std::strerror( errno ) );
		}
		BuildSha256 hasher;
		std::array<uint8_t, 65536> buf{};
		uint64_t total = 0u;
		for ( ;; ) {
			const ssize_t n = ::read( fd, buf.data(), buf.size() );
			if ( n > 0 ) {
				hasher.update( buf.data(), static_cast<size_t>( n ) );
				total += static_cast<uint64_t>( n );
			} else if ( n == 0 ) {
				break;
			} else if ( errno == EINTR ) {
				continue;
			} else {
				const int err = errno;
				::close( fd );
				return buildGuardErr<BuildDigest256>(
					BuildGuardStatus::IoError, path.string(),
					std::string( "read() failed: " ) + std::strerror( err ) );
			}
		}
		::close( fd );
		outSizeBytes = total;
		outModeBits = static_cast<uint32_t>( st.st_mode & 07777u );
		return buildGuardOk<BuildDigest256>( hasher.finalize() );
	}

	static BuildGuardResult<std::string> readRegularFileText( const std::filesystem::path& path,
															  size_t maxBytes, bool rejectSymlinks,
															  BuildDigest256* outDigest = nullptr ) {
		struct stat st{};
		if ( ::lstat( path.c_str(), &st ) != 0 ) {
			return buildGuardErr<std::string>( BuildGuardStatus::IoError, path.string(),
											   std::string( "lstat() failed: " ) + std::strerror( errno ) );
		}
		if ( rejectSymlinks && S_ISLNK( st.st_mode ) ) {
			return buildGuardErr<std::string>( BuildGuardStatus::SymlinkRejected, path.string(),
											   "symlink rejected" );
		}
		if ( !S_ISREG( st.st_mode ) ) {
			return buildGuardErr<std::string>( BuildGuardStatus::IoError, path.string(),
											   "path is not a regular file" );
		}
		if ( static_cast<uint64_t>( st.st_size ) > static_cast<uint64_t>( maxBytes ) ) {
			return buildGuardErr<std::string>( BuildGuardStatus::LimitExceeded, path.string(),
											   "file exceeds configured maximum byte limit" );
		}
		const int flags = O_RDONLY | O_CLOEXEC | ( rejectSymlinks ? O_NOFOLLOW : 0 );
		const int fd = ::open( path.c_str(), flags );
		if ( fd < 0 ) {
			const auto status = ( errno == ELOOP ) ? BuildGuardStatus::SymlinkRejected : BuildGuardStatus::IoError;
			return buildGuardErr<std::string>( status, path.string(),
											   std::string( "open() failed: " ) + std::strerror( errno ) );
		}
		std::string out;
		out.reserve( static_cast<size_t>( st.st_size ) );
		std::array<char, 16384> buf{};
		for ( ;; ) {
			const ssize_t n = ::read( fd, buf.data(), buf.size() );
			if ( n > 0 ) {
				if ( out.size() + static_cast<size_t>( n ) > maxBytes ) {
					::close( fd );
					return buildGuardErr<std::string>( BuildGuardStatus::LimitExceeded, path.string(),
													   "file grew past configured maximum byte limit" );
				}
				out.append( buf.data(), static_cast<size_t>( n ) );
			} else if ( n == 0 ) {
				break;
			} else if ( errno == EINTR ) {
				continue;
			} else {
				const int err = errno;
				::close( fd );
				return buildGuardErr<std::string>(
					BuildGuardStatus::IoError, path.string(),
					std::string( "read() failed: " ) + std::strerror( err ) );
			}
		}
		::close( fd );
		if ( outDigest != nullptr ) {
			*outDigest = BuildSha256::hashString( out );
		}
		return buildGuardOk<std::string>( std::move( out ) );
	}

	static BuildGuardResult<PackageInventoryEntry>
	copyAndStageArtifact( const std::filesystem::path& srcPath, const std::filesystem::path& dstPath,
						  const std::string& normRelPath, bool executable, bool rejectSymlinks,
						  bool requireNonEmpty, bool fullFsync, bool verifyStagedDigest ) {
		struct stat preSt{};
		if ( ::lstat( srcPath.c_str(), &preSt ) != 0 ) {
			return buildGuardErr<PackageInventoryEntry>(
				BuildGuardStatus::IoError, srcPath.string(),
				std::string( "lstat() failed on artifact source: " ) + std::strerror( errno ) );
		}
		if ( rejectSymlinks && S_ISLNK( preSt.st_mode ) ) {
			return buildGuardErr<PackageInventoryEntry>( BuildGuardStatus::SymlinkRejected, srcPath.string(),
														 "artifact source must not be a symlink" );
		}
		if ( !S_ISREG( preSt.st_mode ) ) {
			return buildGuardErr<PackageInventoryEntry>( BuildGuardStatus::IoError, srcPath.string(),
														 "artifact source is not a regular file" );
		}
		if ( requireNonEmpty && preSt.st_size == 0 ) {
			return buildGuardErr<PackageInventoryEntry>( BuildGuardStatus::EmptyFileRejected, srcPath.string(),
														 "artifact source must not be empty" );
		}
		const ProvenanceFileStamp pinnedStamp = guard_detail::stampFromStat( preSt );

		std::error_code ec;
		if ( dstPath.has_parent_path() ) {
			std::filesystem::create_directories( dstPath.parent_path(), ec );
			if ( ec ) {
				return buildGuardErr<PackageInventoryEntry>(
					BuildGuardStatus::IoError, dstPath.string(),
					"failed to create staged artifact directory: " + ec.message() );
			}
		}

		const int srcFlags = O_RDONLY | O_CLOEXEC | ( rejectSymlinks ? O_NOFOLLOW : 0 );
		const int srcFd = ::open( srcPath.c_str(), srcFlags );
		if ( srcFd < 0 ) {
			const auto stCode = ( errno == ELOOP ) ? BuildGuardStatus::SymlinkRejected : BuildGuardStatus::IoError;
			return buildGuardErr<PackageInventoryEntry>(
				stCode, srcPath.string(), std::string( "open(source) failed: " ) + std::strerror( errno ) );
		}

		const uint32_t mode = executable ? 0755u : 0644u;
		const int dstFd = ::open( dstPath.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, mode );
		if ( dstFd < 0 ) {
			const int err = errno;
			::close( srcFd );
			return buildGuardErr<PackageInventoryEntry>(
				BuildGuardStatus::IoError, dstPath.string(),
				std::string( "open(staged) failed: " ) + std::strerror( err ) );
		}

		BuildSha256 hasher;
		std::array<uint8_t, 65536> buf{};
		uint64_t copiedBytes = 0u;
		bool ioFailed = false;
		int ioErrno = 0;

		for ( ;; ) {
			const ssize_t n = ::read( srcFd, buf.data(), buf.size() );
			if ( n > 0 ) {
				if ( !guard_detail::writeAllFd( dstFd, buf.data(), static_cast<size_t>( n ) ) ) {
					ioFailed = true;
					ioErrno = errno;
					break;
				}
				hasher.update( buf.data(), static_cast<size_t>( n ) );
				copiedBytes += static_cast<uint64_t>( n );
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
			(void)::unlink( dstPath.c_str() );
			return buildGuardErr<PackageInventoryEntry>(
				BuildGuardStatus::IoError, dstPath.string(),
				std::string( "artifact copy failed: " ) + std::strerror( ioErrno ) );
		}

		(void)::fchmod( dstFd, static_cast<mode_t>( mode ) );
		if ( !guard_detail::fsyncFdBestEffort( dstFd, fullFsync ) ) {
			const int err = errno;
			::close( dstFd );
			(void)::unlink( dstPath.c_str() );
			return buildGuardErr<PackageInventoryEntry>(
				BuildGuardStatus::IoError, dstPath.string(),
				std::string( "fsync(staged artifact) failed: " ) + std::strerror( err ) );
		}
		::close( dstFd );

		// TOCTOU post-copy verification of source file stamp.
		struct stat postSt{};
		if ( ::lstat( srcPath.c_str(), &postSt ) != 0 ||
			 !pinnedStamp.matchesMetadata( guard_detail::stampFromStat( postSt ) ) ||
			 copiedBytes != pinnedStamp.sizeBytes ) {
			(void)::unlink( dstPath.c_str() );
			return buildGuardErr<PackageInventoryEntry>(
				BuildGuardStatus::ConcurrentEditDetected, srcPath.string(),
				"artifact source changed during staging copy" );
		}

		const BuildDigest256 copyDigest = hasher.finalize();
		if ( verifyStagedDigest ) {
			uint64_t readBackSize = 0u;
			uint32_t readBackMode = 0u;
			auto readBack = hashRegularFileStream( dstPath, true, readBackSize, readBackMode );
			if ( !readBack ) {
				return buildGuardErr<PackageInventoryEntry>( std::move( readBack ).error() );
			}
			if ( readBackSize != copiedBytes || !( readBack.value() == copyDigest ) ) {
				return buildGuardErr<PackageInventoryEntry>(
					BuildGuardStatus::DigestMismatch, dstPath.string(),
					"staged artifact failed read-back SHA-256 verification" );
			}
		}

		PackageInventoryEntry entry{};
		entry.relPath = normRelPath;
		entry.sizeBytes = copiedBytes;
		entry.executable = executable;
		entry.sha256 = copyDigest;
		return buildGuardOk<PackageInventoryEntry>( std::move( entry ) );
	}

public:
	explicit AtomicPackager( BuildProvenanceAndPackagerConfig cfg = {} ) : cfg_( std::move( cfg ) ) {}

	[[nodiscard]] const BuildProvenanceAndPackagerConfig& config() const noexcept { return cfg_; }

	// Staged write + fchmod + F_FULLFSYNC/fsync + atomic rename() + parent dir fsync.
	[[nodiscard]] static BuildGuardResult<engine::fx::Unit>
	atomicWriteFile( const std::filesystem::path& targetPath, std::span<const uint8_t> data,
					 uint32_t mode = 0644u, bool fullFsync = true ) {
		if ( targetPath.empty() ) {
			return buildGuardErr<engine::fx::Unit>( BuildGuardStatus::InvalidArgument, {},
													"target path must not be empty" );
		}
		std::error_code ec;
		const std::filesystem::path parent = targetPath.parent_path();
		if ( !parent.empty() ) {
			std::filesystem::create_directories( parent, ec );
			if ( ec ) {
				return buildGuardErr<engine::fx::Unit>(
					BuildGuardStatus::IoError, parent.string(),
					"failed to create parent directories: " + ec.message() );
			}
		}

		const std::string tmpName = "." + targetPath.filename().string() + ".tmp." +
									std::to_string( static_cast<long long>( ::getpid() ) ) + "." +
									std::to_string( guard_detail::nextTempNonce() );
		const std::filesystem::path tmpPath = parent.empty() ? std::filesystem::path( tmpName )
															 : ( parent / tmpName );

		const int fd = ::open( tmpPath.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, mode );
		if ( fd < 0 ) {
			return buildGuardErr<engine::fx::Unit>(
				BuildGuardStatus::IoError, tmpPath.string(),
				std::string( "open(temp) failed: " ) + std::strerror( errno ) );
		}

		if ( !data.empty() && !guard_detail::writeAllFd( fd, data.data(), data.size() ) ) {
			const int err = errno;
			::close( fd );
			(void)::unlink( tmpPath.c_str() );
			return buildGuardErr<engine::fx::Unit>(
				BuildGuardStatus::IoError, tmpPath.string(),
				std::string( "write(temp) failed: " ) + std::strerror( err ) );
		}

		(void)::fchmod( fd, static_cast<mode_t>( mode ) );
		if ( !guard_detail::fsyncFdBestEffort( fd, fullFsync ) ) {
			const int err = errno;
			::close( fd );
			(void)::unlink( tmpPath.c_str() );
			return buildGuardErr<engine::fx::Unit>(
				BuildGuardStatus::IoError, tmpPath.string(),
				std::string( "fsync(temp) failed: " ) + std::strerror( err ) );
		}
		::close( fd );

		if ( ::rename( tmpPath.c_str(), targetPath.c_str() ) != 0 ) {
			const int err = errno;
			(void)::unlink( tmpPath.c_str() );
			return buildGuardErr<engine::fx::Unit>(
				BuildGuardStatus::IoError, targetPath.string(),
				std::string( "rename() failed: " ) + std::strerror( err ) );
		}

		(void)guard_detail::fsyncDirectoryBestEffort( parent, fullFsync );
		return buildGuardOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] static BuildGuardResult<engine::fx::Unit>
	atomicWriteText( const std::filesystem::path& targetPath, std::string_view text, uint32_t mode = 0644u,
					 bool fullFsync = true ) {
		const auto* ptr = reinterpret_cast<const uint8_t*>( text.data() );
		return atomicWriteFile( targetPath, std::span<const uint8_t>( ptr, text.size() ), mode, fullFsync );
	}

	// Atomically installs a staged executable binary (0755) via fsync + rename().
	[[nodiscard]] static BuildGuardResult<engine::fx::Unit>
	atomicInstallBinary( const std::filesystem::path& stagedBinaryPath,
						 const std::filesystem::path& targetBinaryPath, bool fullFsync = true ) {
		struct stat st{};
		if ( ::lstat( stagedBinaryPath.c_str(), &st ) != 0 ) {
			return buildGuardErr<engine::fx::Unit>(
				BuildGuardStatus::IoError, stagedBinaryPath.string(),
				std::string( "lstat(staged binary) failed: " ) + std::strerror( errno ) );
		}
		if ( S_ISLNK( st.st_mode ) ) {
			return buildGuardErr<engine::fx::Unit>( BuildGuardStatus::SymlinkRejected,
													stagedBinaryPath.string(),
													"staged binary must not be a symlink" );
		}
		if ( !S_ISREG( st.st_mode ) || st.st_size == 0 ) {
			return buildGuardErr<engine::fx::Unit>( BuildGuardStatus::EmptyFileRejected,
													stagedBinaryPath.string(),
													"staged binary must be a non-empty regular file" );
		}

		std::ifstream in( stagedBinaryPath, std::ios::binary );
		if ( !in ) {
			return buildGuardErr<engine::fx::Unit>( BuildGuardStatus::IoError, stagedBinaryPath.string(),
													"failed to open staged binary for installation" );
		}
		std::vector<uint8_t> bytes( static_cast<size_t>( st.st_size ) );
		if ( !in.read( reinterpret_cast<char*>( bytes.data() ), static_cast<std::streamsize>( bytes.size() ) ) ) {
			return buildGuardErr<engine::fx::Unit>( BuildGuardStatus::IoError, stagedBinaryPath.string(),
													"failed to read staged binary bytes" );
		}
		return atomicWriteFile( targetBinaryPath, bytes, 0755u, fullFsync );
	}

	// Publishes a complete staged release package atomically with Content.tsv + signed Release.json.
	[[nodiscard]] BuildGuardResult<PackageReceipt> publishPackage( const PackagePublishSpec& spec ) const {
		if ( !cfg_.enabled ) {
			return buildGuardErr<PackageReceipt>( BuildGuardStatus::Disabled, spec.installDir.string(),
												  "packager is disabled by configuration" );
		}
		if ( spec.packageId.empty() || spec.versionLabel.empty() || spec.installDir.empty() ) {
			return buildGuardErr<PackageReceipt>(
				BuildGuardStatus::InvalidArgument, spec.installDir.string(),
				"packageId, versionLabel, and installDir must be non-empty" );
		}
		if ( spec.artifacts.empty() ) {
			return buildGuardErr<PackageReceipt>( BuildGuardStatus::InvalidArgument, spec.installDir.string(),
												  "package must contain at least one artifact" );
		}

		// Validate & normalize all relative artifact paths before touching disk.
		std::vector<std::pair<std::string, PackageArtifactSpec>> normalized;
		normalized.reserve( spec.artifacts.size() );
		std::unordered_set<std::string> seenRelPaths;
		for ( const auto& art : spec.artifacts ) {
			auto norm = guard_detail::normalizePackageRelPath( art.relPath );
			if ( !norm ) {
				return buildGuardErr<PackageReceipt>( std::move( norm ).error() );
			}
			if ( norm.value() == cfg_.packagerReleaseReceiptFilename ||
				 norm.value() == cfg_.packagerInventoryFilename ) {
				return buildGuardErr<PackageReceipt>(
					BuildGuardStatus::InvalidArgument, norm.value(),
					"artifact relPath collides with reserved package receipt/inventory file" );
			}
			if ( !seenRelPaths.insert( norm.value() ).second ) {
				return buildGuardErr<PackageReceipt>( BuildGuardStatus::InvalidArgument, norm.value(),
													  "duplicate artifact relPath in package" );
			}
			normalized.emplace_back( std::move( norm ).value(), art );
		}
		std::sort( normalized.begin(), normalized.end(),
				   []( const auto& a, const auto& b ) { return a.first < b.first; } );

		const std::filesystem::path installParent = spec.installDir.parent_path();
		const std::filesystem::path stagingParent =
			spec.stagingParentDir.empty() ? installParent : spec.stagingParentDir;
		std::error_code ec;
		if ( !installParent.empty() ) {
			std::filesystem::create_directories( installParent, ec );
			if ( ec ) {
				return buildGuardErr<PackageReceipt>(
					BuildGuardStatus::IoError, installParent.string(),
					"failed to create install parent directory: " + ec.message() );
			}
		}
		if ( !stagingParent.empty() ) {
			std::filesystem::create_directories( stagingParent, ec );
			if ( ec ) {
				return buildGuardErr<PackageReceipt>(
					BuildGuardStatus::IoError, stagingParent.string(),
					"failed to create staging parent directory: " + ec.message() );
			}
		}

		const std::string stageDirName = ".stage." + spec.installDir.filename().string() + "." +
										 std::to_string( static_cast<long long>( ::getpid() ) ) + "." +
										 std::to_string( guard_detail::nextTempNonce() );
		const std::filesystem::path stageDir =
			stagingParent.empty() ? std::filesystem::path( stageDirName ) : ( stagingParent / stageDirName );
		if ( !std::filesystem::create_directory( stageDir, ec ) || ec ) {
			return buildGuardErr<PackageReceipt>( BuildGuardStatus::IoError, stageDir.string(),
												  "failed to create staging directory: " + ec.message() );
		}

		struct StageCleanup {
			std::filesystem::path dir;
			bool active = true;
			~StageCleanup() noexcept {
				if ( active && !dir.empty() ) {
					std::error_code rmEc;
					std::filesystem::remove_all( dir, rmEc );
				}
			}
		} stageCleanup{ stageDir, true };

		// Copy, fsync, and verify every artifact into the staging directory.
		std::vector<PackageInventoryEntry> entries;
		entries.reserve( normalized.size() );
		uint64_t totalBytes = 0u;
		for ( const auto& [relPath, art] : normalized ) {
			const std::filesystem::path dstPath = stageDir / std::filesystem::path( relPath );
			auto staged = copyAndStageArtifact( art.sourcePath, dstPath, relPath, art.executable,
												cfg_.packagerRejectSymlinks, cfg_.packagerRequireNonEmptyFiles,
												cfg_.packagerFullFsync, cfg_.packagerVerifyStagedDigests );
			if ( !staged ) {
				return buildGuardErr<PackageReceipt>( std::move( staged ).error() );
			}
			totalBytes += staged.value().sizeBytes;
			entries.push_back( std::move( staged ).value() );
		}

		// Sort metadata deterministically and reject duplicate keys.
		std::vector<std::pair<std::string, std::string>> sortedMeta = spec.metadata;
		std::sort( sortedMeta.begin(), sortedMeta.end(),
				   []( const auto& a, const auto& b ) { return a.first < b.first; } );
		for ( size_t i = 1u; i < sortedMeta.size(); ++i ) {
			if ( sortedMeta[i].first == sortedMeta[i - 1u].first ) {
				return buildGuardErr<PackageReceipt>( BuildGuardStatus::InvalidArgument, sortedMeta[i].first,
													  "duplicate metadata key in package publish spec" );
			}
		}

		// Emit deterministic Content.tsv & compute digests.
		const std::string contentTsv = serializeContentTsv( entries );
		const std::filesystem::path stagedInventoryPath = stageDir / cfg_.packagerInventoryFilename;
		if ( auto w = atomicWriteText( stagedInventoryPath, contentTsv, 0644u, cfg_.packagerFullFsync ); !w ) {
			return buildGuardErr<PackageReceipt>( std::move( w ).error() );
		}

		PackageReceipt receipt{};
		receipt.schemaVersion = 1u;
		receipt.packageId = spec.packageId;
		receipt.versionLabel = spec.versionLabel;
		receipt.inventoryFilename = cfg_.packagerInventoryFilename;
		receipt.inventorySha256 = BuildSha256::hashString( contentTsv );
		receipt.treeDigestSha256 = computeInventoryTreeDigest( entries );
		receipt.artifactCount = static_cast<uint32_t>( entries.size() );
		receipt.totalArtifactBytes = totalBytes;
		receipt.entries = entries;
		receipt.metadata = sortedMeta;

		const std::string signingPayload = buildReceiptSigningPayload(
			receipt.schemaVersion, receipt.packageId, receipt.versionLabel, receipt.inventoryFilename,
			receipt.inventorySha256, receipt.treeDigestSha256, receipt.artifactCount,
			receipt.totalArtifactBytes, sortedMeta );
		receipt.signatureSha256 = BuildSha256::hashString( signingPayload );

		const std::string receiptJson = serializeReceiptJson( receipt, sortedMeta );
		receipt.receiptFileSha256 = BuildSha256::hashString( receiptJson );
		const std::filesystem::path stagedReceiptPath = stageDir / cfg_.packagerReleaseReceiptFilename;
		if ( auto w = atomicWriteText( stagedReceiptPath, receiptJson, 0644u, cfg_.packagerFullFsync ); !w ) {
			return buildGuardErr<PackageReceipt>( std::move( w ).error() );
		}

		(void)guard_detail::fsyncDirectoryBestEffort( stageDir, cfg_.packagerFullFsync );

		// Atomic swap into final installDir.
		struct stat existingSt{};
		const bool targetExists = ( ::lstat( spec.installDir.c_str(), &existingSt ) == 0 );
		if ( !targetExists ) {
			if ( ::rename( stageDir.c_str(), spec.installDir.c_str() ) != 0 ) {
				return buildGuardErr<PackageReceipt>(
					BuildGuardStatus::IoError, spec.installDir.string(),
					std::string( "atomic rename(stageDir -> installDir) failed: " ) +
						std::strerror( errno ) );
			}
			stageCleanup.active = false;
			(void)guard_detail::fsyncDirectoryBestEffort( installParent, cfg_.packagerFullFsync );
		} else {
			if ( !S_ISDIR( existingSt.st_mode ) || S_ISLNK( existingSt.st_mode ) ) {
				return buildGuardErr<PackageReceipt>(
					BuildGuardStatus::IoError, spec.installDir.string(),
					"existing installDir is not a regular directory" );
			}
#if defined( __APPLE__ )
			// Single atomic kernel directory swap (zero window where installDir disappears).
			if ( ::renamex_np( stageDir.c_str(), spec.installDir.c_str(), RENAME_SWAP ) != 0 ) {
				return buildGuardErr<PackageReceipt>(
					BuildGuardStatus::IoError, spec.installDir.string(),
					std::string( "atomic renamex_np(RENAME_SWAP) failed: " ) + std::strerror( errno ) );
			}
			(void)guard_detail::fsyncDirectoryBestEffort( installParent, cfg_.packagerFullFsync );
			// Old directory now lives at stageDir; StageCleanup deletes it cleanly on scope exit.
#else
			const std::filesystem::path backupDir =
				installParent / ( ".old." + spec.installDir.filename().string() + "." +
								  std::to_string( guard_detail::nextTempNonce() ) );
			if ( ::rename( spec.installDir.c_str(), backupDir.c_str() ) != 0 ) {
				return buildGuardErr<PackageReceipt>(
					BuildGuardStatus::IoError, spec.installDir.string(),
					std::string( "backup rename failed: " ) + std::strerror( errno ) );
			}
			if ( ::rename( stageDir.c_str(), spec.installDir.c_str() ) != 0 ) {
				const int err = errno;
				(void)::rename( backupDir.c_str(), spec.installDir.c_str() );
				return buildGuardErr<PackageReceipt>(
					BuildGuardStatus::IoError, spec.installDir.string(),
					std::string( "install rename failed: " ) + std::strerror( err ) );
			}
			stageCleanup.active = false;
			(void)guard_detail::fsyncDirectoryBestEffort( installParent, cfg_.packagerFullFsync );
			std::error_code rmEc;
			std::filesystem::remove_all( backupDir, rmEc );
#endif
		}

		receipt.installedDir = spec.installDir;
		receipt.receiptPath = spec.installDir / cfg_.packagerReleaseReceiptFilename;
		receipt.inventoryPath = spec.installDir / cfg_.packagerInventoryFilename;
		return buildGuardOk<PackageReceipt>( std::move( receipt ) );
	}

	// Independent installation verifier: checks Release.json signature, Content.tsv digest,
	// every file's size/mode/SHA-256, and absence of symlinks or unrecorded stray files.
	[[nodiscard]] BuildGuardResult<PackageVerifyReport>
	verifyPackage( const std::filesystem::path& installedDir,
				   const std::optional<BuildDigest256>& expectedReceiptSha256 = std::nullopt ) const {
		PackageVerifyReport report{};
		struct stat dirSt{};
		if ( ::lstat( installedDir.c_str(), &dirSt ) != 0 || !S_ISDIR( dirSt.st_mode ) ||
			 S_ISLNK( dirSt.st_mode ) ) {
			report.failurePath = installedDir.string();
			report.failureDetail = "installed package directory does not exist or is not a real directory";
			return buildGuardOk<PackageVerifyReport>( std::move( report ) );
		}

		const std::filesystem::path receiptPath = installedDir / cfg_.packagerReleaseReceiptFilename;
		BuildDigest256 receiptFileDigest{};
		auto receiptText = readRegularFileText( receiptPath, cfg_.maxGuardRecordBytes,
												cfg_.packagerRejectSymlinks, &receiptFileDigest );
		if ( !receiptText ) {
			report.failurePath = receiptPath.string();
			report.failureDetail = receiptText.error().format();
			return buildGuardOk<PackageVerifyReport>( std::move( report ) );
		}
		report.receiptFileSha256 = receiptFileDigest;
		if ( expectedReceiptSha256.has_value() && !( receiptFileDigest == *expectedReceiptSha256 ) ) {
			report.failurePath = receiptPath.string();
			report.failureDetail = "Release.json SHA-256 does not match expected receipt digest";
			return buildGuardOk<PackageVerifyReport>( std::move( report ) );
		}

		auto parsedJson = engine::core::parseConfigJson( receiptText.value(), receiptPath.string() );
		if ( !parsedJson || !parsedJson.value().isObject() ) {
			report.failurePath = receiptPath.string();
			report.failureDetail =
				parsedJson ? "Release.json root must be a JSON object" : parsedJson.error().format();
			return buildGuardOk<PackageVerifyReport>( std::move( report ) );
		}

		engine::core::ConfigReader r( parsedJson.value().asObject(), receiptPath.string() );
		const uint32_t schemaVersion = r.requireSchemaVersion( 1u );
		const std::string packageId = r.requireString( "package_id", false );
		const std::string versionLabel = r.requireString( "version_label", false );
		const std::string inventoryFilename = r.requireString( "inventory_filename", false );
		const std::string invHex = r.requireString( "inventory_sha256", false );
		const std::string treeHex = r.requireString( "tree_digest_sha256", false );
		const uint32_t expectedArtifactCount = r.requireUintAtLeast( "artifact_count", 1u );
		const uint64_t expectedTotalBytes =
			static_cast<uint64_t>( r.requireInt64AtLeast( "total_artifact_bytes", 0ll ) );
		std::vector<std::pair<std::string, std::string>> sortedMeta;
		r.requireObject( "metadata", [&]( engine::core::ConfigReader& mr ) {
			const auto* metaMember = parsedJson.value().asObject().find( "metadata" );
			if ( metaMember != nullptr && metaMember->isObject() ) {
				const auto& metaObj = metaMember->asObject();
				for ( size_t i = 0; i < metaObj.size(); ++i ) {
					const auto& m = metaObj.memberAt( i );
					const std::string val = mr.requireString( m.key, true );
					sortedMeta.emplace_back( m.key, val );
				}
			}
		} );
		const std::string sigHex = r.requireString( "signature_sha256", false );
		if ( auto st = r.finishStrict(); !st ) {
			report.failurePath = receiptPath.string();
			report.failureDetail = "Release.json schema error: " + st.error().format();
			return buildGuardOk<PackageVerifyReport>( std::move( report ) );
		}

		const auto invDigest = BuildDigest256::fromHex( invHex );
		const auto treeDigest = BuildDigest256::fromHex( treeHex );
		const auto sigDigest = BuildDigest256::fromHex( sigHex );
		if ( !invDigest.has_value() || !treeDigest.has_value() || !sigDigest.has_value() ) {
			report.failurePath = receiptPath.string();
			report.failureDetail = "Release.json contains malformed SHA-256 hex digest";
			return buildGuardOk<PackageVerifyReport>( std::move( report ) );
		}
		std::sort( sortedMeta.begin(), sortedMeta.end(),
				   []( const auto& a, const auto& b ) { return a.first < b.first; } );

		const std::string expectedSigningPayload = buildReceiptSigningPayload(
			schemaVersion, packageId, versionLabel, inventoryFilename, *invDigest, *treeDigest,
			expectedArtifactCount, expectedTotalBytes, sortedMeta );
		const BuildDigest256 recomputedSig = BuildSha256::hashString( expectedSigningPayload );
		report.signatureSha256 = recomputedSig;
		if ( !( recomputedSig == *sigDigest ) ) {
			report.failurePath = receiptPath.string();
			report.failureDetail = "Release.json signature_sha256 mismatch (tampered receipt)";
			return buildGuardOk<PackageVerifyReport>( std::move( report ) );
		}

		// Read and verify Content.tsv.
		if ( inventoryFilename != cfg_.packagerInventoryFilename ) {
			report.failurePath = receiptPath.string();
			report.failureDetail = "Release.json inventory_filename does not match configured filename";
			return buildGuardOk<PackageVerifyReport>( std::move( report ) );
		}
		const std::filesystem::path inventoryPath = installedDir / inventoryFilename;
		BuildDigest256 actualInvDigest{};
		auto invText = readRegularFileText( inventoryPath, cfg_.maxGuardRecordBytes,
											cfg_.packagerRejectSymlinks, &actualInvDigest );
		if ( !invText ) {
			report.failurePath = inventoryPath.string();
			report.failureDetail = invText.error().format();
			return buildGuardOk<PackageVerifyReport>( std::move( report ) );
		}
		report.inventorySha256 = actualInvDigest;
		if ( !( actualInvDigest == *invDigest ) ) {
			report.failurePath = inventoryPath.string();
			report.failureDetail = "Content.tsv SHA-256 does not match Release.json inventory_sha256";
			return buildGuardOk<PackageVerifyReport>( std::move( report ) );
		}

		// Parse every line of Content.tsv and verify every artifact on disk.
		std::vector<PackageInventoryEntry> parsedEntries;
		std::unordered_set<std::string> expectedFiles;
		expectedFiles.insert( cfg_.packagerReleaseReceiptFilename );
		expectedFiles.insert( inventoryFilename );

		std::istringstream lines( invText.value() );
		std::string line;
		uint64_t totalVerifiedBytes = 0u;
		while ( std::getline( lines, line ) ) {
			if ( line.empty() ) {
				continue;
			}
			const size_t t1 = line.find( '\t' );
			const size_t t2 = ( t1 == std::string::npos ) ? std::string::npos : line.find( '\t', t1 + 1u );
			const size_t t3 = ( t2 == std::string::npos ) ? std::string::npos : line.find( '\t', t2 + 1u );
			if ( t1 == std::string::npos || t2 == std::string::npos || t3 == std::string::npos ) {
				report.failurePath = inventoryPath.string();
				report.failureDetail = "malformed Content.tsv row (expected 4 tab-separated columns)";
				return buildGuardOk<PackageVerifyReport>( std::move( report ) );
			}
			const std::string_view hashStr( line.data(), t1 );
			const std::string_view sizeStr( line.data() + t1 + 1u, t2 - t1 - 1u );
			const std::string_view modeStr( line.data() + t2 + 1u, t3 - t2 - 1u );
			const std::string_view relStr( line.data() + t3 + 1u, line.size() - t3 - 1u );

			const auto rowDigest = BuildDigest256::fromHex( hashStr );
			uint64_t rowSize = 0u;
			const auto [sizePtr, sizeEc] =
				std::from_chars( sizeStr.data(), sizeStr.data() + sizeStr.size(), rowSize );
			auto normRel = guard_detail::normalizePackageRelPath( relStr );
			if ( !rowDigest.has_value() || sizeEc != std::errc{} ||
				 sizePtr != sizeStr.data() + sizeStr.size() || !normRel ||
				 ( modeStr != "0644" && modeStr != "0755" ) ) {
				report.failurePath = inventoryPath.string();
				report.failureDetail = "invalid hash/size/mode/path in Content.tsv";
				return buildGuardOk<PackageVerifyReport>( std::move( report ) );
			}
			const bool expectExec = ( modeStr == "0755" );
			if ( !expectedFiles.insert( normRel.value() ).second ) {
				report.failurePath = normRel.value();
				report.failureDetail = "duplicate artifact entry in Content.tsv";
				return buildGuardOk<PackageVerifyReport>( std::move( report ) );
			}

			const std::filesystem::path artifactPath =
				installedDir / std::filesystem::path( normRel.value() );
			uint64_t actualSize = 0u;
			uint32_t actualMode = 0u;
			auto actualDigest =
				hashRegularFileStream( artifactPath, cfg_.packagerRejectSymlinks, actualSize, actualMode );
			if ( !actualDigest ) {
				report.failurePath = artifactPath.string();
				report.failureDetail = actualDigest.error().format();
				return buildGuardOk<PackageVerifyReport>( std::move( report ) );
			}
			if ( cfg_.packagerRequireNonEmptyFiles && actualSize == 0u ) {
				report.failurePath = artifactPath.string();
				report.failureDetail = "installed artifact is empty";
				return buildGuardOk<PackageVerifyReport>( std::move( report ) );
			}
			if ( actualSize != rowSize ) {
				report.failurePath = artifactPath.string();
				report.failureDetail = "installed artifact size mismatch";
				return buildGuardOk<PackageVerifyReport>( std::move( report ) );
			}
			if ( !( actualDigest.value() == *rowDigest ) ) {
				report.failurePath = artifactPath.string();
				report.failureDetail = "installed artifact SHA-256 mismatch (tampered payload)";
				return buildGuardOk<PackageVerifyReport>( std::move( report ) );
			}
			const bool isExec = ( actualMode & 0111u ) != 0u;
			if ( expectExec && !isExec ) {
				report.failurePath = artifactPath.string();
				report.failureDetail = "expected executable bit on installed binary artifact";
				return buildGuardOk<PackageVerifyReport>( std::move( report ) );
			}

			totalVerifiedBytes += actualSize;
			parsedEntries.push_back(
				PackageInventoryEntry{ normRel.value(), actualSize, expectExec, actualDigest.value() } );
		}

		if ( parsedEntries.size() != static_cast<size_t>( expectedArtifactCount ) ||
			 totalVerifiedBytes != expectedTotalBytes ) {
			report.failurePath = inventoryPath.string();
			report.failureDetail = "Content.tsv artifact count or total byte count disagrees with Release.json";
			return buildGuardOk<PackageVerifyReport>( std::move( report ) );
		}

		std::sort( parsedEntries.begin(), parsedEntries.end(),
				   []( const PackageInventoryEntry& a, const PackageInventoryEntry& b ) {
					   return a.relPath < b.relPath;
				   } );
		const BuildDigest256 recomputedTree = computeInventoryTreeDigest( parsedEntries );
		if ( !( recomputedTree == *treeDigest ) ) {
			report.failurePath = receiptPath.string();
			report.failureDetail = "recomputed tree_digest_sha256 disagrees with Release.json";
			return buildGuardOk<PackageVerifyReport>( std::move( report ) );
		}

		// Ensure no unrecorded stray files or symlinks exist inside installedDir.
		std::error_code ec;
		for ( auto it = std::filesystem::recursive_directory_iterator( installedDir, ec );
			  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
			const auto& dirEntry = *it;
			struct stat entrySt{};
			if ( ::lstat( dirEntry.path().c_str(), &entrySt ) != 0 ) {
				report.failurePath = dirEntry.path().string();
				report.failureDetail = "lstat() failed while auditing installed package";
				return buildGuardOk<PackageVerifyReport>( std::move( report ) );
			}
			if ( cfg_.packagerRejectSymlinks && S_ISLNK( entrySt.st_mode ) ) {
				report.failurePath = dirEntry.path().string();
				report.failureDetail = "unexpected symlink found inside installed package";
				return buildGuardOk<PackageVerifyReport>( std::move( report ) );
			}
			if ( S_ISDIR( entrySt.st_mode ) ) {
				continue;
			}
			const std::string relStr =
				std::filesystem::relative( dirEntry.path(), installedDir, ec ).generic_string();
			if ( ec || expectedFiles.find( relStr ) == expectedFiles.end() ) {
				report.failurePath = dirEntry.path().string();
				report.failureDetail = "unrecorded stray file found inside installed package: " + relStr;
				return buildGuardOk<PackageVerifyReport>( std::move( report ) );
			}
		}
		if ( ec ) {
			report.failurePath = installedDir.string();
			report.failureDetail = "failed iterating installed directory: " + ec.message();
			return buildGuardOk<PackageVerifyReport>( std::move( report ) );
		}

		report.valid = true;
		report.verifiedFiles = static_cast<uint32_t>( parsedEntries.size() );
		report.verifiedBytes = totalVerifiedBytes;
		return buildGuardOk<PackageVerifyReport>( std::move( report ) );
	}
};

// ============================================================================
// ProvenanceGuard (inode/size/mtime/ctime + SHA-256 Content-Digest Freshness,
//                  TOCTOU Verification, Clang -MMD -MP Depfile Parser &
//                  Immutable Signed Build Records)
// ============================================================================

class ProvenanceGuard {
	BuildProvenanceAndPackagerConfig cfg_{};
	std::map<std::string, TrackedProductRecord> products_{};

public:
	explicit ProvenanceGuard( BuildProvenanceAndPackagerConfig cfg = {} ) : cfg_( std::move( cfg ) ) {}

	[[nodiscard]] const BuildProvenanceAndPackagerConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] size_t trackedProductCount() const noexcept { return products_.size(); }

	[[nodiscard]] const TrackedProductRecord* findProduct( std::string_view productKey ) const noexcept {
		const auto it = products_.find( std::string( productKey ) );
		return ( it == products_.end() ) ? nullptr : &it->second;
	}

	// Captures exact inode/size/mtime_ns/ctime_ns stamp via lstat(2), rejecting symlinks.
	[[nodiscard]] static BuildGuardResult<ProvenanceFileStamp>
	captureStamp( const std::filesystem::path& path, bool rejectSymlinks = true, bool rejectEmpty = false ) {
		struct stat st{};
		if ( ::lstat( path.c_str(), &st ) != 0 ) {
			return buildGuardErr<ProvenanceFileStamp>(
				BuildGuardStatus::IoError, path.string(),
				std::string( "lstat() failed: " ) + std::strerror( errno ) );
		}
		if ( rejectSymlinks && S_ISLNK( st.st_mode ) ) {
			return buildGuardErr<ProvenanceFileStamp>( BuildGuardStatus::SymlinkRejected, path.string(),
													   "symlink rejected by provenance guard" );
		}
		if ( !S_ISREG( st.st_mode ) ) {
			return buildGuardErr<ProvenanceFileStamp>( BuildGuardStatus::IoError, path.string(),
													   "path is not a regular file" );
		}
		if ( rejectEmpty && st.st_size == 0 ) {
			return buildGuardErr<ProvenanceFileStamp>( BuildGuardStatus::EmptyFileRejected, path.string(),
													   "empty file rejected by provenance guard" );
		}
		return buildGuardOk<ProvenanceFileStamp>( guard_detail::stampFromStat( st ) );
	}

	// Hashes a regular file with pre/post lstat TOCTOU verification and size budget enforcement.
	[[nodiscard]] static BuildGuardResult<ProvenanceFileRecord>
	hashFileVerified( const std::filesystem::path& path, size_t maxBytes, bool rejectSymlinks = true,
					  bool rejectEmpty = false ) {
		auto preStamp = captureStamp( path, rejectSymlinks, rejectEmpty );
		if ( !preStamp ) {
			return buildGuardErr<ProvenanceFileRecord>( std::move( preStamp ).error() );
		}
		if ( preStamp.value().sizeBytes > static_cast<uint64_t>( maxBytes ) ) {
			return buildGuardErr<ProvenanceFileRecord>(
				BuildGuardStatus::LimitExceeded, path.string(),
				"file size " + std::to_string( preStamp.value().sizeBytes ) + " exceeds budget " +
					std::to_string( maxBytes ) );
		}

		const int flags = O_RDONLY | O_CLOEXEC | ( rejectSymlinks ? O_NOFOLLOW : 0 );
		const int fd = ::open( path.c_str(), flags );
		if ( fd < 0 ) {
			const auto stCode = ( errno == ELOOP ) ? BuildGuardStatus::SymlinkRejected : BuildGuardStatus::IoError;
			return buildGuardErr<ProvenanceFileRecord>(
				stCode, path.string(), std::string( "open() failed: " ) + std::strerror( errno ) );
		}

		struct stat fdSt{};
		if ( ::fstat( fd, &fdSt ) != 0 ) {
			const int err = errno;
			::close( fd );
			return buildGuardErr<ProvenanceFileRecord>(
				BuildGuardStatus::IoError, path.string(),
				std::string( "fstat() failed: " ) + std::strerror( err ) );
		}
		if ( !S_ISREG( fdSt.st_mode ) || static_cast<uint64_t>( fdSt.st_dev ) != preStamp.value().dev ||
			 static_cast<uint64_t>( fdSt.st_ino ) != preStamp.value().inode ) {
			::close( fd );
			return buildGuardErr<ProvenanceFileRecord>(
				BuildGuardStatus::ConcurrentEditDetected, path.string(),
				"file identity changed between lstat() and open()" );
		}

		BuildSha256 hasher;
		std::array<uint8_t, 65536> buf{};
		uint64_t totalRead = 0u;
		for ( ;; ) {
			const ssize_t n = ::read( fd, buf.data(), buf.size() );
			if ( n > 0 ) {
				totalRead += static_cast<uint64_t>( n );
				if ( totalRead > static_cast<uint64_t>( maxBytes ) ) {
					::close( fd );
					return buildGuardErr<ProvenanceFileRecord>(
						BuildGuardStatus::LimitExceeded, path.string(),
						"file grew past maximum byte budget during read" );
				}
				hasher.update( buf.data(), static_cast<size_t>( n ) );
			} else if ( n == 0 ) {
				break;
			} else if ( errno == EINTR ) {
				continue;
			} else {
				const int err = errno;
				::close( fd );
				return buildGuardErr<ProvenanceFileRecord>(
					BuildGuardStatus::IoError, path.string(),
					std::string( "read() failed: " ) + std::strerror( err ) );
			}
		}
		::close( fd );

		auto postStamp = captureStamp( path, rejectSymlinks, rejectEmpty );
		if ( !postStamp ) {
			return buildGuardErr<ProvenanceFileRecord>( std::move( postStamp ).error() );
		}
		if ( !preStamp.value().matchesMetadata( postStamp.value() ) ||
			 totalRead != preStamp.value().sizeBytes ) {
			return buildGuardErr<ProvenanceFileRecord>(
				BuildGuardStatus::ConcurrentEditDetected, path.string(),
				"file modified concurrently during SHA-256 verification" );
		}

		ProvenanceFileRecord rec{};
		rec.path = guard_detail::normalizePathLexically( path ).string();
		rec.stamp = preStamp.value();
		rec.sha256 = hasher.finalize();
		return buildGuardOk<ProvenanceFileRecord>( std::move( rec ) );
	}

	[[nodiscard]] static BuildDigest256 computeTreeDigest( const std::vector<ProvenanceFileRecord>& records ) {
		std::vector<const ProvenanceFileRecord*> sorted;
		sorted.reserve( records.size() );
		for ( const auto& r : records ) {
			sorted.push_back( &r );
		}
		std::sort( sorted.begin(), sorted.end(), []( const ProvenanceFileRecord* a, const ProvenanceFileRecord* b ) {
			return a->path < b->path;
		} );
		BuildSha256 h;
		for ( const ProvenanceFileRecord* r : sorted ) {
			h.update( r->path );
			h.update( "\0", 1u );
			h.update( r->sha256.toHex() );
			h.update( "\t", 1u );
			h.update( std::to_string( r->stamp.sizeBytes ) );
			h.update( "\n", 1u );
		}
		return h.finalize();
	}

	// Parses Clang/GCC `-MMD -MP` Makefile depfiles, handling line continuations,
	// escaped spaces/colons, `$$` unescaping, and `-MP` phony header rules.
	[[nodiscard]] static BuildGuardResult<ParsedDepfile> parseDepfile( std::string_view text ) {
		// Step 1: Join backslash-newline line continuations into logical lines.
		std::vector<std::string> logicalLines;
		std::string current;
		for ( size_t i = 0u; i < text.size(); ++i ) {
			const char ch = text[i];
			if ( ch == '\\' && i + 1u < text.size() ) {
				if ( text[i + 1u] == '\n' ) {
					++i;
					continue;
				}
				if ( text[i + 1u] == '\r' && i + 2u < text.size() && text[i + 2u] == '\n' ) {
					i += 2u;
					continue;
				}
			}
			if ( ch == '\r' ) {
				continue;
			}
			if ( ch == '\n' ) {
				if ( !guard_detail::trimAscii( current ).empty() ) {
					logicalLines.push_back( std::move( current ) );
				}
				current.clear();
			} else {
				current.push_back( ch );
			}
		}
		if ( !guard_detail::trimAscii( current ).empty() ) {
			logicalLines.push_back( std::move( current ) );
		}
		if ( logicalLines.empty() ) {
			return buildGuardErr<ParsedDepfile>( BuildGuardStatus::ParseError, {},
												 "depfile is empty" );
		}

		auto tokenizeDepList = []( std::string_view segment ) -> std::vector<std::string> {
			std::vector<std::string> tokens;
			std::string tok;
			size_t i = 0u;
			while ( i < segment.size() ) {
				const char c = segment[i];
				if ( c == '\\' && i + 1u < segment.size() ) {
					const char next = segment[i + 1u];
					if ( next == ' ' || next == '\t' || next == '#' || next == ':' || next == '\\' ) {
						tok.push_back( next );
						i += 2u;
						continue;
					}
				}
				if ( c == '$' && i + 1u < segment.size() && segment[i + 1u] == '$' ) {
					tok.push_back( '$' );
					i += 2u;
					continue;
				}
				if ( c == ' ' || c == '\t' ) {
					if ( !tok.empty() ) {
						tokens.push_back( std::move( tok ) );
						tok.clear();
					}
					++i;
					continue;
				}
				tok.push_back( c );
				++i;
			}
			if ( !tok.empty() ) {
				tokens.push_back( std::move( tok ) );
			}
			return tokens;
		};

		auto findRuleColon = []( std::string_view line ) -> size_t {
			for ( size_t i = 0u; i < line.size(); ++i ) {
				if ( line[i] == '\\' && i + 1u < line.size() ) {
					++i;
					continue;
				}
				if ( line[i] == ':' ) {
					return i;
				}
			}
			return std::string_view::npos;
		};

		ParsedDepfile parsed{};
		std::unordered_set<std::string> seenDeps;
		bool gotPrimaryRule = false;

		for ( const auto& line : logicalLines ) {
			const size_t colon = findRuleColon( line );
			if ( colon == std::string_view::npos ) {
				return buildGuardErr<ParsedDepfile>( BuildGuardStatus::ParseError, {},
													 "depfile rule missing ':' separator: " + line );
			}
			const auto lhsTokens = tokenizeDepList( std::string_view( line ).substr( 0u, colon ) );
			const auto rhsTokens = tokenizeDepList( std::string_view( line ).substr( colon + 1u ) );
			if ( lhsTokens.empty() ) {
				return buildGuardErr<ParsedDepfile>( BuildGuardStatus::ParseError, {},
													 "depfile rule missing target before ':'" );
			}
			if ( !gotPrimaryRule ) {
				parsed.target = lhsTokens[0];
				gotPrimaryRule = true;
				for ( const auto& dep : rhsTokens ) {
					if ( seenDeps.insert( dep ).second ) {
						parsed.dependencies.push_back( dep );
					}
				}
			} else if ( rhsTokens.empty() ) {
				for ( const auto& phony : lhsTokens ) {
					parsed.phonyTargets.push_back( phony );
				}
			} else {
				for ( const auto& dep : rhsTokens ) {
					if ( seenDeps.insert( dep ).second ) {
						parsed.dependencies.push_back( dep );
					}
				}
			}
		}

		if ( !gotPrimaryRule || parsed.target.empty() ) {
			return buildGuardErr<ParsedDepfile>( BuildGuardStatus::ParseError, {},
												 "depfile did not define a primary target rule" );
		}
		return buildGuardOk<ParsedDepfile>( std::move( parsed ) );
	}

	[[nodiscard]] BuildGuardResult<ParsedDepfile>
	parseDepfileFile( const std::filesystem::path& depfilePath ) const {
		auto stamp = captureStamp( depfilePath, cfg_.packagerRejectSymlinks, true );
		if ( !stamp ) {
			return buildGuardErr<ParsedDepfile>( std::move( stamp ).error() );
		}
		if ( stamp.value().sizeBytes > static_cast<uint64_t>( cfg_.maxDepfileBytes ) ) {
			return buildGuardErr<ParsedDepfile>( BuildGuardStatus::LimitExceeded, depfilePath.string(),
												 "depfile exceeds max_depfile_bytes" );
		}
		std::ifstream in( depfilePath, std::ios::binary );
		if ( !in ) {
			return buildGuardErr<ParsedDepfile>( BuildGuardStatus::IoError, depfilePath.string(),
												 "failed to open depfile" );
		}
		std::ostringstream buf;
		buf << in.rdbuf();
		return parseDepfile( buf.str() );
	}

	// Records a freshly built product and all its verified input stamps + SHA-256 digests.
	[[nodiscard]] BuildGuardResult<TrackedProductRecord>
	recordProduct( const std::string& productKey, const std::string& configKey,
				   const std::filesystem::path& outputPath,
				   const std::vector<std::filesystem::path>& inputPaths ) {
		if ( !cfg_.enabled ) {
			return buildGuardErr<TrackedProductRecord>( BuildGuardStatus::Disabled, productKey,
														"provenance guard is disabled by configuration" );
		}
		if ( productKey.empty() || outputPath.empty() ) {
			return buildGuardErr<TrackedProductRecord>( BuildGuardStatus::InvalidArgument, productKey,
														"productKey and outputPath must be non-empty" );
		}

		auto outRec = hashFileVerified( outputPath, cfg_.maxTotalSnapshotBytes, cfg_.packagerRejectSymlinks,
										false );
		if ( !outRec ) {
			return buildGuardErr<TrackedProductRecord>( std::move( outRec ).error() );
		}

		// Deduplicate and sort normalized input paths.
		std::vector<std::filesystem::path> uniqueInputs;
		uniqueInputs.reserve( inputPaths.size() );
		std::unordered_set<std::string> seen;
		for ( const auto& p : inputPaths ) {
			const auto norm = guard_detail::normalizePathLexically( p );
			if ( seen.insert( norm.string() ).second ) {
				uniqueInputs.push_back( norm );
			}
		}
		std::sort( uniqueInputs.begin(), uniqueInputs.end(),
				   []( const std::filesystem::path& a, const std::filesystem::path& b ) {
					   return a.string() < b.string();
				   } );

		TrackedProductRecord rec{};
		rec.productKey = productKey;
		rec.configKey = configKey;
		rec.output = std::move( outRec ).value();
		rec.inputs.reserve( uniqueInputs.size() );

		uint64_t totalInputBytes = 0u;
		for ( const auto& p : uniqueInputs ) {
			auto inRec =
				hashFileVerified( p, cfg_.maxSingleInputBytes, cfg_.packagerRejectSymlinks, false );
			if ( !inRec ) {
				return buildGuardErr<TrackedProductRecord>( std::move( inRec ).error() );
			}
			totalInputBytes += inRec.value().stamp.sizeBytes;
			if ( totalInputBytes > static_cast<uint64_t>( cfg_.maxTotalSnapshotBytes ) ) {
				return buildGuardErr<TrackedProductRecord>(
					BuildGuardStatus::LimitExceeded, p.string(),
					"cumulative input bytes exceed max_total_snapshot_bytes" );
			}
			rec.inputs.push_back( std::move( inRec ).value() );
		}

		products_[productKey] = rec;
		return buildGuardOk<TrackedProductRecord>( std::move( rec ) );
	}

	// Checks whether a recorded product is still current across config key, output & input
	// inode/size/mtime/ctime metadata AND (by default) SHA-256 content digests.
	[[nodiscard]] ProvenanceCheckResult isCurrent( const std::string& productKey,
												   const std::string& expectedConfigKey,
												   const std::filesystem::path& outputPath,
												   const std::vector<std::filesystem::path>& inputPaths,
												   bool verifyContentHash = true ) const {
		const TrackedProductRecord* rec = findProduct( productKey );
		if ( rec == nullptr ) {
			return ProvenanceCheckResult{ false, ProvenanceFreshnessReason::MissingRecord, productKey,
										  "no recorded provenance entry for product" };
		}
		if ( rec->configKey != expectedConfigKey ) {
			return ProvenanceCheckResult{ false, ProvenanceFreshnessReason::ConfigKeyChanged, productKey,
										  "build configuration key changed" };
		}

		const std::string normOutput = guard_detail::normalizePathLexically( outputPath ).string();
		if ( rec->output.path != normOutput ) {
			return ProvenanceCheckResult{ false, ProvenanceFreshnessReason::TargetMissing, normOutput,
										  "recorded output path differs from target path" };
		}

		// Verify target output metadata + optional content digest.
		auto outStamp = captureStamp( outputPath, cfg_.packagerRejectSymlinks, false );
		if ( !outStamp ) {
			return ProvenanceCheckResult{ false, ProvenanceFreshnessReason::TargetMissing, normOutput,
										  outStamp.error().format() };
		}
		const bool outMetaMatches = rec->output.stamp.matchesMetadata( outStamp.value() );
		if ( !outMetaMatches ) {
			if ( verifyContentHash ) {
				auto outHash =
					hashFileVerified( outputPath, cfg_.maxTotalSnapshotBytes, cfg_.packagerRejectSymlinks, false );
				if ( !outHash || !( outHash.value().sha256 == rec->output.sha256 ) ) {
					return ProvenanceCheckResult{ false, ProvenanceFreshnessReason::TargetContentChanged,
												  normOutput, "target output content SHA-256 changed" };
				}
			}
			return ProvenanceCheckResult{ false, ProvenanceFreshnessReason::TargetMetadataChanged, normOutput,
										  "target output inode/size/mtime/ctime changed" };
		}
		if ( verifyContentHash ) {
			auto outHash =
				hashFileVerified( outputPath, cfg_.maxTotalSnapshotBytes, cfg_.packagerRejectSymlinks, false );
			if ( !outHash ) {
				return ProvenanceCheckResult{ false, ProvenanceFreshnessReason::TargetMissing, normOutput,
											  outHash.error().format() };
			}
			if ( !( outHash.value().sha256 == rec->output.sha256 ) ) {
				return ProvenanceCheckResult{ false, ProvenanceFreshnessReason::TargetContentChanged,
											  normOutput,
											  "target output content SHA-256 changed despite matching metadata" };
			}
		}

		// Verify normalized input set matches exactly.
		std::vector<std::string> normInputs;
		normInputs.reserve( inputPaths.size() );
		std::unordered_set<std::string> seen;
		for ( const auto& p : inputPaths ) {
			std::string s = guard_detail::normalizePathLexically( p ).string();
			if ( seen.insert( s ).second ) {
				normInputs.push_back( std::move( s ) );
			}
		}
		std::sort( normInputs.begin(), normInputs.end() );
		if ( normInputs.size() != rec->inputs.size() ) {
			return ProvenanceCheckResult{ false, ProvenanceFreshnessReason::InputSetChanged, productKey,
										  "input file count changed" };
		}
		for ( size_t i = 0u; i < normInputs.size(); ++i ) {
			if ( normInputs[i] != rec->inputs[i].path ) {
				return ProvenanceCheckResult{ false, ProvenanceFreshnessReason::InputSetChanged, normInputs[i],
											  "input file set changed" };
			}
		}

		// Verify every input's metadata and SHA-256 content digest.
		for ( const auto& expectedIn : rec->inputs ) {
			const std::filesystem::path inPath( expectedIn.path );
			auto inStamp = captureStamp( inPath, cfg_.packagerRejectSymlinks, false );
			if ( !inStamp ) {
				return ProvenanceCheckResult{ false, ProvenanceFreshnessReason::InputMissing, expectedIn.path,
											  inStamp.error().format() };
			}
			const bool metaMatches = expectedIn.stamp.matchesMetadata( inStamp.value() );
			if ( !metaMatches ) {
				if ( verifyContentHash ) {
					auto inHash = hashFileVerified( inPath, cfg_.maxSingleInputBytes,
													cfg_.packagerRejectSymlinks, false );
					if ( !inHash || !( inHash.value().sha256 == expectedIn.sha256 ) ) {
						return ProvenanceCheckResult{ false, ProvenanceFreshnessReason::InputContentChanged,
													  expectedIn.path, "input file content SHA-256 changed" };
					}
				}
				return ProvenanceCheckResult{ false, ProvenanceFreshnessReason::InputMetadataChanged,
											  expectedIn.path, "input file inode/size/mtime/ctime changed" };
			}
			if ( verifyContentHash ) {
				auto inHash =
					hashFileVerified( inPath, cfg_.maxSingleInputBytes, cfg_.packagerRejectSymlinks, false );
				if ( !inHash ) {
					return ProvenanceCheckResult{ false, ProvenanceFreshnessReason::InputMissing,
												  expectedIn.path, inHash.error().format() };
				}
				if ( !( inHash.value().sha256 == expectedIn.sha256 ) ) {
					return ProvenanceCheckResult{
						false, ProvenanceFreshnessReason::InputContentChanged, expectedIn.path,
						"input file content SHA-256 changed despite matching metadata"
					};
				}
			}
		}

		return ProvenanceCheckResult{ true, ProvenanceFreshnessReason::Current, {}, "all stamps & digests match" };
	}

	// Atomically persists tracked product provenance records as strict RFC 8259 JSON.
	[[nodiscard]] BuildGuardResult<engine::fx::Unit>
	saveGuardRecord( const std::filesystem::path& guardRecordPath ) const {
		std::string out;
		out.reserve( 1024u + products_.size() * 512u );
		out.append( "{\n  \"schema_version\": 1,\n  \"products\": [\n" );
		size_t idx = 0u;
		for ( const auto& [key, rec] : products_ ) {
			(void)key;
			if ( idx > 0u ) {
				out.append( ",\n" );
			}
			out.append( "    {\n      \"product_key\": " );
			guard_detail::appendJsonEscaped( out, rec.productKey );
			out.append( ",\n      \"config_key\": " );
			guard_detail::appendJsonEscaped( out, rec.configKey );
			out.append( ",\n      \"output\": " );
			out.append( guard_detail::serializeFileRecordJson( rec.output ) );
			out.append( ",\n      \"inputs\": [" );
			for ( size_t j = 0u; j < rec.inputs.size(); ++j ) {
				if ( j > 0u ) {
					out.push_back( ',' );
				}
				out.append( "\n        " );
				out.append( guard_detail::serializeFileRecordJson( rec.inputs[j] ) );
			}
			if ( !rec.inputs.empty() ) {
				out.append( "\n      " );
			}
			out.append( "]\n    }" );
			++idx;
		}
		out.append( "\n  ]\n}\n" );
		return AtomicPackager::atomicWriteText( guardRecordPath, out, 0644u, cfg_.packagerFullFsync );
	}

	[[nodiscard]] BuildGuardResult<size_t> loadGuardRecord( const std::filesystem::path& guardRecordPath ) {
		auto stamp = captureStamp( guardRecordPath, cfg_.packagerRejectSymlinks, true );
		if ( !stamp ) {
			return buildGuardErr<size_t>( std::move( stamp ).error() );
		}
		if ( stamp.value().sizeBytes > static_cast<uint64_t>( cfg_.maxGuardRecordBytes ) ) {
			return buildGuardErr<size_t>( BuildGuardStatus::LimitExceeded, guardRecordPath.string(),
										  "guard record exceeds max_guard_record_bytes" );
		}
		std::ifstream in( guardRecordPath, std::ios::binary );
		if ( !in ) {
			return buildGuardErr<size_t>( BuildGuardStatus::IoError, guardRecordPath.string(),
										  "failed to open guard record" );
		}
		std::ostringstream buf;
		buf << in.rdbuf();
		auto parsed = engine::core::parseConfigJson( buf.str(), guardRecordPath.string() );
		if ( !parsed || !parsed.value().isObject() ) {
			return buildGuardErr<size_t>(
				BuildGuardStatus::ParseError, guardRecordPath.string(),
				parsed ? "guard record root must be a JSON object" : parsed.error().format() );
		}

		engine::core::ConfigReader r( parsed.value().asObject(), guardRecordPath.string() );
		(void)r.requireSchemaVersion( 1u );
		const auto* arr = r.requireArray( "products", 0u, 65535u );
		if ( auto st = r.finishStrict(); !st ) {
			return buildGuardErr<size_t>( BuildGuardStatus::ParseError, guardRecordPath.string(),
										  st.error().format() );
		}

		std::map<std::string, TrackedProductRecord> loaded;
		for ( size_t i = 0u; i < arr->size(); ++i ) {
			const auto& elem = ( *arr )[i];
			if ( !elem.isObject() ) {
				return buildGuardErr<size_t>( BuildGuardStatus::ParseError, guardRecordPath.string(),
											  "guard record product entry must be a JSON object" );
			}
			const auto& pobj = elem.asObject();
			engine::core::ConfigReader pr( pobj, guardRecordPath.string(),
										   "products[" + std::to_string( i ) + "]" );
			TrackedProductRecord rec{};
			rec.productKey = pr.requireString( "product_key", false );
			rec.configKey = pr.requireString( "config_key", true );
			const auto* outVal = pobj.find( "output" );
			if ( outVal == nullptr || !outVal->isObject() ) {
				return buildGuardErr<size_t>( BuildGuardStatus::ParseError, guardRecordPath.string(),
											  "product entry missing object 'output'" );
			}
			pr.requireObject( "output", [&]( engine::core::ConfigReader& ordr ) {
				// Consumed & strictly validated below via parseFileRecordJson.
				(void)ordr.requireString( "path", false );
				(void)ordr.requireInt64AtLeast( "dev", 0ll );
				(void)ordr.requireInt64AtLeast( "inode", 0ll );
				(void)ordr.requireInt64AtLeast( "size_bytes", 0ll );
				(void)ordr.requireInt64( "mtime_ns", std::numeric_limits<int64_t>::min(),
										 std::numeric_limits<int64_t>::max() );
				(void)ordr.requireInt64( "ctime_ns", std::numeric_limits<int64_t>::min(),
										 std::numeric_limits<int64_t>::max() );
				(void)ordr.requireUint( "mode_bits", 0u, 07777u );
				(void)ordr.requireString( "sha256", false );
			} );
			const auto* inArr = pr.requireArray( "inputs", 0u, 65535u );
			if ( auto pst = pr.finishStrict(); !pst ) {
				return buildGuardErr<size_t>( BuildGuardStatus::ParseError, guardRecordPath.string(),
											  pst.error().format() );
			}
			auto parsedOut = guard_detail::parseFileRecordJson( outVal->asObject(), guardRecordPath.string(),
																"output" );
			if ( !parsedOut ) {
				return buildGuardErr<size_t>( std::move( parsedOut ).error() );
			}
			rec.output = std::move( parsedOut ).value();
			rec.inputs.reserve( inArr->size() );
			for ( size_t j = 0u; j < inArr->size(); ++j ) {
				if ( !( *inArr )[j].isObject() ) {
					return buildGuardErr<size_t>( BuildGuardStatus::ParseError, guardRecordPath.string(),
												  "product input entry must be a JSON object" );
				}
				auto parsedIn = guard_detail::parseFileRecordJson(
					( *inArr )[j].asObject(), guardRecordPath.string(),
					"inputs[" + std::to_string( j ) + "]" );
				if ( !parsedIn ) {
					return buildGuardErr<size_t>( std::move( parsedIn ).error() );
				}
				rec.inputs.push_back( std::move( parsedIn ).value() );
			}
			std::sort( rec.inputs.begin(), rec.inputs.end(),
					   []( const ProvenanceFileRecord& a, const ProvenanceFileRecord& b ) {
						   return a.path < b.path;
					   } );
			loaded[rec.productKey] = std::move( rec );
		}

		products_ = std::move( loaded );
		return buildGuardOk<size_t>( products_.size() );
	}

	// Builds a canonical immutable signed build provenance snapshot (matching Provenance.py).
	[[nodiscard]] BuildGuardResult<SignedBuildSnapshot>
	createSignedBuildSnapshot( const BuildSnapshotSpec& spec ) const {
		if ( spec.producer.empty() || spec.targetName.empty() || spec.outputPath.empty() ) {
			return buildGuardErr<SignedBuildSnapshot>(
				BuildGuardStatus::InvalidArgument, spec.outputPath.string(),
				"producer, targetName, and outputPath must be non-empty" );
		}
		auto outRec = hashFileVerified( spec.outputPath, cfg_.maxTotalSnapshotBytes,
										cfg_.packagerRejectSymlinks, false );
		if ( !outRec ) {
			return buildGuardErr<SignedBuildSnapshot>( std::move( outRec ).error() );
		}

		std::vector<std::filesystem::path> uniqueInputs;
		std::unordered_set<std::string> seen;
		for ( const auto& p : spec.inputPaths ) {
			const auto norm = guard_detail::normalizePathLexically( p );
			if ( seen.insert( norm.string() ).second ) {
				uniqueInputs.push_back( norm );
			}
		}
		std::sort( uniqueInputs.begin(), uniqueInputs.end(),
				   []( const std::filesystem::path& a, const std::filesystem::path& b ) {
					   return a.string() < b.string();
				   } );

		SignedBuildSnapshot snap{};
		snap.schemaVersion = 1u;
		snap.producer = spec.producer;
		snap.targetName = spec.targetName;
		snap.output = std::move( outRec ).value();
		snap.metadata = spec.metadata;
		std::sort( snap.metadata.begin(), snap.metadata.end(),
				   []( const auto& a, const auto& b ) { return a.first < b.first; } );

		uint64_t totalBytes = 0u;
		snap.inputs.reserve( uniqueInputs.size() );
		for ( const auto& p : uniqueInputs ) {
			auto inRec =
				hashFileVerified( p, cfg_.maxSingleInputBytes, cfg_.packagerRejectSymlinks, false );
			if ( !inRec ) {
				return buildGuardErr<SignedBuildSnapshot>( std::move( inRec ).error() );
			}
			totalBytes += inRec.value().stamp.sizeBytes;
			if ( totalBytes > static_cast<uint64_t>( cfg_.maxTotalSnapshotBytes ) ) {
				return buildGuardErr<SignedBuildSnapshot>(
					BuildGuardStatus::LimitExceeded, p.string(),
					"snapshot total input bytes exceed max_total_snapshot_bytes" );
			}
			snap.inputs.push_back( std::move( inRec ).value() );
		}

		snap.inputsTreeDigest = computeTreeDigest( snap.inputs );

		std::string json;
		json.reserve( 1024u + snap.inputs.size() * 256u );
		json.append( "{\n  \"schema_version\": 1,\n  \"producer\": " );
		guard_detail::appendJsonEscaped( json, snap.producer );
		json.append( ",\n  \"target_name\": " );
		guard_detail::appendJsonEscaped( json, snap.targetName );
		json.append( ",\n  \"inputs_tree_sha256\": " );
		guard_detail::appendJsonEscaped( json, snap.inputsTreeDigest.toHex() );
		json.append( ",\n  \"output\": " );
		json.append( guard_detail::serializeFileRecordJson( snap.output ) );
		json.append( ",\n  \"inputs\": [" );
		for ( size_t i = 0u; i < snap.inputs.size(); ++i ) {
			if ( i > 0u ) {
				json.push_back( ',' );
			}
			json.append( "\n    " );
			json.append( guard_detail::serializeFileRecordJson( snap.inputs[i] ) );
		}
		if ( !snap.inputs.empty() ) {
			json.append( "\n  " );
		}
		json.append( "],\n  \"metadata\": {" );
		for ( size_t i = 0u; i < snap.metadata.size(); ++i ) {
			if ( i > 0u ) {
				json.push_back( ',' );
			}
			json.append( "\n    " );
			guard_detail::appendJsonEscaped( json, snap.metadata[i].first );
			json.append( ": " );
			guard_detail::appendJsonEscaped( json, snap.metadata[i].second );
		}
		if ( !snap.metadata.empty() ) {
			json.append( "\n  " );
		}
		json.append( "}\n}\n" );

		snap.recordDigest = BuildSha256::hashString( json );
		snap.canonicalJson = std::move( json );
		return buildGuardOk<SignedBuildSnapshot>( std::move( snap ) );
	}

	// Writes an immutable content-addressed build record under `<buildsDir>/<recordDigest>.json`.
	[[nodiscard]] BuildGuardResult<std::filesystem::path>
	writeImmutableBuildRecord( const std::filesystem::path& buildsDir,
							   const SignedBuildSnapshot& snapshot ) const {
		if ( snapshot.recordDigest.isZero() || snapshot.canonicalJson.empty() ) {
			return buildGuardErr<std::filesystem::path>( BuildGuardStatus::InvalidArgument,
														 buildsDir.string(),
														 "snapshot is empty or unsigned" );
		}
		const std::filesystem::path recordPath = buildsDir / ( snapshot.recordDigest.toHex() + ".json" );
		struct stat st{};
		if ( ::lstat( recordPath.c_str(), &st ) == 0 ) {
			// Immutable record already exists: verify existing content matches byte-for-byte.
			auto existing = hashFileVerified( recordPath, cfg_.maxGuardRecordBytes, true, true );
			if ( !existing ) {
				return buildGuardErr<std::filesystem::path>( std::move( existing ).error() );
			}
			if ( !( existing.value().sha256 == snapshot.recordDigest ) ) {
				return buildGuardErr<std::filesystem::path>(
					BuildGuardStatus::DigestMismatch, recordPath.string(),
					"existing immutable build record hash disagrees with content" );
			}
			return buildGuardOk<std::filesystem::path>( recordPath );
		}
		if ( auto w = AtomicPackager::atomicWriteText( recordPath, snapshot.canonicalJson, 0444u,
													   cfg_.packagerFullFsync );
			 !w ) {
			return buildGuardErr<std::filesystem::path>( std::move( w ).error() );
		}
		return buildGuardOk<std::filesystem::path>( recordPath );
	}
};

// ============================================================================
// BindingBuilder (Incremental Per-TU .d Dep Tracking, Failure-Isolated
//                 Binding Compilation, ld -r Symbol Localization &
//                 Link-Level Bisection with Atomic Binary Install)
// ============================================================================

class BindingBuilder {
	BuildProvenanceAndPackagerConfig cfg_{};
	CommandRunnerFn runner_{};

	[[nodiscard]] BuildGuardResult<SubprocessResult> invokeCommand( const SubprocessSpec& spec ) const {
		if ( runner_ ) {
			return runner_( spec );
		}
		return runSubprocess( spec );
	}

	struct CachedUnitMeta {
		std::string unitName{};
		std::string configKey{};
		std::vector<std::string> dependencies{};
		std::vector<std::string> frameworks{};
		std::vector<std::string> libraries{};
		ProvenanceFileRecord objectRecord{};
		std::vector<ProvenanceFileRecord> inputRecords{};
	};

	static std::filesystem::path unitCachePath( const std::filesystem::path& buildDir,
												const std::string& unitName ) {
		return buildDir / ( unitName + ".unit.json" );
	}

	static BuildGuardResult<CachedUnitMeta> loadUnitCache( const std::filesystem::path& cachePath,
														   size_t maxBytes ) {
		auto stamp = ProvenanceGuard::captureStamp( cachePath, true, true );
		if ( !stamp ) {
			return buildGuardErr<CachedUnitMeta>( std::move( stamp ).error() );
		}
		if ( stamp.value().sizeBytes > static_cast<uint64_t>( maxBytes ) ) {
			return buildGuardErr<CachedUnitMeta>( BuildGuardStatus::LimitExceeded, cachePath.string(),
												  "unit cache exceeds max_guard_record_bytes" );
		}
		std::ifstream in( cachePath, std::ios::binary );
		if ( !in ) {
			return buildGuardErr<CachedUnitMeta>( BuildGuardStatus::IoError, cachePath.string(),
												  "failed to open unit cache" );
		}
		std::ostringstream buf;
		buf << in.rdbuf();
		auto parsed = engine::core::parseConfigJson( buf.str(), cachePath.string() );
		if ( !parsed || !parsed.value().isObject() ) {
			return buildGuardErr<CachedUnitMeta>( BuildGuardStatus::ParseError, cachePath.string(),
												  "invalid unit cache JSON" );
		}
		const auto& obj = parsed.value().asObject();
		engine::core::ConfigReader r( obj, cachePath.string() );
		(void)r.requireSchemaVersion( 1u );
		CachedUnitMeta meta{};
		meta.unitName = r.requireString( "unit_name", false );
		meta.configKey = r.requireString( "config_key", true );
		meta.dependencies = r.requireStringVector( "dependencies", 0u, 65535u, false );
		meta.frameworks = r.requireStringVector( "frameworks", 0u, 1024u, false );
		meta.libraries = r.requireStringVector( "libraries", 0u, 1024u, false );
		const auto* objVal = obj.find( "object" );
		if ( objVal == nullptr || !objVal->isObject() ) {
			return buildGuardErr<CachedUnitMeta>( BuildGuardStatus::ParseError, cachePath.string(),
												  "unit cache missing 'object' record" );
		}
		r.requireObject( "object", [&]( engine::core::ConfigReader& ordr ) {
			(void)ordr.requireString( "path", false );
			(void)ordr.requireInt64AtLeast( "dev", 0ll );
			(void)ordr.requireInt64AtLeast( "inode", 0ll );
			(void)ordr.requireInt64AtLeast( "size_bytes", 0ll );
			(void)ordr.requireInt64( "mtime_ns", std::numeric_limits<int64_t>::min(),
									 std::numeric_limits<int64_t>::max() );
			(void)ordr.requireInt64( "ctime_ns", std::numeric_limits<int64_t>::min(),
									 std::numeric_limits<int64_t>::max() );
			(void)ordr.requireUint( "mode_bits", 0u, 07777u );
			(void)ordr.requireString( "sha256", false );
		} );
		const auto* inArr = r.requireArray( "inputs", 0u, 65535u );
		if ( auto st = r.finishStrict(); !st ) {
			return buildGuardErr<CachedUnitMeta>( BuildGuardStatus::ParseError, cachePath.string(),
												  st.error().format() );
		}
		auto parsedObj = guard_detail::parseFileRecordJson( objVal->asObject(), cachePath.string(), "object" );
		if ( !parsedObj ) {
			return buildGuardErr<CachedUnitMeta>( std::move( parsedObj ).error() );
		}
		meta.objectRecord = std::move( parsedObj ).value();
		meta.inputRecords.reserve( inArr->size() );
		for ( size_t i = 0u; i < inArr->size(); ++i ) {
			if ( !( *inArr )[i].isObject() ) {
				return buildGuardErr<CachedUnitMeta>( BuildGuardStatus::ParseError, cachePath.string(),
													  "unit cache input record must be an object" );
			}
			auto inRec = guard_detail::parseFileRecordJson( ( *inArr )[i].asObject(), cachePath.string(),
															"inputs[" + std::to_string( i ) + "]" );
			if ( !inRec ) {
				return buildGuardErr<CachedUnitMeta>( std::move( inRec ).error() );
			}
			meta.inputRecords.push_back( std::move( inRec ).value() );
		}
		return buildGuardOk<CachedUnitMeta>( std::move( meta ) );
	}

	BuildGuardResult<engine::fx::Unit> saveUnitCache( const std::filesystem::path& cachePath,
													  const CachedUnitMeta& meta ) const {
		auto appendStrVec = []( std::string& out, const std::vector<std::string>& vals ) {
			out.push_back( '[' );
			for ( size_t i = 0u; i < vals.size(); ++i ) {
				if ( i > 0u ) {
					out.push_back( ',' );
				}
				guard_detail::appendJsonEscaped( out, vals[i] );
			}
			out.push_back( ']' );
		};
		std::string out;
		out.reserve( 1024u );
		out.append( "{\n  \"schema_version\": 1,\n  \"unit_name\": " );
		guard_detail::appendJsonEscaped( out, meta.unitName );
		out.append( ",\n  \"config_key\": " );
		guard_detail::appendJsonEscaped( out, meta.configKey );
		out.append( ",\n  \"dependencies\": " );
		appendStrVec( out, meta.dependencies );
		out.append( ",\n  \"frameworks\": " );
		appendStrVec( out, meta.frameworks );
		out.append( ",\n  \"libraries\": " );
		appendStrVec( out, meta.libraries );
		out.append( ",\n  \"object\": " );
		out.append( guard_detail::serializeFileRecordJson( meta.objectRecord ) );
		out.append( ",\n  \"inputs\": [" );
		for ( size_t i = 0u; i < meta.inputRecords.size(); ++i ) {
			if ( i > 0u ) {
				out.push_back( ',' );
			}
			out.append( "\n    " );
			out.append( guard_detail::serializeFileRecordJson( meta.inputRecords[i] ) );
		}
		if ( !meta.inputRecords.empty() ) {
			out.append( "\n  " );
		}
		out.append( "]\n}\n" );
		return AtomicPackager::atomicWriteText( cachePath, out, 0644u, cfg_.packagerFullFsync );
	}

	[[nodiscard]] std::string effectiveUnitConfigKey( const BindingBuildSpec& spec,
													  const BindingUnitSpec& unit ) const {
		std::string s;
		s.reserve( 256u );
		s.append( linkDiscoveryVersion );
		s.push_back( '|' );
		s.append( spec.configKey );
		s.push_back( '\0' );
		s.append( guard_detail::normalizePathLexically( spec.rootDir / unit.sourcePath ).string() );
		s.push_back( '\0' );
		s.append( guard_detail::normalizePathLexically( spec.rootDir ).string() );
		s.push_back( '|' );
		s.append( cfg_.bindingCompilerPath );
		s.push_back( '|' );
		s.append( cfg_.bindingCxxStd );
		s.push_back( '|' );
		s.append( cfg_.bindingOptFlag );
		s.push_back( '|' );
		s.append( unit.isHostUnit ? "host" : ( cfg_.bindingLocalizeSymbols ? "localized" : "binding" ) );
		for ( const auto& dir : spec.includeDirs ) {
			s.append( "|I:" );
			s.append( dir.string() );
		}
		for ( const auto& f : spec.commonFlags ) {
			s.append( "|C:" );
			s.append( f );
		}
		for ( const auto& f : unit.extraFlags ) {
			s.append( "|U:" );
			s.append( f );
		}
		return BuildSha256::hashString( s ).toHex();
	}

	[[nodiscard]] bool isUnitCacheFresh( const CachedUnitMeta& meta, const std::string& expectedConfigKey,
										 const std::filesystem::path& expectedObjPath ) const {
		if ( meta.configKey != expectedConfigKey ) {
			return false;
		}
		if ( meta.objectRecord.path != guard_detail::normalizePathLexically( expectedObjPath ).string() ) {
			return false;
		}
		auto objHash = ProvenanceGuard::hashFileVerified( expectedObjPath, cfg_.maxTotalSnapshotBytes,
														  cfg_.packagerRejectSymlinks, false );
		if ( !objHash || !meta.objectRecord.stamp.matchesMetadata( objHash.value().stamp ) ||
			 !( objHash.value().sha256 == meta.objectRecord.sha256 ) ) {
			return false;
		}
		for ( const auto& inRec : meta.inputRecords ) {
			auto cur = ProvenanceGuard::hashFileVerified( std::filesystem::path( inRec.path ),
														  cfg_.maxSingleInputBytes,
														  cfg_.packagerRejectSymlinks, false );
			if ( !cur || !inRec.stamp.matchesMetadata( cur.value().stamp ) ||
				 !( cur.value().sha256 == inRec.sha256 ) ) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] std::vector<std::string> buildCompilerBaseArgv() const {
		std::vector<std::string> argv;
		if ( cfg_.bindingCompilerPath.ends_with( "/xcrun" ) || cfg_.bindingCompilerPath == "xcrun" ) {
			argv.push_back( cfg_.bindingCompilerPath );
			argv.push_back( "clang++" );
		} else {
			argv.push_back( cfg_.bindingCompilerPath );
		}
		return argv;
	}

	[[nodiscard]] std::vector<std::string> buildLinkerRelocatableArgv( const std::filesystem::path& rawObj,
																	   const std::filesystem::path& outObj ) const {
		std::vector<std::string> argv;
		if ( cfg_.bindingCompilerPath.ends_with( "/xcrun" ) || cfg_.bindingCompilerPath == "xcrun" ) {
			argv.push_back( cfg_.bindingCompilerPath );
			argv.push_back( "ld" );
		} else {
			argv.push_back( "/usr/bin/ld" );
		}
		argv.push_back( "-r" );
		argv.push_back( "-arch" );
		argv.push_back( "arm64" );
		argv.push_back( rawObj.string() );
		argv.push_back( "-o" );
		argv.push_back( outObj.string() );
		return argv;
	}

public:
	// Directory builds may need to link an extra generated registration unit.
	[[nodiscard]] BuildGuardResult<SubprocessResult>
	runLinkPass( const BindingBuildSpec& spec, const std::vector<std::filesystem::path>& objectPaths,
				 const std::vector<std::string>& frameworks, const std::vector<std::string>& libraries,
				 const std::filesystem::path& outBinaryPath ) const {
		std::vector<std::string> argv = buildCompilerBaseArgv();
		argv.push_back( "-std=" + cfg_.bindingCxxStd );
		argv.push_back( cfg_.bindingOptFlag );
		if ( !cfg_.bindingStackSizeHex.empty() ) {
			argv.push_back( "-Wl,-stack_size," + cfg_.bindingStackSizeHex );
		}
		for ( const auto& obj : objectPaths ) {
			argv.push_back( obj.string() );
		}
		for ( const auto& fw : frameworks ) {
			argv.push_back( "-framework" );
			argv.push_back( fw );
		}
		for ( const auto& lib : libraries ) {
			argv.push_back( "-l" + lib );
		}
		argv.push_back( "-o" );
		argv.push_back( outBinaryPath.string() );

		SubprocessSpec cmd{};
		cmd.argv = std::move( argv );
		cmd.workingDir = spec.rootDir;
		cmd.inheritedLockFd = spec.inheritedLockFd;
		cmd.timeoutMs = cfg_.bindingProcessTimeoutMs;
		return invokeCommand( cmd );
	}

	explicit BindingBuilder( BuildProvenanceAndPackagerConfig cfg = {}, CommandRunnerFn runner = {} )
		: cfg_( std::move( cfg ) ), runner_( std::move( runner ) ) {}

	[[nodiscard]] const BuildProvenanceAndPackagerConfig& config() const noexcept { return cfg_; }

	// Extracts the first actionable compiler/linker error line (mirrors build_bindings.py first_error).
	[[nodiscard]] static std::string extractFirstCompilerError( std::string_view stderrText ) {
		std::string firstNonEmpty;
		std::istringstream iss( ( std::string( stderrText ) ) );
		std::string line;
		while ( std::getline( iss, line ) ) {
			const std::string trimmed = guard_detail::trimAscii( line );
			if ( trimmed.empty() ) {
				continue;
			}
			if ( firstNonEmpty.empty() ) {
				firstNonEmpty = trimmed;
			}
			if ( trimmed.find( ": error:" ) != std::string::npos ||
				 trimmed.find( "fatal error:" ) != std::string::npos ||
				 trimmed.find( "Undefined symbols" ) != std::string::npos ||
				 trimmed.find( "ld: " ) != std::string::npos ) {
				return trimmed;
			}
		}
		return firstNonEmpty;
	}

	// Cached units include inferred link inputs. Changing how those are
	// computed must invalidate the recipe even when the object is current.
	static constexpr std::string_view linkDiscoveryVersion = "umbrella-framework-v2";

	// Clang records paths inside an umbrella, e.g. CoreServices.framework/
	// Frameworks/AE.framework/Headers/AE.h. Only the outer framework is
	// reachable through normal SDK search paths. A nested framework that
	// also has its own top-level header is discovered from that separate path.
	[[nodiscard]] static std::pair<std::vector<std::string>, std::vector<std::string>>
	discoverLinkDepsFromHeaders( const std::vector<std::string>& headerPaths ) {
		std::set<std::string> frameworks;
		std::set<std::string> libraries;
		static const std::unordered_set<std::string_view> kExcludedFrameworks = { "Kernel", "DriverKit" };

		for ( const auto& path : headerPaths ) {
			if ( const size_t fwPos = path.find( ".framework/" ); fwPos != std::string::npos ) {
				const size_t slashBefore = path.rfind( '/', fwPos );
				const size_t nameStart = ( slashBefore == std::string::npos ) ? 0u : ( slashBefore + 1u );
				std::string fwName = path.substr( nameStart, fwPos - nameStart );
				// The SDK also exposes direct vecLib/vImage and CoreAudioTypes header paths,
				// but clients link to their public Accelerate / CoreAudio umbrellas.
				if ( fwName == "vecLib" || fwName == "vImage" )
					fwName = "Accelerate";
				else if ( fwName == "CoreAudioTypes" )
					fwName = "CoreAudio";
				if ( !fwName.empty() && !kExcludedFrameworks.contains( fwName ) )
					frameworks.insert( fwName );
			}

			// Discover standard macOS system libraries from included headers.
			if ( path.ends_with( "/zlib.h" ) || path == "zlib.h" ) {
				libraries.insert( "z" );
			} else if ( path.ends_with( "/compression.h" ) || path == "compression.h" ) {
				libraries.insert( "compression" );
			} else if ( path.ends_with( "/sqlite3.h" ) || path == "sqlite3.h" ) {
				libraries.insert( "sqlite3" );
			} else if ( path.ends_with( "/curl/curl.h" ) || path == "curl/curl.h" ) {
				libraries.insert( "curl" );
			} else if ( path.ends_with( "/bzlib.h" ) || path == "bzlib.h" ) {
				libraries.insert( "bz2" );
			}
		}

		return { std::vector<std::string>( frameworks.begin(), frameworks.end() ),
				 std::vector<std::string>( libraries.begin(), libraries.end() ) };
	}

	// Extracts `.at("...")` bound header keys from a binding TU source (mirrors build_bindings.py).
	[[nodiscard]] static std::vector<std::string> extractBoundHeaders( std::string_view sourceText ) {
		std::vector<std::string> out;
		std::unordered_set<std::string> seen;
		size_t pos = 0u;
		while ( true ) {
			const size_t atPos = sourceText.find( ".at(\"", pos );
			if ( atPos == std::string_view::npos ) {
				break;
			}
			const size_t strStart = atPos + 5u;
			const size_t strEnd = sourceText.find( '"', strStart );
			if ( strEnd == std::string_view::npos ) {
				break;
			}
			std::string key( sourceText.substr( strStart, strEnd - strStart ) );
			if ( !key.empty() && seen.insert( key ).second ) {
				out.push_back( std::move( key ) );
			}
			pos = strEnd + 1u;
		}
		return out;
	}

	// Generates `missing.cpp` JSON payload describing skipped/failed binding units.
	[[nodiscard]] static std::string
	generateMissingDomainsSource( const std::vector<std::string>& knownDomains,
								  const std::vector<std::string>& linkedUnits,
								  const std::vector<BindingUnitResult>& allUnitResults ) {
		std::unordered_set<std::string> linkedSet( linkedUnits.begin(), linkedUnits.end() );
		std::map<std::string, std::string> errorByUnit;
		for ( const auto& u : allUnitResults ) {
			if ( u.status == BindingUnitStatus::CompileFailed || u.status == BindingUnitStatus::LinkFailed ) {
				errorByUnit[u.name] = u.firstError.empty() ? "build failed" : u.firstError;
			}
		}

		std::set<std::string> missingNames;
		for ( const auto& d : knownDomains ) {
			if ( linkedSet.find( d ) == linkedSet.end() ) {
				missingNames.insert( d );
			}
		}
		for ( const auto& [name, err] : errorByUnit ) {
			(void)err;
			if ( linkedSet.find( name ) == linkedSet.end() ) {
				missingNames.insert( name );
			}
		}

		std::string json;
		json.append( "{\"missing\":[" );
		bool first = true;
		for ( const auto& name : missingNames ) {
			if ( !first ) {
				json.push_back( ',' );
			}
			first = false;
			json.append( "{\"name\":" );
			guard_detail::appendJsonEscaped( json, name );
			json.append( ",\"reason\":" );
			const auto it = errorByUnit.find( name );
			guard_detail::appendJsonEscaped( json, ( it != errorByUnit.end() ) ? it->second : "not linked" );
			json.push_back( '}' );
		}
		json.append( "]}" );

		std::string cpp;
		cpp.reserve( json.size() + 256u );
		cpp.append( "// Auto-generated by engine::build::BindingBuilder\n" );
		cpp.append( "#include <string_view>\n" );
		cpp.append( "namespace engine::build::generated {\n" );
		cpp.append( "const char* kMissingBindingsJson = " );
		guard_detail::appendJsonEscaped( cpp, json );
		cpp.append( ";\n" );
		cpp.append( "std::string_view missingBindingsJson() noexcept { return kMissingBindingsJson; }\n" );
		cpp.append( "} // namespace engine::build::generated\n" );
		return cpp;
	}

	// Compiles a single binding/host translation unit with incremental `.d` cache check and
	// optional `ld -r -arch arm64` symbol localization for non-host binding TUs.
	[[nodiscard]] BuildGuardResult<BindingUnitResult>
	compileUnit( const BindingBuildSpec& spec, const BindingUnitSpec& unit ) const {
		if ( !cfg_.enabled ) {
			return buildGuardErr<BindingUnitResult>( BuildGuardStatus::Disabled, unit.name,
													 "binding builder is disabled by configuration" );
		}
		if ( unit.name.empty() || unit.sourcePath.empty() ) {
			return buildGuardErr<BindingUnitResult>( BuildGuardStatus::InvalidArgument, unit.name,
													 "unit name and sourcePath must be non-empty" );
		}

		std::error_code ec;
		std::filesystem::create_directories( spec.buildDir, ec );
		if ( ec ) {
			return buildGuardErr<BindingUnitResult>( BuildGuardStatus::IoError, spec.buildDir.string(),
													 "failed to create buildDir: " + ec.message() );
		}

		const std::filesystem::path objPath = spec.buildDir / ( unit.name + ".o" );
		const std::filesystem::path rawObjPath = spec.buildDir / ( unit.name + ".raw.o" );
		const std::filesystem::path depPath = spec.buildDir / ( unit.name + ".d" );
		const std::filesystem::path cachePath = unitCachePath( spec.buildDir, unit.name );
		const std::string unitConfigKey = effectiveUnitConfigKey( spec, unit );

		// 1. Check incremental cache (inode/size/mtime/ctime + SHA-256 across object & all .d deps).
		if ( auto cached = loadUnitCache( cachePath, cfg_.maxGuardRecordBytes ); cached ) {
			if ( isUnitCacheFresh( cached.value(), unitConfigKey, objPath ) ) {
				BindingUnitResult upToDate{};
				upToDate.name = unit.name;
				upToDate.status = BindingUnitStatus::UpToDate;
				upToDate.objectPath = objPath;
				upToDate.depfilePath = depPath;
				upToDate.dependencies = std::move( cached.value().dependencies );
				// Reuse the validated object. The current linker policy owns the
				// translation from its dependency paths to public frameworks.
				auto [frameworks, libraries] = discoverLinkDepsFromHeaders( upToDate.dependencies );
				upToDate.frameworks = std::move( frameworks );
				upToDate.libraries = std::move( libraries );
				return buildGuardOk<BindingUnitResult>( std::move( upToDate ) );
			}
		}

		// 2. Compile translation unit with -MD -MP and localized symbol visibility.
		const bool localize = cfg_.bindingLocalizeSymbols && !unit.isHostUnit;
		const std::filesystem::path compileOutObj = localize ? rawObjPath : objPath;

		std::vector<std::string> argv = buildCompilerBaseArgv();
		argv.push_back( "-std=" + cfg_.bindingCxxStd );
		argv.push_back( cfg_.bindingOptFlag );
		argv.push_back( "-Wall" );
		argv.push_back( "-Wextra" );
		argv.push_back( "-Werror" );
		if ( !unit.isHostUnit ) {
			argv.push_back( "-fvisibility=hidden" );
			argv.push_back( "-fvisibility-inlines-hidden" );
		}
		if ( unit.sourcePath.extension() == ".mm" ) {
			argv.push_back( "-fobjc-arc" );
		}
		for ( const auto& inc : spec.includeDirs ) {
			argv.push_back( "-I" + inc.string() );
		}
		for ( const auto& flag : spec.commonFlags ) {
			argv.push_back( flag );
		}
		for ( const auto& flag : unit.extraFlags ) {
			argv.push_back( flag );
		}
		argv.push_back( "-MD" );
		argv.push_back( "-MP" );
		argv.push_back( "-MF" );
		argv.push_back( depPath.string() );
		argv.push_back( "-c" );
		argv.push_back( unit.sourcePath.string() );
		argv.push_back( "-o" );
		argv.push_back( compileOutObj.string() );

		SubprocessSpec cmd{};
		cmd.argv = std::move( argv );
		cmd.workingDir = spec.rootDir;
		cmd.inheritedLockFd = spec.inheritedLockFd;
		cmd.timeoutMs = cfg_.bindingProcessTimeoutMs;

		BindingUnitResult res{};
		res.name = unit.name;
		res.objectPath = objPath;
		res.depfilePath = depPath;

		auto compileRun = invokeCommand( cmd );
		if ( !compileRun ) {
			res.status = BindingUnitStatus::CompileFailed;
			res.firstError = compileRun.error().format();
			res.stderrText = res.firstError;
			return buildGuardOk<BindingUnitResult>( std::move( res ) );
		}
		if ( !compileRun.value().succeeded() ) {
			res.status = BindingUnitStatus::CompileFailed;
			res.stderrText = compileRun.value().stderrText;
			res.firstError = extractFirstCompilerError( compileRun.value().stderrText );
			if ( res.firstError.empty() ) {
				res.firstError = "compiler exited with status " + std::to_string( compileRun.value().exitCode );
			}
			(void)::unlink( compileOutObj.c_str() );
			return buildGuardOk<BindingUnitResult>( std::move( res ) );
		}

		// 3. Optional relocatable symbol-localization link (`xcrun ld -r -arch arm64`) for binding TUs.
		if ( localize ) {
			SubprocessSpec ldCmd{};
			ldCmd.argv = buildLinkerRelocatableArgv( rawObjPath, objPath );
			ldCmd.workingDir = spec.rootDir;
			ldCmd.inheritedLockFd = spec.inheritedLockFd;
			ldCmd.timeoutMs = cfg_.bindingProcessTimeoutMs;
			auto ldRun = invokeCommand( ldCmd );
			(void)::unlink( rawObjPath.c_str() );
			if ( !ldRun || !ldRun.value().succeeded() ) {
				res.status = BindingUnitStatus::CompileFailed;
				res.stderrText = ldRun ? ldRun.value().stderrText : ldRun.error().format();
				res.firstError = extractFirstCompilerError( res.stderrText );
				if ( res.firstError.empty() ) {
					res.firstError = "ld -r symbol localization failed";
				}
				(void)::unlink( objPath.c_str() );
				return buildGuardOk<BindingUnitResult>( std::move( res ) );
			}
		}

		// 4. Parse .d depfile & discover frameworks/libraries.
		ProvenanceGuard guard( cfg_ );
		std::vector<std::string> depPaths;
		depPaths.push_back( guard_detail::normalizePathLexically( unit.sourcePath ).string() );
		if ( auto depParsed = guard.parseDepfileFile( depPath ); depParsed ) {
			std::unordered_set<std::string> seen( depPaths.begin(), depPaths.end() );
			for ( const auto& d : depParsed.value().dependencies ) {
				const std::filesystem::path dp =
					std::filesystem::path( d ).is_absolute()
						? std::filesystem::path( d )
						: ( spec.rootDir.empty() ? std::filesystem::path( d ) : ( spec.rootDir / d ) );
				const std::string norm = guard_detail::normalizePathLexically( dp ).string();
				if ( seen.insert( norm ).second ) {
					depPaths.push_back( norm );
				}
			}
		}
		auto [fws, libs] = discoverLinkDepsFromHeaders( depPaths );
		res.dependencies = depPaths;
		res.frameworks = fws;
		res.libraries = libs;

		// 5. Record verified object + all existing dependency stamps/digests in per-TU cache.
		auto objRec = ProvenanceGuard::hashFileVerified( objPath, cfg_.maxTotalSnapshotBytes,
														 cfg_.packagerRejectSymlinks, false );
		if ( !objRec ) {
			res.status = BindingUnitStatus::CompileFailed;
			res.firstError = objRec.error().format();
			res.stderrText = res.firstError;
			return buildGuardOk<BindingUnitResult>( std::move( res ) );
		}

		CachedUnitMeta cacheMeta{};
		cacheMeta.unitName = unit.name;
		cacheMeta.configKey = unitConfigKey;
		cacheMeta.dependencies = depPaths;
		cacheMeta.frameworks = fws;
		cacheMeta.libraries = libs;
		cacheMeta.objectRecord = std::move( objRec ).value();
		for ( const auto& d : depPaths ) {
			struct stat st{};
			if ( ::lstat( d.c_str(), &st ) == 0 && S_ISREG( st.st_mode ) ) {
				if ( auto inRec = ProvenanceGuard::hashFileVerified(
						 std::filesystem::path( d ), cfg_.maxSingleInputBytes, cfg_.packagerRejectSymlinks, false );
					 inRec ) {
					cacheMeta.inputRecords.push_back( std::move( inRec ).value() );
				}
			}
		}
		(void)saveUnitCache( cachePath, cacheMeta );

		res.status = BindingUnitStatus::Compiled;
		return buildGuardOk<BindingUnitResult>( std::move( res ) );
	}

	// Orchestrates incremental failure-isolated binding compilation, link-level fault isolation,
	// optional `missing.cpp` generation, and atomic binary swap preserving any prior good binary.
	[[nodiscard]] BuildGuardResult<BindingBuildReport> buildBindings( const BindingBuildSpec& spec ) const {
		if ( !cfg_.enabled ) {
			return buildGuardErr<BindingBuildReport>( BuildGuardStatus::Disabled,
													  spec.outputBinaryPath.string(),
													  "binding builder is disabled by configuration" );
		}
		if ( spec.buildDir.empty() || spec.outputBinaryPath.empty() || spec.units.empty() ) {
			return buildGuardErr<BindingBuildReport>(
				BuildGuardStatus::InvalidArgument, spec.outputBinaryPath.string(),
				"buildDir, outputBinaryPath, and units must be non-empty" );
		}

		BindingBuildReport report{};
		report.units.reserve( spec.units.size() );

		// 1. Compile or reuse each TU independently (failure-isolated).
		std::vector<size_t> hostIndices;
		std::vector<size_t> bindingIndices;
		for ( size_t i = 0u; i < spec.units.size(); ++i ) {
			auto unitRes = compileUnit( spec, spec.units[i] );
			if ( !unitRes ) {
				return buildGuardErr<BindingBuildReport>( std::move( unitRes ).error() );
			}
			const auto st = unitRes.value().status;
			if ( st == BindingUnitStatus::Compiled ) {
				++report.compiledUnits;
			} else if ( st == BindingUnitStatus::UpToDate ) {
				++report.upToDateUnits;
			} else {
				++report.failedCompileUnits;
			}
			if ( st == BindingUnitStatus::Compiled || st == BindingUnitStatus::UpToDate ) {
				if ( spec.units[i].isHostUnit ) {
					hostIndices.push_back( i );
				} else {
					bindingIndices.push_back( i );
				}
			}
			report.units.push_back( std::move( unitRes ).value() );
		}

		// Helper to collect link flags for a selected subset of unit indices.
		auto collectLinkSet = [&]( const std::vector<size_t>& indices,
								   std::vector<std::filesystem::path>& outObjs,
								   std::vector<std::string>& outFws,
								   std::vector<std::string>& outLibs ) {
			std::set<std::string> fwSet( spec.baseFrameworks.begin(), spec.baseFrameworks.end() );
			std::set<std::string> libSet( spec.baseLibraries.begin(), spec.baseLibraries.end() );
			outObjs.clear();
			outObjs.reserve( indices.size() );
			for ( const size_t idx : indices ) {
				outObjs.push_back( report.units[idx].objectPath );
				fwSet.insert( report.units[idx].frameworks.begin(), report.units[idx].frameworks.end() );
				libSet.insert( report.units[idx].libraries.begin(), report.units[idx].libraries.end() );
			}
			outFws.assign( fwSet.begin(), fwSet.end() );
			outLibs.assign( libSet.begin(), libSet.end() );
		};

		// 2. Determine linkable unit set, isolating any binding TU that breaks link.
		std::vector<size_t> candidateIndices = hostIndices;
		candidateIndices.insert( candidateIndices.end(), bindingIndices.begin(), bindingIndices.end() );

		const std::filesystem::path stagedBin =
			spec.buildDir / ( spec.outputBinaryPath.filename().string() + ".staged." +
							  std::to_string( static_cast<long long>( ::getpid() ) ) + "." +
							  std::to_string( guard_detail::nextTempNonce() ) );
		struct StagedBinCleanup {
			std::filesystem::path path;
			~StagedBinCleanup() noexcept {
				if ( !path.empty() ) {
					(void)::unlink( path.c_str() );
				}
			}
		} stagedCleanup{ stagedBin };

		std::error_code existEc;
		const bool hadPriorBinary = std::filesystem::exists( spec.outputBinaryPath, existEc );

		if ( candidateIndices.empty() ) {
			report.linked = false;
			report.preservedPreviousBinary = hadPriorBinary;
			report.generatedMissingSource =
				generateMissingDomainsSource( spec.knownDomains, {}, report.units );
			return buildGuardOk<BindingBuildReport>( std::move( report ) );
		}

		std::vector<std::filesystem::path> linkObjs;
		std::vector<std::string> linkFws;
		std::vector<std::string> linkLibs;
		collectLinkSet( candidateIndices, linkObjs, linkFws, linkLibs );

		auto linkTry = runLinkPass( spec, linkObjs, linkFws, linkLibs, stagedBin );
		bool linkSucceeded = linkTry && linkTry.value().succeeded();
		if ( !linkSucceeded ) {
			report.linkStderr = linkTry ? linkTry.value().stderrText : linkTry.error().format();
		}

		// Link-level failure isolation: test each non-host binding TU individually with host TUs
		// and drop only the failing binding unit(s), then relink the surviving set.
		std::vector<size_t> survivingIndices = candidateIndices;
		if ( !linkSucceeded && !bindingIndices.empty() ) {
			std::vector<size_t> goodBindings;
			for ( const size_t bIdx : bindingIndices ) {
				std::vector<size_t> probeIndices = hostIndices;
				probeIndices.push_back( bIdx );
				std::vector<std::filesystem::path> pObjs;
				std::vector<std::string> pFws;
				std::vector<std::string> pLibs;
				collectLinkSet( probeIndices, pObjs, pFws, pLibs );
				const std::filesystem::path probeBin =
					spec.buildDir / ( ".probe." + report.units[bIdx].name + "." +
									  std::to_string( guard_detail::nextTempNonce() ) );
				auto probeRes = runLinkPass( spec, pObjs, pFws, pLibs, probeBin );
				(void)::unlink( probeBin.c_str() );
				if ( probeRes && probeRes.value().succeeded() ) {
					goodBindings.push_back( bIdx );
				} else {
					report.units[bIdx].status = BindingUnitStatus::LinkFailed;
					report.units[bIdx].stderrText =
						probeRes ? probeRes.value().stderrText : probeRes.error().format();
					report.units[bIdx].firstError =
						extractFirstCompilerError( report.units[bIdx].stderrText );
					++report.failedLinkUnits;
				}
			}

			survivingIndices = hostIndices;
			survivingIndices.insert( survivingIndices.end(), goodBindings.begin(), goodBindings.end() );
			if ( !survivingIndices.empty() && survivingIndices.size() < candidateIndices.size() ) {
				collectLinkSet( survivingIndices, linkObjs, linkFws, linkLibs );
				linkTry = runLinkPass( spec, linkObjs, linkFws, linkLibs, stagedBin );
				linkSucceeded = linkTry && linkTry.value().succeeded();
				if ( !linkSucceeded ) {
					report.linkStderr = linkTry ? linkTry.value().stderrText : linkTry.error().format();
				}
			}
		}

		const size_t hostCount = size_t( std::count_if( spec.units.begin(), spec.units.end(),
													   [](const auto& u) { return u.isHostUnit; } ) );
		if ( linkSucceeded && !spec.accepts( spec.units.size(), survivingIndices.size(), hostCount, hostIndices.size() ) ) {
			linkSucceeded = false;
			if ( report.linkStderr.empty() )
				report.linkStderr = "One or more requested binding units could not be built";
		}
		// 3. Emit missing.cpp diagnostic table (and write to disk if configured).
		if ( linkSucceeded ) {
			for ( const size_t idx : survivingIndices ) {
				report.linkedUnits.push_back( report.units[idx].name );
			}
		}
		report.resolvedFrameworks = std::move( linkFws );
		report.resolvedLibraries = std::move( linkLibs );
		report.generatedMissingSource =
			generateMissingDomainsSource( spec.knownDomains, report.linkedUnits, report.units );
		if ( !spec.missingDomainsSourcePath.empty() ) {
			if ( auto w = AtomicPackager::atomicWriteText( spec.missingDomainsSourcePath,
														   report.generatedMissingSource, 0644u,
														   cfg_.packagerFullFsync );
				 !w ) {
				return buildGuardErr<BindingBuildReport>( std::move( w ).error() );
			}
		}

		// 4. Atomically swap staged binary into place, or preserve previous working binary on failure.
		if ( linkSucceeded ) {
			if ( auto inst = AtomicPackager::atomicInstallBinary( stagedBin, spec.outputBinaryPath,
																  cfg_.packagerFullFsync );
				 !inst ) {
				return buildGuardErr<BindingBuildReport>( std::move( inst ).error() );
			}
			report.linked = true;
			report.binaryUpdated = true;
		} else {
			report.linked = false;
			report.binaryUpdated = false;
			report.preservedPreviousBinary = hadPriorBinary;
		}
		return buildGuardOk<BindingBuildReport>( std::move( report ) );
	}
};

} // namespace engine::build
