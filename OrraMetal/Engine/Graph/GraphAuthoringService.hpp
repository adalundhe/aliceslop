#pragma once

#include "Engine/Cooker/AssetCookerFrontends.hpp"
#include "Engine/Graph/GraphCompiler.hpp"
#include "Engine/Graph/GraphInterpreter.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <list>
#include <map>
#include <mutex>
#include <optional>
#include <poll.h>
#include <set>
#include <spawn.h>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

extern char** environ;

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::graph {

// ============================================================================
// Pure C++20 Graph & Resource Authoring Service, Live Metal 3.1 / OrraDag
// Shader Checker, LRU Trace Cache, Compiled Trace Runner, Atomic Publish +
// Conflict Detection & JSON-Line Protocol
// ============================================================================

struct ShaderCheckReceipt {
	bool ok = false;
	std::string sourceSha256{};
	std::string librarySha256{};
	std::string projectInputsSha256{};
	std::string moduleName{};
	std::string path{};
	std::string backend{};
	std::string metalVersion{ "3.1" };
	std::string diagnostics{};
	double elapsedMs = 0.0;
	uint32_t inputs = 0u;
	uint32_t compiled = 0u;
	uint32_t cached = 0u;
	bool isNew = false;
};

using ShaderCheckCallback =
	std::function<GraphResult<ShaderCheckReceipt>( const CompiledGraph&, std::string_view )>;

struct GraphCatalogEntry {
	std::string name{};
	std::string domain{};
	std::string uuid{};
	uint32_t nodeCount = 0u;
	std::string revision{};
	bool gpuEnabled = false;
	bool inStep = true;
	std::string issue{};
	std::string outOfStep{};
};

struct GraphOpenResult {
	std::string name{};
	std::string text{};
	std::string revision{};
	CompiledGraph compiled{};
};

struct GraphPublishRequest {
	std::string graphJsonText{};
	std::optional<std::string> expectedRevision{};
	std::optional<std::string> preservedDocumentText{};
	bool validateShader = true;
};

struct GraphPublishResult {
	std::string name{};
	std::string uuid{};
	std::string digest{};
	std::string revision{};
	std::string canonicalJson{};
	std::vector<std::string> writtenFiles{};
};

struct GraphDiffSummary {
	bool identicalDigest = false;
	bool schemaChanged = false;
	std::string digestLeft{};
	std::string digestRight{};
	uint64_t schemaHashLeft = 0u;
	uint64_t schemaHashRight = 0u;
	std::vector<std::string> addedInputs{};
	std::vector<std::string> removedInputs{};
	std::vector<std::string> changedInputs{};
	std::vector<std::string> addedOutputs{};
	std::vector<std::string> removedOutputs{};
	std::vector<std::string> changedOutputs{};
	std::vector<std::string> addedNodes{};
	std::vector<std::string> removedNodes{};
	std::vector<std::string> changedNodes{};
	std::vector<std::string> addedStates{};
	std::vector<std::string> removedStates{};
	std::vector<std::string> addedSprings{};
	std::vector<std::string> removedSprings{};
	IrOptStats statsLeft{};
	IrOptStats statsRight{};
	int32_t liveNodeDelta = 0;
};

struct GraphAuthoringServiceOptions {
	std::filesystem::path graphsRoot{};
	std::filesystem::path resourcesRoot{};
	std::filesystem::path repoRoot{};
	std::filesystem::path orraRoot{};
	std::filesystem::path orraDagBinary{};
	std::filesystem::path traceCompileCacheDir{};
	std::filesystem::path lockPath{};
	std::optional<std::string> defaultNamespace{};
	GraphCompilerConfig compilerConfig{};
	std::unordered_set<std::string> protectedPaths{};
	ShaderCheckCallback shaderChecker{};
	bool validateShadersOnPublish = true;
	bool enableCompiledTrace = true;
};

namespace authoring_detail {

inline uint64_t nextAtomicTempSeq() noexcept {
	static std::atomic<uint64_t> seq{ 1ull };
	return seq.fetch_add( 1ull, std::memory_order_relaxed );
}

[[nodiscard]] inline std::string toLowerAscii( std::string_view s ) {
	std::string out;
	out.reserve( s.size() );
	for ( const unsigned char ch : s )
		out.push_back( static_cast<char>( std::tolower( ch ) ) );
	return out;
}

[[nodiscard]] inline std::string trimAscii( std::string_view s ) {
	size_t a = 0u;
	size_t b = s.size();
	while ( a < b && std::isspace( static_cast<unsigned char>( s[a] ) ) )
		++a;
	while ( b > a && std::isspace( static_cast<unsigned char>( s[b - 1u] ) ) )
		--b;
	return std::string( s.substr( a, b - a ) );
}

// Strips `//` line comments and trailing whitespace/blank lines so generated
// headers compare semantically in-step regardless of generator banner comments.
[[nodiscard]] inline std::string stripLineCommentsForStepCheck( std::string_view text ) {
	std::string out;
	out.reserve( text.size() );
	size_t i = 0u;
	while ( i < text.size() ) {
		size_t nl = text.find( '\n', i );
		const size_t lineEnd = ( nl == std::string_view::npos ) ? text.size() : nl;
		std::string_view line = text.substr( i, lineEnd - i );
		if ( !line.empty() && line.back() == '\r' )
			line.remove_suffix( 1u );

		bool inString = false;
		bool escaped = false;
		size_t commentPos = line.size();
		for ( size_t k = 0u; k + 1u < line.size(); ++k ) {
			const char c = line[k];
			if ( inString ) {
				if ( escaped ) {
					escaped = false;
				} else if ( c == '\\' ) {
					escaped = true;
				} else if ( c == '"' ) {
					inString = false;
				}
				continue;
			}
			if ( c == '"' ) {
				inString = true;
			} else if ( c == '/' && line[k + 1u] == '/' ) {
				commentPos = k;
				break;
			}
		}
		std::string_view code = line.substr( 0u, commentPos );
		while ( !code.empty() && ( code.back() == ' ' || code.back() == '\t' ) )
			code.remove_suffix( 1u );
		if ( !code.empty() ) {
			out.append( code );
			out.push_back( '\n' );
		}
		if ( nl == std::string_view::npos )
			break;
		i = nl + 1u;
	}
	return out;
}

struct SubprocessResult {
	int exitCode = -1;
	std::string stdoutText{};
	std::string stderrText{};
	std::string spawnError{};

	[[nodiscard]] bool succeeded() const noexcept { return spawnError.empty() && exitCode == 0; }
};

[[nodiscard]] inline SubprocessResult runSubprocessWithStdin( const std::vector<std::string>& argv,
															  std::string_view stdinData = {},
															  const std::filesystem::path& workingDir = {},
															  int inheritedJobFd = -1 ) {
	SubprocessResult res{};
	if ( argv.empty() ) {
		res.spawnError = "empty command";
		return res;
	}

	int inPipe[2] = { -1, -1 };
	int outPipe[2] = { -1, -1 };
	int errPipe[2] = { -1, -1 };
	auto closeFd = []( int& fd ) noexcept {
		if ( fd >= 0 ) {
			(void)::close( fd );
			fd = -1;
		}
	};
	auto closeAll = [&]() noexcept {
		closeFd( inPipe[0] );
		closeFd( inPipe[1] );
		closeFd( outPipe[0] );
		closeFd( outPipe[1] );
		closeFd( errPipe[0] );
		closeFd( errPipe[1] );
	};

	if ( ::pipe( inPipe ) != 0 || ::pipe( outPipe ) != 0 || ::pipe( errPipe ) != 0 ) {
		res.spawnError = std::string( "pipe() failed: " ) + std::strerror( errno );
		closeAll();
		return res;
	}
	for ( int fd : { inPipe[0], inPipe[1], outPipe[0], outPipe[1], errPipe[0], errPipe[1] } ) {
		const int flags = ::fcntl( fd, F_GETFD );
		if ( flags >= 0 )
			(void)::fcntl( fd, F_SETFD, flags | FD_CLOEXEC );
	}
#ifdef F_SETNOSIGPIPE
	(void)::fcntl( inPipe[1], F_SETNOSIGPIPE, 1 );
#endif

	posix_spawn_file_actions_t actions{};
	posix_spawn_file_actions_init( &actions );
	posix_spawn_file_actions_adddup2( &actions, inPipe[0], STDIN_FILENO );
	posix_spawn_file_actions_adddup2( &actions, outPipe[1], STDOUT_FILENO );
	posix_spawn_file_actions_adddup2( &actions, errPipe[1], STDERR_FILENO );
	posix_spawn_file_actions_addclose( &actions, inPipe[0] );
	posix_spawn_file_actions_addclose( &actions, inPipe[1] );
	posix_spawn_file_actions_addclose( &actions, outPipe[0] );
	posix_spawn_file_actions_addclose( &actions, outPipe[1] );
	posix_spawn_file_actions_addclose( &actions, errPipe[0] );
	posix_spawn_file_actions_addclose( &actions, errPipe[1] );
#if defined( __APPLE__ )
	if ( !workingDir.empty() ) {
#if defined( __MAC_OS_X_VERSION_MIN_REQUIRED ) && __MAC_OS_X_VERSION_MIN_REQUIRED >= 260000
		posix_spawn_file_actions_addchdir( &actions, workingDir.c_str() );
#else
		posix_spawn_file_actions_addchdir_np( &actions, workingDir.c_str() );
#endif
	}
#else
	(void)workingDir;
#endif

	std::vector<char*> cArgv;
	cArgv.reserve( argv.size() + 1u );
	for ( const auto& a : argv )
		cArgv.push_back( const_cast<char*>( a.c_str() ) );
	cArgv.push_back( nullptr );

	std::vector<std::string> envCopy;
	std::vector<char*> cEnvp;
	char** spawnEnv = environ;
	if ( inheritedJobFd >= 0 ) {
		if ( environ != nullptr ) {
			for ( char** ep = environ; *ep != nullptr; ++ep ) {
				const std::string_view entry( *ep );
				if ( entry.starts_with( "ORRA_JOB_FD=" ) )
					continue;
				envCopy.emplace_back( entry );
			}
		}
		envCopy.push_back( "ORRA_JOB_FD=" + std::to_string( inheritedJobFd ) );
		cEnvp.reserve( envCopy.size() + 1u );
		for ( auto& e : envCopy )
			cEnvp.push_back( e.data() );
		cEnvp.push_back( nullptr );
		spawnEnv = cEnvp.data();
	}

	pid_t pid = -1;
	const int spawnRc = ::posix_spawnp( &pid, argv[0].c_str(), &actions, nullptr, cArgv.data(), spawnEnv );
	posix_spawn_file_actions_destroy( &actions );
	closeFd( inPipe[0] );
	closeFd( outPipe[1] );
	closeFd( errPipe[1] );

	if ( spawnRc != 0 ) {
		res.spawnError = std::string( "posix_spawnp(" ) + argv[0] + ") failed: " + std::strerror( spawnRc );
		closeAll();
		return res;
	}

	auto setNonBlocking = []( int fd ) noexcept {
		const int fl = ::fcntl( fd, F_GETFL );
		if ( fl >= 0 )
			(void)::fcntl( fd, F_SETFL, fl | O_NONBLOCK );
	};
	setNonBlocking( inPipe[1] );
	setNonBlocking( outPipe[0] );
	setNonBlocking( errPipe[0] );

	size_t inOff = 0u;
	if ( stdinData.empty() )
		closeFd( inPipe[1] );

	char buf[8192];
	while ( inPipe[1] >= 0 || outPipe[0] >= 0 || errPipe[0] >= 0 ) {
		struct pollfd pfds[3]{};
		nfds_t n = 0u;
		int idxIn = -1, idxOut = -1, idxErr = -1;
		if ( inPipe[1] >= 0 ) {
			idxIn = static_cast<int>( n );
			pfds[n++] = { inPipe[1], POLLOUT, 0 };
		}
		if ( outPipe[0] >= 0 ) {
			idxOut = static_cast<int>( n );
			pfds[n++] = { outPipe[0], POLLIN, 0 };
		}
		if ( errPipe[0] >= 0 ) {
			idxErr = static_cast<int>( n );
			pfds[n++] = { errPipe[0], POLLIN, 0 };
		}
		const int pr = ::poll( pfds, n, 100 );
		if ( pr < 0 ) {
			if ( errno == EINTR )
				continue;
			break;
		}
		if ( idxIn >= 0 && ( pfds[idxIn].revents & ( POLLOUT | POLLERR | POLLHUP ) ) ) {
			if ( inOff < stdinData.size() ) {
				const ssize_t w = ::write( inPipe[1], stdinData.data() + inOff, stdinData.size() - inOff );
				if ( w > 0 ) {
					inOff += static_cast<size_t>( w );
					if ( inOff >= stdinData.size() )
						closeFd( inPipe[1] );
				} else if ( w < 0 && errno != EAGAIN && errno != EINTR ) {
					closeFd( inPipe[1] );
				}
			} else {
				closeFd( inPipe[1] );
			}
		}
		if ( idxOut >= 0 && ( pfds[idxOut].revents & ( POLLIN | POLLHUP | POLLERR ) ) ) {
			for ( ;; ) {
				const ssize_t r = ::read( outPipe[0], buf, sizeof( buf ) );
				if ( r > 0 ) {
					res.stdoutText.append( buf, static_cast<size_t>( r ) );
				} else if ( r == 0 ) {
					closeFd( outPipe[0] );
					break;
				} else if ( errno == EAGAIN || errno == EWOULDBLOCK ) {
					break;
				} else if ( errno == EINTR ) {
					continue;
				} else {
					closeFd( outPipe[0] );
					break;
				}
			}
		}
		if ( idxErr >= 0 && ( pfds[idxErr].revents & ( POLLIN | POLLHUP | POLLERR ) ) ) {
			for ( ;; ) {
				const ssize_t r = ::read( errPipe[0], buf, sizeof( buf ) );
				if ( r > 0 ) {
					res.stderrText.append( buf, static_cast<size_t>( r ) );
				} else if ( r == 0 ) {
					closeFd( errPipe[0] );
					break;
				} else if ( errno == EAGAIN || errno == EWOULDBLOCK ) {
					break;
				} else if ( errno == EINTR ) {
					continue;
				} else {
					closeFd( errPipe[0] );
					break;
				}
			}
		}
	}
	closeAll();

	int status = 0;
	while ( ::waitpid( pid, &status, 0 ) < 0 ) {
		if ( errno != EINTR )
			break;
	}
	if ( WIFEXITED( status ) )
		res.exitCode = WEXITSTATUS( status );
	else if ( WIFSIGNALED( status ) )
		res.exitCode = 128 + WTERMSIG( status );
	else
		res.exitCode = 1;
	return res;
}

[[nodiscard]] inline GraphResult<std::string> readWholeFile( const std::filesystem::path& path ) {
	std::error_code ec;
	if ( std::filesystem::is_symlink( path, ec ) ) {
		return graphErr<std::string>( CompileError::make(
			CompileErrorCode::SecurityViolation, "symlink graph file rejected: " + path.string() ) );
	}
	if ( !std::filesystem::is_regular_file( path, ec ) || ec ) {
		return graphErr<std::string>( CompileError::make(
			CompileErrorCode::IoError, "file does not exist or is not a regular file: " + path.string() ) );
	}
	std::ifstream file( path, std::ios::binary );
	if ( !file ) {
		return graphErr<std::string>(
			CompileError::make( CompileErrorCode::IoError, "unable to open file: " + path.string() ) );
	}
	std::ostringstream ss;
	ss << file.rdbuf();
	if ( file.bad() ) {
		return graphErr<std::string>(
			CompileError::make( CompileErrorCode::IoError, "I/O error reading file: " + path.string() ) );
	}
	return graphOk<std::string>( std::move( ss ).str() );
}

[[nodiscard]] inline std::optional<std::string> fileSha256Revision( const std::filesystem::path& path ) {
	std::error_code ec;
	if ( !std::filesystem::exists( path, ec ) || ec )
		return std::nullopt;
	auto bytes = readWholeFile( path );
	if ( !bytes )
		return std::nullopt;
	return compiler_detail::sha256Hex( bytes.value() );
}

inline bool writeAllFd( int fd, const char* data, size_t len ) noexcept {
	size_t written = 0u;
	while ( written < len ) {
		const ssize_t n = ::write( fd, data + written, len - written );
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

// Atomic temp + fsync + rename replacement so readers never observe partial files.
[[nodiscard]] inline GraphResult<bool> atomicReplaceFile( const std::filesystem::path& target,
														  std::string_view contents ) {
	std::error_code ec;
	if ( std::filesystem::is_symlink( target, ec ) ) {
		return graphErr<bool>( CompileError::make(
			CompileErrorCode::SecurityViolation, "redirected symlink destination: " + target.string() ) );
	}
	if ( std::filesystem::exists( target, ec ) && !ec ) {
		if ( !std::filesystem::is_regular_file( target, ec ) ) {
			return graphErr<bool>( CompileError::make(
				CompileErrorCode::IoError, "destination exists and is not a regular file: " + target.string() ) );
		}
		auto cur = readWholeFile( target );
		if ( cur && cur.value() == contents )
			return graphOk<bool>( false );
	}

	const std::filesystem::path parent = target.parent_path();
	if ( !parent.empty() ) {
		std::filesystem::create_directories( parent, ec );
		if ( ec ) {
			return graphErr<bool>( CompileError::make(
				CompileErrorCode::IoError, "failed to create parent directory: " + ec.message() ) );
		}
	}

	const uint64_t seq = nextAtomicTempSeq();
	const std::filesystem::path tmpPath =
		parent / ( target.filename().string() + ".tmp." + std::to_string( static_cast<long long>( ::getpid() ) ) +
				   "." + std::to_string( seq ) );

	const int fd = ::open( tmpPath.c_str(), O_CREAT | O_EXCL | O_WRONLY, 0644 );
	if ( fd < 0 ) {
		return graphErr<bool>( CompileError::make(
			CompileErrorCode::IoError, "failed to create temp file for atomic write: " + tmpPath.string() ) );
	}

	const bool okWrite = writeAllFd( fd, contents.data(), contents.size() );
	const bool okSync = okWrite && ( ::fsync( fd ) == 0 );
	const bool okClose = ( ::close( fd ) == 0 );
	if ( !okWrite || !okSync || !okClose ) {
		std::filesystem::remove( tmpPath, ec );
		return graphErr<bool>( CompileError::make(
			CompileErrorCode::IoError, "failed to flush temp file during atomic publish: " + target.string() ) );
	}

	if ( ::rename( tmpPath.c_str(), target.c_str() ) != 0 ) {
		std::filesystem::remove( tmpPath, ec );
		return graphErr<bool>( CompileError::make(
			CompileErrorCode::IoError, "atomic rename failed for: " + target.string() ) );
	}
	return graphOk<bool>( true );
}

class ScopedAdvisoryFileLock {
	int fd_ = -1;

public:
	ScopedAdvisoryFileLock() = default;
	ScopedAdvisoryFileLock( const ScopedAdvisoryFileLock& ) = delete;
	ScopedAdvisoryFileLock& operator=( const ScopedAdvisoryFileLock& ) = delete;

	[[nodiscard]] GraphResult<engine::fx::Unit> acquire( const std::filesystem::path& lockPath ) {
		std::error_code ec;
		if ( lockPath.has_parent_path() ) {
			std::filesystem::create_directories( lockPath.parent_path(), ec );
			if ( ec ) {
				return graphErr<engine::fx::Unit>( CompileError::make(
					CompileErrorCode::IoError, "failed to create lock directory: " + ec.message() ) );
			}
		}
		fd_ = ::open( lockPath.c_str(), O_CREAT | O_RDWR, 0644 );
		if ( fd_ < 0 ) {
			return graphErr<engine::fx::Unit>( CompileError::make(
				CompileErrorCode::IoError, "failed to open publish lock file: " + lockPath.string() ) );
		}
		while ( ::flock( fd_, LOCK_EX ) != 0 ) {
			if ( errno == EINTR )
				continue;
			::close( fd_ );
			fd_ = -1;
			return graphErr<engine::fx::Unit>( CompileError::make(
				CompileErrorCode::IoError, "failed to acquire publish lock: " + lockPath.string() ) );
		}
		return graphOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] int rawFd() const noexcept { return fd_; }

	~ScopedAdvisoryFileLock() noexcept {
		if ( fd_ >= 0 ) {
			(void)::flock( fd_, LOCK_UN );
			(void)::close( fd_ );
			fd_ = -1;
		}
	}
};

// Static MSL pre-flight & hygiene verification (OSL ban + structural checks).
[[nodiscard]] inline GraphResult<ShaderCheckReceipt>
verifyMetalSourceStatic( std::string_view metalSource ) {
	const auto t0 = std::chrono::steady_clock::now();
	if ( metalSource.find( "ShaderNodeScript" ) != std::string_view::npos ) {
		return graphErr<ShaderCheckReceipt>( CompileError::make(
			CompileErrorCode::ShaderCheckFailed,
			"forbidden OSL ShaderNodeScript detected in Metal shader source" ) );
	}
	if ( metalSource.find( "#include <metal_stdlib>" ) == std::string_view::npos ) {
		return graphErr<ShaderCheckReceipt>( CompileError::make(
			CompileErrorCode::ShaderCheckFailed, "Metal source missing #include <metal_stdlib>" ) );
	}
	if ( metalSource.find( "inline Outputs evaluate(Inputs source)" ) == std::string_view::npos ) {
		return graphErr<ShaderCheckReceipt>( CompileError::make(
			CompileErrorCode::ShaderCheckFailed, "Metal source missing evaluate(Inputs source) entrypoint" ) );
	}
	int depth = 0;
	for ( const char ch : metalSource ) {
		if ( ch == '{' )
			++depth;
		else if ( ch == '}' ) {
			--depth;
			if ( depth < 0 ) {
				return graphErr<ShaderCheckReceipt>( CompileError::make(
					CompileErrorCode::ShaderCheckFailed, "unbalanced closing brace in Metal source" ) );
			}
		}
	}
	if ( depth != 0 ) {
		return graphErr<ShaderCheckReceipt>( CompileError::make(
			CompileErrorCode::ShaderCheckFailed, "unbalanced opening brace in Metal source" ) );
	}
	const double elapsedMs =
		std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - t0 ).count();
	ShaderCheckReceipt receipt{};
	receipt.ok = true;
	receipt.sourceSha256 = compiler_detail::sha256Hex( metalSource );
	receipt.librarySha256 = compiler_detail::sha256Hex( receipt.sourceSha256 + "|static_verifier|3.1" );
	receipt.backend = "static_verifier";
	receipt.metalVersion = "3.1";
	receipt.elapsedMs = elapsedMs;
	receipt.inputs = 1u;
	receipt.compiled = 1u;
	receipt.cached = 0u;
	return graphOk<ShaderCheckReceipt>( std::move( receipt ) );
}

#ifdef __OBJC__
// Live Metal 3.1 in-process compiler via MTLDevice::newLibraryWithSource:options:error:.
[[nodiscard]] inline GraphResult<ShaderCheckReceipt>
compileMetal31InProcess( const CompiledGraph& compiled, std::string_view metalSource ) {
	if ( auto pre = verifyMetalSourceStatic( metalSource ); !pre )
		return pre;

	const auto t0 = std::chrono::steady_clock::now();
	ShaderCheckReceipt receipt{};
	receipt.sourceSha256 = compiler_detail::sha256Hex( metalSource );
	receipt.librarySha256 = compiler_detail::sha256Hex(
		receipt.sourceSha256 + "|mtl_device|3.1|" + compiled.ast.contentDigestSha256 );
	receipt.backend = "mtl_device";
	receipt.metalVersion = "3.1";
	receipt.inputs = std::max<uint32_t>( 1u, static_cast<uint32_t>( compiled.ast.inputs.size() ) );

	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		if ( device == nil ) {
			return graphErr<ShaderCheckReceipt>( CompileError::make(
				CompileErrorCode::ShaderCheckFailed, "MTLCreateSystemDefaultDevice returned nil" ) );
		}

		// Attach a minimal kernel exercising evaluate(Inputs) so Metal front-end & IR
		// type-check and lower the full generated function body cleanly.
		std::string fullSource( metalSource );
		fullSource += "\nkernel void __orra_graph_verify_entry(\n"
					  "    device const " +
					  compiled.ast.namespacePrefix() + "::" + compiled.ast.name +
					  "::Inputs* inBuf [[buffer(0)]],\n"
					  "    device " +
					  compiled.ast.namespacePrefix() + "::" + compiled.ast.name +
					  "::Outputs* outBuf [[buffer(1)]],\n"
					  "    uint gid [[thread_position_in_grid]]) {\n"
					  "    outBuf[gid] = " +
					  compiled.ast.namespacePrefix() + "::" + compiled.ast.name +
					  "::evaluate(inBuf[gid]);\n"
					  "}\n";

		NSString* nsSrc = [[NSString alloc] initWithBytes:fullSource.data()
												   length:fullSource.size()
												 encoding:NSUTF8StringEncoding];
		if ( nsSrc == nil ) {
			return graphErr<ShaderCheckReceipt>( CompileError::make(
				CompileErrorCode::ShaderCheckFailed, "failed to decode Metal source as UTF-8" ) );
		}
		MTLCompileOptions* opts = [MTLCompileOptions new];
		opts.languageVersion = MTLLanguageVersion3_1;
		if ( @available( macOS 15.0, * ) ) {
			opts.mathMode = MTLMathModeSafe;
		}
		NSError* err = nil;
		id<MTLLibrary> lib = [device newLibraryWithSource:nsSrc options:opts error:&err];
		const double elapsedMs =
			std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - t0 ).count();
		receipt.elapsedMs = elapsedMs;

		if ( lib == nil ) {
			const std::string diag = ( err != nil && err.localizedDescription != nil )
										 ? std::string( [err.localizedDescription UTF8String] )
										 : std::string( "Metal 3.1 compilation failed" );
			return graphErr<ShaderCheckReceipt>( CompileError::make(
				CompileErrorCode::ShaderCheckFailed, "Metal 3.1 shader check failed: " + diag ) );
		}
		if ( err != nil && err.localizedDescription != nil ) {
			receipt.diagnostics = std::string( [err.localizedDescription UTF8String] );
		}
		receipt.ok = true;
		receipt.compiled = 1u;
		receipt.cached = 0u;
	}
	return graphOk<ShaderCheckReceipt>( std::move( receipt ) );
}
#endif

// Compact RFC 8259 JSON builder for deterministic single-line protocol replies.
class CompactJsonWriter {
	std::string buf_{};

public:
	CompactJsonWriter() { buf_.reserve( 2048u ); }

	void raw( std::string_view s ) { buf_ += s; }
	void ch( char c ) { buf_.push_back( c ); }
	void str( std::string_view s ) { compiler_detail::appendEscapedJsonString( buf_, s, false ); }
	void key( std::string_view k ) {
		str( k );
		buf_.push_back( ':' );
	}
	void boolean( bool b ) { buf_ += b ? "true" : "false"; }
	void nullVal() { buf_ += "null"; }
	void i64( int64_t v ) { buf_ += std::to_string( v ); }
	void u64( uint64_t v ) { buf_ += std::to_string( v ); }
	void f32( float v ) {
		if ( !std::isfinite( v ) ) {
			buf_ += "0.0";
			return;
		}
		const float clean = ( v == 0.0f ) ? 0.0f : v;
		char tmp[48];
		std::snprintf( tmp, sizeof( tmp ), "%.9g", static_cast<double>( clean ) );
		buf_ += tmp;
	}
	void f64( double v ) {
		if ( !std::isfinite( v ) ) {
			buf_ += "0.0";
			return;
		}
		compiler_detail::appendJsonDouble( buf_, v );
	}
	void u64HexString( uint64_t v ) {
		char tmp[32];
		std::snprintf( tmp, sizeof( tmp ), "0x%016llx", static_cast<unsigned long long>( v ) );
		str( tmp );
	}

	[[nodiscard]] std::string take() { return std::move( buf_ ); }
};

inline void writeIrStatsJson( CompactJsonWriter& w, const IrOptStats& st ) {
	w.ch( '{' );
	w.key( "original_nodes" );
	w.u64( st.originalNodes );
	w.ch( ',' );
	w.key( "folded" );
	w.u64( st.folded );
	w.ch( ',' );
	w.key( "simplified" );
	w.u64( st.simplified );
	w.ch( ',' );
	w.key( "cse_eliminated" );
	w.u64( st.cseEliminated );
	w.ch( ',' );
	w.key( "rcp_cse" );
	w.u64( st.rcpCse );
	w.ch( ',' );
	w.key( "fused" );
	w.u64( st.fused );
	w.ch( ',' );
	w.key( "dce_eliminated" );
	w.u64( st.dceEliminated );
	w.ch( ',' );
	w.key( "live_eval_nodes" );
	w.u64( st.liveEvalNodes );
	w.ch( ',' );
	w.key( "live_trace_nodes" );
	w.u64( st.liveTraceNodes );
	w.ch( '}' );
}

inline void writeIrValJson( CompactJsonWriter& w, const SsaProgram& ssa, const IrVal& v ) {
	w.ch( '{' );
	if ( v.kind == IrValKind::Const ) {
		w.key( "kind" );
		w.str( "const" );
		w.ch( ',' );
		w.key( "type" );
		w.str( valueTypeName( v.type ) );
		w.ch( ',' );
		w.key( "value" );
		switch ( v.type ) {
			case ValueType::Float:
				w.f32( v.constVal.f32 );
				break;
			case ValueType::Float3:
				w.ch( '[' );
				w.f32( v.constVal.f32x3[0] );
				w.ch( ',' );
				w.f32( v.constVal.f32x3[1] );
				w.ch( ',' );
				w.f32( v.constVal.f32x3[2] );
				w.ch( ']' );
				break;
			case ValueType::Uint:
				w.u64( v.constVal.u32 );
				break;
			case ValueType::Bool:
				w.boolean( v.constVal.b );
				break;
		}
	} else if ( v.kind == IrValKind::Port ) {
		w.key( "kind" );
		w.str( v.portKind == IrPortKind::Input ? "input" : ( v.portKind == IrPortKind::State ? "state" : "spring" ) );
		w.ch( ',' );
		w.key( "name" );
		w.str( v.portName );
		w.ch( ',' );
		w.key( "type" );
		w.str( valueTypeName( v.type ) );
	} else {
		w.key( "kind" );
		w.str( "ref" );
		w.ch( ',' );
		w.key( "ir_id" );
		w.u64( v.irId );
		w.ch( ',' );
		w.key( "name" );
		w.str( ssa.nodes[v.irId].name );
		w.ch( ',' );
		w.key( "type" );
		w.str( valueTypeName( v.type ) );
	}
	w.ch( '}' );
}

inline void writeStringArrayJson( CompactJsonWriter& w, const std::vector<std::string>& arr ) {
	w.ch( '[' );
	for ( size_t i = 0u; i < arr.size(); ++i ) {
		if ( i > 0u )
			w.ch( ',' );
		w.str( arr[i] );
	}
	w.ch( ']' );
}

inline void writeConfigValueCompact( CompactJsonWriter& w, const engine::core::ConfigValue& v ) {
	if ( v.isNull() ) {
		w.nullVal();
	} else if ( v.isBool() ) {
		w.boolean( v.asBool() );
	} else if ( v.isInt() ) {
		w.i64( v.asInt() );
	} else if ( v.isNumber() ) {
		w.f64( v.asNumber() );
	} else if ( v.isString() ) {
		w.str( v.asString() );
	} else if ( v.isArray() ) {
		w.ch( '[' );
		const auto& arr = v.asArray();
		for ( size_t i = 0u; i < arr.size(); ++i ) {
			if ( i > 0u )
				w.ch( ',' );
			writeConfigValueCompact( w, arr[i] );
		}
		w.ch( ']' );
	} else if ( v.isObject() ) {
		w.ch( '{' );
		const auto& obj = v.asObject();
		for ( size_t i = 0u; i < obj.size(); ++i ) {
			if ( i > 0u )
				w.ch( ',' );
			const auto& m = obj.memberAt( i );
			w.key( m.key );
			writeConfigValueCompact( w, m.value );
		}
		w.ch( '}' );
	}
}

[[nodiscard]] inline GraphResult<LiteralValue> parseLiteralForType( const engine::core::ConfigValue& v,
																	ValueType expected, std::string_view label ) {
	switch ( expected ) {
		case ValueType::Bool:
			if ( !v.isBool() ) {
				return graphErr<LiteralValue>( CompileError::make(
					CompileErrorCode::TypeMismatch, std::string( label ) + " needs a boolean value" ) );
			}
			return graphOk<LiteralValue>( LiteralValue::makeBool( v.asBool() ) );
		case ValueType::Uint:
			if ( !v.isInt() || v.asInt() < 0 ||
				 v.asInt() > static_cast<int64_t>( std::numeric_limits<uint32_t>::max() ) ) {
				return graphErr<LiteralValue>( CompileError::make(
					CompileErrorCode::TypeMismatch, std::string( label ) + " needs an unsigned 32-bit integer" ) );
			}
			return graphOk<LiteralValue>( LiteralValue::makeUint( static_cast<uint32_t>( v.asInt() ) ) );
		case ValueType::Float: {
			if ( !v.isNumber() ) {
				return graphErr<LiteralValue>( CompileError::make(
					CompileErrorCode::TypeMismatch, std::string( label ) + " needs a number" ) );
			}
			const auto f = compiler_detail::strictToF32( v.asNumber(), true );
			if ( !f ) {
				return graphErr<LiteralValue>( CompileError::make(
					CompileErrorCode::FloatOverflowOrUnderflow, std::string( label ) + " float out of range" ) );
			}
			return graphOk<LiteralValue>( LiteralValue::makeFloat( *f ) );
		}
		case ValueType::Float3: {
			if ( !v.isArray() || v.asArray().size() != 3u ) {
				return graphErr<LiteralValue>( CompileError::make(
					CompileErrorCode::TypeMismatch, std::string( label ) + " needs three numbers" ) );
			}
			std::array<float, 3> lanes{};
			for ( size_t i = 0u; i < 3u; ++i ) {
				if ( !v.asArray()[i].isNumber() ) {
					return graphErr<LiteralValue>( CompileError::make(
						CompileErrorCode::TypeMismatch, std::string( label ) + " float3 lane must be a number" ) );
				}
				const auto f = compiler_detail::strictToF32( v.asArray()[i].asNumber(), true );
				if ( !f ) {
					return graphErr<LiteralValue>( CompileError::make(
						CompileErrorCode::FloatOverflowOrUnderflow,
						std::string( label ) + " float3 lane out of range" ) );
				}
				lanes[i] = *f;
			}
			return graphOk<LiteralValue>( LiteralValue::makeFloat3( lanes[0], lanes[1], lanes[2] ) );
		}
	}
	return graphOk<LiteralValue>( LiteralValue::makeFloat( 0.0f ) );
}

[[nodiscard]] inline GraphResult<TraceRequest> parseTraceRequestFromJson( const CompiledGraph& compiled,
																		  const engine::core::ConfigObject& reqObj ) {
	TraceRequest tr{};
	std::unordered_map<std::string, ValueType> portTypes;
	for ( const auto& [k, t] : compiled.ast.inputs )
		portTypes.emplace( k, t );
	for ( const auto& st : compiled.ast.states )
		portTypes.emplace( st.id, ValueType::Float );
	for ( const auto& sp : compiled.ast.springs )
		portTypes.emplace( sp.id, ValueType::Float );

	if ( const auto* scV = reqObj.find( "samples" ); scV != nullptr ) {
		if ( !scV->isInt() || scV->asInt() < 1 || scV->asInt() > 65536 ) {
			return graphErr<TraceRequest>( CompileError::make(
				CompileErrorCode::InvalidRange, "samples must be an integer in [1, 65536]" ) );
		}
		tr.sampleCount = static_cast<uint32_t>( scV->asInt() );
	}
	if ( const auto* hzV = reqObj.find( "hz" ); hzV != nullptr ) {
		if ( !hzV->isInt() || hzV->asInt() < 1 || hzV->asInt() > 1000 ) {
			return graphErr<TraceRequest>(
				CompileError::make( CompileErrorCode::InvalidRange, "hz must be an integer in [1, 1000]" ) );
		}
		tr.sampleHz = static_cast<uint32_t>( hzV->asInt() );
	}
	if ( const auto* valV = reqObj.find( "values" ); valV != nullptr ) {
		if ( !valV->isObject() ) {
			return graphErr<TraceRequest>(
				CompileError::make( CompileErrorCode::TypeMismatch, "values must be a JSON object" ) );
		}
		const auto& vObj = valV->asObject();
		for ( size_t i = 0u; i < vObj.size(); ++i ) {
			const auto& m = vObj.memberAt( i );
			const auto it = portTypes.find( m.key );
			if ( it == portTypes.end() ) {
				return graphErr<TraceRequest>( CompileError::make(
					CompileErrorCode::SchemaError, "unknown preview input '" + m.key + "'", m.key ) );
			}
			auto lv = parseLiteralForType( m.value, it->second, m.key );
			if ( !lv )
				return graphErr<TraceRequest>( std::move( lv ).error() );
			tr.initialValues.emplace( m.key, lv.value() );
		}
	}
	if ( const auto* keysV = reqObj.find( "keys" ); keysV != nullptr ) {
		if ( !keysV->isArray() ) {
			return graphErr<TraceRequest>(
				CompileError::make( CompileErrorCode::TypeMismatch, "keys must be a JSON array" ) );
		}
		const auto& arr = keysV->asArray();
		tr.keys.reserve( arr.size() );
		for ( size_t i = 0u; i < arr.size(); ++i ) {
			if ( !arr[i].isObject() ) {
				return graphErr<TraceRequest>(
					CompileError::make( CompileErrorCode::SchemaError, "key entry must be an object" ) );
			}
			const auto& kObj = arr[i].asObject();
			const auto* frameV = kObj.find( "frame" );
			const auto* timeV = kObj.find( "time" );
			const auto* portV = kObj.find( "port" );
			if ( !portV )
				portV = kObj.find( "name" );
			const auto* kvV = kObj.find( "value" );
			uint32_t frameIdx = 0u;
			bool validFrame = false;
			if ( frameV != nullptr && frameV->isInt() && frameV->asInt() >= 0 ) {
				frameIdx = static_cast<uint32_t>( frameV->asInt() );
				validFrame = true;
			} else if ( timeV != nullptr && timeV->isNumber() && std::isfinite( timeV->asNumber() ) &&
						timeV->asNumber() >= 0.0 ) {
				const uint32_t hz = ( tr.sampleHz > 0u ) ? tr.sampleHz : 60u;
				const double raw = std::round( timeV->asNumber() * static_cast<double>( hz ) );
				if ( raw >= 0.0 && raw < 65536.0 ) {
					frameIdx = static_cast<uint32_t>( raw );
					validFrame = true;
				}
			}
			if ( kObj.size() != 3u || !validFrame || !portV || !portV->isString() || !kvV ) {
				return graphErr<TraceRequest>( CompileError::make(
					CompileErrorCode::SchemaError, "invalid event frame, input name or value" ) );
			}
			const std::string& port = portV->asString();
			const auto it = portTypes.find( port );
			if ( it == portTypes.end() ) {
				return graphErr<TraceRequest>( CompileError::make(
					CompileErrorCode::SchemaError, "invalid preview key port '" + port + "'", port ) );
			}
			auto lv = parseLiteralForType( *kvV, it->second, port );
			if ( !lv )
				return graphErr<TraceRequest>( std::move( lv ).error() );
			tr.keys.push_back( PreviewKeyEvent{ frameIdx, port, lv.value() } );
		}
	}
	return graphOk<TraceRequest>( std::move( tr ) );
}

inline void writeTraceResultJson( CompactJsonWriter& w, const TraceResult& tr,
								  const std::optional<std::string>& driverCpp = std::nullopt ) {
	w.ch( '{' );
	w.key( "name" );
	w.str( tr.name );
	w.ch( ',' );
	w.key( "uuid" );
	w.str( tr.uuid );
	w.ch( ',' );
	w.key( "hash" );
	w.str( tr.digest );
	w.ch( ',' );
	w.key( "hz" );
	w.u64( tr.hz );
	w.ch( ',' );
	w.key( "samples" );
	w.u64( tr.sampleCount );
	w.ch( ',' );
	w.key( "cached" );
	w.boolean( tr.cached );
	w.ch( ',' );
	w.key( "interpreted" );
	w.boolean( tr.interpreted );
	w.ch( ',' );
	w.key( "tolerance" );
	w.u64( tr.ulpTolerance );
	w.ch( ',' );
	w.key( "order" );
	writeStringArrayJson( w, tr.order );
	w.ch( ',' );
	w.key( "types" );
	w.ch( '{' );
	for ( size_t i = 0u; i < tr.columnOrder.size(); ++i ) {
		if ( i > 0u )
			w.ch( ',' );
		const std::string& col = tr.columnOrder[i];
		w.key( col );
		w.str( valueTypeName( tr.types.at( col ) ) );
	}
	w.ch( '}' );
	w.ch( ',' );
	w.key( "columns" );
	w.ch( '{' );
	for ( size_t i = 0u; i < tr.columnOrder.size(); ++i ) {
		if ( i > 0u )
			w.ch( ',' );
		const std::string& colName = tr.columnOrder[i];
		const ColumnValue& col = tr.columns.at( colName );
		w.key( colName );
		w.ch( '[' );
		switch ( col.type ) {
			case ValueType::Float:
				for ( size_t s = 0u; s < col.f32.size(); ++s ) {
					if ( s > 0u )
						w.ch( ',' );
					w.f32( col.f32[s] );
				}
				break;
			case ValueType::Float3:
				for ( size_t s = 0u; s < col.f32x3[0].size(); ++s ) {
					if ( s > 0u )
						w.ch( ',' );
					w.ch( '[' );
					w.f32( col.f32x3[0][s] );
					w.ch( ',' );
					w.f32( col.f32x3[1][s] );
					w.ch( ',' );
					w.f32( col.f32x3[2][s] );
					w.ch( ']' );
				}
				break;
			case ValueType::Uint:
				for ( size_t s = 0u; s < col.u32.size(); ++s ) {
					if ( s > 0u )
						w.ch( ',' );
					w.u64( col.u32[s] );
				}
				break;
			case ValueType::Bool:
				for ( size_t s = 0u; s < col.b.size(); ++s ) {
					if ( s > 0u )
						w.ch( ',' );
					w.boolean( col.b[s] != 0u );
				}
				break;
		}
		w.ch( ']' );
	}
	w.ch( '}' );
	if ( driverCpp.has_value() ) {
		w.ch( ',' );
		w.key( "driver_cpp" );
		w.str( *driverCpp );
	}
	w.ch( '}' );
}

} // namespace authoring_detail

// ============================================================================
// GraphAuthoringService
// ============================================================================

class GraphAuthoringService {
	struct TraceCacheEntry {
		std::string key{};
		TraceResult value{};
	};

	GraphAuthoringServiceOptions opts_{};
	GraphCompiler compiler_{};
	GraphInterpreter interpreter_{};

	mutable std::mutex cacheMutex_{};
	std::list<TraceCacheEntry> traceLru_{};
	std::unordered_map<std::string, std::list<TraceCacheEntry>::iterator> traceIndex_{};
	uint64_t traceCacheHits_ = 0u;
	uint64_t traceCacheMisses_ = 0u;

	// Remember last checked graph by exact text (check -> immediate trace fast path)
	std::string lastCheckedText_{};
	std::optional<CompiledGraph> lastCheckedGraph_{};

	[[nodiscard]] std::optional<std::string> resolveEffectiveNamespace() const {
		if ( opts_.defaultNamespace.has_value() && !opts_.defaultNamespace->empty() )
			return opts_.defaultNamespace;
		if ( const char* envNs = std::getenv( "ORRA_GRAPH_NAMESPACE" ); envNs != nullptr && *envNs != '\0' ) {
			const std::string trimmed = authoring_detail::trimAscii( envNs );
			if ( !trimmed.empty() )
				return trimmed;
		}
		if ( opts_.graphsRoot.empty() )
			return std::nullopt;
		if ( auto manifest = authoring_detail::readWholeFile( opts_.graphsRoot / "graph_project.json" ); manifest ) {
			if ( auto parsed = engine::core::parseConfigJson( manifest.value(), "graph_project.json" );
				 parsed && parsed.value().isObject() ) {
				if ( const auto* nsV = parsed.value().asObject().find( "namespace" ); nsV && nsV->isString() ) {
					const std::string trimmed = authoring_detail::trimAscii( nsV->asString() );
					if ( !trimmed.empty() )
						return trimmed;
				}
			}
		}
		std::error_code ec;
		const std::filesystem::path genDir = opts_.graphsRoot / "Generated";
		if ( std::filesystem::is_directory( genDir, ec ) && !ec ) {
			std::vector<std::filesystem::path> headers;
			for ( const auto& de : std::filesystem::directory_iterator( genDir, ec ) ) {
				if ( de.path().extension() != ".hpp" )
					continue;
				std::error_code fec;
				if ( std::filesystem::is_symlink( de.path(), fec ) || fec )
					continue;
				if ( !std::filesystem::is_regular_file( de.path(), fec ) || fec )
					continue;
				headers.push_back( de.path() );
			}
			std::sort( headers.begin(), headers.end() );
			for ( const auto& hdr : headers ) {
				auto text = authoring_detail::readWholeFile( hdr );
				if ( !text )
					continue;
				std::istringstream iss( text.value() );
				std::string line;
				size_t lineCount = 0u;
				while ( std::getline( iss, line ) && ++lineCount <= 40u ) {
					const std::string t = authoring_detail::trimAscii( line );
					if ( !t.starts_with( "namespace " ) )
						continue;
					std::vector<std::string> parts;
					size_t pos = 0u;
					while ( pos < t.size() ) {
						while ( pos < t.size() && std::isspace( static_cast<unsigned char>( t[pos] ) ) )
							++pos;
						if ( !std::string_view( t ).substr( pos ).starts_with( "namespace" ) ) {
							parts.clear();
							break;
						}
						pos += 9u;
						if ( pos >= t.size() || !std::isspace( static_cast<unsigned char>( t[pos] ) ) ) {
							parts.clear();
							break;
						}
						while ( pos < t.size() && std::isspace( static_cast<unsigned char>( t[pos] ) ) )
							++pos;
						const size_t idStart = pos;
						while ( pos < t.size() &&
								( std::isalnum( static_cast<unsigned char>( t[pos] ) ) || t[pos] == '_' ) ) {
							++pos;
						}
						if ( pos == idStart ) {
							parts.clear();
							break;
						}
						std::string ident = t.substr( idStart, pos - idStart );
						while ( pos < t.size() && std::isspace( static_cast<unsigned char>( t[pos] ) ) )
							++pos;
						if ( pos >= t.size() || t[pos] != '{' ) {
							parts.clear();
							break;
						}
						++pos;
						parts.push_back( std::move( ident ) );
					}
					if ( parts.size() >= 2u ) {
						parts.pop_back();
						std::string joined;
						for ( size_t i = 0u; i < parts.size(); ++i ) {
							if ( i > 0u )
								joined += "::";
							joined += parts[i];
						}
						return joined;
					}
				}
				break;
			}
		}
		return std::nullopt;
	}

	[[nodiscard]] CompileOptions makeCompileOptions( bool emitCode = true, bool emitDylib = false,
													 bool emitDriver = false ) const {
		CompileOptions o{};
		o.namespaceOverride = resolveEffectiveNamespace();
		o.emitCode = emitCode;
		o.emitDylibWrapper = emitDylib;
		o.emitPreviewDriver = emitDriver;
		return o;
	}

	[[nodiscard]] std::filesystem::path resolveLockPath() const {
		if ( !opts_.lockPath.empty() )
			return opts_.lockPath;
		if ( !opts_.graphsRoot.empty() )
			return opts_.graphsRoot / ".graph-publish.lock";
		return std::filesystem::temp_directory_path() / "orra-graph-publish.lock";
	}

	[[nodiscard]] bool isProtectedPath( const std::filesystem::path& targetPath ) const {
		if ( opts_.protectedPaths.empty() )
			return false;
		const std::string fullStr = targetPath.generic_string();
		const std::string relStr = relativeDisplayPath( targetPath );
		for ( const auto& prot : opts_.protectedPaths ) {
			if ( fullStr == prot || relStr == prot || fullStr.ends_with( "/" + prot ) )
				return true;
		}
		return false;
	}

	[[nodiscard]] std::string relativeDisplayPath( const std::filesystem::path& targetPath ) const {
		if ( !opts_.repoRoot.empty() ) {
			std::error_code ec;
			const auto rel = std::filesystem::relative( targetPath, opts_.repoRoot, ec );
			if ( !ec && !rel.empty() ) {
				const std::string s = rel.generic_string();
				if ( !s.starts_with( ".." ) )
					return s;
			}
		}
		return targetPath.generic_string();
	}

	[[nodiscard]] std::filesystem::path resolveOrraIncludeRoot() const {
		std::error_code ec;
		auto hasHeaders = [&]( const std::filesystem::path& candidate ) -> bool {
			return !candidate.empty() &&
				   std::filesystem::is_regular_file( candidate / "Engine" / "Graph" / "Program.hpp", ec ) && !ec;
		};
		if ( hasHeaders( opts_.orraRoot ) )
			return opts_.orraRoot;
		if ( !opts_.repoRoot.empty() ) {
			if ( hasHeaders( opts_.repoRoot / "OrraMetal" ) )
				return opts_.repoRoot / "OrraMetal";
			if ( hasHeaders( opts_.repoRoot ) )
				return opts_.repoRoot;
		}
		std::filesystem::path cur = opts_.graphsRoot;
		for ( int depth = 0; depth < 6 && !cur.empty(); ++depth ) {
			if ( hasHeaders( cur ) )
				return cur;
			if ( hasHeaders( cur / "OrraMetal" ) )
				return cur / "OrraMetal";
			if ( !cur.has_parent_path() || cur.parent_path() == cur )
				break;
			cur = cur.parent_path();
		}
		return {};
	}

	[[nodiscard]] std::optional<std::string> readShaderRecipe() const {
		if ( opts_.graphsRoot.empty() )
			return std::nullopt;
		const std::filesystem::path recipePath = opts_.graphsRoot / "ShaderRecipe";
		auto raw = authoring_detail::readWholeFile( recipePath );
		if ( !raw )
			return std::nullopt;
		std::string trimmed = authoring_detail::trimAscii( raw.value() );
		if ( trimmed.empty() )
			return std::nullopt;
		return trimmed;
	}

	[[nodiscard]] GraphResult<std::filesystem::path> resourceFilePath( std::string_view name ) const {
		const auto idErr =
			compiler_detail::validateGraphIdentifier( name, opts_.compilerConfig.maxIdentifierLength, false );
		if ( idErr != CompileErrorCode::None ) {
			return graphErr<std::filesystem::path>( CompileError::make(
				idErr, "invalid resource table name '" + std::string( name ) + "'", std::string( name ) ) );
		}
		if ( opts_.resourcesRoot.empty() ) {
			return graphErr<std::filesystem::path>( CompileError::make(
				CompileErrorCode::IoError, "resourcesRoot is not configured on GraphAuthoringService" ) );
		}
		const std::filesystem::path p = opts_.resourcesRoot / ( std::string( name ) + ".json" );
		std::error_code ec;
		if ( std::filesystem::is_symlink( p, ec ) ) {
			return graphErr<std::filesystem::path>( CompileError::make(
				CompileErrorCode::SecurityViolation, "symlink resource file rejected: " + p.string() ) );
		}
		return graphOk<std::filesystem::path>( p );
	}

	void collectResourceUuids(
		std::unordered_map<engine::core::Uuid, std::string, engine::core::UuidHash>& usedUuids,
		std::string_view excludeTable = {} ) const {
		if ( opts_.resourcesRoot.empty() )
			return;
		std::error_code ec;
		if ( !std::filesystem::is_directory( opts_.resourcesRoot, ec ) || ec )
			return;
		for ( const auto& de : std::filesystem::directory_iterator( opts_.resourcesRoot, ec ) ) {
			if ( de.path().extension() != ".json" )
				continue;
			const std::string stem = de.path().stem().string();
			if ( !excludeTable.empty() && stem == excludeTable )
				continue;
			auto raw = authoring_detail::readWholeFile( de.path() );
			if ( !raw )
				continue;
			auto parsed = engine::core::parseConfigJson( raw.value(), stem );
			if ( !parsed || !parsed.value().isObject() )
				continue;
			const auto& obj = parsed.value().asObject();
			const std::string tableName =
				( obj.find( "name" ) && obj.find( "name" )->isString() ) ? obj.find( "name" )->asString() : stem;
			const auto* recs = obj.find( "resources" );
			if ( !recs || !recs->isArray() )
				continue;
			for ( size_t i = 0u; i < recs->asArray().size(); ++i ) {
				const auto& r = recs->asArray()[i];
				if ( !r.isObject() )
					continue;
				const auto* uidV = r.asObject().find( "uuid" );
				const auto* idV = r.asObject().find( "id" );
				if ( !uidV || !uidV->isString() )
					continue;
				auto uidRes = engine::cooker::parseUuidString( uidV->asString(), true );
				if ( uidRes ) {
					const std::string label =
						tableName + "." + ( ( idV && idV->isString() ) ? idV->asString() : std::to_string( i ) );
					usedUuids.emplace( uidRes.value(), label );
				}
			}
		}
	}

	void collectGraphUuids(
		std::unordered_map<engine::core::Uuid, std::string, engine::core::UuidHash>& usedUuids,
		std::string_view excludeGraph = {} ) const {
		if ( opts_.graphsRoot.empty() )
			return;
		std::error_code ec;
		if ( !std::filesystem::is_directory( opts_.graphsRoot, ec ) || ec )
			return;
		for ( const auto& de : std::filesystem::directory_iterator( opts_.graphsRoot, ec ) ) {
			if ( de.path().extension() != ".json" )
				continue;
			const std::string stem = de.path().stem().string();
			if ( !excludeGraph.empty() && stem == excludeGraph )
				continue;
			auto opened = openGraph( stem );
			if ( opened ) {
				usedUuids.emplace( opened.value().compiled.ast.uuid, "graph:" + opened.value().compiled.ast.name );
			}
		}
	}

	[[nodiscard]] GraphResult<std::filesystem::path> graphFilePath( std::string_view name ) const {
		const auto idErr =
			compiler_detail::validateGraphIdentifier( name, opts_.compilerConfig.maxIdentifierLength, false );
		if ( idErr != CompileErrorCode::None ) {
			return graphErr<std::filesystem::path>( CompileError::make(
				idErr, "invalid graph name '" + std::string( name ) + "'", std::string( name ) ) );
		}
		if ( opts_.graphsRoot.empty() ) {
			return graphErr<std::filesystem::path>( CompileError::make(
				CompileErrorCode::IoError, "graphsRoot is not configured on GraphAuthoringService" ) );
		}
		const std::filesystem::path p = opts_.graphsRoot / ( std::string( name ) + ".json" );
		std::error_code ec;
		if ( std::filesystem::is_symlink( p, ec ) ) {
			return graphErr<std::filesystem::path>( CompileError::make(
				CompileErrorCode::SecurityViolation, "symlink graph file rejected: " + p.string() ) );
		}
		return graphOk<std::filesystem::path>( p );
	}

	[[nodiscard]] std::string makeTraceCacheKey( const CompiledGraph& compiled, const TraceRequest& req ) const {
		const uint32_t sampleCount =
			( req.sampleCount > 0u ) ? req.sampleCount : opts_.compilerConfig.previewSampleCount;
		const uint32_t sampleHz = ( req.sampleHz > 0u ) ? req.sampleHz : opts_.compilerConfig.previewSampleHz;
		const uint32_t substeps =
			( req.substeps > 0u ) ? req.substeps : opts_.compilerConfig.stateSubstepsPerSample;

		std::ostringstream oss;
		oss << compiled.ast.contentDigestSha256 << '|' << sampleCount << '|' << sampleHz << '|' << substeps << '|';
		std::map<std::string, LiteralValue> sortedVals( req.initialValues.begin(), req.initialValues.end() );
		for ( const auto& [k, lv] : sortedVals ) {
			oss << k << '=' << static_cast<int>( lv.type ) << ':';
			if ( lv.type == ValueType::Float )
				oss << LiteralValue::floatBitsNormalized( lv.f32 );
			else if ( lv.type == ValueType::Float3 )
				oss << LiteralValue::floatBitsNormalized( lv.f32x3[0] ) << ','
					<< LiteralValue::floatBitsNormalized( lv.f32x3[1] ) << ','
					<< LiteralValue::floatBitsNormalized( lv.f32x3[2] );
			else if ( lv.type == ValueType::Uint )
				oss << lv.u32;
			else
				oss << ( lv.b ? 1 : 0 );
			oss << ';';
		}
		oss << '|';
		std::vector<PreviewKeyEvent> sortedKeys = req.keys;
		std::sort( sortedKeys.begin(), sortedKeys.end(), []( const PreviewKeyEvent& a, const PreviewKeyEvent& b ) {
			if ( a.frame != b.frame )
				return a.frame < b.frame;
			return a.port < b.port;
		} );
		for ( const auto& ke : sortedKeys ) {
			oss << ke.frame << ':' << ke.port << '=';
			if ( ke.value.type == ValueType::Float )
				oss << LiteralValue::floatBitsNormalized( ke.value.f32 );
			else if ( ke.value.type == ValueType::Float3 )
				oss << LiteralValue::floatBitsNormalized( ke.value.f32x3[0] ) << ','
					<< LiteralValue::floatBitsNormalized( ke.value.f32x3[1] ) << ','
					<< LiteralValue::floatBitsNormalized( ke.value.f32x3[2] );
			else if ( ke.value.type == ValueType::Uint )
				oss << ke.value.u32;
			else
				oss << ( ke.value.b ? 1 : 0 );
			oss << ';';
		}
		return compiler_detail::sha256Hex( oss.str() );
	}

	// Extracts and compiles a graph from a request's "text" or "graph" or "name" field.
	[[nodiscard]] GraphResult<CompiledGraph> resolveGraphFromRequest( const engine::core::ConfigObject& reqObj,
																	  bool emitCode, bool emitDylib = false,
																	  bool emitDriver = false ) {
		const CompileOptions copts = makeCompileOptions( emitCode, emitDylib, emitDriver );
		if ( const auto* textV = reqObj.find( "text" ); textV != nullptr && textV->isString() ) {
			const std::string& text = textV->asString();
			if ( !emitCode && !emitDylib && !emitDriver && lastCheckedGraph_.has_value() &&
				 text == lastCheckedText_ ) {
				return graphOk<CompiledGraph>( *lastCheckedGraph_ );
			}
			auto compiled = compiler_.compileFromJson( text, copts );
			if ( compiled ) {
				lastCheckedText_ = text;
				lastCheckedGraph_ = compiled.value();
			}
			return compiled;
		}
		if ( const auto* graphV = reqObj.find( "graph" ); graphV != nullptr )
			return compiler_.compileFromConfigValue( *graphV, copts );
		if ( const auto* nameV = reqObj.find( "name" ); nameV != nullptr && nameV->isString() ) {
			auto opened = openGraph( nameV->asString() );
			if ( !opened )
				return graphErr<CompiledGraph>( std::move( opened ).error() );
			if ( emitCode || emitDylib || emitDriver )
				return compiler_.compileFromJson( opened.value().text, copts );
			return graphOk<CompiledGraph>( std::move( opened.value().compiled ) );
		}
		return graphErr<CompiledGraph>( CompileError::make(
			CompileErrorCode::SchemaError, "request must supply 'text', 'graph', or 'name'" ) );
	}

	[[nodiscard]] GraphResult<CompiledGraph> resolveDiffOperand( const engine::core::ConfigValue& v ) {
		const CompileOptions copts = makeCompileOptions( false );
		if ( v.isObject() )
			return compiler_.compileFromConfigValue( v, copts );
		if ( v.isString() ) {
			const std::string& s = v.asString();
			size_t p = 0u;
			while ( p < s.size() && std::isspace( static_cast<unsigned char>( s[p] ) ) )
				++p;
			if ( p < s.size() && s[p] == '{' )
				return compiler_.compileFromJson( s, copts );
			auto opened = openGraph( s );
			if ( !opened )
				return graphErr<CompiledGraph>( std::move( opened ).error() );
			return graphOk<CompiledGraph>( std::move( opened.value().compiled ) );
		}
		return graphErr<CompiledGraph>( CompileError::make(
			CompileErrorCode::TypeMismatch, "diff operand must be a graph object, JSON text, or graph name" ) );
	}

public:
	explicit GraphAuthoringService( GraphAuthoringServiceOptions opts = {} )
		: opts_( std::move( opts ) ), compiler_( opts_.compilerConfig ), interpreter_( opts_.compilerConfig ) {}

	[[nodiscard]] const GraphAuthoringServiceOptions& options() const noexcept { return opts_; }
	[[nodiscard]] const GraphCompiler& compiler() const noexcept { return compiler_; }
	[[nodiscard]] const GraphInterpreter& interpreter() const noexcept { return interpreter_; }

	[[nodiscard]] size_t traceCacheSize() const {
		std::lock_guard<std::mutex> lock( cacheMutex_ );
		return traceLru_.size();
	}
	[[nodiscard]] uint64_t traceCacheHits() const {
		std::lock_guard<std::mutex> lock( cacheMutex_ );
		return traceCacheHits_;
	}
	[[nodiscard]] uint64_t traceCacheMisses() const {
		std::lock_guard<std::mutex> lock( cacheMutex_ );
		return traceCacheMisses_;
	}
	void clearTraceCache() {
		std::lock_guard<std::mutex> lock( cacheMutex_ );
		traceLru_.clear();
		traceIndex_.clear();
	}

	// ========================================================================
	// In-Process Typed Operations
	// ========================================================================

	[[nodiscard]] GraphResult<CompiledGraph> checkGraph( std::string_view jsonText ) const {
		return compiler_.compileFromJson( jsonText, makeCompileOptions( false ) );
	}

	[[nodiscard]] GraphResult<CompiledGraph> compileGraph( std::string_view jsonText, bool emitDylib = false,
														   bool emitDriver = false ) const {
		return compiler_.compileFromJson( jsonText, makeCompileOptions( true, emitDylib, emitDriver ) );
	}

	[[nodiscard]] GraphResult<TraceResult> traceCached( const CompiledGraph& compiled, const TraceRequest& req ) {
		const std::string cacheKey = makeTraceCacheKey( compiled, req );
		{
			std::lock_guard<std::mutex> lock( cacheMutex_ );
			if ( const auto it = traceIndex_.find( cacheKey ); it != traceIndex_.end() ) {
				traceLru_.splice( traceLru_.begin(), traceLru_, it->second );
				++traceCacheHits_;
				TraceResult hit = it->second->value;
				hit.cached = true;
				return graphOk<TraceResult>( std::move( hit ) );
			}
		}

		auto computed = interpreter_.trace( compiled, req );
		if ( !computed )
			return computed;

		TraceResult out = std::move( computed ).value();
		out.cached = false;
		{
			std::lock_guard<std::mutex> lock( cacheMutex_ );
			++traceCacheMisses_;
			if ( const auto existing = traceIndex_.find( cacheKey ); existing != traceIndex_.end() ) {
				existing->second->value = out;
				traceLru_.splice( traceLru_.begin(), traceLru_, existing->second );
			} else {
				const size_t cap = std::max<size_t>( 1u, opts_.compilerConfig.traceCacheCapacity );
				while ( traceLru_.size() >= cap ) {
					traceIndex_.erase( traceLru_.back().key );
					traceLru_.pop_back();
				}
				traceLru_.push_front( TraceCacheEntry{ cacheKey, out } );
				traceIndex_.emplace( cacheKey, traceLru_.begin() );
			}
		}
		return graphOk<TraceResult>( std::move( out ) );
	}

	[[nodiscard]] GraphResult<TraceResult> traceCompiled( const CompiledGraph& compiled, const TraceRequest& req ) const {
		const GraphAst& ast = compiled.ast;
		const uint32_t sampleCount =
			( req.sampleCount > 0u ) ? req.sampleCount : opts_.compilerConfig.previewSampleCount;
		const uint32_t sampleHz = ( req.sampleHz > 0u ) ? req.sampleHz : opts_.compilerConfig.previewSampleHz;
		const uint32_t substeps =
			( req.substeps > 0u ) ? req.substeps : opts_.compilerConfig.stateSubstepsPerSample;

		auto stdinRes = interpreter_.formatSamplesStdin( compiled, req );
		if ( !stdinRes )
			return graphErr<TraceResult>( std::move( stdinRes ).error() );

		const std::filesystem::path includeRoot = resolveOrraIncludeRoot();
		if ( includeRoot.empty() ) {
			return graphErr<TraceResult>( CompileError::make(
				CompileErrorCode::IoError,
				"Compiled trace failed: Engine headers not found (configure orraRoot or repoRoot)." ) );
		}

		const std::string cppHeader = compiled.codegen.cppHeader.empty()
										  ? compiler_.emitNative( ast, compiled.ssa, false )
										  : compiled.codegen.cppHeader;
		std::string driverCpp;
		if ( sampleCount == opts_.compilerConfig.previewSampleCount &&
			 sampleHz == opts_.compilerConfig.previewSampleHz &&
			 substeps == opts_.compilerConfig.stateSubstepsPerSample ) {
			driverCpp = compiled.codegen.previewDriverCpp.empty()
							? compiler_.emitPreviewDriver( ast, compiled.ssa )
							: compiled.codegen.previewDriverCpp;
		} else {
			GraphCompilerConfig customCfg = opts_.compilerConfig;
			customCfg.previewSampleCount = sampleCount;
			customCfg.previewSampleHz = sampleHz;
			customCfg.stateSubstepsPerSample = substeps;
			GraphCompiler customCompiler( customCfg );
			driverCpp = customCompiler.emitPreviewDriver( ast, compiled.ssa );
		}

		const std::string buildKey = compiler_detail::sha256Hex(
			cppHeader + "\n---\n" + driverCpp + "\n---\nclang++20O2|" + includeRoot.generic_string() );
		const std::filesystem::path cacheBase =
			opts_.traceCompileCacheDir.empty()
				? ( std::filesystem::temp_directory_path() / "orra-graph-trace-cache" )
				: opts_.traceCompileCacheDir;
		const std::filesystem::path buildDir = cacheBase / buildKey.substr( 0u, 24u );
		const std::filesystem::path headerPath = buildDir / "Draft.hpp";
		const std::filesystem::path driverSrcPath = buildDir / "driver.cpp";
		const std::filesystem::path driverBinPath = buildDir / "driver";

		std::error_code ec;
		bool binaryCached = std::filesystem::is_regular_file( driverBinPath, ec ) && !ec &&
							( ::access( driverBinPath.c_str(), X_OK ) == 0 );
		if ( !binaryCached ) {
			if ( auto w1 = authoring_detail::atomicReplaceFile( headerPath, cppHeader ); !w1 )
				return graphErr<TraceResult>( std::move( w1 ).error() );
			if ( auto w2 = authoring_detail::atomicReplaceFile( driverSrcPath, driverCpp ); !w2 )
				return graphErr<TraceResult>( std::move( w2 ).error() );

			const std::filesystem::path tmpBin =
				buildDir / ( "driver.tmp." + std::to_string( static_cast<long long>( ::getpid() ) ) + "." +
							 std::to_string( authoring_detail::nextAtomicTempSeq() ) );
			const auto compRes = authoring_detail::runSubprocessWithStdin(
				{ "/usr/bin/clang++", "-std=c++20", "-O2", "-I", includeRoot.string(), "-I", buildDir.string(),
				  driverSrcPath.string(), "-o", tmpBin.string() },
				{} );
			if ( !compRes.succeeded() ) {
				std::filesystem::remove( tmpBin, ec );
				std::string diag = !compRes.spawnError.empty()
									   ? compRes.spawnError
									   : authoring_detail::trimAscii( compRes.stderrText.empty() ? compRes.stdoutText
																								 : compRes.stderrText );
				if ( diag.empty() )
					diag = "exit code " + std::to_string( compRes.exitCode );
				return graphErr<TraceResult>( CompileError::make(
					CompileErrorCode::IoError, "Compiled trace failed to compile: " + diag ) );
			}
			if ( ::rename( tmpBin.c_str(), driverBinPath.c_str() ) != 0 ) {
				std::filesystem::remove( tmpBin, ec );
				if ( !std::filesystem::is_regular_file( driverBinPath, ec ) ) {
					return graphErr<TraceResult>( CompileError::make(
						CompileErrorCode::IoError, "Compiled trace failed to install driver binary." ) );
				}
			}
		}

		const auto runRes = authoring_detail::runSubprocessWithStdin( { driverBinPath.string() }, stdinRes.value() );
		if ( !runRes.succeeded() ) {
			std::string diag;
			if ( !runRes.spawnError.empty() ) {
				diag = runRes.spawnError;
			} else if ( runRes.exitCode == 2 ) {
				diag = "Compiled evaluate() and inspect() produced different outputs.";
			} else {
				diag = authoring_detail::trimAscii( runRes.stderrText.empty() ? runRes.stdoutText : runRes.stderrText );
				if ( diag.empty() )
					diag = "driver exited with status " + std::to_string( runRes.exitCode );
			}
			return graphErr<TraceResult>( CompileError::make(
				CompileErrorCode::IoError, "Compiled trace failed: " + diag ) );
		}

		TraceResult tr{};
		tr.name = ast.name;
		tr.uuid = ast.uuidString;
		tr.digest = ast.contentDigestSha256;
		tr.hz = sampleHz;
		tr.sampleCount = sampleCount;
		tr.ulpTolerance = 0u;
		tr.cached = binaryCached;
		tr.interpreted = false;
		tr.order = ast.topologicalOrder;
		tr.types = ast.allPortTypes;

		for ( const auto& [k, _] : ast.inputs )
			tr.columnOrder.push_back( k );
		for ( const auto& st : ast.states )
			tr.columnOrder.push_back( st.id );
		for ( const auto& sp : ast.springs )
			tr.columnOrder.push_back( sp.id );
		for ( const auto& k : ast.topologicalOrder )
			tr.columnOrder.push_back( k );
		for ( const auto& [ok, ot] : ast.outputTypes ) {
			tr.columnOrder.push_back( "@" + ok );
			tr.types.emplace( "@" + ok, ot );
		}

		for ( const auto& colName : tr.columnOrder ) {
			const ValueType vt = tr.types.at( colName );
			ColumnValue c{};
			c.type = vt;
			if ( vt == ValueType::Float )
				c.f32.resize( sampleCount, 0.0f );
			else if ( vt == ValueType::Float3 ) {
				c.f32x3[0].resize( sampleCount, 0.0f );
				c.f32x3[1].resize( sampleCount, 0.0f );
				c.f32x3[2].resize( sampleCount, 0.0f );
			} else if ( vt == ValueType::Uint )
				c.u32.resize( sampleCount, 0u );
			else
				c.b.resize( sampleCount, 0u );
			tr.columns.emplace( colName, std::move( c ) );
		}

		std::istringstream iss( runRes.stdoutText );
		for ( uint32_t frame = 0u; frame < sampleCount; ++frame ) {
			for ( const auto& colName : tr.columnOrder ) {
				ColumnValue& col = tr.columns.at( colName );
				switch ( col.type ) {
					case ValueType::Float: {
						float v = 0.0f;
						if ( !( iss >> v ) ) {
							return graphErr<TraceResult>( CompileError::make(
								CompileErrorCode::IoError,
								"Compiled trace output truncated at frame " + std::to_string( frame ) + " (" +
									colName + ")" ) );
						}
						if ( !std::isfinite( v ) ) {
							return graphErr<TraceResult>( CompileError::make(
								CompileErrorCode::NonFiniteValue,
								colName + " is not finite at frame " + std::to_string( frame ), colName ) );
						}
						col.f32[frame] = v;
						break;
					}
					case ValueType::Float3: {
						float x = 0.0f, y = 0.0f, z = 0.0f;
						if ( !( iss >> x >> y >> z ) ) {
							return graphErr<TraceResult>( CompileError::make(
								CompileErrorCode::IoError,
								"Compiled trace output truncated at frame " + std::to_string( frame ) + " (" +
									colName + ")" ) );
						}
						if ( !std::isfinite( x ) || !std::isfinite( y ) || !std::isfinite( z ) ) {
							return graphErr<TraceResult>( CompileError::make(
								CompileErrorCode::NonFiniteValue,
								colName + " is not finite at frame " + std::to_string( frame ), colName ) );
						}
						col.f32x3[0][frame] = x;
						col.f32x3[1][frame] = y;
						col.f32x3[2][frame] = z;
						break;
					}
					case ValueType::Uint: {
						uint32_t v = 0u;
						if ( !( iss >> v ) ) {
							return graphErr<TraceResult>( CompileError::make(
								CompileErrorCode::IoError,
								"Compiled trace output truncated at frame " + std::to_string( frame ) + " (" +
									colName + ")" ) );
						}
						col.u32[frame] = v;
						break;
					}
					case ValueType::Bool: {
						int v = 0;
						if ( !( iss >> v ) ) {
							return graphErr<TraceResult>( CompileError::make(
								CompileErrorCode::IoError,
								"Compiled trace output truncated at frame " + std::to_string( frame ) + " (" +
									colName + ")" ) );
						}
						col.b[frame] = ( v != 0 ) ? 1u : 0u;
						break;
					}
				}
			}
		}
		return graphOk<TraceResult>( std::move( tr ) );
	}

	[[nodiscard]] GraphResult<ShaderCheckReceipt> shaderCheck( const CompiledGraph& compiled,
															   int inheritedJobFd = -1 ) const {
		if ( !compiled.ast.gpuEnabled ) {
			return graphErr<ShaderCheckReceipt>( CompileError::make(
				CompileErrorCode::GpuNotSupported, "This graph has no Metal program." ) );
		}
		const std::string metalSrc = compiled.codegen.metalSource.empty()
										 ? compiler_.emitNative( compiled.ast, compiled.ssa, true )
										 : compiled.codegen.metalSource;
		if ( opts_.shaderChecker )
			return opts_.shaderChecker( compiled, metalSrc );

		// When an OrraDag binary + project ShaderRecipe are configured, run the real
		// linked game shader draft check (`orra-dag shaders --manifest <recipe> --draft <rel>`).
		const auto recipe = readShaderRecipe();
		std::error_code ec;
		if ( recipe.has_value() && !opts_.orraDagBinary.empty() && !opts_.repoRoot.empty() &&
			 !opts_.graphsRoot.empty() && std::filesystem::is_regular_file( opts_.orraDagBinary, ec ) && !ec &&
			 ( ::access( opts_.orraDagBinary.c_str(), X_OK ) == 0 ) ) {
			if ( auto pre = authoring_detail::verifyMetalSourceStatic( metalSrc ); !pre )
				return pre;
			const std::filesystem::path metalPath = opts_.graphsRoot / "Generated" / ( compiled.ast.name + ".metal" );
			const std::string relMetal = relativeDisplayPath( metalPath );
			const auto t0 = std::chrono::steady_clock::now();
			const auto sub = authoring_detail::runSubprocessWithStdin(
				{ opts_.orraDagBinary.string(), "--root", opts_.repoRoot.string(), "shaders", "--manifest", *recipe,
				  "--draft", relMetal },
				metalSrc, opts_.repoRoot, inheritedJobFd );
			const double elapsedMs =
				std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - t0 ).count();
			if ( !sub.succeeded() ) {
				std::string diag = !sub.spawnError.empty()
									   ? sub.spawnError
									   : authoring_detail::trimAscii( sub.stderrText.empty() ? sub.stdoutText
																							 : sub.stderrText );
				if ( diag.empty() )
					diag = "orra-dag exited with status " + std::to_string( sub.exitCode );
				return graphErr<ShaderCheckReceipt>( CompileError::make(
					CompileErrorCode::ShaderCheckFailed, "Game shader check failed: " + diag ) );
			}
			// Parse trailing JSON receipt line from orra-dag
			std::optional<engine::core::ConfigValue> parsed;
			std::istringstream lines( sub.stdoutText );
			std::string line;
			while ( std::getline( lines, line ) ) {
				const std::string t = authoring_detail::trimAscii( line );
				if ( !t.empty() && t.front() == '{' ) {
					if ( auto p = engine::core::parseConfigJson( t, "<orra-dag>" ); p && p.value().isObject() )
						parsed = std::move( p ).value();
				}
			}
			if ( !parsed || !parsed->isObject() ) {
				return graphErr<ShaderCheckReceipt>( CompileError::make(
					CompileErrorCode::ShaderCheckFailed,
					"Game shader check failed: orra-dag returned no JSON receipt." ) );
			}
			const auto& obj = parsed->asObject();
			ShaderCheckReceipt receipt{};
			receipt.ok = true;
			receipt.backend = "orra_dag";
			receipt.metalVersion = "3.1";
			receipt.elapsedMs = elapsedMs;
			if ( const auto* v = obj.find( "module" ); v && v->isString() )
				receipt.moduleName = v->asString();
			if ( const auto* v = obj.find( "path" ); v && v->isString() )
				receipt.path = v->asString();
			if ( const auto* v = obj.find( "inputs" ); v && v->isInt() && v->asInt() > 0 )
				receipt.inputs = static_cast<uint32_t>( v->asInt() );
			if ( const auto* v = obj.find( "compiled" ); v && v->isInt() && v->asInt() >= 0 )
				receipt.compiled = static_cast<uint32_t>( v->asInt() );
			if ( const auto* v = obj.find( "cached" ); v && v->isInt() && v->asInt() >= 0 )
				receipt.cached = static_cast<uint32_t>( v->asInt() );
			if ( const auto* v = obj.find( "new" ); v && v->isBool() )
				receipt.isNew = v->asBool();
			if ( const auto* v = obj.find( "project_inputs_sha256" ); v && v->isString() )
				receipt.projectInputsSha256 = v->asString();
			if ( const auto* v = obj.find( "source_sha256" ); v && v->isString() )
				receipt.sourceSha256 = v->asString();
			if ( const auto* v = obj.find( "library_sha256" ); v && v->isString() )
				receipt.librarySha256 = v->asString();
			if ( receipt.inputs == 0u || receipt.librarySha256.size() != 64u || receipt.sourceSha256.size() != 64u ) {
				return graphErr<ShaderCheckReceipt>( CompileError::make(
					CompileErrorCode::ShaderCheckFailed,
					"Game shader check failed: incomplete receipt from orra-dag." ) );
			}
			return graphOk<ShaderCheckReceipt>( std::move( receipt ) );
		}

		const bool isNew =
			!opts_.graphsRoot.empty() &&
			!std::filesystem::exists( opts_.graphsRoot / "Generated" / ( compiled.ast.name + ".metal" ), ec );
#ifdef __OBJC__
		auto res = authoring_detail::compileMetal31InProcess( compiled, metalSrc );
		if ( !res )
			return res;
		auto receipt = std::move( res ).value();
		receipt.isNew = isNew;
		return graphOk<ShaderCheckReceipt>( std::move( receipt ) );
#else
		auto res = authoring_detail::verifyMetalSourceStatic( metalSrc );
		if ( !res )
			return res;
		auto receipt = std::move( res ).value();
		receipt.inputs = std::max<uint32_t>( 1u, static_cast<uint32_t>( compiled.ast.inputs.size() ) );
		receipt.librarySha256 = compiler_detail::sha256Hex(
			receipt.sourceSha256 + "|static_verifier|3.1|" + compiled.ast.contentDigestSha256 );
		receipt.isNew = isNew;
		return graphOk<ShaderCheckReceipt>( std::move( receipt ) );
#endif
	}

	[[nodiscard]] GraphResult<GraphOpenResult> openGraph( std::string_view name ) const {
		auto pathRes = graphFilePath( name );
		if ( !pathRes )
			return graphErr<GraphOpenResult>( std::move( pathRes ).error() );
		auto textRes = authoring_detail::readWholeFile( pathRes.value() );
		if ( !textRes )
			return graphErr<GraphOpenResult>( std::move( textRes ).error() );
		auto compiled = compiler_.compileFromJson( textRes.value(), makeCompileOptions( false ) );
		if ( !compiled )
			return graphErr<GraphOpenResult>( std::move( compiled ).error() );
		if ( compiled.value().ast.name != name ) {
			return graphErr<GraphOpenResult>( CompileError::make(
				CompileErrorCode::SchemaError, "file name and graph name differ" ) );
		}
		GraphOpenResult out{};
		out.name = compiled.value().ast.name;
		out.revision = compiler_detail::sha256Hex( textRes.value() );
		out.text = std::move( textRes ).value();
		out.compiled = std::move( compiled ).value();
		return graphOk<GraphOpenResult>( std::move( out ) );
	}

	[[nodiscard]] std::vector<GraphCatalogEntry> listGraphs() const {
		std::vector<GraphCatalogEntry> entries;
		if ( opts_.graphsRoot.empty() )
			return entries;
		std::error_code ec;
		if ( !std::filesystem::is_directory( opts_.graphsRoot, ec ) || ec )
			return entries;

		std::vector<std::filesystem::path> jsonFiles;
		for ( const auto& de : std::filesystem::directory_iterator( opts_.graphsRoot, ec ) ) {
			if ( de.path().extension() == ".json" )
				jsonFiles.push_back( de.path() );
		}
		std::sort( jsonFiles.begin(), jsonFiles.end() );

		const std::filesystem::path generatedDir = opts_.graphsRoot / "Generated";
		for ( const auto& p : jsonFiles ) {
			const std::string stem = p.stem().string();
			GraphCatalogEntry entry{};
			entry.name = stem;
			auto opened = openGraph( stem );
			if ( !opened ) {
				entry.domain = "invalid";
				entry.issue = opened.error().message;
				entries.push_back( std::move( entry ) );
				continue;
			}
			const auto& ast = opened.value().compiled.ast;
			const auto& ssa = opened.value().compiled.ssa;
			entry.name = ast.name;
			entry.domain = std::string( graphDomainName( ast.domain ) );
			entry.uuid = ast.uuidString;
			entry.nodeCount = static_cast<uint32_t>( ast.nodes.size() );
			entry.revision = opened.value().revision;
			entry.gpuEnabled = ast.gpuEnabled;

			const std::filesystem::path hppPath = generatedDir / ( ast.name + ".hpp" );
			const std::string expectedCpp = compiler_.emitNative( ast, ssa, false );
			auto curCpp = authoring_detail::readWholeFile( hppPath );
			if ( !curCpp ||
				 authoring_detail::stripLineCommentsForStepCheck( curCpp.value() ) !=
					 authoring_detail::stripLineCommentsForStepCheck( expectedCpp ) ) {
				entry.inStep = false;
				entry.outOfStep = "the compiler would rewrite " + ast.name + ".hpp";
			} else if ( ast.gpuEnabled ) {
				const std::filesystem::path metalPath = generatedDir / ( ast.name + ".metal" );
				const std::string expectedMetal = compiler_.emitNative( ast, ssa, true );
				auto curMetal = authoring_detail::readWholeFile( metalPath );
				if ( !curMetal ||
					 authoring_detail::stripLineCommentsForStepCheck( curMetal.value() ) !=
						 authoring_detail::stripLineCommentsForStepCheck( expectedMetal ) ) {
					entry.inStep = false;
					entry.outOfStep = "the compiler would rewrite " + ast.name + ".metal";
				}
			}
			entries.push_back( std::move( entry ) );
		}
		return entries;
	}

	// Atomic temp+rename publish with advisory lock, SHA-256 conflict detection,
	// UUID/GPU immutability checks, peer collision checks, pre-write shader check & rollback.
	[[nodiscard]] GraphResult<GraphPublishResult> publishGraph( const GraphPublishRequest& req ) const {
		auto compiledRes = compiler_.compileFromJson( req.graphJsonText, makeCompileOptions( true ) );
		if ( !compiledRes )
			return graphErr<GraphPublishResult>( std::move( compiledRes ).error() );
		const CompiledGraph& compiled = compiledRes.value();
		const GraphAst& ast = compiled.ast;

		auto pathRes = graphFilePath( ast.name );
		if ( !pathRes )
			return graphErr<GraphPublishResult>( std::move( pathRes ).error() );
		const std::filesystem::path jsonPath = pathRes.value();

		if ( isProtectedPath( jsonPath ) ) {
			return graphErr<GraphPublishResult>( CompileError::make(
				CompileErrorCode::SecurityViolation,
				relativeDisplayPath( jsonPath ) + " is a protected hands-off path and cannot be modified" ) );
		}

		authoring_detail::ScopedAdvisoryFileLock fileLock;
		if ( auto lockRes = fileLock.acquire( resolveLockPath() ); !lockRes )
			return graphErr<GraphPublishResult>( std::move( lockRes ).error() );

		// 1. Optimistic concurrency check via SHA-256 revision
		const auto currentRev = authoring_detail::fileSha256Revision( jsonPath );
		const bool revMatches = ( !currentRev.has_value() && !req.expectedRevision.has_value() ) ||
								( currentRev.has_value() && req.expectedRevision.has_value() &&
								  *currentRev == *req.expectedRevision );
		if ( !revMatches ) {
			return graphErr<GraphPublishResult>( CompileError::make(
				CompileErrorCode::ConflictDetected,
				"This graph changed on disk. Reload it or save a copy.",
				ast.name,
				{},
				0u,
				0u,
				true ) );
		}

		// 2. Existing graph invariants (UUID & GPU target immutability)
		std::error_code ec;
		if ( std::filesystem::exists( jsonPath, ec ) && !ec ) {
			auto existingRes = openGraph( ast.name );
			if ( !existingRes )
				return graphErr<GraphPublishResult>( std::move( existingRes ).error() );
			const GraphAst& existing = existingRes.value().compiled.ast;
			if ( !compiler_detail::uuidEquals( ast.uuid, existing.uuid ) ) {
				return graphErr<GraphPublishResult>( CompileError::make(
					CompileErrorCode::InvalidUuid, "an existing graph must retain its UUID", ast.name ) );
			}
			if ( ast.gpuEnabled != existing.gpuEnabled ) {
				return graphErr<GraphPublishResult>( CompileError::make(
					CompileErrorCode::GpuNotSupported, "save a copy to change the shader target", ast.name ) );
			}
		}

		// 3. Peer collision checks (UUID + case-insensitive name collision)
		const std::string myFold = authoring_detail::toLowerAscii( ast.name );
		if ( std::filesystem::is_directory( opts_.graphsRoot, ec ) && !ec ) {
			for ( const auto& de : std::filesystem::directory_iterator( opts_.graphsRoot, ec ) ) {
				if ( de.path().extension() != ".json" )
					continue;
				if ( de.path().filename() == jsonPath.filename() )
					continue;
				auto peerText = authoring_detail::readWholeFile( de.path() );
				if ( !peerText )
					return graphErr<GraphPublishResult>( std::move( peerText ).error() );
				auto peerCompiled = compiler_.compileFromJson( peerText.value(), makeCompileOptions( false ) );
				if ( !peerCompiled )
					return graphErr<GraphPublishResult>( std::move( peerCompiled ).error() );
				const GraphAst& peer = peerCompiled.value().ast;
				if ( compiler_detail::uuidEquals( peer.uuid, ast.uuid ) ) {
					return graphErr<GraphPublishResult>( CompileError::make(
						CompileErrorCode::InvalidUuid, "duplicate UUID in " + peer.name, ast.name ) );
				}
				if ( authoring_detail::toLowerAscii( peer.name ) == myFold ) {
					return graphErr<GraphPublishResult>( CompileError::make(
						CompileErrorCode::DuplicatePort, "conflicting graph name with " + peer.name, ast.name ) );
				}
			}
		}

		// 3b. Cross-reference check against static resource table UUIDs
		if ( !opts_.resourcesRoot.empty() ) {
			std::unordered_map<engine::core::Uuid, std::string, engine::core::UuidHash> resourceUuids;
			collectResourceUuids( resourceUuids );
			if ( const auto it = resourceUuids.find( ast.uuid ); it != resourceUuids.end() ) {
				return graphErr<GraphPublishResult>( CompileError::make(
					CompileErrorCode::InvalidUuid, "duplicate UUID in resource table " + it->second, ast.name ) );
			}
		}

		// 4. Generated directory check
		const std::filesystem::path generatedDir = opts_.graphsRoot / "Generated";
		if ( std::filesystem::is_symlink( generatedDir, ec ) ) {
			return graphErr<GraphPublishResult>( CompileError::make(
				CompileErrorCode::SecurityViolation, "invalid symlink Generated directory" ) );
		}
		std::filesystem::create_directories( generatedDir, ec );
		if ( ec ) {
			return graphErr<GraphPublishResult>( CompileError::make(
				CompileErrorCode::IoError, "failed to create Generated directory: " + ec.message() ) );
		}

		// 5. Preserve author document formatting if supplied and semantically identical
		std::string jsonOutputText = ast.canonicalPrettyJson + "\n";
		if ( req.preservedDocumentText.has_value() ) {
			auto docCompiled =
				compiler_.compileFromJson( *req.preservedDocumentText, makeCompileOptions( false ) );
			if ( !docCompiled || docCompiled.value().ast.canonicalPrettyJson != ast.canonicalPrettyJson ) {
				return graphErr<GraphPublishResult>( CompileError::make(
					CompileErrorCode::SchemaError, "The document differs from the graph being published." ) );
			}
			jsonOutputText = *req.preservedDocumentText;
		}

		std::vector<std::pair<std::filesystem::path, std::string>> changes;
		changes.emplace_back( generatedDir / ( ast.name + ".hpp" ), compiled.codegen.cppHeader );
		if ( ast.gpuEnabled )
			changes.emplace_back( generatedDir / ( ast.name + ".metal" ), compiled.codegen.metalSource );
		changes.emplace_back( jsonPath, std::move( jsonOutputText ) );

		// Snapshot previous states for transactional rollback
		std::vector<std::optional<std::string>> beforeSnapshots;
		beforeSnapshots.reserve( changes.size() );
		for ( const auto& [targetPath, _] : changes ) {
			if ( std::filesystem::is_symlink( targetPath, ec ) ) {
				return graphErr<GraphPublishResult>( CompileError::make(
					CompileErrorCode::SecurityViolation, "invalid symlink destination: " + targetPath.string() ) );
			}
			if ( std::filesystem::exists( targetPath, ec ) && !ec ) {
				auto prev = authoring_detail::readWholeFile( targetPath );
				if ( !prev )
					return graphErr<GraphPublishResult>( std::move( prev ).error() );
				beforeSnapshots.push_back( std::move( prev ).value() );
			} else {
				beforeSnapshots.push_back( std::nullopt );
			}
		}

		// 6. Validate Metal shader BEFORE writing any bytes (inheriting the held lock fd so orra-dag never deadlocks)
		if ( ast.gpuEnabled && req.validateShader && opts_.validateShadersOnPublish ) {
			auto shaderRes = shaderCheck( compiled, fileLock.rawFd() );
			if ( !shaderRes )
				return graphErr<GraphPublishResult>( std::move( shaderRes ).error() );

			// Re-verify nothing raced on disk during shader compilation
			const auto afterCheckRev = authoring_detail::fileSha256Revision( jsonPath );
			if ( afterCheckRev != currentRev ) {
				return graphErr<GraphPublishResult>( CompileError::make(
					CompileErrorCode::ConflictDetected,
					"The graph changed during shader compilation. Reload the graph.",
					ast.name,
					{},
					0u,
					0u,
					true ) );
			}
		}

		// 7. Atomic temp+rename commit with rollback on failure
		std::vector<size_t> writtenIndices;
		std::vector<std::string> writtenPaths;
		for ( size_t i = 0u; i < changes.size(); ++i ) {
			auto wr = authoring_detail::atomicReplaceFile( changes[i].first, changes[i].second );
			if ( !wr ) {
				// Roll back every file written so far
				for ( auto rit = writtenIndices.rbegin(); rit != writtenIndices.rend(); ++rit ) {
					const size_t idx = *rit;
					if ( beforeSnapshots[idx].has_value() ) {
						(void)authoring_detail::atomicReplaceFile( changes[idx].first, *beforeSnapshots[idx] );
					} else {
						std::filesystem::remove( changes[idx].first, ec );
					}
				}
				return graphErr<GraphPublishResult>( std::move( wr ).error() );
			}
			if ( wr.value() ) {
				writtenIndices.push_back( i );
				writtenPaths.push_back( changes[i].first.string() );
			}
		}

		const auto newRev = authoring_detail::fileSha256Revision( jsonPath );
		GraphPublishResult res{};
		res.name = ast.name;
		res.uuid = ast.uuidString;
		res.digest = ast.contentDigestSha256;
		res.revision = newRev.value_or( "" );
		res.canonicalJson = ast.canonicalPrettyJson;
		res.writtenFiles = std::move( writtenPaths );
		return graphOk<GraphPublishResult>( std::move( res ) );
	}

	// ========================================================================
	// Static Resource Table Operations (`resource.catalogue|check|save`)
	// Wired directly to `engine::cooker::StaticResourceCompiler`
	// ========================================================================

	struct ResourceSaveResult {
		std::string name{};
		std::string revision{};
		uint32_t recordCount = 0u;
		std::vector<std::string> writtenFiles{};
	};

	[[nodiscard]] GraphResult<engine::cooker::CompiledStaticResource>
	checkResourceTable( std::string_view name, std::string_view jsonText ) const {
		auto pathRes = resourceFilePath( name );
		if ( !pathRes )
			return graphErr<engine::cooker::CompiledStaticResource>( std::move( pathRes ).error() );
		std::unordered_map<engine::core::Uuid, std::string, engine::core::UuidHash> usedUuids;
		collectResourceUuids( usedUuids, name );
		collectGraphUuids( usedUuids );
		auto comp = engine::cooker::StaticResourceCompiler::compileFromJson( jsonText, name, usedUuids );
		if ( !comp ) {
			return graphErr<engine::cooker::CompiledStaticResource>( CompileError::make(
				CompileErrorCode::SchemaError, comp.error().format(), std::string( name ) ) );
		}
		if ( comp.value().collectionName != name ) {
			return graphErr<engine::cooker::CompiledStaticResource>( CompileError::make(
				CompileErrorCode::SchemaError, "file name and collection name differ", std::string( name ) ) );
		}
		return graphOk<engine::cooker::CompiledStaticResource>( std::move( comp ).value() );
	}

	[[nodiscard]] GraphResult<ResourceSaveResult>
	saveResourceTable( std::string_view name, std::string_view jsonText,
					   const std::optional<std::string>& expectedRevision ) const {
		auto pathRes = resourceFilePath( name );
		if ( !pathRes )
			return graphErr<ResourceSaveResult>( std::move( pathRes ).error() );
		const std::filesystem::path jsonPath = pathRes.value();

		if ( isProtectedPath( jsonPath ) ) {
			return graphErr<ResourceSaveResult>( CompileError::make(
				CompileErrorCode::SecurityViolation,
				relativeDisplayPath( jsonPath ) + " is a protected hands-off path and cannot be modified",
				std::string( name ) ) );
		}

		authoring_detail::ScopedAdvisoryFileLock fileLock;
		if ( auto lockRes = fileLock.acquire( resolveLockPath() ); !lockRes )
			return graphErr<ResourceSaveResult>( std::move( lockRes ).error() );

		const auto currentRev = authoring_detail::fileSha256Revision( jsonPath );
		const bool revMatches = ( !currentRev.has_value() && !expectedRevision.has_value() ) ||
								( currentRev.has_value() && expectedRevision.has_value() &&
								  *currentRev == *expectedRevision );
		if ( !revMatches ) {
			return graphErr<ResourceSaveResult>( CompileError::make(
				CompileErrorCode::ConflictDetected,
				"This resource table changed on disk. Reload it before saving.",
				std::string( name ), {}, 0u, 0u, true ) );
		}

		auto compRes = checkResourceTable( name, jsonText );
		if ( !compRes )
			return graphErr<ResourceSaveResult>( std::move( compRes ).error() );
		const auto& comp = compRes.value();

		std::error_code ec;
		const std::filesystem::path generatedDir = opts_.resourcesRoot / "Generated";
		if ( std::filesystem::is_symlink( generatedDir, ec ) ) {
			return graphErr<ResourceSaveResult>( CompileError::make(
				CompileErrorCode::SecurityViolation, "invalid symlink Generated directory" ) );
		}
		std::filesystem::create_directories( generatedDir, ec );
		if ( ec ) {
			return graphErr<ResourceSaveResult>( CompileError::make(
				CompileErrorCode::IoError, "failed to create Generated directory: " + ec.message() ) );
		}

		std::vector<std::pair<std::filesystem::path, std::string>> changes;
		changes.emplace_back(
			generatedDir / ( comp.collectionName + ".orr" ),
			std::string( reinterpret_cast<const char*>( comp.binaryOrr.data() ), comp.binaryOrr.size() ) );
		changes.emplace_back( generatedDir / ( comp.collectionName + ".hpp" ), comp.generatedHeader );
		changes.emplace_back( jsonPath, std::string( jsonText ) );

		std::vector<std::optional<std::string>> beforeSnapshots;
		beforeSnapshots.reserve( changes.size() );
		for ( const auto& [targetPath, _] : changes ) {
			if ( std::filesystem::is_symlink( targetPath, ec ) ) {
				return graphErr<ResourceSaveResult>( CompileError::make(
					CompileErrorCode::SecurityViolation, "invalid symlink destination: " + targetPath.string() ) );
			}
			if ( std::filesystem::exists( targetPath, ec ) && !ec ) {
				auto prev = authoring_detail::readWholeFile( targetPath );
				if ( !prev )
					return graphErr<ResourceSaveResult>( std::move( prev ).error() );
				beforeSnapshots.push_back( std::move( prev ).value() );
			} else {
				beforeSnapshots.push_back( std::nullopt );
			}
		}

		std::vector<size_t> writtenIndices;
		std::vector<std::string> writtenPaths;
		for ( size_t i = 0u; i < changes.size(); ++i ) {
			auto wr = authoring_detail::atomicReplaceFile( changes[i].first, changes[i].second );
			if ( !wr ) {
				for ( auto rit = writtenIndices.rbegin(); rit != writtenIndices.rend(); ++rit ) {
					const size_t idx = *rit;
					if ( beforeSnapshots[idx].has_value() )
						(void)authoring_detail::atomicReplaceFile( changes[idx].first, *beforeSnapshots[idx] );
					else
						std::filesystem::remove( changes[idx].first, ec );
				}
				return graphErr<ResourceSaveResult>( std::move( wr ).error() );
			}
			if ( wr.value() ) {
				writtenIndices.push_back( i );
				writtenPaths.push_back( changes[i].first.string() );
			}
		}

		const auto newRev = authoring_detail::fileSha256Revision( jsonPath );
		ResourceSaveResult out{};
		out.name = comp.collectionName;
		out.revision = newRev.value_or( "" );
		out.recordCount = comp.recordCount;
		out.writtenFiles = std::move( writtenPaths );
		return graphOk<ResourceSaveResult>( std::move( out ) );
	}

	[[nodiscard]] std::string buildResourceCatalogueJson() const {
		struct TableEntry {
			std::string name{};
			std::string path{};
			std::vector<std::pair<std::string, std::string>> fields{};
			uint32_t records = 0u;
			std::string about{};
			bool isProtected = false;
			std::string outOfStep{};
			std::string issue{};
		};
		struct UuidTarget {
			std::string table{};
			std::string id{};
			std::string graph{};
		};
		struct UuidLink {
			std::string table{};
			std::string id{};
			std::string field{};
		};

		std::vector<TableEntry> tables;
		std::map<std::string, UuidTarget> uuids;
		std::map<std::string, std::vector<UuidLink>> links;

		std::error_code ec;
		if ( !opts_.graphsRoot.empty() && std::filesystem::is_directory( opts_.graphsRoot, ec ) && !ec ) {
			std::vector<std::filesystem::path> graphFiles;
			for ( const auto& de : std::filesystem::directory_iterator( opts_.graphsRoot, ec ) ) {
				if ( de.path().extension() == ".json" )
					graphFiles.push_back( de.path() );
			}
			std::sort( graphFiles.begin(), graphFiles.end() );
			for ( const auto& gp : graphFiles ) {
				auto opened = openGraph( gp.stem().string() );
				if ( opened ) {
					const std::string key = authoring_detail::toLowerAscii( opened.value().compiled.ast.uuidString );
					uuids[key] = UuidTarget{ {}, {}, opened.value().compiled.ast.name };
				}
			}
		}

		if ( !opts_.resourcesRoot.empty() && std::filesystem::is_directory( opts_.resourcesRoot, ec ) && !ec ) {
			std::vector<std::filesystem::path> files;
			for ( const auto& de : std::filesystem::directory_iterator( opts_.resourcesRoot, ec ) ) {
				if ( de.path().extension() == ".json" )
					files.push_back( de.path() );
			}
			std::sort( files.begin(), files.end() );
			const std::filesystem::path generatedDir = opts_.resourcesRoot / "Generated";
			std::unordered_map<engine::core::Uuid, std::string, engine::core::UuidHash> seenUuids;
			collectGraphUuids( seenUuids );

			for ( const auto& p : files ) {
				const std::string stem = p.stem().string();
				TableEntry te{};
				te.name = stem;
				te.path = relativeDisplayPath( p );
				te.isProtected = isProtectedPath( p );

				auto raw = authoring_detail::readWholeFile( p );
				if ( !raw ) {
					te.issue = raw.error().message;
					tables.push_back( std::move( te ) );
					continue;
				}
				auto parsed = engine::core::parseConfigJson( raw.value(), stem );
				if ( parsed && parsed.value().isObject() ) {
					const auto& rootObj = parsed.value().asObject();
					if ( const auto* ab = rootObj.find( "about" ); ab && ab->isString() )
						te.about = ab->asString();
				}

				auto comp = engine::cooker::StaticResourceCompiler::compileFromJson( raw.value(), stem, seenUuids );
				if ( !comp ) {
					te.issue = comp.error().format();
					tables.push_back( std::move( te ) );
					continue;
				}
				const auto& c = comp.value();
				te.name = c.collectionName;
				te.records = c.recordCount;
				for ( const auto& f : c.fields )
					te.fields.emplace_back( f.name, std::string( engine::cooker::staticResourceFieldKindName( f.kind ) ) );

				for ( const auto& [recId, uid] : c.records ) {
					const std::string key = authoring_detail::toLowerAscii( compiler_detail::formatUuid( uid ) );
					uuids[key] = UuidTarget{ c.collectionName, recId, {} };
				}

				if ( parsed && parsed.value().isObject() ) {
					if ( const auto* recsV = parsed.value().asObject().find( "resources" ); recsV && recsV->isArray() ) {
						for ( size_t ri = 0u; ri < recsV->asArray().size(); ++ri ) {
							const auto& rec = recsV->asArray()[ri];
							if ( !rec.isObject() )
								continue;
							const auto* idV = rec.asObject().find( "id" );
							const auto* valsV = rec.asObject().find( "values" );
							if ( !idV || !idV->isString() || !valsV || !valsV->isObject() )
								continue;
							for ( const auto& f : c.fields ) {
								if ( f.kind != engine::cooker::StaticResourceFieldKind::UuidKind )
									continue;
								const auto* fv = valsV->asObject().find( f.name );
								if ( fv && fv->isString() ) {
									const std::string targetKey = authoring_detail::toLowerAscii( fv->asString() );
									links[targetKey].push_back( UuidLink{ c.collectionName, idV->asString(), f.name } );
								}
							}
						}
					}
				}

				const std::filesystem::path orrPath = generatedDir / ( c.collectionName + ".orr" );
				const std::filesystem::path hppPath = generatedDir / ( c.collectionName + ".hpp" );
				const std::string expectedOrr( reinterpret_cast<const char*>( c.binaryOrr.data() ), c.binaryOrr.size() );
				const std::string orrShaHex = compiler_detail::sha256Hex( expectedOrr );
				auto curOrr = authoring_detail::readWholeFile( orrPath );
				auto curHpp = authoring_detail::readWholeFile( hppPath );
				if ( !curOrr || curOrr.value() != expectedOrr ) {
					te.outOfStep = "the compiler would rewrite " + c.collectionName + ".orr";
				} else if ( !curHpp ) {
					te.outOfStep = "the compiler would rewrite " + c.collectionName + ".hpp";
				} else {
					const std::string banner = "// Compiled " + c.collectionName + ".orr  " + orrShaHex;
					const bool bannerMatch = curHpp.value().find( banner ) != std::string::npos;
					const bool codeMatch =
						authoring_detail::stripLineCommentsForStepCheck( curHpp.value() ) ==
						authoring_detail::stripLineCommentsForStepCheck( c.generatedHeader );
					if ( !bannerMatch && !codeMatch )
						te.outOfStep = "the compiler would rewrite " + c.collectionName + ".hpp";
				}
				tables.push_back( std::move( te ) );
			}
		}

		authoring_detail::CompactJsonWriter w;
		w.ch( '{' );
		w.key( "tables" );
		w.ch( '[' );
		for ( size_t i = 0u; i < tables.size(); ++i ) {
			if ( i > 0u )
				w.ch( ',' );
			const auto& t = tables[i];
			w.ch( '{' );
			w.key( "name" );
			w.str( t.name );
			w.ch( ',' );
			w.key( "path" );
			w.str( t.path );
			w.ch( ',' );
			w.key( "fields" );
			w.ch( '{' );
			for ( size_t fi = 0u; fi < t.fields.size(); ++fi ) {
				if ( fi > 0u )
					w.ch( ',' );
				w.key( t.fields[fi].first );
				w.str( t.fields[fi].second );
			}
			w.ch( '}' );
			w.ch( ',' );
			w.key( "records" );
			w.u64( t.records );
			w.ch( ',' );
			w.key( "about" );
			w.str( t.about );
			w.ch( ',' );
			w.key( "protected" );
			w.boolean( t.isProtected );
			if ( !t.outOfStep.empty() ) {
				w.ch( ',' );
				w.key( "out_of_step" );
				w.str( t.outOfStep );
			}
			if ( !t.issue.empty() ) {
				w.ch( ',' );
				w.key( "issue" );
				w.str( t.issue );
			}
			w.ch( '}' );
		}
		w.ch( ']' );
		w.ch( ',' );
		w.key( "uuids" );
		w.ch( '{' );
		{
			bool first = true;
			for ( const auto& [k, tgt] : uuids ) {
				if ( !first )
					w.ch( ',' );
				first = false;
				w.key( k );
				w.ch( '{' );
				w.key( "table" );
				w.str( tgt.table );
				w.ch( ',' );
				w.key( "id" );
				w.str( tgt.id );
				w.ch( ',' );
				w.key( "graph" );
				w.str( tgt.graph );
				w.ch( '}' );
			}
		}
		w.ch( '}' );
		w.ch( ',' );
		w.key( "links" );
		w.ch( '{' );
		{
			bool first = true;
			for ( const auto& [k, vec] : links ) {
				if ( !first )
					w.ch( ',' );
				first = false;
				w.key( k );
				w.ch( '[' );
				for ( size_t li = 0u; li < vec.size(); ++li ) {
					if ( li > 0u )
						w.ch( ',' );
					w.ch( '{' );
					w.key( "table" );
					w.str( vec[li].table );
					w.ch( ',' );
					w.key( "id" );
					w.str( vec[li].id );
					w.ch( ',' );
					w.key( "field" );
					w.str( vec[li].field );
					w.ch( '}' );
				}
				w.ch( ']' );
			}
		}
		w.ch( '}' );
		w.ch( '}' );
		return w.take();
	}

	[[nodiscard]] static GraphDiffSummary diffGraphs( const CompiledGraph& left, const CompiledGraph& right ) {
		GraphDiffSummary d{};
		d.identicalDigest = ( left.ast.contentDigestSha256 == right.ast.contentDigestSha256 );
		d.schemaChanged = ( left.ast.schemaHash != right.ast.schemaHash );
		d.digestLeft = left.ast.contentDigestSha256;
		d.digestRight = right.ast.contentDigestSha256;
		d.schemaHashLeft = left.ast.schemaHash;
		d.schemaHashRight = right.ast.schemaHash;
		d.statsLeft = left.ssa.stats;
		d.statsRight = right.ssa.stats;
		d.liveNodeDelta = static_cast<int32_t>( right.ssa.stats.liveEvalNodes ) -
						  static_cast<int32_t>( left.ssa.stats.liveEvalNodes );

		std::map<std::string, ValueType> lIn( left.ast.inputs.begin(), left.ast.inputs.end() );
		std::map<std::string, ValueType> rIn( right.ast.inputs.begin(), right.ast.inputs.end() );
		for ( const auto& [k, t] : rIn ) {
			if ( !lIn.contains( k ) )
				d.addedInputs.push_back( k );
			else if ( lIn.at( k ) != t )
				d.changedInputs.push_back( k );
		}
		for ( const auto& [k, _] : lIn ) {
			if ( !rIn.contains( k ) )
				d.removedInputs.push_back( k );
		}

		auto portArgSig = []( const PortArg& a ) -> std::string {
			if ( a.isPortRef )
				return "p:" + a.portName;
			std::ostringstream s;
			s << "l:" << static_cast<int>( a.literal.type ) << ':';
			if ( a.literal.type == ValueType::Float )
				s << LiteralValue::floatBitsNormalized( a.literal.f32 );
			else if ( a.literal.type == ValueType::Float3 )
				s << LiteralValue::floatBitsNormalized( a.literal.f32x3[0] ) << ','
				  << LiteralValue::floatBitsNormalized( a.literal.f32x3[1] ) << ','
				  << LiteralValue::floatBitsNormalized( a.literal.f32x3[2] );
			else if ( a.literal.type == ValueType::Uint )
				s << a.literal.u32;
			else if ( a.literal.type == ValueType::Bool )
				s << ( a.literal.b ? 1 : 0 );
			return s.str();
		};

		std::map<std::string, std::string> lOut;
		for ( const auto& [k, a] : left.ast.outputs )
			lOut.emplace( k, portArgSig( a ) );
		std::map<std::string, std::string> rOut;
		for ( const auto& [k, a] : right.ast.outputs )
			rOut.emplace( k, portArgSig( a ) );
		for ( const auto& [k, sig] : rOut ) {
			if ( !lOut.contains( k ) )
				d.addedOutputs.push_back( k );
			else if ( lOut.at( k ) != sig )
				d.changedOutputs.push_back( k );
		}
		for ( const auto& [k, _] : lOut ) {
			if ( !rOut.contains( k ) )
				d.removedOutputs.push_back( k );
		}

		auto nodeSig = [&]( const NodeDecl& nd ) {
			std::string s = std::string( nodeOpName( nd.op ) ) + "(";
			for ( size_t i = 0u; i < nd.args.size(); ++i ) {
				if ( i > 0u )
					s.push_back( ',' );
				s += portArgSig( nd.args[i] );
			}
			s.push_back( ')' );
			return s;
		};
		std::map<std::string, std::string> lNodes;
		for ( const auto& n : left.ast.nodes )
			lNodes.emplace( n.id, nodeSig( n ) );
		std::map<std::string, std::string> rNodes;
		for ( const auto& n : right.ast.nodes )
			rNodes.emplace( n.id, nodeSig( n ) );
		for ( const auto& [k, sig] : rNodes ) {
			if ( !lNodes.contains( k ) )
				d.addedNodes.push_back( k );
			else if ( lNodes.at( k ) != sig )
				d.changedNodes.push_back( k );
		}
		for ( const auto& [k, _] : lNodes ) {
			if ( !rNodes.contains( k ) )
				d.removedNodes.push_back( k );
		}

		std::set<std::string> lSt, rSt;
		for ( const auto& s : left.ast.states )
			lSt.insert( s.id );
		for ( const auto& s : right.ast.states )
			rSt.insert( s.id );
		for ( const auto& k : rSt ) {
			if ( !lSt.contains( k ) )
				d.addedStates.push_back( k );
		}
		for ( const auto& k : lSt ) {
			if ( !rSt.contains( k ) )
				d.removedStates.push_back( k );
		}

		std::set<std::string> lSp, rSp;
		for ( const auto& s : left.ast.springs )
			lSp.insert( s.id );
		for ( const auto& s : right.ast.springs )
			rSp.insert( s.id );
		for ( const auto& k : rSp ) {
			if ( !lSp.contains( k ) )
				d.addedSprings.push_back( k );
		}
		for ( const auto& k : lSp ) {
			if ( !rSp.contains( k ) )
				d.removedSprings.push_back( k );
		}
		return d;
	}

	// ========================================================================
	// JSON-Line Protocol Dispatcher (Native C++20 Graph & Resource Service)
	// ========================================================================

	[[nodiscard]] std::string handleJsonLine( std::string_view line ) {
		auto writeErrorReply = []( const engine::core::ConfigValue* idVal, const std::string& msg,
								   bool isConflict = false,
								   CompileErrorCode code = CompileErrorCode::SchemaError ) -> std::string {
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "id" );
			if ( idVal == nullptr || idVal->isNull() )
				w.nullVal();
			else if ( idVal->isInt() )
				w.i64( idVal->asInt() );
			else if ( idVal->isString() )
				w.str( idVal->asString() );
			else
				w.nullVal();
			w.ch( ',' );
			w.key( "error" );
			w.str( msg.size() > 1600u ? std::string_view( msg ).substr( 0u, 1600u ) : std::string_view( msg ) );
			w.ch( ',' );
			w.key( "code" );
			w.str( compileErrorCodeName( code ) );
			if ( isConflict ) {
				w.ch( ',' );
				w.key( "conflict" );
				w.boolean( true );
			}
			w.ch( '}' );
			return w.take();
		};

		auto writeOkEnvelope = []( const engine::core::ConfigValue* idVal, std::string_view okJson ) -> std::string {
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "id" );
			if ( idVal == nullptr || idVal->isNull() )
				w.nullVal();
			else if ( idVal->isInt() )
				w.i64( idVal->asInt() );
			else if ( idVal->isString() )
				w.str( idVal->asString() );
			else
				w.nullVal();
			w.ch( ',' );
			w.key( "ok" );
			w.raw( okJson );
			w.ch( '}' );
			return w.take();
		};

		auto parsed = engine::core::parseConfigJson( line, "<stdin>" );
		if ( !parsed )
			return writeErrorReply( nullptr, "The request is not JSON: " + parsed.error().format(), false,
									CompileErrorCode::JsonParseError );
		if ( !parsed.value().isObject() )
			return writeErrorReply( nullptr, "A request is one JSON object." );

		const auto& req = parsed.value().asObject();
		const auto* idVal = req.find( "id" );
		const auto* cmdVal = req.find( "command" );
		if ( !cmdVal || !cmdVal->isString() )
			return writeErrorReply( idVal, "Request is missing string 'command' field." );

		const std::string& cmd = cmdVal->asString();

		// 1. graph.check
		if ( cmd == "graph.check" ) {
			auto compRes = resolveGraphFromRequest( req, false );
			if ( !compRes )
				return writeErrorReply( idVal, compRes.error().message, compRes.error().conflict,
										compRes.error().code );
			const auto& g = compRes.value();
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "name" );
			w.str( g.ast.name );
			w.ch( ',' );
			w.key( "uuid" );
			w.str( g.ast.uuidString );
			w.ch( ',' );
			w.key( "digest" );
			w.str( g.ast.contentDigestSha256 );
			w.ch( ',' );
			w.key( "schema_hash" );
			w.u64HexString( g.ast.schemaHash );
			w.ch( ',' );
			w.key( "gpu" );
			w.boolean( g.ast.gpuEnabled );
			w.ch( ',' );
			w.key( "types" );
			w.ch( '{' );
			{
				std::map<std::string, ValueType> sortedTypes( g.ast.allPortTypes.begin(), g.ast.allPortTypes.end() );
				bool first = true;
				for ( const auto& [k, t] : sortedTypes ) {
					if ( !first )
						w.ch( ',' );
					first = false;
					w.key( k );
					w.str( valueTypeName( t ) );
				}
			}
			w.ch( '}' );
			w.ch( ',' );
			w.key( "outputs" );
			w.ch( '{' );
			for ( size_t i = 0u; i < g.ast.outputTypes.size(); ++i ) {
				if ( i > 0u )
					w.ch( ',' );
				w.key( g.ast.outputTypes[i].first );
				w.str( valueTypeName( g.ast.outputTypes[i].second ) );
			}
			w.ch( '}' );
			w.ch( ',' );
			w.key( "order" );
			authoring_detail::writeStringArrayJson( w, g.ast.topologicalOrder );
			w.ch( ',' );
			w.key( "depth" );
			w.ch( '{' );
			for ( size_t i = 0u; i < g.ast.topologicalOrder.size(); ++i ) {
				if ( i > 0u )
					w.ch( ',' );
				const auto& nid = g.ast.topologicalOrder[i];
				w.key( nid );
				w.u64( g.ast.depth.at( nid ) );
			}
			w.ch( '}' );
			w.ch( ',' );
			w.key( "ir_stats" );
			authoring_detail::writeIrStatsJson( w, g.ssa.stats );
			w.ch( '}' );
			return writeOkEnvelope( idVal, w.take() );
		}

		// 2. graph.compile / graph.code
		if ( cmd == "graph.compile" || cmd == "graph.code" ) {
			bool wantDylib = false;
			if ( const auto* dv = req.find( "dylib" ); dv != nullptr && dv->isBool() )
				wantDylib = dv->asBool();
			auto compRes = resolveGraphFromRequest( req, true, wantDylib, false );
			if ( !compRes )
				return writeErrorReply( idVal, compRes.error().message, compRes.error().conflict,
										compRes.error().code );
			const auto& g = compRes.value();
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "name" );
			w.str( g.ast.name );
			w.ch( ',' );
			w.key( "digest" );
			w.str( g.ast.contentDigestSha256 );
			w.ch( ',' );
			w.key( "schema_hash" );
			w.u64HexString( g.ast.schemaHash );
			w.ch( ',' );
			w.key( "cpp" );
			w.str( g.codegen.cppHeader );
			w.ch( ',' );
			w.key( "metal" );
			if ( g.ast.gpuEnabled )
				w.str( g.codegen.metalSource );
			else
				w.nullVal();
			if ( wantDylib ) {
				w.ch( ',' );
				w.key( "dylib_wrapper" );
				w.str( g.codegen.dylibWrapperCpp );
			}
			w.ch( ',' );
			w.key( "ir_stats" );
			authoring_detail::writeIrStatsJson( w, g.ssa.stats );
			w.ch( '}' );
			return writeOkEnvelope( idVal, w.take() );
		}

		// 3. graph.interpret / graph.preview / graph.trace
		if ( cmd == "graph.interpret" || cmd == "graph.preview" || cmd == "graph.trace" ) {
			bool includeDriver = false;
			if ( const auto* dv = req.find( "include_driver" ); dv != nullptr && dv->isBool() )
				includeDriver = dv->asBool();

			bool wantCompiled = false;
			if ( const auto* cv = req.find( "compiled" ); cv != nullptr && cv->isBool() ) {
				wantCompiled = cv->asBool();
			} else if ( const auto* qv = req.find( "quick" ); qv != nullptr && qv->isBool() ) {
				wantCompiled = !qv->asBool();
			} else if ( cmd == "graph.trace" ) {
				wantCompiled = opts_.enableCompiledTrace;
			}

			auto compRes = resolveGraphFromRequest( req, wantCompiled, false, includeDriver || wantCompiled );
			if ( !compRes )
				return writeErrorReply( idVal, compRes.error().message, compRes.error().conflict,
										compRes.error().code );
			auto trReqRes = authoring_detail::parseTraceRequestFromJson( compRes.value(), req );
			if ( !trReqRes )
				return writeErrorReply( idVal, trReqRes.error().message, false, trReqRes.error().code );
			auto trRes = wantCompiled ? traceCompiled( compRes.value(), trReqRes.value() )
									  : traceCached( compRes.value(), trReqRes.value() );
			if ( !trRes )
				return writeErrorReply( idVal, trRes.error().message, false, trRes.error().code );

			std::optional<std::string> driverOpt;
			if ( includeDriver )
				driverOpt = compiler_.emitPreviewDriver( compRes.value().ast, compRes.value().ssa );

			authoring_detail::CompactJsonWriter w;
			authoring_detail::writeTraceResultJson( w, trRes.value(), driverOpt );
			return writeOkEnvelope( idVal, w.take() );
		}

		// 4. graph.shader_check / graph.check_shader
		if ( cmd == "graph.shader_check" || cmd == "graph.check_shader" ) {
			auto compRes = resolveGraphFromRequest( req, true );
			if ( !compRes )
				return writeErrorReply( idVal, compRes.error().message, compRes.error().conflict,
										compRes.error().code );
			auto scRes = shaderCheck( compRes.value() );
			if ( !scRes )
				return writeErrorReply( idVal, scRes.error().message, false, scRes.error().code );
			const auto& r = scRes.value();
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "ok" );
			w.boolean( r.ok );
			w.ch( ',' );
			w.key( "source_sha256" );
			w.str( r.sourceSha256 );
			w.ch( ',' );
			w.key( "library_sha256" );
			w.str( r.librarySha256 );
			w.ch( ',' );
			w.key( "inputs" );
			w.u64( r.inputs );
			w.ch( ',' );
			w.key( "new" );
			w.boolean( r.isNew );
			if ( !r.moduleName.empty() ) {
				w.ch( ',' );
				w.key( "module" );
				w.str( r.moduleName );
			}
			if ( !r.path.empty() ) {
				w.ch( ',' );
				w.key( "path" );
				w.str( r.path );
			}
			if ( !r.projectInputsSha256.empty() ) {
				w.ch( ',' );
				w.key( "project_inputs_sha256" );
				w.str( r.projectInputsSha256 );
			}
			w.ch( ',' );
			w.key( "backend" );
			w.str( r.backend );
			w.ch( ',' );
			w.key( "metal_version" );
			w.str( r.metalVersion );
			w.ch( ',' );
			w.key( "compiled" );
			w.u64( r.compiled );
			w.ch( ',' );
			w.key( "cached" );
			w.u64( r.cached );
			w.ch( ',' );
			w.key( "elapsed_ms" );
			w.f64( r.elapsedMs );
			w.ch( ',' );
			w.key( "diagnostics" );
			w.str( r.diagnostics );
			w.ch( '}' );
			return writeOkEnvelope( idVal, w.take() );
		}

		// 5. graph.publish / graph.save
		if ( cmd == "graph.publish" || cmd == "graph.save" ) {
			GraphPublishRequest pub{};
			const auto* textV = req.find( "text" );
			const auto* graphV = req.find( "graph" );
			if ( graphV != nullptr && graphV->isObject() ) {
				pub.graphJsonText = compiler_detail::serializePrettyJson( *graphV );
				if ( textV != nullptr && textV->isString() )
					pub.preservedDocumentText = textV->asString();
			} else if ( textV != nullptr && textV->isString() ) {
				pub.graphJsonText = textV->asString();
				pub.preservedDocumentText = textV->asString();
			} else {
				return writeErrorReply( idVal, "graph.publish requires 'text' or 'graph'" );
			}
			if ( const auto* revV = req.find( "revision" ); revV != nullptr && !revV->isNull() ) {
				if ( !revV->isString() )
					return writeErrorReply( idVal, "revision must be a SHA-256 string or null" );
				if ( !revV->asString().empty() )
					pub.expectedRevision = revV->asString();
			}
			if ( const auto* vsV = req.find( "validate_shader" ); vsV != nullptr && vsV->isBool() )
				pub.validateShader = vsV->asBool();

			auto pubRes = publishGraph( pub );
			if ( !pubRes )
				return writeErrorReply( idVal, pubRes.error().message, pubRes.error().conflict,
										pubRes.error().code );
			const auto& pr = pubRes.value();
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "graph" );
			if ( auto parsedGraph = engine::core::parseConfigJson( pr.canonicalJson, pr.name );
				 parsedGraph && parsedGraph.value().isObject() ) {
				authoring_detail::writeConfigValueCompact( w, parsedGraph.value() );
			} else {
				w.ch( '{' );
				w.key( "name" );
				w.str( pr.name );
				w.ch( ',' );
				w.key( "uuid" );
				w.str( pr.uuid );
				w.ch( '}' );
			}
			w.ch( ',' );
			w.key( "name" );
			w.str( pr.name );
			w.ch( ',' );
			w.key( "uuid" );
			w.str( pr.uuid );
			w.ch( ',' );
			w.key( "digest" );
			w.str( pr.digest );
			w.ch( ',' );
			w.key( "revision" );
			w.str( pr.revision );
			w.ch( ',' );
			w.key( "written_files" );
			authoring_detail::writeStringArrayJson( w, pr.writtenFiles );
			w.ch( '}' );
			return writeOkEnvelope( idVal, w.take() );
		}

		// 6. graph.list / graph.catalogue
		if ( cmd == "graph.list" || cmd == "graph.catalogue" ) {
			const auto entries = listGraphs();
			const auto recipe = readShaderRecipe();
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "graphs" );
			w.ch( '[' );
			for ( size_t i = 0u; i < entries.size(); ++i ) {
				if ( i > 0u )
					w.ch( ',' );
				const auto& e = entries[i];
				w.ch( '{' );
				w.key( "name" );
				w.str( e.name );
				w.ch( ',' );
				w.key( "domain" );
				w.str( e.domain );
				if ( !e.issue.empty() ) {
					w.ch( ',' );
					w.key( "issue" );
					w.str( e.issue );
				} else {
					w.ch( ',' );
					w.key( "uuid" );
					w.str( e.uuid );
					w.ch( ',' );
					w.key( "nodes" );
					w.u64( e.nodeCount );
					w.ch( ',' );
					w.key( "gpu" );
					w.boolean( e.gpuEnabled );
					w.ch( ',' );
					w.key( "revision" );
					w.str( e.revision );
					w.ch( ',' );
					w.key( "in_step" );
					w.boolean( e.inStep );
					if ( !e.outOfStep.empty() ) {
						w.ch( ',' );
						w.key( "out_of_step" );
						w.str( e.outOfStep );
					}
				}
				w.ch( '}' );
			}
			w.ch( ']' );
			w.ch( ',' );
			w.key( "shaderRecipe" );
			if ( recipe.has_value() )
				w.str( *recipe );
			else
				w.nullVal();
			w.ch( ',' );
			w.key( "domains" );
			w.ch( '[' );
			for ( size_t i = 0u; i < kAllGraphDomains.size(); ++i ) {
				if ( i > 0u )
					w.ch( ',' );
				w.str( graphDomainName( kAllGraphDomains[i] ) );
			}
			w.ch( ']' );
			w.ch( ',' );
			w.key( "types" );
			w.ch( '[' );
			for ( size_t i = 0u; i < kAllValueTypes.size(); ++i ) {
				if ( i > 0u )
					w.ch( ',' );
				w.str( valueTypeName( kAllValueTypes[i] ) );
			}
			w.ch( ']' );
			w.ch( ',' );
			w.key( "operators" );
			w.ch( '{' );
			for ( size_t i = 0u; i < kAuthoredNodeOps.size(); ++i ) {
				if ( i > 0u )
					w.ch( ',' );
				w.key( nodeOpName( kAuthoredNodeOps[i] ) );
				w.u64( nodeOpArity( kAuthoredNodeOps[i] ) );
			}
			w.ch( '}' );
			w.ch( '}' );
			return writeOkEnvelope( idVal, w.take() );
		}

		// 7. graph.open
		if ( cmd == "graph.open" ) {
			const auto* nameV = req.find( "name" );
			if ( !nameV || !nameV->isString() )
				return writeErrorReply( idVal, "graph.open requires string 'name'" );
			auto openRes = openGraph( nameV->asString() );
			if ( !openRes )
				return writeErrorReply( idVal, openRes.error().message, false, openRes.error().code );
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "graph" );
			if ( auto parsedGraph = engine::core::parseConfigJson( openRes.value().text, openRes.value().name );
				 parsedGraph && parsedGraph.value().isObject() ) {
				authoring_detail::writeConfigValueCompact( w, parsedGraph.value() );
			} else {
				w.ch( '{' );
				w.key( "name" );
				w.str( openRes.value().name );
				w.ch( '}' );
			}
			w.ch( ',' );
			w.key( "name" );
			w.str( openRes.value().name );
			w.ch( ',' );
			w.key( "revision" );
			w.str( openRes.value().revision );
			w.ch( ',' );
			w.key( "text" );
			w.str( openRes.value().text );
			w.ch( '}' );
			return writeOkEnvelope( idVal, w.take() );
		}

		// 8. graph.inspect
		if ( cmd == "graph.inspect" ) {
			auto compRes = resolveGraphFromRequest( req, false );
			if ( !compRes )
				return writeErrorReply( idVal, compRes.error().message, compRes.error().conflict,
										compRes.error().code );
			const auto& g = compRes.value();
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "name" );
			w.str( g.ast.name );
			w.ch( ',' );
			w.key( "uuid" );
			w.str( g.ast.uuidString );
			w.ch( ',' );
			w.key( "domain" );
			w.str( graphDomainName( g.ast.domain ) );
			w.ch( ',' );
			w.key( "gpu" );
			w.boolean( g.ast.gpuEnabled );
			w.ch( ',' );
			w.key( "digest" );
			w.str( g.ast.contentDigestSha256 );
			w.ch( ',' );
			w.key( "schema_hash" );
			w.u64HexString( g.ast.schemaHash );
			w.ch( ',' );
			w.key( "ir_stats" );
			authoring_detail::writeIrStatsJson( w, g.ssa.stats );
			w.ch( ',' );
			w.key( "eval_nodes" );
			w.ch( '[' );
			for ( size_t i = 0u; i < g.ssa.evalOrder.size(); ++i ) {
				if ( i > 0u )
					w.ch( ',' );
				const IrNode& n = g.ssa.nodes[g.ssa.evalOrder[i]];
				w.ch( '{' );
				w.key( "ir_id" );
				w.u64( n.irId );
				w.ch( ',' );
				w.key( "name" );
				w.str( n.name );
				w.ch( ',' );
				w.key( "op" );
				w.str( nodeOpName( n.op ) );
				w.ch( ',' );
				w.key( "type" );
				w.str( valueTypeName( n.type ) );
				w.ch( ',' );
				w.key( "args" );
				w.ch( '[' );
				for ( size_t ai = 0u; ai < n.args.size(); ++ai ) {
					if ( ai > 0u )
						w.ch( ',' );
					authoring_detail::writeIrValJson( w, g.ssa, n.args[ai] );
				}
				w.ch( ']' );
				w.ch( '}' );
			}
			w.ch( ']' );
			w.ch( ',' );
			w.key( "ir_origin" );
			w.ch( '{' );
			for ( size_t i = 0u; i < g.ssa.origin.wireOrder.size(); ++i ) {
				if ( i > 0u )
					w.ch( ',' );
				w.key( g.ssa.origin.wireOrder[i].first );
				authoring_detail::writeIrValJson( w, g.ssa, g.ssa.origin.wireOrder[i].second );
			}
			w.ch( '}' );
			w.ch( '}' );
			return writeOkEnvelope( idVal, w.take() );
		}

		// 9. graph.diff
		if ( cmd == "graph.diff" ) {
			const auto* leftV = req.find( "left" );
			if ( !leftV )
				leftV = req.find( "base" );
			const auto* rightV = req.find( "right" );
			if ( !rightV )
				rightV = req.find( "head" );
			if ( !leftV || !rightV )
				return writeErrorReply( idVal, "graph.diff requires 'left'/'right' (or 'base'/'head') operands" );

			auto leftRes = resolveDiffOperand( *leftV );
			if ( !leftRes )
				return writeErrorReply( idVal, "left graph invalid: " + leftRes.error().message, false,
										leftRes.error().code );
			auto rightRes = resolveDiffOperand( *rightV );
			if ( !rightRes )
				return writeErrorReply( idVal, "right graph invalid: " + rightRes.error().message, false,
										rightRes.error().code );

			const GraphDiffSummary d = diffGraphs( leftRes.value(), rightRes.value() );
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "identical_digest" );
			w.boolean( d.identicalDigest );
			w.ch( ',' );
			w.key( "schema_changed" );
			w.boolean( d.schemaChanged );
			w.ch( ',' );
			w.key( "digest_left" );
			w.str( d.digestLeft );
			w.ch( ',' );
			w.key( "digest_right" );
			w.str( d.digestRight );
			w.ch( ',' );
			w.key( "schema_hash_left" );
			w.u64HexString( d.schemaHashLeft );
			w.ch( ',' );
			w.key( "schema_hash_right" );
			w.u64HexString( d.schemaHashRight );
			w.ch( ',' );
			w.key( "added_inputs" );
			authoring_detail::writeStringArrayJson( w, d.addedInputs );
			w.ch( ',' );
			w.key( "removed_inputs" );
			authoring_detail::writeStringArrayJson( w, d.removedInputs );
			w.ch( ',' );
			w.key( "changed_inputs" );
			authoring_detail::writeStringArrayJson( w, d.changedInputs );
			w.ch( ',' );
			w.key( "added_outputs" );
			authoring_detail::writeStringArrayJson( w, d.addedOutputs );
			w.ch( ',' );
			w.key( "removed_outputs" );
			authoring_detail::writeStringArrayJson( w, d.removedOutputs );
			w.ch( ',' );
			w.key( "changed_outputs" );
			authoring_detail::writeStringArrayJson( w, d.changedOutputs );
			w.ch( ',' );
			w.key( "added_nodes" );
			authoring_detail::writeStringArrayJson( w, d.addedNodes );
			w.ch( ',' );
			w.key( "removed_nodes" );
			authoring_detail::writeStringArrayJson( w, d.removedNodes );
			w.ch( ',' );
			w.key( "changed_nodes" );
			authoring_detail::writeStringArrayJson( w, d.changedNodes );
			w.ch( ',' );
			w.key( "added_states" );
			authoring_detail::writeStringArrayJson( w, d.addedStates );
			w.ch( ',' );
			w.key( "removed_states" );
			authoring_detail::writeStringArrayJson( w, d.removedStates );
			w.ch( ',' );
			w.key( "added_springs" );
			authoring_detail::writeStringArrayJson( w, d.addedSprings );
			w.ch( ',' );
			w.key( "removed_springs" );
			authoring_detail::writeStringArrayJson( w, d.removedSprings );
			w.ch( ',' );
			w.key( "live_node_delta" );
			w.i64( d.liveNodeDelta );
			w.ch( ',' );
			w.key( "ir_stats_left" );
			authoring_detail::writeIrStatsJson( w, d.statsLeft );
			w.ch( ',' );
			w.key( "ir_stats_right" );
			authoring_detail::writeIrStatsJson( w, d.statsRight );
			w.ch( '}' );
			return writeOkEnvelope( idVal, w.take() );
		}

		// 10. resource.catalogue
		if ( cmd == "resource.catalogue" ) {
			return writeOkEnvelope( idVal, buildResourceCatalogueJson() );
		}

		// 11. resource.check
		if ( cmd == "resource.check" ) {
			const auto* nameV = req.find( "name" );
			const auto* textV = req.find( "text" );
			if ( !nameV || !nameV->isString() || !textV || !textV->isString() )
				return writeErrorReply( idVal, "resource.check requires string 'name' and 'text'" );
			auto chkRes = checkResourceTable( nameV->asString(), textV->asString() );
			if ( !chkRes )
				return writeErrorReply( idVal, chkRes.error().message, chkRes.error().conflict,
										chkRes.error().code );
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "ok" );
			w.boolean( true );
			w.ch( ',' );
			w.key( "name" );
			w.str( chkRes.value().collectionName );
			w.ch( ',' );
			w.key( "records" );
			w.u64( chkRes.value().recordCount );
			w.ch( '}' );
			return writeOkEnvelope( idVal, w.take() );
		}

		// 12. resource.save
		if ( cmd == "resource.save" ) {
			const auto* nameV = req.find( "name" );
			const auto* textV = req.find( "text" );
			if ( !nameV || !nameV->isString() || !textV || !textV->isString() )
				return writeErrorReply( idVal, "resource.save requires string 'name' and 'text'" );
			std::optional<std::string> expectedRev;
			if ( const auto* revV = req.find( "revision" ); revV != nullptr && !revV->isNull() ) {
				if ( !revV->isString() )
					return writeErrorReply( idVal, "revision must be a SHA-256 string or null" );
				if ( !revV->asString().empty() )
					expectedRev = revV->asString();
			}
			auto saveRes = saveResourceTable( nameV->asString(), textV->asString(), expectedRev );
			if ( !saveRes )
				return writeErrorReply( idVal, saveRes.error().message, saveRes.error().conflict,
										saveRes.error().code );
			const auto& sr = saveRes.value();
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "name" );
			w.str( sr.name );
			w.ch( ',' );
			w.key( "revision" );
			w.str( sr.revision );
			w.ch( ',' );
			w.key( "records" );
			w.u64( sr.recordCount );
			w.ch( ',' );
			w.key( "written_files" );
			authoring_detail::writeStringArrayJson( w, sr.writtenFiles );
			w.ch( '}' );
			return writeOkEnvelope( idVal, w.take() );
		}

		return writeErrorReply( idVal, "There is no command named " + cmd + "." );
	}

	// JSON-line stdin/stdout loop for native `orra graph serve` / `orra graph once`.
	int serveStreams( std::istream& in, std::ostream& out, bool once = false ) {
		std::string line;
		while ( std::getline( in, line ) ) {
			bool blank = true;
			for ( const unsigned char ch : line ) {
				if ( !std::isspace( ch ) ) {
					blank = false;
					break;
				}
			}
			if ( blank )
				continue;
			const std::string reply = handleJsonLine( line );
			out << reply << '\n';
			out.flush();
			if ( once )
				break;
		}
		return 0;
	}
};

} // namespace engine::graph
