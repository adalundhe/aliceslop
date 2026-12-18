#pragma once

#include "Engine/Testing/OrraTestRunner.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#if defined( __APPLE__ )
#include <crt_externs.h>
#else
extern char** environ;
#endif

namespace engine::testing {

// ============================================================================
// Internal POSIX, JSON-RPC, and Ephemeral Socket Utilities
// ============================================================================

namespace runner_detail {

using SteadyClock = std::chrono::steady_clock;

[[nodiscard]] inline double elapsedMs( SteadyClock::time_point start, SteadyClock::time_point end ) noexcept {
	return std::chrono::duration<double, std::milli>( end - start ).count();
}

[[nodiscard]] inline int remainingPollMs( SteadyClock::time_point deadline, int maxSliceMs = 50 ) noexcept {
	const auto now = SteadyClock::now();
	if ( now >= deadline )
		return 0;
	const auto rem = std::chrono::duration_cast<std::chrono::milliseconds>( deadline - now ).count();
	if ( rem <= 0 )
		return 1;
	return static_cast<int>( std::min<int64_t>( rem, static_cast<int64_t>( maxSliceMs ) ) );
}

inline void closeFd( int& fd ) noexcept {
	if ( fd >= 0 ) {
		::close( fd );
		fd = -1;
	}
}

inline void setCloseOnExec( int fd ) noexcept {
	if ( fd < 0 )
		return;
	const int flags = ::fcntl( fd, F_GETFD, 0 );
	if ( flags >= 0 )
		(void)::fcntl( fd, F_SETFD, flags | FD_CLOEXEC );
}

inline void setNonBlocking( int fd ) noexcept {
	if ( fd < 0 )
		return;
	const int flags = ::fcntl( fd, F_GETFL, 0 );
	if ( flags >= 0 )
		(void)::fcntl( fd, F_SETFL, flags | O_NONBLOCK );
}

inline void disableSigPipe( int fd, bool isSocket ) noexcept {
	if ( fd < 0 )
		return;
	if ( isSocket ) {
#ifdef SO_NOSIGPIPE
		const int one = 1;
		(void)::setsockopt( fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof( one ) );
#endif
	} else {
#ifdef F_SETNOSIGPIPE
		(void)::fcntl( fd, F_SETNOSIGPIPE, 1 );
#endif
	}
}

[[nodiscard]] inline bool createCloexecPipe( int fds[2] ) noexcept {
	if ( ::pipe( fds ) != 0 )
		return false;
	setCloseOnExec( fds[0] );
	setCloseOnExec( fds[1] );
	return true;
}

[[nodiscard]] inline std::optional<int> parseNonStdFd( std::string_view text ) noexcept {
	if ( text.empty() )
		return std::nullopt;
	int fd = -1;
	const auto [ptr, ec] = std::from_chars( text.data(), text.data() + text.size(), fd );
	if ( ec != std::errc{} || ptr != text.data() + text.size() || fd < 3 )
		return std::nullopt;
	return fd;
}

[[nodiscard]] inline char** hostEnviron() noexcept {
#if defined( __APPLE__ )
	char*** envPtr = _NSGetEnviron();
	return envPtr != nullptr ? *envPtr : nullptr;
#else
	return environ;
#endif
}

[[nodiscard]] inline std::vector<std::string>
buildChildEnvironment( bool passJobFd, const std::vector<std::pair<std::string, std::string>>& envOverrides,
					   const std::vector<std::string>& envUnset, std::optional<int>& outInheritedJobFd ) {
	outInheritedJobFd.reset();
	std::vector<std::string> entries;
	if ( char** envp = hostEnviron(); envp != nullptr ) {
		for ( char** it = envp; *it != nullptr; ++it ) {
			const std::string_view entry( *it );
			const size_t eq = entry.find( '=' );
			const std::string_view key = ( eq == std::string_view::npos ) ? entry : entry.substr( 0u, eq );
			const std::string_view val =
				( eq == std::string_view::npos ) ? std::string_view{} : entry.substr( eq + 1u );

			if ( !passJobFd && key == "ORRA_JOB_FD" )
				continue;

			bool drop = false;
			for ( const auto& u : envUnset ) {
				if ( key == u ) {
					drop = true;
					break;
				}
			}
			if ( drop )
				continue;

			if ( passJobFd && key == "ORRA_JOB_FD" )
				outInheritedJobFd = parseNonStdFd( val );

			entries.emplace_back( entry );
		}
	}

	for ( const auto& [key, val] : envOverrides ) {
		if ( !passJobFd && key == "ORRA_JOB_FD" )
			continue;
		const std::string prefix = key + "=";
		bool replaced = false;
		for ( auto& existing : entries ) {
			if ( existing.size() >= prefix.size() &&
				 existing.compare( 0u, prefix.size(), prefix ) == 0 ) {
				existing = prefix + val;
				replaced = true;
				break;
			}
		}
		if ( !replaced )
			entries.push_back( prefix + val );
		if ( passJobFd && key == "ORRA_JOB_FD" )
			outInheritedJobFd = parseNonStdFd( val );
	}
	return entries;
}

[[nodiscard]] inline bool writeAllNonBlocking( int fd, std::string_view data, uint32_t timeoutMs,
											   std::string& errorOut ) {
	if ( fd < 0 ) {
		errorOut = "invalid file descriptor for write";
		return false;
	}
	const auto deadline = SteadyClock::now() + std::chrono::milliseconds( timeoutMs );
	size_t written = 0u;
	while ( written < data.size() ) {
		const ssize_t n = ::write( fd, data.data() + written, data.size() - written );
		if ( n > 0 ) {
			written += static_cast<size_t>( n );
			continue;
		}
		if ( n < 0 && errno == EINTR )
			continue;
		if ( n < 0 && ( errno == EAGAIN || errno == EWOULDBLOCK ) ) {
			const int rem = remainingPollMs( deadline, 50 );
			if ( rem <= 0 ) {
				errorOut = "timed out writing to descriptor";
				return false;
			}
			struct pollfd pfd{};
			pfd.fd = fd;
			pfd.events = POLLOUT;
			const int pr = ::poll( &pfd, 1u, rem );
			if ( pr < 0 && errno == EINTR )
				continue;
			if ( pr < 0 ) {
				errorOut = std::string( "poll(POLLOUT) failed: " ) + std::strerror( errno );
				return false;
			}
			if ( ( pfd.revents & ( POLLERR | POLLHUP | POLLNVAL ) ) != 0 ) {
				errorOut = "peer closed descriptor during write";
				return false;
			}
			continue;
		}
		errorOut = std::string( "write failed: " ) + std::strerror( errno );
		return false;
	}
	return true;
}

inline void drainFdNonBlocking( int fd, std::string& outBuf, size_t maxBytes, bool& truncated,
								size_t& totalBytes, bool& hitEof ) {
	if ( fd < 0 ) {
		hitEof = true;
		return;
	}
	char chunk[8192];
	while ( true ) {
		const ssize_t n = ::read( fd, chunk, sizeof( chunk ) );
		if ( n > 0 ) {
			const size_t count = static_cast<size_t>( n );
			totalBytes += count;
			if ( outBuf.size() < maxBytes ) {
				const size_t take = std::min( count, maxBytes - outBuf.size() );
				outBuf.append( chunk, take );
				if ( take < count )
					truncated = true;
			} else {
				truncated = true;
			}
			continue;
		}
		if ( n == 0 ) {
			hitEof = true;
			return;
		}
		if ( errno == EINTR )
			continue;
		if ( errno == EAGAIN || errno == EWOULDBLOCK )
			return;
		hitEof = true;
		return;
	}
}

[[nodiscard]] inline std::filesystem::path createShortEphemeralSocketDir( std::string_view tag ) {
	static std::atomic<uint64_t> counter{ 1u };
	const uint64_t seq = counter.fetch_add( 1u, std::memory_order_relaxed );
	const std::string leaf =
		"orra_" + std::string( tag ) + "_" + std::to_string( ::getpid() ) + "_" + std::to_string( seq );
	std::filesystem::path base( "/tmp" );
	std::error_code ec;
	if ( !std::filesystem::is_directory( base, ec ) || ec )
		base = std::filesystem::temp_directory_path( ec );
	const std::filesystem::path dir = base / leaf;
	std::filesystem::remove_all( dir, ec );
	std::filesystem::create_directories( dir, ec );
	(void)::chmod( dir.c_str(), S_IRWXU );
	return dir;
}

[[nodiscard]] inline bool asciiCaseInsensitiveStartsWith( std::string_view text,
														  std::string_view prefix ) noexcept {
	if ( text.size() < prefix.size() )
		return false;
	for ( size_t i = 0u; i < prefix.size(); ++i ) {
		const unsigned char a = static_cast<unsigned char>( text[i] );
		const unsigned char b = static_cast<unsigned char>( prefix[i] );
		if ( std::tolower( a ) != std::tolower( b ) )
			return false;
	}
	return true;
}

[[nodiscard]] inline std::string_view trimAscii( std::string_view s ) noexcept {
	while ( !s.empty() && ( s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n' ) )
		s.remove_prefix( 1u );
	while ( !s.empty() && ( s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n' ) )
		s.remove_suffix( 1u );
	return s;
}

[[nodiscard]] inline std::string jsonStringOrEmpty( const engine::core::ConfigObject& obj,
													std::string_view key ) {
	const engine::core::ConfigValue* v = obj.find( key );
	return ( v != nullptr && v->isString() ) ? v->asString() : std::string{};
}

[[nodiscard]] inline bool jsonBoolOrFalse( const engine::core::ConfigObject& obj, std::string_view key ) noexcept {
	const engine::core::ConfigValue* v = obj.find( key );
	return v != nullptr && v->isBool() && v->asBool();
}

[[nodiscard]] inline std::string extractMcpTextContent( const engine::core::ConfigObject& toolResult ) {
	const engine::core::ConfigValue* contentVal = toolResult.find( "content" );
	if ( contentVal == nullptr || !contentVal->isArray() )
		return {};
	std::string out;
	const auto& blocks = contentVal->asArray();
	for ( size_t i = 0u; i < blocks.size(); ++i ) {
		if ( !blocks[i].isObject() )
			continue;
		const auto& block = blocks[i].asObject();
		if ( jsonStringOrEmpty( block, "type" ) == "text" )
			out.append( jsonStringOrEmpty( block, "text" ) );
	}
	return out;
}

[[nodiscard]] inline std::optional<std::string>
injectModernMcpMeta( std::string_view paramsJson, std::string_view protocolVersion,
					 std::string_view clientName, std::string_view clientVersion,
					 std::string_view capabilitiesJson, std::string& errorOut ) {
	const std::string_view trimmed = trimAscii( paramsJson );
	auto parsed = engine::core::parseConfigJson( trimmed.empty() ? "{}" : trimmed, "<mcp-params>" );
	if ( !parsed || !parsed.value().isObject() ) {
		errorOut = "MCP params JSON must be a valid JSON object";
		return std::nullopt;
	}
	auto capsParsed = engine::core::parseConfigJson(
		trimAscii( capabilitiesJson ).empty() ? "{}" : capabilitiesJson, "<mcp-caps>" );
	if ( !capsParsed || !capsParsed.value().isObject() ) {
		errorOut = "MCP capabilities JSON must be a valid JSON object";
		return std::nullopt;
	}

	engine::core::ConfigValue root = std::move( parsed ).value();
	engine::core::ConfigObject& rootObj = root.asObjectMutable();

	engine::core::ConfigObjectPtr metaObj( new engine::core::ConfigObject() );
	if ( const engine::core::ConfigValue* existingMeta = rootObj.find( "_meta" );
		 existingMeta != nullptr && existingMeta->isObject() ) {
		*metaObj = existingMeta->asObject().clone();
	}

	metaObj->setOrInsert( "io.modelcontextprotocol/protocolVersion", 1u, 1u,
						  engine::core::ConfigValue::makeString( std::string( protocolVersion ), 1u, 1u ) );
	engine::core::ConfigObjectPtr infoObj( new engine::core::ConfigObject() );
	infoObj->setOrInsert( "name", 1u, 1u,
						  engine::core::ConfigValue::makeString( std::string( clientName ), 1u, 1u ) );
	infoObj->setOrInsert( "version", 1u, 1u,
						  engine::core::ConfigValue::makeString( std::string( clientVersion ), 1u, 1u ) );
	metaObj->setOrInsert( "io.modelcontextprotocol/clientInfo", 1u, 1u,
						  engine::core::ConfigValue::makeObject( std::move( infoObj ), 1u, 1u ) );
	metaObj->setOrInsert( "io.modelcontextprotocol/clientCapabilities", 1u, 1u, std::move( capsParsed ).value() );

	rootObj.setOrInsert( "_meta", 1u, 1u, engine::core::ConfigValue::makeObject( std::move( metaObj ), 1u, 1u ) );
	return serializeConfigValue( root );
}

[[nodiscard]] inline std::string buildJsonRpcRequestEnvelope( std::string_view idLiteralJson,
															  std::string_view method,
															  std::string_view paramsJson, bool includeParams ) {
	std::string out;
	out.reserve( method.size() + paramsJson.size() + 64u );
	out.append( "{\"jsonrpc\":\"2.0\",\"id\":" );
	out.append( idLiteralJson );
	out.append( ",\"method\":" );
	out.append( quoteJsonString( method ) );
	if ( includeParams ) {
		out.append( ",\"params\":" );
		const std::string_view trimmed = trimAscii( paramsJson );
		out.append( trimmed.empty() ? "{}" : trimmed );
	}
	out.push_back( '}' );
	return out;
}

[[nodiscard]] inline std::string buildJsonRpcNotificationEnvelope( std::string_view method,
																   std::string_view paramsJson,
																   bool includeParams ) {
	std::string out;
	out.reserve( method.size() + paramsJson.size() + 48u );
	out.append( "{\"jsonrpc\":\"2.0\",\"method\":" );
	out.append( quoteJsonString( method ) );
	if ( includeParams ) {
		out.append( ",\"params\":" );
		const std::string_view trimmed = trimAscii( paramsJson );
		out.append( trimmed.empty() ? "{}" : trimmed );
	}
	out.push_back( '}' );
	return out;
}

} // namespace runner_detail

// ============================================================================
// Safe Subprocess Runner (`SpawnedProcess` + `SubprocessHarness`)
// ============================================================================

struct SubprocessOptions {
	std::filesystem::path workingDir{};
	std::vector<std::pair<std::string, std::string>> envOverrides{};
	std::vector<std::string> envUnset{};
	bool passJobFd = false;
	uint32_t timeoutMs = 30000u;
	uint32_t gracefulShutdownMs = 1500u;
	size_t maxStdoutBytes = 262144u;
	size_t maxStderrBytes = 262144u;
	std::string stdinData{};
};

struct SubprocessExitInfo {
	bool exited = false;
	int exitCode = -1;
	int terminationSignal = 0;
	bool timedOut = false;
	bool crashed = false;
};

struct SubprocessResult {
	bool spawned = false;
	std::string spawnError{};
	int exitCode = -1;
	int terminationSignal = 0;
	bool timedOut = false;
	bool crashed = false;
	double durationMs = 0.0;
	std::string stdoutData{};
	std::string stderrData{};
	bool stdoutTruncated = false;
	bool stderrTruncated = false;
	size_t totalStdoutBytes = 0u;
	size_t totalStderrBytes = 0u;
};

class SpawnedProcess {
	pid_t pid_ = -1;
	int stdinFd_ = -1;
	int stdoutFd_ = -1;
	int stderrFd_ = -1;
	SubprocessExitInfo exitInfo_{};

	void decodeWaitStatus( int status, bool causedByTimeout ) noexcept {
		exitInfo_.exited = true;
		exitInfo_.timedOut = causedByTimeout;
		if ( WIFEXITED( status ) ) {
			exitInfo_.exitCode = WEXITSTATUS( status );
			exitInfo_.terminationSignal = 0;
			exitInfo_.crashed = false;
		} else if ( WIFSIGNALED( status ) ) {
			exitInfo_.terminationSignal = WTERMSIG( status );
			exitInfo_.exitCode = 128 + exitInfo_.terminationSignal;
			exitInfo_.crashed = !causedByTimeout;
		} else {
			exitInfo_.exitCode = -1;
			exitInfo_.terminationSignal = 0;
			exitInfo_.crashed = !causedByTimeout;
		}
	}

	void signalProcessTree( int sig ) const noexcept {
		if ( pid_ <= 0 )
			return;
		(void)::kill( -pid_, sig );
		(void)::kill( pid_, sig );
	}

public:
	SpawnedProcess() = default;
	SpawnedProcess( const SpawnedProcess& ) = delete;
	SpawnedProcess& operator=( const SpawnedProcess& ) = delete;

	SpawnedProcess( SpawnedProcess&& other ) noexcept
		: pid_( std::exchange( other.pid_, -1 ) ),
		  stdinFd_( std::exchange( other.stdinFd_, -1 ) ),
		  stdoutFd_( std::exchange( other.stdoutFd_, -1 ) ),
		  stderrFd_( std::exchange( other.stderrFd_, -1 ) ),
		  exitInfo_( other.exitInfo_ ) {
		other.exitInfo_ = SubprocessExitInfo{};
	}

	SpawnedProcess& operator=( SpawnedProcess&& other ) noexcept {
		if ( this != &other ) {
			cleanupOnDestroy();
			pid_ = std::exchange( other.pid_, -1 );
			stdinFd_ = std::exchange( other.stdinFd_, -1 );
			stdoutFd_ = std::exchange( other.stdoutFd_, -1 );
			stderrFd_ = std::exchange( other.stderrFd_, -1 );
			exitInfo_ = other.exitInfo_;
			other.exitInfo_ = SubprocessExitInfo{};
		}
		return *this;
	}

	~SpawnedProcess() noexcept { cleanupOnDestroy(); }

	void cleanupOnDestroy() noexcept {
		runner_detail::closeFd( stdinFd_ );
		runner_detail::closeFd( stdoutFd_ );
		runner_detail::closeFd( stderrFd_ );
		if ( pid_ > 0 && !exitInfo_.exited )
			(void)terminateAndReap( 250u, false );
	}

	[[nodiscard]] bool valid() const noexcept { return pid_ > 0; }
	[[nodiscard]] pid_t pid() const noexcept { return pid_; }
	[[nodiscard]] int stdinFd() const noexcept { return stdinFd_; }
	[[nodiscard]] int stdoutFd() const noexcept { return stdoutFd_; }
	[[nodiscard]] int stderrFd() const noexcept { return stderrFd_; }
	[[nodiscard]] const SubprocessExitInfo& exitInfo() const noexcept { return exitInfo_; }

	void closeStdin() noexcept { runner_detail::closeFd( stdinFd_ ); }
	void closeStdout() noexcept { runner_detail::closeFd( stdoutFd_ ); }
	void closeStderr() noexcept { runner_detail::closeFd( stderrFd_ ); }

	[[nodiscard]] bool pollExited() noexcept {
		if ( pid_ <= 0 || exitInfo_.exited )
			return exitInfo_.exited;
		int status = 0;
		pid_t rc = 0;
		do {
			rc = ::waitpid( pid_, &status, WNOHANG );
		} while ( rc < 0 && errno == EINTR );
		if ( rc == pid_ ) {
			decodeWaitStatus( status, false );
			return true;
		}
		return false;
	}

	SubprocessExitInfo waitForExit( uint32_t timeoutMs, uint32_t gracefulShutdownMs ) noexcept {
		if ( pid_ <= 0 || exitInfo_.exited )
			return exitInfo_;
		const auto deadline = runner_detail::SteadyClock::now() + std::chrono::milliseconds( timeoutMs );
		while ( true ) {
			if ( pollExited() )
				return exitInfo_;
			const auto now = runner_detail::SteadyClock::now();
			if ( now >= deadline )
				return terminateAndReap( gracefulShutdownMs, true );
			const auto remMs = std::chrono::duration_cast<std::chrono::milliseconds>( deadline - now ).count();
			std::this_thread::sleep_for( std::chrono::milliseconds( std::min<int64_t>( remMs, 10 ) ) );
		}
	}

	SubprocessExitInfo terminateAndReap( uint32_t gracefulShutdownMs, bool markTimedOut = false ) noexcept {
		if ( pid_ <= 0 )
			return exitInfo_;
		if ( exitInfo_.exited ) {
			if ( markTimedOut )
				exitInfo_.timedOut = true;
			return exitInfo_;
		}

		signalProcessTree( SIGTERM );
		const auto graceDeadline =
			runner_detail::SteadyClock::now() + std::chrono::milliseconds( gracefulShutdownMs );
		int status = 0;
		while ( true ) {
			pid_t rc = 0;
			do {
				rc = ::waitpid( pid_, &status, WNOHANG );
			} while ( rc < 0 && errno == EINTR );
			if ( rc == pid_ ) {
				decodeWaitStatus( status, markTimedOut );
				return exitInfo_;
			}
			if ( rc < 0 && errno == ECHILD ) {
				exitInfo_.exited = true;
				exitInfo_.timedOut = markTimedOut;
				return exitInfo_;
			}
			if ( runner_detail::SteadyClock::now() >= graceDeadline )
				break;
			std::this_thread::sleep_for( std::chrono::milliseconds( 5 ) );
		}

		signalProcessTree( SIGKILL );
		pid_t rc = 0;
		do {
			rc = ::waitpid( pid_, &status, 0 );
		} while ( rc < 0 && errno == EINTR );
		if ( rc == pid_ ) {
			decodeWaitStatus( status, markTimedOut );
		} else {
			exitInfo_.exited = true;
			exitInfo_.timedOut = markTimedOut;
		}
		return exitInfo_;
	}

	[[nodiscard]] static SpawnedProcess spawn( const std::vector<std::string>& argv,
											   const SubprocessOptions& opts, bool pipeStdin, bool pipeStdout,
											   bool pipeStderr, std::string* errorOut = nullptr ) {
		SpawnedProcess proc{};
		if ( argv.empty() || argv[0].empty() ) {
			if ( errorOut != nullptr )
				*errorOut = "cannot spawn subprocess with empty argv";
			return proc;
		}

		int inPipe[2] = { -1, -1 };
		int outPipe[2] = { -1, -1 };
		int errPipe[2] = { -1, -1 };
		int devNullFd = -1;

		auto failClose = [&]( const std::string& msg ) -> SpawnedProcess {
			runner_detail::closeFd( inPipe[0] );
			runner_detail::closeFd( inPipe[1] );
			runner_detail::closeFd( outPipe[0] );
			runner_detail::closeFd( outPipe[1] );
			runner_detail::closeFd( errPipe[0] );
			runner_detail::closeFd( errPipe[1] );
			runner_detail::closeFd( devNullFd );
			if ( errorOut != nullptr )
				*errorOut = msg;
			return SpawnedProcess{};
		};

		if ( pipeStdin && !runner_detail::createCloexecPipe( inPipe ) )
			return failClose( std::string( "pipe(stdin) failed: " ) + std::strerror( errno ) );
		if ( pipeStdout && !runner_detail::createCloexecPipe( outPipe ) )
			return failClose( std::string( "pipe(stdout) failed: " ) + std::strerror( errno ) );
		if ( pipeStderr && !runner_detail::createCloexecPipe( errPipe ) )
			return failClose( std::string( "pipe(stderr) failed: " ) + std::strerror( errno ) );

		if ( !pipeStdin || !pipeStdout || !pipeStderr ) {
			devNullFd = ::open( "/dev/null", O_RDWR );
			if ( devNullFd < 0 )
				return failClose( std::string( "open(/dev/null) failed: " ) + std::strerror( errno ) );
			runner_detail::setCloseOnExec( devNullFd );
		}

		posix_spawn_file_actions_t actions{};
		if ( const int rc = ::posix_spawn_file_actions_init( &actions ); rc != 0 )
			return failClose( std::string( "posix_spawn_file_actions_init failed: " ) + std::strerror( rc ) );

		posix_spawnattr_t attr{};
		if ( const int rc = ::posix_spawnattr_init( &attr ); rc != 0 ) {
			(void)::posix_spawn_file_actions_destroy( &actions );
			return failClose( std::string( "posix_spawnattr_init failed: " ) + std::strerror( rc ) );
		}

		short spawnFlags = static_cast<short>( POSIX_SPAWN_SETPGROUP );
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
		spawnFlags = static_cast<short>( spawnFlags | static_cast<short>( POSIX_SPAWN_CLOEXEC_DEFAULT ) );
#endif
		(void)::posix_spawnattr_setflags( &attr, spawnFlags );
		(void)::posix_spawnattr_setpgroup( &attr, 0 );

		(void)::posix_spawn_file_actions_adddup2( &actions, pipeStdin ? inPipe[0] : devNullFd, STDIN_FILENO );
		(void)::posix_spawn_file_actions_adddup2( &actions, pipeStdout ? outPipe[1] : devNullFd, STDOUT_FILENO );
		(void)::posix_spawn_file_actions_adddup2( &actions, pipeStderr ? errPipe[1] : devNullFd, STDERR_FILENO );

		if ( !opts.workingDir.empty() ) {
#if defined( __APPLE__ )
			const std::string dirStr = opts.workingDir.string();
#if defined( __MAC_OS_X_VERSION_MAX_ALLOWED ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
			if ( const int rc = ::posix_spawn_file_actions_addchdir( &actions, dirStr.c_str() ); rc != 0 ) {
#else
			if ( const int rc = ::posix_spawn_file_actions_addchdir_np( &actions, dirStr.c_str() ); rc != 0 ) {
#endif
				(void)::posix_spawnattr_destroy( &attr );
				(void)::posix_spawn_file_actions_destroy( &actions );
				return failClose( std::string( "posix_spawn_file_actions_addchdir failed: " ) +
								  std::strerror( rc ) );
			}
#endif
		}

		std::optional<int> inheritedJobFd{};
		std::vector<std::string> envStrings =
			runner_detail::buildChildEnvironment( opts.passJobFd, opts.envOverrides, opts.envUnset, inheritedJobFd );

#if defined( __APPLE__ ) && defined( POSIX_SPAWN_CLOEXEC_DEFAULT )
		if ( opts.passJobFd && inheritedJobFd.has_value() && ::fcntl( *inheritedJobFd, F_GETFD ) != -1 )
			(void)::posix_spawn_file_actions_addinherit_np( &actions, *inheritedJobFd );
#endif

		std::vector<char*> argvPtrs;
		argvPtrs.reserve( argv.size() + 1u );
		for ( const auto& arg : argv )
			argvPtrs.push_back( const_cast<char*>( arg.c_str() ) );
		argvPtrs.push_back( nullptr );

		std::vector<char*> envPtrs;
		envPtrs.reserve( envStrings.size() + 1u );
		for ( auto& entry : envStrings )
			envPtrs.push_back( entry.data() );
		envPtrs.push_back( nullptr );

		pid_t childPid = -1;
		const int spawnRc =
			::posix_spawnp( &childPid, argv[0].c_str(), &actions, &attr, argvPtrs.data(), envPtrs.data() );

		(void)::posix_spawnattr_destroy( &attr );
		(void)::posix_spawn_file_actions_destroy( &actions );
		runner_detail::closeFd( inPipe[0] );
		runner_detail::closeFd( outPipe[1] );
		runner_detail::closeFd( errPipe[1] );
		runner_detail::closeFd( devNullFd );

		if ( spawnRc != 0 ) {
			runner_detail::closeFd( inPipe[1] );
			runner_detail::closeFd( outPipe[0] );
			runner_detail::closeFd( errPipe[0] );
			if ( errorOut != nullptr )
				*errorOut = "posix_spawnp('" + argv[0] + "') failed: " + std::strerror( spawnRc );
			return SpawnedProcess{};
		}

		proc.pid_ = childPid;
		proc.stdinFd_ = inPipe[1];
		proc.stdoutFd_ = outPipe[0];
		proc.stderrFd_ = errPipe[0];
		runner_detail::setNonBlocking( proc.stdinFd_ );
		runner_detail::setNonBlocking( proc.stdoutFd_ );
		runner_detail::setNonBlocking( proc.stderrFd_ );
		runner_detail::disableSigPipe( proc.stdinFd_, false );
		return proc;
	}
};

class SubprocessHarness {
public:
	[[nodiscard]] static SubprocessResult run( const std::vector<std::string>& argv,
											   const SubprocessOptions& opts = {} ) {
		SubprocessResult result{};
		const auto startTime = runner_detail::SteadyClock::now();

		std::string spawnErr;
		SpawnedProcess proc = SpawnedProcess::spawn( argv, opts, true, true, true, &spawnErr );
		if ( !proc.valid() ) {
			result.spawned = false;
			result.spawnError = std::move( spawnErr );
			result.durationMs = runner_detail::elapsedMs( startTime, runner_detail::SteadyClock::now() );
			return result;
		}
		result.spawned = true;

		size_t stdinOffset = 0u;
		if ( opts.stdinData.empty() )
			proc.closeStdin();

		const auto deadline = startTime + std::chrono::milliseconds( opts.timeoutMs );
		bool stdoutEof = false;
		bool stderrEof = false;
		bool hitTimeout = false;

		while ( !stdoutEof || !stderrEof || proc.stdinFd() >= 0 ) {
			const int remMs = runner_detail::remainingPollMs( deadline, 50 );
			if ( remMs <= 0 ) {
				hitTimeout = true;
				break;
			}

			struct pollfd pfds[3]{};
			nfds_t count = 0u;
			int idxIn = -1;
			int idxOut = -1;
			int idxErr = -1;

			if ( proc.stdinFd() >= 0 ) {
				idxIn = static_cast<int>( count );
				pfds[count].fd = proc.stdinFd();
				pfds[count].events = POLLOUT;
				++count;
			}
			if ( !stdoutEof && proc.stdoutFd() >= 0 ) {
				idxOut = static_cast<int>( count );
				pfds[count].fd = proc.stdoutFd();
				pfds[count].events = POLLIN;
				++count;
			}
			if ( !stderrEof && proc.stderrFd() >= 0 ) {
				idxErr = static_cast<int>( count );
				pfds[count].fd = proc.stderrFd();
				pfds[count].events = POLLIN;
				++count;
			}

			if ( count == 0u )
				break;

			const int pr = ::poll( pfds, count, remMs );
			if ( pr < 0 && errno == EINTR )
				continue;
			if ( pr < 0 )
				break;

			if ( idxIn >= 0 && ( pfds[idxIn].revents & ( POLLOUT | POLLERR | POLLHUP ) ) != 0 ) {
				if ( ( pfds[idxIn].revents & ( POLLERR | POLLHUP ) ) != 0 ) {
					proc.closeStdin();
				} else {
					const ssize_t n = ::write( proc.stdinFd(), opts.stdinData.data() + stdinOffset,
											   opts.stdinData.size() - stdinOffset );
					if ( n > 0 ) {
						stdinOffset += static_cast<size_t>( n );
						if ( stdinOffset >= opts.stdinData.size() )
							proc.closeStdin();
					} else if ( n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR ) {
						proc.closeStdin();
					}
				}
			}

			if ( idxOut >= 0 && ( pfds[idxOut].revents & ( POLLIN | POLLHUP | POLLERR ) ) != 0 ) {
				runner_detail::drainFdNonBlocking( proc.stdoutFd(), result.stdoutData, opts.maxStdoutBytes,
												   result.stdoutTruncated, result.totalStdoutBytes, stdoutEof );
				if ( stdoutEof )
					proc.closeStdout();
			}

			if ( idxErr >= 0 && ( pfds[idxErr].revents & ( POLLIN | POLLHUP | POLLERR ) ) != 0 ) {
				runner_detail::drainFdNonBlocking( proc.stderrFd(), result.stderrData, opts.maxStderrBytes,
												   result.stderrTruncated, result.totalStderrBytes, stderrEof );
				if ( stderrEof )
					proc.closeStderr();
			}
		}

		proc.closeStdin();
		SubprocessExitInfo exitInfo{};
		if ( hitTimeout ) {
			exitInfo = proc.terminateAndReap( opts.gracefulShutdownMs, true );
			if ( !stdoutEof && proc.stdoutFd() >= 0 ) {
				runner_detail::drainFdNonBlocking( proc.stdoutFd(), result.stdoutData, opts.maxStdoutBytes,
												   result.stdoutTruncated, result.totalStdoutBytes, stdoutEof );
			}
			if ( !stderrEof && proc.stderrFd() >= 0 ) {
				runner_detail::drainFdNonBlocking( proc.stderrFd(), result.stderrData, opts.maxStderrBytes,
												   result.stderrTruncated, result.totalStderrBytes, stderrEof );
			}
		} else {
			const auto now = runner_detail::SteadyClock::now();
			const uint32_t remWait =
				now >= deadline
					? 0u
					: static_cast<uint32_t>(
						  std::chrono::duration_cast<std::chrono::milliseconds>( deadline - now ).count() );
			exitInfo = proc.waitForExit( remWait, opts.gracefulShutdownMs );
		}

		proc.closeStdout();
		proc.closeStderr();

		result.exitCode = exitInfo.exitCode;
		result.terminationSignal = exitInfo.terminationSignal;
		result.timedOut = exitInfo.timedOut;
		result.crashed = exitInfo.crashed;
		result.durationMs = runner_detail::elapsedMs( startTime, runner_detail::SteadyClock::now() );
		return result;
	}
};

// ============================================================================
// JSON-RPC 2.0 Parsed Response Envelope
// ============================================================================

struct JsonRpcResponse {
	bool transportOk = false;
	std::string transportError{};
	bool hasResult = false;
	bool hasError = false;
	int64_t errorCode = 0;
	std::string errorMessage{};
	std::string rawJson{};
	engine::core::ConfigValue envelope{};

	JsonRpcResponse() = default;
	JsonRpcResponse( const JsonRpcResponse& ) = delete;
	JsonRpcResponse& operator=( const JsonRpcResponse& ) = delete;
	JsonRpcResponse( JsonRpcResponse&& ) noexcept = default;
	JsonRpcResponse& operator=( JsonRpcResponse&& ) noexcept = default;

	[[nodiscard]] bool ok() const noexcept { return transportOk && hasResult && !hasError; }

	[[nodiscard]] const engine::core::ConfigValue* resultValue() const noexcept {
		if ( !envelope.isObject() )
			return nullptr;
		return envelope.asObject().find( "result" );
	}

	[[nodiscard]] const engine::core::ConfigObject* resultObject() const noexcept {
		const engine::core::ConfigValue* v = resultValue();
		return ( v != nullptr && v->isObject() ) ? &v->asObject() : nullptr;
	}

	[[nodiscard]] const engine::core::ConfigObject* errorObject() const noexcept {
		if ( !envelope.isObject() )
			return nullptr;
		const engine::core::ConfigValue* v = envelope.asObject().find( "error" );
		return ( v != nullptr && v->isObject() ) ? &v->asObject() : nullptr;
	}

	[[nodiscard]] const engine::core::ConfigValue* errorData() const noexcept {
		const engine::core::ConfigObject* err = errorObject();
		return err != nullptr ? err->find( "data" ) : nullptr;
	}
};

namespace runner_detail {

enum class ExpectedIdKind : uint8_t {
	Integer,
	String,
	Null,
};

[[nodiscard]] inline bool matchesExpectedId( const engine::core::ConfigObject& obj, ExpectedIdKind kind,
											 int64_t expectedInt, std::string_view expectedStr ) noexcept {
	const engine::core::ConfigValue* idVal = obj.find( "id" );
	if ( idVal == nullptr )
		return false;
	switch ( kind ) {
		case ExpectedIdKind::Integer:
			return idVal->isInt() && idVal->asInt() == expectedInt;
		case ExpectedIdKind::String:
			return idVal->isString() && idVal->asString() == expectedStr;
		case ExpectedIdKind::Null:
			return idVal->isNull();
	}
	return false;
}

[[nodiscard]] inline JsonRpcResponse buildResponseFromEnvelope( std::string raw,
																engine::core::ConfigValue parsedVal ) {
	JsonRpcResponse resp{};
	resp.rawJson = std::move( raw );
	if ( !parsedVal.isObject() ) {
		resp.transportError = "JSON-RPC response is not a JSON object";
		return resp;
	}
	const auto& obj = parsedVal.asObject();
	const engine::core::ConfigValue* ver = obj.find( "jsonrpc" );
	if ( ver == nullptr || !ver->isString() || ver->asString() != "2.0" ) {
		resp.transportError = "JSON-RPC response missing \"jsonrpc\":\"2.0\"";
		return resp;
	}
	resp.transportOk = true;
	if ( const engine::core::ConfigValue* errVal = obj.find( "error" ); errVal != nullptr ) {
		if ( !errVal->isObject() ) {
			resp.transportOk = false;
			resp.transportError = "JSON-RPC \"error\" field is not an object";
			return resp;
		}
		resp.hasError = true;
		const auto& errObj = errVal->asObject();
		if ( const engine::core::ConfigValue* codeVal = errObj.find( "code" );
			 codeVal != nullptr && codeVal->isInt() ) {
			resp.errorCode = codeVal->asInt();
		}
		if ( const engine::core::ConfigValue* msgVal = errObj.find( "message" );
			 msgVal != nullptr && msgVal->isString() ) {
			resp.errorMessage = msgVal->asString();
		}
	}
	if ( obj.contains( "result" ) )
		resp.hasResult = true;
	if ( !resp.hasResult && !resp.hasError ) {
		resp.transportOk = false;
		resp.transportError = "JSON-RPC response has neither \"result\" nor \"error\"";
		return resp;
	}
	resp.envelope = std::move( parsedVal );
	return resp;
}

} // namespace runner_detail

// ============================================================================
// Black-Box Stdio JSON-RPC 2.0 Client (MCP Newline & Content-Length Framing)
// ============================================================================

class StdioJsonRpcClient {
	SpawnedProcess process_{};
	int writeFd_ = -1;
	int readFd_ = -1;
	int stderrFd_ = -1;
	bool ownsRawFds_ = false;
	JsonRpcFraming framing_ = JsonRpcFraming::NewlineDelimited;
	uint32_t maxFrameBytes_ = 16777216u;
	int64_t nextId_ = 0;
	std::string readBuf_{};
	std::string stderrBuf_{};
	bool stderrTruncated_ = false;
	size_t totalStderrBytes_ = 0u;
	std::vector<std::string> notifications_{};

	std::string modernProtocolVersion_{ "2026-07-28" };
	std::string clientName_{ "orra-test-runner" };
	std::string clientVersion_{ "1.0" };

	void drainStderr() {
		if ( stderrFd_ < 0 )
			return;
		bool eof = false;
		runner_detail::drainFdNonBlocking( stderrFd_, stderrBuf_, 262144u, stderrTruncated_, totalStderrBytes_, eof );
		if ( eof ) {
			if ( process_.valid() )
				process_.closeStderr();
			else if ( ownsRawFds_ )
				runner_detail::closeFd( stderrFd_ );
			stderrFd_ = -1;
		}
	}

	[[nodiscard]] bool tryExtractFrame( std::string& outPayload, std::string& errorOut ) {
		if ( framing_ == JsonRpcFraming::NewlineDelimited ) {
			const size_t nl = readBuf_.find( '\n' );
			if ( nl == std::string::npos )
				return false;
			if ( nl > maxFrameBytes_ ) {
				errorOut = "newline-delimited JSON-RPC frame exceeds maxFrameBytes";
				return false;
			}
			outPayload.assign( readBuf_.data(), nl );
			if ( !outPayload.empty() && outPayload.back() == '\r' )
				outPayload.pop_back();
			readBuf_.erase( 0u, nl + 1u );
			return true;
		}

		// Content-Length framing (LSP / MCP header transport)
		size_t sepPos = readBuf_.find( "\r\n\r\n" );
		size_t sepLen = 4u;
		if ( sepPos == std::string::npos ) {
			sepPos = readBuf_.find( "\n\n" );
			sepLen = 2u;
		}
		if ( sepPos == std::string::npos ) {
			if ( readBuf_.size() > 16384u )
				errorOut = "malformed Content-Length header exceeds 16 KiB without terminator";
			return false;
		}

		const std::string_view headerBlock( readBuf_.data(), sepPos );
		std::optional<size_t> contentLength{};
		size_t pos = 0u;
		while ( pos <= headerBlock.size() ) {
			const size_t lineEnd = headerBlock.find( '\n', pos );
			const std::string_view line = runner_detail::trimAscii(
				lineEnd == std::string_view::npos ? headerBlock.substr( pos )
												  : headerBlock.substr( pos, lineEnd - pos ) );
			if ( runner_detail::asciiCaseInsensitiveStartsWith( line, "content-length:" ) ) {
				const std::string_view numPart = runner_detail::trimAscii( line.substr( 15u ) );
				size_t parsedLen = 0u;
				const auto [ptr, ec] =
					std::from_chars( numPart.data(), numPart.data() + numPart.size(), parsedLen );
				if ( ec != std::errc{} || ptr != numPart.data() + numPart.size() ) {
					errorOut = "invalid Content-Length value in JSON-RPC header";
					return false;
				}
				contentLength = parsedLen;
			}
			if ( lineEnd == std::string_view::npos )
				break;
			pos = lineEnd + 1u;
		}

		if ( !contentLength.has_value() ) {
			errorOut = "missing Content-Length header in JSON-RPC frame";
			return false;
		}
		if ( *contentLength > maxFrameBytes_ ) {
			errorOut = "Content-Length exceeds maxFrameBytes";
			return false;
		}

		const size_t bodyStart = sepPos + sepLen;
		if ( readBuf_.size() < bodyStart + *contentLength )
			return false;

		outPayload.assign( readBuf_.data() + bodyStart, *contentLength );
		readBuf_.erase( 0u, bodyStart + *contentLength );
		return true;
	}

	[[nodiscard]] bool readNextFrame( std::string& outPayload, uint32_t timeoutMs, std::string& errorOut ) {
		const auto deadline = runner_detail::SteadyClock::now() + std::chrono::milliseconds( timeoutMs );
		while ( true ) {
			drainStderr();
			errorOut.clear();
			if ( tryExtractFrame( outPayload, errorOut ) )
				return true;
			if ( !errorOut.empty() )
				return false;
			if ( readFd_ < 0 ) {
				errorOut = "server stdout closed before complete frame";
				return false;
			}

			const int remMs = runner_detail::remainingPollMs( deadline, 50 );
			if ( remMs <= 0 ) {
				errorOut = "timed out waiting for JSON-RPC response frame";
				return false;
			}

			struct pollfd pfds[2]{};
			nfds_t count = 0u;
			pfds[count].fd = readFd_;
			pfds[count].events = POLLIN;
			const int outIdx = static_cast<int>( count++ );
			int errIdx = -1;
			if ( stderrFd_ >= 0 ) {
				pfds[count].fd = stderrFd_;
				pfds[count].events = POLLIN;
				errIdx = static_cast<int>( count++ );
			}

			const int pr = ::poll( pfds, count, remMs );
			if ( pr < 0 && errno == EINTR )
				continue;
			if ( pr < 0 ) {
				errorOut = std::string( "poll failed: " ) + std::strerror( errno );
				return false;
			}
			if ( errIdx >= 0 && ( pfds[errIdx].revents & ( POLLIN | POLLHUP | POLLERR ) ) != 0 )
				drainStderr();

			if ( ( pfds[outIdx].revents & ( POLLIN | POLLHUP | POLLERR ) ) != 0 ) {
				char chunk[16384];
				bool gotBytes = false;
				while ( true ) {
					const ssize_t n = ::read( readFd_, chunk, sizeof( chunk ) );
					if ( n > 0 ) {
						readBuf_.append( chunk, static_cast<size_t>( n ) );
						gotBytes = true;
						if ( readBuf_.size() > static_cast<size_t>( maxFrameBytes_ ) + 65536u ) {
							errorOut = "incoming JSON-RPC stream exceeded maximum frame buffer";
							return false;
						}
						continue;
					}
					if ( n == 0 ) {
						if ( !gotBytes ) {
							errorOut = "server closed stdout stream";
							return false;
						}
						break;
					}
					if ( errno == EINTR )
						continue;
					if ( errno == EAGAIN || errno == EWOULDBLOCK )
						break;
					errorOut = std::string( "read(stdout) failed: " ) + std::strerror( errno );
					return false;
				}
			}
		}
	}

	[[nodiscard]] JsonRpcResponse waitForResponse( runner_detail::ExpectedIdKind idKind, int64_t intId,
												   std::string_view strId, uint32_t timeoutMs ) {
		const auto deadline = runner_detail::SteadyClock::now() + std::chrono::milliseconds( timeoutMs );
		while ( true ) {
			const auto now = runner_detail::SteadyClock::now();
			if ( now >= deadline ) {
				JsonRpcResponse resp{};
				resp.transportError = "timed out waiting for matching JSON-RPC response ID";
				return resp;
			}
			const uint32_t rem = static_cast<uint32_t>(
				std::max<int64_t>( 1, std::chrono::duration_cast<std::chrono::milliseconds>( deadline - now ).count() ) );

			std::string payload;
			std::string err;
			if ( !readNextFrame( payload, rem, err ) ) {
				JsonRpcResponse resp{};
				resp.transportError = std::move( err );
				return resp;
			}

			auto parsed = engine::core::parseConfigJson( payload, "<stdio-json-rpc>" );
			if ( !parsed ) {
				JsonRpcResponse resp{};
				resp.rawJson = std::move( payload );
				resp.transportError =
					"protocol corruption: invalid RFC 8259 JSON frame: " + parsed.error().format();
				return resp;
			}
			if ( !parsed.value().isObject() ) {
				JsonRpcResponse resp{};
				resp.rawJson = std::move( payload );
				resp.transportError = "protocol corruption: top-level JSON-RPC message is not an object";
				return resp;
			}

			const auto& obj = parsed.value().asObject();
			if ( obj.contains( "method" ) ) {
				if ( obj.contains( "id" ) ) {
					JsonRpcResponse resp{};
					resp.rawJson = std::move( payload );
					resp.transportError = "protocol violation: server sent an unsolicited request with an id";
					return resp;
				}
				if ( notifications_.size() < 1024u )
					notifications_.push_back( std::move( payload ) );
				continue;
			}

			if ( !runner_detail::matchesExpectedId( obj, idKind, intId, strId ) ) {
				JsonRpcResponse resp{};
				resp.rawJson = std::move( payload );
				resp.transportError = "protocol mismatch: response id did not match pending request id";
				return resp;
			}
			return runner_detail::buildResponseFromEnvelope( std::move( payload ), std::move( parsed ).value() );
		}
	}

public:
	StdioJsonRpcClient() = default;
	StdioJsonRpcClient( const StdioJsonRpcClient& ) = delete;
	StdioJsonRpcClient& operator=( const StdioJsonRpcClient& ) = delete;

	~StdioJsonRpcClient() noexcept {
		try {
			(void)close( 250u );
		} catch ( ... ) {
		}
	}

	void configureModernIdentity( std::string protocolVersion, std::string clientName, std::string clientVersion ) {
		modernProtocolVersion_ = std::move( protocolVersion );
		clientName_ = std::move( clientName );
		clientVersion_ = std::move( clientVersion );
	}

	[[nodiscard]] bool start( const std::filesystem::path& binary, const std::vector<std::string>& extraArgs = {},
							  const SubprocessOptions& opts = {},
							  JsonRpcFraming framing = JsonRpcFraming::NewlineDelimited,
							  uint32_t maxFrameBytes = 16777216u, std::string* errorOut = nullptr ) {
		(void)close( 250u );
		framing_ = framing;
		maxFrameBytes_ = maxFrameBytes;
		readBuf_.clear();
		stderrBuf_.clear();
		notifications_.clear();
		nextId_ = 0;

		std::vector<std::string> argv;
		argv.reserve( 1u + extraArgs.size() );
		argv.push_back( binary.string() );
		for ( const auto& a : extraArgs )
			argv.push_back( a );

		process_ = SpawnedProcess::spawn( argv, opts, true, true, true, errorOut );
		if ( !process_.valid() )
			return false;
		writeFd_ = process_.stdinFd();
		readFd_ = process_.stdoutFd();
		stderrFd_ = process_.stderrFd();
		ownsRawFds_ = false;
		return true;
	}

	void attachPipes( int writeToServerFd, int readFromServerFd, int stderrFd = -1,
					  JsonRpcFraming framing = JsonRpcFraming::NewlineDelimited, bool takeOwnership = true,
					  uint32_t maxFrameBytes = 16777216u ) {
		(void)close( 250u );
		writeFd_ = writeToServerFd;
		readFd_ = readFromServerFd;
		stderrFd_ = stderrFd;
		ownsRawFds_ = takeOwnership;
		framing_ = framing;
		maxFrameBytes_ = maxFrameBytes;
		readBuf_.clear();
		stderrBuf_.clear();
		notifications_.clear();
		nextId_ = 0;
		runner_detail::setNonBlocking( writeFd_ );
		runner_detail::setNonBlocking( readFd_ );
		runner_detail::setNonBlocking( stderrFd_ );
		runner_detail::disableSigPipe( writeFd_, false );
	}

	[[nodiscard]] bool sendFramedPayload( std::string_view jsonPayload, uint32_t timeoutMs,
										  std::string& errorOut ) {
		std::string wire;
		if ( framing_ == JsonRpcFraming::NewlineDelimited ) {
			wire.reserve( jsonPayload.size() + 1u );
			wire.append( jsonPayload );
			wire.push_back( '\n' );
		} else {
			wire = "Content-Length: " + std::to_string( jsonPayload.size() ) + "\r\n\r\n";
			wire.append( jsonPayload );
		}
		return runner_detail::writeAllNonBlocking( writeFd_, wire, timeoutMs, errorOut );
	}

	[[nodiscard]] bool sendNotification( std::string_view method, std::string_view paramsJson = "",
										 uint32_t timeoutMs = 5000u, std::string* errorOut = nullptr ) {
		const bool hasParams = !runner_detail::trimAscii( paramsJson ).empty();
		const std::string payload =
			runner_detail::buildJsonRpcNotificationEnvelope( method, paramsJson, hasParams );
		std::string err;
		const bool ok = sendFramedPayload( payload, timeoutMs, err );
		if ( !ok && errorOut != nullptr )
			*errorOut = std::move( err );
		return ok;
	}

	[[nodiscard]] JsonRpcResponse request( std::string_view method, std::string_view paramsJson = "",
										   uint32_t timeoutMs = 30000u,
										   std::string_view explicitStringId = {} ) {
		const bool useStringId = !explicitStringId.empty();
		const int64_t reqId = useStringId ? 0 : ++nextId_;
		const std::string idLiteral =
			useStringId ? runner_detail::quoteJsonString( explicitStringId ) : std::to_string( reqId );
		const bool includeParams = !runner_detail::trimAscii( paramsJson ).empty();
		const std::string payload =
			runner_detail::buildJsonRpcRequestEnvelope( idLiteral, method, paramsJson, includeParams );

		std::string writeErr;
		if ( !sendFramedPayload( payload, timeoutMs, writeErr ) ) {
			JsonRpcResponse resp{};
			resp.transportError = std::move( writeErr );
			return resp;
		}
		return waitForResponse(
			useStringId ? runner_detail::ExpectedIdKind::String : runner_detail::ExpectedIdKind::Integer, reqId,
			explicitStringId, timeoutMs );
	}

	[[nodiscard]] JsonRpcResponse requestModern( std::string_view method, std::string_view paramsJson = "{}",
												 uint32_t timeoutMs = 30000u,
												 std::string_view capabilitiesJson = "{}",
												 std::string_view explicitStringId = {} ) {
		std::string metaErr;
		const auto enriched = runner_detail::injectModernMcpMeta(
			paramsJson, modernProtocolVersion_, clientName_, clientVersion_, capabilitiesJson, metaErr );
		if ( !enriched.has_value() ) {
			JsonRpcResponse resp{};
			resp.transportError = std::move( metaErr );
			return resp;
		}
		return request( method, *enriched, timeoutMs, explicitStringId );
	}

	[[nodiscard]] JsonRpcResponse sendCorruptPayloadAndExpectNullId( std::string_view rawPayload,
																	 uint32_t timeoutMs = 5000u ) {
		std::string writeErr;
		if ( !sendFramedPayload( rawPayload, timeoutMs, writeErr ) ) {
			JsonRpcResponse resp{};
			resp.transportError = std::move( writeErr );
			return resp;
		}
		return waitForResponse( runner_detail::ExpectedIdKind::Null, 0, {}, timeoutMs );
	}

	[[nodiscard]] JsonRpcResponse initialize( std::string_view protocolVersion, std::string_view clientName,
											  std::string_view clientVersion,
											  std::string_view capabilitiesJson = "{}",
											  uint32_t timeoutMs = 10000u ) {
		std::string params = "{\"protocolVersion\":" + runner_detail::quoteJsonString( protocolVersion ) +
							 ",\"capabilities\":" +
							 std::string( runner_detail::trimAscii( capabilitiesJson ).empty() ? "{}"
																							   : capabilitiesJson ) +
							 ",\"clientInfo\":{\"name\":" + runner_detail::quoteJsonString( clientName ) +
							 ",\"version\":" + runner_detail::quoteJsonString( clientVersion ) + "}}";
		return request( "initialize", params, timeoutMs );
	}

	[[nodiscard]] bool sendInitializedNotification( uint32_t timeoutMs = 5000u ) {
		return sendNotification( "notifications/initialized", "", timeoutMs );
	}

	[[nodiscard]] JsonRpcResponse serverDiscover( uint32_t timeoutMs = 10000u,
												  std::string_view explicitStringId = "discover-1" ) {
		return requestModern( "server/discover", "{}", timeoutMs, "{}", explicitStringId );
	}

	[[nodiscard]] JsonRpcResponse toolsList( bool modernMode, uint32_t timeoutMs = 15000u ) {
		return modernMode ? requestModern( "tools/list", "{}", timeoutMs ) : request( "tools/list", "", timeoutMs );
	}

	[[nodiscard]] JsonRpcResponse toolsCall( std::string_view toolName, std::string_view argumentsJson,
											 bool modernMode, uint32_t timeoutMs = 30000u ) {
		const std::string_view trimmedArgs = runner_detail::trimAscii( argumentsJson );
		const std::string params = "{\"name\":" + runner_detail::quoteJsonString( toolName ) +
								   ",\"arguments\":" + std::string( trimmedArgs.empty() ? "{}" : trimmedArgs ) + "}";
		return modernMode ? requestModern( "tools/call", params, timeoutMs )
						  : request( "tools/call", params, timeoutMs );
	}

	[[nodiscard]] JsonRpcResponse promptsList( bool modernMode, uint32_t timeoutMs = 15000u ) {
		return modernMode ? requestModern( "prompts/list", "{}", timeoutMs )
						  : request( "prompts/list", "", timeoutMs );
	}

	[[nodiscard]] JsonRpcResponse promptsGet( std::string_view promptName, std::string_view argumentsJson,
											  bool modernMode, uint32_t timeoutMs = 15000u ) {
		const std::string_view trimmedArgs = runner_detail::trimAscii( argumentsJson );
		const std::string params = "{\"name\":" + runner_detail::quoteJsonString( promptName ) +
								   ",\"arguments\":" + std::string( trimmedArgs.empty() ? "{}" : trimmedArgs ) + "}";
		return modernMode ? requestModern( "prompts/get", params, timeoutMs )
						  : request( "prompts/get", params, timeoutMs );
	}

	[[nodiscard]] JsonRpcResponse resourcesList( bool modernMode, uint32_t timeoutMs = 15000u ) {
		return modernMode ? requestModern( "resources/list", "{}", timeoutMs )
						  : request( "resources/list", "", timeoutMs );
	}

	[[nodiscard]] JsonRpcResponse resourcesRead( std::string_view uri, bool modernMode,
												 uint32_t timeoutMs = 15000u ) {
		const std::string params = "{\"uri\":" + runner_detail::quoteJsonString( uri ) + "}";
		return modernMode ? requestModern( "resources/read", params, timeoutMs )
						  : request( "resources/read", params, timeoutMs );
	}

	[[nodiscard]] JsonRpcResponse completionComplete( std::string_view refJson, std::string_view argumentJson,
													  bool modernMode, uint32_t timeoutMs = 15000u ) {
		const std::string params =
			"{\"ref\":" + std::string( refJson ) + ",\"argument\":" + std::string( argumentJson ) + "}";
		return modernMode ? requestModern( "completion/complete", params, timeoutMs )
						  : request( "completion/complete", params, timeoutMs );
	}

	[[nodiscard]] const std::string& capturedStderr() const noexcept { return stderrBuf_; }
	[[nodiscard]] const std::vector<std::string>& notifications() const noexcept { return notifications_; }

	SubprocessExitInfo close( uint32_t gracefulShutdownMs = 1500u ) {
		if ( process_.valid() ) {
			process_.closeStdin();
			writeFd_ = -1;
			const auto deadline =
				runner_detail::SteadyClock::now() + std::chrono::milliseconds( gracefulShutdownMs );
			while ( !process_.pollExited() && runner_detail::SteadyClock::now() < deadline ) {
				drainStderr();
				std::this_thread::sleep_for( std::chrono::milliseconds( 5 ) );
			}
			const SubprocessExitInfo exitInfo =
				process_.pollExited() ? process_.exitInfo() : process_.terminateAndReap( gracefulShutdownMs, false );
			drainStderr();
			process_.closeStdout();
			process_.closeStderr();
			readFd_ = -1;
			stderrFd_ = -1;
			return exitInfo;
		}
		if ( ownsRawFds_ ) {
			runner_detail::closeFd( writeFd_ );
			drainStderr();
			runner_detail::closeFd( readFd_ );
			runner_detail::closeFd( stderrFd_ );
		} else {
			writeFd_ = -1;
			readFd_ = -1;
			stderrFd_ = -1;
		}
		return SubprocessExitInfo{ true, 0, 0, false, false };
	}
};

// ============================================================================
// Black-Box Unix Domain Socket JSON-RPC 2.0 Client (`AF_UNIX`)
// ============================================================================

class UnixSocketJsonRpcClient {
	SpawnedProcess process_{};
	std::filesystem::path ephemeralDir_{};
	std::filesystem::path socketPath_{};
	int sockFd_ = -1;
	uint32_t maxFrameBytes_ = 16777216u;
	int64_t nextId_ = 0;
	std::string readBuf_{};
	std::string serverStderr_{};
	bool stderrTruncated_ = false;
	size_t totalStderrBytes_ = 0u;
	std::vector<std::string> notifications_{};

	void drainServerStderr() {
		if ( !process_.valid() || process_.stderrFd() < 0 )
			return;
		bool eof = false;
		runner_detail::drainFdNonBlocking( process_.stderrFd(), serverStderr_, 131072u, stderrTruncated_,
										   totalStderrBytes_, eof );
		if ( eof )
			process_.closeStderr();
	}

	[[nodiscard]] bool connectWithPolling( const std::filesystem::path& path, uint32_t readyTimeoutMs,
										   uint32_t pollIntervalMs, std::string* errorOut ) {
		const std::string pathStr = path.string();
		sockaddr_un addr{};
		if ( pathStr.empty() || pathStr.size() >= sizeof( addr.sun_path ) ) {
			if ( errorOut != nullptr )
				*errorOut = "AF_UNIX socket path exceeds sockaddr_un::sun_path capacity: " + pathStr;
			return false;
		}
		addr.sun_family = AF_UNIX;
		std::memcpy( addr.sun_path, pathStr.data(), pathStr.size() );

		const auto deadline = runner_detail::SteadyClock::now() + std::chrono::milliseconds( readyTimeoutMs );
		while ( true ) {
			drainServerStderr();
			if ( process_.valid() && process_.pollExited() ) {
				drainServerStderr();
				if ( errorOut != nullptr ) {
					*errorOut = "Unix RPC server exited prematurely (code=" +
								std::to_string( process_.exitInfo().exitCode ) + "): " +
								runner_detail::tailExcerpt( serverStderr_, 512u );
				}
				return false;
			}

			const int fd = ::socket( AF_UNIX, SOCK_STREAM, 0 );
			if ( fd < 0 ) {
				if ( errorOut != nullptr )
					*errorOut = std::string( "socket(AF_UNIX) failed: " ) + std::strerror( errno );
				return false;
			}
			runner_detail::setCloseOnExec( fd );
			runner_detail::disableSigPipe( fd, true );

			if ( ::connect( fd, reinterpret_cast<const sockaddr*>( &addr ), sizeof( addr ) ) == 0 ) {
				runner_detail::setNonBlocking( fd );
				sockFd_ = fd;
				socketPath_ = path;
				return true;
			}
			const int connectErr = errno;
			::close( fd );

			if ( runner_detail::SteadyClock::now() >= deadline ) {
				drainServerStderr();
				if ( errorOut != nullptr ) {
					*errorOut = "timed out waiting for AF_UNIX server socket '" + pathStr +
								"' (" + std::strerror( connectErr ) + "): " +
								runner_detail::tailExcerpt( serverStderr_, 512u );
				}
				return false;
			}
			std::this_thread::sleep_for( std::chrono::milliseconds( std::max<uint32_t>( 1u, pollIntervalMs ) ) );
		}
	}

	[[nodiscard]] bool readLine( std::string& outLine, uint32_t timeoutMs, std::string& errorOut ) {
		const auto deadline = runner_detail::SteadyClock::now() + std::chrono::milliseconds( timeoutMs );
		while ( true ) {
			drainServerStderr();
			const size_t nl = readBuf_.find( '\n' );
			if ( nl != std::string::npos ) {
				if ( nl > maxFrameBytes_ ) {
					errorOut = "Unix JSON-RPC response line exceeded maxFrameBytes";
					return false;
				}
				outLine.assign( readBuf_.data(), nl );
				if ( !outLine.empty() && outLine.back() == '\r' )
					outLine.pop_back();
				readBuf_.erase( 0u, nl + 1u );
				return true;
			}

			if ( sockFd_ < 0 ) {
				errorOut = "AF_UNIX socket is closed";
				return false;
			}
			const int remMs = runner_detail::remainingPollMs( deadline, 50 );
			if ( remMs <= 0 ) {
				errorOut = "timed out waiting for Unix JSON-RPC response";
				return false;
			}

			struct pollfd pfd{};
			pfd.fd = sockFd_;
			pfd.events = POLLIN;
			const int pr = ::poll( &pfd, 1u, remMs );
			if ( pr < 0 && errno == EINTR )
				continue;
			if ( pr < 0 ) {
				errorOut = std::string( "poll(AF_UNIX) failed: " ) + std::strerror( errno );
				return false;
			}
			if ( ( pfd.revents & ( POLLIN | POLLHUP | POLLERR ) ) != 0 ) {
				char chunk[16384];
				bool gotBytes = false;
				while ( true ) {
					const ssize_t n = ::read( sockFd_, chunk, sizeof( chunk ) );
					if ( n > 0 ) {
						readBuf_.append( chunk, static_cast<size_t>( n ) );
						gotBytes = true;
						if ( readBuf_.size() > static_cast<size_t>( maxFrameBytes_ ) + 65536u ) {
							errorOut = "Unix JSON-RPC incoming buffer exceeded maximum frame limit";
							return false;
						}
						continue;
					}
					if ( n == 0 ) {
						if ( !gotBytes ) {
							errorOut = "AF_UNIX server closed connection";
							return false;
						}
						break;
					}
					if ( errno == EINTR )
						continue;
					if ( errno == EAGAIN || errno == EWOULDBLOCK )
						break;
					errorOut = std::string( "read(AF_UNIX) failed: " ) + std::strerror( errno );
					return false;
				}
			}
		}
	}

public:
	UnixSocketJsonRpcClient() = default;
	UnixSocketJsonRpcClient( const UnixSocketJsonRpcClient& ) = delete;
	UnixSocketJsonRpcClient& operator=( const UnixSocketJsonRpcClient& ) = delete;

	~UnixSocketJsonRpcClient() noexcept {
		try {
			close( {}, 250u );
		} catch ( ... ) {
		}
	}

	[[nodiscard]] bool startServer( const std::filesystem::path& binary,
									const std::vector<std::string>& extraArgs = {},
									const SubprocessOptions& procOpts = {}, uint32_t readyTimeoutMs = 10000u,
									uint32_t pollIntervalMs = 20u, uint32_t maxFrameBytes = 16777216u,
									std::string* errorOut = nullptr ) {
		close( {}, 250u );
		maxFrameBytes_ = maxFrameBytes;
		ephemeralDir_ = runner_detail::createShortEphemeralSocketDir( "rpc" );
		const std::filesystem::path sock = ephemeralDir_ / "s.sock";

		std::vector<std::string> argv;
		argv.reserve( 2u + extraArgs.size() );
		argv.push_back( binary.string() );
		argv.push_back( sock.string() );
		for ( const auto& a : extraArgs )
			argv.push_back( a );

		process_ = SpawnedProcess::spawn( argv, procOpts, false, false, true, errorOut );
		if ( !process_.valid() ) {
			std::error_code ec;
			std::filesystem::remove_all( ephemeralDir_, ec );
			ephemeralDir_.clear();
			return false;
		}

		if ( !connectWithPolling( sock, readyTimeoutMs, pollIntervalMs, errorOut ) ) {
			close( {}, 250u );
			return false;
		}
		return true;
	}

	[[nodiscard]] bool connectExisting( const std::filesystem::path& socketPath, uint32_t readyTimeoutMs = 10000u,
										uint32_t pollIntervalMs = 20u, uint32_t maxFrameBytes = 16777216u,
										std::string* errorOut = nullptr ) {
		close( {}, 250u );
		maxFrameBytes_ = maxFrameBytes;
		return connectWithPolling( socketPath, readyTimeoutMs, pollIntervalMs, errorOut );
	}

	[[nodiscard]] JsonRpcResponse call( std::string_view method, std::string_view paramsJson = "{}",
										uint32_t timeoutMs = 30000u ) {
		const int64_t reqId = ++nextId_;
		std::string payload =
			runner_detail::buildJsonRpcRequestEnvelope( std::to_string( reqId ), method, paramsJson, true );
		payload.push_back( '\n' );

		std::string writeErr;
		if ( !runner_detail::writeAllNonBlocking( sockFd_, payload, timeoutMs, writeErr ) ) {
			JsonRpcResponse resp{};
			resp.transportError = std::move( writeErr );
			return resp;
		}

		const auto deadline = runner_detail::SteadyClock::now() + std::chrono::milliseconds( timeoutMs );
		while ( true ) {
			const auto now = runner_detail::SteadyClock::now();
			if ( now >= deadline ) {
				JsonRpcResponse resp{};
				resp.transportError = "timed out waiting for Unix JSON-RPC response id";
				return resp;
			}
			const uint32_t rem = static_cast<uint32_t>(
				std::max<int64_t>( 1, std::chrono::duration_cast<std::chrono::milliseconds>( deadline - now ).count() ) );

			std::string line;
			std::string readErr;
			if ( !readLine( line, rem, readErr ) ) {
				JsonRpcResponse resp{};
				resp.transportError = std::move( readErr );
				return resp;
			}

			auto parsed = engine::core::parseConfigJson( line, "<unix-json-rpc>" );
			if ( !parsed ) {
				JsonRpcResponse resp{};
				resp.rawJson = std::move( line );
				resp.transportError = "invalid RFC 8259 JSON over AF_UNIX: " + parsed.error().format();
				return resp;
			}
			if ( !parsed.value().isObject() ) {
				JsonRpcResponse resp{};
				resp.rawJson = std::move( line );
				resp.transportError = "Unix JSON-RPC message is not a JSON object";
				return resp;
			}
			const auto& obj = parsed.value().asObject();
			if ( obj.contains( "method" ) && !obj.contains( "id" ) ) {
				if ( notifications_.size() < 1024u )
					notifications_.push_back( std::move( line ) );
				continue;
			}
			if ( !runner_detail::matchesExpectedId( obj, runner_detail::ExpectedIdKind::Integer, reqId, {} ) ) {
				JsonRpcResponse resp{};
				resp.rawJson = std::move( line );
				resp.transportError = "Unix JSON-RPC response id mismatch";
				return resp;
			}
			return runner_detail::buildResponseFromEnvelope( std::move( line ), std::move( parsed ).value() );
		}
	}

	[[nodiscard]] JsonRpcResponse hello( std::string_view clientName = "orra-test-runner",
										 std::string_view clientKind = "test",
										 std::string_view clientVersion = "1", uint32_t timeoutMs = 10000u ) {
		const std::string params = "{\"name\":" + runner_detail::quoteJsonString( clientName ) +
								   ",\"kind\":" + runner_detail::quoteJsonString( clientKind ) +
								   ",\"version\":" + runner_detail::quoteJsonString( clientVersion ) + "}";
		return call( "rpc.hello", params, timeoutMs );
	}

	[[nodiscard]] const std::filesystem::path& socketPath() const noexcept { return socketPath_; }
	[[nodiscard]] const std::string& serverStderr() const noexcept { return serverStderr_; }
	[[nodiscard]] const std::vector<std::string>& notifications() const noexcept { return notifications_; }

	void close( std::string_view quitMethod = {}, uint32_t gracefulShutdownMs = 1500u ) {
		if ( sockFd_ >= 0 && !quitMethod.empty() )
			(void)call( quitMethod, "{}", std::min<uint32_t>( gracefulShutdownMs, 2000u ) );
		runner_detail::closeFd( sockFd_ );
		if ( process_.valid() ) {
			if ( !quitMethod.empty() )
				(void)process_.waitForExit( gracefulShutdownMs, gracefulShutdownMs );
			else
				(void)process_.terminateAndReap( gracefulShutdownMs, false );
			drainServerStderr();
			process_.closeStderr();
		}
		if ( !ephemeralDir_.empty() ) {
			std::error_code ec;
			std::filesystem::remove_all( ephemeralDir_, ec );
			ephemeralDir_.clear();
		}
		socketPath_.clear();
		readBuf_.clear();
	}
};

// ============================================================================
// Built-In Black-Box Contract Suites (`ContractSuiteLibrary`)
// ============================================================================

class ContractSuiteLibrary {
	template <class Fn>
	[[nodiscard]] static TestCaseResult runContractCase( std::string name, std::string suite,
														 TestExecutionClass execClass, Fn&& fn ) {
		TestCaseResult res{};
		res.name = std::move( name );
		res.suite = std::move( suite );
		res.executionClass = execClass;
		InlineCheckContext ctx{};
		const auto t0 = runner_detail::SteadyClock::now();
		try {
			fn( ctx );
		} catch ( const std::exception& ex ) {
			ctx.fail( std::string( "unhandled exception: " ) + ex.what() );
		} catch ( ... ) {
			ctx.fail( "unhandled unknown exception" );
		}
		res.durationMs = runner_detail::elapsedMs( t0, runner_detail::SteadyClock::now() );
		res.stdoutTail = runner_detail::tailExcerpt( ctx.logOut.str(), 8192u );
		res.stderrTail = runner_detail::tailExcerpt( ctx.logErr.str(), 8192u );
		res.assertionFailures = std::move( ctx.failures );
		if ( ctx.skipped ) {
			res.outcome = TestCaseOutcome::Skipped;
			if ( !ctx.skipReason.empty() )
				res.assertionFailures.push_back( ctx.skipReason );
		} else if ( res.assertionFailures.empty() ) {
			res.outcome = TestCaseOutcome::Passed;
			res.exitCode = 0;
		} else {
			res.outcome = TestCaseOutcome::Failed;
			res.exitCode = 1;
		}
		return res;
	}

	static void validateDiagnosticsArraySchema( const engine::core::ConfigObject& payload,
												InlineCheckContext& ctx ) {
		const engine::core::ConfigValue* diags = payload.find( "diagnostics" );
		ctx.expect( diags != nullptr && diags->isArray(), "JSON output missing 'diagnostics' array" );
		if ( diags == nullptr || !diags->isArray() )
			return;
		static constexpr std::array<std::string_view, 9> kRequiredKeys = {
			"severity", "rule", "file", "line", "col", "symbol", "feature", "message", "fix_hint",
		};
		const auto& arr = diags->asArray();
		for ( size_t i = 0u; i < arr.size(); ++i ) {
			if ( !arr[i].isObject() ) {
				ctx.fail( "diagnostics[" + std::to_string( i ) + "] is not an object" );
				continue;
			}
			const auto& d = arr[i].asObject();
			for ( const std::string_view key : kRequiredKeys ) {
				if ( !d.contains( key ) ) {
					ctx.fail( "diagnostics[" + std::to_string( i ) + "] missing required key '" +
							  std::string( key ) + "'" );
				}
			}
			const std::string sev = runner_detail::jsonStringOrEmpty( d, "severity" );
			if ( sev != "error" && sev != "warning" && sev != "info" ) {
				ctx.fail( "diagnostics[" + std::to_string( i ) + "] has invalid severity '" + sev + "'" );
			}
			const engine::core::ConfigValue* lineV = d.find( "line" );
			const engine::core::ConfigValue* colV = d.find( "col" );
			if ( lineV == nullptr || !lineV->isInt() || colV == nullptr || !colV->isInt() ) {
				ctx.fail( "diagnostics[" + std::to_string( i ) + "] line/col must be integers" );
			}
		}
	}

	[[nodiscard]] static bool openUnixSession( const UnixRpcContractSpec& spec, UnixSocketJsonRpcClient& client,
											   std::string& errorOut ) {
		if ( !spec.existingSocketPath.empty() ) {
			return client.connectExisting( spec.existingSocketPath, spec.readyTimeoutMs, spec.pollIntervalMs,
										   spec.maxFrameBytes, &errorOut );
		}
		SubprocessOptions opts{};
		opts.workingDir = spec.workingDir;
		opts.envOverrides = spec.envOverrides;
		opts.passJobFd = false;
		opts.gracefulShutdownMs = spec.gracefulShutdownMs;
		return client.startServer( spec.binaryPath, spec.extraArgs, opts, spec.readyTimeoutMs, spec.pollIntervalMs,
								   spec.maxFrameBytes, &errorOut );
	}

public:
	// ------------------------------------------------------------------------
	// 1. MCP Stdio Black-Box Contract Suite (C++20 replacement for mcp-check.py)
	// ------------------------------------------------------------------------
	[[nodiscard]] static TestSuiteReport runMcpContractSuite( const McpContractSpec& spec ) {
		TestSuiteReport report{};
		report.suiteName = spec.suiteName;

		StdioJsonRpcClient client{};
		client.configureModernIdentity( spec.modernProtocolVersion, spec.clientName, spec.clientVersion );

		SubprocessOptions procOpts{};
		procOpts.workingDir = spec.workingDir;
		procOpts.passJobFd = false;
		procOpts.gracefulShutdownMs = spec.gracefulShutdownMs;

		bool sessionStarted = false;
		const bool modernPrimary = !spec.useLegacyInitialize && spec.verifyModernDiscover;

		report.addResult( runContractCase(
			"mcp.handshake", spec.suiteName, TestExecutionClass::SharedCpuOnly, [&]( InlineCheckContext& ctx ) {
				std::string startErr;
				sessionStarted = client.start( spec.binaryPath, spec.extraArgs, procOpts, spec.framing,
											   spec.maxFrameBytes, &startErr );
				ctx.expect( sessionStarted, "failed to launch MCP server '" + spec.binaryPath.string() +
												"': " + startErr );
				if ( !sessionStarted )
					return;

				if ( modernPrimary ) {
					const auto disc = client.serverDiscover( spec.handshakeTimeoutMs, "discover-1" );
					ctx.expect( disc.ok(), "server/discover failed: " + disc.transportError + " " + disc.errorMessage );
					if ( const auto* res = disc.resultObject() ) {
						ctx.expect( runner_detail::jsonStringOrEmpty( *res, "resultType" ) == "complete",
									"server/discover resultType must be 'complete'" );
						bool hasModernVer = false;
						if ( const auto* vers = res->find( "supportedVersions" ); vers != nullptr && vers->isArray() ) {
							for ( size_t i = 0u; i < vers->asArray().size(); ++i ) {
								if ( vers->asArray()[i].isString() &&
									 vers->asArray()[i].asString() == spec.modernProtocolVersion )
									hasModernVer = true;
							}
						}
						ctx.expect( hasModernVer, "server/discover supportedVersions missing '" +
													  spec.modernProtocolVersion + "'" );
						if ( !spec.expectedServerName.empty() || !spec.expectedServerVersion.empty() ) {
							const auto* meta = res->find( "_meta" );
							std::string gotName;
							std::string gotVer;
							if ( meta != nullptr && meta->isObject() ) {
								const auto* srv = meta->asObject().find( "io.modelcontextprotocol/serverInfo" );
								if ( srv != nullptr && srv->isObject() ) {
									gotName = runner_detail::jsonStringOrEmpty( srv->asObject(), "name" );
									gotVer = runner_detail::jsonStringOrEmpty( srv->asObject(), "version" );
								}
							}
							if ( !spec.expectedServerName.empty() ) {
								ctx.expect( gotName == spec.expectedServerName,
											"expected serverInfo.name='" + spec.expectedServerName + "', got '" +
												gotName + "'" );
							}
							if ( !spec.expectedServerVersion.empty() ) {
								ctx.expect( gotVer == spec.expectedServerVersion,
											"expected serverInfo.version='" + spec.expectedServerVersion + "', got '" +
												gotVer + "'" );
							}
						}
						if ( const auto* ttl = res->find( "ttlMs" ); ttl != nullptr && ttl->isNumber() ) {
							ctx.expect( ttl->asNumber() > 0.0, "server/discover ttlMs must be > 0" );
						}
					}
				} else {
					const auto init = client.initialize( spec.legacyProtocolVersion, spec.clientName,
														 spec.clientVersion, "{}", spec.handshakeTimeoutMs );
					ctx.expect( init.ok(), "initialize failed: " + init.transportError + " " + init.errorMessage );
					if ( const auto* res = init.resultObject() ) {
						ctx.expect( !runner_detail::jsonStringOrEmpty( *res, "protocolVersion" ).empty(),
									"initialize missing protocolVersion" );
						if ( !spec.expectedServerName.empty() ) {
							const auto* srv = res->find( "serverInfo" );
							const std::string gotName =
								( srv != nullptr && srv->isObject() )
									? runner_detail::jsonStringOrEmpty( srv->asObject(), "name" )
									: std::string{};
							ctx.expect( gotName == spec.expectedServerName,
										"expected serverInfo.name='" + spec.expectedServerName + "', got '" +
											gotName + "'" );
						}
					}
					ctx.expect( client.sendInitializedNotification( spec.handshakeTimeoutMs ),
								"failed to send notifications/initialized" );
				}
			} ) );

		if ( !sessionStarted )
			return report;

		if ( spec.verifyErrorCodes ) {
			report.addResult( runContractCase(
				"mcp.error_codes", spec.suiteName, TestExecutionClass::SharedCpuOnly,
				[&]( InlineCheckContext& ctx ) {
					const auto unknown = modernPrimary
											 ? client.requestModern( "no/such_method", "{}", spec.callTimeoutMs )
											 : client.request( "no/such_method", "{}", spec.callTimeoutMs );
					ctx.expect( unknown.transportOk && unknown.hasError && unknown.errorCode == -32601,
								"unknown method expected -32601, got code=" + std::to_string( unknown.errorCode ) +
									" err=" + unknown.transportError );

					const auto parseErr =
						client.sendCorruptPayloadAndExpectNullId( "{not json", spec.callTimeoutMs );
					ctx.expect( parseErr.transportOk && parseErr.hasError && parseErr.errorCode == -32700,
								"malformed JSON expected -32700, got code=" + std::to_string( parseErr.errorCode ) +
									" err=" + parseErr.transportError );

					const auto batchErr = client.sendCorruptPayloadAndExpectNullId( "[1,2]", spec.callTimeoutMs );
					ctx.expect( batchErr.transportOk && batchErr.hasError && batchErr.errorCode == -32600,
								"batch request expected -32600, got code=" + std::to_string( batchErr.errorCode ) +
									" err=" + batchErr.transportError );

					if ( modernPrimary ) {
						const auto wrongVer = client.request(
							"server/discover",
							"{\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2099-01-01\","
							"\"io.modelcontextprotocol/clientCapabilities\":{}}}",
							spec.callTimeoutMs );
						ctx.expect( wrongVer.transportOk && wrongVer.hasError && wrongVer.errorCode == -32022,
									"unsupported protocolVersion expected -32022, got code=" +
										std::to_string( wrongVer.errorCode ) );

						const auto bare = client.request( "server/discover", "", spec.callTimeoutMs );
						ctx.expect( bare.transportOk && bare.hasError && bare.errorCode == -32602,
									"missing _meta expected -32602, got code=" + std::to_string( bare.errorCode ) );
					}

					ctx.expect( client.sendNotification( "notifications/noop", "", spec.callTimeoutMs ),
								"failed to send notification" );
					const auto followUp = modernPrimary ? client.serverDiscover( spec.callTimeoutMs, "after-note" )
														: client.toolsList( false, spec.callTimeoutMs );
					ctx.expect( followUp.ok(), "notification must produce no reply; subsequent call failed: " +
												   followUp.transportError );

					const auto missingTool =
						client.toolsCall( "__orra_missing_tool_probe__", "{}", modernPrimary, spec.callTimeoutMs );
					ctx.expect( missingTool.transportOk &&
									( ( missingTool.hasError && missingTool.errorCode == -32602 ) ||
									  ( missingTool.resultObject() != nullptr &&
										runner_detail::jsonBoolOrFalse( *missingTool.resultObject(), "isError" ) ) ),
								"unknown tools/call expected -32602 or isError=true" );
				} ) );
		}

		report.addResult( runContractCase(
			"mcp.tools_list_and_schemas", spec.suiteName, TestExecutionClass::SharedCpuOnly,
			[&]( InlineCheckContext& ctx ) {
				const auto listed = client.toolsList( modernPrimary, spec.callTimeoutMs );
				ctx.expect( listed.ok(), "tools/list failed: " + listed.transportError + " " + listed.errorMessage );
				const auto* res = listed.resultObject();
				if ( res == nullptr )
					return;
				const auto* toolsVal = res->find( "tools" );
				ctx.expect( toolsVal != nullptr && toolsVal->isArray(), "tools/list missing 'tools' array" );
				if ( toolsVal == nullptr || !toolsVal->isArray() )
					return;

				const auto& tools = toolsVal->asArray();
				ctx.expect( tools.size() >= spec.minToolCount,
							"tools/list count " + std::to_string( tools.size() ) + " < minToolCount " +
								std::to_string( spec.minToolCount ) );
				std::set<std::string> seen;
				for ( size_t i = 0u; i < tools.size(); ++i ) {
					if ( !tools[i].isObject() ) {
						ctx.fail( "tools[" + std::to_string( i ) + "] is not an object" );
						continue;
					}
					const auto& t = tools[i].asObject();
					const std::string tName = runner_detail::jsonStringOrEmpty( t, "name" );
					const std::string tDesc = runner_detail::jsonStringOrEmpty( t, "description" );
					ctx.expect( !tName.empty(), "tool entry has empty name" );
					ctx.expect( seen.insert( tName ).second, "duplicate tool name '" + tName + "'" );
					ctx.expect( tDesc.size() <= 4096u, "tool '" + tName + "' description exceeds 4096 bytes" );
					const auto* schema = t.find( "inputSchema" );
					ctx.expect( schema != nullptr && schema->isObject() &&
									runner_detail::jsonStringOrEmpty( schema->asObject(), "type" ) == "object",
								"tool '" + tName + "' inputSchema.type must be 'object'" );
				}
				for ( const auto& req : spec.requiredTools ) {
					ctx.expect( seen.contains( req ), "required tool '" + req + "' missing from tools/list" );
				}
			} ) );

		if ( !spec.toolProbes.empty() ) {
			report.addResult( runContractCase(
				"mcp.tools_call_and_structured_content", spec.suiteName, TestExecutionClass::SharedCpuOnly,
				[&]( InlineCheckContext& ctx ) {
					for ( const auto& probe : spec.toolProbes ) {
						const auto called = client.toolsCall( probe.toolName, probe.argumentsJson, modernPrimary,
															  spec.callTimeoutMs );
						ctx.expect( called.ok(), "tools/call '" + probe.toolName + "' failed: " +
													 called.transportError + " " + called.errorMessage );
						const auto* res = called.resultObject();
						if ( res == nullptr )
							continue;
						const bool isErr = runner_detail::jsonBoolOrFalse( *res, "isError" );
						ctx.expect( isErr == probe.expectError,
									"tools/call '" + probe.toolName + "' expected isError=" +
										std::string( probe.expectError ? "true" : "false" ) + ", got " +
										std::string( isErr ? "true" : "false" ) );
						const std::string text = runner_detail::extractMcpTextContent( *res );
						for ( const auto& sub : probe.expectedTextSubstrings ) {
							ctx.expect( text.find( sub ) != std::string::npos,
										"tools/call '" + probe.toolName + "' output missing '" + sub + "'" );
						}
						if ( !probe.expectError && spec.requireStructuredContent && probe.requireStructuredContent ) {
							const auto* sc = res->find( "structuredContent" );
							ctx.expect( sc != nullptr, "tools/call '" + probe.toolName +
														   "' missing required structuredContent" );
							if ( sc != nullptr && !text.empty() ) {
								auto parsedText = engine::core::parseConfigJson( text, "<tool-text>" );
								ctx.expect( static_cast<bool>( parsedText ),
											"tools/call '" + probe.toolName + "' text content is not valid JSON" );
								if ( parsedText ) {
									ctx.expect( runner_detail::configValuesEqual( *sc, parsedText.value() ),
												"tools/call '" + probe.toolName +
													"' structuredContent diverged from JSON text payload" );
								}
							}
						}
					}
				} ) );
		}

		if ( spec.verifyPrompts ) {
			report.addResult( runContractCase(
				"mcp.prompts_list", spec.suiteName, TestExecutionClass::SharedCpuOnly,
				[&]( InlineCheckContext& ctx ) {
					const auto listed = client.promptsList( modernPrimary, spec.callTimeoutMs );
					ctx.expect( listed.ok(),
								"prompts/list failed: " + listed.transportError + " " + listed.errorMessage );
					const auto* res = listed.resultObject();
					if ( res == nullptr )
						return;
					const auto* promptsVal = res->find( "prompts" );
					ctx.expect( promptsVal != nullptr && promptsVal->isArray(),
								"prompts/list missing 'prompts' array" );
					if ( promptsVal == nullptr || !promptsVal->isArray() )
						return;
					const auto& arr = promptsVal->asArray();
					ctx.expect( arr.size() >= spec.minPromptCount,
								"prompts/list count " + std::to_string( arr.size() ) + " < minPromptCount " +
									std::to_string( spec.minPromptCount ) );
					std::set<std::string> names;
					for ( size_t i = 0u; i < arr.size(); ++i ) {
						if ( !arr[i].isObject() ) {
							ctx.fail( "prompts[" + std::to_string( i ) + "] is not an object" );
							continue;
						}
						const std::string pName = runner_detail::jsonStringOrEmpty( arr[i].asObject(), "name" );
						ctx.expect( !pName.empty(), "prompt entry has empty name" );
						names.insert( pName );
					}
					for ( const auto& req : spec.requiredPrompts )
						ctx.expect( names.contains( req ), "required prompt '" + req + "' missing" );

					const auto missing =
						client.promptsGet( "__orra_no_such_prompt__", "{}", modernPrimary, spec.callTimeoutMs );
					ctx.expect( missing.transportOk && missing.hasError && missing.errorCode == -32602,
								"unknown prompts/get expected -32602, got code=" +
									std::to_string( missing.errorCode ) );
				} ) );
		}

		if ( spec.verifyResources ) {
			report.addResult( runContractCase(
				"mcp.resources_list", spec.suiteName, TestExecutionClass::SharedCpuOnly,
				[&]( InlineCheckContext& ctx ) {
					const auto listed = client.resourcesList( modernPrimary, spec.callTimeoutMs );
					ctx.expect( listed.ok(),
								"resources/list failed: " + listed.transportError + " " + listed.errorMessage );
					const auto* res = listed.resultObject();
					if ( res == nullptr )
						return;
					const auto* resVal = res->find( "resources" );
					ctx.expect( resVal != nullptr && resVal->isArray(),
								"resources/list missing 'resources' array" );
					if ( resVal == nullptr || !resVal->isArray() )
						return;
					const auto& arr = resVal->asArray();
					ctx.expect( arr.size() >= spec.minResourceCount,
								"resources/list count " + std::to_string( arr.size() ) + " < minResourceCount " +
									std::to_string( spec.minResourceCount ) );
					std::set<std::string> uris;
					for ( size_t i = 0u; i < arr.size(); ++i ) {
						if ( !arr[i].isObject() )
							continue;
						const std::string uri = runner_detail::jsonStringOrEmpty( arr[i].asObject(), "uri" );
						ctx.expect( !uri.empty(), "resource entry has empty uri" );
						uris.insert( uri );
					}
					for ( const auto& req : spec.requiredResources )
						ctx.expect( uris.contains( req ), "required resource '" + req + "' missing" );

					const auto traversal = client.resourcesRead( "orra://config/../../etc/passwd", modernPrimary,
																 spec.callTimeoutMs );
					ctx.expect( traversal.transportOk && traversal.hasError && traversal.errorCode == -32602,
								"path traversal resources/read expected -32602, got code=" +
									std::to_string( traversal.errorCode ) );
				} ) );
		}

		if ( spec.verifyCompletions &&
			 ( !spec.completionResourceUriTemplate.empty() || !spec.completionPromptName.empty() ) ) {
			report.addResult( runContractCase(
				"mcp.completion_complete", spec.suiteName, TestExecutionClass::SharedCpuOnly,
				[&]( InlineCheckContext& ctx ) {
					if ( !spec.completionResourceUriTemplate.empty() ) {
						const std::string refJson =
							"{\"type\":\"ref/resource\",\"uri\":" +
							runner_detail::quoteJsonString( spec.completionResourceUriTemplate ) + "}";
						const std::string argJson =
							"{\"name\":" + runner_detail::quoteJsonString( spec.completionArgumentName ) +
							",\"value\":" + runner_detail::quoteJsonString( spec.completionArgumentPrefix ) + "}";
						const auto comp =
							client.completionComplete( refJson, argJson, modernPrimary, spec.callTimeoutMs );
						ctx.expect( comp.ok(),
									"completion/complete(resource) failed: " + comp.transportError + " " +
										comp.errorMessage );
						if ( const auto* res = comp.resultObject() ) {
							const auto* cObj = res->find( "completion" );
							ctx.expect( cObj != nullptr && cObj->isObject(), "missing 'completion' object" );
							if ( cObj != nullptr && cObj->isObject() ) {
								const auto* vals = cObj->asObject().find( "values" );
								ctx.expect( vals != nullptr && vals->isArray() && vals->asArray().size() <= 100u,
											"completion.values must be an array of <= 100 entries" );
							}
						}
					}
					if ( !spec.completionPromptName.empty() ) {
						const std::string refJson =
							"{\"type\":\"ref/prompt\",\"name\":" +
							runner_detail::quoteJsonString( spec.completionPromptName ) + "}";
						const std::string argJson =
							"{\"name\":" + runner_detail::quoteJsonString( spec.completionPromptArgName ) +
							",\"value\":" + runner_detail::quoteJsonString( spec.completionPromptArgPrefix ) + "}";
						const auto comp =
							client.completionComplete( refJson, argJson, modernPrimary, spec.callTimeoutMs );
						ctx.expect( comp.ok(),
									"completion/complete(prompt) failed: " + comp.transportError + " " +
										comp.errorMessage );
					}
				} ) );
		}

		report.addResult( runContractCase(
			"mcp.clean_shutdown_and_stderr", spec.suiteName, TestExecutionClass::SharedCpuOnly,
			[&]( InlineCheckContext& ctx ) {
				const SubprocessExitInfo exitInfo = client.close( spec.gracefulShutdownMs );
				ctx.expect( exitInfo.exited && exitInfo.exitCode == 0 && !exitInfo.crashed,
							"MCP server did not exit cleanly with code 0 (exit=" +
								std::to_string( exitInfo.exitCode ) + ", sig=" +
								std::to_string( exitInfo.terminationSignal ) + ")" );
				if ( spec.requireZeroStrayStderr ) {
					ctx.expect( client.capturedStderr().empty(),
								"MCP server emitted unexpected stderr: " +
									runner_detail::tailExcerpt( client.capturedStderr(), 512u ) );
				}
			} ) );

		if ( spec.verifyLegacyHandshake && modernPrimary ) {
			report.addResult( runContractCase(
				"mcp.legacy_initialize_handshake", spec.suiteName, TestExecutionClass::SharedCpuOnly,
				[&]( InlineCheckContext& ctx ) {
					StdioJsonRpcClient legacy{};
					std::string err;
					const bool started = legacy.start( spec.binaryPath, spec.extraArgs, procOpts, spec.framing,
													   spec.maxFrameBytes, &err );
					ctx.expect( started, "failed to start legacy MCP session: " + err );
					if ( !started )
						return;
					const auto init = legacy.initialize( spec.legacyProtocolVersion, spec.clientName,
														 spec.clientVersion, "{}", spec.handshakeTimeoutMs );
					ctx.expect( init.ok(), "legacy initialize failed: " + init.transportError + " " + init.errorMessage );
					if ( const auto* res = init.resultObject() ) {
						ctx.expect( runner_detail::jsonStringOrEmpty( *res, "protocolVersion" ) ==
										spec.legacyProtocolVersion,
									"legacy initialize protocolVersion mismatch" );
					}
					ctx.expect( legacy.sendInitializedNotification( spec.handshakeTimeoutMs ),
								"legacy notifications/initialized failed" );
					const auto tools = legacy.toolsList( false, spec.callTimeoutMs );
					ctx.expect( tools.ok(), "legacy tools/list failed: " + tools.transportError + " " + tools.errorMessage );
					const SubprocessExitInfo exitInfo = legacy.close( spec.gracefulShutdownMs );
					ctx.expect( exitInfo.exited && exitInfo.exitCode == 0,
								"legacy MCP server exit code was " + std::to_string( exitInfo.exitCode ) );
					if ( spec.requireZeroStrayStderr ) {
						ctx.expect( legacy.capturedStderr().empty(),
									"legacy MCP server emitted stray stderr: " +
										runner_detail::tailExcerpt( legacy.capturedStderr(), 512u ) );
					}
				} ) );
		}

		return report;
	}

	// ------------------------------------------------------------------------
	// 2. Unix Socket `orra-bench` Contract Suite
	// ------------------------------------------------------------------------
	[[nodiscard]] static TestSuiteReport runUnixRpcBenchContractSuite( const UnixRpcContractSpec& spec ) {
		TestSuiteReport report{};
		report.suiteName = spec.suiteName;

		UnixSocketJsonRpcClient client{};
		bool connected = false;

		report.addResult( runContractCase(
			"bench.rpc_hello", spec.suiteName, TestExecutionClass::SharedCpuOnly, [&]( InlineCheckContext& ctx ) {
				std::string err;
				connected = openUnixSession( spec, client, err );
				ctx.expect( connected, "failed to open bench Unix RPC session: " + err );
				if ( !connected )
					return;
				const auto hello =
					client.hello( spec.clientName, spec.clientKind, spec.clientVersion, spec.callTimeoutMs );
				ctx.expect( hello.ok(), "rpc.hello failed: " + hello.transportError + " " + hello.errorMessage );
				if ( !spec.expectedServerTag.empty() && hello.resultObject() != nullptr ) {
					const auto& r = *hello.resultObject();
					const std::string tag = runner_detail::jsonStringOrEmpty( r, "game" );
					const std::string srv = runner_detail::jsonStringOrEmpty( r, "server" );
					ctx.expect( tag == spec.expectedServerTag || srv == spec.expectedServerTag ||
									runner_detail::jsonBoolOrFalse( r, "bench" ),
								"rpc.hello did not report expected server tag '" + spec.expectedServerTag + "'" );
				}
			} ) );

		if ( !connected )
			return report;

		report.addResult( runContractCase(
			"bench.labs_catalog_and_schema", spec.suiteName, TestExecutionClass::SharedCpuOnly,
			[&]( InlineCheckContext& ctx ) {
				const auto resp = client.call( "bench.labs", "{}", spec.callTimeoutMs );
				ctx.expect( resp.ok(), "bench.labs failed: " + resp.transportError + " " + resp.errorMessage );
				const auto* res = resp.resultObject();
				if ( res == nullptr )
					return;
				const auto* labsVal = res->find( "labs" );
				ctx.expect( labsVal != nullptr && labsVal->isArray(), "bench.labs missing 'labs' array" );
				if ( labsVal == nullptr || !labsVal->isArray() )
					return;
				const auto& labs = labsVal->asArray();
				ctx.expect( labs.size() >= spec.minCatalogCount,
							"bench.labs count " + std::to_string( labs.size() ) + " < minCatalogCount " +
								std::to_string( spec.minCatalogCount ) );
				std::set<std::string> owners;
				for ( size_t i = 0u; i < labs.size(); ++i ) {
					if ( !labs[i].isObject() ) {
						ctx.fail( "labs[" + std::to_string( i ) + "] is not an object" );
						continue;
					}
					const auto& lab = labs[i].asObject();
					const std::string owner = runner_detail::jsonStringOrEmpty( lab, "owner" );
					const std::string title = runner_detail::jsonStringOrEmpty( lab, "title" );
					const std::string summary = runner_detail::jsonStringOrEmpty( lab, "summary" );
					const std::string module = runner_detail::jsonStringOrEmpty( lab, "module" );
					ctx.expect( !owner.empty(), "lab missing non-empty 'owner'" );
					ctx.expect( !title.empty(), "lab '" + owner + "' missing non-empty 'title'" );
					ctx.expect( !summary.empty(), "lab '" + owner + "' missing non-empty 'summary'" );
					ctx.expect( !module.empty(), "lab '" + owner + "' missing non-empty 'module'" );
					ctx.expect( owners.insert( owner ).second, "duplicate lab owner '" + owner + "'" );
				}
				for ( const auto& req : spec.requiredCatalogNames )
					ctx.expect( owners.contains( req ), "required lab owner '" + req + "' missing" );
			} ) );

		if ( spec.verifyInvalidParamError ) {
			report.addResult( runContractCase(
				"bench.invalid_param_and_unknown_method", spec.suiteName, TestExecutionClass::SharedCpuOnly,
				[&]( InlineCheckContext& ctx ) {
					const std::string method =
						spec.invalidParamMethod.empty() ? std::string( "bench.labs" ) : spec.invalidParamMethod;
					const auto invalid = client.call( method, spec.invalidParamJson, spec.callTimeoutMs );
					ctx.expect( invalid.transportOk && invalid.hasError &&
									invalid.errorCode == spec.expectedInvalidParamCode,
								method + " with invalid params expected code " +
									std::to_string( spec.expectedInvalidParamCode ) + ", got hasError=" +
									std::string( invalid.hasError ? "true" : "false" ) +
									" code=" + std::to_string( invalid.errorCode ) );

					const auto unknown = client.call( "bench.__no_such_method__", "{}", spec.callTimeoutMs );
					ctx.expect( unknown.transportOk && unknown.hasError && unknown.errorCode == -32601,
								"unknown bench method expected -32601, got code=" +
									std::to_string( unknown.errorCode ) );
				} ) );
		}

		runCustomUnixProbes( client, spec, report );
		client.close( spec.quitMethod, spec.gracefulShutdownMs );
		return report;
	}

	// ------------------------------------------------------------------------
	// 3. Unix Socket `orra-stage` Contract Suite (C++20 replacement for stage-check.py)
	// ------------------------------------------------------------------------
	[[nodiscard]] static TestSuiteReport runUnixRpcStageContractSuite( const UnixRpcContractSpec& spec ) {
		TestSuiteReport report{};
		report.suiteName = spec.suiteName;

		UnixSocketJsonRpcClient client{};
		bool connected = false;

		report.addResult( runContractCase(
			"stage.rpc_hello", spec.suiteName, TestExecutionClass::SharedCpuOnly, [&]( InlineCheckContext& ctx ) {
				std::string err;
				connected = openUnixSession( spec, client, err );
				ctx.expect( connected, "failed to open stage Unix RPC session: " + err );
				if ( !connected )
					return;
				const auto hello =
					client.hello( spec.clientName, spec.clientKind, spec.clientVersion, spec.callTimeoutMs );
				ctx.expect( hello.ok(), "rpc.hello failed: " + hello.transportError + " " + hello.errorMessage );
				if ( !spec.expectedServerTag.empty() && hello.resultObject() != nullptr ) {
					const auto& r = *hello.resultObject();
					const std::string tag = runner_detail::jsonStringOrEmpty( r, "game" );
					const std::string srv = runner_detail::jsonStringOrEmpty( r, "server" );
					ctx.expect( tag == spec.expectedServerTag || srv == spec.expectedServerTag ||
									runner_detail::jsonBoolOrFalse( r, "stage" ),
								"rpc.hello did not report expected server tag '" + spec.expectedServerTag + "'" );
				}
			} ) );

		if ( !connected )
			return report;

		report.addResult( runContractCase(
			"stage.kinds_catalog", spec.suiteName, TestExecutionClass::SharedCpuOnly,
			[&]( InlineCheckContext& ctx ) {
				const auto resp = client.call( "stage.kinds", "{}", spec.callTimeoutMs );
				ctx.expect( resp.ok(), "stage.kinds failed: " + resp.transportError + " " + resp.errorMessage );
				const auto* res = resp.resultObject();
				if ( res == nullptr )
					return;
				if ( const auto* faults = res->find( "faults" ); faults != nullptr && faults->isArray() )
					ctx.expect( faults->asArray().empty(), "stage.kinds reported non-empty faults" );
				const auto* kindsVal = res->find( "kinds" );
				ctx.expect( kindsVal != nullptr && kindsVal->isArray(), "stage.kinds missing 'kinds' array" );
				if ( kindsVal == nullptr || !kindsVal->isArray() )
					return;
				const auto& kinds = kindsVal->asArray();
				ctx.expect( kinds.size() >= spec.minCatalogCount,
							"stage.kinds count " + std::to_string( kinds.size() ) + " < minCatalogCount " +
								std::to_string( spec.minCatalogCount ) );
				std::set<std::string> kindIds;
				for ( size_t i = 0u; i < kinds.size(); ++i ) {
					if ( !kinds[i].isObject() )
						continue;
					const auto& k = kinds[i].asObject();
					const std::string id = runner_detail::jsonStringOrEmpty( k, "kind" );
					ctx.expect( !id.empty(), "stage kind entry has empty 'kind'" );
					ctx.expect( kindIds.insert( id ).second, "duplicate stage kind '" + id + "'" );
					ctx.expect( !k.contains( "fault" ) || k.find( "fault" )->isNull() ||
									( k.find( "fault" )->isString() && k.find( "fault" )->asString().empty() ),
								"stage kind '" + id + "' reported a schema fault" );
					const auto* rules = k.find( "rules" );
					ctx.expect( rules != nullptr && rules->isObject(),
								"stage kind '" + id + "' missing 'rules' schema object" );
				}
				for ( const auto& req : spec.requiredCatalogNames )
					ctx.expect( kindIds.contains( req ), "required stage kind '" + req + "' missing" );

				if ( spec.minParamCount > 0u ) {
					std::set<std::string> paramNames;
					if ( const auto* paramsObj = res->find( "params" ); paramsObj != nullptr && paramsObj->isObject() ) {
						if ( const auto* showObj = paramsObj->asObject().find( "show" );
							 showObj != nullptr && showObj->isObject() ) {
							if ( const auto* groups = showObj->asObject().find( "groups" );
								 groups != nullptr && groups->isArray() ) {
								for ( size_t g = 0u; g < groups->asArray().size(); ++g ) {
									if ( !groups->asArray()[g].isObject() )
										continue;
									const auto* gParams = groups->asArray()[g].asObject().find( "params" );
									if ( gParams == nullptr || !gParams->isArray() )
										continue;
									for ( size_t p = 0u; p < gParams->asArray().size(); ++p ) {
										if ( gParams->asArray()[p].isObject() ) {
											const std::string pn = runner_detail::jsonStringOrEmpty(
												gParams->asArray()[p].asObject(), "name" );
											if ( !pn.empty() )
												paramNames.insert( pn );
										}
									}
								}
							}
						}
					}
					ctx.expect( paramNames.size() >= spec.minParamCount,
								"stage.kinds show param count " + std::to_string( paramNames.size() ) +
									" < minParamCount " + std::to_string( spec.minParamCount ) );
				}
			} ) );

		report.addResult( runContractCase(
			"stage.perform_and_determinism", spec.suiteName, TestExecutionClass::SharedCpuOnly,
			[&]( InlineCheckContext& ctx ) {
				std::string docJson;
				if ( !spec.optionalStageDocumentPath.empty() ) {
					auto loaded = engine::core::parseConfigFile( spec.optionalStageDocumentPath );
					ctx.expect( static_cast<bool>( loaded ),
								"failed to load stage document '" + spec.optionalStageDocumentPath.string() + "'" );
					if ( !loaded )
						return;
					docJson = runner_detail::serializeConfigValue( loaded.value() );
				} else {
					docJson = R"({"seconds":1,"rate":30,"items":[)"
							  R"({"id":"rail","kind":"camera.rail","name":"Rail","values":{"knots":[{"positionCm":[0,0,150]},{"positionCm":[300,0,150]}]}},)"
							  R"({"id":"cam","kind":"camera.camera","name":"Cam","values":{"rail":"rail","speedCmPerSec":100}},)"
							  R"({"id":"key","kind":"light.light","name":"Key","values":{"rigKind":"StaticFixture","emitterTech":"LedSolidState","baseLuminousFluxLm":4000}})"
							  R"(]})";
				}
				const std::string reqParams = "{\"document\":" + docJson + "}";
				const auto first = client.call( "stage.perform", reqParams, spec.callTimeoutMs );
				ctx.expect( first.ok(), "stage.perform failed: " + first.transportError + " " + first.errorMessage );
				const auto* firstObj = first.resultObject();
				if ( firstObj == nullptr )
					return;
				if ( const auto* faults = firstObj->find( "faults" ); faults != nullptr && faults->isArray() )
					ctx.expect( faults->asArray().empty(), "baseline stage.perform reported unexpected faults" );
				const auto* framesV = firstObj->find( "frames" );
				ctx.expect( framesV != nullptr && framesV->isNumber() && framesV->asNumber() > 0.0,
							"stage.perform returned non-positive frames" );

				if ( spec.verifyDeterminism ) {
					const auto second = client.call( "stage.perform", reqParams, spec.callTimeoutMs );
					ctx.expect( second.ok(), "second stage.perform failed: " + second.transportError );
					if ( second.resultValue() != nullptr && first.resultValue() != nullptr ) {
						ctx.expect( runner_detail::configValuesEqual( *first.resultValue(), *second.resultValue() ),
									"stage.perform is non-deterministic across identical invocations" );
					}
				}
			} ) );

		report.addResult( runContractCase(
			"stage.invalid_item_fault_rejection", spec.suiteName, TestExecutionClass::SharedCpuOnly,
			[&]( InlineCheckContext& ctx ) {
				const std::string badParams =
					R"({"document":{"seconds":1,"rate":30,"items":[)"
					R"({"id":"ghost","kind":"__orra_ghost__.item","name":"","values":{}})"
					R"(]}})";
				const auto resp = client.call( "stage.perform", badParams, spec.callTimeoutMs );
				ctx.expect( resp.ok(), "stage.perform(invalid item) transport/rpc failed: " + resp.transportError );
				const auto* res = resp.resultObject();
				if ( res == nullptr )
					return;
				const auto* faults = res->find( "faults" );
				ctx.expect( faults != nullptr && faults->isArray() && !faults->asArray().empty(),
							"invalid stage item must report at least one fault" );
				if ( const auto* things = res->find( "things" ); things != nullptr && things->isObject() ) {
					ctx.expect( !things->asObject().contains( "ghost" ),
								"invalid stage item 'ghost' must be excluded from 'things'" );
				}
			} ) );

		if ( spec.verifyWcagSafetyGate ) {
			report.addResult( runContractCase(
				"stage.wcag_2_3_1_photosensitive_safety_gate", spec.suiteName, TestExecutionClass::SharedCpuOnly,
				[&]( InlineCheckContext& ctx ) {
					// 1. Deliberate >3 Hz luminance flash violation (5 Hz oscillation at 0.1 s step intervals).
					std::ostringstream keysJson;
					keysJson.imbue( std::locale::classic() );
					keysJson << '[';
					const double flashHz = std::max( 5.0, spec.wcagFlashHzThreshold + 2.0 );
					const double halfPeriod = 0.5 / flashHz;
					const int steps = static_cast<int>( std::floor( 2.0 / halfPeriod ) ) + 1;
					for ( int i = 0; i < steps; ++i ) {
						if ( i > 0 )
							keysJson << ',';
						const double t = std::round( static_cast<double>( i ) * halfPeriod * 1000.0 ) / 1000.0;
						keysJson << "{\"domain\":" << runner_detail::formatJsonDouble( t )
								 << ",\"value\":" << ( ( i % 2 ) != 0 ? "1.0" : "0.0" ) << '}';
					}
					keysJson << ']';

					const std::string flashParams =
						"{\"document\":{\"seconds\":2,\"rate\":30,\"items\":["
						"{\"id\":\"flasher\",\"kind\":\"light.light\",\"name\":\"Unsafe Flasher\",\"values\":{"
						"\"rigKind\":\"StaticFixture\",\"emitterTech\":\"LedSolidState\",\"groupId\":\"Key\","
						"\"baseLuminousFluxLm\":8000,\"baseIntensityScalar\":1.0}},"
						"{\"id\":\"flash_lane\",\"kind\":\"light.lane\",\"name\":\"\",\"values\":{"
						"\"targetRigId\":\"flasher\",\"param\":\"IntensityScalar\",\"driver\":\"ElapsedTimeSec\","
						"\"interp\":\"Step\",\"keys\":" +
						keysJson.str() + "}}]}}";

					const auto flashResp = client.call( "stage.perform", flashParams, spec.callTimeoutMs );
					ctx.expect( flashResp.ok(),
								"WCAG flash probe failed: " + flashResp.transportError + " " + flashResp.errorMessage );
					if ( const auto* res = flashResp.resultObject() ) {
						bool foundFlashFault = false;
						if ( const auto* faults = res->find( "faults" ); faults != nullptr && faults->isArray() ) {
							for ( size_t i = 0u; i < faults->asArray().size(); ++i ) {
								if ( !faults->asArray()[i].isObject() )
									continue;
								const auto& f = faults->asArray()[i].asObject();
								const std::string item = runner_detail::jsonStringOrEmpty( f, "item" );
								const std::string path = runner_detail::jsonStringOrEmpty( f, "path" );
								const std::string msg = runner_detail::jsonStringOrEmpty( f, "message" );
								if ( item == "flasher" && path == "safety.wcag_flash" &&
									 msg.find( "WCAG 2.3.1" ) != std::string::npos ) {
									foundFlashFault = true;
								}
							}
						}
						ctx.expect( foundFlashFault,
									"WCAG 2.3.1 / ITU-R BT.1702 >3 Hz luminance flash fixture did not emit "
									"(flasher, safety.wcag_flash) fault" );

						bool foundFlashEvent = false;
						if ( const auto* events = res->find( "events" ); events != nullptr && events->isArray() ) {
							for ( size_t i = 0u; i < events->asArray().size(); ++i ) {
								if ( !events->asArray()[i].isObject() )
									continue;
								const auto& e = events->asArray()[i].asObject();
								if ( runner_detail::jsonStringOrEmpty( e, "kind" ) == "safety" &&
									 runner_detail::jsonStringOrEmpty( e, "thing" ) == "flasher" &&
									 runner_detail::jsonStringOrEmpty( e, "text" ) == "wcag_flash" ) {
									foundFlashEvent = true;
								}
							}
						}
						ctx.expect( foundFlashEvent,
									"WCAG flash fixture did not emit safety event for 'flasher'" );
					}

					// 2. Deliberate >3 Hz strobe + reduced-motion camera roll & FOV-warp comfort fixture.
					const std::string comfortParams =
						R"({"document":{"seconds":2,"rate":30,"items":[)"
						R"({"id":"safety_rm","kind":"show.safety","name":"","values":{"reducedMotionEnabled":1}},)"
						R"({"id":"strober","kind":"light.light","name":"Fast Strobe","values":{"rigKind":"StaticFixture","emitterTech":"LedSolidState"}},)"
						R"({"id":"strobe_lane","kind":"light.lane","name":"","values":{"targetRigId":"strober","param":"StrobeRateHz","driver":"ElapsedTimeSec","keys":[{"domain":0,"value":8.0},{"domain":2,"value":8.0}]}},)"
						R"({"id":"srail","kind":"camera.rail","name":"","values":{"knots":[{"positionCm":[0,0,150]},{"positionCm":[300,0,150]}]}},)"
						R"({"id":"shaky","kind":"camera.camera","name":"","values":{"rail":"srail","speedCmPerSec":100}},)"
						R"({"id":"roll_lane","kind":"camera.lane","name":"","values":{"camera":"shaky","param":"DutchRollDeg","driverDomain":"ElapsedTimeSec","keys":[{"domain":0,"value":0},{"domain":1,"value":12},{"domain":2,"value":12}]}},)"
						R"({"id":"fov_lane","kind":"camera.lane","name":"","values":{"camera":"shaky","param":"FocalLengthMm","driverDomain":"ElapsedTimeSec","keys":[{"domain":0,"value":24},{"domain":1,"value":70},{"domain":2,"value":70}]}})"
						R"(]}})";

					const auto comfortResp = client.call( "stage.perform", comfortParams, spec.callTimeoutMs );
					ctx.expect( comfortResp.ok(), "WCAG strobe/comfort probe failed: " + comfortResp.transportError +
													  " " + comfortResp.errorMessage );
					if ( const auto* res = comfortResp.resultObject() ) {
						bool hasStrobe = false;
						bool hasRoll = false;
						bool hasFov = false;
						if ( const auto* faults = res->find( "faults" ); faults != nullptr && faults->isArray() ) {
							for ( size_t i = 0u; i < faults->asArray().size(); ++i ) {
								if ( !faults->asArray()[i].isObject() )
									continue;
								const auto& f = faults->asArray()[i].asObject();
								const std::string item = runner_detail::jsonStringOrEmpty( f, "item" );
								const std::string path = runner_detail::jsonStringOrEmpty( f, "path" );
								if ( item == "strober" && path == "safety.strobe_rate" )
									hasStrobe = true;
								if ( item == "shaky" && path == "safety.camera_roll" )
									hasRoll = true;
								if ( item == "shaky" && path == "safety.fov_warp" )
									hasFov = true;
							}
						}
						ctx.expect( hasStrobe, "strobe >3 Hz fixture missing (strober, safety.strobe_rate) fault" );
						ctx.expect( hasRoll, "reduced-motion roll fixture missing (shaky, safety.camera_roll) fault" );
						ctx.expect( hasFov, "reduced-motion FOV fixture missing (shaky, safety.fov_warp) fault" );
					}
				} ) );
		}

		runCustomUnixProbes( client, spec, report );
		client.close( spec.quitMethod, spec.gracefulShutdownMs );
		return report;
	}

	// ------------------------------------------------------------------------
	// 4. Unix Socket `orra-bind` Contract Suite (C++20 replacement for bind-check.py)
	// ------------------------------------------------------------------------
	[[nodiscard]] static TestSuiteReport runUnixRpcBindContractSuite( const UnixRpcContractSpec& spec ) {
		TestSuiteReport report{};
		report.suiteName = spec.suiteName;

		UnixSocketJsonRpcClient client{};
		bool connected = false;
		std::vector<std::string> discoveredIds;

		report.addResult( runContractCase(
			"bind.rpc_hello_and_list", spec.suiteName, TestExecutionClass::SharedCpuOnly,
			[&]( InlineCheckContext& ctx ) {
				std::string err;
				connected = openUnixSession( spec, client, err );
				ctx.expect( connected, "failed to open bind Unix RPC session: " + err );
				if ( !connected )
					return;
				const auto hello =
					client.hello( spec.clientName, spec.clientKind, spec.clientVersion, spec.callTimeoutMs );
				ctx.expect( hello.ok(), "rpc.hello failed: " + hello.transportError + " " + hello.errorMessage );
				if ( !spec.expectedServerTag.empty() && hello.resultObject() != nullptr ) {
					const auto& r = *hello.resultObject();
					const std::string tag = runner_detail::jsonStringOrEmpty( r, "game" );
					const std::string srv = runner_detail::jsonStringOrEmpty( r, "server" );
					ctx.expect( tag == spec.expectedServerTag || srv == spec.expectedServerTag ||
									runner_detail::jsonBoolOrFalse( r, "bind" ),
								"rpc.hello did not report expected server tag '" + spec.expectedServerTag + "'" );
				}

				const auto listed = client.call( "bind.list", "{}", spec.callTimeoutMs );
				ctx.expect( listed.ok(), "bind.list failed: " + listed.transportError + " " + listed.errorMessage );
				const auto* res = listed.resultObject();
				if ( res == nullptr )
					return;
				if ( const auto* missing = res->find( "missing" ); missing != nullptr && missing->isArray() )
					ctx.expect( missing->asArray().empty(), "bind.list reported unbuilt/missing bindings" );
				const auto* bindings = res->find( "bindings" );
				ctx.expect( bindings != nullptr && bindings->isArray(), "bind.list missing 'bindings' array" );
				if ( bindings == nullptr || !bindings->isArray() )
					return;
				const auto& arr = bindings->asArray();
				ctx.expect( arr.size() >= spec.minCatalogCount,
							"bind.list count " + std::to_string( arr.size() ) + " < minCatalogCount " +
								std::to_string( spec.minCatalogCount ) );
				std::set<std::string> seen;
				for ( size_t i = 0u; i < arr.size(); ++i ) {
					if ( !arr[i].isObject() )
						continue;
					const auto& card = arr[i].asObject();
					const std::string id = runner_detail::jsonStringOrEmpty( card, "id" );
					ctx.expect( !id.empty(), "binding card has empty id" );
					ctx.expect( seen.insert( id ).second, "duplicate binding id '" + id + "'" );
					ctx.expect( !card.contains( "fault" ), "binding '" + id + "' carries a fault" );
					discoveredIds.push_back( id );
				}
				for ( const auto& req : spec.requiredCatalogNames )
					ctx.expect( seen.contains( req ), "required binding '" + req + "' missing" );
			} ) );

		if ( !connected )
			return report;

		report.addResult( runContractCase(
			"bind.describe_run_determinism_and_rejection", spec.suiteName, TestExecutionClass::SharedCpuOnly,
			[&]( InlineCheckContext& ctx ) {
				const size_t limit = std::min<size_t>( discoveredIds.size(), 8u );
				for ( size_t i = 0u; i < limit; ++i ) {
					const std::string& id = discoveredIds[i];
					const std::string idParam = "{\"id\":" + runner_detail::quoteJsonString( id ) + "}";
					const auto desc = client.call( "bind.describe", idParam, spec.callTimeoutMs );
					ctx.expect( desc.ok(), "bind.describe('" + id + "') failed: " + desc.errorMessage );

					const auto t0 = runner_detail::SteadyClock::now();
					const auto run1 = client.call( "bind.run", idParam, spec.callTimeoutMs );
					const double tookMs = runner_detail::elapsedMs( t0, runner_detail::SteadyClock::now() );
					if ( run1.hasError && run1.errorMessage.find( "no GPU" ) != std::string::npos )
						continue;
					ctx.expect( run1.ok(), "bind.run('" + id + "') failed: " + run1.errorMessage );
					ctx.expect( tookMs <= static_cast<double>( spec.maxSingleRunMs ),
								"bind.run('" + id + "') exceeded latency budget (" + std::to_string( tookMs ) +
									" ms > " + std::to_string( spec.maxSingleRunMs ) + " ms)" );

					if ( spec.verifyDeterminism && run1.resultValue() != nullptr ) {
						const auto run2 = client.call( "bind.run", idParam, spec.callTimeoutMs );
						ctx.expect( run2.ok(), "second bind.run('" + id + "') failed" );
						if ( run2.resultValue() != nullptr ) {
							ctx.expect( runner_detail::configValuesEqual( *run1.resultValue(), *run2.resultValue() ),
										"bind.run('" + id + "') gave non-deterministic output" );
						}
					}

					const std::string badInput = "{\"id\":" + runner_detail::quoteJsonString( id ) +
												 ",\"input\":{\"__orra_unknown_input__\":1}}";
					const auto rejected = client.call( "bind.run", badInput, spec.callTimeoutMs );
					ctx.expect( rejected.transportOk && rejected.hasError,
								"bind.run('" + id + "') accepted unknown input key" );
				}

				const auto missing =
					client.call( "bind.run", "{\"id\":\"__orra_nowhere__/Nothing\"}", spec.callTimeoutMs );
				ctx.expect( missing.transportOk && missing.hasError,
							"bind.run for unknown binding id must return error" );
			} ) );

		runCustomUnixProbes( client, spec, report );
		client.close( spec.quitMethod, spec.gracefulShutdownMs );
		return report;
	}

	// ------------------------------------------------------------------------
	// 5. CLI Black-Box Contract Suite (C++20 replacement for test_orra_cli.py)
	// ------------------------------------------------------------------------
	[[nodiscard]] static TestSuiteReport runCliContractSuite( const CliContractSpec& spec ) {
		TestSuiteReport report{};
		report.suiteName = spec.suiteName;

		std::vector<CliSubcommandProbe> probes = spec.probes;
		if ( probes.empty() ) {
			CliSubcommandProbe versionProbe{};
			versionProbe.caseName = "cli.version";
			versionProbe.args = { "--version" };
			versionProbe.expectedExitCode = 0;
			versionProbe.expectStrictJson = false;
			probes.push_back( std::move( versionProbe ) );
		}

		for ( const auto& probe : probes ) {
			const std::string caseName = probe.caseName.empty() ? std::string( "cli.probe" ) : probe.caseName;
			report.addResult( runContractCase(
				caseName, spec.suiteName, TestExecutionClass::SharedCpuOnly, [&]( InlineCheckContext& ctx ) {
					std::vector<std::string> argv = spec.commandPrefix;
					argv.push_back( spec.executablePath.string() );
					for ( const auto& a : probe.args )
						argv.push_back( a );

					SubprocessOptions opts{};
					opts.workingDir = spec.workingDir;
					opts.passJobFd = false;
					opts.timeoutMs = spec.defaultTimeoutMs;
					opts.gracefulShutdownMs = spec.gracefulShutdownMs;

					const SubprocessResult proc = SubprocessHarness::run( argv, opts );
					ctx.logOut << runner_detail::tailExcerpt( proc.stdoutData, 4096u );
					ctx.logErr << runner_detail::tailExcerpt( proc.stderrData, 4096u );

					ctx.expect( proc.spawned, "failed to spawn CLI command: " + proc.spawnError );
					if ( !proc.spawned )
						return;
					ctx.expect( !proc.timedOut, "CLI subcommand timed out after " +
													std::to_string( opts.timeoutMs ) + " ms" );
					ctx.expect( !proc.crashed, "CLI subcommand crashed with signal " +
												   std::to_string( proc.terminationSignal ) );
					ctx.expect( proc.exitCode == probe.expectedExitCode,
								"expected exit code " + std::to_string( probe.expectedExitCode ) + ", got " +
									std::to_string( proc.exitCode ) );

					const uint32_t budgetMs =
						probe.maxLatencyMs > 0u ? probe.maxLatencyMs : spec.maxSubcommandLatencyMs;
					ctx.expect( proc.durationMs <= static_cast<double>( budgetMs ),
								"CLI subcommand exceeded latency budget (" + std::to_string( proc.durationMs ) +
									" ms > " + std::to_string( budgetMs ) + " ms)" );

					for ( const auto& sub : probe.expectedStdoutSubstrings ) {
						ctx.expect( proc.stdoutData.find( sub ) != std::string::npos,
									"CLI stdout missing expected substring '" + sub + "'" );
					}
					for ( const auto& sub : probe.expectedStderrSubstrings ) {
						ctx.expect( proc.stderrData.find( sub ) != std::string::npos,
									"CLI stderr missing expected substring '" + sub + "'" );
					}

					if ( probe.expectStrictJson && spec.verifyStrictJson ) {
						auto parsed = engine::core::parseConfigJson( proc.stdoutData, caseName );
						ctx.expect( static_cast<bool>( parsed ),
									"CLI stdout failed strict RFC 8259 JSON parse: " +
										( parsed ? std::string{} : parsed.error().format() ) );
						if ( parsed && parsed.value().isObject() ) {
							const auto& obj = parsed.value().asObject();
							if ( probe.expectedOkField.has_value() ) {
								const auto* okVal = obj.find( "ok" );
								ctx.expect( okVal != nullptr && okVal->isBool() &&
												okVal->asBool() == *probe.expectedOkField,
											"CLI JSON 'ok' field mismatch" );
							}
							if ( probe.requireDiagnosticsSchema )
								validateDiagnosticsArraySchema( obj, ctx );
							for ( const auto& key : probe.requiredJsonKeys ) {
								ctx.expect( obj.contains( key ),
											"CLI JSON missing required key '" + key + "'" );
							}
						} else if ( parsed ) {
							ctx.fail( "CLI JSON root value must be an object" );
						}
					}
				} ) );
		}

		if ( spec.verifyNegativeErrorPaths ) {
			report.addResult( runContractCase(
				"cli.negative_unknown_subcommand", spec.suiteName, TestExecutionClass::SharedCpuOnly,
				[&]( InlineCheckContext& ctx ) {
					std::vector<std::string> argv = spec.commandPrefix;
					argv.push_back( spec.executablePath.string() );
					argv.emplace_back( "__orra_nonexistent_subcommand__" );

					SubprocessOptions opts{};
					opts.workingDir = spec.workingDir;
					opts.passJobFd = false;
					opts.timeoutMs = spec.defaultTimeoutMs;
					opts.gracefulShutdownMs = spec.gracefulShutdownMs;

					const SubprocessResult proc = SubprocessHarness::run( argv, opts );
					ctx.expect( proc.spawned, "failed to spawn CLI negative probe: " + proc.spawnError );
					if ( !proc.spawned )
						return;
					ctx.expect( !proc.timedOut && !proc.crashed,
								"CLI negative probe timed out or crashed unexpectedly" );
					ctx.expect( proc.exitCode != 0, "unknown CLI subcommand must return non-zero exit code" );
				} ) );
		}

		return report;
	}

private:
	static void runCustomUnixProbes( UnixSocketJsonRpcClient& client, const UnixRpcContractSpec& spec,
									 TestSuiteReport& report ) {
		for ( const auto& probe : spec.customProbes ) {
			const std::string name = probe.caseName.empty() ? ( "rpc." + probe.method ) : probe.caseName;
			report.addResult( runContractCase(
				name, spec.suiteName, TestExecutionClass::SharedCpuOnly, [&]( InlineCheckContext& ctx ) {
					const auto resp = client.call( probe.method, probe.paramsJson, spec.callTimeoutMs );
					ctx.expect( resp.transportOk, "Unix RPC transport failed: " + resp.transportError );
					if ( !resp.transportOk )
						return;
					if ( probe.expectError ) {
						ctx.expect( resp.hasError, "expected JSON-RPC error for '" + probe.method + "'" );
						if ( probe.expectedErrorCode.has_value() ) {
							ctx.expect( resp.errorCode == *probe.expectedErrorCode,
										"expected error code " + std::to_string( *probe.expectedErrorCode ) +
											", got " + std::to_string( resp.errorCode ) );
						}
						if ( !probe.expectedErrorSubstring.empty() ) {
							ctx.expect( resp.errorMessage.find( probe.expectedErrorSubstring ) != std::string::npos,
										"error message '" + resp.errorMessage + "' missing '" +
											probe.expectedErrorSubstring + "'" );
						}
					} else {
						ctx.expect( resp.ok(), "Unix RPC '" + probe.method + "' failed: " + resp.errorMessage );
						if ( const auto* resObj = resp.resultObject() ) {
							for ( const auto& key : probe.requiredResultKeys ) {
								ctx.expect( resObj->contains( key ),
											"result of '" + probe.method + "' missing key '" + key + "'" );
							}
						}
					}
				} ) );
		}
	}
};

// ============================================================================
// Native Test Orchestrator (`OrraTestRunner`)
// Honors `ExclusiveGpuOrBuild` (strictly 1 at a time, alone) vs
// `SharedCpuOnly` (bounded thread pool, never overlapping with Exclusive).
// ============================================================================

struct RunFilter {
	std::string includeRegex{};
	std::string excludeRegex{};
	std::string suiteFilter{};
	std::optional<TestExecutionClass> classFilter{};
	bool recordFilteredAsSkipped = false;
};

class OrraTestRunner {
	struct ScheduledEntry {
		enum class EntryKind : uint8_t {
			SingleTestCase,
			ContractSuite,
		};
		EntryKind kind = EntryKind::SingleTestCase;
		std::string name{};
		std::string suite{};
		TestExecutionClass executionClass = TestExecutionClass::SharedCpuOnly;
		TestCaseSpec testSpec{};
		std::function<TestSuiteReport()> suiteRunner{};
	};

	OrraTestRunnerConfig config_{};
	std::vector<ScheduledEntry> entries_{};

	[[nodiscard]] TestCaseResult executeSingleTestCase( const TestCaseSpec& spec ) const {
		TestCaseResult res{};
		res.name = spec.name;
		res.suite = spec.suite;
		res.executionClass = spec.executionClass;

		if ( spec.kind == TestCaseKind::InlineCallback ) {
			InlineCheckContext ctx{};
			const auto t0 = runner_detail::SteadyClock::now();
			try {
				if ( spec.callback )
					spec.callback( ctx );
				else
					ctx.fail( "inline test case has empty callback" );
			} catch ( const std::exception& ex ) {
				ctx.fail( std::string( "unhandled exception: " ) + ex.what() );
			} catch ( ... ) {
				ctx.fail( "unhandled unknown exception" );
			}
			res.durationMs = runner_detail::elapsedMs( t0, runner_detail::SteadyClock::now() );
			res.stdoutTail = runner_detail::tailExcerpt( ctx.logOut.str(), config_.tailExcerptBytes );
			res.stderrTail = runner_detail::tailExcerpt( ctx.logErr.str(), config_.tailExcerptBytes );
			res.assertionFailures = std::move( ctx.failures );
			if ( ctx.skipped ) {
				res.outcome = TestCaseOutcome::Skipped;
				if ( !ctx.skipReason.empty() )
					res.assertionFailures.push_back( ctx.skipReason );
			} else if ( res.assertionFailures.empty() ) {
				res.outcome = TestCaseOutcome::Passed;
				res.exitCode = 0;
			} else {
				res.outcome = TestCaseOutcome::Failed;
				res.exitCode = 1;
			}
			return res;
		}

		SubprocessOptions opts{};
		opts.workingDir = spec.workingDir;
		opts.envOverrides = spec.envOverrides;
		opts.envUnset = spec.envUnset;
		opts.passJobFd = spec.passJobFd || !config_.stripJobFdByDefault;
		opts.timeoutMs = spec.timeoutMs > 0u ? spec.timeoutMs : config_.defaultTimeoutMs;
		opts.gracefulShutdownMs = config_.gracefulShutdownMs;
		opts.maxStdoutBytes = config_.maxStdoutCaptureBytes;
		opts.maxStderrBytes = config_.maxStderrCaptureBytes;

		const SubprocessResult proc = SubprocessHarness::run( spec.command, opts );
		res.durationMs = proc.durationMs;
		res.exitCode = proc.exitCode;
		res.terminationSignal = proc.terminationSignal;
		res.timedOut = proc.timedOut;
		res.crashed = proc.crashed;
		res.stdoutTail = runner_detail::tailExcerpt( proc.stdoutData, config_.tailExcerptBytes );
		res.stderrTail = runner_detail::tailExcerpt( proc.stderrData, config_.tailExcerptBytes );

		if ( !proc.spawned ) {
			res.outcome = TestCaseOutcome::Failed;
			res.assertionFailures.push_back( "failed to spawn test binary: " + proc.spawnError );
			return res;
		}
		if ( proc.timedOut ) {
			res.outcome = TestCaseOutcome::TimedOut;
			res.assertionFailures.push_back( "timed out after " + std::to_string( opts.timeoutMs ) + " ms" );
			return res;
		}
		if ( proc.crashed ) {
			res.outcome = TestCaseOutcome::Crashed;
			res.assertionFailures.push_back( "terminated by signal " + std::to_string( proc.terminationSignal ) );
			return res;
		}
		if ( proc.exitCode != spec.expectedExitCode ) {
			res.assertionFailures.push_back( "expected exit code " + std::to_string( spec.expectedExitCode ) +
											 ", got " + std::to_string( proc.exitCode ) );
		}
		for ( const auto& sub : spec.expectedStdoutSubstrings ) {
			if ( proc.stdoutData.find( sub ) == std::string::npos )
				res.assertionFailures.push_back( "stdout missing expected substring '" + sub + "'" );
		}
		for ( const auto& bad : spec.forbiddenStderrSubstrings ) {
			if ( proc.stderrData.find( bad ) != std::string::npos )
				res.assertionFailures.push_back( "stderr contained forbidden substring '" + bad + "'" );
		}

		res.outcome = res.assertionFailures.empty() ? TestCaseOutcome::Passed : TestCaseOutcome::Failed;
		return res;
	}

	[[nodiscard]] std::vector<TestCaseResult> executeEntry( const ScheduledEntry& entry ) const {
		if ( entry.kind == ScheduledEntry::EntryKind::SingleTestCase )
			return { executeSingleTestCase( entry.testSpec ) };
		TestSuiteReport sub = entry.suiteRunner();
		for ( auto& tc : sub.results )
			tc.executionClass = entry.executionClass;
		return std::move( sub.results );
	}

public:
	explicit OrraTestRunner( OrraTestRunnerConfig config = {} ) : config_( std::move( config ) ) {}

	[[nodiscard]] const OrraTestRunnerConfig& config() const noexcept { return config_; }
	void setConfig( OrraTestRunnerConfig config ) { config_ = std::move( config ); }
	[[nodiscard]] size_t registeredCount() const noexcept { return entries_.size(); }
	void clear() { entries_.clear(); }

	void addTest( TestCaseSpec spec ) {
		ScheduledEntry entry{};
		entry.kind = ScheduledEntry::EntryKind::SingleTestCase;
		entry.name = spec.name;
		entry.suite = spec.suite;
		entry.executionClass = spec.executionClass;
		entry.testSpec = std::move( spec );
		entries_.push_back( std::move( entry ) );
	}

	void addNativeBinaryTest( std::string name, std::string suite, std::vector<std::string> argv,
							  TestExecutionClass execClass = TestExecutionClass::SharedCpuOnly,
							  uint32_t timeoutMs = 0u ) {
		addTest( TestCaseSpec::binary( std::move( name ), std::move( suite ), std::move( argv ), execClass,
									   timeoutMs ) );
	}

	void addInlineTest( std::string name, std::string suite, std::function<void( InlineCheckContext& )> fn,
						TestExecutionClass execClass = TestExecutionClass::SharedCpuOnly ) {
		addTest( TestCaseSpec::inlineCheck( std::move( name ), std::move( suite ), std::move( fn ), execClass ) );
	}

	void addMcpContractSuite( McpContractSpec spec,
							  TestExecutionClass execClass = TestExecutionClass::SharedCpuOnly ) {
		ScheduledEntry entry{};
		entry.kind = ScheduledEntry::EntryKind::ContractSuite;
		entry.name = "mcp_contract_suite";
		entry.suite = spec.suiteName;
		entry.executionClass = execClass;
		entry.suiteRunner = [s = std::move( spec )]() { return ContractSuiteLibrary::runMcpContractSuite( s ); };
		entries_.push_back( std::move( entry ) );
	}

	void addUnixRpcBenchContractSuite( UnixRpcContractSpec spec,
									   TestExecutionClass execClass = TestExecutionClass::SharedCpuOnly ) {
		ScheduledEntry entry{};
		entry.kind = ScheduledEntry::EntryKind::ContractSuite;
		entry.name = "bench_contract_suite";
		entry.suite = spec.suiteName;
		entry.executionClass = execClass;
		entry.suiteRunner = [s = std::move( spec )]() {
			return ContractSuiteLibrary::runUnixRpcBenchContractSuite( s );
		};
		entries_.push_back( std::move( entry ) );
	}

	void addUnixRpcStageContractSuite( UnixRpcContractSpec spec,
									   TestExecutionClass execClass = TestExecutionClass::SharedCpuOnly ) {
		ScheduledEntry entry{};
		entry.kind = ScheduledEntry::EntryKind::ContractSuite;
		entry.name = "stage_contract_suite";
		entry.suite = spec.suiteName;
		entry.executionClass = execClass;
		entry.suiteRunner = [s = std::move( spec )]() {
			return ContractSuiteLibrary::runUnixRpcStageContractSuite( s );
		};
		entries_.push_back( std::move( entry ) );
	}

	void addUnixRpcBindContractSuite( UnixRpcContractSpec spec,
									  TestExecutionClass execClass = TestExecutionClass::SharedCpuOnly ) {
		ScheduledEntry entry{};
		entry.kind = ScheduledEntry::EntryKind::ContractSuite;
		entry.name = "bind_contract_suite";
		entry.suite = spec.suiteName;
		entry.executionClass = execClass;
		entry.suiteRunner = [s = std::move( spec )]() {
			return ContractSuiteLibrary::runUnixRpcBindContractSuite( s );
		};
		entries_.push_back( std::move( entry ) );
	}

	void addCliContractSuite( CliContractSpec spec,
							  TestExecutionClass execClass = TestExecutionClass::SharedCpuOnly ) {
		ScheduledEntry entry{};
		entry.kind = ScheduledEntry::EntryKind::ContractSuite;
		entry.name = "cli_contract_suite";
		entry.suite = spec.suiteName;
		entry.executionClass = execClass;
		entry.suiteRunner = [s = std::move( spec )]() { return ContractSuiteLibrary::runCliContractSuite( s ); };
		entries_.push_back( std::move( entry ) );
	}

	[[nodiscard]] TestSuiteReport runAll( const RunFilter& filter = {},
										  std::string suiteName = "OrraTestSuite" ) const {
		TestSuiteReport report{};
		report.suiteName = std::move( suiteName );
		report.deterministicSeed = config_.deterministicSeed;
		const auto runStart = runner_detail::SteadyClock::now();

		std::optional<std::regex> incRe{};
		std::optional<std::regex> excRe{};
		try {
			if ( !filter.includeRegex.empty() )
				incRe.emplace( filter.includeRegex );
			if ( !filter.excludeRegex.empty() )
				excRe.emplace( filter.excludeRegex );
		} catch ( const std::regex_error& err ) {
			TestCaseResult badFilter{};
			badFilter.name = "filter.regex";
			badFilter.suite = report.suiteName;
			badFilter.outcome = TestCaseOutcome::Failed;
			badFilter.exitCode = 1;
			badFilter.assertionFailures.push_back( std::string( "invalid filter regex: " ) + err.what() );
			report.addResult( std::move( badFilter ) );
			return report;
		}

		std::vector<std::vector<TestCaseResult>> perEntryResults( entries_.size() );
		std::vector<size_t> sharedQueue;
		std::vector<size_t> exclusiveQueue;

		for ( size_t i = 0u; i < entries_.size(); ++i ) {
			const auto& e = entries_[i];
			const std::string fullId = e.suite + "::" + e.name;
			bool selected = true;
			if ( !filter.suiteFilter.empty() && e.suite != filter.suiteFilter )
				selected = false;
			if ( filter.classFilter.has_value() && e.executionClass != *filter.classFilter )
				selected = false;
			if ( selected && incRe.has_value() && !std::regex_search( fullId, *incRe ) &&
				 !std::regex_search( e.name, *incRe ) )
				selected = false;
			if ( selected && excRe.has_value() &&
				 ( std::regex_search( fullId, *excRe ) || std::regex_search( e.name, *excRe ) ) )
				selected = false;

			if ( !selected ) {
				if ( filter.recordFilteredAsSkipped ) {
					TestCaseResult skipped{};
					skipped.name = e.name;
					skipped.suite = e.suite;
					skipped.executionClass = e.executionClass;
					skipped.outcome = TestCaseOutcome::Skipped;
					skipped.assertionFailures.emplace_back( "filtered out" );
					perEntryResults[i].push_back( std::move( skipped ) );
				}
				continue;
			}

			if ( e.executionClass == TestExecutionClass::ExclusiveGpuOrBuild )
				exclusiveQueue.push_back( i );
			else
				sharedQueue.push_back( i );
		}

		// Phase 1: Bounded parallel thread pool strictly for `SharedCpuOnly` work.
		// All shared workers join completely before any `ExclusiveGpuOrBuild` work begins.
		if ( !sharedQueue.empty() ) {
			const size_t workerCount =
				std::max<size_t>( 1u, std::min<size_t>( config_.maxParallelSharedWorkers, sharedQueue.size() ) );
			if ( workerCount == 1u ) {
				for ( const size_t idx : sharedQueue )
					perEntryResults[idx] = executeEntry( entries_[idx] );
			} else {
				std::atomic<size_t> cursor{ 0u };
				std::vector<std::thread> workers;
				workers.reserve( workerCount );
				for ( size_t w = 0u; w < workerCount; ++w ) {
					workers.emplace_back( [&]() {
						while ( true ) {
							const size_t pos = cursor.fetch_add( 1u, std::memory_order_relaxed );
							if ( pos >= sharedQueue.size() )
								break;
							const size_t idx = sharedQueue[pos];
							perEntryResults[idx] = executeEntry( entries_[idx] );
						}
					} );
				}
				for ( auto& th : workers )
					th.join();
			}
		}

		// Phase 2: Strictly serialized `ExclusiveGpuOrBuild` work (1 at a time, alone).
		for ( const size_t idx : exclusiveQueue )
			perEntryResults[idx] = executeEntry( entries_[idx] );

		// Reassemble results in deterministic registration order.
		for ( auto& bucket : perEntryResults ) {
			for ( auto& tc : bucket )
				report.addResult( std::move( tc ) );
		}
		report.totalDurationMs = runner_detail::elapsedMs( runStart, runner_detail::SteadyClock::now() );
		return report;
	}
};

} // namespace engine::testing
